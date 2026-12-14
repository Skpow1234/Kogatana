/*
 * Unit tests: `kogatana confirm` end to end, with kuchi_fake standing in for the terminal
 * (scripted keys in, captured frames out). Covers every exit path and proves the terminal is
 * closed (restored) on each of them.
 */
#include <kogatana/kogatana.h>

#include "fakes/kuchi_fake.h"
#include "kogatana_test.h"

/* A capture sink that also notes whether stderr was written while the fake terminal was open
   (that would mean an error message landed on the alt screen). */
typedef struct {
    KtCapture cap;
    int err_while_open;
    int out_writes;
} Sink;

static void sink_out(void *ctx, const char *text)
{
    Sink *s = (Sink *)ctx;

    s->out_writes++;
    kt_write_out(&s->cap, text);
}

static void sink_err(void *ctx, const char *text)
{
    Sink *s = (Sink *)ctx;

    if (kuchi_fake.is_open) {
        s->err_while_open = 1;
    }
    kt_write_err(&s->cap, text);
}

/* Run `kogatana confirm <extra...>` with the scripted `keys`. */
static int run(Sink *s, const char *keys, const char *prompt, const char *extra)
{
    char *argv[6];
    int argc = 0;
    KogatanaIo io;

    memset(s, 0, sizeof *s);
    io.out = sink_out;
    io.err = sink_err;
    io.ctx = s;
    argv[argc++] = "kogatana";
    argv[argc++] = "confirm";
    if (extra != NULL) {
        argv[argc++] = "--default";
        argv[argc++] = (char *)extra;
    }
    if (prompt != NULL) {
        argv[argc++] = (char *)prompt;
    }
    if (keys != NULL && kuchi_fake_script(keys) < 0) {
        fprintf(stderr, "bad key script: %s\n", keys);
        kt_failures++;
    }
    return kogatana_run(argc, argv, &io);
}

/* Terminal opened exactly once and fully restored; nothing on stdout. */
static void check_restored(const Sink *s)
{
    KT_CHECK_EQ(kuchi_fake.open_calls, 1);
    KT_CHECK_EQ(kuchi_fake.close_calls, 1);
    KT_CHECK_EQ(kuchi_fake.is_open, 0);
    KT_CHECK_EQ(kuchi_fake.alt_active, 0);
    KT_CHECK_EQ(kuchi_fake.order_ok, 1);
    KT_CHECK_EQ(s->err_while_open, 0);
    KT_CHECK_STR(s->cap.out, ""); /* confirm never writes a result to stdout */
    KT_CHECK_EQ(s->out_writes, 0);
}

TEST(y_exits_0_and_restores)
{
    Sink s;

    kuchi_fake_reset();
    KT_CHECK_EQ(run(&s, "y", "Apply?", NULL), 0);
    check_restored(&s);
    KT_CHECK_STR(s.cap.err, "");
    KT_CHECK_EQ(kuchi_fake.enter_alt_calls, 1);
    KT_CHECK_EQ(kuchi_fake.nframes, 1);
    KT_CHECK_STR(kuchi_fake_last_frame(), ESC "[2JApply? [y/n]");
}

TEST(n_exits_1_and_restores)
{
    Sink s;

    kuchi_fake_reset();
    KT_CHECK_EQ(run(&s, "n", "Apply?", NULL), 1);
    check_restored(&s);
    KT_CHECK_STR(s.cap.err, "");
}

TEST(enter_uses_the_default)
{
    Sink s;

    kuchi_fake_reset();
    KT_CHECK_EQ(run(&s, "enter", "Q?", "yes"), 0);
    check_restored(&s);
    KT_CHECK_STR(kuchi_fake_last_frame(), ESC "[2JQ? [Y/n]");
    kuchi_fake_reset();
    KT_CHECK_EQ(run(&s, "enter", "Q?", "no"), 1);
    check_restored(&s);
    KT_CHECK_STR(kuchi_fake_last_frame(), ESC "[2JQ? [y/N]");
}

TEST(enter_without_default_waits_for_an_answer)
{
    Sink s;

    kuchi_fake_reset();
    KT_CHECK_EQ(run(&s, "enter enter y", "Q?", NULL), 0);
    check_restored(&s);
    KT_CHECK_EQ(kuchi_fake.poll_calls, 3);
    KT_CHECK_EQ(kuchi_fake.nframes, 1); /* ignored keys do not redraw */
}

TEST(esc_cancels_with_exit_1)
{
    Sink s;

    kuchi_fake_reset();
    KT_CHECK_EQ(run(&s, "esc", "Q?", "yes"), 1);
    check_restored(&s);
    KT_CHECK_STR(s.cap.err, "");
}

TEST(ctrl_c_cancels_with_exit_1)
{
    Sink s;

    kuchi_fake_reset();
    KT_CHECK_EQ(run(&s, "ctrl+c", "Q?", "yes"), 1);
    check_restored(&s);
}

TEST(ctrl_d_cancels_with_exit_1)
{
    Sink s;

    kuchi_fake_reset();
    KT_CHECK_EQ(run(&s, "ctrl+d", "Q?", NULL), 1);
    check_restored(&s);
}

TEST(unrelated_keys_are_skipped_until_an_answer)
{
    Sink s;

    kuchi_fake_reset();
    KT_CHECK_EQ(run(&s, "x tab up 7 alt+y ctrl+y n", "Q?", NULL), 1);
    check_restored(&s);
    KT_CHECK_EQ(kuchi_fake.poll_calls, 7);
}

TEST(resize_redraws_with_the_new_width)
{
    Sink s;

    kuchi_fake_reset();
    KT_CHECK_EQ(run(&s, "resize:24x10 y", "Do you really want to delete everything?", NULL), 0);
    check_restored(&s);
    KT_CHECK_EQ(kuchi_fake.nframes, 2);
    KT_CHECK_STR(kuchi_fake.frames[0], ESC "[2JDo you really want to delete everything? [y/n]");
    KT_CHECK_STR(kuchi_fake.frames[1], ESC "[2JDo you really wan\xE2\x80\xA6 [y/n]");
}

TEST(multiple_resizes_then_cancel)
{
    Sink s;

    kuchi_fake_reset();
    KT_CHECK_EQ(run(&s, "resize:50x10 resize:10x5 resize:120x30 esc", "Question?", NULL), 1);
    check_restored(&s);
    KT_CHECK_EQ(kuchi_fake.nframes, 4);
}

TEST(color_level_comes_from_the_terminal)
{
    Sink s;

    kuchi_fake_reset();
    kuchi_fake.color = KUCHI_COLOR_TRUE;
    KT_CHECK_EQ(run(&s, "y", "Q?", NULL), 0);
    KT_CHECK(strstr(kuchi_fake_last_frame(), ESC "[38;2;86;182;194my") != NULL);
    kuchi_fake_reset();
    kuchi_fake.color = KUCHI_COLOR_16;
    KT_CHECK_EQ(run(&s, "y", "Q?", NULL), 0);
    KT_CHECK(strstr(kuchi_fake_last_frame(), ESC "[36my") != NULL);
    kuchi_fake_reset();
    kuchi_fake.color = KUCHI_COLOR_NONE;
    KT_CHECK_EQ(run(&s, "y", "Q?", NULL), 0);
    KT_CHECK(strstr(kuchi_fake_last_frame() + 4, ESC) == NULL);
}

TEST(default_prompt_text_is_used)
{
    Sink s;

    kuchi_fake_reset();
    KT_CHECK_EQ(run(&s, "n", NULL, NULL), 1);
    KT_CHECK_STR(kuchi_fake_last_frame(), ESC "[2JAre you sure? [y/n]");
}

TEST(hostile_prompt_cannot_inject_escape_sequences)
{
    Sink s;

    kuchi_fake_reset();
    KT_CHECK_EQ(run(&s, "y", "ok\x1b]0;pwned\x07 \x1b[2J\xC2\x9B" "x", NULL), 0);
    KT_CHECK(strstr(kuchi_fake_last_frame() + 4, ESC) == NULL);
    KT_CHECK(strstr(kuchi_fake_last_frame(), "\xC2\x9B") == NULL);
    KT_CHECK(strchr(kuchi_fake_last_frame(), '\x07') == NULL);
}

TEST(no_terminal_exits_3_without_touching_it)
{
    Sink s;

    kuchi_fake_reset();
    kuchi_fake.open_result = KUCHI_ERR_NOT_TTY;
    KT_CHECK_EQ(run(&s, NULL, "Q?", NULL), KOGATANA_EXIT_NOT_TTY);
    KT_CHECK_EQ(kuchi_fake.open_calls, 1);
    KT_CHECK_EQ(kuchi_fake.close_calls, 0);
    KT_CHECK_EQ(kuchi_fake.enter_alt_calls, 0);
    KT_CHECK_EQ(kuchi_fake.nframes, 0);
    KT_CHECK(strstr(s.cap.err, "needs a terminal on both stdin and stdout") != NULL);
    KT_CHECK(strstr(s.cap.err, "stdout cannot be a pipe") != NULL);
    KT_CHECK_STR(s.cap.out, "");
}

TEST(other_open_failures_exit_4)
{
    Sink s;

    kuchi_fake_reset();
    kuchi_fake.open_result = KUCHI_ERR_UNSUPPORTED;
    KT_CHECK_EQ(run(&s, NULL, "Q?", NULL), KOGATANA_EXIT_ERROR);
    KT_CHECK(strstr(s.cap.err, "cannot open the terminal: fake: unsupported") != NULL);
    KT_CHECK_EQ(kuchi_fake.close_calls, 0);
    KT_CHECK_STR(s.cap.out, "");
}

TEST(alt_screen_failure_restores_and_exits_4)
{
    Sink s;

    kuchi_fake_reset();
    kuchi_fake.enter_alt_result = KUCHI_ERR_IO;
    KT_CHECK_EQ(run(&s, "y", "Q?", NULL), KOGATANA_EXIT_ERROR);
    KT_CHECK_EQ(kuchi_fake.open_calls, 1);
    KT_CHECK_EQ(kuchi_fake.close_calls, 1);
    KT_CHECK_EQ(kuchi_fake.is_open, 0);
    KT_CHECK_EQ(s.err_while_open, 0);
    KT_CHECK(strstr(s.cap.err, "alternate screen") != NULL);
    KT_CHECK_EQ(kuchi_fake.nframes, 0);
}

TEST(input_closed_restores_and_exits_4)
{
    Sink s;

    kuchi_fake_reset();
    KT_CHECK_EQ(run(&s, NULL, "Q?", NULL), KOGATANA_EXIT_ERROR); /* empty script: poll fails */
    check_restored(&s);
    KT_CHECK(strstr(s.cap.err, "cannot read the keyboard: fake: I/O error") != NULL);
}

TEST(poll_error_after_some_keys_restores_and_exits_4)
{
    Sink s;

    kuchi_fake_reset();
    KT_CHECK_EQ(run(&s, "x enter", "Q?", NULL), KOGATANA_EXIT_ERROR);
    check_restored(&s);
    kuchi_fake_reset();
    kuchi_fake_push_char('x', 0);
    kuchi_fake_push_error(KUCHI_ERR_IO);
    kuchi_fake_push_char('y', 0); /* never reached */
    KT_CHECK_EQ(run(&s, NULL, "Q?", NULL), KOGATANA_EXIT_ERROR);
    check_restored(&s);
    KT_CHECK_EQ(kuchi_fake.poll_calls, 2);
}

TEST(first_draw_failure_restores_and_exits_4)
{
    Sink s;

    kuchi_fake_reset();
    kuchi_fake.present_result = KUCHI_ERR_IO;
    KT_CHECK_EQ(run(&s, "y", "Q?", NULL), KOGATANA_EXIT_ERROR);
    check_restored(&s);
    KT_CHECK(strstr(s.cap.err, "cannot draw the prompt") != NULL);
    KT_CHECK_EQ(kuchi_fake.poll_calls, 0);
}

TEST(redraw_failure_restores_and_exits_4)
{
    Sink s;

    kuchi_fake_reset();
    kuchi_fake.present_fail_after = 1; /* first frame fine, the redraw after the resize fails */
    KT_CHECK_EQ(run(&s, "resize:30x10 y", "Q?", NULL), KOGATANA_EXIT_ERROR);
    check_restored(&s);
    KT_CHECK_EQ(kuchi_fake.nframes, 1);
    KT_CHECK(strstr(s.cap.err, "cannot draw the prompt") != NULL);
}

TEST(a_run_does_not_poison_the_next_one)
{
    Sink s;

    kuchi_fake_reset();
    KT_CHECK_EQ(run(&s, "y", "One?", NULL), 0);
    kuchi_fake_reset();
    KT_CHECK_EQ(run(&s, "n", "Two?", NULL), 1);
    check_restored(&s);
    KT_CHECK_STR(kuchi_fake_last_frame(), ESC "[2JTwo? [y/n]");
}

TEST(confirm_run_rejects_a_wrong_command)
{
    Sink s;
    KogatanaIo io;
    KogatanaArgs a;

    kuchi_fake_reset();
    memset(&s, 0, sizeof s);
    io.out = sink_out;
    io.err = sink_err;
    io.ctx = &s;
    memset(&a, 0, sizeof a);
    a.command = KOGATANA_CMD_VERSION;
    KT_CHECK_EQ(kogatana_confirm_run(&a, &io), KOGATANA_EXIT_ERROR);
    KT_CHECK_EQ(kogatana_confirm_run(NULL, &io), KOGATANA_EXIT_ERROR);
    KT_CHECK_EQ(kuchi_fake.open_calls, 0);
    KT_CHECK(strstr(s.cap.err, "internal error") != NULL);
}

TEST(runs_without_a_sink_do_not_crash)
{
    char *argv[] = {"kogatana", "confirm", "Q?"};
    KogatanaIo none = {NULL, NULL, NULL};

    kuchi_fake_reset();
    kuchi_fake.open_result = KUCHI_ERR_NOT_TTY;
    KT_CHECK_EQ(kogatana_confirm_run(NULL, NULL), KOGATANA_EXIT_ERROR);
    KT_CHECK_EQ(kogatana_run(3, argv, &none), KOGATANA_EXIT_NOT_TTY);
    KT_CHECK_EQ(kogatana_run(3, argv, NULL), KOGATANA_EXIT_NOT_TTY);
}

int main(int argc, char **argv)
{
    static const kt_case cases[] = {
        KT_CASE(y_exits_0_and_restores),
        KT_CASE(n_exits_1_and_restores),
        KT_CASE(enter_uses_the_default),
        KT_CASE(enter_without_default_waits_for_an_answer),
        KT_CASE(esc_cancels_with_exit_1),
        KT_CASE(ctrl_c_cancels_with_exit_1),
        KT_CASE(ctrl_d_cancels_with_exit_1),
        KT_CASE(unrelated_keys_are_skipped_until_an_answer),
        KT_CASE(resize_redraws_with_the_new_width),
        KT_CASE(multiple_resizes_then_cancel),
        KT_CASE(color_level_comes_from_the_terminal),
        KT_CASE(default_prompt_text_is_used),
        KT_CASE(hostile_prompt_cannot_inject_escape_sequences),
        KT_CASE(no_terminal_exits_3_without_touching_it),
        KT_CASE(other_open_failures_exit_4),
        KT_CASE(alt_screen_failure_restores_and_exits_4),
        KT_CASE(input_closed_restores_and_exits_4),
        KT_CASE(poll_error_after_some_keys_restores_and_exits_4),
        KT_CASE(first_draw_failure_restores_and_exits_4),
        KT_CASE(redraw_failure_restores_and_exits_4),
        KT_CASE(a_run_does_not_poison_the_next_one),
        KT_CASE(confirm_run_rejects_a_wrong_command),
        KT_CASE(runs_without_a_sink_do_not_crash),
    };
    return kt_main("test_cmd_confirm", cases, sizeof cases / sizeof cases[0], argc, argv);
}

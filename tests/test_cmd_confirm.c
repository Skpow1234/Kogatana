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
    int out_while_open; /* stdout written while the fake terminal was open (alt screen) */
    int out_writes;
} Sink;

static void sink_out(void *ctx, const char *text)
{
    Sink *s = (Sink *)ctx;

    s->out_writes++;
    if (kuchi_fake.is_open) {
        s->out_while_open = 1;
    }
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

/* Run `kogatana confirm [--default <extra>] [--print] [prompt]` with the scripted `keys`. */
static int run_p(Sink *s, const char *keys, const char *prompt, const char *extra, int print)
{
    char *argv[8];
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
    if (print) {
        argv[argc++] = "--print";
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

static int run(Sink *s, const char *keys, const char *prompt, const char *extra)
{
    return run_p(s, keys, prompt, extra, 0);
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
    KT_CHECK_STR(s->cap.out, ""); /* without --print confirm never writes a result to stdout */
    KT_CHECK_EQ(s->out_writes, 0);
}

/* Same, for a --print run: stdout holds exactly `answer`, written after the terminal closed. */
static void check_restored_printed(const Sink *s, const char *answer)
{
    KT_CHECK_EQ(kuchi_fake.open_calls, 1);
    KT_CHECK_EQ(kuchi_fake.close_calls, 1);
    KT_CHECK_EQ(kuchi_fake.is_open, 0);
    KT_CHECK_EQ(kuchi_fake.alt_active, 0);
    KT_CHECK_EQ(kuchi_fake.order_ok, 1);
    KT_CHECK_EQ(s->err_while_open, 0);
    KT_CHECK_EQ(s->out_while_open, 0);
    KT_CHECK_STR(s->cap.out, answer);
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

TEST(no_controlling_terminal_exits_3_without_touching_anything)
{
    Sink s;

    kuchi_fake_reset();
    kuchi_fake.has_controlling_tty = 0; /* Kuchi answers KUCHI_ERR_NO_TTY (setsid, daemon, CI) */
    KT_CHECK_EQ(run(&s, NULL, "Q?", NULL), KOGATANA_EXIT_NO_TERMINAL);
    KT_CHECK_EQ(kuchi_fake.open_calls, 1);
    KT_CHECK_EQ(kuchi_fake.close_calls, 0);
    KT_CHECK_EQ(kuchi_fake.enter_alt_calls, 0);
    KT_CHECK_EQ(kuchi_fake.poll_calls, 0);
    KT_CHECK_EQ(kuchi_fake.nframes, 0);
    KT_CHECK(strstr(s.cap.err, "no controlling terminal") != NULL);
    KT_CHECK(strstr(s.cap.err, "kogatana: ") == s.cap.err);
    KT_CHECK_STR(s.cap.out, "");
    KT_CHECK_EQ(s.out_writes, 0);
}

/* v0.1.0 exited 3 here ("needs a terminal on both stdin and stdout"). The prompt now lives on
   the controlling terminal, so what stdin/stdout are is irrelevant: that was the point of
   Kuchi v0.2.0's KUCHI_OPEN_CONTROLLING_TTY. */
TEST(stdin_and_stdout_not_being_terminals_no_longer_matters)
{
    Sink s;

    kuchi_fake_reset();
    kuchi_fake.stdio_is_tty = 0;
    KT_CHECK_EQ(run(&s, "y", "Q?", NULL), 0);
    check_restored(&s);
    KT_CHECK_STR(s.cap.err, "");
    KT_CHECK_EQ(kuchi_fake.nframes, 1);
    kuchi_fake_reset();
    kuchi_fake.stdio_is_tty = 0;
    KT_CHECK_EQ(run(&s, "n", "Q?", NULL), 1);
    check_restored(&s);
}

TEST(opens_with_open_ex_and_only_the_controlling_tty_flag)
{
    Sink s;

    kuchi_fake_reset();
    KT_CHECK_EQ(run(&s, "y", "Q?", NULL), 0);
    KT_CHECK_EQ(kuchi_fake.open_ex_calls, 1);
    KT_CHECK_EQ(kuchi_fake.plain_open_calls, 0); /* never the stdin/stdout open */
    KT_CHECK_EQ(kuchi_fake.last_opts_null, 0);
    KT_CHECK_EQ(kuchi_fake.last_flags, KUCHI_OPEN_CONTROLLING_TTY); /* exactly this bit */
    KT_CHECK_EQ(kuchi_fake.last_in_fd, 0); /* the fd fields are unused: zero-initialised */
    KT_CHECK_EQ(kuchi_fake.last_out_fd, 0);
    KT_CHECK_EQ(kuchi_fake.controlling_opens, 1); /* the terminal used was the controlling one */
}

TEST(a_failed_open_never_falls_back_to_stdio)
{
    Sink s;

    kuchi_fake_reset();
    kuchi_fake.has_controlling_tty = 0;
    kuchi_fake.stdio_is_tty = 1; /* stdio would work with kuchi_open, but confirm must not try */
    KT_CHECK_EQ(run(&s, "y", "Q?", NULL), KOGATANA_EXIT_NO_TERMINAL);
    KT_CHECK_EQ(kuchi_fake.plain_open_calls, 0);
    KT_CHECK_EQ(kuchi_fake.open_calls, 1);
}

TEST(a_not_tty_error_from_open_ex_is_a_terminal_error_not_exit_3)
{
    Sink s;

    /* KUCHI_ERR_NOT_TTY is never returned for CONTROLLING_TTY (contract); if it ever were, it
       is an unexpected failure (4), not the "no controlling terminal" case (3). */
    kuchi_fake_reset();
    kuchi_fake.open_result = KUCHI_ERR_NOT_TTY;
    KT_CHECK_EQ(run(&s, "y", "Q?", NULL), KOGATANA_EXIT_ERROR);
    KT_CHECK(strstr(s.cap.err, "cannot open the terminal") != NULL);
    KT_CHECK(strstr(s.cap.err, "no controlling terminal") == NULL);
    KT_CHECK_EQ(kuchi_fake.close_calls, 0);
}

TEST(print_yes_writes_yes_after_the_terminal_is_restored)
{
    Sink s;

    kuchi_fake_reset();
    KT_CHECK_EQ(run_p(&s, "y", "Q?", NULL, 1), 0);
    check_restored_printed(&s, "yes\n");
    KT_CHECK_STR(s.cap.err, "");
    KT_CHECK_EQ(s.out_writes, 1);
    kuchi_fake_reset();
    KT_CHECK_EQ(run_p(&s, "enter", "Q?", "yes", 1), 0); /* Enter on the default counts too */
    check_restored_printed(&s, "yes\n");
}

TEST(print_no_writes_no_after_the_terminal_is_restored)
{
    Sink s;

    kuchi_fake_reset();
    KT_CHECK_EQ(run_p(&s, "N", "Q?", NULL, 1), 1);
    check_restored_printed(&s, "no\n");
    kuchi_fake_reset();
    KT_CHECK_EQ(run_p(&s, "enter", "Q?", "no", 1), 1);
    check_restored_printed(&s, "no\n");
}

TEST(print_writes_nothing_on_cancel)
{
    static const char *const keys[] = {"esc", "ctrl+c", "ctrl+d"};
    size_t i;

    for (i = 0; i < sizeof keys / sizeof keys[0]; i++) {
        Sink s;

        kuchi_fake_reset();
        KT_CHECK_EQ(run_p(&s, keys[i], "Q?", "yes", 1), 1);
        check_restored(&s); /* stdout empty, no write at all */
        KT_CHECK_STR(s.cap.err, "");
    }
}

TEST(print_writes_nothing_on_errors)
{
    Sink s;

    kuchi_fake_reset();
    kuchi_fake.has_controlling_tty = 0;
    KT_CHECK_EQ(run_p(&s, "y", "Q?", NULL, 1), KOGATANA_EXIT_NO_TERMINAL);
    KT_CHECK_EQ(s.out_writes, 0);
    kuchi_fake_reset();
    KT_CHECK_EQ(run_p(&s, NULL, "Q?", NULL, 1), KOGATANA_EXIT_ERROR); /* input closed */
    KT_CHECK_EQ(s.out_writes, 0);
    kuchi_fake_reset();
    kuchi_fake.enter_alt_result = KUCHI_ERR_IO;
    KT_CHECK_EQ(run_p(&s, "y", "Q?", NULL, 1), KOGATANA_EXIT_ERROR);
    KT_CHECK_EQ(s.out_writes, 0);
    kuchi_fake_reset();
    kuchi_fake.present_result = KUCHI_ERR_IO;
    KT_CHECK_EQ(run_p(&s, "y", "Q?", NULL, 1), KOGATANA_EXIT_ERROR);
    KT_CHECK_EQ(s.out_writes, 0);
    KT_CHECK_STR(s.cap.out, "");
}

TEST(print_does_not_change_what_is_drawn)
{
    Sink s;
    char plain[KF_FRAME_CAP];

    kuchi_fake_reset();
    KT_CHECK_EQ(run(&s, "y", "Same?", "no"), 0);
    snprintf(plain, sizeof plain, "%s", kuchi_fake_last_frame());
    kuchi_fake_reset();
    KT_CHECK_EQ(run_p(&s, "y", "Same?", "no", 1), 0);
    KT_CHECK_STR(kuchi_fake_last_frame(), plain);
    KT_CHECK_STR(plain, ESC "[2JSame? [y/N]");
}

TEST(without_print_stdout_stays_empty_for_every_answer)
{
    static const char *const keys[] = {"y", "n", "esc", "ctrl+c", "ctrl+d", "enter"};
    size_t i;

    for (i = 0; i < sizeof keys / sizeof keys[0]; i++) {
        Sink s;

        kuchi_fake_reset();
        (void)run(&s, keys[i], "Q?", "yes");
        KT_CHECK_STR(s.cap.out, "");
        KT_CHECK_EQ(s.out_writes, 0);
    }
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
    kuchi_fake.has_controlling_tty = 0;
    KT_CHECK_EQ(kogatana_confirm_run(NULL, NULL), KOGATANA_EXIT_ERROR);
    KT_CHECK_EQ(kogatana_run(3, argv, &none), KOGATANA_EXIT_NO_TERMINAL);
    KT_CHECK_EQ(kogatana_run(3, argv, NULL), KOGATANA_EXIT_NO_TERMINAL);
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
        KT_CASE(no_controlling_terminal_exits_3_without_touching_anything),
        KT_CASE(stdin_and_stdout_not_being_terminals_no_longer_matters),
        KT_CASE(opens_with_open_ex_and_only_the_controlling_tty_flag),
        KT_CASE(a_failed_open_never_falls_back_to_stdio),
        KT_CASE(a_not_tty_error_from_open_ex_is_a_terminal_error_not_exit_3),
        KT_CASE(print_yes_writes_yes_after_the_terminal_is_restored),
        KT_CASE(print_no_writes_no_after_the_terminal_is_restored),
        KT_CASE(print_writes_nothing_on_cancel),
        KT_CASE(print_writes_nothing_on_errors),
        KT_CASE(print_does_not_change_what_is_drawn),
        KT_CASE(without_print_stdout_stays_empty_for_every_answer),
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

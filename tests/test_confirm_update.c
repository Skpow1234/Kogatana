/* Unit tests: the confirm key -> decision state machine and the exit-code mapping. */
#include <kogatana/kogatana.h>

#include "fakes/kuchi_fake.h"
#include "kogatana_test.h"

static KuchiEvent key(KuchiKey k, unsigned mods)
{
    KuchiEvent ev;

    memset(&ev, 0, sizeof ev);
    ev.type = KUCHI_EVENT_KEY;
    ev.key = k;
    ev.mods = mods;
    return ev;
}

static KuchiEvent chr(unsigned cp, unsigned mods)
{
    KuchiEvent ev = key(KUCHI_KEY_CHAR, mods);

    ev.codepoint = cp;
    return ev;
}

static KogatanaDecision press(KogatanaConfirm *s, KuchiEvent ev)
{
    return kogatana_confirm_update(s, &ev);
}

static KogatanaConfirm fresh(KogatanaDefault def)
{
    KogatanaConfirm s;

    kogatana_confirm_init(&s, "Q?", def);
    return s;
}

TEST(init_starts_pending)
{
    KogatanaConfirm s;

    kogatana_confirm_init(&s, "Apply?", KOGATANA_DEFAULT_YES);
    KT_CHECK_EQ(s.decision, KOGATANA_DECISION_PENDING);
    KT_CHECK_EQ(s.def, KOGATANA_DEFAULT_YES);
    KT_CHECK_STR(s.prompt, "Apply?");
    kogatana_confirm_init(&s, NULL, KOGATANA_DEFAULT_NONE);
    KT_CHECK_STR(s.prompt, KOGATANA_DEFAULT_PROMPT);
}

TEST(y_means_yes_in_both_cases)
{
    KogatanaConfirm a = fresh(KOGATANA_DEFAULT_NONE);
    KogatanaConfirm b = fresh(KOGATANA_DEFAULT_NO);

    KT_CHECK_EQ(press(&a, chr('y', 0)), KOGATANA_DECISION_YES);
    KT_CHECK_EQ(press(&b, chr('Y', KUCHI_MOD_SHIFT)), KOGATANA_DECISION_YES);
}

TEST(n_means_no_in_both_cases)
{
    KogatanaConfirm a = fresh(KOGATANA_DEFAULT_NONE);
    KogatanaConfirm b = fresh(KOGATANA_DEFAULT_YES);

    KT_CHECK_EQ(press(&a, chr('n', 0)), KOGATANA_DECISION_NO);
    KT_CHECK_EQ(press(&b, chr('N', KUCHI_MOD_SHIFT)), KOGATANA_DECISION_NO);
}

TEST(enter_follows_the_default)
{
    KogatanaConfirm y = fresh(KOGATANA_DEFAULT_YES);
    KogatanaConfirm n = fresh(KOGATANA_DEFAULT_NO);

    KT_CHECK_EQ(press(&y, key(KUCHI_KEY_ENTER, 0)), KOGATANA_DECISION_YES);
    KT_CHECK_EQ(press(&n, key(KUCHI_KEY_ENTER, 0)), KOGATANA_DECISION_NO);
}

TEST(enter_without_default_keeps_waiting)
{
    KogatanaConfirm s = fresh(KOGATANA_DEFAULT_NONE);

    KT_CHECK_EQ(press(&s, key(KUCHI_KEY_ENTER, 0)), KOGATANA_DECISION_PENDING);
    KT_CHECK_EQ(press(&s, key(KUCHI_KEY_ENTER, 0)), KOGATANA_DECISION_PENDING);
    KT_CHECK_EQ(press(&s, chr('y', 0)), KOGATANA_DECISION_YES); /* still answerable */
}

TEST(esc_cancels)
{
    KogatanaConfirm a = fresh(KOGATANA_DEFAULT_YES);
    KogatanaConfirm b = fresh(KOGATANA_DEFAULT_NONE);

    KT_CHECK_EQ(press(&a, key(KUCHI_KEY_ESC, 0)), KOGATANA_DECISION_CANCEL);
    KT_CHECK_EQ(press(&b, key(KUCHI_KEY_ESC, 0)), KOGATANA_DECISION_CANCEL);
}

TEST(ctrl_c_cancels)
{
    KogatanaConfirm a = fresh(KOGATANA_DEFAULT_YES);
    KogatanaConfirm b = fresh(KOGATANA_DEFAULT_NONE);

    KT_CHECK_EQ(press(&a, chr('c', KUCHI_MOD_CTRL)), KOGATANA_DECISION_CANCEL);
    KT_CHECK_EQ(press(&b, chr('C', KUCHI_MOD_CTRL)), KOGATANA_DECISION_CANCEL);
}

TEST(ctrl_d_cancels)
{
    KogatanaConfirm s = fresh(KOGATANA_DEFAULT_NO);

    KT_CHECK_EQ(press(&s, chr('d', KUCHI_MOD_CTRL)), KOGATANA_DECISION_CANCEL);
}

TEST(other_ctrl_letters_are_ignored)
{
    KogatanaConfirm s = fresh(KOGATANA_DEFAULT_YES);

    KT_CHECK_EQ(press(&s, chr('y', KUCHI_MOD_CTRL)), KOGATANA_DECISION_PENDING);
    KT_CHECK_EQ(press(&s, chr('n', KUCHI_MOD_CTRL)), KOGATANA_DECISION_PENDING);
    KT_CHECK_EQ(press(&s, chr('z', KUCHI_MOD_CTRL)), KOGATANA_DECISION_PENDING);
}

TEST(alt_modified_letters_are_ignored)
{
    KogatanaConfirm s = fresh(KOGATANA_DEFAULT_NONE);

    KT_CHECK_EQ(press(&s, chr('y', KUCHI_MOD_ALT)), KOGATANA_DECISION_PENDING);
    KT_CHECK_EQ(press(&s, chr('n', KUCHI_MOD_ALT)), KOGATANA_DECISION_PENDING);
}

TEST(unrelated_keys_are_ignored)
{
    KogatanaConfirm s = fresh(KOGATANA_DEFAULT_YES);
    KuchiKey keys[] = {KUCHI_KEY_TAB, KUCHI_KEY_BACKSPACE, KUCHI_KEY_UP, KUCHI_KEY_DOWN,
                       KUCHI_KEY_LEFT, KUCHI_KEY_RIGHT, KUCHI_KEY_HOME, KUCHI_KEY_F1,
                       KUCHI_KEY_DELETE, KUCHI_KEY_NONE};
    size_t i;

    for (i = 0; i < sizeof keys / sizeof keys[0]; i++) {
        KT_CHECK_EQ(press(&s, key(keys[i], 0)), KOGATANA_DECISION_PENDING);
    }
    KT_CHECK_EQ(press(&s, chr('x', 0)), KOGATANA_DECISION_PENDING);
    KT_CHECK_EQ(press(&s, chr(' ', 0)), KOGATANA_DECISION_PENDING);
    KT_CHECK_EQ(press(&s, chr('1', 0)), KOGATANA_DECISION_PENDING);
}

TEST(non_ascii_codepoints_are_ignored)
{
    KogatanaConfirm s = fresh(KOGATANA_DEFAULT_NONE);

    KT_CHECK_EQ(press(&s, chr(0x3044, 0)), KOGATANA_DECISION_PENDING);    /* hiragana i */
    KT_CHECK_EQ(press(&s, chr(0xFFFD, 0)), KOGATANA_DECISION_PENDING);    /* malformed input */
    KT_CHECK_EQ(press(&s, chr(0x1F600, 0)), KOGATANA_DECISION_PENDING);
}

TEST(resize_does_not_decide)
{
    KogatanaConfirm s = fresh(KOGATANA_DEFAULT_YES);
    KuchiEvent ev;

    memset(&ev, 0, sizeof ev);
    ev.type = KUCHI_EVENT_RESIZE;
    ev.cols = 40;
    ev.rows = 10;
    KT_CHECK_EQ(kogatana_confirm_update(&s, &ev), KOGATANA_DECISION_PENDING);
    ev.type = KUCHI_EVENT_NONE;
    KT_CHECK_EQ(kogatana_confirm_update(&s, &ev), KOGATANA_DECISION_PENDING);
}

TEST(first_decision_is_final)
{
    KogatanaConfirm s = fresh(KOGATANA_DEFAULT_NONE);

    KT_CHECK_EQ(press(&s, chr('n', 0)), KOGATANA_DECISION_NO);
    KT_CHECK_EQ(press(&s, chr('y', 0)), KOGATANA_DECISION_NO);
    KT_CHECK_EQ(press(&s, key(KUCHI_KEY_ESC, 0)), KOGATANA_DECISION_NO);
    KT_CHECK_EQ(s.decision, KOGATANA_DECISION_NO);
}

TEST(null_arguments)
{
    KogatanaConfirm s = fresh(KOGATANA_DEFAULT_NONE);

    KT_CHECK_EQ(kogatana_confirm_update(NULL, NULL), KOGATANA_DECISION_PENDING);
    KT_CHECK_EQ(kogatana_confirm_update(&s, NULL), KOGATANA_DECISION_PENDING);
    kogatana_confirm_init(NULL, "x", KOGATANA_DEFAULT_NONE); /* must not crash */
}

TEST(a_realistic_key_sequence)
{
    KogatanaConfirm s = fresh(KOGATANA_DEFAULT_NO);

    KT_CHECK_EQ(press(&s, key(KUCHI_KEY_TAB, 0)), KOGATANA_DECISION_PENDING);
    KT_CHECK_EQ(press(&s, chr('q', 0)), KOGATANA_DECISION_PENDING);
    KT_CHECK_EQ(press(&s, chr('y', KUCHI_MOD_CTRL)), KOGATANA_DECISION_PENDING);
    KT_CHECK_EQ(press(&s, chr('Y', 0)), KOGATANA_DECISION_YES);
}

TEST(exit_code_mapping)
{
    KT_CHECK_EQ(kogatana_confirm_exit_code(KOGATANA_DECISION_YES), 0);
    KT_CHECK_EQ(kogatana_confirm_exit_code(KOGATANA_DECISION_NO), 1);
    KT_CHECK_EQ(kogatana_confirm_exit_code(KOGATANA_DECISION_CANCEL), 1);
    KT_CHECK_EQ(kogatana_confirm_exit_code(KOGATANA_DECISION_PENDING), KOGATANA_EXIT_ERROR);
    KT_CHECK_EQ(kogatana_confirm_exit_code((KogatanaDecision)99), KOGATANA_EXIT_ERROR);
}

TEST(exit_code_values_are_the_documented_ones)
{
    KT_CHECK_EQ(KOGATANA_EXIT_YES, 0);
    KT_CHECK_EQ(KOGATANA_EXIT_NO, 1);
    KT_CHECK_EQ(KOGATANA_EXIT_USAGE, 2);
    KT_CHECK_EQ(KOGATANA_EXIT_NO_TERMINAL, 3);
    KT_CHECK_EQ(KOGATANA_EXIT_ERROR, 4);
}

int main(int argc, char **argv)
{
    static const kt_case cases[] = {
        KT_CASE(init_starts_pending),
        KT_CASE(y_means_yes_in_both_cases),
        KT_CASE(n_means_no_in_both_cases),
        KT_CASE(enter_follows_the_default),
        KT_CASE(enter_without_default_keeps_waiting),
        KT_CASE(esc_cancels),
        KT_CASE(ctrl_c_cancels),
        KT_CASE(ctrl_d_cancels),
        KT_CASE(other_ctrl_letters_are_ignored),
        KT_CASE(alt_modified_letters_are_ignored),
        KT_CASE(unrelated_keys_are_ignored),
        KT_CASE(non_ascii_codepoints_are_ignored),
        KT_CASE(resize_does_not_decide),
        KT_CASE(first_decision_is_final),
        KT_CASE(null_arguments),
        KT_CASE(a_realistic_key_sequence),
        KT_CASE(exit_code_mapping),
        KT_CASE(exit_code_values_are_the_documented_ones),
    };
    return kt_main("test_confirm_update", cases, sizeof cases / sizeof cases[0], argc, argv);
}

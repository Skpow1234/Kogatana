/* Unit tests: command-line parsing (kogatana_parse_args). Pure; no terminal. */
#include <kogatana/kogatana.h>

#include "kogatana_test.h"

#include <stdlib.h>

#define ARGC(v) ((int)(sizeof (v) / sizeof (v)[0]))
#define PARSE(a, v) kogatana_parse_args(ARGC(v), (v), &(a))

TEST(positional_prompt)
{
    char *const v[] = {"kogatana", "confirm", "Apply changes?"};
    KogatanaArgs a;

    KT_CHECK_EQ(PARSE(a, v), KOGATANA_EXIT_YES);
    KT_CHECK_EQ(a.command, KOGATANA_CMD_CONFIRM);
    KT_CHECK_STR(a.prompt, "Apply changes?");
    KT_CHECK_EQ(a.def, KOGATANA_DEFAULT_NONE);
}

TEST(prompt_flag_forms)
{
    char *const v1[] = {"kogatana", "confirm", "--prompt", "A?"};
    char *const v2[] = {"kogatana", "confirm", "-p", "B?"};
    char *const v3[] = {"kogatana", "confirm", "--prompt=C?"};
    KogatanaArgs a;

    KT_CHECK_EQ(PARSE(a, v1), KOGATANA_EXIT_YES);
    KT_CHECK_STR(a.prompt, "A?");
    KT_CHECK_EQ(PARSE(a, v2), KOGATANA_EXIT_YES);
    KT_CHECK_STR(a.prompt, "B?");
    KT_CHECK_EQ(PARSE(a, v3), KOGATANA_EXIT_YES);
    KT_CHECK_STR(a.prompt, "C?");
}

TEST(no_prompt_uses_default_text)
{
    char *const v[] = {"kogatana", "confirm"};
    KogatanaArgs a;

    KT_CHECK_EQ(PARSE(a, v), KOGATANA_EXIT_YES);
    KT_CHECK_STR(a.prompt, KOGATANA_DEFAULT_PROMPT);
    KT_CHECK_STR(a.prompt, "Are you sure?");
}

TEST(default_values)
{
    char *const yes[] = {"kogatana", "confirm", "--default", "yes", "Q?"};
    char *const no[] = {"kogatana", "confirm", "-d", "no", "Q?"};
    char *const none[] = {"kogatana", "confirm", "--default=none", "Q?"};
    char *const eq[] = {"kogatana", "confirm", "--default=yes"};
    KogatanaArgs a;

    KT_CHECK_EQ(PARSE(a, yes), KOGATANA_EXIT_YES);
    KT_CHECK_EQ(a.def, KOGATANA_DEFAULT_YES);
    KT_CHECK_EQ(PARSE(a, no), KOGATANA_EXIT_YES);
    KT_CHECK_EQ(a.def, KOGATANA_DEFAULT_NO);
    KT_CHECK_EQ(PARSE(a, none), KOGATANA_EXIT_YES);
    KT_CHECK_EQ(a.def, KOGATANA_DEFAULT_NONE);
    KT_CHECK_EQ(PARSE(a, eq), KOGATANA_EXIT_YES);
    KT_CHECK_EQ(a.def, KOGATANA_DEFAULT_YES);
    KT_CHECK_STR(a.prompt, KOGATANA_DEFAULT_PROMPT);
}

TEST(default_invalid_value)
{
    char *const v[] = {"kogatana", "confirm", "--default", "maybe"};
    char *const upper[] = {"kogatana", "confirm", "--default=Yes"};
    KogatanaArgs a;

    KT_CHECK_EQ(PARSE(a, v), KOGATANA_EXIT_USAGE);
    KT_CHECK(strstr(a.error, "yes, no or none") != NULL);
    KT_CHECK(strstr(a.error, "maybe") != NULL);
    KT_CHECK_EQ(PARSE(a, upper), KOGATANA_EXIT_USAGE); /* values are case-sensitive */
}

TEST(missing_option_values)
{
    char *const p[] = {"kogatana", "confirm", "--prompt"};
    char *const d[] = {"kogatana", "confirm", "Q?", "-d"};
    KogatanaArgs a;

    KT_CHECK_EQ(PARSE(a, p), KOGATANA_EXIT_USAGE);
    KT_CHECK(strstr(a.error, "missing value") != NULL);
    KT_CHECK_EQ(PARSE(a, d), KOGATANA_EXIT_USAGE);
    KT_CHECK(strstr(a.error, "-d") != NULL);
}

TEST(duplicate_prompt_and_default)
{
    char *const two[] = {"kogatana", "confirm", "One?", "Two?"};
    char *const both[] = {"kogatana", "confirm", "--prompt", "One?", "Two?"};
    char *const flags[] = {"kogatana", "confirm", "-p", "One?", "--prompt=Two?"};
    char *const defs[] = {"kogatana", "confirm", "-d", "yes", "-d", "no"};
    KogatanaArgs a;

    KT_CHECK_EQ(PARSE(a, two), KOGATANA_EXIT_USAGE);
    KT_CHECK(strstr(a.error, "more than once") != NULL);
    KT_CHECK_EQ(PARSE(a, both), KOGATANA_EXIT_USAGE);
    KT_CHECK_EQ(PARSE(a, flags), KOGATANA_EXIT_USAGE);
    KT_CHECK_EQ(PARSE(a, defs), KOGATANA_EXIT_USAGE);
    KT_CHECK(strstr(a.error, "--default") != NULL);
}

TEST(unknown_option_and_command)
{
    char *const opt[] = {"kogatana", "confirm", "--bogus"};
    char *const cmd[] = {"kogatana", "frobnicate"};
    char *const top[] = {"kogatana", "--frob"};
    KogatanaArgs a;

    KT_CHECK_EQ(PARSE(a, opt), KOGATANA_EXIT_USAGE);
    KT_CHECK_STR(a.error, "unknown option: '--bogus'");
    KT_CHECK_EQ(PARSE(a, cmd), KOGATANA_EXIT_USAGE);
    KT_CHECK_STR(a.error, "unknown command: 'frobnicate'");
    KT_CHECK_EQ(PARSE(a, top), KOGATANA_EXIT_USAGE);
    KT_CHECK(strstr(a.error, "unknown option") != NULL);
}

TEST(future_commands_are_rejected_clearly)
{
    char *const choose[] = {"kogatana", "choose"};
    char *const input[] = {"kogatana", "input"};
    char *const style[] = {"kogatana", "style", "x"};
    KogatanaArgs a;

    KT_CHECK_EQ(PARSE(a, choose), KOGATANA_EXIT_USAGE);
    KT_CHECK(strstr(a.error, "not implemented") != NULL);
    KT_CHECK_EQ(PARSE(a, input), KOGATANA_EXIT_USAGE);
    KT_CHECK_EQ(PARSE(a, style), KOGATANA_EXIT_USAGE);
}

TEST(missing_command)
{
    char *const v[] = {"kogatana"};
    KogatanaArgs a;

    KT_CHECK_EQ(PARSE(a, v), KOGATANA_EXIT_USAGE);
    KT_CHECK(strstr(a.error, "missing command") != NULL);
}

TEST(help_and_version)
{
    char *const h1[] = {"kogatana", "--help"};
    char *const h2[] = {"kogatana", "-h"};
    char *const v1[] = {"kogatana", "--version"};
    char *const v2[] = {"kogatana", "-V"};
    KogatanaArgs a;

    KT_CHECK_EQ(PARSE(a, h1), KOGATANA_EXIT_YES);
    KT_CHECK_EQ(a.command, KOGATANA_CMD_HELP);
    KT_CHECK_EQ(a.help_topic, KOGATANA_CMD_NONE);
    KT_CHECK_EQ(PARSE(a, h2), KOGATANA_EXIT_YES);
    KT_CHECK_EQ(a.command, KOGATANA_CMD_HELP);
    KT_CHECK_EQ(PARSE(a, v1), KOGATANA_EXIT_YES);
    KT_CHECK_EQ(a.command, KOGATANA_CMD_VERSION);
    KT_CHECK_EQ(PARSE(a, v2), KOGATANA_EXIT_YES);
    KT_CHECK_EQ(a.command, KOGATANA_CMD_VERSION);
}

TEST(confirm_help_topic)
{
    char *const v[] = {"kogatana", "confirm", "--help"};
    char *const after_prompt[] = {"kogatana", "confirm", "Q?", "-h"};
    KogatanaArgs a;

    KT_CHECK_EQ(PARSE(a, v), KOGATANA_EXIT_YES);
    KT_CHECK_EQ(a.command, KOGATANA_CMD_HELP);
    KT_CHECK_EQ(a.help_topic, KOGATANA_CMD_CONFIRM);
    KT_CHECK_EQ(PARSE(a, after_prompt), KOGATANA_EXIT_YES);
    KT_CHECK_EQ(a.help_topic, KOGATANA_CMD_CONFIRM);
}

TEST(options_are_handled_left_to_right)
{
    char *const help_first[] = {"kogatana", "confirm", "--help", "--bogus"};
    char *const error_first[] = {"kogatana", "confirm", "--bogus", "--help"};
    KogatanaArgs a;

    KT_CHECK_EQ(PARSE(a, help_first), KOGATANA_EXIT_YES);
    KT_CHECK_EQ(a.command, KOGATANA_CMD_HELP);
    KT_CHECK_EQ(PARSE(a, error_first), KOGATANA_EXIT_USAGE);
}

TEST(double_dash_ends_options)
{
    char *const v[] = {"kogatana", "confirm", "--", "--not-an-option"};
    char *const none[] = {"kogatana", "confirm", "-d", "yes", "--"};
    KogatanaArgs a;

    KT_CHECK_EQ(PARSE(a, v), KOGATANA_EXIT_YES);
    KT_CHECK_STR(a.prompt, "--not-an-option");
    KT_CHECK_EQ(PARSE(a, none), KOGATANA_EXIT_YES);
    KT_CHECK_STR(a.prompt, KOGATANA_DEFAULT_PROMPT);
}

TEST(prompt_value_may_start_with_dash)
{
    char *const v[] = {"kogatana", "confirm", "--prompt", "--really?"};
    char *const single[] = {"kogatana", "confirm", "-"};
    KogatanaArgs a;

    KT_CHECK_EQ(PARSE(a, v), KOGATANA_EXIT_YES);
    KT_CHECK_STR(a.prompt, "--really?");
    KT_CHECK_EQ(PARSE(a, single), KOGATANA_EXIT_YES); /* a lone "-" is just text */
    KT_CHECK_STR(a.prompt, "-");
}

TEST(prompt_length_limit)
{
    static char exact[KOGATANA_PROMPT_MAX + 1];
    static char too_long[KOGATANA_PROMPT_MAX + 2];
    char *v1[3];
    char *v2[3];
    KogatanaArgs a;

    memset(exact, 'a', KOGATANA_PROMPT_MAX);
    memset(too_long, 'a', KOGATANA_PROMPT_MAX + 1);
    v1[0] = "kogatana";
    v1[1] = "confirm";
    v1[2] = exact;
    v2[0] = "kogatana";
    v2[1] = "confirm";
    v2[2] = too_long;
    KT_CHECK_EQ(kogatana_parse_args(3, v1, &a), KOGATANA_EXIT_YES);
    KT_CHECK(a.prompt == exact);
    KT_CHECK_EQ(kogatana_parse_args(3, v2, &a), KOGATANA_EXIT_USAGE);
    KT_CHECK(strstr(a.error, "longer than 1024") != NULL);
}

TEST(empty_prompt_is_allowed)
{
    char *const v[] = {"kogatana", "confirm", ""};
    KogatanaArgs a;

    KT_CHECK_EQ(PARSE(a, v), KOGATANA_EXIT_YES);
    KT_CHECK_STR(a.prompt, "");
}

TEST(error_text_is_sanitized_and_bounded)
{
    char *const esc[] = {"kogatana", "confirm", "--\x1b[31mred"};
    static char big[400];
    char *v[3];
    KogatanaArgs a;

    KT_CHECK_EQ(PARSE(a, esc), KOGATANA_EXIT_USAGE);
    KT_CHECK(strchr(a.error, '\x1b') == NULL);
    KT_CHECK(strstr(a.error, "[31mred") != NULL);

    memset(big, 'x', sizeof big - 1);
    big[0] = '-';
    v[0] = "kogatana";
    v[1] = "confirm";
    v[2] = big;
    KT_CHECK_EQ(kogatana_parse_args(3, v, &a), KOGATANA_EXIT_USAGE);
    KT_CHECK(strlen(a.error) < sizeof a.error);
    KT_CHECK(strstr(a.error, "...") != NULL);
}

TEST(reparse_resets_previous_result)
{
    char *const bad[] = {"kogatana", "confirm", "--bogus"};
    char *const good[] = {"kogatana", "confirm", "Q?"};
    KogatanaArgs a;

    KT_CHECK_EQ(PARSE(a, bad), KOGATANA_EXIT_USAGE);
    KT_CHECK_EQ(PARSE(a, good), KOGATANA_EXIT_YES);
    KT_CHECK_STR(a.error, "");
    KT_CHECK_EQ(a.def, KOGATANA_DEFAULT_NONE);
}

TEST(invalid_arguments_to_the_parser)
{
    char *const v[] = {"kogatana", "confirm"};
    char *const null_arg[] = {"kogatana", "confirm", NULL};
    KogatanaArgs a;

    KT_CHECK_EQ(kogatana_parse_args(2, v, NULL), KOGATANA_EXIT_USAGE);
    KT_CHECK_EQ(kogatana_parse_args(0, v, &a), KOGATANA_EXIT_USAGE);
    KT_CHECK_EQ(kogatana_parse_args(2, NULL, &a), KOGATANA_EXIT_USAGE);
    KT_CHECK_EQ(kogatana_parse_args(3, null_arg, &a), KOGATANA_EXIT_USAGE);
}

TEST(print_is_off_by_default)
{
    char *const v[] = {"kogatana", "confirm", "Q?"};
    char *const bare[] = {"kogatana", "confirm"};
    KogatanaArgs a;

    KT_CHECK_EQ(PARSE(a, v), KOGATANA_EXIT_YES);
    KT_CHECK_EQ(a.print, 0);
    KT_CHECK_EQ(PARSE(a, bare), KOGATANA_EXIT_YES);
    KT_CHECK_EQ(a.print, 0);
}

TEST(print_flag_is_accepted_anywhere)
{
    char *const first[] = {"kogatana", "confirm", "--print", "Sure?"};
    char *const last[] = {"kogatana", "confirm", "Sure?", "--print"};
    char *const mixed[] = {"kogatana", "confirm", "-d", "yes", "--print", "-p", "Sure?"};
    char *const alone[] = {"kogatana", "confirm", "--print"};
    KogatanaArgs a;

    KT_CHECK_EQ(PARSE(a, first), KOGATANA_EXIT_YES);
    KT_CHECK_EQ(a.print, 1);
    KT_CHECK_STR(a.prompt, "Sure?");
    KT_CHECK_EQ(PARSE(a, last), KOGATANA_EXIT_YES);
    KT_CHECK_EQ(a.print, 1);
    KT_CHECK_STR(a.prompt, "Sure?");
    KT_CHECK_EQ(PARSE(a, mixed), KOGATANA_EXIT_YES);
    KT_CHECK_EQ(a.print, 1);
    KT_CHECK_EQ(a.def, KOGATANA_DEFAULT_YES);
    KT_CHECK_STR(a.prompt, "Sure?");
    KT_CHECK_EQ(PARSE(a, alone), KOGATANA_EXIT_YES);
    KT_CHECK_EQ(a.print, 1);
    KT_CHECK_STR(a.prompt, KOGATANA_DEFAULT_PROMPT);
}

TEST(print_flag_may_be_repeated)
{
    char *const v[] = {"kogatana", "confirm", "--print", "--print", "Q?"};
    KogatanaArgs a;

    KT_CHECK_EQ(PARSE(a, v), KOGATANA_EXIT_YES);
    KT_CHECK_EQ(a.print, 1);
}

TEST(print_takes_no_value_and_has_no_abbreviation)
{
    char *const eq[] = {"kogatana", "confirm", "--print=yes", "Q?"};
    char *const abbrev[] = {"kogatana", "confirm", "--pri", "Q?"};
    char *const upper[] = {"kogatana", "confirm", "--PRINT", "Q?"};
    char *const short_opt[] = {"kogatana", "confirm", "-P", "Q?"};
    KogatanaArgs a;

    KT_CHECK_EQ(PARSE(a, eq), KOGATANA_EXIT_USAGE);
    KT_CHECK_STR(a.error, "unknown option: '--print=yes'");
    KT_CHECK_EQ(PARSE(a, abbrev), KOGATANA_EXIT_USAGE);
    KT_CHECK_EQ(PARSE(a, upper), KOGATANA_EXIT_USAGE);
    KT_CHECK_EQ(PARSE(a, short_opt), KOGATANA_EXIT_USAGE);
}

TEST(print_as_text_after_double_dash_or_as_an_option_value)
{
    char *const dd[] = {"kogatana", "confirm", "--", "--print"};
    char *const val[] = {"kogatana", "confirm", "--prompt", "--print"};
    KogatanaArgs a;

    KT_CHECK_EQ(PARSE(a, dd), KOGATANA_EXIT_YES);
    KT_CHECK_EQ(a.print, 0); /* just the prompt text */
    KT_CHECK_STR(a.prompt, "--print");
    KT_CHECK_EQ(PARSE(a, val), KOGATANA_EXIT_YES);
    KT_CHECK_EQ(a.print, 0); /* consumed as the --prompt value, like every option value */
    KT_CHECK_STR(a.prompt, "--print");
}

TEST(print_does_not_hide_other_errors_or_help)
{
    char *const dup[] = {"kogatana", "confirm", "--print", "One?", "Two?"};
    char *const help[] = {"kogatana", "confirm", "--print", "--help"};
    char *const bad[] = {"kogatana", "confirm", "--print", "--default=maybe"};
    KogatanaArgs a;

    KT_CHECK_EQ(PARSE(a, dup), KOGATANA_EXIT_USAGE);
    KT_CHECK_EQ(PARSE(a, help), KOGATANA_EXIT_YES);
    KT_CHECK_EQ(a.command, KOGATANA_CMD_HELP);
    KT_CHECK_EQ(PARSE(a, bad), KOGATANA_EXIT_USAGE);
}

TEST(reparse_resets_print)
{
    char *const with[] = {"kogatana", "confirm", "--print"};
    char *const without[] = {"kogatana", "confirm"};
    KogatanaArgs a;

    KT_CHECK_EQ(PARSE(a, with), KOGATANA_EXIT_YES);
    KT_CHECK_EQ(a.print, 1);
    KT_CHECK_EQ(PARSE(a, without), KOGATANA_EXIT_YES);
    KT_CHECK_EQ(a.print, 0);
}

int main(int argc, char **argv)
{
    static const kt_case cases[] = {
        KT_CASE(positional_prompt),
        KT_CASE(prompt_flag_forms),
        KT_CASE(no_prompt_uses_default_text),
        KT_CASE(default_values),
        KT_CASE(default_invalid_value),
        KT_CASE(missing_option_values),
        KT_CASE(duplicate_prompt_and_default),
        KT_CASE(unknown_option_and_command),
        KT_CASE(future_commands_are_rejected_clearly),
        KT_CASE(missing_command),
        KT_CASE(help_and_version),
        KT_CASE(confirm_help_topic),
        KT_CASE(options_are_handled_left_to_right),
        KT_CASE(double_dash_ends_options),
        KT_CASE(prompt_value_may_start_with_dash),
        KT_CASE(prompt_length_limit),
        KT_CASE(empty_prompt_is_allowed),
        KT_CASE(error_text_is_sanitized_and_bounded),
        KT_CASE(reparse_resets_previous_result),
        KT_CASE(invalid_arguments_to_the_parser),
        KT_CASE(print_is_off_by_default),
        KT_CASE(print_flag_is_accepted_anywhere),
        KT_CASE(print_flag_may_be_repeated),
        KT_CASE(print_takes_no_value_and_has_no_abbreviation),
        KT_CASE(print_as_text_after_double_dash_or_as_an_option_value),
        KT_CASE(print_does_not_hide_other_errors_or_help),
        KT_CASE(reparse_resets_print),
    };
    return kt_main("test_args", cases, sizeof cases / sizeof cases[0], argc, argv);
}

/* Unit tests: the dispatcher (help, version, usage errors) and the version macros. */
#include <kogatana/kogatana.h>

#include "fakes/kuchi_fake.h"
#include "kogatana_test.h"

#define RUN(cap, argv) run_argv((int)(sizeof (argv) / sizeof (argv)[0]), (argv), (cap))

static int run_argv(int argc, char *const *argv, KtCapture *cap)
{
    KogatanaIo io = kt_io(cap);

    kuchi_fake_reset();
    return kogatana_run(argc, argv, &io);
}

TEST(version_flag_prints_one_line_on_stdout)
{
    char *const v[] = {"kogatana", "--version"};
    KtCapture c;

    KT_CHECK_EQ(RUN(&c, v), 0);
    KT_CHECK_STR(c.out, "kogatana " KOGATANA_VERSION_STRING "\n");
    KT_CHECK_STR(c.err, "");
    KT_CHECK_EQ(kuchi_fake.open_calls, 0); /* no terminal needed */
}

TEST(short_version_flag_matches)
{
    char *const v[] = {"kogatana", "-V"};
    KtCapture c;

    KT_CHECK_EQ(RUN(&c, v), 0);
    KT_CHECK_STR(c.out, "kogatana " KOGATANA_VERSION_STRING "\n");
}

TEST(version_macros_match_the_build)
{
    KT_CHECK_EQ(KOGATANA_VERSION_MAJOR, KOGATANA_EXPECT_MAJOR);
    KT_CHECK_EQ(KOGATANA_VERSION_MINOR, KOGATANA_EXPECT_MINOR);
    KT_CHECK_EQ(KOGATANA_VERSION_PATCH, KOGATANA_EXPECT_PATCH);
    KT_CHECK_STR(KOGATANA_VERSION_STRING, KOGATANA_STR(KOGATANA_EXPECT_MAJOR) "."
                 KOGATANA_STR(KOGATANA_EXPECT_MINOR) "." KOGATANA_STR(KOGATANA_EXPECT_PATCH));
}

TEST(upstream_headers_are_at_least_the_required_versions)
{
    /* docs/relations.md: Kuchi >= v0.1.0, Irodori >= v0.2.0 (truncate, degrade) */
    KT_CHECK(KUCHI_VERSION_MAJOR > 0 || KUCHI_VERSION_MINOR >= 1);
    KT_CHECK(IRODORI_VERSION_MAJOR > 0 || IRODORI_VERSION_MINOR >= 2);
}

TEST(help_goes_to_stdout_and_exits_0)
{
    char *const v[] = {"kogatana", "--help"};
    KtCapture c;

    KT_CHECK_EQ(RUN(&c, v), 0);
    KT_CHECK(strstr(c.out, "Usage: kogatana <command>") != NULL);
    KT_CHECK(strstr(c.out, "confirm") != NULL);
    KT_CHECK_STR(c.err, "");
    KT_CHECK_EQ(kuchi_fake.open_calls, 0);
}

TEST(confirm_help_documents_keys_and_exit_codes)
{
    char *const v[] = {"kogatana", "confirm", "--help"};
    KtCapture c;

    KT_CHECK_EQ(RUN(&c, v), 0);
    KT_CHECK(strstr(c.out, "Usage: kogatana confirm") != NULL);
    KT_CHECK(strstr(c.out, "--prompt") != NULL);
    KT_CHECK(strstr(c.out, "--default yes|no|none") != NULL);
    KT_CHECK(strstr(c.out, "0  yes") != NULL);
    KT_CHECK(strstr(c.out, "1  no, or cancelled") != NULL);
    KT_CHECK(strstr(c.out, "2  usage error") != NULL);
    KT_CHECK(strstr(c.out, "3  no terminal") != NULL);
    KT_CHECK(strstr(c.out, "4  terminal error") != NULL);
    KT_CHECK(strstr(c.out, "Are you sure?") != NULL);
    KT_CHECK_STR(c.err, "");
    KT_CHECK_EQ(kuchi_fake.open_calls, 0);
}

TEST(help_text_by_topic)
{
    KT_CHECK(kogatana_help_text(KOGATANA_CMD_CONFIRM) != kogatana_help_text(KOGATANA_CMD_NONE));
    KT_CHECK(strstr(kogatana_help_text(KOGATANA_CMD_NONE), "--version") != NULL);
    KT_CHECK(kogatana_help_text(KOGATANA_CMD_VERSION) == kogatana_help_text(KOGATANA_CMD_NONE));
}

TEST(no_command_is_a_usage_error_on_stderr)
{
    char *const v[] = {"kogatana"};
    KtCapture c;

    KT_CHECK_EQ(RUN(&c, v), KOGATANA_EXIT_USAGE);
    KT_CHECK_STR(c.out, "");
    KT_CHECK(strstr(c.err, "kogatana: missing command") != NULL);
    KT_CHECK(strstr(c.err, "Try 'kogatana --help'") != NULL);
    KT_CHECK_EQ(kuchi_fake.open_calls, 0);
}

TEST(unknown_option_is_a_usage_error_and_never_opens_the_terminal)
{
    char *const v[] = {"kogatana", "confirm", "--wat", "Q?"};
    KtCapture c;

    KT_CHECK_EQ(RUN(&c, v), 2);
    KT_CHECK_STR(c.out, "");
    KT_CHECK(strstr(c.err, "unknown option: '--wat'") != NULL);
    KT_CHECK_EQ(kuchi_fake.open_calls, 0);
}

TEST(bad_default_value_is_a_usage_error)
{
    char *const v[] = {"kogatana", "confirm", "--default=maybe"};
    KtCapture c;

    KT_CHECK_EQ(RUN(&c, v), 2);
    KT_CHECK(strstr(c.err, "yes, no or none") != NULL);
    KT_CHECK_EQ(kuchi_fake.open_calls, 0);
}

TEST(future_commands_exit_2_with_a_clear_message)
{
    char *const v[] = {"kogatana", "choose", "--item", "a"};
    KtCapture c;

    KT_CHECK_EQ(RUN(&c, v), 2);
    KT_CHECK(strstr(c.err, "not implemented yet: 'choose'") != NULL);
}

TEST(error_output_is_a_single_clean_message)
{
    char *const v[] = {"kogatana", "bogus\x1b[31m"};
    KtCapture c;

    KT_CHECK_EQ(RUN(&c, v), 2);
    KT_CHECK(strchr(c.err, '\x1b') == NULL);
    KT_CHECK(strstr(c.err, "unknown command") != NULL);
}

int main(int argc, char **argv)
{
    static const kt_case cases[] = {
        KT_CASE(version_flag_prints_one_line_on_stdout),
        KT_CASE(short_version_flag_matches),
        KT_CASE(version_macros_match_the_build),
        KT_CASE(upstream_headers_are_at_least_the_required_versions),
        KT_CASE(help_goes_to_stdout_and_exits_0),
        KT_CASE(confirm_help_documents_keys_and_exit_codes),
        KT_CASE(help_text_by_topic),
        KT_CASE(no_command_is_a_usage_error_on_stderr),
        KT_CASE(unknown_option_is_a_usage_error_and_never_opens_the_terminal),
        KT_CASE(bad_default_value_is_a_usage_error),
        KT_CASE(future_commands_exit_2_with_a_clear_message),
        KT_CASE(error_output_is_a_single_clean_message),
    };
    return kt_main("test_run", cases, sizeof cases / sizeof cases[0], argc, argv);
}

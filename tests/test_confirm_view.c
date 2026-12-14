/* Unit tests: the confirm view (golden frames at every color level, clipping, sanitizing). */
#include <kogatana/kogatana.h>

#include "kogatana_test.h"

#define CLR ESC "[2J"
#define BOLD ESC "[1m"
#define DIM ESC "[2m"
#define OFF ESC "[0m"

/* Build the frame for `prompt`; returns buf ("<error>" if the view failed). */
static const char *V(char *buf, size_t cap, const char *prompt, KogatanaDefault def, int cols,
                     irodori_color_level level)
{
    KogatanaConfirm s;
    int n;

    kogatana_confirm_init(&s, prompt, def);
    n = kogatana_confirm_view(buf, cap, &s, cols, level);
    if (n < 0) {
        KT_CHECK(n >= 0);
        return "<error>";
    }
    KT_CHECK_EQ((size_t)n, strlen(buf));
    return buf;
}

/* Width in columns of the frame without the leading clear sequence (SGR counts as 0). */
static int frame_width(const char *frame)
{
    return irodori_width(frame, IRODORI_NPOS);
}

TEST(golden_color_none)
{
    char b[512];

    KT_CHECK_STR(V(b, sizeof b, "Apply changes?", KOGATANA_DEFAULT_NONE, 80, IRODORI_COLOR_NONE),
                 CLR "Apply changes? [y/n]");
}

TEST(golden_color_none_default_yes_and_no)
{
    char b[512];

    KT_CHECK_STR(V(b, sizeof b, "Go?", KOGATANA_DEFAULT_YES, 80, IRODORI_COLOR_NONE),
                 CLR "Go? [Y/n]");
    KT_CHECK_STR(V(b, sizeof b, "Go?", KOGATANA_DEFAULT_NO, 80, IRODORI_COLOR_NONE),
                 CLR "Go? [y/N]");
}

TEST(golden_color_16)
{
    char b[512];

    KT_CHECK_STR(V(b, sizeof b, "Apply changes?", KOGATANA_DEFAULT_NONE, 80, IRODORI_COLOR_16),
                 CLR BOLD "Apply changes?" OFF " "
                 DIM "[" OFF ESC "[36my" OFF DIM "/" OFF ESC "[36mn" OFF DIM "]" OFF);
}

TEST(golden_color_16_default_yes_is_bold_accent)
{
    char b[512];

    KT_CHECK_STR(V(b, sizeof b, "Go?", KOGATANA_DEFAULT_YES, 80, IRODORI_COLOR_16),
                 CLR BOLD "Go?" OFF " "
                 DIM "[" OFF ESC "[1;36mY" OFF DIM "/" OFF ESC "[36mn" OFF DIM "]" OFF);
}

TEST(golden_color_256)
{
    char b[512];

    KT_CHECK_STR(V(b, sizeof b, "Go?", KOGATANA_DEFAULT_NO, 80, IRODORI_COLOR_256),
                 CLR BOLD "Go?" OFF " "
                 DIM "[" OFF ESC "[38;5;74my" OFF DIM "/" OFF ESC "[1;38;5;74mN" OFF DIM "]" OFF);
}

TEST(golden_color_truecolor)
{
    char b[512];

    KT_CHECK_STR(V(b, sizeof b, "Go?", KOGATANA_DEFAULT_YES, 80, IRODORI_COLOR_TRUE),
                 CLR BOLD "Go?" OFF " "
                 DIM "[" OFF ESC "[1;38;2;86;182;194mY" OFF DIM "/" OFF
                 ESC "[38;2;86;182;194mn" OFF DIM "]" OFF);
}

TEST(color_none_emits_no_style_sequences)
{
    char b[512];
    KogatanaDefault defs[] = {KOGATANA_DEFAULT_NONE, KOGATANA_DEFAULT_YES, KOGATANA_DEFAULT_NO};
    size_t i;

    for (i = 0; i < 3; i++) {
        const char *f = V(b, sizeof b, "Plain?", defs[i], 80, IRODORI_COLOR_NONE);

        KT_CHECK(strncmp(f, CLR, 4) == 0);
        KT_CHECK(strchr(f + 4, '\x1b') == NULL); /* only the clear sequence has an ESC */
    }
}

TEST(long_prompt_is_clipped_with_an_ellipsis)
{
    char b[512];
    const char *p = "abcdefghijklmnopqrstuvwxyz0123456789ABCD";

    /* 20 columns: 5 for "[y/n]", 1 space, 14 for the prompt = 13 characters + "..." (U+2026) */
    KT_CHECK_STR(V(b, sizeof b, p, KOGATANA_DEFAULT_NONE, 20, IRODORI_COLOR_NONE),
                 CLR "abcdefghijklm\xE2\x80\xA6 [y/n]");
    KT_CHECK_EQ(frame_width(b), 20);
}

TEST(prompt_that_exactly_fits_is_not_clipped)
{
    char b[512];

    KT_CHECK_STR(V(b, sizeof b, "abcdefghijklmn", KOGATANA_DEFAULT_NONE, 20, IRODORI_COLOR_NONE),
                 CLR "abcdefghijklmn [y/n]"); /* 14 columns, exactly the room available */
    KT_CHECK_STR(V(b, sizeof b, "abcdefghijklmno", KOGATANA_DEFAULT_NONE, 20, IRODORI_COLOR_NONE),
                 CLR "abcdefghijklm\xE2\x80\xA6 [y/n]"); /* one column too many */
}

TEST(wide_characters_are_never_split)
{
    char b[512];

    /* 9 CJK characters = 18 columns; 14 columns -> room for 8 -> 7 for text + the ellipsis */
    KT_CHECK_STR(V(b, sizeof b, "\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E"
                                "\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E",
                   KOGATANA_DEFAULT_NONE, 14, IRODORI_COLOR_NONE),
                 CLR "\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E\xE2\x80\xA6 [y/n]");
    KT_CHECK(frame_width(b) <= 14);
    /* "a" + wide char needs 3 columns; with 2 available only "a" + ellipsis fits */
    KT_CHECK_STR(V(b, sizeof b, "a\xE6\x97\xA5xyz", KOGATANA_DEFAULT_NONE, 8, IRODORI_COLOR_NONE),
                 CLR "a\xE2\x80\xA6 [y/n]");
}

TEST(combining_marks_stay_with_their_base)
{
    char b[512];

    /* "abcde" + U+0301 is 5 columns, which fits the 14 available: nothing is cut */
    KT_CHECK_STR(V(b, sizeof b, "abcde\xCC\x81", KOGATANA_DEFAULT_NONE, 20, IRODORI_COLOR_NONE),
                 CLR "abcde\xCC\x81 [y/n]");
}

TEST(width_never_exceeds_the_terminal)
{
    char b[512];
    const char *prompts[] = {"short?", "a considerably longer question for a narrow terminal?",
                             "\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E\xE3\x81\xAE\xE8\xB3\xAA\xE5\x95\x8F",
                             ""};
    int level, cols;
    size_t i;

    for (level = IRODORI_COLOR_NONE; level <= IRODORI_COLOR_TRUE; level++) {
        for (i = 0; i < sizeof prompts / sizeof prompts[0]; i++) {
            for (cols = 1; cols <= 80; cols++) {
                const char *f = V(b, sizeof b, prompts[i], KOGATANA_DEFAULT_YES, cols,
                                  (irodori_color_level)level);

                if (frame_width(f) > cols) {
                    KT_CHECK(frame_width(f) <= cols);
                    fprintf(stderr, "   level %d prompt %u cols %d width %d\n", level,
                            (unsigned)i, cols, frame_width(f));
                    return;
                }
            }
        }
    }
}

TEST(very_narrow_terminal_shows_the_hint_only)
{
    char b[512];

    KT_CHECK_STR(V(b, sizeof b, "Go?", KOGATANA_DEFAULT_NONE, 6, IRODORI_COLOR_NONE),
                 CLR "[y/n]");
    KT_CHECK_STR(V(b, sizeof b, "Go?", KOGATANA_DEFAULT_YES, 3, IRODORI_COLOR_16), CLR "[Y/");
    KT_CHECK_STR(V(b, sizeof b, "Go?", KOGATANA_DEFAULT_NONE, 1, IRODORI_COLOR_TRUE), CLR "[");
}

TEST(empty_prompt_shows_only_the_hint)
{
    char b[512];

    KT_CHECK_STR(V(b, sizeof b, "", KOGATANA_DEFAULT_NO, 80, IRODORI_COLOR_NONE), CLR "[y/N]");
}

TEST(unknown_width_means_80_columns)
{
    char b[512];
    char long_prompt[121];

    memset(long_prompt, 'x', 120);
    long_prompt[120] = '\0';
    (void)V(b, sizeof b, long_prompt, KOGATANA_DEFAULT_NONE, 0, IRODORI_COLOR_NONE);
    KT_CHECK_EQ(frame_width(b), 80);
    (void)V(b, sizeof b, long_prompt, KOGATANA_DEFAULT_NONE, -5, IRODORI_COLOR_NONE);
    KT_CHECK_EQ(frame_width(b), 80);
}

TEST(resize_changes_the_clipping)
{
    char wide[512];
    char narrow[512];
    const char *p = "Do you really want to delete everything?";

    (void)V(wide, sizeof wide, p, KOGATANA_DEFAULT_NONE, 80, IRODORI_COLOR_NONE);
    (void)V(narrow, sizeof narrow, p, KOGATANA_DEFAULT_NONE, 24, IRODORI_COLOR_NONE);
    KT_CHECK_STR(wide, CLR "Do you really want to delete everything? [y/n]");
    KT_CHECK_STR(narrow, CLR "Do you really wan\xE2\x80\xA6 [y/n]");
}

TEST(control_characters_in_the_prompt_are_neutralised)
{
    char b[512];

    KT_CHECK_STR(V(b, sizeof b, "a\x1b[31mb\nc\rd\x07", KOGATANA_DEFAULT_NONE, 80,
                   IRODORI_COLOR_NONE),
                 CLR "a [31mb c d  [y/n]");
    /* C1 control U+009B (an 8-bit CSI) and DEL */
    KT_CHECK_STR(V(b, sizeof b, "x\xC2\x9B" "31m\x7F", KOGATANA_DEFAULT_NONE, 80,
                   IRODORI_COLOR_NONE),
                 CLR "x 31m  [y/n]");
}

TEST(invalid_utf8_in_the_prompt_is_replaced)
{
    char b[512];

    KT_CHECK_STR(V(b, sizeof b, "a\xFF" "b\xC3", KOGATANA_DEFAULT_NONE, 80, IRODORI_COLOR_NONE),
                 CLR "a\xEF\xBF\xBD" "b\xEF\xBF\xBD [y/n]");
}

TEST(longest_allowed_prompt_fits_the_frame_buffer)
{
    char frame[KOGATANA_VIEW_MAX];
    char prompt[KOGATANA_PROMPT_MAX + 1];
    KogatanaConfirm s;
    int n;

    memset(prompt, '\xFF', KOGATANA_PROMPT_MAX); /* worst case: each byte becomes 3 bytes */
    prompt[KOGATANA_PROMPT_MAX] = '\0';
    kogatana_confirm_init(&s, prompt, KOGATANA_DEFAULT_YES);
    n = kogatana_confirm_view(frame, sizeof frame, &s, 200, IRODORI_COLOR_TRUE);
    KT_CHECK(n > 0);
    KT_CHECK(frame_width(frame) <= 200);
    memset(prompt, 'x', KOGATANA_PROMPT_MAX);
    n = kogatana_confirm_view(frame, sizeof frame, &s, 5000, IRODORI_COLOR_TRUE);
    KT_CHECK(n > 0);
    KT_CHECK((size_t)n < sizeof frame);
}

TEST(small_buffer_is_all_or_nothing)
{
    char b[512];
    char small[128];
    KogatanaConfirm s;
    int need, i;

    kogatana_confirm_init(&s, "Go?", KOGATANA_DEFAULT_NONE);
    need = kogatana_confirm_view(b, sizeof b, &s, 80, IRODORI_COLOR_16);
    KT_CHECK(need > 0 && (size_t)need + 1 <= sizeof small);
    KT_CHECK_EQ(kogatana_confirm_view(small, (size_t)need + 1, &s, 80, IRODORI_COLOR_16), need);
    for (i = 1; i <= need; i++) { /* one byte short, and every size below it */
        memset(small, 'z', sizeof small);
        KT_CHECK(kogatana_confirm_view(small, (size_t)i, &s, 80, IRODORI_COLOR_16) < 0);
        KT_CHECK_EQ(small[0], '\0'); /* nothing partial is left behind */
    }
}

TEST(invalid_arguments)
{
    char b[64];
    KogatanaConfirm s;

    kogatana_confirm_init(&s, "Go?", KOGATANA_DEFAULT_NONE);
    KT_CHECK(kogatana_confirm_view(NULL, 64, &s, 80, IRODORI_COLOR_NONE) < 0);
    KT_CHECK(kogatana_confirm_view(b, 0, &s, 80, IRODORI_COLOR_NONE) < 0);
    KT_CHECK(kogatana_confirm_view(b, sizeof b, NULL, 80, IRODORI_COLOR_NONE) < 0);
    KT_CHECK(kogatana_confirm_view(b, sizeof b, &s, 80, (irodori_color_level)42) < 0);
    KT_CHECK_STR(b, "");
}

TEST(view_is_stable_across_repeated_calls)
{
    char a[512];
    char b[512];
    KogatanaConfirm s;

    kogatana_confirm_init(&s, "Again?", KOGATANA_DEFAULT_YES);
    KT_CHECK(kogatana_confirm_view(a, sizeof a, &s, 80, IRODORI_COLOR_256) > 0);
    KT_CHECK(kogatana_confirm_view(b, sizeof b, &s, 80, IRODORI_COLOR_256) > 0);
    KT_CHECK_STR(a, b);
}

TEST(color_level_mapping)
{
    KT_CHECK_EQ(kogatana_color_level(KUCHI_COLOR_NONE), IRODORI_COLOR_NONE);
    KT_CHECK_EQ(kogatana_color_level(KUCHI_COLOR_16), IRODORI_COLOR_16);
    KT_CHECK_EQ(kogatana_color_level(KUCHI_COLOR_256), IRODORI_COLOR_256);
    KT_CHECK_EQ(kogatana_color_level(KUCHI_COLOR_TRUE), IRODORI_COLOR_TRUE);
    KT_CHECK_EQ(kogatana_color_level((KuchiColorLevel)77), IRODORI_COLOR_NONE);
}

TEST(sanitize_boundaries)
{
    char b[8];

    KT_CHECK_EQ(kogatana_sanitize(b, sizeof b, "abc"), 3);
    KT_CHECK_STR(b, "abc");
    KT_CHECK_EQ(kogatana_sanitize(b, sizeof b, NULL), 0);
    KT_CHECK_STR(b, "");
    /* never splits a multibyte character: "i" (3 bytes) does not fit in 3 bytes + NUL */
    KT_CHECK_EQ(kogatana_sanitize(b, 4, "ab\xE3\x81\x84"), 2);
    KT_CHECK_STR(b, "ab");
    KT_CHECK_EQ(kogatana_sanitize(b, 1, "abc"), 0);
    KT_CHECK_STR(b, "");
    KT_CHECK_EQ(kogatana_sanitize(NULL, 4, "abc"), 0);
    KT_CHECK_EQ(kogatana_sanitize(b, 0, "abc"), 0);
    /* overlong, surrogate and out-of-range sequences are all invalid */
    KT_CHECK_EQ(kogatana_sanitize(b, 8, "\xC0\x80"), 6);
    KT_CHECK_EQ(kogatana_sanitize(b, 8, "\xED\xA0\x80"), 6); /* 3 x U+FFFD = 9 bytes, 2 fit */
}

int main(int argc, char **argv)
{
    static const kt_case cases[] = {
        KT_CASE(golden_color_none),
        KT_CASE(golden_color_none_default_yes_and_no),
        KT_CASE(golden_color_16),
        KT_CASE(golden_color_16_default_yes_is_bold_accent),
        KT_CASE(golden_color_256),
        KT_CASE(golden_color_truecolor),
        KT_CASE(color_none_emits_no_style_sequences),
        KT_CASE(long_prompt_is_clipped_with_an_ellipsis),
        KT_CASE(prompt_that_exactly_fits_is_not_clipped),
        KT_CASE(wide_characters_are_never_split),
        KT_CASE(combining_marks_stay_with_their_base),
        KT_CASE(width_never_exceeds_the_terminal),
        KT_CASE(very_narrow_terminal_shows_the_hint_only),
        KT_CASE(empty_prompt_shows_only_the_hint),
        KT_CASE(unknown_width_means_80_columns),
        KT_CASE(resize_changes_the_clipping),
        KT_CASE(control_characters_in_the_prompt_are_neutralised),
        KT_CASE(invalid_utf8_in_the_prompt_is_replaced),
        KT_CASE(longest_allowed_prompt_fits_the_frame_buffer),
        KT_CASE(small_buffer_is_all_or_nothing),
        KT_CASE(invalid_arguments),
        KT_CASE(view_is_stable_across_repeated_calls),
        KT_CASE(color_level_mapping),
        KT_CASE(sanitize_boundaries),
    };
    return kt_main("test_confirm_view", cases, sizeof cases / sizeof cases[0], argc, argv);
}

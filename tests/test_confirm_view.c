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

/* #56B6C2 -> xterm-256: Irodori's nearest-colour step picks 73 (#5fafaf); the hand-picked index 74\n * used before Irodori v0.2.0 (#5fafd7) is a slightly bluer neighbour. Intended, see CHANGELOG. */
TEST(golden_color_256)
{
    char b[512];

    KT_CHECK_STR(V(b, sizeof b, "Go?", KOGATANA_DEFAULT_NO, 80, IRODORI_COLOR_256),
                 CLR BOLD "Go?" OFF " "
                 DIM "[" OFF ESC "[38;5;73my" OFF DIM "/" OFF ESC "[1;38;5;73mN" OFF DIM "]" OFF);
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

/* ---- Irodori v0.2.0: irodori_truncate / irodori_degrade ---- */

#define ELL "\xE2\x80\xA6" /* U+2026 */
#define ACCENT_TRUE irodori_color_rgb(0x56, 0xB6, 0xC2)

/* 1 when `s` is well-formed UTF-8 (no overlongs, surrogates or stray continuation bytes). */
static int valid_utf8(const char *s)
{
    const unsigned char *p = (const unsigned char *)s;

    while (*p != '\0') {
        size_t need;
        size_t i;

        if (*p < 0x80) {
            need = 1;
        } else if (*p >= 0xC2 && *p <= 0xDF) {
            need = 2;
        } else if (*p >= 0xE0 && *p <= 0xEF) {
            need = 3;
        } else if (*p >= 0xF0 && *p <= 0xF4) {
            need = 4;
        } else {
            return 0;
        }
        for (i = 1; i < need; i++) {
            if ((p[i] & 0xC0) != 0x80) {
                return 0;
            }
        }
        if ((p[0] == 0xE0 && p[1] < 0xA0) || (p[0] == 0xED && p[1] > 0x9F) ||
            (p[0] == 0xF0 && p[1] < 0x90) || (p[0] == 0xF4 && p[1] > 0x8F)) {
            return 0;
        }
        p += need;
    }
    return 1;
}

/* Copy `frame` without any ESC [ ... m sequence (the clear sequence ESC[2J is kept out too). */
static void strip_escapes(char *out, const char *frame)
{
    while (*frame != '\0') {
        if (frame[0] == '\x1b' && frame[1] == '[') {
            frame += 2;
            while (*frame != '\0' && !(*frame >= '@' && *frame <= '~')) {
                frame++;
            }
            if (*frame != '\0') {
                frame++;
            }
        } else {
            *out++ = *frame++;
        }
    }
    *out = '\0';
}

/* 1 when every SGR parameter list in `frame` (the text between "ESC[" and "m") is one of the\n * strings in `allowed` (NULL-terminated list). */
static int sgr_params_all_in(const char *frame, const char *const *allowed)
{
    const char *p = frame;

    while ((p = strchr(p, '\x1b')) != NULL) {
        const char *end;
        char params[32];
        size_t len;
        size_t i;
        int ok = 0;

        if (p[1] != '[') {
            return 0;
        }
        end = p + 2;
        while (*end != '\0' && !(*end >= '@' && *end <= '~')) {
            end++;
        }
        if (*end != 'm') { /* the clear sequence ESC[2J is not an SGR */
            p = end;
            continue;
        }
        len = (size_t)(end - (p + 2));
        if (len >= sizeof params) {
            return 0;
        }
        memcpy(params, p + 2, len);
        params[len] = '\0';
        for (i = 0; allowed[i] != NULL; i++) {
            if (strcmp(params, allowed[i]) == 0) {
                ok = 1;
            }
        }
        if (!ok) {
            return 0;
        }
        p = end;
    }
    return 1;
}

TEST(truncate_keeps_a_base_with_its_combining_mark_at_the_cut)
{
    char b[512];

    /* 13 columns + U+0301 is exactly the 13 columns left for text + ellipsis at 20 columns: the
     * accent travels with its base, and the cut lands after the whole cluster. */
    KT_CHECK_STR(V(b, sizeof b, "abcdefghijklm\xCC\x81nopq", KOGATANA_DEFAULT_NONE, 20,
                   IRODORI_COLOR_NONE),
                 CLR "abcdefghijklm\xCC\x81" ELL " [y/n]");
    /* the cluster does not fit any more: it is dropped whole, the mark never dangles */
    KT_CHECK_STR(V(b, sizeof b, "abcdefghijklm\xCC\x81nopq", KOGATANA_DEFAULT_NONE, 19,
                   IRODORI_COLOR_NONE),
                 CLR "abcdefghijkl" ELL " [y/n]");
}

TEST(truncate_never_splits_a_wide_character_at_the_cut)
{
    char b[512];
    const char *nine = "\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E"
                       "\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E"; /* 9 wide characters = 18 columns */

    /* 20 columns: 14 for the prompt, 13 for text + ellipsis -> 6 wide characters (12), one
     * column stays empty because the next character needs 2 */
    KT_CHECK_STR(V(b, sizeof b, nine, KOGATANA_DEFAULT_NONE, 20, IRODORI_COLOR_NONE),
                 CLR "\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E" ELL
                 " [y/n]");
    KT_CHECK_EQ(frame_width(b), 19);
    /* one column more: 7 characters need 14 columns, which no longer leaves room for the ellipsis */
    (void)V(b, sizeof b, nine, KOGATANA_DEFAULT_NONE, 21, IRODORI_COLOR_NONE);
    KT_CHECK_EQ(frame_width(b), 21);
}

TEST(truncate_wide_prompt_that_exactly_fits_is_not_clipped)
{
    char b[512];

    /* 7 wide characters = 14 columns = the room left at 20 columns */
    KT_CHECK_STR(V(b, sizeof b, "\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E"
                                "\xE6\x97\xA5",
                   KOGATANA_DEFAULT_NONE, 20, IRODORI_COLOR_NONE),
                 CLR "\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E\xE6\x97\xA5"
                 " [y/n]");
    KT_CHECK_EQ(frame_width(b), 20); /* 14 + space + 5 */
}

TEST(truncate_mixed_text_is_valid_utf8_and_fits_at_every_width)
{
    char b[1024];
    const char *prompts[] = {
        "caf\xC3\xA9 \xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E e\xCC\x81\xCC\x82 \xE3\x81\x82\xE3\x81\x84 tail text",
        "e\xCC\x81" "e\xCC\x81" "e\xCC\x81" "e\xCC\x81" "e\xCC\x81" "e\xCC\x81" "e\xCC\x81" "e\xCC\x81"
        "e\xCC\x81" "e\xCC\x81" "e\xCC\x81" "e\xCC\x81" "e\xCC\x81" "e\xCC\x81" "e\xCC\x81" "e\xCC\x81",
        "\xE6\x97\xA5" "a\xE6\x97\xA5" "b\xE6\x97\xA5" "c\xE6\x97\xA5" "d\xE6\x97\xA5" "e\xE6\x97\xA5",
    };
    int cols;
    size_t i;

    for (i = 0; i < sizeof prompts / sizeof prompts[0]; i++) {
        for (cols = 1; cols <= 40; cols++) {
            const char *f = V(b, sizeof b, prompts[i], KOGATANA_DEFAULT_NONE, cols,
                              IRODORI_COLOR_NONE);

            if (!valid_utf8(f) || frame_width(f) > cols ||
                strstr(f, ELL "\xCC") != NULL /* a mark right after the cut */) {
                KT_CHECK(valid_utf8(f));
                KT_CHECK(frame_width(f) <= cols);
                KT_CHECK(strstr(f, ELL "\xCC") == NULL);
                fprintf(stderr, "   prompt %u cols %d\n", (unsigned)i, cols);
                return;
            }
        }
    }
}

TEST(truncate_leaves_only_the_ellipsis_when_there_is_one_column)
{
    char b[512];

    /* 7 columns: hint (5) + space (1) leave exactly 1 column: the ellipsis alone */
    KT_CHECK_STR(V(b, sizeof b, "Delete everything?", KOGATANA_DEFAULT_NONE, 7, IRODORI_COLOR_NONE),
                 CLR ELL " [y/n]");
    KT_CHECK_STR(V(b, sizeof b, "\xE6\x97\xA5\xE6\x9C\xAC", KOGATANA_DEFAULT_NONE, 7,
                   IRODORI_COLOR_NONE),
                 CLR ELL " [y/n]");
    /* a stray leading combining mark is a zero-width unit of its own: Irodori keeps it (v0.1.0
     * dropped it); nothing else changes */
    KT_CHECK_STR(V(b, sizeof b, "\xCC\x81" "abc", KOGATANA_DEFAULT_NONE, 7, IRODORI_COLOR_NONE),
                 CLR "\xCC\x81" ELL " [y/n]");
    /* a prompt of exactly one column still fits */
    KT_CHECK_STR(V(b, sizeof b, "?", KOGATANA_DEFAULT_NONE, 7, IRODORI_COLOR_NONE),
                 CLR "? [y/n]");
    /* 6 columns: no room for any prompt, the hint is shown alone */
    KT_CHECK_STR(V(b, sizeof b, "Delete everything?", KOGATANA_DEFAULT_NONE, 6, IRODORI_COLOR_NONE),
                 CLR "[y/n]");
}

TEST(truncate_cuts_the_bare_hint_by_columns)
{
    char b[512];

    KT_CHECK_STR(V(b, sizeof b, "Go?", KOGATANA_DEFAULT_YES, 5, IRODORI_COLOR_NONE), CLR "[Y/n]");
    KT_CHECK_STR(V(b, sizeof b, "Go?", KOGATANA_DEFAULT_YES, 4, IRODORI_COLOR_NONE), CLR "[Y/n");
    KT_CHECK_STR(V(b, sizeof b, "Go?", KOGATANA_DEFAULT_NO, 3, IRODORI_COLOR_NONE), CLR "[y/");
    KT_CHECK_STR(V(b, sizeof b, "Go?", KOGATANA_DEFAULT_NO, 2, IRODORI_COLOR_NONE), CLR "[y");
    KT_CHECK_STR(V(b, sizeof b, "Go?", KOGATANA_DEFAULT_NO, 1, IRODORI_COLOR_NONE), CLR "[");
}

TEST(truncate_longest_allowed_prompt_of_wide_characters)
{
    char frame[KOGATANA_VIEW_MAX];
    char prompt[KOGATANA_PROMPT_MAX + 1];
    KogatanaConfirm s;
    size_t i;
    int n;

    for (i = 0; i + 3 <= KOGATANA_PROMPT_MAX; i += 3) { /* 341 x U+65E5 = 682 columns */
        memcpy(prompt + i, "\xE6\x97\xA5", 3);
    }
    prompt[i] = '\0';
    kogatana_confirm_init(&s, prompt, KOGATANA_DEFAULT_NONE);
    n = kogatana_confirm_view(frame, sizeof frame, &s, 80, IRODORI_COLOR_NONE);
    KT_CHECK(n > 0);
    KT_CHECK(valid_utf8(frame));
    KT_CHECK(frame_width(frame) <= 80);
    KT_CHECK(strstr(frame, ELL " [y/n]") != NULL);
}

TEST(sanitize_runs_before_truncate_whitespace_controls_take_a_column)
{
    char b[512];

    /* Irodori counts "\n" and "\t" as zero columns, so unsanitized they would never be cut:
     * sanitizing first turns each into one space (one column), so the cut happens. */
    KT_CHECK_STR(V(b, sizeof b, "\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n\n", KOGATANA_DEFAULT_NONE, 20,
                   IRODORI_COLOR_NONE),
                 CLR "             " ELL " [y/n]");
    KT_CHECK_STR(V(b, sizeof b, "\t\t\t\t\t\t\t\t\t\t\t\t\t\t\t\t\t\t\t\t", KOGATANA_DEFAULT_NONE, 20,
                   IRODORI_COLOR_NONE),
                 CLR "             " ELL " [y/n]");
    KT_CHECK_EQ(frame_width(b), 20);
}

TEST(sanitize_runs_before_truncate_escape_sequences_are_dead)
{
    char b[512];
    const char *p = "\x1b[31mred\x1b[0m and a long tail that gets cut by the width limit";

    KT_CHECK_STR(V(b, sizeof b, p, KOGATANA_DEFAULT_NONE, 30, IRODORI_COLOR_NONE),
                 CLR " [31mred [0m and a long" ELL " [y/n]");
    /* at colour levels the only ESC bytes are Irodori's own SGR and the clear sequence */
    (void)V(b, sizeof b, p, KOGATANA_DEFAULT_NONE, 30, IRODORI_COLOR_TRUE);
    KT_CHECK(strstr(b, ESC "[31m") == NULL);
    KT_CHECK(strstr(b, ESC "[0m and") == NULL);
}

TEST(sanitize_runs_before_truncate_invalid_utf8_and_c1_are_replaced_then_cut)
{
    char b[512];
    char bad[31];
    char c1[61];
    size_t i;

    memset(bad, '\xFF', 30);
    bad[30] = '\0';
    /* 30 invalid bytes -> 30 x U+FFFD (1 column each); 13 + ellipsis at 20 columns */
    KT_CHECK_STR(V(b, sizeof b, bad, KOGATANA_DEFAULT_NONE, 20, IRODORI_COLOR_NONE),
                 CLR "\xEF\xBF\xBD\xEF\xBF\xBD\xEF\xBF\xBD\xEF\xBF\xBD\xEF\xBF\xBD\xEF\xBF\xBD"
                 "\xEF\xBF\xBD\xEF\xBF\xBD\xEF\xBF\xBD\xEF\xBF\xBD\xEF\xBF\xBD\xEF\xBF\xBD\xEF\xBF\xBD"
                 ELL " [y/n]");
    KT_CHECK(valid_utf8(b));
    for (i = 0; i < 30; i++) { /* 30 x U+009B (8-bit CSI) -> 30 spaces */
        c1[2 * i] = '\xC2';
        c1[2 * i + 1] = '\x9B';
    }
    c1[60] = '\0';
    KT_CHECK_STR(V(b, sizeof b, c1, KOGATANA_DEFAULT_NONE, 20, IRODORI_COLOR_NONE),
                 CLR "             " ELL " [y/n]");
    /* a truncated multibyte sequence at the very end is replaced, not copied half */
    KT_CHECK_STR(V(b, sizeof b, "ab\xE6\x97", KOGATANA_DEFAULT_NONE, 80, IRODORI_COLOR_NONE),
                 CLR "ab\xEF\xBF\xBD\xEF\xBF\xBD [y/n]");
}

TEST(sanitize_runs_before_truncate_a_prompt_of_controls_that_fits_has_no_ellipsis)
{
    char b[512];

    /* 14 ESC bytes -> 14 spaces = exactly the room left: no ellipsis; 15 -> cut */
    KT_CHECK_STR(V(b, sizeof b, "\x1b\x1b\x1b\x1b\x1b\x1b\x1b\x1b\x1b\x1b\x1b\x1b\x1b\x1b",
                   KOGATANA_DEFAULT_NONE, 20, IRODORI_COLOR_NONE),
                 CLR "               [y/n]");
    KT_CHECK_STR(V(b, sizeof b, "\x1b\x1b\x1b\x1b\x1b\x1b\x1b\x1b\x1b\x1b\x1b\x1b\x1b\x1b\x1b",
                   KOGATANA_DEFAULT_NONE, 20, IRODORI_COLOR_NONE),
                 CLR "             " ELL " [y/n]");
}

TEST(degrade_the_accent_per_level_matches_irodori)
{
    uint32_t accent = ACCENT_TRUE;

    KT_CHECK_EQ(irodori_color_degrade(accent, IRODORI_COLOR_TRUE), accent);
    KT_CHECK_EQ(irodori_color_degrade(accent, IRODORI_COLOR_256), irodori_color_indexed(73));
    KT_CHECK_EQ(irodori_color_degrade(accent, IRODORI_COLOR_16), irodori_color_indexed(6));
    KT_CHECK_EQ(irodori_color_degrade(accent, IRODORI_COLOR_NONE), IRODORI_COLOR_DEFAULT);
    /* idempotent: degrading twice changes nothing */
    KT_CHECK_EQ(irodori_color_degrade(irodori_color_degrade(accent, IRODORI_COLOR_16),
                                      IRODORI_COLOR_16),
                irodori_color_indexed(6));
}

TEST(degrade_the_frame_accent_equals_rendering_the_degraded_style)
{
    char b[512];
    char expect_y[64];
    char expect_n[64];
    IrodoriStyle base = irodori_style_with_fg(irodori_style_plain(), ACCENT_TRUE);
    IrodoriStyle bold = irodori_style_with_attrs(base, IRODORI_ATTR_BOLD);
    int level;

    for (level = IRODORI_COLOR_16; level <= IRODORI_COLOR_TRUE; level++) {
        /* the expected bytes come from irodori_degrade() + a render that cannot degrade further */
        KT_CHECK(irodori_render(expect_y, sizeof expect_y, "Y",
                                irodori_degrade(bold, (irodori_color_level)level),
                                IRODORI_COLOR_TRUE) > 0);
        KT_CHECK(irodori_render(expect_n, sizeof expect_n, "n",
                                irodori_degrade(base, (irodori_color_level)level),
                                IRODORI_COLOR_TRUE) > 0);
        (void)V(b, sizeof b, "Go?", KOGATANA_DEFAULT_YES, 80, (irodori_color_level)level);
        KT_CHECK(strstr(b, expect_y) != NULL);
        KT_CHECK(strstr(b, expect_n) != NULL);
    }
}

TEST(degrade_golden_256_default_yes_and_none)
{
    char b[512];

    KT_CHECK_STR(V(b, sizeof b, "Go?", KOGATANA_DEFAULT_YES, 80, IRODORI_COLOR_256),
                 CLR BOLD "Go?" OFF " "
                 DIM "[" OFF ESC "[1;38;5;73mY" OFF DIM "/" OFF ESC "[38;5;73mn" OFF DIM "]" OFF);
    KT_CHECK_STR(V(b, sizeof b, "Go?", KOGATANA_DEFAULT_NONE, 80, IRODORI_COLOR_256),
                 CLR BOLD "Go?" OFF " "
                 DIM "[" OFF ESC "[38;5;73my" OFF DIM "/" OFF ESC "[38;5;73mn" OFF DIM "]" OFF);
}

TEST(degrade_golden_16_default_no_is_bold_cyan)
{
    char b[512];

    KT_CHECK_STR(V(b, sizeof b, "Go?", KOGATANA_DEFAULT_NO, 80, IRODORI_COLOR_16),
                 CLR BOLD "Go?" OFF " "
                 DIM "[" OFF ESC "[36my" OFF DIM "/" OFF ESC "[1;36mN" OFF DIM "]" OFF);
}

TEST(degrade_16_color_frame_uses_only_base_sgr_parameters)
{
    static const char *const allowed[] = {"0", "1", "2", "36", "1;36", NULL};
    char b[512];
    KogatanaDefault defs[] = {KOGATANA_DEFAULT_NONE, KOGATANA_DEFAULT_YES, KOGATANA_DEFAULT_NO};
    size_t i;

    for (i = 0; i < 3; i++) {
        (void)V(b, sizeof b, "Go?", defs[i], 80, IRODORI_COLOR_16);
        KT_CHECK(sgr_params_all_in(b, allowed));
        KT_CHECK(strstr(b, "38;5;") == NULL && strstr(b, "38;2;") == NULL);
    }
}

TEST(degrade_256_and_truecolor_frames_never_mix_encodings)
{
    char b[512];

    (void)V(b, sizeof b, "Go?", KOGATANA_DEFAULT_YES, 80, IRODORI_COLOR_256);
    KT_CHECK(strstr(b, "38;5;73") != NULL);
    KT_CHECK(strstr(b, "38;2;") == NULL);
    (void)V(b, sizeof b, "Go?", KOGATANA_DEFAULT_YES, 80, IRODORI_COLOR_TRUE);
    KT_CHECK(strstr(b, "38;2;86;182;194") != NULL);
    KT_CHECK(strstr(b, "38;5;") == NULL);
}

TEST(degrade_changes_only_colour_never_text_or_attributes)
{
    char none[512];
    char plain[512];
    char b[512];
    int level;

    (void)V(none, sizeof none, "Apply changes?", KOGATANA_DEFAULT_YES, 80, IRODORI_COLOR_NONE);
    for (level = IRODORI_COLOR_16; level <= IRODORI_COLOR_TRUE; level++) {
        (void)V(b, sizeof b, "Apply changes?", KOGATANA_DEFAULT_YES, 80, (irodori_color_level)level);
        strip_escapes(plain, b);
        KT_CHECK_STR(plain, "Apply changes? [Y/n]");
        KT_CHECK(strstr(b, ESC "[1m") != NULL); /* bold prompt at every level */
        KT_CHECK(strstr(b, ESC "[2m") != NULL); /* dim punctuation */
    }
    strip_escapes(plain, none);
    KT_CHECK_STR(plain, "Apply changes? [Y/n]");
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
        KT_CASE(truncate_keeps_a_base_with_its_combining_mark_at_the_cut),
        KT_CASE(truncate_never_splits_a_wide_character_at_the_cut),
        KT_CASE(truncate_wide_prompt_that_exactly_fits_is_not_clipped),
        KT_CASE(truncate_mixed_text_is_valid_utf8_and_fits_at_every_width),
        KT_CASE(truncate_leaves_only_the_ellipsis_when_there_is_one_column),
        KT_CASE(truncate_cuts_the_bare_hint_by_columns),
        KT_CASE(truncate_longest_allowed_prompt_of_wide_characters),
        KT_CASE(sanitize_runs_before_truncate_whitespace_controls_take_a_column),
        KT_CASE(sanitize_runs_before_truncate_escape_sequences_are_dead),
        KT_CASE(sanitize_runs_before_truncate_invalid_utf8_and_c1_are_replaced_then_cut),
        KT_CASE(sanitize_runs_before_truncate_a_prompt_of_controls_that_fits_has_no_ellipsis),
        KT_CASE(degrade_the_accent_per_level_matches_irodori),
        KT_CASE(degrade_the_frame_accent_equals_rendering_the_degraded_style),
        KT_CASE(degrade_golden_256_default_yes_and_none),
        KT_CASE(degrade_golden_16_default_no_is_bold_cyan),
        KT_CASE(degrade_16_color_frame_uses_only_base_sgr_parameters),
        KT_CASE(degrade_256_and_truecolor_frames_never_mix_encodings),
        KT_CASE(degrade_changes_only_colour_never_text_or_attributes),
    };
    return kt_main("test_confirm_view", cases, sizeof cases / sizeof cases[0], argc, argv);
}

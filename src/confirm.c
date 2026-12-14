/* confirm: the pure core (key -> decision state machine, view builder, exit-code mapping). */
#include "kogatana/kogatana.h"

#include <string.h>

#define CLEAR_SCREEN "\x1b[2J"
#define ELLIPSIS "\xE2\x80\xA6" /* U+2026, one column under Irodori's narrow policy */
#define DEFAULT_COLS 80

/* ---- state machine ---- */

void kogatana_confirm_init(KogatanaConfirm *s, const char *prompt, KogatanaDefault def)
{
    if (s == NULL) {
        return;
    }
    s->prompt = prompt != NULL ? prompt : KOGATANA_DEFAULT_PROMPT;
    s->def = def;
    s->decision = KOGATANA_DECISION_PENDING;
}

static KogatanaDecision decide_char(const KuchiEvent *ev)
{
    if ((ev->mods & KUCHI_MOD_CTRL) != 0) {
        if (ev->codepoint == 'c' || ev->codepoint == 'C' || ev->codepoint == 'd' ||
            ev->codepoint == 'D') {
            return KOGATANA_DECISION_CANCEL; /* Ctrl+C is a key in Kuchi's raw mode, not a signal */
        }
        return KOGATANA_DECISION_PENDING;
    }
    if ((ev->mods & KUCHI_MOD_ALT) != 0) {
        return KOGATANA_DECISION_PENDING;
    }
    if (ev->codepoint == 'y' || ev->codepoint == 'Y') {
        return KOGATANA_DECISION_YES;
    }
    if (ev->codepoint == 'n' || ev->codepoint == 'N') {
        return KOGATANA_DECISION_NO;
    }
    return KOGATANA_DECISION_PENDING;
}

KogatanaDecision kogatana_confirm_update(KogatanaConfirm *s, const KuchiEvent *ev)
{
    KogatanaDecision d = KOGATANA_DECISION_PENDING;

    if (s == NULL) {
        return KOGATANA_DECISION_PENDING;
    }
    if (s->decision != KOGATANA_DECISION_PENDING || ev == NULL ||
        ev->type != KUCHI_EVENT_KEY) {
        return s->decision;
    }
    switch (ev->key) {
    case KUCHI_KEY_CHAR:
        d = decide_char(ev);
        break;
    case KUCHI_KEY_ENTER:
        if (s->def == KOGATANA_DEFAULT_YES) {
            d = KOGATANA_DECISION_YES;
        } else if (s->def == KOGATANA_DEFAULT_NO) {
            d = KOGATANA_DECISION_NO;
        }
        break;
    case KUCHI_KEY_ESC:
        d = KOGATANA_DECISION_CANCEL;
        break;
    default:
        break;
    }
    s->decision = d;
    return d;
}

int kogatana_confirm_exit_code(KogatanaDecision d)
{
    switch (d) {
    case KOGATANA_DECISION_YES:
        return KOGATANA_EXIT_YES;
    case KOGATANA_DECISION_NO:
    case KOGATANA_DECISION_CANCEL:
        return KOGATANA_EXIT_NO;
    case KOGATANA_DECISION_PENDING:
    default:
        return KOGATANA_EXIT_ERROR; /* no answer was given: never report it as yes or no */
    }
}

/* ---- view ---- */

static IrodoriStyle style_prompt(void)
{
    return irodori_style_with_attrs(irodori_style_plain(), IRODORI_ATTR_BOLD);
}

static IrodoriStyle style_punct(void)
{
    return irodori_style_with_attrs(irodori_style_plain(), IRODORI_ATTR_DIM);
}

/* The accent is chosen per level because Irodori v0.1.0 does not degrade colors itself. */
static uint32_t accent(irodori_color_level level)
{
    switch (level) {
    case IRODORI_COLOR_TRUE:
        return irodori_color_rgb(0x56, 0xB6, 0xC2);
    case IRODORI_COLOR_256:
        return irodori_color_indexed(74);
    default:
        return irodori_color_indexed(6); /* cyan */
    }
}

static IrodoriStyle style_answer(int is_default, irodori_color_level level)
{
    IrodoriStyle s = irodori_style_with_fg(irodori_style_plain(), accent(level));

    return is_default ? irodori_style_with_attrs(s, IRODORI_ATTR_BOLD) : s;
}

/* Append `text` rendered in `style` at dst[*n]. On failure returns the negative status. */
static int append(char *dst, size_t cap, size_t *n, const char *text, IrodoriStyle style,
                  irodori_color_level level)
{
    int w = irodori_render(dst + *n, cap - *n, text, style, level);

    if (w < 0) {
        return w;
    }
    *n += (size_t)w;
    return 0;
}

/* Longest prefix of valid UTF-8 `s` (on a character boundary) that fits in maxcols columns. */
static size_t clip_len(const char *s, int maxcols)
{
    size_t len = strlen(s);
    size_t best = 0;
    size_t i = 0;

    if (maxcols <= 0) {
        return 0;
    }
    if (irodori_width(s, len) <= maxcols) {
        return len;
    }
    while (i < len) {
        size_t j = i + 1;
        int w;

        while (j < len && ((unsigned char)s[j] & 0xC0) == 0x80) {
            j++;
        }
        w = irodori_width(s, j);
        if (w < 0 || w > maxcols) {
            break;
        }
        best = j;
        i = j;
    }
    return best;
}

int kogatana_confirm_view(char *dst, size_t cap, const KogatanaConfirm *s, int cols,
                          irodori_color_level level)
{
    /* Worst case: every byte of a KOGATANA_PROMPT_MAX prompt becomes a 3-byte U+FFFD. */
    char safe[3 * KOGATANA_PROMPT_MAX + 1];
    char shown[3 * KOGATANA_PROMPT_MAX + sizeof ELLIPSIS];
    const char *yes_text;
    const char *no_text;
    size_t n = 0;
    size_t keep;
    int avail;
    int rc;

    if (dst == NULL || cap == 0) {
        return IRODORI_ERR_ARG;
    }
    dst[0] = '\0';
    if (s == NULL) {
        return IRODORI_ERR_ARG;
    }
    if (cols <= 0) {
        cols = DEFAULT_COLS;
    }
    if (cap < sizeof CLEAR_SCREEN) {
        return IRODORI_ERR_BUFFER;
    }
    memcpy(dst, CLEAR_SCREEN, sizeof CLEAR_SCREEN); /* includes the NUL */
    n = sizeof CLEAR_SCREEN - 1;

    (void)kogatana_sanitize(safe, sizeof safe, s->prompt);
    yes_text = s->def == KOGATANA_DEFAULT_YES ? "Y" : "y";
    no_text = s->def == KOGATANA_DEFAULT_NO ? "N" : "n";

    /* The hint "[y/n]" is 5 columns and has priority; the prompt gets what is left. */
    avail = cols - 5 - 1;
    if (avail < 1) {
        /* Too narrow for anything but the hint: show it unstyled, clipped by columns. */
        char plain[6];

        plain[0] = '[';
        plain[1] = yes_text[0];
        plain[2] = '/';
        plain[3] = no_text[0];
        plain[4] = ']';
        plain[5] = '\0';
        keep = clip_len(plain, cols);
        plain[keep] = '\0';
        rc = append(dst, cap, &n, plain, irodori_style_plain(), level);
        goto done;
    }

    if (safe[0] != '\0') {
        keep = clip_len(safe, avail);
        if (keep < strlen(safe)) { /* clipped: make room for the ellipsis */
            keep = clip_len(safe, avail - 1);
            memcpy(shown, safe, keep);
            memcpy(shown + keep, ELLIPSIS, sizeof ELLIPSIS);
        } else {
            memcpy(shown, safe, keep);
            shown[keep] = '\0';
        }
        rc = append(dst, cap, &n, shown, style_prompt(), level);
        if (rc == 0) {
            rc = append(dst, cap, &n, " ", irodori_style_plain(), level);
        }
        if (rc != 0) {
            goto done;
        }
    }

    rc = append(dst, cap, &n, "[", style_punct(), level);
    if (rc == 0) {
        rc = append(dst, cap, &n, yes_text, style_answer(s->def == KOGATANA_DEFAULT_YES, level),
                    level);
    }
    if (rc == 0) {
        rc = append(dst, cap, &n, "/", style_punct(), level);
    }
    if (rc == 0) {
        rc = append(dst, cap, &n, no_text, style_answer(s->def == KOGATANA_DEFAULT_NO, level),
                    level);
    }
    if (rc == 0) {
        rc = append(dst, cap, &n, "]", style_punct(), level);
    }

done:
    if (rc != 0) {
        dst[0] = '\0';
        return rc;
    }
    return (int)n;
}

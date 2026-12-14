/* Text helpers: terminal-safe copies of untrusted strings, Kuchi -> Irodori color mapping. */
#include "kogatana/kogatana.h"

#include <string.h>

#define REPLACEMENT "\xEF\xBF\xBD" /* U+FFFD */

/* Length of the valid UTF-8 sequence starting at s[0] (>= 0x80), or 0 when it is not valid. */
static size_t utf8_seq_len(const unsigned char *s, size_t avail)
{
    unsigned char b = s[0];
    size_t need;
    size_t i;

    if (b >= 0xC2 && b <= 0xDF) {
        need = 2;
    } else if (b >= 0xE0 && b <= 0xEF) {
        need = 3;
    } else if (b >= 0xF0 && b <= 0xF4) {
        need = 4;
    } else {
        return 0; /* continuation byte, overlong lead (C0/C1) or out of range (F5..FF) */
    }
    if (avail < need) {
        return 0;
    }
    for (i = 1; i < need; i++) {
        if ((s[i] & 0xC0) != 0x80) {
            return 0;
        }
    }
    if ((b == 0xE0 && s[1] < 0xA0) ||  /* overlong */
        (b == 0xED && s[1] > 0x9F) ||  /* surrogates */
        (b == 0xF0 && s[1] < 0x90) ||  /* overlong */
        (b == 0xF4 && s[1] > 0x8F)) {  /* above U+10FFFF */
        return 0;
    }
    return need;
}

size_t kogatana_sanitize(char *dst, size_t cap, const char *src)
{
    const unsigned char *p = (const unsigned char *)(src != NULL ? src : "");
    size_t avail = strlen((const char *)p);
    size_t n = 0;

    if (dst == NULL || cap == 0) {
        return 0;
    }
    while (avail > 0) {
        unsigned char b = p[0];
        const char *emit;
        size_t emit_len;
        size_t consumed;

        if (b < 0x20 || b == 0x7F) { /* C0 controls (ESC included) and DEL */
            emit = " ";
            emit_len = 1;
            consumed = 1;
        } else if (b < 0x80) {
            emit = (const char *)p;
            emit_len = 1;
            consumed = 1;
        } else {
            size_t seq = utf8_seq_len(p, avail);
            if (seq == 0) {
                emit = REPLACEMENT;
                emit_len = sizeof REPLACEMENT - 1;
                consumed = 1;
            } else if (b == 0xC2 && p[1] <= 0x9F) { /* C1 controls, e.g. U+009B (CSI) */
                emit = " ";
                emit_len = 1;
                consumed = 2;
            } else {
                emit = (const char *)p;
                emit_len = seq;
                consumed = seq;
            }
        }
        if (emit_len > cap - 1 - n) {
            break;
        }
        memcpy(dst + n, emit, emit_len);
        n += emit_len;
        p += consumed;
        avail -= consumed;
    }
    dst[n] = '\0';
    return n;
}

irodori_color_level kogatana_color_level(KuchiColorLevel level)
{
    switch (level) {
    case KUCHI_COLOR_16:
        return IRODORI_COLOR_16;
    case KUCHI_COLOR_256:
        return IRODORI_COLOR_256;
    case KUCHI_COLOR_TRUE:
        return IRODORI_COLOR_TRUE;
    case KUCHI_COLOR_NONE:
    default:
        return IRODORI_COLOR_NONE;
    }
}

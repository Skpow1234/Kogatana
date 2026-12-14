/*
 * Tiny self-written test helper for Kogatana (no external framework).
 *
 * A test file defines cases with TEST(name) { ... } and lists them in main():
 *
 *     int main(int argc, char **argv)
 *     {
 *         static const kt_case cases[] = { KT_CASE(first), KT_CASE(second) };
 *         return kt_main("test_x", cases, sizeof cases / sizeof cases[0], argc, argv);
 *     }
 *
 * With no argument every case runs; with a case name only that one runs. CMake registers
 * every TEST() of a file as its own CTest test by scanning the source, so each case is a
 * separate CTest entry. A case fails when any KT_CHECK* in it fails.
 */
#ifndef KOGATANA_TEST_H
#define KOGATANA_TEST_H

#include <stdio.h>
#include <string.h>

typedef struct {
    const char *name;
    void (*fn)(void);
} kt_case;

static int kt_failures = 0; /* failed checks in the running case */

#define TEST(name) static void name(void)
#define KT_CASE(name) { #name, name }
#define ESC "\x1b"

/* Copy `s` into out with ESC shown as "\e" and other control bytes as \xNN. */
static inline void kt_visible(const char *s, char *out, size_t cap)
{
    size_t n = 0;

    if (cap == 0) {
        return;
    }
    if (s == NULL) {
        s = "(null)";
    }
    for (; *s != '\0' && n + 5 < cap; s++) {
        unsigned char c = (unsigned char)*s;

        if (c == 0x1B) {
            out[n++] = '\\';
            out[n++] = 'e';
        } else if (c < 0x20 || c == 0x7F) {
            n += (size_t)snprintf(out + n, cap - n, "\\x%02x", c);
        } else {
            out[n++] = (char)c;
        }
    }
    out[n] = '\0';
}

#define KT_CHECK(cond) \
    do { \
        if (!(cond)) { \
            kt_failures++; \
            fprintf(stderr, "%s:%d: CHECK FAILED: %s\n", __FILE__, __LINE__, #cond); \
        } \
    } while (0)

#define KT_CHECK_EQ(actual, expected) \
    do { \
        long long kt_a = (long long)(actual); \
        long long kt_e = (long long)(expected); \
        if (kt_a != kt_e) { \
            kt_failures++; \
            fprintf(stderr, "%s:%d: CHECK FAILED: %s == %s (got %lld, expected %lld)\n", \
                    __FILE__, __LINE__, #actual, #expected, kt_a, kt_e); \
        } \
    } while (0)

/* Compare two strings; on a mismatch print both with ESC shown as \e. */
#define KT_CHECK_STR(actual, expected) \
    do { \
        const char *kt_sa = (actual); \
        const char *kt_se = (expected); \
        if (kt_sa == NULL || strcmp(kt_sa, kt_se) != 0) { \
            char kt_va[4096]; \
            char kt_ve[4096]; \
            kt_failures++; \
            kt_visible(kt_sa, kt_va, sizeof kt_va); \
            kt_visible(kt_se, kt_ve, sizeof kt_ve); \
            fprintf(stderr, "%s:%d: CHECK FAILED: %s\n   got:      %s\n   expected: %s\n", \
                    __FILE__, __LINE__, #actual, kt_va, kt_ve); \
        } \
    } while (0)

static inline int kt_run_case(const kt_case *c)
{
    kt_failures = 0;
    c->fn();
    if (kt_failures != 0) {
        printf("[FAIL] %s (%d failed checks)\n", c->name, kt_failures);
        return 1;
    }
    printf("[ OK ] %s\n", c->name);
    return 0;
}

static inline int kt_main(const char *suite, const kt_case *cases, size_t n, int argc, char **argv)
{
    size_t i;
    int failed = 0;

    if (argc > 1) {
        for (i = 0; i < n; i++) {
            if (strcmp(cases[i].name, argv[1]) == 0) {
                return kt_run_case(&cases[i]);
            }
        }
        fprintf(stderr, "%s: unknown test case \"%s\" (not listed in main?)\n", suite, argv[1]);
        return 2;
    }
    for (i = 0; i < n; i++) {
        failed += kt_run_case(&cases[i]);
    }
    printf("%s: %d of %d cases failed\n", suite, failed, (int)n);
    return failed != 0;
}

/* ---- capture sink for KogatanaIo (needs <kogatana/kogatana.h> in the including file) ---- */
#ifdef KOGATANA_KOGATANA_H
typedef struct {
    char out[4096];
    char err[4096];
} KtCapture;

static inline void kt_append(char *dst, size_t cap, const char *text)
{
    size_t n = strlen(dst);

    snprintf(dst + n, cap - n, "%s", text);
}

static inline void kt_write_out(void *ctx, const char *text)
{
    KtCapture *c = (KtCapture *)ctx;

    kt_append(c->out, sizeof c->out, text);
}

static inline void kt_write_err(void *ctx, const char *text)
{
    KtCapture *c = (KtCapture *)ctx;

    kt_append(c->err, sizeof c->err, text);
}

static inline KogatanaIo kt_io(KtCapture *c)
{
    KogatanaIo io;

    memset(c, 0, sizeof *c);
    io.out = kt_write_out;
    io.err = kt_write_err;
    io.ctx = c;
    return io;
}
#endif

#endif /* KOGATANA_TEST_H */

/* kogatana: entry point. All logic lives in kogatana_run() so the tests can drive it. */
#include "kogatana/kogatana.h"

#include <stdio.h>

/* Set when a write to stdout failed (closed pipe, full disk, ...). */
typedef struct {
    int stdout_failed;
} MainState;

static void write_out(void *ctx, const char *text)
{
    MainState *st = (MainState *)ctx;

    if (fputs(text, stdout) == EOF || fflush(stdout) == EOF) {
        st->stdout_failed = 1;
    }
}

static void write_err(void *ctx, const char *text)
{
    (void)ctx;
    (void)fputs(text, stderr);
    (void)fflush(stderr);
}

int main(int argc, char **argv)
{
    MainState st = {0};
    KogatanaIo io;
    int rc;

    io.out = write_out;
    io.err = write_err;
    io.ctx = &st;
    rc = kogatana_run(argc, argv, &io);
    if (st.stdout_failed && (rc == KOGATANA_EXIT_YES || rc == KOGATANA_EXIT_NO)) {
        /* The answer (or --help / --version text) did not reach stdout: say so rather than
           let a script believe it got it. */
        write_err(NULL, "kogatana: cannot write to stdout\n");
        return KOGATANA_EXIT_ERROR;
    }
    return rc;
}

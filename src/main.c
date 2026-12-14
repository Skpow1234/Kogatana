/* kogatana: entry point. All logic lives in kogatana_run() so the tests can drive it. */
#include "kogatana/kogatana.h"

#include <stdio.h>

static void write_out(void *ctx, const char *text)
{
    (void)ctx;
    (void)fputs(text, stdout);
    (void)fflush(stdout);
}

static void write_err(void *ctx, const char *text)
{
    (void)ctx;
    (void)fputs(text, stderr);
    (void)fflush(stderr);
}

int main(int argc, char **argv)
{
    KogatanaIo io;

    io.out = write_out;
    io.err = write_err;
    io.ctx = NULL;
    return kogatana_run(argc, argv, &io);
}

/*
 * `kogatana confirm`: the only code that talks to the terminal (through Kuchi).
 *
 * One-shot lifecycle: kuchi_open -> alt screen -> ask -> kuchi_close -> report -> exit.
 * kuchi_close() runs on EVERY path after a successful kuchi_open(), and error messages are
 * written only after it, so they land on the normal screen instead of the alt screen.
 *
 * Why the alt screen: kuchi_present() always starts with cursor-home, so a frame would
 * overwrite whatever is at the top of the visible screen. The alt screen gives the prompt a
 * blank canvas and leaves the user's scrollback untouched when we leave.
 */
#include "kogatana/kogatana.h"

#include <stdio.h>

static void io_err(const KogatanaIo *io, const char *text)
{
    if (io != NULL && io->err != NULL) {
        io->err(io->ctx, text);
    }
}

/* Report "kogatana: <what>: <kuchi message>" on stderr. */
static void report(const KogatanaIo *io, const char *what, int code)
{
    char line[256];

    (void)snprintf(line, sizeof line, "kogatana: %s: %s\n", what, kuchi_strerror(code));
    io_err(io, line);
}

/* Draw the current state. Returns 0 or a negative code. */
static int draw(KuchiTerm *term, const KogatanaConfirm *st)
{
    char frame[KOGATANA_VIEW_MAX];
    int cols = 0;
    int rows = 0;
    int n;

    kuchi_size(term, &cols, &rows);
    n = kogatana_confirm_view(frame, sizeof frame, st, cols,
                              kogatana_color_level(kuchi_color_level(term)));
    if (n < 0) {
        return KUCHI_ERR_ARG;
    }
    return kuchi_present(term, frame, (size_t)n);
}

int kogatana_confirm_run(const KogatanaArgs *args, const KogatanaIo *io)
{
    KuchiTerm *term = NULL;
    KogatanaConfirm st;
    int code = KOGATANA_EXIT_ERROR;
    int failure = KUCHI_OK; /* the Kuchi error to report once the terminal is restored */
    const char *failed_at = NULL;
    int rc;

    if (args == NULL || args->command != KOGATANA_CMD_CONFIRM) {
        io_err(io, "kogatana: internal error: confirm called without a confirm command\n");
        return KOGATANA_EXIT_ERROR;
    }

    rc = kuchi_open(&term);
    if (rc != KUCHI_OK) {
        if (rc == KUCHI_ERR_NOT_TTY) {
            io_err(io,
                   "kogatana: confirm needs a terminal on both stdin and stdout "
                   "(stdout cannot be a pipe or a file)\n");
            return KOGATANA_EXIT_NOT_TTY;
        }
        report(io, "cannot open the terminal", rc);
        return KOGATANA_EXIT_ERROR;
    }

    rc = kuchi_enter_alt(term);
    if (rc != KUCHI_OK) {
        failure = rc;
        failed_at = "cannot switch to the alternate screen";
        goto restore;
    }

    kogatana_confirm_init(&st, args->prompt, args->def);
    rc = draw(term, &st);
    while (rc == KUCHI_OK) {
        KuchiEvent ev;
        int redraw = 0;

        rc = kuchi_poll(term, &ev, -1);
        if (rc < 0) {
            failure = rc;
            failed_at = "cannot read the keyboard";
            break;
        }
        if (rc == 0) {
            rc = KUCHI_OK; /* spurious timeout: keep waiting */
            continue;
        }
        if (ev.type == KUCHI_EVENT_RESIZE) {
            redraw = 1;
        } else if (kogatana_confirm_update(&st, &ev) != KOGATANA_DECISION_PENDING) {
            code = kogatana_confirm_exit_code(st.decision);
            rc = KUCHI_OK;
            break;
        }
        rc = redraw ? draw(term, &st) : KUCHI_OK;
        if (rc != KUCHI_OK) {
            failure = rc;
            failed_at = "cannot draw the prompt";
        }
    }
    if (rc != KUCHI_OK && failure == KUCHI_OK) {
        failure = rc;
        failed_at = "cannot draw the prompt";
    }

restore:
    kuchi_close(term); /* leaves the alt screen and restores the tty modes */
    if (failure != KUCHI_OK) {
        report(io, failed_at, failure);
        return KOGATANA_EXIT_ERROR;
    }
    return code;
}

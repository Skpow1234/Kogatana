/*
 * `kogatana confirm`: the only code that talks to the terminal (through Kuchi).
 *
 * One-shot lifecycle: kuchi_open_ex(CONTROLLING_TTY) -> alt screen -> ask -> kuchi_close ->
 * report / print the answer -> exit. kuchi_close() runs on EVERY path after a successful open,
 * and error messages and the --print answer are written only after it, so they land on the
 * normal screen instead of the alt screen.
 *
 * Why the controlling terminal: the keys and the UI go to /dev/tty (CONIN$/CONOUT$ on Windows),
 * not to stdin/stdout, so `x=$(kogatana confirm --print ...)`, `... | tee` and `> file` work.
 * Fds 0, 1 and 2 are never read, written or tested for being terminals; stdout is free for the
 * answer.
 *
 * Why the alt screen: kuchi_present() always starts with cursor-home, so a frame would
 * overwrite whatever is at the top of the visible screen. The alt screen gives the prompt a
 * blank canvas and leaves the user's scrollback untouched when we leave.
 */
#include "kogatana/kogatana.h"

#include <stdio.h>
#include <string.h>

static void io_err(const KogatanaIo *io, const char *text)
{
    if (io != NULL && io->err != NULL) {
        io->err(io->ctx, text);
    }
}

static void io_out(const KogatanaIo *io, const char *text)
{
    if (io != NULL && io->out != NULL) {
        io->out(io->ctx, text);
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
    KuchiOpenOptions open_opts;
    KogatanaConfirm st;
    int code = KOGATANA_EXIT_ERROR;
    int failure = KUCHI_OK; /* the Kuchi error to report once the terminal is restored */
    const char *failed_at = NULL;
    int rc;

    if (args == NULL || args->command != KOGATANA_CMD_CONFIRM) {
        io_err(io, "kogatana: internal error: confirm called without a confirm command\n");
        return KOGATANA_EXIT_ERROR;
    }

    memset(&st, 0, sizeof st); /* decision stays PENDING on the paths that never ask */
    memset(&open_opts, 0, sizeof open_opts);
    open_opts.flags = KUCHI_OPEN_CONTROLLING_TTY;
    rc = kuchi_open_ex(&term, &open_opts);
    if (rc != KUCHI_OK) {
        if (rc == KUCHI_ERR_NO_TTY) {
            io_err(io,
                   "kogatana: no controlling terminal (confirm asks on the terminal, "
                   "not on stdin/stdout)\n");
            return KOGATANA_EXIT_NO_TERMINAL;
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
    if (args->print) { /* only a real yes/no; a cancel prints nothing */
        if (st.decision == KOGATANA_DECISION_YES) {
            io_out(io, "yes\n");
        } else if (st.decision == KOGATANA_DECISION_NO) {
            io_out(io, "no\n");
        }
    }
    return code;
}

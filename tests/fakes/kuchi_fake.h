/*
 * kuchi_fake - scripted stand-in for Kuchi's terminal I/O BEHAVIOR.
 *
 * It defines the kuchi_* functions of the real <kuchi/kuchi.h> (the header itself is the
 * real one, fetched at the pinned tag; it is never redefined here). The open functions
 * follow Kuchi v0.2.0: kuchi_open needs stdin+stdout terminals (KUCHI_ERR_NOT_TTY),
 * kuchi_open_ex(KUCHI_OPEN_CONTROLLING_TTY) ignores stdio and needs a controlling terminal
 * (KUCHI_ERR_NO_TTY), KUCHI_OPEN_FDS needs terminal fds (KUCHI_ERR_NOT_TTY), bad flags are
 * KUCHI_ERR_ARG, and a failed open leaves nothing open. Keys and resizes go in
 * through kuchi_fake_push_*(), frames passed to kuchi_present() are captured, and every
 * open/close/alt-screen call is counted so a test can prove the terminal was restored.
 *
 * Linking: unit tests link this file instead of the real Kuchi library. When the script
 * runs dry, kuchi_poll() returns KUCHI_ERR_IO (the real one does the same when input is
 * closed), so a test can never hang.
 */
#ifndef KOGATANA_TEST_KUCHI_FAKE_H
#define KOGATANA_TEST_KUCHI_FAKE_H

#include <kuchi/kuchi.h>

#include <stddef.h>

#define KF_MAX_SCRIPT 64
#define KF_MAX_FRAMES 64
#define KF_FRAME_CAP 8192

typedef struct {
    /* configuration (reset by kuchi_fake_reset) */
    int open_result;                /* forced result of kuchi_open / kuchi_open_ex; KUCHI_OK = none */
    int stdio_is_tty;               /* kuchi_open: stdin and stdout are terminals (default 1) */
    int has_controlling_tty;        /* CONTROLLING_TTY: /dev/tty can be opened (default 1) */
    int fds_are_tty;                /* KUCHI_OPEN_FDS: the given fds are terminals (default 1) */
    int enter_alt_result;
    int present_result;             /* returned by every kuchi_present */
    int present_fail_after;         /* make present fail starting with this call (0-based); -1 = never */
    KuchiColorLevel color;
    int cols, rows;

    /* observations */
    int open_calls;                 /* kuchi_open + kuchi_open_ex, successful or not */
    int plain_open_calls;           /* kuchi_open only */
    int open_ex_calls;              /* kuchi_open_ex only */
    int last_opts_null;             /* the opts of the last kuchi_open_ex call were NULL */
    unsigned last_flags;            /* ... its opts->flags (0 when NULL) */
    int last_in_fd, last_out_fd;    /* ... its opts->in_fd / out_fd (0 when NULL) */
    int controlling_opens;          /* successful opens that took the controlling terminal */
    int close_calls;
    int enter_alt_calls;
    int leave_alt_calls;
    int poll_calls;
    int present_calls;
    int is_open;                    /* between a successful open and close */
    int alt_active;                 /* alt screen entered and not left */
    int closed_with_alt_active;     /* close() had to leave the alt screen itself */
    int order_ok;                   /* no call was made outside open..close */
    int nframes;                    /* frames captured (capped at KF_MAX_FRAMES) */
    char frames[KF_MAX_FRAMES][KF_FRAME_CAP];
} KuchiFakeState;

extern KuchiFakeState kuchi_fake;

/* Back to defaults: opens fine, 80x24, KUCHI_COLOR_NONE, empty script, no frames. */
void kuchi_fake_reset(void);

/* Script (consumed in order by kuchi_poll). */
void kuchi_fake_push_key(KuchiKey key, unsigned mods);
void kuchi_fake_push_char(unsigned codepoint, unsigned mods);
void kuchi_fake_push_resize(int cols, int rows);
void kuchi_fake_push_error(int code); /* kuchi_poll returns this negative code once */

/* Parse a script like "y", "esc", "enter", "ctrl+c", "resize:40x10", "x enter y". */
int kuchi_fake_script(const char *script); /* tokens fed, or -1 on a bad token */

/* The last captured frame ("" when none). */
const char *kuchi_fake_last_frame(void);

#endif /* KOGATANA_TEST_KUCHI_FAKE_H */

/*
 * Kogatana - internal shared code of the `kogatana` CLI (C17).
 *
 * Status: internal (see docs/contract.md). The CLI is the public surface; this header only
 * exists so the commands and the unit tests share the same code. The functions here do no
 * terminal I/O, except kogatana_confirm_run(), which is the only code that talks to Kuchi.
 *
 * Conventions: every buffer is caller-owned, all outputs are bounded, nothing is allocated.
 */
#ifndef KOGATANA_KOGATANA_H
#define KOGATANA_KOGATANA_H

#include <irodori/irodori.h>
#include <kuchi/kuchi.h>

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Keep in sync with project(Kogatana VERSION ...) in CMakeLists.txt (checked at configure time). */
#define KOGATANA_VERSION_MAJOR 0
#define KOGATANA_VERSION_MINOR 1
#define KOGATANA_VERSION_PATCH 2

#define KOGATANA_STR_(x) #x
#define KOGATANA_STR(x) KOGATANA_STR_(x)
#define KOGATANA_VERSION_STRING                                                        \
    KOGATANA_STR(KOGATANA_VERSION_MAJOR)                                               \
    "." KOGATANA_STR(KOGATANA_VERSION_MINOR) "." KOGATANA_STR(KOGATANA_VERSION_PATCH)

/* Longest prompt (bytes) accepted from the command line. Longer prompts are a usage error. */
#define KOGATANA_PROMPT_MAX 1024
/* Prompt shown when none is given. */
#define KOGATANA_DEFAULT_PROMPT "Are you sure?"
/* Size of the frame buffer used by the confirm command; a view never needs more. */
#define KOGATANA_VIEW_MAX 8192

/* ------------------------------------------------------------------ */
/* Exit codes (see docs/contract.md)                                   */
/* ------------------------------------------------------------------ */

typedef enum {
    KOGATANA_EXIT_YES = 0,     /* confirmed (also: --help / --version succeeded) */
    KOGATANA_EXIT_NO = 1,      /* answered no, or cancelled (Esc, Ctrl+C, Ctrl+D) */
    KOGATANA_EXIT_USAGE = 2,   /* bad command line */
    KOGATANA_EXIT_NO_TERMINAL = 3, /* no controlling terminal (KUCHI_ERR_NO_TTY) */
    KOGATANA_EXIT_ERROR = 4        /* terminal I/O error, input closed, stdout write failed, ... */
} KogatanaExit;

/* ------------------------------------------------------------------ */
/* Output sink: the only way the code writes text (so tests can capture it) */
/* ------------------------------------------------------------------ */

typedef void (*kogatana_write_fn)(void *ctx, const char *text);

typedef struct {
    kogatana_write_fn out; /* stdout: --help / --version text; the `confirm --print` answer */
    kogatana_write_fn err; /* stderr: usage errors and runtime errors */
    void *ctx;
} KogatanaIo;

/* ------------------------------------------------------------------ */
/* Argument parsing                                                    */
/* ------------------------------------------------------------------ */

typedef enum {
    KOGATANA_CMD_NONE = 0, /* no command (only meaningful as a help topic) */
    KOGATANA_CMD_HELP,
    KOGATANA_CMD_VERSION,
    KOGATANA_CMD_CONFIRM
} KogatanaCommand;

typedef enum {
    KOGATANA_DEFAULT_NONE = 0, /* Enter does nothing; the user must answer y or n */
    KOGATANA_DEFAULT_YES,
    KOGATANA_DEFAULT_NO
} KogatanaDefault;

typedef struct {
    KogatanaCommand command;
    KogatanaCommand help_topic; /* HELP only: CONFIRM for `confirm --help`, NONE for general help */
    const char *prompt;         /* CONFIRM: points into argv or at KOGATANA_DEFAULT_PROMPT */
    KogatanaDefault def;        /* CONFIRM */
    int print;                  /* CONFIRM: 1 = --print: write "yes" / "no" to stdout */
    char error[192];            /* set when the parse fails (sanitized, no newline) */
} KogatanaArgs;

/*
 * Parse a command line. argv[0] is the program name. Returns KOGATANA_EXIT_YES (0) when
 * `out` holds a valid command, or KOGATANA_EXIT_USAGE with out->error filled in.
 * Never writes anything; `out->prompt` borrows from argv.
 */
int kogatana_parse_args(int argc, char *const *argv, KogatanaArgs *out);

/* ------------------------------------------------------------------ */
/* Text helpers                                                        */
/* ------------------------------------------------------------------ */

/*
 * Copy `src` (NUL-terminated, may be NULL = "") to `dst`, making it safe to print on a
 * terminal: C0 controls, DEL and C1 controls (U+0080..U+009F) become a space, and invalid
 * UTF-8 bytes become U+FFFD. Always NUL-terminates when cap > 0 and stops (on a character
 * boundary) when dst is full. Returns the number of bytes written (without the NUL).
 * A worst-case destination is 3 * strlen(src) + 1 bytes.
 */
size_t kogatana_sanitize(char *dst, size_t cap, const char *src);

/* Map Kuchi's capability level to Irodori's own enum. Unknown values map to NONE. */
irodori_color_level kogatana_color_level(KuchiColorLevel level);

/* ------------------------------------------------------------------ */
/* confirm: state machine, view, exit-code mapping                     */
/* ------------------------------------------------------------------ */

typedef enum {
    KOGATANA_DECISION_PENDING = 0,
    KOGATANA_DECISION_YES,
    KOGATANA_DECISION_NO,
    KOGATANA_DECISION_CANCEL
} KogatanaDecision;

typedef struct {
    const char *prompt; /* borrowed; must outlive the state */
    KogatanaDefault def;
    KogatanaDecision decision;
} KogatanaConfirm;

void kogatana_confirm_init(KogatanaConfirm *s, const char *prompt, KogatanaDefault def);

/*
 * Apply one Kuchi event. y/Y -> YES, n/N -> NO, Enter -> the default (ignored when there is
 * none), Esc / Ctrl+C / Ctrl+D -> CANCEL. Everything else (other keys, resize, NULL) leaves
 * the state alone. The first decision is final. Returns the current decision.
 */
KogatanaDecision kogatana_confirm_update(KogatanaConfirm *s, const KuchiEvent *ev);

/*
 * Build the frame for kuchi_present(): clear screen + one styled line (the prompt, cut with
 * irodori_truncate() to the width and ending in U+2026 when cut, then the "[y/n]" hint with the default letter capitalised). `cols` <= 0 means
 * "unknown" and is treated as 80. Returns the byte count (NUL-terminated) or a negative
 * irodori_status when `dst` is too small (all-or-nothing: dst[0] = '\0').
 */
int kogatana_confirm_view(char *dst, size_t cap, const KogatanaConfirm *s, int cols,
                          irodori_color_level level);

/* YES -> 0, NO and CANCEL -> 1, PENDING (no answer was given) -> KOGATANA_EXIT_ERROR. */
int kogatana_confirm_exit_code(KogatanaDecision d);

/*
 * Run the interactive prompt on the CONTROLLING terminal through Kuchi (kuchi_open_ex with
 * KUCHI_OPEN_CONTROLLING_TTY; stdin, stdout and stderr may be anything and are never used for
 * the UI or the keys): open, alt screen, loop, close (always, on every path). Returns a
 * KogatanaExit value. Writes errors to io->err. With args->print, a yes/no answer is written
 * to io->out ("yes\n" / "no\n") AFTER the terminal has been restored; nothing on cancel or
 * on any error.
 */
int kogatana_confirm_run(const KogatanaArgs *args, const KogatanaIo *io);

/* ------------------------------------------------------------------ */
/* Dispatcher                                                          */
/* ------------------------------------------------------------------ */

/* Text printed for `kogatana --help` (topic NONE) and `kogatana confirm --help` (CONFIRM). */
const char *kogatana_help_text(KogatanaCommand topic);

/* The whole program: parse, dispatch, report. Returns the process exit code. */
int kogatana_run(int argc, char *const *argv, const KogatanaIo *io);

#ifdef __cplusplus
}
#endif

#endif /* KOGATANA_KOGATANA_H */

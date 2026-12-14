#include "kuchi_fake.h"

#include <stdlib.h>
#include <string.h>

typedef struct {
    int is_error;
    int error;
    KuchiEvent ev;
} Scripted;

KuchiFakeState kuchi_fake;

static Scripted g_script[KF_MAX_SCRIPT];
static int g_script_len;
static int g_script_pos;
static KuchiTerm *const g_handle = (KuchiTerm *)&g_script_len; /* any stable non-NULL address */

void kuchi_fake_reset(void)
{
    memset(&kuchi_fake, 0, sizeof kuchi_fake);
    kuchi_fake.open_result = KUCHI_OK;
    kuchi_fake.stdio_is_tty = 1;
    kuchi_fake.has_controlling_tty = 1;
    kuchi_fake.fds_are_tty = 1;
    kuchi_fake.enter_alt_result = KUCHI_OK;
    kuchi_fake.present_result = KUCHI_OK;
    kuchi_fake.present_fail_after = -1;
    kuchi_fake.color = KUCHI_COLOR_NONE;
    kuchi_fake.cols = 80;
    kuchi_fake.rows = 24;
    kuchi_fake.order_ok = 1;
    g_script_len = 0;
    g_script_pos = 0;
}

static void push(const Scripted *s)
{
    if (g_script_len < KF_MAX_SCRIPT) {
        g_script[g_script_len++] = *s;
    }
}

void kuchi_fake_push_key(KuchiKey key, unsigned mods)
{
    Scripted s;

    memset(&s, 0, sizeof s);
    s.ev.type = KUCHI_EVENT_KEY;
    s.ev.key = key;
    s.ev.mods = mods;
    push(&s);
}

void kuchi_fake_push_char(unsigned codepoint, unsigned mods)
{
    Scripted s;

    memset(&s, 0, sizeof s);
    s.ev.type = KUCHI_EVENT_KEY;
    s.ev.key = KUCHI_KEY_CHAR;
    s.ev.codepoint = codepoint;
    s.ev.mods = mods;
    push(&s);
}

void kuchi_fake_push_resize(int cols, int rows)
{
    Scripted s;

    memset(&s, 0, sizeof s);
    s.ev.type = KUCHI_EVENT_RESIZE;
    s.ev.cols = cols;
    s.ev.rows = rows;
    push(&s);
}

void kuchi_fake_push_error(int code)
{
    Scripted s;

    memset(&s, 0, sizeof s);
    s.is_error = 1;
    s.error = code;
    push(&s);
}

static const struct {
    const char *name;
    KuchiKey key;
} k_named[] = {
    {"enter", KUCHI_KEY_ENTER}, {"esc", KUCHI_KEY_ESC},   {"tab", KUCHI_KEY_TAB},
    {"up", KUCHI_KEY_UP},       {"down", KUCHI_KEY_DOWN}, {"left", KUCHI_KEY_LEFT},
    {"right", KUCHI_KEY_RIGHT}, {"bs", KUCHI_KEY_BACKSPACE},
};

/* "resize:COLSxROWS" -> 1 and the numbers, else 0. */
static int parse_resize(const char *tok, int *cols, int *rows)
{
    char *end;
    long c;
    long r;

    if (strncmp(tok, "resize:", 7) != 0) {
        return 0;
    }
    c = strtol(tok + 7, &end, 10);
    if (*end != 'x') {
        return 0;
    }
    r = strtol(end + 1, &end, 10);
    if (*end != '\0') {
        return 0;
    }
    *cols = (int)c;
    *rows = (int)r;
    return 1;
}

int kuchi_fake_script(const char *script)
{
    char buf[256];
    char *tok;
    int count = 0;

    if (strlen(script) >= sizeof buf) {
        return -1;
    }
    strcpy(buf, script);
    for (tok = strtok(buf, " "); tok != NULL; tok = strtok(NULL, " ")) {
        unsigned mods = 0;
        size_t i;
        int cols, rows;

        for (;;) {
            if (strncmp(tok, "ctrl+", 5) == 0) {
                mods |= KUCHI_MOD_CTRL;
                tok += 5;
            } else if (strncmp(tok, "alt+", 4) == 0) {
                mods |= KUCHI_MOD_ALT;
                tok += 4;
            } else if (strncmp(tok, "shift+", 6) == 0) {
                mods |= KUCHI_MOD_SHIFT;
                tok += 6;
            } else {
                break;
            }
        }
        if (parse_resize(tok, &cols, &rows)) {
            kuchi_fake_push_resize(cols, rows);
            count++;
            continue;
        }
        for (i = 0; i < sizeof k_named / sizeof k_named[0]; i++) {
            if (strcmp(tok, k_named[i].name) == 0) {
                break;
            }
        }
        if (i < sizeof k_named / sizeof k_named[0]) {
            kuchi_fake_push_key(k_named[i].key, mods);
        } else if (strlen(tok) == 1) {
            kuchi_fake_push_char((unsigned char)tok[0], mods);
        } else {
            return -1;
        }
        count++;
    }
    return count;
}

const char *kuchi_fake_last_frame(void)
{
    return kuchi_fake.nframes > 0 ? kuchi_fake.frames[kuchi_fake.nframes - 1] : "";
}

/* ---- the Kuchi API ---- */

static void check_open(void)
{
    if (!kuchi_fake.is_open) {
        kuchi_fake.order_ok = 0;
    }
}

/* Shared tail of the open functions: a failed open has no effect (nothing is left open). */
static int finish_open(KuchiTerm **out, int tty_ok, int err_if_not, int controlling)
{
    if (kuchi_fake.is_open) {
        return KUCHI_ERR_STATE;
    }
    if (kuchi_fake.open_result != KUCHI_OK) {
        return kuchi_fake.open_result;
    }
    if (!tty_ok) {
        return err_if_not;
    }
    kuchi_fake.is_open = 1;
    kuchi_fake.controlling_opens += controlling;
    *out = g_handle;
    return KUCHI_OK;
}

int kuchi_open(KuchiTerm **out)
{
    kuchi_fake.open_calls++;
    kuchi_fake.plain_open_calls++;
    if (out == NULL) {
        return KUCHI_ERR_ARG;
    }
    *out = NULL;
    return finish_open(out, kuchi_fake.stdio_is_tty, KUCHI_ERR_NOT_TTY, 0);
}

int kuchi_open_ex(KuchiTerm **out, const KuchiOpenOptions *opts)
{
    unsigned flags = opts != NULL ? opts->flags : 0u;

    kuchi_fake.open_calls++;
    kuchi_fake.open_ex_calls++;
    kuchi_fake.last_opts_null = opts == NULL;
    kuchi_fake.last_flags = flags;
    kuchi_fake.last_in_fd = opts != NULL ? opts->in_fd : 0;
    kuchi_fake.last_out_fd = opts != NULL ? opts->out_fd : 0;
    if (out == NULL) {
        return KUCHI_ERR_ARG;
    }
    *out = NULL;
    if ((flags & ~(KUCHI_OPEN_CONTROLLING_TTY | KUCHI_OPEN_FDS)) != 0u ||
        ((flags & KUCHI_OPEN_CONTROLLING_TTY) != 0u && (flags & KUCHI_OPEN_FDS) != 0u)) {
        return KUCHI_ERR_ARG;
    }
    if (flags == KUCHI_OPEN_CONTROLLING_TTY) {
        /* stdin / stdout / stderr are ignored on purpose */
        return finish_open(out, kuchi_fake.has_controlling_tty, KUCHI_ERR_NO_TTY, 1);
    }
    if (flags == KUCHI_OPEN_FDS) {
        if (opts->in_fd < 0 || opts->out_fd < 0) {
            return KUCHI_ERR_ARG;
        }
        return finish_open(out, kuchi_fake.fds_are_tty, KUCHI_ERR_NOT_TTY, 0);
    }
    return finish_open(out, kuchi_fake.stdio_is_tty, KUCHI_ERR_NOT_TTY, 0); /* = kuchi_open */
}

void kuchi_close(KuchiTerm *t)
{
    if (t == NULL) {
        return;
    }
    kuchi_fake.close_calls++;
    if (kuchi_fake.alt_active) {
        kuchi_fake.closed_with_alt_active = 1;
        kuchi_fake.alt_active = 0;
    }
    kuchi_fake.is_open = 0;
}

int kuchi_enter_alt(KuchiTerm *t)
{
    (void)t;
    check_open();
    kuchi_fake.enter_alt_calls++;
    if (kuchi_fake.enter_alt_result != KUCHI_OK) {
        return kuchi_fake.enter_alt_result;
    }
    kuchi_fake.alt_active = 1;
    return KUCHI_OK;
}

int kuchi_leave_alt(KuchiTerm *t)
{
    (void)t;
    check_open();
    kuchi_fake.leave_alt_calls++;
    kuchi_fake.alt_active = 0;
    return KUCHI_OK;
}

KuchiColorLevel kuchi_color_level(const KuchiTerm *t)
{
    (void)t;
    return kuchi_fake.color;
}

void kuchi_size(const KuchiTerm *t, int *cols, int *rows)
{
    (void)t;
    if (cols != NULL) {
        *cols = kuchi_fake.cols;
    }
    if (rows != NULL) {
        *rows = kuchi_fake.rows;
    }
}

int kuchi_poll(KuchiTerm *t, KuchiEvent *ev, int timeout_ms)
{
    (void)t;
    (void)timeout_ms;
    check_open();
    kuchi_fake.poll_calls++;
    if (ev == NULL) {
        return KUCHI_ERR_ARG;
    }
    if (g_script_pos >= g_script_len) {
        return KUCHI_ERR_IO; /* input closed */
    }
    {
        const Scripted *s = &g_script[g_script_pos++];

        if (s->is_error) {
            return s->error;
        }
        *ev = s->ev;
        if (ev->type == KUCHI_EVENT_RESIZE) {
            kuchi_fake.cols = ev->cols;
            kuchi_fake.rows = ev->rows;
        }
    }
    return 1;
}

int kuchi_present(KuchiTerm *t, const char *frame, size_t len)
{
    (void)t;
    check_open();
    if (frame == NULL && len != 0) {
        return KUCHI_ERR_ARG;
    }
    if (kuchi_fake.present_fail_after >= 0 &&
        kuchi_fake.present_calls >= kuchi_fake.present_fail_after) {
        kuchi_fake.present_calls++;
        return KUCHI_ERR_IO;
    }
    if (kuchi_fake.present_result != KUCHI_OK) {
        kuchi_fake.present_calls++;
        return kuchi_fake.present_result;
    }
    if (kuchi_fake.nframes < KF_MAX_FRAMES && len < KF_FRAME_CAP) {
        memcpy(kuchi_fake.frames[kuchi_fake.nframes], frame, len);
        kuchi_fake.frames[kuchi_fake.nframes][len] = '\0';
        kuchi_fake.nframes++;
    }
    kuchi_fake.present_calls++;
    return KUCHI_OK;
}

const char *kuchi_strerror(int code)
{
    switch (code) {
    case KUCHI_OK:
        return "ok";
    case KUCHI_ERR_NOT_TTY:
        return "fake: not a tty";
    case KUCHI_ERR_NO_TTY:
        return "fake: no controlling terminal";
    case KUCHI_ERR_IO:
        return "fake: I/O error";
    case KUCHI_ERR_UNSUPPORTED:
        return "fake: unsupported";
    default:
        return "fake: error";
    }
}

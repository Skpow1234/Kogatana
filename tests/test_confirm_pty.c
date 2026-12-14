/*
 * Integration test (label: integration, Linux): runs the real `kogatana` binary (real Kuchi,
 * real Irodori) inside a pseudo-terminal that this test creates, drives it with keys and checks
 * what it drew, its exit status and that the terminal modes are restored on every exit path.
 *
 * Deterministic by construction: every step waits (bounded) for specific output before the
 * next input is sent; nothing relies on sleeping.
 *
 * usage: test_confirm_pty <path-to-kogatana> <scenario>
 */
#define _DEFAULT_SOURCE
#define _POSIX_C_SOURCE 200809L

#include <fcntl.h>
#include <poll.h>
#include <pty.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/resource.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>

#define EXPECT_TIMEOUT_MS 8000

/* The version the binary must report: handed in by tests/CMakeLists.txt (project(VERSION)). */
#define STR_(x) #x
#define STR(x) STR_(x)
#define EXPECT_VERSION \
    STR(KOGATANA_EXPECT_MAJOR) "." STR(KOGATANA_EXPECT_MINOR) "." STR(KOGATANA_EXPECT_PATCH)
#define ALT_ENTER "\x1b[?1049h"
#define ALT_LEAVE "\x1b[?1049l"

static int g_failures;

#define CHECK(cond) \
    do { \
        if (!(cond)) { \
            g_failures++; \
            fprintf(stderr, "%s:%d: CHECK FAILED: %s\n", __FILE__, __LINE__, #cond); \
        } \
    } while (0)

typedef struct {
    int            master;
    int            slave; /* kept open by the parent: stable termios view, no EIO */
    pid_t          pid;
    unsigned char  buf[1 << 18];
    size_t         len;
    size_t         mark; /* expectations match after this offset, in order */
    struct termios orig;
    int            reaped;
    int            status;
    int            out_rd;       /* read end of the stdout pipe (OUT_PIPE), else -1 */
    int            in_rd;        /* read end of the stdin pipe (IN_PIPE), else -1 */
    char           out_path[64]; /* the stdout file (OUT_FILE), else "" */
} Session;

static Session S;
static const char *g_bin;

static int64_t now_ms(void)
{
    struct timespec ts;

    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (int64_t)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

static void dump_tail(void)
{
    size_t i = S.len > 600 ? S.len - 600 : 0;

    fprintf(stderr, "  last output bytes: ");
    for (; i < S.len; i++) {
        unsigned char c = S.buf[i];

        if (c >= 0x20 && c < 0x7F) {
            fputc(c, stderr);
        } else {
            fprintf(stderr, "\\x%02x", c);
        }
    }
    fputc('\n', stderr);
}

/* What fd 0 / fd 1 of the child are. The pty is ALWAYS its controlling terminal (setsid +
   TIOCSCTTY); only the standard streams vary, which is the whole point of Kuchi v0.2.0. */
typedef enum { IN_PTY, IN_NULL, IN_PIPE } InMode;
typedef enum { OUT_PTY, OUT_PIPE, OUT_FILE, OUT_FULL } OutMode;

#define IN_PIPE_DATA "y\n" /* what a piped stdin holds: it must stay unread */

/* Start `kogatana <args...>`; stderr is the pty unless err_null. */
static int start_io(int cols, int rows, int color, int err_null, InMode in_mode,
                    OutMode out_mode, const char *const *args)
{
    struct winsize ws;
    int child_in = -1;
    int child_out = -1;
    int p[2];

    memset(&S, 0, sizeof S);
    S.out_rd = -1;
    S.in_rd = -1;
    memset(&ws, 0, sizeof ws);
    ws.ws_col = (unsigned short)cols;
    ws.ws_row = (unsigned short)rows;
    if (openpty(&S.master, &S.slave, NULL, NULL, &ws) != 0) {
        perror("openpty");
        return -1;
    }
    if (tcgetattr(S.slave, &S.orig) != 0) {
        perror("tcgetattr");
        return -1;
    }
    child_in = S.slave;
    child_out = S.slave;
    if (in_mode == IN_NULL) {
        child_in = open("/dev/null", O_RDONLY);
    } else if (in_mode == IN_PIPE) {
        if (pipe(p) != 0 || write(p[1], IN_PIPE_DATA, strlen(IN_PIPE_DATA)) < 0) {
            perror("pipe");
            return -1;
        }
        close(p[1]); /* the child sees the data, then EOF */
        child_in = p[0];
        S.in_rd = p[0]; /* the parent keeps the read end: data the child consumed is gone */
        fcntl(S.in_rd, F_SETFL, fcntl(S.in_rd, F_GETFL) | O_NONBLOCK);
    }
    if (out_mode == OUT_PIPE) {
        if (pipe(p) != 0) {
            perror("pipe");
            return -1;
        }
        S.out_rd = p[0];
        child_out = p[1];
    } else if (out_mode == OUT_FILE) {
        snprintf(S.out_path, sizeof S.out_path, "/tmp/kogatana-pty-%d-XXXXXX", (int)getpid());
        child_out = mkstemp(S.out_path);
    } else if (out_mode == OUT_FULL) {
        child_out = open("/dev/full", O_WRONLY);
    }
    if (child_in < 0 || child_out < 0) {
        perror("redirect");
        return -1;
    }
    S.pid = fork();
    if (S.pid < 0) {
        perror("fork");
        return -1;
    }
    if (S.pid == 0) {
        struct rlimit nocore = {0, 0};
        sigset_t none;
        const char *argv[16];
        int n = 0;

        close(S.master);
        if (S.out_rd >= 0) {
            close(S.out_rd);
        }
        setsid();
        if (ioctl(S.slave, TIOCSCTTY, 0) != 0) {
            _exit(125);
        }
        dup2(child_in, 0);
        dup2(child_out, 1);
        if (err_null) {
            int devnull = open("/dev/null", O_WRONLY);

            dup2(devnull, 2);
            if (devnull > 2) {
                close(devnull);
            }
        } else {
            dup2(S.slave, 2);
        }
        if (S.slave > 2) {
            close(S.slave);
        }
        if (child_in > 2) {
            close(child_in);
        }
        if (child_out > 2) {
            close(child_out);
        }
        if (S.in_rd > 2) {
            close(S.in_rd);
        }
        sigemptyset(&none);
        sigprocmask(SIG_SETMASK, &none, NULL);
        setrlimit(RLIMIT_CORE, &nocore);
        /* color: 0 none (NO_COLOR), 1 truecolor, 2 xterm-256color, 3 plain xterm (16 colors) */
        setenv("TERM", color == 3 ? "xterm" : "xterm-256color", 1);
        unsetenv("WT_SESSION");
        if (color != 0) {
            if (color == 1) {
                setenv("COLORTERM", "truecolor", 1);
            } else {
                unsetenv("COLORTERM");
            }
            unsetenv("NO_COLOR");
        } else {
            unsetenv("COLORTERM");
            setenv("NO_COLOR", "1", 1);
        }
        argv[n++] = g_bin;
        while (*args != NULL && n < 15) {
            argv[n++] = *args++;
        }
        argv[n] = NULL;
        execv(g_bin, (char *const *)argv);
        _exit(127);
    }
    if (in_mode == IN_NULL) {
        close(child_in);
    }
    if (out_mode != OUT_PTY) {
        close(child_out); /* the pipe's write end / the file: the child owns it now */
    }
    return 0;
}

static int start_full(int cols, int rows, int color, int err_null, const char *const *args)
{
    return start_io(cols, rows, color, err_null, IN_PTY, OUT_PTY, args);
}
static int start(const char *const *args)
{
    return start_full(80, 24, 0, 0, args);
}

static void pump(int ms)
{
    struct pollfd p;

    p.fd = S.master;
    p.events = POLLIN;
    p.revents = 0;
    if (poll(&p, 1, ms) > 0 && (p.revents & POLLIN) && S.len < sizeof S.buf) {
        ssize_t n = read(S.master, S.buf + S.len, sizeof S.buf - S.len);

        if (n > 0) {
            S.len += (size_t)n;
        }
    }
}

static int find_from(const char *needle, size_t from, size_t *pos)
{
    size_t nl = strlen(needle);
    size_t i;

    if (S.len < nl) {
        return 0;
    }
    for (i = from; i + nl <= S.len; i++) {
        if (memcmp(S.buf + i, needle, nl) == 0) {
            *pos = i;
            return 1;
        }
    }
    return 0;
}

/* Wait (bounded) until `needle` shows up after the previous match. */
static int expect(const char *needle)
{
    const int64_t deadline = now_ms() + EXPECT_TIMEOUT_MS;
    size_t pos;

    for (;;) {
        if (find_from(needle, S.mark, &pos)) {
            S.mark = pos + strlen(needle);
            return 1;
        }
        if (now_ms() >= deadline) {
            fprintf(stderr, "  timed out waiting for output: \"%s\"\n", needle);
            dump_tail();
            return 0;
        }
        pump(50);
    }
}

static int output_contains(const char *needle)
{
    size_t pos;

    return find_from(needle, 0, &pos);
}

static void send_keys(const char *s)
{
    size_t n = strlen(s);

    if (write(S.master, s, n) != (ssize_t)n) {
        perror("write master");
    }
}

static int wait_exit(void)
{
    const int64_t deadline = now_ms() + EXPECT_TIMEOUT_MS;

    while (!S.reaped) {
        pid_t r = waitpid(S.pid, &S.status, WNOHANG);

        if (r == S.pid) {
            S.reaped = 1;
            break;
        }
        if (now_ms() >= deadline) {
            fprintf(stderr, "  child did not exit; killing it\n");
            kill(S.pid, SIGKILL);
            waitpid(S.pid, &S.status, 0);
            S.reaped = 1;
            return 0;
        }
        pump(20);
    }
    while (S.len < sizeof S.buf) { /* collect output written just before exit */
        size_t before = S.len;

        pump(0);
        if (S.len == before) {
            break;
        }
    }
    return 1;
}

static void finish_session(void)
{
    if (!S.reaped && S.pid > 0) {
        kill(S.pid, SIGKILL);
        waitpid(S.pid, &S.status, 0);
        S.reaped = 1;
    }
    close(S.master);
    close(S.slave);
    if (S.out_rd >= 0) {
        close(S.out_rd);
    }
    if (S.in_rd >= 0) {
        close(S.in_rd);
    }
    if (S.out_path[0] != '\0') {
        unlink(S.out_path);
    }
}

static int termios_restored(void)
{
    struct termios now;

    if (tcgetattr(S.slave, &now) != 0) {
        return 0;
    }
    return now.c_iflag == S.orig.c_iflag && now.c_oflag == S.orig.c_oflag &&
           now.c_cflag == S.orig.c_cflag && now.c_lflag == S.orig.c_lflag &&
           memcmp(now.c_cc, S.orig.c_cc, sizeof now.c_cc) == 0;
}

static int termios_is_raw(void)
{
    struct termios now;

    if (tcgetattr(S.slave, &now) != 0) {
        return 0;
    }
    return (now.c_lflag & (ICANON | ECHO | ISIG)) == 0 && (now.c_iflag & ICRNL) == 0;
}

/* The state after a normal exit: exit code, restored modes, alt screen left. */
static void check_exit(int code)
{
    CHECK(wait_exit());
    CHECK(WIFEXITED(S.status) && WEXITSTATUS(S.status) == code);
    if (WIFEXITED(S.status) && WEXITSTATUS(S.status) != code) {
        fprintf(stderr, "  exit status %d, expected %d\n", WEXITSTATUS(S.status), code);
    }
    CHECK(termios_restored());
    CHECK(output_contains(ALT_LEAVE));
}

/* Spawn, wait for the alt screen and the first frame; the terminal must be raw by then. */
static int start_and_wait(const char *const *args, const char *frame_text)
{
    if (start(args) != 0) {
        return 0;
    }
    if (!expect(ALT_ENTER) || !expect(frame_text)) {
        return 0;
    }
    CHECK(termios_is_raw());
    return 1;
}

/* ---- scenarios on a real pty ---- */

static void answer(const char *const *args, const char *frame_text, const char *keys, int code)
{
    if (!start_and_wait(args, frame_text)) {
        CHECK(0);
        finish_session();
        return;
    }
    send_keys(keys);
    CHECK(expect(ALT_LEAVE));
    check_exit(code);
    finish_session();
}

static void scenario_yes_key(void)
{
    static const char *const a[] = {"confirm", "Apply changes?", NULL};

    answer(a, "Apply changes? [y/n]", "y", 0);
}

static void scenario_no_key(void)
{
    static const char *const a[] = {"confirm", "--prompt", "Apply changes?", NULL};

    answer(a, "Apply changes? [y/n]", "n", 1);
}

static void scenario_enter_default_yes(void)
{
    static const char *const a[] = {"confirm", "--default", "yes", "Continue?", NULL};

    answer(a, "Continue? [Y/n]", "\r", 0);
}

static void scenario_enter_default_no(void)
{
    static const char *const a[] = {"confirm", "--default=no", "Continue?", NULL};

    answer(a, "Continue? [y/N]", "\r", 1);
}

static void scenario_enter_without_default(void)
{
    static const char *const a[] = {"confirm", "Continue?", NULL};

    if (!start_and_wait(a, "Continue? [y/n]")) {
        CHECK(0);
        finish_session();
        return;
    }
    send_keys("\r");
    pump(200);
    {
        pid_t r = waitpid(S.pid, &S.status, WNOHANG);

        CHECK(r == 0); /* Enter must not answer when there is no default */
        if (r == S.pid) {
            S.reaped = 1;
        }
    }
    send_keys("y");
    CHECK(expect(ALT_LEAVE));
    check_exit(0);
    finish_session();
}

static void scenario_esc(void)
{
    static const char *const a[] = {"confirm", "--default", "yes", "Q?", NULL};

    answer(a, "Q? [Y/n]", "\x1b", 1);
}

static void scenario_ctrl_c(void)
{
    static const char *const a[] = {"confirm", "--default", "yes", "Q?", NULL};

    answer(a, "Q? [Y/n]", "\x03", 1);
}

static void scenario_ctrl_d(void)
{
    static const char *const a[] = {"confirm", "Q?", NULL};

    answer(a, "Q? [y/n]", "\x04", 1);
}

static void scenario_other_keys_are_ignored(void)
{
    static const char *const a[] = {"confirm", "Q?", NULL};

    /* arrows, letters, Tab, a lone ctrl+letter: none of them may answer; then Y does */
    answer(a, "Q? [y/n]", "\x1b[A\x1b[Bx\tq\x01Y", 0);
}

static void scenario_resize(void)
{
    static const char *const a[] = {"confirm", "Do you really want to delete everything?", NULL};
    struct winsize ws;

    if (!start_and_wait(a, "Do you really want to delete everything? [y/n]")) {
        CHECK(0);
        finish_session();
        return;
    }
    memset(&ws, 0, sizeof ws);
    ws.ws_col = 24;
    ws.ws_row = 10;
    CHECK(ioctl(S.master, TIOCSWINSZ, &ws) == 0);
    CHECK(expect("Do you really wan\xE2\x80\xA6 [y/n]")); /* redrawn and clipped to 24 columns */
    CHECK(termios_is_raw());
    send_keys("y");
    CHECK(expect(ALT_LEAVE));
    check_exit(0);
    finish_session();
}

static void scenario_sigterm(void)
{
    static const char *const a[] = {"confirm", "Q?", NULL};

    if (!start_and_wait(a, "Q? [y/n]")) {
        CHECK(0);
        finish_session();
        return;
    }
    kill(S.pid, SIGTERM);
    CHECK(wait_exit());
    CHECK(WIFSIGNALED(S.status) && WTERMSIG(S.status) == SIGTERM);
    CHECK(termios_restored()); /* Kuchi's fatal-signal handler restored the modes */
    CHECK(output_contains(ALT_LEAVE));
    finish_session();
}

static void scenario_sigint_signal(void)
{
    static const char *const a[] = {"confirm", "Q?", NULL};

    if (!start_and_wait(a, "Q? [y/n]")) {
        CHECK(0);
        finish_session();
        return;
    }
    kill(S.pid, SIGINT); /* a real SIGINT (e.g. `kill -INT`), not the Ctrl+C key */
    CHECK(wait_exit());
    CHECK(WIFSIGNALED(S.status) && WTERMSIG(S.status) == SIGINT);
    CHECK(termios_restored());
    CHECK(output_contains(ALT_LEAVE));
    finish_session();
}

static void scenario_stderr_redirected(void)
{
    static const char *const a[] = {"confirm", "Q?", NULL};

    /* `kogatana confirm 2>/dev/null` and `2>log`: the UI is not on stderr, so it still works */
    if (start_full(80, 24, 0, 1, a) != 0 || !expect(ALT_ENTER) || !expect("Q? [y/n]")) {
        CHECK(0);
        finish_session();
        return;
    }
    send_keys("y");
    CHECK(expect(ALT_LEAVE));
    check_exit(0);
    finish_session();
}

static void scenario_truecolor_frame(void)
{
    static const char *const a[] = {"confirm", "--default", "yes", "Go?", NULL};

    if (start_full(80, 24, 1, 0, a) != 0 || !expect(ALT_ENTER) ||
        !expect("\x1b[1mGo?\x1b[0m ") || !expect("\x1b[1;38;2;86;182;194mY\x1b[0m")) {
        CHECK(0);
        dump_tail();
        finish_session();
        return;
    }
    send_keys("n");
    CHECK(expect(ALT_LEAVE));
    check_exit(1);
    finish_session();
}

/* 256-color terminal: the single truecolor accent is degraded by Irodori (#56B6C2 -> index 73). */
static void scenario_color256_frame(void)
{
    static const char *const a[] = {"confirm", "--default", "no", "Go?", NULL};

    if (start_full(80, 24, 2, 0, a) != 0 || !expect(ALT_ENTER) ||
        !expect("\x1b[1mGo?\x1b[0m ") || !expect("\x1b[1;38;5;73mN\x1b[0m")) {
        CHECK(0);
        dump_tail();
        finish_session();
        return;
    }
    CHECK(!output_contains("38;2;"));
    send_keys("y");
    CHECK(expect(ALT_LEAVE));
    check_exit(0);
    finish_session();
}

/* 16-color terminal: the accent is degraded to cyan (SGR 36), no 38;5 / 38;2 sequences. */
static void scenario_color16_frame(void)
{
    static const char *const a[] = {"confirm", "--default", "yes", "Go?", NULL};

    if (start_full(80, 24, 3, 0, a) != 0 || !expect(ALT_ENTER) ||
        !expect("\x1b[1mGo?\x1b[0m ") || !expect("\x1b[1;36mY\x1b[0m")) {
        CHECK(0);
        dump_tail();
        finish_session();
        return;
    }
    CHECK(!output_contains("38;2;"));
    CHECK(!output_contains("38;5;"));
    send_keys("n");
    CHECK(expect(ALT_LEAVE));
    check_exit(1);
    finish_session();
}
static void scenario_hostile_prompt(void)
{
    static const char *const a[] = {"confirm", "evil\x1b]0;pwned\x07 title\x1b[2J", NULL};

    if (!start_and_wait(a, "evil ]0;pwned  title [2J [y/n]")) {
        CHECK(0);
        finish_session();
        return;
    }
    CHECK(!output_contains("\x1b]0;"));
    send_keys("n");
    CHECK(expect(ALT_LEAVE));
    check_exit(1);
    finish_session();
}

static void scenario_utf8_prompt(void)
{
    static const char *const a[] = {"confirm", "\xE7\xA2\xBA\xE8\xAA\x8D\xE3\x81\x97\xE3\x81\xBE\xE3\x81\x99\xE3\x81\x8B?", NULL};

    answer(a, "\xE7\xA2\xBA\xE8\xAA\x8D\xE3\x81\x97\xE3\x81\xBE\xE3\x81\x99\xE3\x81\x8B? [y/n]", "y", 0);
}

/* ---- stdin / stdout are NOT the terminal (Kuchi v0.2.0: the prompt uses the controlling tty) ---- */

/* Read what the child wrote to stdout (pipe or file) once it has exited; returns the byte count. */
static size_t read_stdout(unsigned char *dst, size_t cap)
{
    size_t len = 0;
    int fd = S.out_rd;

    if (S.out_path[0] != '\0') {
        fd = open(S.out_path, O_RDONLY);
    }
    if (fd < 0) {
        return 0;
    }
    while (len < cap) {
        ssize_t n = read(fd, dst + len, cap - len);

        if (n <= 0) {
            break; /* EOF: the child is gone and every write end is closed */
        }
        len += (size_t)n;
    }
    if (fd != S.out_rd) {
        close(fd);
    }
    return len;
}

/* stdout must hold exactly `want` and no escape sequence (the UI is never on stdout). */
static void check_stdout(const char *want)
{
    unsigned char got[256];
    size_t n = read_stdout(got, sizeof got);

    CHECK(n == strlen(want) && memcmp(got, want, n) == 0);
    CHECK(memchr(got, 0x1B, n) == NULL);
    if (n != strlen(want) || memcmp(got, want, n) != 0) {
        fprintf(stderr, "  stdout was %zu bytes, expected \"%s\"\n", n, want);
    }
}

/* A piped stdin must come back untouched: the keys come from the terminal, not from stdin. */
static void check_stdin_unread(void)
{
    char left[64];
    ssize_t n = read(S.in_rd, left, sizeof left);

    CHECK(n == (ssize_t)strlen(IN_PIPE_DATA) && memcmp(left, IN_PIPE_DATA, (size_t)n) == 0);
}

/* Run with the given stdin/stdout, type `keys` on the terminal, check exit code and stdout. */
static void redirected(InMode in, OutMode out, const char *const *args, const char *frame_text,
                       const char *keys, int code, const char *want_stdout)
{
    if (start_io(80, 24, 0, 0, in, out, args) != 0 || !expect(ALT_ENTER) ||
        !expect(frame_text)) { /* the prompt is drawn on the terminal, wherever stdout goes */
        CHECK(0);
        finish_session();
        return;
    }
    CHECK(termios_is_raw());
    send_keys(keys);
    CHECK(expect(ALT_LEAVE));
    check_exit(code);
    if (out != OUT_PTY && out != OUT_FULL) {
        check_stdout(want_stdout);
    }
    if (in == IN_PIPE) {
        check_stdin_unread();
    }
    finish_session();
}

/* `x=$(kogatana confirm "Q?")`: stdout is a pipe, stdin is the terminal. */
static void scenario_redirect_stdout_pipe_yes(void)
{
    static const char *const a[] = {"confirm", "Q?", NULL};

    redirected(IN_PTY, OUT_PIPE, a, "Q? [y/n]", "y", 0, "");
}

/* `kogatana confirm "Q?" > file < /dev/null`: both redirected. */
static void scenario_redirect_stdout_file_no(void)
{
    static const char *const a[] = {"confirm", "Q?", NULL};

    redirected(IN_NULL, OUT_FILE, a, "Q? [y/n]", "n", 1, "");
}

static void scenario_redirect_enter_default(void)
{
    static const char *const a[] = {"confirm", "--default", "yes", "Q?", NULL};

    redirected(IN_NULL, OUT_PIPE, a, "Q? [Y/n]", "\r", 0, "");
}

/* `echo y | kogatana confirm`: the piped "y" must NOT answer; the terminal key does. */
static void scenario_redirect_stdin_pipe_is_not_read(void)
{
    static const char *const a[] = {"confirm", "--print", "Q?", NULL};

    redirected(IN_PIPE, OUT_FILE, a, "Q? [y/n]", "n", 1, "no\n");
}

static void scenario_redirect_esc(void)
{
    static const char *const a[] = {"confirm", "--print", "--default", "yes", "Q?", NULL};

    redirected(IN_NULL, OUT_FILE, a, "Q? [Y/n]", "\x1b", 1, "");
}

static void scenario_redirect_ctrl_c(void)
{
    static const char *const a[] = {"confirm", "--print", "Q?", NULL};

    redirected(IN_PIPE, OUT_PIPE, a, "Q? [y/n]", "\x03", 1, "");
}

static void scenario_redirect_ctrl_d(void)
{
    static const char *const a[] = {"confirm", "--print", "Q?", NULL};

    redirected(IN_NULL, OUT_PIPE, a, "Q? [y/n]", "\x04", 1, "");
}

static void scenario_redirect_other_keys_are_ignored(void)
{
    static const char *const a[] = {"confirm", "--print", "Q?", NULL};

    redirected(IN_NULL, OUT_PIPE, a, "Q? [y/n]", "\x1b[A\x1b[Bx\tq\x01Y", 0, "yes\n");
}

static void scenario_redirect_resize(void)
{
    static const char *const a[] = {"confirm", "--print", "Do you really want to delete everything?",
                                    NULL};
    struct winsize ws;

    if (start_io(80, 24, 0, 0, IN_NULL, OUT_PIPE, a) != 0 || !expect(ALT_ENTER) ||
        !expect("Do you really want to delete everything? [y/n]")) {
        CHECK(0);
        finish_session();
        return;
    }
    memset(&ws, 0, sizeof ws);
    ws.ws_col = 24;
    ws.ws_row = 10;
    CHECK(ioctl(S.master, TIOCSWINSZ, &ws) == 0);
    CHECK(expect("Do you really wan\xE2\x80\xA6 [y/n]")); /* redrawn on the terminal, clipped */
    CHECK(termios_is_raw());
    send_keys("y");
    CHECK(expect(ALT_LEAVE));
    check_exit(0);
    check_stdout("yes\n");
    finish_session();
}

/* Everything redirected at once: stdin, stdout and stderr are not the terminal. */
static void scenario_redirect_all_three(void)
{
    static const char *const a[] = {"confirm", "--print", "Q?", NULL};

    if (start_io(80, 24, 0, 1, IN_NULL, OUT_FILE, a) != 0 || !expect(ALT_ENTER) ||
        !expect("Q? [y/n]")) {
        CHECK(0);
        finish_session();
        return;
    }
    send_keys("y");
    CHECK(expect(ALT_LEAVE));
    check_exit(0);
    check_stdout("yes\n");
    finish_session();
}

static void scenario_redirect_sigterm(void)
{
    static const char *const a[] = {"confirm", "--print", "Q?", NULL};

    if (start_io(80, 24, 0, 0, IN_PIPE, OUT_FILE, a) != 0 || !expect(ALT_ENTER) ||
        !expect("Q? [y/n]")) {
        CHECK(0);
        finish_session();
        return;
    }
    kill(S.pid, SIGTERM);
    CHECK(wait_exit());
    CHECK(WIFSIGNALED(S.status) && WTERMSIG(S.status) == SIGTERM);
    CHECK(termios_restored()); /* Kuchi restores the controlling terminal it opened */
    CHECK(output_contains(ALT_LEAVE));
    check_stdout(""); /* killed before answering: nothing printed */
    finish_session();
}

/* --print: `x=$(kogatana confirm --print "Q?")` yields the answer. */
static void scenario_print_yes_pipe(void)
{
    static const char *const a[] = {"confirm", "--print", "Q?", NULL};

    redirected(IN_PTY, OUT_PIPE, a, "Q? [y/n]", "y", 0, "yes\n");
}

static void scenario_print_no_file(void)
{
    static const char *const a[] = {"confirm", "Q?", "--print", NULL};

    redirected(IN_NULL, OUT_FILE, a, "Q? [y/n]", "n", 1, "no\n");
}

static void scenario_print_enter_default(void)
{
    static const char *const yes[] = {"confirm", "--print", "-d", "yes", "Q?", NULL};
    static const char *const no[] = {"confirm", "--print", "-d", "no", "Q?", NULL};

    redirected(IN_NULL, OUT_PIPE, yes, "Q? [Y/n]", "\r", 0, "yes\n");
    redirected(IN_NULL, OUT_PIPE, no, "Q? [y/N]", "\r", 1, "no\n");
}

/* With a terminal as stdout, --print writes after the alt screen is left, on the normal screen. */
static void scenario_print_on_the_terminal(void)
{
    static const char *const a[] = {"confirm", "--print", "Q?", NULL};

    if (start_io(80, 24, 0, 0, IN_PTY, OUT_PTY, a) != 0 || !expect(ALT_ENTER) ||
        !expect("Q? [y/n]")) {
        CHECK(0);
        finish_session();
        return;
    }
    send_keys("y");
    CHECK(expect(ALT_LEAVE));
    CHECK(expect("yes\r\n")); /* cooked mode again: the newline is translated */
    check_exit(0);
    finish_session();
}

/* The answer cannot be written (stdout is /dev/full): never claim success. */
static void scenario_print_stdout_not_writable(void)
{
    static const char *const a[] = {"confirm", "--print", "Q?", NULL};

    if (start_io(80, 24, 0, 0, IN_PTY, OUT_FULL, a) != 0 || !expect(ALT_ENTER) ||
        !expect("Q? [y/n]")) {
        CHECK(0);
        finish_session();
        return;
    }
    send_keys("y");
    CHECK(expect(ALT_LEAVE));
    CHECK(expect("kogatana: cannot write to stdout")); /* on stderr = the terminal, after restore */
    check_exit(4);
    finish_session();
}

/* Without --print nothing is written, so a full stdout does not matter. */
static void scenario_stdout_not_writable_without_print(void)
{
    static const char *const a[] = {"confirm", "Q?", NULL};

    redirected(IN_PTY, OUT_FULL, a, "Q? [y/n]", "y", 0, "");
}
/* ---- scenarios without a terminal on one or both ends ---- */

typedef enum { K_NULL, K_PIPE, K_PTY } Kind;

typedef struct {
    int status;
    char out[4096];
    char err[4096];
    struct termios before, after;
    int have_term;
    ssize_t pty_bytes; /* bytes the child wrote to the pty (it must be none when refused) */
} Captured;

static void drain(int fd, char *dst, size_t cap)
{
    size_t len = 0;

    for (;;) {
        ssize_t n = read(fd, dst + len, cap - 1 - len);

        if (n <= 0) {
            break;
        }
        len += (size_t)n;
        if (len >= cap - 1) {
            break;
        }
    }
    dst[len] = '\0';
}

/* Run kogatana with stdin/stdout of the given kinds; stderr is always a pipe. The child is a
   session leader WITHOUT a controlling terminal (setsid, no TIOCSCTTY), like a daemon, a
   `setsid` job or most CI runners: Kuchi cannot open /dev/tty, whatever fds 0/1 are. */
static int run_captured(const char *const *args, Kind in_kind, Kind out_kind, Captured *c)
{
    int in_pipe[2] = {-1, -1};
    int out_pipe[2] = {-1, -1};
    int err_pipe[2];
    int pty_master = -1, pty_slave = -1;
    pid_t pid;

    memset(c, 0, sizeof *c);
    if (pipe(err_pipe) != 0) {
        return -1;
    }
    if (in_kind == K_PIPE && pipe(in_pipe) != 0) {
        return -1;
    }
    if (out_kind == K_PIPE && pipe(out_pipe) != 0) {
        return -1;
    }
    if (in_kind == K_PTY || out_kind == K_PTY) {
        if (openpty(&pty_master, &pty_slave, NULL, NULL, NULL) != 0) {
            return -1;
        }
        c->have_term = tcgetattr(pty_slave, &c->before) == 0;
    }
    pid = fork();
    if (pid < 0) {
        return -1;
    }
    if (pid == 0) {
        const char *argv[16];
        int n = 0;
        int devnull = open("/dev/null", O_RDWR);

        setsid();
        dup2(in_kind == K_NULL ? devnull : in_kind == K_PIPE ? in_pipe[0] : pty_slave, 0);
        dup2(out_kind == K_NULL ? devnull : out_kind == K_PIPE ? out_pipe[1] : pty_slave, 1);
        dup2(err_pipe[1], 2);
        {
            int fds[] = {in_pipe[0], in_pipe[1], out_pipe[0], out_pipe[1], err_pipe[0],
                         err_pipe[1], pty_master, pty_slave, devnull};
            size_t i;

            for (i = 0; i < sizeof fds / sizeof fds[0]; i++) {
                if (fds[i] > 2) {
                    close(fds[i]);
                }
            }
        }
        setenv("TERM", "xterm-256color", 1);
        argv[n++] = g_bin;
        while (*args != NULL && n < 15) {
            argv[n++] = *args++;
        }
        argv[n] = NULL;
        execv(g_bin, (char *const *)argv);
        _exit(127);
    }
    close(err_pipe[1]);
    if (in_pipe[0] >= 0) {
        close(in_pipe[0]);
        close(in_pipe[1]); /* the child sees EOF on stdin */
    }
    if (out_pipe[1] >= 0) {
        close(out_pipe[1]);
        drain(out_pipe[0], c->out, sizeof c->out);
        close(out_pipe[0]);
    }
    drain(err_pipe[0], c->err, sizeof c->err);
    close(err_pipe[0]);
    waitpid(pid, &c->status, 0);
    if (pty_master >= 0) {
        char junk[64];

        fcntl(pty_master, F_SETFL, fcntl(pty_master, F_GETFL) | O_NONBLOCK);
        c->pty_bytes = read(pty_master, junk, sizeof junk);
        if (c->pty_bytes < 0) {
            c->pty_bytes = 0; /* EAGAIN: nothing there */
        }
    }
    if (pty_slave >= 0) {
        struct termios now;

        if (c->have_term && tcgetattr(pty_slave, &now) == 0) {
            c->after = now;
        }
        close(pty_master);
        close(pty_slave);
    }
    return 0;
}

static int same_termios(const struct termios *a, const struct termios *b)
{
    return a->c_iflag == b->c_iflag && a->c_oflag == b->c_oflag && a->c_cflag == b->c_cflag &&
           a->c_lflag == b->c_lflag && memcmp(a->c_cc, b->c_cc, sizeof a->c_cc) == 0;
}

/* Refused for lack of a controlling terminal: exit 3, one clear message, nothing drawn. */
static void check_refused(const Captured *c)
{
    CHECK(WIFEXITED(c->status) && WEXITSTATUS(c->status) == 3);
    CHECK(strstr(c->err, "kogatana: no controlling terminal") != NULL);
    CHECK(strstr(c->err, "needs a terminal on both") == NULL); /* the v0.1.x message is gone */
    CHECK(strchr(c->out, '\x1b') == NULL);
    CHECK(c->out[0] == '\0'); /* nothing on stdout */
    CHECK(strchr(c->err, '\x1b') == NULL); /* no escape sequences written anywhere */
    CHECK(c->pty_bytes == 0);              /* ... in particular not to a pty on fd 0/1 */
}

static void scenario_no_ctty_all(void)
{
    static const char *const a[] = {"confirm", "Q?", NULL};
    Captured c;

    CHECK(run_captured(a, K_NULL, K_PIPE, &c) == 0);
    check_refused(&c);
}

static void scenario_no_ctty_stdin_tty_stdout_pipe(void)
{
    static const char *const a[] = {"confirm", "Q?", NULL};
    Captured c;

    /* `x=$(kogatana confirm ...)` from a daemon: stdin IS a terminal, but it is not the
       controlling one, so it is not used (fds 0/1/2 are ignored) */
    CHECK(run_captured(a, K_PTY, K_PIPE, &c) == 0);
    check_refused(&c);
    CHECK(c.have_term && same_termios(&c.before, &c.after)); /* the tty was never touched */
}

static void scenario_no_ctty_stdin_pipe_stdout_tty(void)
{
    static const char *const a[] = {"confirm", "Q?", NULL};
    Captured c;

    CHECK(run_captured(a, K_PIPE, K_PTY, &c) == 0);
    check_refused(&c);
    CHECK(c.have_term && same_termios(&c.before, &c.after));
}

static void scenario_no_ctty_stdio_are_terminals(void)
{
    static const char *const a[] = {"confirm", "Q?", NULL};
    Captured c;

    /* Even with a terminal on BOTH stdin and stdout (what v0.1.x required) there is nothing to
       ask on without a controlling terminal: exit 3, and that terminal is left alone. */
    CHECK(run_captured(a, K_PTY, K_PTY, &c) == 0);
    check_refused(&c);
    CHECK(c.have_term && same_termios(&c.before, &c.after));
}

static void scenario_no_ctty_print(void)
{
    static const char *const a[] = {"confirm", "--print", "Q?", NULL};
    Captured c;

    CHECK(run_captured(a, K_NULL, K_PIPE, &c) == 0);
    check_refused(&c); /* --print prints nothing when there was no answer */
}
static void scenario_usage_error(void)
{
    static const char *const a[] = {"confirm", "--bogus", NULL};
    Captured c;

    CHECK(run_captured(a, K_NULL, K_PIPE, &c) == 0);
    CHECK(WIFEXITED(c.status) && WEXITSTATUS(c.status) == 2);
    CHECK(strstr(c.err, "kogatana: unknown option: '--bogus'") != NULL);
    CHECK(strstr(c.err, "Try 'kogatana --help'") != NULL);
    CHECK(c.out[0] == '\0');
}

static void scenario_help(void)
{
    static const char *const a[] = {"confirm", "--help", NULL};
    Captured c;

    CHECK(run_captured(a, K_NULL, K_PIPE, &c) == 0);
    CHECK(WIFEXITED(c.status) && WEXITSTATUS(c.status) == 0);
    CHECK(strstr(c.out, "Usage: kogatana confirm") != NULL);
    CHECK(c.err[0] == '\0');
}

static void scenario_version(void)
{
    static const char *const a[] = {"--version", NULL};
    Captured c;

    CHECK(run_captured(a, K_NULL, K_PIPE, &c) == 0);
    CHECK(WIFEXITED(c.status) && WEXITSTATUS(c.status) == 0);
    CHECK(strcmp(c.out, "kogatana " EXPECT_VERSION "\n") == 0);
    CHECK(c.err[0] == '\0');
}

int main(int argc, char **argv)
{
    static const struct {
        const char *name;
        void (*fn)(void);
    } scenarios[] = {
        {"yes_key", scenario_yes_key},
        {"no_key", scenario_no_key},
        {"enter_default_yes", scenario_enter_default_yes},
        {"enter_default_no", scenario_enter_default_no},
        {"enter_without_default", scenario_enter_without_default},
        {"esc", scenario_esc},
        {"ctrl_c", scenario_ctrl_c},
        {"ctrl_d", scenario_ctrl_d},
        {"other_keys_are_ignored", scenario_other_keys_are_ignored},
        {"resize", scenario_resize},
        {"sigterm", scenario_sigterm},
        {"sigint_signal", scenario_sigint_signal},
        {"stderr_redirected", scenario_stderr_redirected},
        {"truecolor_frame", scenario_truecolor_frame},
        {"color256_frame", scenario_color256_frame},
        {"color16_frame", scenario_color16_frame},
        {"hostile_prompt", scenario_hostile_prompt},
        {"utf8_prompt", scenario_utf8_prompt},
        {"no_ctty_all", scenario_no_ctty_all},
        {"no_ctty_stdin_tty_stdout_pipe", scenario_no_ctty_stdin_tty_stdout_pipe},
        {"no_ctty_stdin_pipe_stdout_tty", scenario_no_ctty_stdin_pipe_stdout_tty},
        {"no_ctty_stdio_are_terminals", scenario_no_ctty_stdio_are_terminals},
        {"no_ctty_print", scenario_no_ctty_print},
        {"redirect_stdout_pipe_yes", scenario_redirect_stdout_pipe_yes},
        {"redirect_stdout_file_no", scenario_redirect_stdout_file_no},
        {"redirect_enter_default", scenario_redirect_enter_default},
        {"redirect_stdin_pipe_is_not_read", scenario_redirect_stdin_pipe_is_not_read},
        {"redirect_esc", scenario_redirect_esc},
        {"redirect_ctrl_c", scenario_redirect_ctrl_c},
        {"redirect_ctrl_d", scenario_redirect_ctrl_d},
        {"redirect_other_keys_are_ignored", scenario_redirect_other_keys_are_ignored},
        {"redirect_resize", scenario_redirect_resize},
        {"redirect_all_three", scenario_redirect_all_three},
        {"redirect_sigterm", scenario_redirect_sigterm},
        {"print_yes_pipe", scenario_print_yes_pipe},
        {"print_no_file", scenario_print_no_file},
        {"print_enter_default", scenario_print_enter_default},
        {"print_on_the_terminal", scenario_print_on_the_terminal},
        {"print_stdout_not_writable", scenario_print_stdout_not_writable},
        {"stdout_not_writable_without_print", scenario_stdout_not_writable_without_print},
        {"usage_error", scenario_usage_error},
        {"help", scenario_help},
        {"version", scenario_version},
    };
    size_t i;

    if (argc != 3) {
        fprintf(stderr, "usage: %s <kogatana> <scenario>\n", argv[0]);
        return 2;
    }
    g_bin = argv[1];
    for (i = 0; i < sizeof scenarios / sizeof scenarios[0]; i++) {
        if (strcmp(argv[2], scenarios[i].name) == 0) {
            scenarios[i].fn();
            if (g_failures != 0) {
                fprintf(stderr, "test_confirm_pty %s: %d checks FAILED\n", argv[2], g_failures);
                return 1;
            }
            printf("test_confirm_pty %s: ok\n", argv[2]);
            return 0;
        }
    }
    fprintf(stderr, "unknown scenario %s\n", argv[2]);
    return 2;
}

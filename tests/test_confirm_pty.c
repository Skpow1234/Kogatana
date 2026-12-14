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

/* Start `kogatana <args...>` with stdin/stdout on the pty; stderr too unless err_null. */
static int start_full(int cols, int rows, int color, int err_null, const char *const *args)
{
    struct winsize ws;

    memset(&S, 0, sizeof S);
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
        setsid();
        if (ioctl(S.slave, TIOCSCTTY, 0) != 0) {
            _exit(125);
        }
        dup2(S.slave, 0);
        dup2(S.slave, 1);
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
    return 0;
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

/* ---- scenarios without a terminal on one or both ends ---- */

typedef enum { K_NULL, K_PIPE, K_PTY } Kind;

typedef struct {
    int status;
    char out[4096];
    char err[4096];
    struct termios before, after;
    int have_term;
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

/* Run kogatana with stdin/stdout of the given kinds; stderr is always a pipe. */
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

static void check_refused(const Captured *c)
{
    CHECK(WIFEXITED(c->status) && WEXITSTATUS(c->status) == 3);
    CHECK(strstr(c->err, "kogatana: confirm needs a terminal on both stdin and stdout") != NULL);
    CHECK(strchr(c->out, '\x1b') == NULL);
    CHECK(c->out[0] == '\0'); /* nothing on stdout */
    CHECK(strchr(c->err, '\x1b') == NULL); /* no escape sequences written to a non-tty */
}

static void scenario_not_a_tty_all(void)
{
    static const char *const a[] = {"confirm", "Q?", NULL};
    Captured c;

    CHECK(run_captured(a, K_NULL, K_PIPE, &c) == 0);
    check_refused(&c);
}

static void scenario_not_a_tty_stdout_pipe(void)
{
    static const char *const a[] = {"confirm", "Q?", NULL};
    Captured c;

    /* stdin IS a terminal, stdout is a pipe: `x=$(kogatana confirm ...)` */
    CHECK(run_captured(a, K_PTY, K_PIPE, &c) == 0);
    check_refused(&c);
    CHECK(c.have_term && same_termios(&c.before, &c.after)); /* the tty was never touched */
}

static void scenario_not_a_tty_stdin_pipe(void)
{
    static const char *const a[] = {"confirm", "Q?", NULL};
    Captured c;

    /* stdout IS a terminal, stdin is a pipe: `echo y | kogatana confirm ...` */
    CHECK(run_captured(a, K_PIPE, K_PTY, &c) == 0);
    CHECK(WIFEXITED(c.status) && WEXITSTATUS(c.status) == 3);
    CHECK(strstr(c.err, "needs a terminal on both stdin and stdout") != NULL);
    CHECK(c.have_term && same_termios(&c.before, &c.after));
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
        {"not_a_tty_all", scenario_not_a_tty_all},
        {"not_a_tty_stdout_pipe", scenario_not_a_tty_stdout_pipe},
        {"not_a_tty_stdin_pipe", scenario_not_a_tty_stdin_pipe},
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

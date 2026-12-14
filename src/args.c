/* Command-line parsing. Pure: no I/O, no allocation; the prompt borrows from argv. */
#include "kogatana/kogatana.h"

#include <stdio.h>
#include <string.h>

/* Set out->error to "<what>: '<arg>'" with the (untrusted) argument made printable and short. */
static int fail_arg(KogatanaArgs *out, const char *what, const char *arg)
{
    char safe[80];
    size_t n;

    n = kogatana_sanitize(safe, sizeof safe, arg);
    if (n + 1 >= sizeof safe) { /* long argument: it was cut, say so */
        safe[sizeof safe - 4] = '.';
        safe[sizeof safe - 3] = '.';
        safe[sizeof safe - 2] = '.';
        safe[sizeof safe - 1] = '\0';
    }
    (void)snprintf(out->error, sizeof out->error, "%s: '%s'", what, safe);
    return KOGATANA_EXIT_USAGE;
}

static int fail_msg(KogatanaArgs *out, const char *msg)
{
    (void)snprintf(out->error, sizeof out->error, "%s", msg);
    return KOGATANA_EXIT_USAGE;
}

static int has_prefix(const char *s, const char *prefix)
{
    return strncmp(s, prefix, strlen(prefix)) == 0;
}

static int parse_default(const char *value, KogatanaDefault *def)
{
    if (strcmp(value, "yes") == 0) {
        *def = KOGATANA_DEFAULT_YES;
    } else if (strcmp(value, "no") == 0) {
        *def = KOGATANA_DEFAULT_NO;
    } else if (strcmp(value, "none") == 0) {
        *def = KOGATANA_DEFAULT_NONE;
    } else {
        return -1;
    }
    return 0;
}

static int set_prompt(KogatanaArgs *out, const char *text)
{
    size_t i;

    if (out->prompt != NULL) {
        return fail_msg(out, "the prompt was given more than once");
    }
    for (i = 0; text[i] != '\0'; i++) {
        if (i >= KOGATANA_PROMPT_MAX) {
            (void)snprintf(out->error, sizeof out->error,
                           "the prompt is longer than %d bytes", KOGATANA_PROMPT_MAX);
            return KOGATANA_EXIT_USAGE;
        }
    }
    out->prompt = text;
    return KOGATANA_EXIT_YES;
}

static int parse_confirm(int argc, char *const *argv, KogatanaArgs *out)
{
    int seen_default = 0;
    int only_positional = 0;
    int i;

    out->command = KOGATANA_CMD_CONFIRM;
    for (i = 2; i < argc; i++) {
        const char *a = argv[i];
        const char *value = NULL;
        int rc;

        if (a == NULL) {
            return fail_msg(out, "internal error: NULL argument");
        }
        if (only_positional || a[0] != '-' || a[1] == '\0') {
            rc = set_prompt(out, a);
            if (rc != KOGATANA_EXIT_YES) {
                return rc;
            }
            continue;
        }
        if (strcmp(a, "--") == 0) {
            only_positional = 1;
            continue;
        }
        if (strcmp(a, "-h") == 0 || strcmp(a, "--help") == 0) {
            out->command = KOGATANA_CMD_HELP;
            out->help_topic = KOGATANA_CMD_CONFIRM;
            out->prompt = NULL;
            return KOGATANA_EXIT_YES;
        }
        if (strcmp(a, "--print") == 0) {
            out->print = 1; /* a flag: repeating it is harmless */
            continue;
        }
        if (strcmp(a, "-p") == 0 || strcmp(a, "--prompt") == 0 ||
            strcmp(a, "-d") == 0 || strcmp(a, "--default") == 0) {
            if (i + 1 >= argc || argv[i + 1] == NULL) {
                return fail_arg(out, "missing value for option", a);
            }
            value = argv[++i];
        } else if (has_prefix(a, "--prompt=")) {
            value = a + sizeof "--prompt=" - 1;
            a = "--prompt";
        } else if (has_prefix(a, "--default=")) {
            value = a + sizeof "--default=" - 1;
            a = "--default";
        } else {
            return fail_arg(out, "unknown option", a);
        }

        if (strcmp(a, "-p") == 0 || strcmp(a, "--prompt") == 0) {
            rc = set_prompt(out, value);
            if (rc != KOGATANA_EXIT_YES) {
                return rc;
            }
        } else {
            if (seen_default) {
                return fail_msg(out, "--default was given more than once");
            }
            seen_default = 1;
            if (parse_default(value, &out->def) != 0) {
                return fail_arg(out, "--default must be yes, no or none, got", value);
            }
        }
    }
    if (out->prompt == NULL) {
        out->prompt = KOGATANA_DEFAULT_PROMPT;
    }
    return KOGATANA_EXIT_YES;
}

int kogatana_parse_args(int argc, char *const *argv, KogatanaArgs *out)
{
    const char *cmd;

    if (out == NULL) {
        return KOGATANA_EXIT_USAGE;
    }
    memset(out, 0, sizeof *out);
    if (argc < 1 || argv == NULL) {
        return fail_msg(out, "internal error: no arguments");
    }
    if (argc < 2 || argv[1] == NULL) {
        return fail_msg(out, "missing command (try 'confirm')");
    }
    cmd = argv[1];

    if (strcmp(cmd, "--help") == 0 || strcmp(cmd, "-h") == 0) {
        out->command = KOGATANA_CMD_HELP;
        return KOGATANA_EXIT_YES;
    }
    if (strcmp(cmd, "--version") == 0 || strcmp(cmd, "-V") == 0) {
        out->command = KOGATANA_CMD_VERSION;
        return KOGATANA_EXIT_YES;
    }
    if (strcmp(cmd, "confirm") == 0) {
        return parse_confirm(argc, argv, out);
    }
    if (strcmp(cmd, "choose") == 0 || strcmp(cmd, "input") == 0 || strcmp(cmd, "style") == 0) {
        return fail_arg(out, "command is not implemented yet", cmd);
    }
    if (cmd[0] == '-') {
        return fail_arg(out, "unknown option", cmd);
    }
    return fail_arg(out, "unknown command", cmd);
}

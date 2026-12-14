/* Dispatcher: parse the command line, run the command, report. No terminal code here. */
#include "kogatana/kogatana.h"

#include <stdio.h>

static const char k_help_general[] =
    "Usage: kogatana <command> [options]\n"
    "       kogatana --help | --version\n"
    "\n"
    "Commands:\n"
    "  confirm   Ask a yes/no question; the answer is the exit code.\n"
    "\n"
    "Run 'kogatana confirm --help' for the options of a command.\n";

static const char k_help_confirm[] =
    "Usage: kogatana confirm [options] [--] [PROMPT]\n"
    "\n"
    "Ask a yes/no question on the terminal. The answer is the exit code; nothing is\n"
    "written to stdout. The prompt UI is drawn on the alternate screen.\n"
    "\n"
    "Options:\n"
    "  -p, --prompt TEXT         the question (or give it as PROMPT); default \"" KOGATANA_DEFAULT_PROMPT
    "\"\n"
    "  -d, --default yes|no|none what Enter answers; none (the default) ignores Enter\n"
    "  -h, --help                show this help\n"
    "\n"
    "Keys: y = yes, n = no, Enter = the default, Esc / Ctrl+C / Ctrl+D = cancel.\n"
    "\n"
    "Exit codes:\n"
    "  0  yes\n"
    "  1  no, or cancelled\n"
    "  2  usage error\n"
    "  3  no terminal (stdin and stdout must both be a terminal)\n"
    "  4  terminal error (I/O failure, input closed, ...)\n";

const char *kogatana_help_text(KogatanaCommand topic)
{
    return topic == KOGATANA_CMD_CONFIRM ? k_help_confirm : k_help_general;
}

static void io_out(const KogatanaIo *io, const char *text)
{
    if (io != NULL && io->out != NULL) {
        io->out(io->ctx, text);
    }
}

static void io_err(const KogatanaIo *io, const char *text)
{
    if (io != NULL && io->err != NULL) {
        io->err(io->ctx, text);
    }
}

int kogatana_run(int argc, char *const *argv, const KogatanaIo *io)
{
    KogatanaArgs args;
    int rc = kogatana_parse_args(argc, argv, &args);

    if (rc != KOGATANA_EXIT_YES) {
        char line[256];

        (void)snprintf(line, sizeof line,
                       "kogatana: %s\nTry 'kogatana --help' for usage.\n", args.error);
        io_err(io, line);
        return KOGATANA_EXIT_USAGE;
    }
    switch (args.command) {
    case KOGATANA_CMD_HELP:
        io_out(io, kogatana_help_text(args.help_topic));
        return KOGATANA_EXIT_YES;
    case KOGATANA_CMD_VERSION:
        io_out(io, "kogatana " KOGATANA_VERSION_STRING "\n");
        return KOGATANA_EXIT_YES;
    case KOGATANA_CMD_CONFIRM:
        return kogatana_confirm_run(&args, io);
    case KOGATANA_CMD_NONE:
    default:
        io_err(io, "kogatana: internal error: no command\n");
        return KOGATANA_EXIT_ERROR;
    }
}

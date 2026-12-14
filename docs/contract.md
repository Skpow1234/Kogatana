# Kogatana - Contract

Kogatana ships executables. Its user-facing contract is the **CLI**: flags, the
stdout/stderr contract and exit codes. The optional shared header is an internal detail.

## Public headers

| Header | Purpose | Stability |
|--------|---------|-----------|
| *(none - the CLI is the public surface)* | `kogatana` subcommands `confirm`, `choose`, `input`, `style` | `experimental` (see [API stability](#api-stability)) |
| `kogatana/kogatana.h` (`include/kogatana/kogatana.h`) | Shared code used by the commands and by the unit tests: version macros, exit codes, argument parsing, the confirm state machine and view builder | `internal` unless docs say otherwise |

Layout and CLI sketch: [architecture.md](architecture.md). The M0 command is specified in
[CLI: `confirm`](#cli-confirm-m0) below.

---

## Versioning

- **0.x policy:** all releases are 0.x until v1.0.0; a minor bump MAY break the CLI or
  the optional header.
- **Tag scheme:** M0 -> v0.1.0, M1 -> v0.2.0, M2 -> v0.3.0, M3 -> v0.4.0.
- **Patch releases (0.x.y):** a release that changes **no** CLI behaviour (flags, key map, exit
  codes, stdout/stderr contract) is a patch bump of the current minor, not the next milestone
  tag: a dependency bump, an internal refactor or a fix. v0.1.1 is the first one (Irodori
  v0.2.0 adopted; see `CHANGELOG.md`). A patch release may still change the exact bytes of the
  frame in ways that are not part of the contract (for example which of two nearby palette
  entries the accent degrades to); such a change is named in the changelog.
- **v1.0.0:** success metrics in [milestones.md](milestones.md#success-metrics) are met and
  the contract is declared stable.
- **Version macros:** `KOGATANA_VERSION_MAJOR`, `KOGATANA_VERSION_MINOR`,
  `KOGATANA_VERSION_PATCH` in `kogatana/kogatana.h` (checked against `project(VERSION)` at
  configure time); the executable reports `kogatana <major>.<minor>.<patch>` on stdout for
  `kogatana --version` (alias `-V`).
- **Targets:** the executable `kogatana` (alias `Kogatana::kogatana`), installed to `bin/`.
  The static library `kogatana_core` behind it (everything except `main()`, linked by the unit
  tests) is internal: it is not installed and not exported.
- **Pinning:** consumers pin an exact tag (a scripts/CI pipeline should pin the tag of
  the Kogatana it installs or builds).
- **Upgrade flow:** tag the upstream first (Kuchi, Irodori, ...), then bump the
  `<DEP>_TAG` variables here (`KUCHI_TAG`, `IRODORI_TAG`, ...), then tag Kogatana.

---

## API stability

| API group | Status | Notes |
|-----------|--------|-------|
| CLI: `confirm` and its flags (`--prompt`, `--default`, `--help`) and `--help` / `--version` | `experimental` | Implemented in M0 (v0.1.0; v0.1.1 only swapped the clipping/colour code for Irodori v0.2.0, no CLI change). Intent is `stable`; called `experimental` until v1.0.0 |
| CLI: `choose`, `input`, `style` | `experimental` | Not implemented yet (M1/M3); they fail with exit 2 and "not implemented yet" |
| CLI: stdout/stderr contract (stdout = machine result only, stderr = errors) | `experimental` | **stable-intent**: intended to be frozen early; `docs/stdout-contract.md` is planned. See the [`confirm` caveat](#where-the-ui-is-drawn) about where the UI goes |
| CLI: exit codes (0 yes, 1 no/cancel, 2 usage, 3 no terminal, 4 terminal error) | `experimental` | **stable-intent**: intended to be frozen early |
| `kogatana style` | `experimental` | Optional subcommand (M3) |
| `kogatana/kogatana.h` (shared parsing, version macros) | `internal` | Not a supported API unless docs say otherwise |
| Optional targets `kogatana_chakai`, `kogatana_toi` | `experimental` | Behind `KOGATANA_WITH_CHAKAI` / `KOGATANA_WITH_TOI`, default OFF; must not change the CLI contract |

---

## CLI: `confirm` (M0)

```text
kogatana confirm [options] [--] [PROMPT]
kogatana --help | -h
kogatana --version | -V
kogatana confirm --help | -h
```

| Option | Meaning |
|--------|---------|
| `PROMPT` or `-p TEXT`, `--prompt TEXT`, `--prompt=TEXT` | The question. Exactly one of the two forms, at most once; default `Are you sure?`. At most 1024 bytes; may be empty. `--` ends option parsing, so a prompt may start with `-`. |
| `-d yes\|no\|none`, `--default yes\|no\|none`, `--default=...` | What Enter answers (`none` is the default: Enter is ignored and the user must press `y` or `n`). Values are case-sensitive. At most once. |
| `-h`, `--help` | Print the help on stdout, exit 0. |
| `-V`, `--version` (top level only) | Print `kogatana <major>.<minor>.<patch>` on stdout, exit 0. |

Options are processed left to right; the first error wins, and `--help` seen before an error wins
over later arguments. The values `yes`/`no`/`none` are the whole grammar of `--default`; there are
no localisable labels in M0.

### Keys

| Key | Result |
|-----|--------|
| `y`, `Y` | yes |
| `n`, `N` | no |
| Enter | the `--default` answer; ignored when there is none |
| Esc, Ctrl+C, Ctrl+D | cancel (exit 1, same as no) |
| anything else (other letters, arrows, Tab, resize, `Alt+`/`Ctrl+` combinations other than the above) | ignored; a resize redraws the prompt |

Ctrl+C is a *key* here, not a signal: Kuchi's raw mode turns off `ISIG`. A real `SIGINT`/`SIGTERM`
(for example `kill -INT`) is handled by Kuchi's best-effort restore: the terminal is restored and
the process then dies by that signal (so the shell sees status 130/143).

### Exit codes

| Code | Name | When |
|------|------|------|
| `0` | yes | `y`/`Y`, or Enter with `--default yes`; also `--help` / `--version` |
| `1` | no / cancel | `n`/`N`, Enter with `--default no`, Esc, Ctrl+C, Ctrl+D |
| `2` | usage | bad command line (unknown option or command, missing/duplicate value, prompt too long, a not-yet-implemented command); nothing touches the terminal |
| `3` | no terminal | Kuchi refused to open: **stdin and stdout must both be a terminal** (see below) |
| `4` | terminal error | any other Kuchi failure: cannot open the terminal, alt screen, draw, or read the keyboard (including input closed / hangup) |

Cancel is deliberately the same as no (`1`): a script written as `if kogatana confirm ...; then`
treats everything but a clear yes as no, and `set -e` stops on both. A script that must tell
"no" from "cancelled" is not supported in M0 (see Open items). Exit code `4` is also what the
implementation returns if the state machine somehow ends without an answer; an unanswered prompt
is never reported as yes or no.

### Streams and the terminal

- **stdout:** nothing, ever, except `--help` / `--version` text (the result of `confirm` is the
  exit code). So `x=$(kogatana confirm ...)` captures an empty string; use `$?`.
- **stderr:** error messages only (`kogatana: <message>`), written after the terminal has been
  restored. Redirecting stderr (`2>/dev/null`) is fine.
- **UI:** drawn through Kuchi on the **alternate screen** (`kuchi_enter_alt`), as one line:
  the prompt in bold, then `[y/n]` (`[Y/n]` / `[y/N]` with a default; the default letter is
  bold). It leaves no trace on the normal screen. Colours follow Kuchi's capability level
  (`NO_COLOR` gives plain text); the accent is one truecolor value (`#56B6C2`) that Irodori
  degrades to the level (256: xterm index 73, 16: cyan). The prompt is cut by display width with
  `irodori_truncate` (a wide character or a base with its combining marks is never split),
  ending in `…` (U+2026) when cut; a resize redraws.
- **Restore:** `kuchi_close` runs on every path after a successful `kuchi_open` (answer,
  cancel, resize, input closed, draw error); fatal signals are covered by Kuchi's handlers, and
  `atexit` is the last net.

### Where the UI is drawn

Kuchi v0.1.0 is hard-wired to file descriptors 0 and 1: `kuchi_open` fails with
`KUCHI_ERR_NOT_TTY` unless **both** stdin and stdout are terminals, `kuchi_poll` reads fd 0 and
`kuchi_present` writes fd 1. There is no option to use `/dev/tty` or stderr. Consequences for
`confirm` in M0 (verified in the pty tests):

| Situation | Behaviour |
|-----------|-----------|
| stdin and stdout are terminals (`kogatana confirm "Sure?"`, `if kogatana confirm ...; then`, `kogatana confirm 2>/dev/null`) | works |
| stdout is a pipe or file (`x=$(kogatana confirm ...)`, `kogatana confirm \| tee`, `> file`) | exit **3**, message on stderr, nothing drawn, terminal untouched |
| stdin is a pipe or file (`echo y \| kogatana confirm`, `< /dev/null`, CI) | exit **3**, same |

The behaviour is deliberately "fail cleanly with a distinct code" rather than a workaround.
POSIX could be made to work by re-opening `/dev/tty` onto fds 0/1 before `kuchi_open`, but that
is a hack around Kuchi, has no Windows equivalent inside Kuchi's API, and the proper fix (Kuchi
taking explicit input/output handles or defaulting the UI to the controlling terminal) is a Kuchi
change: see Open items. The non-tty policy (`--plain`, a defined behaviour for pipes) is M2.

---

## Conventions

- **Symbol prefix:** `kogatana_` for any symbol in the optional shared header; commands
  are internal (`cmd_*`).
- **Ownership/lifetime:** each invocation is one-shot: open tty -> ask -> print ->
  restore -> exit. Nothing outlives the process; no half-open tty.
- **Error handling:** exit codes `0` (success/yes), `1` (no/cancel/soft failure),
  `2+` (usage/hard errors; the exact values are listed under [Exit codes](#exit-codes)).
  Error messages go to stderr, always after the terminal has been restored; stdout carries
  only the result (`confirm` has none: its result is the exit code).
- **Prompt text is data:** text taken from argv is never used as a format string, and
  control characters (ESC, C0, DEL, C1) and invalid UTF-8 are neutralised before anything is
  printed or drawn, so a prompt cannot inject terminal escape sequences.
- **Thread safety:** single-threaded; no guarantees are made for the optional header.
- **No hidden global state / console I/O in library code:** only the executable talks to
  the terminal, via Kuchi; shared parsing code does no I/O.
- **Static library only:** source compatibility, no ABI promise.

---

## Compatibility

Works with (mirrors [relations.md#requires](relations.md#requires)):

| Dependency | Kind | Min version |
|------------|------|-------------|
| Kuchi | hard | v0.1.0 (M0) |
| Irodori | hard | v0.2.0 (truncate, degrade) |
| Chakai | optional | v0.2.0 |
| Toi | optional | v0.2.0 (M1) |
| Ishidatami | transitive | via Chakai/Toi only |

Per-release notes: see `CHANGELOG.md`.

---

## Open items

Contract-level things NOT yet decided (resolved ones stay listed, marked **Resolved**):

- **Needs Kuchi change: UI on `/dev/tty` or stderr.** Kuchi v0.1.0 only opens a terminal when
  fd 0 and fd 1 are both ttys and draws on fd 1 (see [Where the UI is drawn](#where-the-ui-is-drawn)),
  so `confirm` cannot work with a piped stdout (`$(...)`, `| tee`) or a piped stdin. Needs
  upstream support for explicit handles or the controlling terminal (`/dev/tty`, `CONIN$`/`CONOUT$`)
  before the stdout contract can hold for every script shape. Until then: exit 3.
- **`docs/stdout-contract.md`:** planned, not yet written; exact frozen wording and when it freezes.
- **Non-tty policy (M2):** explicit `--plain` vs fail on non-tty. **Resolved for M0:** fail, exit
  code 3, message on stderr, terminal untouched. M2 may add `--plain` (e.g. read `y`/`n` from stdin).
- **Flag spelling:** `confirm` is **Resolved for M0** (`--prompt`/`-p`, `--default`/`-d`, positional
  prompt, `--help`/`-h`). Still open: `--item`, `--placeholder`, `--out`, `--plain`, style flags.
- **Version flag:** **Resolved for M0:** `kogatana --version` / `-V` prints `kogatana X.Y.Z` on stdout.
- **Cancel vs no:** **Resolved for M0:** Esc, Ctrl+C and Ctrl+D exit 1, like no. Open: whether
  scripts need a distinct cancel code (for example 130) in a later milestone; changing it would be
  a CLI break.
- **Signals / Ctrl+C:** **Resolved for M0:** the Ctrl+C *key* is a cancel and exits 1; a real
  `SIGINT`/`SIGTERM` restores the terminal (Kuchi) and kills the process with that signal.
- **Frame type for `kuchi_present`:** decided upstream in Kuchi v0.1.0 as a UTF-8 ANSI string (`const char *` + length); `kuchi_fake` captures that string. Still `experimental` until Kuchi v1.0.0.
- **Clipping:** **Resolved in v0.1.1:** `confirm` cuts the (sanitized) prompt with
  `irodori_truncate` (ellipsis U+2026), and the bare `[y/n]` hint with a hard cut. The own
  clipping code was removed. Sanitizing stays Kogatana's job (Irodori does not neutralise
  controls) and runs before the cut, so every neutralised byte counts as one column.
- **Colour degrade:** **Resolved in v0.1.1:** the accent is the single truecolor `#56B6C2` and
  `irodori_render` (via `irodori_degrade`) degrades it: truecolor unchanged, 256 -> index 73
  (`#5fafaf`), 16 -> cyan (SGR 36), none -> no colour. The only visible change against v0.1.0 is
  256 colours: index 73 instead of the hand-picked 74 (`#5fafd7`), the nearer match for `#56B6C2`
  by Irodori's redmean distance. Irodori marks the degrade algorithm as changeable in a later 0.x
  tag, so a bump of `IRODORI_TAG` may shift the 256/16 values again (the goldens will say).
- **Toi minimum version:** v0.2.0 assumed from Toi's multi-field milestone; confirm when tagged.
- **Chakai v0.2.0:** assumed to contain what the optional one-shot target needs; confirm when tagged.
- **Password-like input:** whether it exists, and its no-echo behavior (see [security.md](security.md)).
- **Toi-backed multi-field output:** how multiple values are printed to stdout.

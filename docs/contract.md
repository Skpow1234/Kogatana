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
- **Feature additions without a milestone:** a small, additive feature that is not one of the
  milestone deliverables is also released as a patch bump, and the milestone tags stay reserved
  (M1 `choose` / `input` remains v0.2.0). v0.1.2 is the first one: Kuchi v0.2.0 adopted, so
  `confirm` now works when stdin/stdout are not terminals, plus the opt-in `--print` flag. It
  is the one patch release that changes observable behaviour: the exit-3 cases for a piped
  stdin/stdout are gone (they now work), and exit 3 now means "no controlling terminal". Both
  are called out in `CHANGELOG.md`; nothing that worked in v0.1.1 stops working.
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
| CLI: `confirm` and its flags (`--prompt`, `--default`, `--print`, `--help`) and `--help` / `--version` | `experimental` | Implemented in M0 (v0.1.0; v0.1.1 only swapped the clipping/colour code for Irodori v0.2.0, no CLI change; v0.1.2 added `--print` and the controlling-terminal behaviour). Intent is `stable`; called `experimental` until v1.0.0 |
| CLI: `choose`, `input`, `style` | `experimental` | Not implemented yet (M1/M3); they fail with exit 2 and "not implemented yet" |
| CLI: stdout/stderr contract (stdout = machine result only, stderr = errors) | `experimental` | **stable-intent**: intended to be frozen early; `docs/stdout-contract.md` is planned. See [where the UI is drawn](#where-the-ui-is-drawn): the UI is on the controlling terminal, never on stdout |
| CLI: exit codes (0 yes, 1 no/cancel, 2 usage, 3 no terminal, 4 terminal error) | `experimental` | **stable-intent**: intended to be frozen early |
| `kogatana style` | `experimental` | Optional subcommand (M3) |
| `kogatana/kogatana.h` (shared parsing, version macros) | `internal` | Not a supported API unless docs say otherwise |
| Optional targets `kogatana_chakai`, `kogatana_toi` | `experimental` | Behind `KOGATANA_WITH_CHAKAI` / `KOGATANA_WITH_TOI`, default OFF; must not change the CLI contract |

---

## CLI: `confirm` (M0)

`--print` and the controlling-terminal behaviour were added in v0.1.2 (the rest is M0).

```text
kogatana confirm [options] [--] [PROMPT]    # options: -p/--prompt, -d/--default, --print, -h/--help
kogatana --help | -h
kogatana --version | -V
kogatana confirm --help | -h
```

| Option | Meaning |
|--------|---------|
| `PROMPT` or `-p TEXT`, `--prompt TEXT`, `--prompt=TEXT` | The question. Exactly one of the two forms, at most once; default `Are you sure?`. At most 1024 bytes; may be empty. `--` ends option parsing, so a prompt may start with `-`. |
| `-d yes\|no\|none`, `--default yes\|no\|none`, `--default=...` | What Enter answers (`none` is the default: Enter is ignored and the user must press `y` or `n`). Values are case-sensitive. At most once. |
| `--print` | (v0.1.2) Also write the answer to stdout: `yes` or `no` plus a newline, after the terminal is restored; nothing on cancel or on any error. A flag with no value (`--print=...` is a usage error), no short form, may be repeated (harmless), accepted anywhere among the options. |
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
| `3` | no terminal | Kuchi returned `KUCHI_ERR_NO_TTY`: there is **no controlling terminal** (a daemon, `setsid`, most CI runners, a container without `-t`); stderr says `kogatana: no controlling terminal ...`; nothing is drawn or changed. What stdin/stdout are does not matter (v0.1.x exited 3 for a piped stdin/stdout; that case now works) |
| `4` | terminal error | any other Kuchi failure: cannot open the terminal, alt screen, draw, or read the keyboard (including input closed / hangup); also, since v0.1.2, `--print` (or `--help` / `--version`) text that could not be written to stdout (`kogatana: cannot write to stdout`) |

Cancel is deliberately the same as no (`1`): a script written as `if kogatana confirm ...; then`
treats everything but a clear yes as no, and `set -e` stops on both. A script that must tell
"no" from "cancelled" is not supported in M0 (see Open items). Exit code `4` is also what the
implementation returns if the state machine somehow ends without an answer; an unanswered prompt
is never reported as yes or no.

### Streams and the terminal

- **stdout:** by default nothing, ever, except `--help` / `--version` text: the result of
  `confirm` is the exit code, so `x=$(kogatana confirm ...)` captures an empty string; use `$?`.
  With `--print` (v0.1.2) exactly `yes\n` or `no\n` is written, only for a yes/no answer (also
  when Enter took the default), after the terminal is restored; nothing on cancel (Esc, Ctrl+C,
  Ctrl+D) and nothing on any error, so `x=$(kogatana confirm --print "Sure?")` yields `yes`,
  `no` or an empty string, together with the exit code. No escape sequence or UI byte ever
  reaches stdout. If stdout cannot be written (closed pipe, full disk) the exit code is `4` and
  stderr says so, rather than reporting an answer the script never got.
- **stdin:** never read. The keys come from the terminal, so `echo y | kogatana confirm`
  does not answer `y`: it asks on the terminal and the piped bytes stay unread (tested). A
  `--plain` mode that does read the answer from stdin is a possible M2 item, not decided.
- **stderr:** error messages only (`kogatana: <message>`), written after the terminal has been
  restored. Redirecting stderr (`2>/dev/null`) is fine.
- **UI:** drawn through Kuchi on the **alternate screen** (`kuchi_enter_alt`) of the
  controlling terminal, as one line:
  the prompt in bold, then `[y/n]` (`[Y/n]` / `[y/N]` with a default; the default letter is
  bold). It leaves no trace on the normal screen. Colours follow Kuchi's capability level
  (`NO_COLOR` gives plain text); the accent is one truecolor value (`#56B6C2`) that Irodori
  degrades to the level (256: xterm index 73, 16: cyan). The prompt is cut by display width with
  `irodori_truncate` (a wide character or a base with its combining marks is never split),
  ending in `…` (U+2026) when cut; a resize redraws.
- **Restore:** `kuchi_close` runs on every path after a successful `kuchi_open_ex` (answer,
  cancel, resize, input closed, draw error); fatal signals are covered by Kuchi's handlers, and
  `atexit` is the last net. Error messages and the `--print` answer are written only after
  `kuchi_close`, so they land on the normal screen.

### Where the UI is drawn

Since v0.1.2 (Kuchi v0.2.0) `confirm` opens the **controlling terminal** with
`kuchi_open_ex(&term, &opts)` and `opts.flags = KUCHI_OPEN_CONTROLLING_TTY` (`/dev/tty` on POSIX,
`CONIN$` / `CONOUT$` on Windows) and uses that one handle for the keys and for the UI. File
descriptors 0, 1 and 2 are not read, written or even tested, whatever they are. There is no
fallback to `kuchi_open` (stdin/stdout): a failed open is final.

| Situation | Behaviour |
|-----------|-----------|
| stdin and stdout are terminals (`kogatana confirm "Sure?"`, `if kogatana confirm ...; then`, `2>/dev/null`) | works (as in v0.1.x) |
| stdout is a pipe or file (`x=$(kogatana confirm --print ...)`, `kogatana confirm \| tee`, `> file`) | works; stdout holds only what `--print` asks for (empty by default) |
| stdin is a pipe or file (`echo y \| kogatana confirm`, `< /dev/null`) | works; stdin is not read |
| all three redirected, but the process has a controlling terminal | works |
| no controlling terminal (`setsid`, daemon, container without `-t`, most CI), whatever 0/1/2 are, even terminals | exit **3**, `kogatana: no controlling terminal ...` on stderr, nothing drawn or changed |

Tested on Linux (pty tests: a pty as controlling terminal, stdin from `/dev/null` or a pipe,
stdout to a pipe, a file or `/dev/full`, y/n/Enter/Esc/Ctrl+C/Ctrl+D, resize, SIGTERM; and a
`setsid` child with no controlling terminal, with terminals or pipes on 0/1). **Not** verified:
the Windows `CONIN$` / `CONOUT$` path (Kuchi's own docs say it is compile-checked only), real
terminal emulators, background jobs (`SIGTTOU` stops a background `confirm` that touches
`/dev/tty`; Kuchi open item 8). The `--plain` policy for non-terminal runs is M2.

---
## Conventions

- **Symbol prefix:** `kogatana_` for any symbol in the optional shared header; commands
  are internal (`cmd_*`).
- **Ownership/lifetime:** each invocation is one-shot: open tty -> ask -> print ->
  restore -> exit. Nothing outlives the process; no half-open tty.
- **Error handling:** exit codes `0` (success/yes), `1` (no/cancel/soft failure),
  `2+` (usage/hard errors; the exact values are listed under [Exit codes](#exit-codes)).
  Error messages go to stderr, always after the terminal has been restored; stdout carries
  only the result (`confirm` has none unless `--print` is given: its result is the exit code).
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
| Kuchi | hard | v0.2.0 (`kuchi_open_ex`, `KUCHI_OPEN_CONTROLLING_TTY`, `KUCHI_ERR_NO_TTY`; M0 itself needed v0.1.0) |
| Irodori | hard | v0.2.0 (truncate, degrade) |
| Chakai | optional | v0.2.0 |
| Toi | optional | v0.2.0 (M1) |
| Ishidatami | transitive | via Chakai/Toi only |

Per-release notes: see `CHANGELOG.md`.

---

## Open items

Contract-level things NOT yet decided (resolved ones stay listed, marked **Resolved**):

- **UI on the controlling terminal (formerly "needs Kuchi change"):** **Resolved in v0.1.2.**
  Kuchi v0.2.0 added `kuchi_open_ex` with `KUCHI_OPEN_CONTROLLING_TTY`; `confirm` uses it, so a piped
  or redirected stdin/stdout no longer matters (see [Where the UI is drawn](#where-the-ui-is-drawn)).
  Decisions: exit codes unchanged; `KUCHI_ERR_NO_TTY` -> exit 3 with `kogatana: no controlling
  terminal ...` (the old "stdin/stdout not a tty" exit 3 case is gone); default stdout stays
  empty; opt-in `--print` writes `yes` / `no` (nothing on cancel); piped stdin is not read; no
  fallback to the stdin/stdout open. Still open from this: the Windows path is unverified (see
  below), and a background job that opens `/dev/tty` is stopped by `SIGTTOU` (Kuchi open item 8).
- **`--print` details:** **Resolved in v0.1.2:** long form only (no short option), repeatable,
  no value form (`--print=...` is a usage error). The words are fixed `yes` / `no`
  (not localisable). Open: whether `--print` should also exist with a distinct word for cancel
  (today cancel prints nothing and exits 1, so a script cannot tell "no" from "cancelled" except
  by the empty string; `$(...)` captures it) and whether a later `--out FILE` replaces it.
- **Windows runtime of the controlling-terminal path:** open. Kuchi compile-checks
  `CONIN$` / `CONOUT$` only; Kogatana's Windows CI job is configured but has never run, and no
  native Windows run of v0.1.2 exists. Needs a run on Windows Terminal and conhost with
  redirected stdin/stdout.
- **`--help` / `--version` write failure:** since v0.1.2 `main` returns 4 if stdout cannot be
  written, also for `--help` and `--version` (they returned 0 before). Considered a bug fix, not
  a contract change; listed here for honesty.- **`docs/stdout-contract.md`:** planned, not yet written; exact frozen wording and when it freezes.
- **Non-tty policy (M2):** explicit `--plain` vs fail without a terminal. **Resolved for M0, narrowed in
  v0.1.2:** fail with exit code 3 only when there is no controlling terminal (message on stderr,
  nothing touched); a piped stdin/stdout is not "non-tty" for `confirm` any more. M2 may add `--plain`
  (e.g. read `y`/`n` from stdin when there is no terminal at all); not decided.
- **Flag spelling:** `confirm` is **Resolved for M0** (`--prompt`/`-p`, `--default`/`-d`, positional
  prompt, `--help`/`-h`; `--print` since v0.1.2). Still open: `--item`, `--placeholder`, `--out`, `--plain`, style flags.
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

# Changelog

All notable changes to this project are documented here, in the style of
[Keep a Changelog](https://keepachangelog.com/). Versions follow the policy in
[docs/contract.md](docs/contract.md#versioning).

## [Unreleased]

## [0.1.2] - 2026-12-14

Kuchi v0.2.0 adopted: `kogatana confirm` now works when stdin and/or stdout are not terminals
(`x=$(kogatana confirm --print "Sure?")`, `kogatana confirm | tee`, `kogatana confirm > file`,
`< /dev/null`). Released as a patch (not the v0.2.0 of the tag scheme, which stays reserved for M1
`choose` / `input`); see [docs/contract.md](docs/contract.md#versioning) for the rule on feature
additions without a milestone. `project(VERSION)` and `KOGATANA_VERSION_*` are 0.1.2.

- Build: `KUCHI_TAG` is now `v0.2.0` (Irodori stays `v0.2.0`). Requires: Kuchi >= v0.2.0.
- Changed: `confirm` opens the controlling terminal with `kuchi_open_ex(KUCHI_OPEN_CONTROLLING_TTY)`
  (`/dev/tty`; `CONIN$` / `CONOUT$` on Windows) instead of `kuchi_open`. The keys and the UI use
  that terminal; fds 0, 1 and 2 are never read, written or tested. There is no fallback to
  `kuchi_open`. Stdin is not read: `echo y | kogatana confirm` still asks on the terminal.
- Changed (behaviour): exit code **3** now means "no controlling terminal" (`KUCHI_ERR_NO_TTY`;
  stderr: `kogatana: no controlling terminal (...)`). The v0.1.x exit-3 case "stdin and stdout must
  both be a terminal" is gone: a piped or redirected stdin/stdout now works. Other exit codes
  (0 yes, 1 no/cancel, 2 usage, 4 terminal error) and the key map are unchanged. Anything that
  worked in v0.1.1 (stdin and stdout both terminals) behaves the same. The internal enum value
  `KOGATANA_EXIT_NOT_TTY` is now `KOGATANA_EXIT_NO_TERMINAL`.
- Added: `--print` (long form only, no value, repeatable): also write `yes` or `no` plus a newline
  to stdout after the terminal is restored; nothing on cancel or on any error. Without it stdout
  stays empty, as before. Documented in the help text, the README and `docs/contract.md`.
- Added: if the answer (or the `--help` / `--version` text) cannot be written to stdout, `main`
  now exits 4 with `kogatana: cannot write to stdout` instead of ignoring the error (before, a
  write error was silent and the exit code was 0).
- Tests: 115 -> 134 unit cases (+19) and 24 -> 43 pty scenarios (+19: -3 old `not_a_tty_*`, +22
  new), 177 CTest tests in all (was 139). `tests/fakes/kuchi_fake.*` gained `kuchi_open_ex` and
  `KUCHI_ERR_NO_TTY` (behaviour only; the header is the fetched Kuchi v0.2.0 one) with knobs for
  stdio-is-a-tty / has-a-controlling-terminal and a record of the flags used. New unit cases:
  open flags used, no fallback to `kuchi_open`, `NO_TTY` -> exit 3, an unexpected `NOT_TTY` -> 4,
  stdio not being terminals no longer matters, `--print` parsing (default off, anywhere, repeated,
  `--print=x`, `--`, as an option value), `--print` output for yes / no / Enter-default, nothing
  on cancel or error, written after restore, unchanged frame, stdout empty without `--print`,
  help text. Replaced: the three `not_a_tty_*` pty scenarios and `no_terminal_exits_3_...` (they
  encoded the old "not a tty -> 3" behaviour) are now `no_ctty_*` / `no_controlling_terminal_...`:
  exit 3 only when the child has no controlling terminal (a `setsid` child), also when 0/1 are
  terminals. New pty scenarios drive the real binary with a pty as controlling terminal and
  stdin from `/dev/null` or a pipe and stdout to a pipe, a file or `/dev/full`: y / n / Enter /
  Esc / Ctrl+C / Ctrl+D / ignored keys / resize / SIGTERM, exact stdout bytes (empty by default,
  `yes\n` / `no\n` with `--print`), the piped stdin left unread, the terminal restored, nothing
  drawn without a controlling terminal.
- Verified (Linux, gcc 15.3 in Podman, `-Werror`): Debug, Release and ASan + UBSan all pass 177/177;
  the 43 pty scenarios repeated 20 times serially in each of the three builds and 20 times in
  parallel (`-j8`) in Debug and ASan + UBSan without a failure; a mutation check (calling
  `kuchi_open` instead of `kuchi_open_ex`) fails 27 tests. **Not verified:** native Windows (the
  `CONIN$` / `CONOUT$` path is compile-checked only upstream; the Windows CI job has not run), real
  terminal emulators (only a pseudo-terminal), background jobs (`SIGTTOU`).
- Docs: contract (versioning rule, CLI grammar, `--print`, exit 3, streams, "where the UI is
  drawn", open items: the "needs Kuchi change" item is resolved), relations, development,
  architecture, milestones, README.
## [0.1.1] - 2026-12-14

Dependency bump, no CLI change: Irodori v0.2.0 is adopted. Chosen as a patch release (not the
v0.2.0 of the tag scheme, which is M1 `choose` / `input`) because flags, keys, exit codes and the
stdout/stderr contract are untouched; see [docs/contract.md](docs/contract.md#versioning).
`project(VERSION)` and `KOGATANA_VERSION_*` are 0.1.1.

- Build: `IRODORI_TAG` is now `v0.2.0` (Kuchi stays `v0.1.0`). Requires: Irodori >= v0.2.0.
- Removed: the own width-clipping code in `src/confirm.c` (`clip_len`) and the per-level accent
  picker (`accent()`: cyan / index 74 / `#56B6C2`). The prompt is cut with `irodori_truncate`
  (ellipsis U+2026, never splits a wide character or a base with its combining marks); the bare
  `[y/n]` hint on a very narrow terminal is cut with `irodori_truncate` without an ellipsis. The
  accent is one truecolor value (`#56B6C2`) and `irodori_render` degrades it per level
  (`irodori_degrade`).
- Kept: prompt sanitizing (`kogatana_sanitize`: C0, DEL, C1, invalid UTF-8) is unchanged and runs
  before the cut, so each neutralised byte still counts as one column (Irodori counts tab and
  newline as zero columns, so the order matters). The 1024-byte prompt limit is unchanged.
- Visible change (intended): at 256 colours the accent is xterm index **73** (`#5fafaf`) instead
  of the hand-picked 74 (`#5fafd7`); Irodori's nearest-colour step picks 73 for `#56B6C2`. The
  16-colour accent (cyan, SGR 36) and the truecolor accent are byte-identical to v0.1.0, and so
  is every uncoloured frame. A one-off differential run of the v0.1.0 view against the new one (200000 random
  prompts of ASCII, CJK, combining marks, invalid UTF-8, C1, ESC, tab / newline and emoji; widths
  -2..57; all four levels; with `38;5;74` mapped to `38;5;73`) found one class of difference:
  a prompt that *starts* with a stray combining mark and is cut down to the lone ellipsis (7
  columns) now keeps that zero-width mark in front of the `…` (Irodori treats it as its own
  unit); everything else was byte-identical. The differential program is not part of the repo.
- Tests: 97 -> 115 unit cases (+18: truncate at boundaries with CJK / combining marks / one
  column / the bare hint / the longest prompt; sanitizing before truncation for controls,
  escape sequences, invalid UTF-8 and C1; degrade per level: accent mapping, golden frames at
  256 and 16, only base SGR parameters at 16, no mixed encodings, text and attributes unchanged
  across levels; the 256 golden was updated) and 22 -> 24 pty scenarios (`color256_frame`,
  `color16_frame`). The tests no longer hard-code the version: `test_run` and the pty test compare
  against `project(VERSION)` (`KOGATANA_EXPECT_*`).
- Docs: relations (Requires Irodori >= v0.2.0), contract (patch-release rule, clipping and colour
  open items resolved), development, architecture, milestones, README.

## [0.1.0] - 2026-12-14

- Initial documentation baseline.
- M0 (`confirm`): executable `kogatana` (C17) with `kogatana confirm [--prompt TEXT | TEXT]
  [--default yes|no|none]`, `--help` and `--version`. Keys: `y`/`n`, Enter (the default), Esc /
  Ctrl+C / Ctrl+D cancel. The answer is the exit code: 0 yes, 1 no or cancelled, 2 usage error,
  3 no terminal, 4 terminal error. Nothing is written to stdout; errors go to stderr after the
  terminal is restored. The prompt is drawn through Kuchi on the alternate screen (bold prompt,
  `[y/n]` hint, colour per capability level, width-aware clipping, redraw on resize) and
  `kuchi_close` runs on every exit path. Prompt text is sanitized (no escape-sequence injection).
- Known limitation (Kuchi v0.1.0): `confirm` needs a terminal on both stdin and stdout; with a
  piped stdout or stdin it exits 3 with a clear message. Recorded as "needs Kuchi change" in
  `docs/contract.md`.
- Build: `CMakeLists.txt` and `cmake/Dependencies.cmake` pin Kuchi v0.1.0 and Irodori v0.1.0 by
  tag (FetchContent; override with `-DKUCHI_TAG` / `-DFETCHCONTENT_SOURCE_DIR_KUCHI` etc.);
  `KOGATANA_WARNINGS_AS_ERRORS`, `KOGATANA_BUILD_TESTS`; version macros in
  `include/kogatana/kogatana.h` checked against `project(VERSION)` at configure time; install rule
  for the executable.
- Tests: 97 unit cases (arguments, key state machine, view goldens at every colour level, runtime
  and restore on every path with `tests/fakes/kuchi_fake.c`, dispatcher/version) and 22 pty
  integration scenarios driving the real binary (keys, resize, signals, termios restored, not-a-tty).
- CI: `.github/workflows/ci.yml` (Ubuntu gcc with warnings as errors, unit + integration; Windows
  MSVC, unit).
- Docs: milestones (M0 ticked except the Windows item), contract (CLI grammar, exit codes, stream
  and tty behaviour, open items), relations, architecture, development, README.
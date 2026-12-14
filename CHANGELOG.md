# Changelog

All notable changes to this project are documented here, in the style of
[Keep a Changelog](https://keepachangelog.com/). Versions follow the policy in
[docs/contract.md](docs/contract.md#versioning).

## [Unreleased]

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
# Changelog

All notable changes to this project are documented here, in the style of
[Keep a Changelog](https://keepachangelog.com/). Versions follow the policy in
[docs/contract.md](docs/contract.md#versioning).

## [Unreleased]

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
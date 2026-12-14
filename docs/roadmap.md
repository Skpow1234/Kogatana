# Kogatana - Roadmap

Backlog of features planned **beyond** the current milestones (M0-M3, tags v0.1.0-v0.4.0, see [milestones.md](milestones.md)). Nothing here is a promise: no order, no dates, and no tag is assigned. Existing milestone tags are not renumbered; items that graduate get picked into a milestone (or a later tag) in [milestones.md](milestones.md) first.

The product stays what [overview.md](overview.md) says: one-shot helpers for shell scripts, not an application framework. Anything that needs a persistent app loop belongs in a Chakai app instead.

How to read the tables:

- **Needs**: the upstream repo and the minimum tag the item relies on, or `none`. "(new)" means the upstream feature does not exist yet. Optional targets (Chakai, Toi) stay OFF by default; the core needs only Kuchi and Irodori (see [relations.md](relations.md#requires)).
- **Priority**: P1 = a scripting toolkit is not credible without it (target: before v1.0.0), P2 = clearly useful, P3 = nice to have.
- **Status**: `Planned` = we intend to do it, shape mostly clear; `Idea` = worth keeping, shape or scope not decided.
- Items marked "(M1)" / "(M2)" / "(M3)" are already listed as milestone deliverables; they appear here only so the backlog is complete. `confirm` and `--help` / `--version` exist (v0.1.x) and are not listed, except where they grow.
- "(found in review)" = added while reviewing the docs, not part of the original seed list.
- Every command follows the output rule in [contract.md](contract.md): the result goes to stdout, the UI to the controlling terminal, errors to stderr.

---

## Commands: ask

| Feature | What it is / why | Needs | Priority | Status |
|---------|------------------|-------|----------|--------|
| `choose` | Pick one (or several with `--limit`) from items given as args or one per line on stdin; selected markers; prints the selection (M1) | Kuchi >= v0.2.0, Irodori >= v0.2.0 | P1 | Planned |
| `input` | Single-line input: placeholder, prefill, character limit, password mode (no echo, buffer wiped); prints the value (M1) | Kuchi >= v0.2.0, Irodori >= v0.2.0 | P1 | Planned |
| `filter` | Fuzzy filter over stdin lines with live match highlight; single or multi-select; the UI never touches stdin because it uses the controlling terminal | Kuchi >= v0.2.0, Irodori >= v0.2.0 | P1 | Planned |
| `write` | Multi-line text entry (message, note); submit key and cancel; prints the text | Kuchi >= v0.2.0; Toi (multi-line field, new) or own minimal editor | P2 | Planned |
| `file` | Pick a file or directory starting at a path; optional extension filter, hidden-files toggle | Kuchi >= v0.2.0; list widget via the optional Chakai target | P2 | Planned |
| `confirm` extensions (found in review) | Distinct word or exit code for cancel in `--print`, optional `--affirmative` / `--negative` labels, `--timeout` default | none | P2 | Idea |
| `wait` (found in review) | "Press any key to continue" with a message; exit 0 on key, cancel code on Esc | Kuchi >= v0.2.0 | P3 | Idea |
| Multi-field prompt (found in review) | A small form (several named values) printed as `name=value` lines; only if needed twice (M3, optional Toi target) | Toi >= v0.2.0 | P3 | Idea |

---

## Commands: show and run

| Feature | What it is / why | Needs | Priority | Status |
|---------|------------------|-------|----------|--------|
| `spin` | Run a command with a spinner and title; show or hide its output; exit code and signals pass through; stdout of the child stays clean | Kuchi >= v0.2.0 (poll with timeout); Ishidatami Spinner (v0.3.0) only via the Chakai target | P1 | Planned |
| `style` | Apply colors, bold / italic / underline, borders, padding, margin and alignment to text args or stdin, using Irodori (M3) | Irodori >= v0.2.0; borders / padding helpers (Irodori new, join helpers exist in v0.3.0) | P2 | Planned |
| `format` | Render text as markdown, code or a template with `{{ }}`-style placeholders from env / flags; width-aware wrapping | Irodori >= v0.2.0; a markdown subset renderer (new, owned here) | P3 | Idea |
| `join` | Join text blocks horizontally or vertically with alignment and gap | Irodori >= v0.3.0 (`irodori_join_h`, `irodori_stack_v`) | P2 | Planned |
| `pager` | Scrollable viewer for a file or stdin, with search and line numbers | Kuchi >= v0.2.0; Ishidatami Viewport (v0.2.0) via the Chakai target | P2 | Planned |
| `table` | CSV / TSV from stdin rendered as a table; selectable rows print the chosen row | Irodori >= v0.3.0; Chakai target for selection | P2 | Planned |
| `log` | Print structured, styled log lines (level, time, key=value pairs) to stdout or stderr | Irodori >= v0.2.0 | P3 | Planned |
| `progress` (found in review) | Read percentages or `n/total` lines from stdin and draw a bar | Kuchi >= v0.2.0; Ishidatami Progress (v0.3.0) via the Chakai target | P3 | Idea |

---

## Output and scripting behavior

| Feature | What it is / why | Needs | Priority | Status |
|---------|------------------|-------|----------|--------|
| Result on stdout, UI on the controlling tty | Done for `confirm` (v0.1.2); every new command must keep it | Kuchi >= v0.2.0 | P1 | Planned |
| `--plain` / non-interactive fallback | Policy for runs without a terminal: read the answer from stdin, take the default, or fail (M2); one rule for all commands | none | P1 | Planned |
| Exit-code table | One table for all commands: 0 ok, 1 no / empty, a distinct cancel code (for example 130), usage 2, no terminal 3, terminal error 4, timeout code; a change to `confirm` needs a documented break | none | P1 | Planned |
| `--timeout` | Give up after N seconds with the timeout code, or take the default | Kuchi >= v0.2.0 (poll with timeout) | P2 | Planned |
| Selection output formats | Newline-separated (default), NUL-separated for `xargs -0`, JSON array; consistent across `choose`, `filter`, `file`, `table` | none | P1 | Planned |
| Preselect and defaults | `--selected`, `--default`, prefilled values; same flag names everywhere | none | P1 | Planned |
| Choices with descriptions | Items as `value<TAB>description` (or a second arg); show the description, print the value | none | P2 | Planned |
| `--out FILE` (found in review) | Write the result to a file instead of stdout (open item in [contract.md](contract.md#open-items)) | none | P3 | Idea |
| Auto-select shortcuts (found in review) | `--select-if-one`, `--exit-0-if-empty` to avoid pointless prompts in scripts | none | P3 | Idea |
| `--no-input` guard (found in review) | Fail fast (usage-style error) instead of prompting; for CI wrappers | none | P2 | Idea |
| Bounded input (found in review) | Caps on line length, line count and total bytes read from stdin, with a clear error; hostile or huge input must not exhaust memory | none | P1 | Planned |
| Quoting helper (found in review) | `--quote` prints a shell-safe form (POSIX or PowerShell) so scripts can `eval`-free reuse values | none | P3 | Idea |
| Non-UTF-8 input policy (found in review) | Decide: reject, replace, or pass bytes through for items and values; document per command | none | P2 | Idea |

---

## Look and layout

| Feature | What it is / why | Needs | Priority | Status |
|---------|------------------|-------|----------|--------|
| `--height` / `--width` | Fix the UI size; clamp to the terminal; percentage forms | Kuchi >= v0.2.0 | P2 | Planned |
| Inline mode (found in review) | Draw below the cursor instead of the alternate screen so earlier output stays visible; needs a non-alt present path | Kuchi (new: present without cursor-home / alt screen) | P2 | Idea |
| `--header` / `--prompt` / `--cursor` flags | Text above the list, prompt prefix and cursor / marker glyphs, with the same names in every command | none | P2 | Planned |
| Theming through flags and env | Colors via flags (`--fg`, `--selected-fg`, ...) and environment variables (for example `KOGATANA_*`); one place resolves precedence | Irodori >= v0.2.0 | P2 | Planned |
| `NO_COLOR` / `--no-color` (found in review) | `NO_COLOR` already follows Kuchi's level for `confirm`; add the explicit flag and document precedence | Irodori >= v0.2.0 | P3 | Planned |
| Config file | Defaults per command in a small file (location per platform); flags and env override it | none | P3 | Idea |
| Wide-character and narrow-terminal behavior (found in review) | Items and headers cut by display width, never split a character; minimum-size message | Irodori >= v0.2.0 (`irodori_truncate`) | P2 | Planned |

---

## Robustness and platforms

| Feature | What it is / why | Needs | Priority | Status |
|---------|------------------|-------|----------|--------|
| Signal handling | Documented behavior for SIGINT, SIGTERM, SIGHUP, SIGWINCH and (for `spin`) forwarding to the child; terminal always restored | Kuchi >= v0.4.0 (restore hardening) | P1 | Planned |
| Windows parity | Every command works on Windows Terminal and conhost, including the `CONIN$` / `CONOUT$` path; run in CI, not only compile-checked | Kuchi (Windows backend verified) | P1 | Planned |
| Background jobs (found in review) | A background `confirm` / `choose` stops with SIGTTOU today; decide fail-fast vs documented behavior | Kuchi (open item 8) | P3 | Idea |
| Resize and redraw coverage (found in review) | pty tests for resize, tiny sizes and wide characters for every new command | none | P2 | Planned |
| Argument-parser fuzzing (found in review) | Random argv and stdin must never crash or hang | none | P2 | Planned |

---

## Docs, packaging and quality

| Feature | What it is / why | Needs | Priority | Status |
|---------|------------------|-------|----------|--------|
| Shell completions | bash, zsh, fish and PowerShell, generated from one command / flag table | none | P2 | Planned |
| Man pages | One page per command plus `kogatana(1)`; the M2 usage examples are the seed | none | P2 | Planned |
| Scripting cookbook | `docs/cookbook.md`: bash and PowerShell recipes (exit codes, `$(...)`, pipes, CI usage, error handling) | none | P2 | Planned |
| `docs/stdout-contract.md` | The frozen wording of the stdout / stderr / exit-code rules (open item in [contract.md](contract.md#open-items)) | none | P1 | Planned |
| Golden tests per command | View goldens at several widths and color levels plus pty scenarios for every command, as `confirm` has | none | P1 | Planned |
| Stability policy for flags | Which flags and exit codes are frozen at which tag; deprecation rule before v1.0.0 | none | P1 | Planned |
| Packaging | Static binary where the platform allows, `install` target, release archives with checksums | none | P2 | Planned |
| Version output (found in review) | `kogatana --version` also lists the pinned Kuchi / Irodori tags (for bug reports) | none | P3 | Idea |

---

## Open questions

1. **Stateful UIs without a framework:** `filter`, `pager`, `table` and `file` need a list or viewport. Hand-rolled loop in the core (small, duplicates Ishidatami) vs only through the optional Chakai target (richer, heavier)? See [architecture.md](architecture.md#best-approaches).
2. **Cancel vs no:** a distinct cancel exit code (for example 130) breaks scripts that rely on 1 for both. Change at v0.2.0, or add it behind a flag?
3. **Inline mode:** needs a Kuchi present path that does not assume the alternate screen. Worth the upstream work, or stay alt-screen only?
4. **`--plain` input source:** stdin, an environment variable, or the default only?
5. **Password input:** no-echo and wipe rules (see [security.md](security.md)); is it a flag of `input` or its own command?
6. **Markdown / code rendering (`format`):** how much of a renderer belongs in a "small knife"? Possibly out of scope for the core binary.
7. **Config file:** is it needed at all if env variables and flags cover defaults? Format and location per platform.
8. **Flag compatibility before 1.0:** how many releases keep a flag after renaming it?
9. **One binary or several:** per-command binaries would shrink the optional-dependency story (`KOGATANA_WITH_CHAKAI`); the single binary is still preferred.

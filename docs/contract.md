# Kogatana - Contract

Kogatana ships executables. Its user-facing contract is the **CLI**: flags, the
stdout/stderr contract and exit codes. The optional shared header is an internal detail.

## Public headers

| Header | Purpose | Stability |
|--------|---------|-----------|
| *(none - the CLI is the public surface)* | `kogatana` subcommands `confirm`, `choose`, `input`, `style` | `experimental` (see [API stability](#api-stability)) |
| `kogatana/kogatana.h` | Optional shared argument parsing used by the commands and by unit tests | `internal` unless docs say otherwise |

Planned layout and CLI sketch: [architecture.md](architecture.md).

---

## Versioning

- **0.x policy:** all releases are 0.x until v1.0.0; a minor bump MAY break the CLI or
  the optional header.
- **Tag scheme:** M0 -> v0.1.0, M1 -> v0.2.0, M2 -> v0.3.0, M3 -> v0.4.0.
- **v1.0.0:** success metrics in [milestones.md](milestones.md#success-metrics) are met and
  the contract is declared stable.
- **Version macros:** `KOGATANA_VERSION_MAJOR`, `KOGATANA_VERSION_MINOR`,
  `KOGATANA_VERSION_PATCH` in `kogatana/kogatana.h`; the executable also reports its
  version string (exact flag TBD, see Open items).
- **Exported targets:** `Kogatana::kogatana` (plus plain `kogatana`). Kogatana is
  executables first; the target exists for the optional `libkogatana` used by tests.
- **Pinning:** consumers pin an exact tag (a scripts/CI pipeline should pin the tag of
  the Kogatana it installs or builds).
- **Upgrade flow:** tag the upstream first (Kuchi, Irodori, ...), then bump the
  `<DEP>_TAG` variables here (`KUCHI_TAG`, `IRODORI_TAG`, ...), then tag Kogatana.

---

## API stability

| API group | Status | Notes |
|-----------|--------|-------|
| CLI: subcommands and flags (`confirm`, `choose`, `input`, `style`) | `experimental` | Intent is `stable`; called `experimental` until v1.0.0 |
| CLI: stdout/stderr contract (stdout = machine result only, stderr = UI/errors) | `experimental` | **stable-intent**: intended to be frozen early; `docs/stdout-contract.md` is planned |
| CLI: exit codes (0 success/yes, 1 no/cancel/soft failure, 2+ usage/hard errors) | `experimental` | **stable-intent**: intended to be frozen early |
| `kogatana style` | `experimental` | Optional subcommand (M3) |
| `kogatana/kogatana.h` (shared parsing, version macros) | `internal` | Not a supported API unless docs say otherwise |
| Optional targets `kogatana_chakai`, `kogatana_toi` | `experimental` | Behind `KOGATANA_WITH_CHAKAI` / `KOGATANA_WITH_TOI`, default OFF; must not change the CLI contract |

---

## Conventions

- **Symbol prefix:** `kogatana_` for any symbol in the optional shared header; commands
  are internal (`cmd_*`).
- **Ownership/lifetime:** each invocation is one-shot: open tty -> ask -> print ->
  restore -> exit. Nothing outlives the process; no half-open tty.
- **Error handling:** exit codes `0` (success/yes), `1` (no/cancel/soft failure),
  `2+` (usage/hard errors). Errors and prompt UI go to stderr; stdout carries only the result.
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
| Irodori | hard | v0.1.0 (M0) |
| Chakai | optional | v0.2.0 |
| Toi | optional | v0.2.0 (M1) |
| Ishidatami | transitive | via Chakai/Toi only |

Per-release notes: see `CHANGELOG.md`.

---

## Open items

Contract-level things NOT yet decided:

- **`docs/stdout-contract.md`:** planned, not yet written; exact frozen wording and when it freezes.
- **Non-tty policy:** explicit `--plain` vs fail on non-tty; exit code for non-tty failure.
- **Flag spelling:** final flag names (`--prompt`, `--item`, `--placeholder`, `--out`, `--plain`, style flags).
- **Version flag:** how the executable reports its version (`--version`?).
- **Frame type for `kuchi_present`:** decided upstream in Kuchi v0.1.0 as a UTF-8 ANSI string (`const char *` + length); `kuchi_fake` captures that string. Still `experimental` until Kuchi v1.0.0.
- **Toi minimum version:** v0.2.0 assumed from Toi's multi-field milestone; confirm when tagged.
- **Chakai v0.2.0:** assumed to contain what the optional one-shot target needs; confirm when tagged.
- **Signals:** exact SIGINT/Ctrl+C exit code (1 vs 2+).
- **Password-like input:** whether it exists, and its no-echo behavior (see [security.md](security.md)).
- **Toi-backed multi-field output:** how multiple values are printed to stdout.

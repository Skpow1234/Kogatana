# Kogatana - Relations

## Requires

| Dependency | Kind | Min version | Linked in | Used for |
|------------|------|-------------|-----------|----------|
| Kuchi | hard | v0.2.0 (`kuchi_open_ex`; M0 itself used v0.1.0) | core | controlling-terminal open/restore, key input, present |
| Irodori | hard | v0.2.0 (M1: truncate, degrade) | core | styling, width, truncate (prompt cut), colour degrade |
| Chakai | optional | v0.2.0 | optional target `kogatana_chakai` (option `KOGATANA_WITH_CHAKAI`, default OFF) | thin interactive one-shot programs instead of hand-rolled loops |
| Toi | optional | v0.2.0 (M1, multi-field) | optional target `kogatana_toi` (option `KOGATANA_WITH_TOI`, default OFF) | multi-field prompts |
| Ishidatami | transitive | via Chakai/Toi only | - | not used directly; enabling the optional targets pulls it in transitively |

Summary: **Requires Kuchi >= v0.2.0, Irodori >= v0.2.0** (core). Chakai and Toi are
optional targets, OFF by default, never needed to build the core.

Notes:

- **v0.1.2 pins exactly Kuchi `v0.2.0` and Irodori `v0.2.0`** (`KUCHI_TAG` / `IRODORI_TAG` in
  `cmake/Dependencies.cmake`; v0.1.1 pinned Kuchi `v0.1.0`, v0.1.0 pinned both to `v0.1.0`) and uses
  nothing else upstream. From Kuchi: `kuchi_open_ex` with `KUCHI_OPEN_CONTROLLING_TTY` (the only
  open call; plain `kuchi_open` is no longer used) and `KUCHI_ERR_NO_TTY`, `kuchi_close`, `kuchi_enter_alt`, `kuchi_poll` (key + resize events),
  `kuchi_present`, `kuchi_size`, `kuchi_color_level`. From Irodori: `irodori_width`,
  `irodori_truncate` (prompt cut, ellipsis U+2026), `irodori_render` (which applies
  `irodori_degrade` itself: RGB -> 256 -> 16 -> none) and the style builders. Kogatana still
  does its own prompt sanitizing (controls, C1, invalid UTF-8); Irodori does not replace it.
  With Kuchi v0.2.0 `confirm` talks to the controlling terminal, so stdin and stdout may be
  anything; see [contract.md](contract.md#where-the-ui-is-drawn).
- Ishidatami is **not** a dependency of Kogatana. Enabling `KOGATANA_WITH_CHAKAI` or
  `KOGATANA_WITH_TOI` pulls Ishidatami in transitively; Kogatana does not use it directly.
- The M0/M1 commands (`confirm`, `choose`, `input`) are built on Kuchi + Irodori with a
  minimal hand-rolled prompt loop, so the core builds with no Chakai/Toi. The optional
  targets add richer interactive implementations.
- The Toi minimum version is taken from Toi's milestones (multi-field arrives in Toi M1,
  tagged v0.2.0); confirm when Toi cuts that tag.
- Irodori does not depend on Kuchi. Whoever links both (Kogatana, or Chakai when the
  optional target is on) maps Kuchi's color capability level to Irodori's own color level enum.
- How these are fetched and pinned: [development.md](development.md#dependencies).

---

## Layering rules

| May depend on | Must not |
|---------------|----------|
| **Kuchi** and **Irodori** (hard, core). Optional targets only: **Chakai** (thin one-shot interactive programs) and **Toi** (multi-field prompts) | Grow its own parallel tea runtime forever (the optional Chakai target is the path for anything bigger); keep half-open ttys; use Ishidatami directly; make an optional dependency required for the core |

Kogatana only knows its upstream (the Requires table). Consumers are informational and
never constrain this repo.

---

## Place in the stack

```text
shell scripts / CI / human at prompt / external scripts/apps (informational)
              │  (call the CLI)
          Kogatana   ← you are here  (cmd/)
       ╱      │      ╲        ╲
  Irodori   Kuchi   Chakai?   Toi?     hard (core): Irodori, Kuchi
                    (opt)     (opt)    ? = optional target, OFF by default
                       ╲       ╱
                      Ishidatami         transitive only, not used directly
```

Upstream (what Kogatana needs): Kuchi, Irodori (hard); Chakai, Toi (optional).
Downstream: shell scripts, CI and future external apps may call the CLI
(informational, not a promise).

---

## Relation to other packages

| Package | Relationship |
|---------|----------------|
| **Kuchi** | Upstream (hard): tty open/restore, key input, present |
| **Irodori** | Upstream (hard): styling and width |
| **Chakai** | Upstream (optional target): interactive one-shot programs when not hand-rolled |
| **Toi** | Upstream (optional target): multi-field prompts |
| **Ishidatami** | Transitive only, via Chakai/Toi; not used directly |
| **Enpei** | Different product (persistent SSH host); no relationship |
| external scripts/apps (informational) | May call the Kogatana CLI from scripts; not required, no promise made |

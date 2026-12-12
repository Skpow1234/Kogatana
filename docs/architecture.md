# Kogatana - Architecture

## Suggested layout

```text
kogatana/
  include/kogatana/kogatana.h   /* optional shared parsing (internal) */
  src/
    main.c
    cmd_confirm.c
    cmd_choose.c
    cmd_input.c
    cmd_style.c
  cmake/Dependencies.cmake      /* FetchContent pins: KUCHI_TAG, IRODORI_TAG, ... */
  tests/
    fakes/                      /* kuchi_fake: scripted keys in, captured frames out */
  docs/
    stdout-contract.md          /* planned */
    contract.md, relations.md, ...
  CMakeLists.txt
  CHANGELOG.md
  Containerfile
  .gitignore
  README.md
```

May live as `cmd/kogatana` inside a monorepo.

---

## CLI sketch

```text
kogatana confirm --prompt "Apply changes?"
kogatana choose  --prompt "Theme:" --item dark --item light
kogatana input   --prompt "Name:" --placeholder "user"
kogatana style   --bold --fg 39 "hello"
```

### Stdout contract (best approach)

| Stream | Use |
|--------|-----|
| **stdout** | Machine-consumed result only (selection text, input value) |
| **stderr** | Prompts UI / errors when needed |
| **exit 0** | Success / yes |
| **exit 1** | No / cancel / soft failure |
| **exit 2+** | Usage / hard errors |

Document this in `docs/stdout-contract.md` (planned) and do not break it lightly. Contract status: see [contract.md](contract.md).

Kogatana maps Kuchi's color capability level to Irodori's own color level enum
(Irodori does not depend on Kuchi).

---

## Best approaches

1. **One-shot lifecycle** — open → ask → print → restore → exit.
2. **Scripts over spectacle** — stable stdout beats fancy flags.
3. **Reuse stones, core stays light** — confirm/choose/input (M0/M1) are built on Kuchi + Irodori with a minimal hand-rolled prompt loop, so the core builds with no Chakai/Toi. The optional targets (`KOGATANA_WITH_CHAKAI`, `KOGATANA_WITH_TOI`, OFF by default) add richer interactive implementations; Kogatana must not grow its own parallel runtime forever, so the Chakai target is the path for anything bigger. Ishidatami arrives only transitively via those targets and is not used directly. See [relations.md#requires](relations.md#requires).
4. **Non-tty policy** — explicit `--plain` or fail; never hang on pipes without a decision.
5. **Signal-safe restore** — best effort on SIGINT.
6. **Stay small** — reject feature requests that need a persistent app loop.
7. **Japanese product, boring argv** — `snake` subcommands, GNU-ish flags.

---

## Tradeoffs

| Topic | Tradeoff |
|-------|----------|
| Single binary vs many tools | Discoverability vs unix purity |
| stderr UI vs alt-screen | Alt-screen nicer; stderr simpler for nesting |
| Plain fallback | Automation-friendly vs inconsistent UX |
| Optional Chakai/Toi target vs hand-rolled | DRY and richer UX vs heavier binary (core stays hand-rolled; optional targets OFF by default) |

# Kogatana - Architecture

## Suggested layout

```text
kogatana/
  include/kogatana/kogatana.h   /* optional shared parsing */
  src/
    main.c
    cmd_confirm.c
    cmd_choose.c
    cmd_input.c
    cmd_style.c
  tests/
  docs/stdout-contract.md
  CMakeLists.txt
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

Document this in `docs/stdout-contract.md` and do not break it lightly.

---

## Best approaches

1. **One-shot lifecycle** — open → ask → print → restore → exit.
2. **Scripts over spectacle** — stable stdout beats fancy flags.
3. **Reuse stones** — confirm/choose/input should wrap Ishidatami/Toi when ready.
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
| Link Toi vs hand-rolled | DRY vs heavier binary |

# Kogatana - Architecture

## Layout

```text
Kogatana/
  include/kogatana/kogatana.h   shared internal API: version, exit codes, parsing, confirm core
  src/
    main.c                      entry point: stdio sinks -> kogatana_run(); exit 4 if stdout is not writable
    run.c                       dispatcher, help/version text, usage-error reporting
    args.c                      command-line parsing (pure)
    text.c                      sanitize untrusted text (before any cut), Kuchi -> Irodori color level
    confirm.c                   confirm core (pure): key -> decision state machine, view, exit codes
    cmd_confirm.c               confirm runtime: the only code that talks to Kuchi (kuchi_open_ex, controlling tty)
    (cmd_choose.c, cmd_input.c, cmd_style.c   planned: M1 / M3)
  cmake/Dependencies.cmake      FetchContent pins: KUCHI_TAG, IRODORI_TAG (Kuchi v0.2.0, Irodori v0.2.0)
  tests/
    kogatana_test.h             tiny test helper (each TEST() is its own CTest case)
    fakes/kuchi_fake.{c,h}      scripted keys in, captured frames out, call counters
    test_args.c, test_confirm_update.c, test_confirm_view.c,
    test_cmd_confirm.c, test_run.c        label `unit`
    test_confirm_pty.c          label `integration`: real binary in a pty (Linux)
  .github/workflows/ci.yml      Ubuntu gcc (unit + integration), Windows MSVC (unit)
  docs/                         contract.md, relations.md, ...  (stdout-contract.md planned)
  CMakeLists.txt, CHANGELOG.md, Containerfile, .gitignore, README.md
```

Targets: `kogatana` (the executable, alias `Kogatana::kogatana`) and the internal static library
`kogatana_core` (everything but `main()`). `kogatana_core` uses Kuchi's functions but is not
linked to the Kuchi library: the executable links the real one, the unit tests link
`tests/fakes/kuchi_fake.c`. Only the headers come from the fetched Kuchi.

### The confirm split

```text
argv ──► args.c ──► KogatanaArgs ──► cmd_confirm.c ──► Kuchi (open_ex(CONTROLLING_TTY), alt screen, poll, present, close)
                                          │            └─► stdout: "yes\n" / "no\n" only with --print, after close
                                          │  ▲
              KuchiEvent ─► confirm.c: kogatana_confirm_update()   (state machine)
              state/size/level ─► confirm.c: kogatana_confirm_view() ─► frame string (Irodori)
                         (sanitize -> irodori_truncate -> irodori_render, which degrades colours)
```

Everything left of `cmd_confirm.c` and the two `confirm.c` functions is pure and unit-tested
without a terminal; `cmd_confirm.c` is tested with `kuchi_fake` and, for real, in the pty tests.
The UI uses the alternate screen because `kuchi_present` always starts with cursor-home. Keys and UI
go through the controlling terminal (`/dev/tty`, `CONIN$`/`CONOUT$`), never fds 0/1/2, which is
why stdout is free for the `--print` answer and `x=$(kogatana confirm --print ...)` works.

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
| **stdout** | Machine-consumed result only (selection text, input value; `confirm`: nothing, or `yes`/`no` with `--print`) |
| **stderr** | Errors (the prompt UI is drawn by Kuchi on the alternate screen of the controlling terminal, never on stdout or stderr; see [contract.md](contract.md#where-the-ui-is-drawn)) |
| **exit 0** | Success / yes |
| **exit 1** | No / cancel / soft failure |
| **exit 2+** | Usage / hard errors (M0: 2 usage, 3 no controlling terminal, 4 terminal error) |

Document this in `docs/stdout-contract.md` (planned) and do not break it lightly. Contract status: see [contract.md](contract.md).

Kogatana maps Kuchi's color capability level to Irodori's own color level enum
(Irodori does not depend on Kuchi). The view pipeline is: sanitize the prompt (`text.c`: controls,
C1 and invalid UTF-8 become one column each), cut it with `irodori_truncate` to the room left by
the `[y/n]` hint, then render every segment with `irodori_render`, which degrades the styles to
the capability level. The accent is a single truecolor value; there is no per-level colour code.

---

## Best approaches

1. **One-shot lifecycle** — open → ask → print → restore → exit.
2. **Scripts over spectacle** — stable stdout beats fancy flags.
3. **Reuse stones, core stays light** — confirm/choose/input (M0/M1) are built on Kuchi + Irodori with a minimal hand-rolled prompt loop, so the core builds with no Chakai/Toi. The optional targets (`KOGATANA_WITH_CHAKAI`, `KOGATANA_WITH_TOI`, OFF by default) add richer interactive implementations; Kogatana must not grow its own parallel runtime forever, so the Chakai target is the path for anything bigger. Ishidatami arrives only transitively via those targets and is not used directly. See [relations.md#requires](relations.md#requires).
4. **Non-tty policy** — `confirm` asks on the controlling terminal whatever stdin/stdout are and fails with exit 3 only when there is none; a `--plain` fallback is an M2 question. Never hang on pipes without a decision.
5. **Signal-safe restore** — best effort on SIGINT.
6. **Stay small** — reject feature requests that need a persistent app loop.
7. **Japanese product, boring argv** — `snake` subcommands, GNU-ish flags.

---

## Tradeoffs

| Topic | Tradeoff |
|-------|----------|
| Single binary vs many tools | Discoverability vs unix purity |
| stderr UI vs alt-screen | Alt-screen nicer; stderr simpler for nesting. v0.1.2 draws on the controlling terminal (alt screen), so stdout and stderr stay free |
| Plain fallback | Automation-friendly vs inconsistent UX |
| Optional Chakai/Toi target vs hand-rolled | DRY and richer UX vs heavier binary (core stays hand-rolled; optional targets OFF by default) |

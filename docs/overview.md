# Kogatana

**小刀** — *small knife*  
Scriptable CLI helpers for the Chakai Stack. C17 programs + thin libraries.

Inspiration (ideas only, not an API clone): **Gum** — glamorous shell
prompts and helpers. **Kogatana** is a sharp little blade: one job per
invocation, then it goes back in the sheath (terminal restored).

---

## What we are building

A set of **one-shot CLI tools** (and optional tiny lib) that:

1. Ask a single question or apply a single style echo
2. Print a **script-friendly** result on stdout
3. Use exit codes intentionally
4. Open the tty via **Kuchi**, style via **Irodori**; optionally a thin **Chakai**/**Toi** program (optional targets, OFF by default)
5. **Always** restore the terminal before exit
6. Do **not** become a second application framework

### MVP commands

| Command | Role |
|---------|------|
| `kogatana confirm` | Yes/no; exit 0/1 |
| `kogatana choose` | Pick one from list → print selection |
| `kogatana input` | Single-line input → print value |
| `kogatana style` (optional) | Style text to stdout for scripts |

### In scope

Upstream requirements (Kuchi, Irodori; optional Chakai/Toi): see
[relations.md#requires](relations.md#requires). Kogatana is independent and consumable
by tag; cloning this repo alone is enough to build and unit-test it.

- Subcommands above
- `--out` / stdout contract documented
- Non-tty detection (fail or plain-fallback)
- Ctrl+C restore path

### Out of scope (early)

- Full TUI app framework (use **Chakai** apps instead)
- SSH multiplexing (**Enpei**)
- Becoming “bash with training wheels”
- Cloning Gum flags 1:1

---

## Summary

| Question | Answer |
|----------|--------|
| What is Kogatana? | **Tiny scriptable prompt CLIs** |
| MVP? | confirm, choose, input |
| Motto? | Cut once, sheath (restore), exit |
| Must not? | Become the app framework |

# Kogatana - Milestones

## Milestones

| Milestone | Release tag | Requires (upstream) |
|-----------|-------------|---------------------|
| M0 — confirm | v0.1.0 (v0.1.1: Irodori v0.2.0 adopted, no CLI change; v0.1.2: Kuchi v0.2.0 adopted, `confirm` works with redirected stdin/stdout, `--print`) | Kuchi >= v0.2.0, Irodori >= v0.2.0 (v0.1.0 itself: Kuchi >= v0.1.0, Irodori >= v0.1.0) |
| M1 — choose + input | v0.2.0 (still reserved: v0.1.2 is not M1) | Kuchi >= v0.2.0, Irodori >= v0.2.0 |
| M2 — scripting polish | v0.3.0 | Kuchi >= v0.2.0, Irodori >= v0.2.0 |
| M3 — style + Toi | v0.4.0 | Kuchi >= v0.2.0, Irodori >= v0.2.0; optional Toi target: Toi >= v0.2.0 (see [relations.md#requires](relations.md#requires)) |

### M0 — confirm (release: v0.1.0)
**Goal:** `kogatana confirm` works as a one-shot prompt with a guaranteed terminal restore.

**Deliverables:**
- [x] `kogatana confirm` with Kuchi restore - prompt from `PROMPT` / `--prompt`, `--default yes|no|none`, y/n/Enter/Esc/Ctrl+C/Ctrl+D, alt-screen UI with width-aware clipping and colour levels, `kuchi_close` on every path; 20 + 18 + 24 + 23 + 12 unit cases (arguments, key state machine, view goldens, runtime with `kuchi_fake`, dispatcher/version)
- [x] exit 0/1 contract - 0 yes, 1 no/cancel, 2 usage, 3 no terminal, 4 terminal error ([contract.md](contract.md#exit-codes)); 22 pty scenarios in `ctest -L integration`
- [ ] Works on Windows Terminal + one Unix shell - the code is portable (only Kuchi/Irodori/stdio) and the Unix side is verified through a pseudo-terminal, but nothing has run on Windows yet, so this stays unticked

**Verify:** `ctest -L unit` (argument parsing, exit codes with `kuchi_fake`); `ctest -L integration` and a manual run of `kogatana confirm --prompt "Apply changes?"; echo $?` on a real tty.

**Scope notes (honest status):**
- Verified on Linux (gcc 15 in Podman, `-Werror`: Debug, Release, ASan + UBSan; Kuchi and Irodori fetched by tag `v0.1.0` from a clean build directory; the 22 pty scenarios repeated 50 times serially and 30 times in parallel without a failure). **Not** run on native Windows / MSVC (the Windows CI job is configured but unverified, and Kuchi's Windows backend has never run), and the binary has only been driven through a pseudo-terminal, not a real terminal emulator (Windows Terminal, xterm, ...).
- v0.1.0 / v0.1.1 needed a terminal on **both** stdin and stdout (Kuchi v0.1.0 drew on fd 1 and read fd 0): with a piped stdout or stdin they exited 3. **v0.1.2 removes that limitation** with Kuchi v0.2.0 (`kuchi_open_ex`, controlling terminal): `x=$(kogatana confirm --print "Sure?")`, `| tee` and `> file` work; exit 3 now means "no controlling terminal". v0.1.2 verification (Linux, gcc 15 in Podman, `-Werror`: Debug, Release, ASan + UBSan, all 43 pty scenarios repeated 20 times serially in each of the three builds and 20 times in parallel in Debug and ASan + UBSan, no failure) is recorded in `CHANGELOG.md`; it is **not** verified on native Windows (Kuchi's `CONIN$` / `CONOUT$` path is compile-checked only there) or in a real terminal emulator. See [contract.md](contract.md#where-the-ui-is-drawn).
- v0.1.0 clipped with a small own clip over `irodori_width` and picked the accent colour per level by hand (Irodori v0.1.0 had no truncate or degrade). **v0.1.1** replaces both with Irodori v0.2.0 (`irodori_truncate`, `irodori_degrade` through `irodori_render`); the CLI is unchanged, and the only visible byte change is the 256-colour accent (index 73 instead of 74). See [contract.md](contract.md#open-items) and `CHANGELOG.md`. v0.1.1 verification is recorded there; the "Verified on Linux" line above describes v0.1.0.
- No Chakai / Toi / Ishidatami: the prompt loop is hand-rolled on Kuchi + Irodori.

**Requires:** Kuchi >= v0.2.0 (v0.1.2), Irodori >= v0.2.0.

### M1 — choose + input (release: v0.2.0)
**Goal:** `choose` and `input` print their result on stdout with clean cancel paths.

**Deliverables:**
- [ ] List choose → stdout selection
- [ ] Input → stdout value
- [ ] Cancel paths

**Verify:** `ctest -L unit` (piped stdout holds only the selection/value; cancel exits 1); manual `kogatana choose --item dark --item light` on a real tty.

**Requires:** Kuchi >= v0.2.0, Irodori >= v0.2.0. (The prompts use a minimal hand-rolled loop; no Chakai/Toi needed.)

### M2 — scripting polish (release: v0.3.0)
**Goal:** the commands behave predictably in scripts and CI, including without a tty.

**Deliverables:**
- [ ] `--plain` / non-tty behavior
- [ ] Man/usage examples for PowerShell + bash
- [ ] CI CLI tests

**Verify:** `ctest -L unit` in CI (Podman image) passes; piped-stdin runs behave per the non-tty policy.

**Requires:** Kuchi >= v0.2.0, Irodori >= v0.2.0.

### M3 — style + Toi (release: v0.4.0)
**Goal:** add the optional `style` subcommand and, only if needed, a Toi-backed multi-field prompt.

**Deliverables:**
- [ ] Optional `style` subcommand via Irodori
- [ ] Optional Toi-backed multi-field one-shot (only if needed twice)

**Verify:** `ctest -L unit` covers `style` output; the Toi target builds with `-DKOGATANA_WITH_TOI=ON` and its integration run passes on a real tty.

**Requires:** Kuchi >= v0.2.0, Irodori >= v0.2.0; the optional Toi target (`KOGATANA_WITH_TOI`) needs Toi >= v0.2.0 (Ishidatami arrives transitively).

---

## Suggested start

Guidance, not a requirement: start once Kuchi and Irodori have their first tags
(Kuchi M0 + Irodori M0). The optional targets are happier later, once Chakai and Toi
(and, through them, Ishidatami confirm/list) exist; the core does not wait for them.

---

## Success metrics

1. `kogatana confirm` usable inside a PowerShell and bash script.
2. Interrupt leaves the terminal usable.
3. Stdout never polluted with UI chrome in script mode.
4. Binary stays a helper — apps with real sessions use Chakai, not Kogatana.

Features beyond M3: see [roadmap.md](roadmap.md).

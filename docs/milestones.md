# Kogatana - Milestones

## Milestones

| Milestone | Release tag | Requires (upstream) |
|-----------|-------------|---------------------|
| M0 — confirm | v0.1.0 | Kuchi >= v0.1.0, Irodori >= v0.1.0 |
| M1 — choose + input | v0.2.0 | Kuchi >= v0.1.0, Irodori >= v0.1.0 |
| M2 — scripting polish | v0.3.0 | Kuchi >= v0.1.0, Irodori >= v0.1.0 |
| M3 — style + Toi | v0.4.0 | Kuchi >= v0.1.0, Irodori >= v0.1.0; optional Toi target: Toi >= v0.2.0 (see [relations.md#requires](relations.md#requires)) |

### M0 — confirm (release: v0.1.0)
**Goal:** `kogatana confirm` works as a one-shot prompt with a guaranteed terminal restore.

**Deliverables:**
- [ ] `kogatana confirm` with Kuchi restore
- [ ] exit 0/1 contract
- [ ] Works on Windows Terminal + one Unix shell

**Verify:** `ctest -L unit` (argument parsing, exit codes with `kuchi_fake`); `ctest -L integration` and a manual run of `kogatana confirm --prompt "Apply changes?"; echo $?` on a real tty.

**Requires:** Kuchi >= v0.1.0, Irodori >= v0.1.0.

### M1 — choose + input (release: v0.2.0)
**Goal:** `choose` and `input` print their result on stdout with clean cancel paths.

**Deliverables:**
- [ ] List choose → stdout selection
- [ ] Input → stdout value
- [ ] Cancel paths

**Verify:** `ctest -L unit` (piped stdout holds only the selection/value; cancel exits 1); manual `kogatana choose --item dark --item light` on a real tty.

**Requires:** Kuchi >= v0.1.0, Irodori >= v0.1.0. (The prompts use a minimal hand-rolled loop; no Chakai/Toi needed.)

### M2 — scripting polish (release: v0.3.0)
**Goal:** the commands behave predictably in scripts and CI, including without a tty.

**Deliverables:**
- [ ] `--plain` / non-tty behavior
- [ ] Man/usage examples for PowerShell + bash
- [ ] CI CLI tests

**Verify:** `ctest -L unit` in CI (Podman image) passes; piped-stdin runs behave per the non-tty policy.

**Requires:** Kuchi >= v0.1.0, Irodori >= v0.1.0.

### M3 — style + Toi (release: v0.4.0)
**Goal:** add the optional `style` subcommand and, only if needed, a Toi-backed multi-field prompt.

**Deliverables:**
- [ ] Optional `style` subcommand via Irodori
- [ ] Optional Toi-backed multi-field one-shot (only if needed twice)

**Verify:** `ctest -L unit` covers `style` output; the Toi target builds with `-DKOGATANA_WITH_TOI=ON` and its integration run passes on a real tty.

**Requires:** Kuchi >= v0.1.0, Irodori >= v0.1.0; the optional Toi target (`KOGATANA_WITH_TOI`) needs Toi >= v0.2.0 (Ishidatami arrives transitively).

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

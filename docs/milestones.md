# Kogatana - Milestones

## Milestones

### M0 — confirm
- [ ] `kogatana confirm` with Kuchi restore
- [ ] exit 0/1 contract
- [ ] Works on Windows Terminal + one Unix shell

### M1 — choose + input
- [ ] List choose → stdout selection
- [ ] Input → stdout value
- [ ] Cancel paths

### M2 — scripting polish
- [ ] `--plain` / non-tty behavior
- [ ] Man/usage examples for PowerShell + bash
- [ ] CI CLI tests

### M3 — style + Toi
- [ ] Optional `style` subcommand via Irodori
- [ ] Optional Toi-backed multi-field one-shot (only if needed twice)

---

## Success metrics

1. `kogatana confirm` usable inside a PowerShell and bash script.
2. Interrupt leaves the terminal usable.
3. Stdout never polluted with UI chrome in script mode.
4. Binary stays a helper — apps with real sessions use Chakai, not Kogatana.

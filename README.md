# Kogatana

**小刀** — *small knife*  
Scriptable CLI helpers for the Chakai Stack. C17 programs + thin libraries.

Requires: Kuchi >= v0.2.0, Irodori >= v0.2.0 (optional targets: Chakai >= v0.2.0, Toi >= v0.2.0). See [docs/relations.md](docs/relations.md#requires).

## Status

M0 (`confirm`, tag v0.1.0; v0.1.1 adopts Irodori v0.2.0 for prompt truncation and colour degrade, no CLI change; v0.1.2 adopts Kuchi v0.2.0 so `confirm` works with redirected stdin/stdout, and adds `--print`) is implemented; `choose`, `input` and `style` come later
(see [docs/milestones.md](docs/milestones.md)).

```text
kogatana confirm [--prompt TEXT | TEXT] [--default yes|no|none] [--print]
kogatana --help | --version
```

```bash
if kogatana confirm "Apply changes?" --default no; then echo applied; fi
kogatana confirm --prompt "Continue?"; echo "exit=$?"
answer=$(kogatana confirm --print --default no "Delete everything?")   # "yes", "no" or "" (cancelled)
kogatana confirm "Proceed?" | tee /dev/null; echo "exit=${PIPESTATUS[0]}"
```

`y`/`n` answer, Enter takes `--default`, Esc/Ctrl+C/Ctrl+D cancel. Exit codes: `0` yes, `1` no or
cancelled, `2` usage error, `3` no controlling terminal, `4` terminal error. The answer is the exit code;
by default nothing is written to stdout. `--print` also writes `yes` or `no` (plus a newline) to stdout,
and nothing when cancelled. The prompt is drawn on, and the keys are read from, the **controlling
terminal** (Kuchi v0.2.0), so `x=$(kogatana confirm --print ...)`, `kogatana confirm | tee` and
`kogatana confirm > file` work; stdin is never read (`echo y | kogatana confirm` still asks on the
terminal). Exit 3 means there is no controlling terminal at all (a daemon, `setsid`, most CI runners).
Not verified: native Windows, real terminal emulators. Details:
[docs/contract.md](docs/contract.md#cli-confirm-m0).

Build and test (Linux, Podman; Kuchi and Irodori are fetched by tag):

```powershell
podman build -t kogatana-dev -f Containerfile .
podman run --rm -v "${PWD}:/work/Kogatana" -w /work/Kogatana kogatana-dev bash -c "cmake -S . -B /tmp/b -G Ninja -DKOGATANA_WARNINGS_AS_ERRORS=ON && cmake --build /tmp/b && ctest --test-dir /tmp/b --output-on-failure"
```

## Documentation

All project documentation lives in [`docs/`](docs/).

| Doc | What it covers |
|-----|----------------|
| [docs/overview.md](docs/overview.md) | What the project is, in/out of scope, summary |
| [docs/architecture.md](docs/architecture.md) | Suggested layout, API sketch, best approaches, tradeoffs |
| [docs/contract.md](docs/contract.md) | Public headers, versioning, API stability |
| [docs/relations.md](docs/relations.md) | Requires table, place in the stack and relation to other packages |
| [docs/tech-stack.md](docs/tech-stack.md) | Language (C17), build, platform and library choices |
| [docs/milestones.md](docs/milestones.md) | Milestones M0-M3 and success metrics |
| [docs/roadmap.md](docs/roadmap.md) | Backlog of features beyond M3 (not a promise) |
| [docs/security.md](docs/security.md) | Security considerations and threat notes |
| [docs/development.md](docs/development.md) | Build, test and run locally (Podman and native gcc), dependencies, standalone mode |

## Root files

- `CHANGELOG.md` - release notes
- `CMakeLists.txt`, `cmake/Dependencies.cmake` - build and pinned upstream tags (Kuchi, Irodori)
- `include/`, `src/`, `tests/` - code, unit tests (`unit`) and pty tests (`integration`)
- `.github/workflows/ci.yml` - CI (Ubuntu gcc, Windows MSVC)
- `Containerfile` - Linux gcc build/test image (Podman or Docker)
- `CONTRIBUTING.md` - rules: compile and test before pushing; at least 5 unit tests per feature (read it before contributing)

## How to reference these docs

- **Inside this repo:** use relative links, e.g. `[architecture](docs/architecture.md)` from the root, or `[relations](relations.md)` between docs.
- **To a section:** append the heading anchor, e.g. `docs/milestones.md#milestones`.
- **From another project:** use plain text `Kogatana/docs/<doc>.md` or the GitHub URL `https://github.com/Skpow1234/Kogatana/blob/main/docs/<doc>.md`. Repos are independent; the sibling-folder layout (`Foundation/`) is only a local convenience.
- **In chat or commits:** use the short form `Kogatana/docs/<doc>.md` (for example `Kogatana/docs/tech-stack.md`).

## Tech stack at a glance

C17. See [docs/tech-stack.md](docs/tech-stack.md) for details.

Build and run: [docs/development.md](docs/development.md) (Podman `Containerfile` included).

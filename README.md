# Kogatana

**小刀** — *small knife*  
Scriptable CLI helpers for the Chakai Stack. C17 programs + thin libraries.

Requires: Kuchi >= v0.1.0, Irodori >= v0.1.0 (optional targets: Chakai >= v0.2.0, Toi >= v0.2.0). See [docs/relations.md](docs/relations.md#requires).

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
| [docs/security.md](docs/security.md) | Security considerations and threat notes |
<<<<<<< HEAD
| [docs/development.md](docs/development.md) | Build, test and run locally (Podman and native gcc), dependencies, standalone mode |

## Root files

- `CHANGELOG.md` - release notes
- `Containerfile` - Linux gcc build/test image (Podman or Docker)
=======
| [docs/development.md](docs/development.md) | Build, test and run locally (Podman and native gcc), sibling dependencies |
>>>>>>> 9ddfccbacd073a8d62d3108f8351a2b68cf18551

## How to reference these docs

- **Inside this repo:** use relative links, e.g. `[architecture](docs/architecture.md)` from the root, or `[relations](relations.md)` between docs.
- **To a section:** append the heading anchor, e.g. `docs/milestones.md#milestones`.
- **From another project:** use plain text `Kogatana/docs/<doc>.md` or the GitHub URL `https://github.com/Skpow1234/Kogatana/blob/main/docs/<doc>.md`. Repos are independent; the sibling-folder layout (`Foundation/`) is only a local convenience.
- **In chat or commits:** use the short form `Kogatana/docs/<doc>.md` (for example `Kogatana/docs/tech-stack.md`).

## Tech stack at a glance

C17. See [docs/tech-stack.md](docs/tech-stack.md) for details.

Build and run: [docs/development.md](docs/development.md) (Podman `Containerfile` included).

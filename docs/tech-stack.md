# Kogatana - Tech stack

## Tech stack

| Choice | Recommendation |
|--------|----------------|
| Language | **C17** |
| Build | CMake executable(s) `kogatana` (+ optional `libkogatana` for tests) |
| Containers | Podman (Linux gcc image via `Containerfile`); see [development.md](development.md) |
| Pack | Single binary with subcommands (like git) preferred |
| Test | CLI tests with fake tty where possible; argv/stdout contracts |
| Phase gate | After Kuchi M0 + Irodori M0; happier after Ishidatami confirm/list exist |

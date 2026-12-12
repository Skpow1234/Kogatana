# Kogatana - Tech stack

## Tech stack

| Choice | Recommendation |
|--------|----------------|
| Language | **C17** |
| Build | CMake executable(s) `kogatana` (+ optional `libkogatana` for tests); upstream deps fetched by tag via FetchContent (see [development.md](development.md#dependencies)) |
| Deps | Fetched by git tag via CMake FetchContent (`cmake/Dependencies.cmake`); see [development.md](development.md#dependencies) |
| Containers | Podman (Linux gcc image via `Containerfile`); see [development.md](development.md) |
| Pack | Single binary with subcommands (like git) preferred |
| Test | CLI tests with a `kuchi_fake` where possible (CTest labels `unit` / `integration`); argv/stdout contracts |
| Requires | See [relations.md#requires](relations.md#requires) |

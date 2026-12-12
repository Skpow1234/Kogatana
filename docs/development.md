# Kogatana - Local development

How to build, test and run Kogatana locally. The commands assume the project
has a `CMakeLists.txt` (see [architecture.md](architecture.md) for the planned layout).

<<<<<<< HEAD
Kogatana is a set of executables. Interactive commands need a real tty, so use
`podman run -it`. Piping stdout works without one.

## Quick start (this repo only)

Clone only this repo. Dependencies are fetched automatically (see [Dependencies](#dependencies)).

```powershell
git clone https://github.com/Skpow1234/Kogatana.git
cd Kogatana
```

Native Windows (gcc / MinGW-w64):

```powershell
cmake -S . -B build-win -G "MinGW Makefiles"
cmake --build build-win
ctest --test-dir build-win -L unit --output-on-failure
```

Native Windows (MSVC, from "Developer PowerShell for VS"):

```powershell
cmake -S . -B build-msvc
cmake --build build-msvc --config Debug
ctest --test-dir build-msvc -C Debug -L unit --output-on-failure
```

Podman (Linux, gcc):

```powershell
podman build -t kogatana-dev -f Containerfile .
podman run --rm -it -v "${PWD}:/work/Kogatana" -w /work/Kogatana kogatana-dev bash
# inside the container
cmake -S . -B build-linux -G Ninja
cmake --build build-linux
ctest --test-dir build-linux -L unit --output-on-failure
```

Use a separate build folder per environment (`build-win`, `build-linux`, `build-msvc`)
so CMake caches do not clash.

---

## Dependencies

Authoritative list: [relations.md#requires](relations.md#requires). Kogatana needs
Kuchi and Irodori (hard); Chakai and Toi are optional targets.

Dependencies are resolved by git tag with CMake `FetchContent`, declared in
`cmake/Dependencies.cmake` (planned file):

```cmake
# cmake/Dependencies.cmake
include(FetchContent)
set(KUCHI_TAG "main" CACHE STRING "Kuchi git tag to fetch (use a vX.Y.Z tag once released)")
FetchContent_Declare(kuchi
  GIT_REPOSITORY https://github.com/Skpow1234/Kuchi.git
  GIT_TAG        ${KUCHI_TAG})
FetchContent_MakeAvailable(kuchi)   # provides Kuchi::kuchi

set(IRODORI_TAG "main" CACHE STRING "Irodori git tag to fetch (use a vX.Y.Z tag once released)")
FetchContent_Declare(irodori
  GIT_REPOSITORY https://github.com/Skpow1234/Irodori.git
  GIT_TAG        ${IRODORI_TAG})
FetchContent_MakeAvailable(irodori) # provides Irodori::irodori
```

- One CACHE variable per dependency: `KUCHI_TAG`, `IRODORI_TAG` (and `CHAKAI_TAG`,
  `TOI_TAG` for the optional targets).
- **Bootstrap rule:** until the first tag of a dependency exists, the default pin is
  `main`. This is temporary; switch the default to the tag (e.g. `v0.1.0`) as soon as it exists.
- **Optional dependencies** are separate optional targets, OFF by default, fetched only
  when ON, and never required to build the core:

| Option (default OFF) | Adds target | Fetches |
|----------------------|-------------|---------|
| `KOGATANA_WITH_CHAKAI` | `kogatana_chakai` | Chakai (and Ishidatami transitively) |
| `KOGATANA_WITH_TOI` | `kogatana_toi` | Toi (and Ishidatami transitively) |

```powershell
cmake -S . -B build-win -G "MinGW Makefiles" -DKOGATANA_WITH_CHAKAI=ON
```

---

## Working on several repos at once

The Foundation folder (`C:\Users\Juan\Desktop\Foundation\`) is only a local
convenience. Nothing in this repo requires it or any sibling checkout.

To work on Kogatana and an upstream together, override the fetched dependency with a
local checkout using CMake's built-in `FETCHCONTENT_SOURCE_DIR_<DEP>`:

```powershell
# native
cmake -S . -B build-win -G "MinGW Makefiles" `
  -DFETCHCONTENT_SOURCE_DIR_KUCHI=../Kuchi `
  -DFETCHCONTENT_SOURCE_DIR_IRODORI=../Irodori
```

Inside Podman, mount the Foundation folder and point at `/work/<Name>`:

```powershell
podman run --rm -it -v "$((Resolve-Path ..).Path):/work" -w /work/Kogatana kogatana-dev bash
# inside the container
cmake -S . -B build-linux -G Ninja -DFETCHCONTENT_SOURCE_DIR_KUCHI=/work/Kuchi -DFETCHCONTENT_SOURCE_DIR_IRODORI=/work/Irodori
```

For optional targets the same pattern applies (`FETCHCONTENT_SOURCE_DIR_CHAKAI`,
`FETCHCONTENT_SOURCE_DIR_TOI`).

**Offline:** add `-DFETCHCONTENT_FULLY_DISCONNECTED=ON` together with the overrides.

Keep personal overrides in `CMakeUserPresets.json` (gitignored):

```json
{
  "version": 3,
  "configurePresets": [
    {
      "name": "local-dev",
      "generator": "MinGW Makefiles",
      "binaryDir": "${sourceDir}/build-win",
      "cacheVariables": {
        "FETCHCONTENT_SOURCE_DIR_KUCHI": "../Kuchi",
        "FETCHCONTENT_SOURCE_DIR_IRODORI": "../Irodori",
        "FETCHCONTENT_FULLY_DISCONNECTED": "ON"
      }
    }
  ]
}
```

**Release flow:** tag the upstream (e.g. Kuchi `v0.1.0`) -> bump `KUCHI_TAG` here ->
run the integration tests (`ctest -L integration`, needs a real tty).

---

## Standalone mode

Cloning this one repo is enough to configure, build and run `ctest -L unit`.
Upstream headers (and the real code for non-faked parts) are fetched at the pinned tag.
Fakes replace upstream **behavior** (tty I/O), never upstream headers.

| CTest label | What it covers | Needs |
|-------------|----------------|-------|
| `unit` | Argument parsing; stdout/exit-code behavior with piped stdin/stdout; prompts driven by `kuchi_fake` (scripted keys in, captured frames out) | No terminal, no network |
| `integration` | A real tty run of each command (`confirm`, `choose`, `input`, later `style`) against real Kuchi/Irodori | Real tty; not in a plain container |

Fakes:

| Fake | Replaces upstream behavior | Minimal subset it must provide | Planned path |
|------|---------------------------|--------------------------------|--------------|
| `kuchi_fake` | Kuchi tty I/O: scripted keys in, captured frames out | The Kuchi functions the prompts call: `kuchi_open`, `kuchi_close`, `kuchi_size`, `kuchi_color_level`, `kuchi_poll` (returns scripted key events), `kuchi_present` (captures frames); `kuchi_enter_alt` / `kuchi_leave_alt` only if the prompts use them | `tests/fakes/kuchi_fake.c` |

Irodori is pure (styling/width), so it is used for real in unit tests; no fake is planned.

What can NOT run in a container: the `integration` tier (real tty, Windows Terminal
behavior, Ctrl+C/restore on a real terminal, the Windows console backend).

---

## Podman

Run from the root of this repo in PowerShell. Mount the parent folder so local
override checkouts are visible at `/work/<Name>` (only needed for the overrides above;
a plain build fetches everything by tag).
=======
## Dependencies on sibling projects

Kogatana needs: **Kuchi, Irodori (Chakai/Toi optional)**.

All projects live side by side in `Foundation/` and are separate repos. Sibling
projects are expected at `../<Name>` relative to this repo. Kogatana must also
build and test on its own without any sibling project wherever the line above says "none" or "optional".

Kogatana is a set of executables. Interactive commands need a real tty, so use `podman run -it`. Piping stdout works without one.

## Option A - Podman (Linux, gcc)

Run from the root of this repo in PowerShell. The parent folder is mounted so
sibling projects are visible at `/work/<Name>`.
>>>>>>> 9ddfccbacd073a8d62d3108f8351a2b68cf18551

```powershell
# one-time: build the image
podman build -t kogatana-dev -f Containerfile .

# start a shell in the container (repo + siblings mounted)
podman run --rm -it -v "$((Resolve-Path ..).Path):/work" -w /work/Kogatana kogatana-dev bash

<<<<<<< HEAD
# inside the container (fetches Kuchi/Irodori by tag)
cmake -S . -B build-linux -G Ninja
cmake --build build-linux
ctest --test-dir build-linux -L unit --output-on-failure
```

Kogatana needs `-it` for interactive commands; piping stdout works without a tty.
=======
# inside the container
cmake -S . -B build-linux -G Ninja
cmake --build build-linux
ctest --test-dir build-linux --output-on-failure
```

Use a separate build folder per environment (`build-linux` here, `build-win`
natively) so CMake caches do not clash.
>>>>>>> 9ddfccbacd073a8d62d3108f8351a2b68cf18551

If the mount is empty, run `podman machine start` first and make sure the repo
is under a folder shared with the Podman machine (`C:\Users\...` by default).

<<<<<<< HEAD
---

## Native Windows (gcc / MSVC)
=======
## Option B - Native Windows with gcc (MinGW-w64)
>>>>>>> 9ddfccbacd073a8d62d3108f8351a2b68cf18551

Install a gcc toolchain (WinLibs build of MinGW-w64):

- Download: <https://winlibs.com/> (pick a UCRT, POSIX threads build)
- Or with winget: `winget install BrechtSanders.WinLibs.POSIX.UCRT`
- Alternative: MSYS2, <https://www.msys2.org/>

Open a new terminal so `gcc` is on `PATH`, then:

```powershell
gcc --version
cmake -S . -B build-win -G "MinGW Makefiles"
cmake --build build-win
<<<<<<< HEAD
ctest --test-dir build-win -L unit --output-on-failure
=======
ctest --test-dir build-win --output-on-failure
>>>>>>> 9ddfccbacd073a8d62d3108f8351a2b68cf18551
```

MSVC is also supported (see [tech-stack.md](tech-stack.md)); use the
"Developer PowerShell for VS" and `cmake -S . -B build-msvc`.

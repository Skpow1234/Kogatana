# Kogatana - Local development

How to build, test and run Kogatana locally (layout: [architecture.md](architecture.md)).

Kogatana is a set of executables. Interactive commands need a **controlling terminal** (not
necessarily on stdin/stdout: since v0.1.2 they use Kuchi v0.2.0's `KUCHI_OPEN_CONTROLLING_TTY`, see
[contract.md](contract.md#where-the-ui-is-drawn)), so use `podman run -it` to try them by hand
(without `-t` the container has no controlling terminal and `confirm` exits 3). `--help`, `--version` and
usage errors work without a terminal.

CMake options: `-DKOGATANA_WARNINGS_AS_ERRORS=ON` (CI uses it on Linux) and
`-DKOGATANA_BUILD_TESTS=OFF` (tests default to ON only when Kogatana is the top-level project).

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

The exact check that is run before every push (a throw-away build directory inside the
container, so no root-owned files land in the repo; fetches Kuchi and Irodori by tag):

```powershell
podman build -t kogatana-dev -f Containerfile .
podman run --rm -v "${PWD}:/work/Kogatana" -w /work/Kogatana kogatana-dev bash -c "cmake -S . -B /tmp/b -G Ninja -DKOGATANA_WARNINGS_AS_ERRORS=ON && cmake --build /tmp/b && ctest --test-dir /tmp/b --output-on-failure"
```

Release and ASan + UBSan variants, and flakiness checks for the pty tests:

```powershell
podman run --rm -v "${PWD}:/work/Kogatana" -w /work/Kogatana kogatana-dev bash -c "cmake -S . -B /tmp/r -G Ninja -DCMAKE_BUILD_TYPE=Release -DKOGATANA_WARNINGS_AS_ERRORS=ON && cmake --build /tmp/r && ctest --test-dir /tmp/r --output-on-failure"
podman run --rm -v "${PWD}:/work/Kogatana" -w /work/Kogatana kogatana-dev bash -c "cmake -S . -B /tmp/a -G Ninja -DCMAKE_BUILD_TYPE=Debug -DKOGATANA_WARNINGS_AS_ERRORS=ON -DCMAKE_C_FLAGS='-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer' -DCMAKE_EXE_LINKER_FLAGS='-fsanitize=address,undefined' && cmake --build /tmp/a && ctest --test-dir /tmp/a --output-on-failure && ctest --test-dir /tmp/a -L integration --repeat until-fail:30"
```

Try `confirm` by hand in a pseudo-terminal; the answer is the exit code:

```powershell
podman run --rm -it -v "${PWD}:/work/Kogatana" -w /work/Kogatana kogatana-dev bash -c "cmake -S . -B /tmp/b -G Ninja >/dev/null && cmake --build /tmp/b >/dev/null && /tmp/b/kogatana confirm --prompt 'Apply changes?' --default no; echo exit=`$?"
```

---

## Dependencies

Authoritative list: [relations.md#requires](relations.md#requires). Kogatana needs
Kuchi and Irodori (hard); Chakai and Toi are optional targets.

Dependencies are resolved by git tag with CMake `FetchContent`, declared in
`cmake/Dependencies.cmake`:

```cmake
# cmake/Dependencies.cmake
include(FetchContent)
set(KUCHI_TAG "v0.2.0" CACHE STRING "Kuchi git tag to fetch (use a vX.Y.Z tag once released)")
FetchContent_Declare(kuchi
  GIT_REPOSITORY https://github.com/Skpow1234/Kuchi.git
  GIT_TAG        ${KUCHI_TAG})
FetchContent_MakeAvailable(kuchi)   # provides Kuchi::kuchi

set(IRODORI_TAG "v0.2.0" CACHE STRING "Irodori git tag to fetch (use a vX.Y.Z tag once released)")
FetchContent_Declare(irodori
  GIT_REPOSITORY https://github.com/Skpow1234/Irodori.git
  GIT_TAG        ${IRODORI_TAG})
FetchContent_MakeAvailable(irodori) # provides Irodori::irodori
```

- One CACHE variable per dependency: `KUCHI_TAG`, `IRODORI_TAG` (and `CHAKAI_TAG`,
  `TOI_TAG` for the optional targets).
- **Pins:** v0.1.2 pins `KUCHI_TAG` to `v0.2.0` and `IRODORI_TAG` to `v0.2.0` (v0.1.1 pinned Kuchi
  `v0.1.0`; v0.1.0 pinned both to `v0.1.0`). Bump them only after the upstream tag exists, then run the unit and integration
  tests.
- **Order:** FetchContent keeps the first declaration of a name. Kuchi and Irodori have no
  upstream dependencies, so nothing overlaps; if an optional target (Chakai, Toi) is added later,
  declare Kuchi and Irodori before it so Kogatana's pins win.
- **Headers vs behavior:** `kogatana_core` takes only Kuchi's *include directories* from the
  fetched `Kuchi::kuchi` target; the `kogatana` executable links the real library, the unit tests
  link `tests/fakes/kuchi_fake.c` instead.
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

**Release flow:** tag the upstream (e.g. Kuchi `v0.2.0`) -> bump `KUCHI_TAG` here ->
run the integration tests (`ctest -L integration`, drives the binary through a pty; Linux only).

---

## Standalone mode

Cloning this one repo is enough to configure, build and run `ctest -L unit`.
Upstream headers (and the real code for non-faked parts) are fetched at the pinned tag.
Fakes replace upstream **behavior** (tty I/O), never upstream headers.

| CTest label | What it covers | Needs |
|-------------|----------------|-------|
| `unit` | Argument parsing, the key state machine, view goldens at every colour level, truncation and sanitizing at the cut, Irodori degrade per level, exit codes and restore on every path, help/version; the prompt is driven by `kuchi_fake` (scripted keys in, captured frames out) | No terminal, no network |
| `integration` | The real `kogatana` binary (real Kuchi/Irodori) inside a pseudo-terminal it creates: keys, resize, signals, colour frames at truecolor / 256 / 16, termios restored, stdin/stdout/stderr redirected in every combination (pipe, file, `/dev/null`, `/dev/full`) with the pty as controlling terminal, `--print` output bytes, and a `setsid` child with no controlling terminal -> exit 3 (`tests/test_confirm_pty.c`, Linux only) | A pty (works in a plain Podman container); no Windows console test |

Fakes:

| Fake | Replaces upstream behavior | What it provides | Path |
|------|---------------------------|--------------------------------|--------------|
| `kuchi_fake` | Kuchi tty I/O: scripted keys in, captured frames out | Every function of `kuchi/kuchi.h` the prompts call: `kuchi_open` and `kuchi_open_ex` (they follow Kuchi v0.2.0: `kuchi_open` needs stdin+stdout terminals -> `KUCHI_ERR_NOT_TTY`; `KUCHI_OPEN_CONTROLLING_TTY` ignores stdio and needs a controlling terminal -> `KUCHI_ERR_NO_TTY`; `KUCHI_OPEN_FDS`; bad flags -> `KUCHI_ERR_ARG`; knobs `stdio_is_tty`, `has_controlling_tty`, `fds_are_tty`, `open_result`; it records which open was used and with which flags), `kuchi_close`, `kuchi_enter_alt` / `kuchi_leave_alt`, `kuchi_size`, `kuchi_color_level`, `kuchi_poll` (scripted key/resize/error events; `KUCHI_ERR_IO` when the script runs dry, like closed input), `kuchi_present` (captures frames, can be told to fail), `kuchi_strerror`; it counts open/close/alt calls so tests can prove the terminal was restored | `tests/fakes/kuchi_fake.c` |

Irodori is pure (styling, width, truncate, degrade), so it is used for real in unit tests; no fake is planned.
Tests never hard-code the Kogatana version: the unit tests compare against `project(VERSION)`
(passed in as `KOGATANA_EXPECT_*`, also to the pty test), so a release bump only touches
`CMakeLists.txt`, `include/kogatana/kogatana.h` and the changelog.

What can NOT run in a container: Windows Terminal behavior, a real terminal emulator and the
Windows console backend (the pty tests only prove the POSIX side).

---

## Podman

Run from the root of this repo in PowerShell. Mount the parent folder so local
override checkouts are visible at `/work/<Name>` (only needed for the overrides above;
a plain build fetches everything by tag).

```powershell
# one-time: build the image
podman build -t kogatana-dev -f Containerfile .

# start a shell in the container (repo + siblings mounted)
podman run --rm -it -v "$((Resolve-Path ..).Path):/work" -w /work/Kogatana kogatana-dev bash

# inside the container (fetches Kuchi/Irodori by tag)
cmake -S . -B build-linux -G Ninja
cmake --build build-linux
ctest --test-dir build-linux -L unit --output-on-failure
```

Trying `kogatana confirm` by hand needs `-it` (a controlling terminal); the tests do not (they create their own pty and make it the controlling terminal of the child). With `-it`, stdin/stdout may be piped (`confirm --print "Q?" | cat`); without a controlling terminal `confirm` exits 3 (see [contract.md](contract.md#where-the-ui-is-drawn)).

If the mount is empty, run `podman machine start` first and make sure the repo
is under a folder shared with the Podman machine (`C:\Users\...` by default).

---

## Native Windows (gcc / MSVC)

Install a gcc toolchain (WinLibs build of MinGW-w64):

- Download: <https://winlibs.com/> (pick a UCRT, POSIX threads build)
- Or with winget: `winget install BrechtSanders.WinLibs.POSIX.UCRT`
- Alternative: MSYS2, <https://www.msys2.org/>

Open a new terminal so `gcc` is on `PATH`, then:

```powershell
gcc --version
cmake -S . -B build-win -G "MinGW Makefiles"
cmake --build build-win
ctest --test-dir build-win -L unit --output-on-failure
```

MSVC is also supported (see [tech-stack.md](tech-stack.md)); use the
"Developer PowerShell for VS" and `cmake -S . -B build-msvc`.

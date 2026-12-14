# cmake/Dependencies.cmake
# Upstream dependencies, fetched by git tag. Override a tag with -DKUCHI_TAG=... /
# -DIRODORI_TAG=..., or use a local checkout with -DFETCHCONTENT_SOURCE_DIR_KUCHI=... /
# -DFETCHCONTENT_SOURCE_DIR_IRODORI=...
#
# Order note: FetchContent keeps the FIRST declaration of a dependency name. Kuchi and
# Irodori have no upstream dependencies of their own, so nothing overlaps today. If an
# optional target (Chakai, Toi) is ever added, declare Kuchi and Irodori BEFORE it so that
# Kogatana's pins win over the ones in that target's own Dependencies.cmake.
#
# Both are fetched with their tests and examples off (they default to ON only when they
# are the top-level project).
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

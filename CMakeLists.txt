cmake_minimum_required(VERSION 3.20)

project(Kogatana VERSION 0.1.2 LANGUAGES C)

include(GNUInstallDirs)

# Tests default to ON only when Kogatana is the top-level project.
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
  set(KOGATANA_IS_TOP_LEVEL ON)
else()
  set(KOGATANA_IS_TOP_LEVEL OFF)
endif()

option(KOGATANA_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)
option(KOGATANA_BUILD_TESTS "Build the Kogatana tests" ${KOGATANA_IS_TOP_LEVEL})

# --- version: include/kogatana/kogatana.h must agree with project(VERSION) --------------
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/include/kogatana/kogatana.h" _koga_ver_lines
     REGEX "^#define KOGATANA_VERSION_(MAJOR|MINOR|PATCH) [0-9]+")
foreach(_part MAJOR MINOR PATCH)
  set(_hdr_${_part} "")
  foreach(_line IN LISTS _koga_ver_lines)
    if(_line MATCHES "^#define KOGATANA_VERSION_${_part} ([0-9]+)")
      set(_hdr_${_part} "${CMAKE_MATCH_1}")
    endif()
  endforeach()
endforeach()
if(NOT "${_hdr_MAJOR}.${_hdr_MINOR}.${_hdr_PATCH}" STREQUAL "${PROJECT_VERSION}")
  message(FATAL_ERROR
    "KOGATANA_VERSION_* in include/kogatana/kogatana.h (${_hdr_MAJOR}.${_hdr_MINOR}.${_hdr_PATCH}) "
    "does not match project(VERSION ${PROJECT_VERSION}) in CMakeLists.txt")
endif()

# --- dependencies (Kuchi, Irodori) fetched by git tag -----------------------------------
include(cmake/Dependencies.cmake)

# C17 where CMake knows it (3.21+); CMake 3.20 only knows up to C11.
if(CMAKE_VERSION VERSION_LESS 3.21)
  set(KOGATANA_C_STANDARD 11)
else()
  set(KOGATANA_C_STANDARD 17)
endif()

# Standard and warnings, applied per target and never leaked to consumers.
function(kogatana_configure_target tgt)
  set_target_properties(${tgt} PROPERTIES
    C_STANDARD ${KOGATANA_C_STANDARD}
    C_STANDARD_REQUIRED ON
    C_EXTENSIONS OFF)
  if(MSVC)
    target_compile_options(${tgt} PRIVATE /W4)
    target_compile_definitions(${tgt} PRIVATE _CRT_SECURE_NO_WARNINGS)
    if(KOGATANA_WARNINGS_AS_ERRORS)
      target_compile_options(${tgt} PRIVATE /WX)
    endif()
  else()
    target_compile_options(${tgt} PRIVATE -Wall -Wextra -Wpedantic)
    if(KOGATANA_WARNINGS_AS_ERRORS)
      target_compile_options(${tgt} PRIVATE -Werror)
    endif()
  endif()
endfunction()

# --- internal library: everything except main() and the real Kuchi implementation --------
# It uses Kuchi's functions but is deliberately NOT linked to the Kuchi library: the
# executable links the real one, the unit tests link tests/fakes/kuchi_fake.c instead.
# Only Kuchi's include directories (the real, fetched headers) are taken from the target.
add_library(kogatana_core STATIC
  src/args.c
  src/text.c
  src/confirm.c
  src/cmd_confirm.c
  src/run.c)
get_target_property(_kuchi_includes Kuchi::kuchi INTERFACE_INCLUDE_DIRECTORIES)
target_include_directories(kogatana_core
  PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${_kuchi_includes})
target_link_libraries(kogatana_core PUBLIC Irodori::irodori)
kogatana_configure_target(kogatana_core)

# --- the executable ------------------------------------------------------------------------
add_executable(kogatana src/main.c)
add_executable(Kogatana::kogatana ALIAS kogatana)
target_link_libraries(kogatana PRIVATE kogatana_core Kuchi::kuchi)
kogatana_configure_target(kogatana)

# --- install -------------------------------------------------------------------------------
install(TARGETS kogatana RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

# --- tests ---------------------------------------------------------------------------------
if(KOGATANA_BUILD_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()

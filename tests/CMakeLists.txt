# Unit tests (label "unit"): the real arg parser, state machine, views and Irodori, with the
# terminal replaced by tests/fakes/kuchi_fake.c (scripted keys in, captured frames out). The
# fake defines the kuchi_* functions; the Kuchi HEADERS are the real, fetched ones.
# Integration tests (label "integration", Linux): the real kogatana binary with a pty as its
# controlling terminal and stdin/stdout/stderr redirected in every combination (or no ctty).

# Registers every TEST(name) of tests/<suite>.c as its own CTest test "<suite>.<name>".
function(kogatana_add_unit_test suite)
  add_executable(${suite} ${suite}.c fakes/kuchi_fake.c)
  target_link_libraries(${suite} PRIVATE kogatana_core)
  target_include_directories(${suite} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/fakes)
  target_compile_definitions(${suite} PRIVATE
    KOGATANA_EXPECT_MAJOR=${PROJECT_VERSION_MAJOR}
    KOGATANA_EXPECT_MINOR=${PROJECT_VERSION_MINOR}
    KOGATANA_EXPECT_PATCH=${PROJECT_VERSION_PATCH})
  kogatana_configure_target(${suite})

  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/${suite}.c)
  file(STRINGS ${CMAKE_CURRENT_SOURCE_DIR}/${suite}.c _cases REGEX "^TEST\\(")
  foreach(_line IN LISTS _cases)
    string(REGEX REPLACE "^TEST\\(([A-Za-z0-9_]+)\\).*$" "\\1" _case "${_line}")
    add_test(NAME ${suite}.${_case} COMMAND ${suite} ${_case})
    set_tests_properties(${suite}.${_case} PROPERTIES LABELS unit TIMEOUT 30)
  endforeach()
endfunction()

kogatana_add_unit_test(test_args)
kogatana_add_unit_test(test_confirm_update)
kogatana_add_unit_test(test_confirm_view)
kogatana_add_unit_test(test_cmd_confirm)
kogatana_add_unit_test(test_run)

# POSIX pseudo-terminal integration tests. Linux only; there is no automated Windows console test.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND NOT CMAKE_CROSSCOMPILING)
  add_executable(test_confirm_pty test_confirm_pty.c)
  target_compile_definitions(test_confirm_pty PRIVATE
    KOGATANA_EXPECT_MAJOR=${PROJECT_VERSION_MAJOR}
    KOGATANA_EXPECT_MINOR=${PROJECT_VERSION_MINOR}
    KOGATANA_EXPECT_PATCH=${PROJECT_VERSION_PATCH})
  kogatana_configure_target(test_confirm_pty)
  find_library(KOGATANA_UTIL_LIBRARY util) # openpty(): separate libutil on glibc < 2.34
  if(KOGATANA_UTIL_LIBRARY)
    target_link_libraries(test_confirm_pty PRIVATE ${KOGATANA_UTIL_LIBRARY})
  endif()
  add_dependencies(test_confirm_pty kogatana)
  foreach(_scenario
      yes_key no_key enter_default_yes enter_default_no enter_without_default
      esc ctrl_c ctrl_d other_keys_are_ignored resize sigterm sigint_signal
      stderr_redirected truecolor_frame color256_frame color16_frame hostile_prompt utf8_prompt
      no_ctty_all no_ctty_stdin_tty_stdout_pipe no_ctty_stdin_pipe_stdout_tty
      no_ctty_stdio_are_terminals no_ctty_print
      redirect_stdout_pipe_yes redirect_stdout_file_no redirect_enter_default
      redirect_stdin_pipe_is_not_read redirect_esc redirect_ctrl_c redirect_ctrl_d
      redirect_other_keys_are_ignored redirect_resize redirect_all_three redirect_sigterm
      print_yes_pipe print_no_file print_enter_default print_on_the_terminal
      print_stdout_not_writable stdout_not_writable_without_print
      usage_error help version)
    add_test(NAME test_confirm_pty.${_scenario}
             COMMAND test_confirm_pty $<TARGET_FILE:kogatana> ${_scenario})
    set_tests_properties(test_confirm_pty.${_scenario} PROPERTIES LABELS integration TIMEOUT 60)
  endforeach()
endif()

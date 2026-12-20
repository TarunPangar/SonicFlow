find_package(Threads REQUIRED)

set(SF_TEST_LAUNCHER "" CACHE STRING "Command prefix for running tests (tsan needs setarch -R)")

# The RT guard wraps malloc/free/calloc/realloc so tests can prove that RT code never allocates.
function(sf_add_test name label)
  add_executable(${name} ${name}.c sf_rt_guard.c)
  target_link_libraries(${name} PRIVATE sonicflow_engine_internal Threads::Threads m)
  target_link_options(${name} PRIVATE
    -Wl,--wrap=malloc -Wl,--wrap=free -Wl,--wrap=calloc -Wl,--wrap=realloc)
  sf_basic_warnings(${name})
  add_test(NAME ${name} COMMAND ${SF_TEST_LAUNCHER} $<TARGET_FILE:${name}>)
  set_tests_properties(${name} PROPERTIES LABELS "${label}" TIMEOUT 120)
endfunction()

sf_add_test(test_status   core)
sf_add_test(test_rt_guard core)
sf_add_test(test_denormal core)
sf_add_test(test_smooth   core)
sf_add_test(test_spsc_ring exercise)
sf_add_test(test_swap      exercise)
sf_add_test(test_biquad    exercise)
sf_add_test(test_chain     "core;needs-biquad")

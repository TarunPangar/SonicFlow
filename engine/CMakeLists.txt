add_library(sonicflow_engine STATIC
  src/core/sf_status.c
  src/core/sf_spsc_ring.c
  src/core/sf_swap.c
  src/dsp/sf_smooth.c
  src/dsp/sf_biquad.c
  src/dsp/sf_chain.c)

target_include_directories(sonicflow_engine
  PUBLIC  ${CMAKE_CURRENT_SOURCE_DIR}/include
  PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(sonicflow_engine PUBLIC m)
sf_strict_warnings(sonicflow_engine)

# Internal headers for tests and developer tools only. The app must use the public C API.
add_library(sonicflow_engine_internal INTERFACE)
target_include_directories(sonicflow_engine_internal INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(sonicflow_engine_internal INTERFACE sonicflow_engine)

if(SF_BUILD_TESTS)
  add_subdirectory(tests)
endif()

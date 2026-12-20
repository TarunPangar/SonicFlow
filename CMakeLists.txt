cmake_minimum_required(VERSION 3.22)
project(SonicFlow VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(SF_BUILD_TESTS "Build SonicFlow unit tests" ON)
option(SF_BUILD_TOOLS "Build developer tools (sf-offline)" ON)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(SfWarnings)

if(SF_BUILD_TESTS)
  enable_testing()
endif()

add_subdirectory(engine)

if(SF_BUILD_TOOLS)
  add_subdirectory(tools)
endif()

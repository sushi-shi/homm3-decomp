cmake_minimum_required(VERSION 3.20)

option(HOMM3_WARNINGS_AS_ERRORS "Fail the build on compiler warnings" OFF)
option(HOMM3_ASSERTIONS "Check engine assertions with the release runtime" OFF)
option(HOMM3_FIX_BUGS "Apply the optional bug fixes" OFF)
option(HOMM3_TEST_DRIVER "Build the game with the scripted test driver (docs/hd-testing.md)" OFF)

# One program for every system: the same sources over the platform layer of
# src/Platform, with SDL3 and FFmpeg, built by GCC or Clang. HOMM3_PLATFORM
# names the system and selects its folder in src/Platform (docs/porting.md).
if(CMAKE_HOST_SYSTEM_NAME STREQUAL "Darwin")
  set(host Mac)
elseif(CMAKE_HOST_SYSTEM_NAME STREQUAL "Windows")
  set(host Windows)
else()
  set(host Linux)
endif()
set(HOMM3_PLATFORM "${host}" CACHE STRING "The system the game is built for")
set_property(CACHE HOMM3_PLATFORM PROPERTY STRINGS Windows Linux Mac Web)
if(NOT HOMM3_PLATFORM MATCHES "^(Windows|Linux|Mac|Web)$")
  message(FATAL_ERROR "HOMM3_PLATFORM is Windows, Linux, Mac or Web, not ${HOMM3_PLATFORM}")
endif()
project(Heroes3 LANGUAGES C CXX)
include(cmake/game.cmake)

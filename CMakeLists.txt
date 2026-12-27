cmake_minimum_required(VERSION 3.20)

option(HOMM3_EDITORS "Build the map editor and the campaign editor instead of the game" OFF)
option(HOMM3_CXX17 "Build the editors with clang-cl in C++17 mode and the VC6 SDK" OFF)
option(HOMM3_WARNINGS_AS_ERRORS "Fail the build on compiler warnings" OFF)
option(HOMM3_ASSERTIONS "Check engine assertions with the release runtime" OFF)
option(HOMM3_FIX_BUGS "Apply the optional game and editor bug fixes" OFF)
option(HOMM3_LINK_MAP "Write a .map file beside each editor" OFF)
option(HOMM3_CHECK_EXECUTABLES "Require pinned GOG Complete 4.0 resource files" ON)

# The game is one program for every system: the same sources over the
# platform layer of src/Platform, with SDL3 and FFmpeg, built by GCC
# or Clang. HOMM3_PLATFORM names the system and selects its folder in
# src/Platform (docs/porting.md).
if(NOT HOMM3_EDITORS)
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
  return()
endif()

# The two editors are MFC programs, so they are Windows programs and
# Microsoft's compiler builds them: VC6, or clang-cl with the VC6 SDK. They
# share the game's sources and reach the system through the few files of
# src/Platform/Editors.
if(HOMM3_CXX17)
  set(CMAKE_TOOLCHAIN_FILE "${CMAKE_CURRENT_LIST_DIR}/cmake/clang-cl.cmake")
elseif(NOT CMAKE_TOOLCHAIN_FILE AND NOT CMAKE_HOST_WIN32)
  set(CMAKE_TOOLCHAIN_FILE "${CMAKE_CURRENT_LIST_DIR}/cmake/vc6-wine.cmake")
endif()
set(CMAKE_USER_MAKE_RULES_OVERRIDE "${CMAKE_CURRENT_LIST_DIR}/cmake/windows-rules.cmake")

project(Heroes3 LANGUAGES C CXX)
if(HOMM3_WARNINGS_AS_ERRORS)
  add_compile_options("$<$<COMPILE_LANGUAGE:C,CXX>:/WX>")
endif()
find_package(Python3 REQUIRED COMPONENTS Interpreter)
if(HOMM3_CXX17)
  if(NOT CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
    message(FATAL_ERROR "Use a separate build directory for clang-cl.")
  endif()
  include(cmake/clang-sdk.cmake)
else()
  enable_language(RC)
  if(NOT MSVC_VERSION EQUAL 1200)
    message(FATAL_ERROR "Use VC6, the Win32 Visual Studio solution, or -DHOMM3_CXX17=ON in a fresh directory.")
  endif()
endif()

set(HOMM3_RETAIL_DIR "${CMAKE_BINARY_DIR}/retail" CACHE PATH
    "Where tools/retail_inputs.py writes the resource stamps")
include(cmake/homm3.cmake)
# Shared headers and libraries must use the same setting as the game.
add_compile_definitions(HOMM3_FIX_BUGS=$<BOOL:${HOMM3_FIX_BUGS}>)
add_subdirectory(src)
if(HOMM3_CXX17)
  # Compile the interface checks without linking test objects into a program.
  add_library(EngineTypeChecks OBJECT
    tests/engine_types.cpp tests/record_layouts.cpp)
  homm3_cpp(EngineTypeChecks)
  target_compile_options(EngineTypeChecks PRIVATE /Gr)

  add_library(EditorTypeChecks OBJECT tests/editor_types.cpp)
  homm3_cpp(EditorTypeChecks)
  target_compile_options(EditorTypeChecks PRIVATE /GR)
  add_dependencies(MapEditor EngineTypeChecks EditorTypeChecks)
endif()

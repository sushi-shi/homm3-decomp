# Heroes of Might and Magic III Complete 4.0: the game (HEROES3.EXE), the map
# editor (h3maped.exe) and the campaign editor (h3ccmped.exe), built with
# Visual C++ 6.0 SP3 as retail was. README.md, "Building", has the details.
#
# Linux (Wine; cmake/vc6-wine.cmake is selected on a non-Windows host):
#   cmake -G Ninja -S . -B build/cmake -DHOMM3_MSVC_DIR=/path/to/VC98
#   cmake --build build/cmake --target Heroes3
# Windows (from a Visual C++ 6.0 command prompt, VCVARS32.BAT):
#   cmake -G Ninja -S . -B build\cmake
#   cmake --build build\cmake --target Heroes3
#
# The targets are Heroes3, MapEditor and CampaignEditor; without --target
# all three are built. Each program's icons, cursors and bitmaps are
# placeholders unless its executable is given: HOMM3_GAME_EXE,
# HOMM3_H3MAPED_EXE and HOMM3_H3CCMPED_EXE, each on its own.
#
# Each unit compiles with its own recovered profile (src/*/CMakeLists.txt,
# generated from the same data as the .dsp files beside them) and each
# program links with its recovered library line.

cmake_minimum_required(VERSION 3.20)

option(HOMM3_REPRODUCIBLE "Use original game paths, build times and runtime under Wine" OFF)
if(HOMM3_REPRODUCIBLE AND CMAKE_HOST_WIN32)
  message(FATAL_ERROR "HOMM3_REPRODUCIBLE requires the Wine toolchain on Linux.")
endif()

if(NOT CMAKE_TOOLCHAIN_FILE AND NOT CMAKE_HOST_WIN32)
  set(CMAKE_TOOLCHAIN_FILE "${CMAKE_CURRENT_LIST_DIR}/cmake/vc6-wine.cmake")
endif()
set(CMAKE_USER_MAKE_RULES_OVERRIDE "${CMAKE_CURRENT_LIST_DIR}/cmake/vc6-rules.cmake")

project(Heroes3 LANGUAGES C CXX RC)

if(NOT MSVC_VERSION EQUAL 1200)
  message(WARNING "The sources are Visual C++ 6.0 code and the compiler profiles "
                  "are Visual C++ 6.0 SP3's; this compiler is ${CMAKE_CXX_COMPILER_ID} "
                  "${CMAKE_CXX_COMPILER_VERSION}.")
endif()

find_package(Python3 REQUIRED COMPONENTS Interpreter)

set(HOMM3_RETAIL_DIR "${CMAKE_BINARY_DIR}/retail" CACHE PATH
    "Where tools/retail_inputs.py writes the import libraries and stamps")
option(HOMM3_CHECK_EXECUTABLES
       "Require the pinned GOG Complete 4.0 executables (size and SHA-256)" ON)
option(HOMM3_CHECK_GAME_DISC "Keep the original game's check for its CD" OFF)
option(HOMM3_LINK_MAP "Write a .map file beside each program" OFF)

if(HOMM3_REPRODUCIBLE)
  if(NOT HOMM3_WINE_INIT)
    message(FATAL_ERROR "Use the bundled VC6 Wine toolchain for a reproducible build.")
  endif()
  # Wine needs the current clock at startup, even when the tools inside
  # it run at fixed times. A previous server may have exited since configure.
  add_custom_target(prepare_wine COMMAND ${HOMM3_WINE_INIT}
                    WORKING_DIRECTORY "${CMAKE_BINARY_DIR}" VERBATIM)
endif()

include(cmake/homm3.cmake)
add_subdirectory(src)

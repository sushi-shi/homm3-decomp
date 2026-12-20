# CMake toolchain file: Visual C++ 6.0 SP3 under Wine, for building on Linux
# (the top-level CMakeLists.txt selects it on a non-Windows host).
#
#   HOMM3_MSVC_DIR       the VC98 directory of Visual C++ 6.0 SP3 (bin/,
#                        include/, lib/, mfc/include, mfc/lib); default
#                        $HOMM3_MSVC_DIR or $MSVC_DIR
#   HOMM3_MSVC_OVERLAYS  ;-separated directories, each with include/ and
#                        lib/, searched ahead of the toolchain's MFC (the
#                        MFC 4.2 SP3 update of an RTM installation, a
#                        DirectX SDK); default $HOMM3_MSVC_OVERLAYS
#
# The compiler, linker, librarian and resource compiler are shims in the
# build directory that run cmake/vc6-wine.py, which rewrites Linux paths to
# Wine's Z: drive and sets INCLUDE and LIB as VCVARS32.BAT would: the
# toolchain's include/, then the overlays and mfc/include; the overlays'
# lib/, then lib/ and mfc/lib. Needs wine and python3 on PATH; WINEPREFIX
# selects the prefix for ordinary builds. A reproducible build gets
# a private prefix inside the build directory.

set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR x86)

# try_compile projects read this file again: hand them the shim directory.
list(APPEND CMAKE_TRY_COMPILE_PLATFORM_VARIABLES HOMM3_VC6WINE_SHIMS)

if(NOT HOMM3_VC6WINE_SHIMS)
  if(NOT DEFINED HOMM3_MSVC_DIR)
    if(DEFINED ENV{HOMM3_MSVC_DIR})
      set(_homm3_msvc "$ENV{HOMM3_MSVC_DIR}")
    else()
      set(_homm3_msvc "$ENV{MSVC_DIR}")
    endif()
    set(HOMM3_MSVC_DIR "${_homm3_msvc}" CACHE PATH
        "VC98 directory of Visual C++ 6.0 SP3 (bin, include, lib, mfc)")
  endif()
  if(NOT DEFINED HOMM3_MSVC_OVERLAYS)
    set(HOMM3_MSVC_OVERLAYS "$ENV{HOMM3_MSVC_OVERLAYS}" CACHE STRING
        "Directories with include/ and lib/ searched ahead of the toolchain's MFC")
  endif()
  if(NOT EXISTS "${HOMM3_MSVC_DIR}/bin")
    message(FATAL_ERROR "HOMM3_MSVC_DIR (${HOMM3_MSVC_DIR}) is not a VC98 directory "
                        "with bin/: pass -DHOMM3_MSVC_DIR=/path/to/VC98")
  endif()
  find_program(HOMM3_WINE wine REQUIRED)
  find_program(HOMM3_PYTHON NAMES python3 python REQUIRED)

  set(_homm3_include "${HOMM3_MSVC_DIR}/include")
  set(_homm3_lib "")
  foreach(_homm3_overlay IN LISTS HOMM3_MSVC_OVERLAYS)
    list(APPEND _homm3_include "${_homm3_overlay}/include")
    list(APPEND _homm3_lib "${_homm3_overlay}/lib")
  endforeach()
  list(APPEND _homm3_include "${HOMM3_MSVC_DIR}/mfc/include")
  list(APPEND _homm3_lib "${HOMM3_MSVC_DIR}/lib" "${HOMM3_MSVC_DIR}/mfc/lib")

  set(HOMM3_VC6WINE_SHIMS "${CMAKE_BINARY_DIR}/vc6-wine")
  # These values are written literally into the shell scripts below.
  function(_homm3_shell_value output value)
    string(REPLACE "'" "'\\''" value "${value}")
    set("${output}" "'${value}'" PARENT_SCOPE)
  endfunction()
  _homm3_shell_value(_msvc "${HOMM3_MSVC_DIR}")
  _homm3_shell_value(_inc "${_homm3_include}")
  _homm3_shell_value(_lib "${_homm3_lib}")
  _homm3_shell_value(_python "${HOMM3_PYTHON}")
  _homm3_shell_value(_driver "${CMAKE_CURRENT_LIST_DIR}/vc6-wine.py")
  set(_homm3_environment "")
  if(HOMM3_REPRODUCIBLE)
    set(HOMM3_MSVCRT "$ENV{HOMM3_MSVCRT}" CACHE FILEPATH "VC6 SP3 MSVCRT.DLL")
    set(HOMM3_FAKETIME_LIB "$ENV{HOMM3_FAKETIME_LIB}" CACHE FILEPATH "libfaketime.so.1")
    foreach(input HOMM3_MSVCRT HOMM3_FAKETIME_LIB)
      if(NOT EXISTS "${${input}}")
        message(FATAL_ERROR "Set ${input} for a reproducible build.")
      endif()
    endforeach()
    file(SHA256 "${HOMM3_MSVCRT}" _homm3_runtime)
    if(NOT _homm3_runtime STREQUAL "2d5670881a6d13a100e37da297f6eeb876f68b63073a28eb5d650625c60f9bf7")
      message(FATAL_ERROR "Expected the VC6 SP3 MSVCRT.DLL, version 6.00.8397.")
    endif()
    file(MAKE_DIRECTORY "${HOMM3_VC6WINE_SHIMS}")
    set(_homm3_prefix "${HOMM3_VC6WINE_SHIMS}/prefix")
    set(HOMM3_WINE_INIT "${CMAKE_COMMAND}" -E env "WINEPREFIX=${_homm3_prefix}"
        "TZ=UTC" "WINEDEBUG=-all" "WINEDLLOVERRIDES=mscoree,mshtml="
        "${HOMM3_PYTHON}" "${CMAKE_CURRENT_LIST_DIR}/vc6-wine.py" init "${HOMM3_MSVCRT}")
    execute_process(COMMAND ${HOMM3_WINE_INIT}
                    WORKING_DIRECTORY "${CMAKE_BINARY_DIR}" COMMAND_ERROR_IS_FATAL ANY)
    _homm3_shell_value(_prefix "${_homm3_prefix}")
    _homm3_shell_value(_clock "${HOMM3_FAKETIME_LIB}")
    set(_homm3_environment "export TZ=UTC WINEPREFIX=${_prefix} VC6WINE_FAKETIME=${_clock}")
  endif()
  foreach(_homm3_tool cl link lib rc)
    file(WRITE "${HOMM3_VC6WINE_SHIMS}/${_homm3_tool}"
"#!/bin/sh
# Written by cmake/vc6-wine.cmake for Visual C++ 6.0 under Wine.
[ -n \"\${VC6WINE_MSVC_DIR:-}\" ] || VC6WINE_MSVC_DIR=${_msvc}
[ -n \"\${VC6WINE_INCLUDE:-}\" ] || VC6WINE_INCLUDE=${_inc}
[ -n \"\${VC6WINE_LIB:-}\" ] || VC6WINE_LIB=${_lib}
export VC6WINE_MSVC_DIR VC6WINE_INCLUDE VC6WINE_LIB
${_homm3_environment}
exec ${_python} -B ${_driver} ${_homm3_tool} \"\$@\"
")
    file(CHMOD "${HOMM3_VC6WINE_SHIMS}/${_homm3_tool}"
         PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE GROUP_READ GROUP_EXECUTE
                     WORLD_READ WORLD_EXECUTE)
  endforeach()
endif()

set(CMAKE_C_COMPILER "${HOMM3_VC6WINE_SHIMS}/cl")
set(CMAKE_CXX_COMPILER "${HOMM3_VC6WINE_SHIMS}/cl")
set(CMAKE_RC_COMPILER "${HOMM3_VC6WINE_SHIMS}/rc")
set(CMAKE_LINKER "${HOMM3_VC6WINE_SHIMS}/link" CACHE FILEPATH "" FORCE)
set(CMAKE_AR "${HOMM3_VC6WINE_SHIMS}/lib" CACHE FILEPATH "" FORCE)
set(CMAKE_MT "" CACHE FILEPATH "" FORCE)

set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)

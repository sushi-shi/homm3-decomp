cmake_minimum_required(VERSION 3.20)
project(EraLuau LANGUAGES C CXX)

set(LUAU_SOURCE "" CACHE PATH "Luau 0.751 source checkout")
if(NOT EXISTS "${LUAU_SOURCE}/VM/include/lua.h")
  message(FATAL_ERROR "Pass -DLUAU_SOURCE=/path/to/luau (release 0.751)")
endif()
if(WIN32 AND NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
  message(FATAL_ERROR "The VC6 host requires a 32-bit DLL")
endif()
find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(LUAU_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(LUAU_BUILD_CLI OFF CACHE BOOL "" FORCE)
if(NOT WIN32)
  set(CMAKE_POSITION_INDEPENDENT_CODE ON)
endif()
add_subdirectory("${LUAU_SOURCE}" luau EXCLUDE_FROM_ALL)

# Luau allocates at least one page per occupied size class in *each*
# isolated VM. The default 16/32 KiB pages exhaust the pack budget with
# hundreds of tiny scripts. Use 2/4 KiB pages (at least three blocks of
# the largest class fit either page). Leave the source checkout pristine.
set(allocator "${LUAU_SOURCE}/VM/src/lmem.cpp")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${allocator}")
file(READ "${allocator}" allocator_source)
foreach(pair IN ITEMS "Small;16;2" "Large;32;4")
  list(GET pair 0 kind)
  list(GET pair 1 from)
  list(GET pair 2 to)
  set(before "k${kind}PageSize = ${from} * 1024 - kExternalAllocatorMetaDataReduction")
  set(after "k${kind}PageSize = ${to} * 1024 - kExternalAllocatorMetaDataReduction")
  string(REPLACE "${before}" "${after}" tuned "${allocator_source}")
  if(tuned STREQUAL allocator_source)
    message(FATAL_ERROR "Unfamiliar Luau allocator. Use the pinned Luau 0.751 release.")
  endif()
  set(allocator_source "${tuned}")
endforeach()
set(era_allocator "${CMAKE_CURRENT_BINARY_DIR}/lmem.cpp")
file(CONFIGURE OUTPUT "${era_allocator}" CONTENT "${allocator_source}" @ONLY)
get_target_property(vm_sources Luau.VM SOURCES)
list(FILTER vm_sources EXCLUDE REGEX "(^|/)lmem[.]cpp$")
set_property(TARGET Luau.VM PROPERTY SOURCES ${vm_sources} "${era_allocator}")
set_source_files_properties("${era_allocator}" TARGET_DIRECTORY Luau.VM PROPERTIES
  INCLUDE_DIRECTORIES "${LUAU_SOURCE}/VM/src")

set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
  "${CMAKE_CURRENT_SOURCE_DIR}/schema.py" "${CMAKE_CURRENT_SOURCE_DIR}/events.py"
  "${CMAKE_CURRENT_SOURCE_DIR}/world.py" "${CMAKE_CURRENT_SOURCE_DIR}/bridge.h"
  "${CMAKE_CURRENT_SOURCE_DIR}/rule_api.h" "${CMAKE_CURRENT_SOURCE_DIR}/domains.py"
  "${CMAKE_CURRENT_SOURCE_DIR}/../include/Game/armygrp.h"
  "${CMAKE_CURRENT_SOURCE_DIR}/rules/api/game.luau")
execute_process(COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/schema.py"
                "${CMAKE_CURRENT_BINARY_DIR}/generated" COMMAND_ERROR_IS_FATAL ANY)

add_library(EraLuau SHARED runtime/session.cpp runtime/data.cpp
  runtime/link.cpp runtime/luau.cpp runtime/resolve.cpp runtime/events.cpp runtime/world.cpp)
include(native/sources.cmake)
if(WIN32)
  set_target_properties(EraLuau PROPERTIES PREFIX "")
  if(MINGW)
    target_link_options(EraLuau PRIVATE -static -s)
  endif()
endif()
target_link_libraries(EraLuau PRIVATE Luau.Compiler Luau.Ast Luau.VM)
target_include_directories(EraLuau PUBLIC "${CMAKE_CURRENT_BINARY_DIR}/generated")
target_compile_features(EraLuau PRIVATE cxx_std_17)

add_executable(EraLink runtime/linker_main.cpp)
target_link_libraries(EraLink PRIVATE EraLuau)
target_compile_features(EraLink PRIVATE cxx_std_17)
if(MINGW)
  target_link_options(EraLink PRIVATE -static)
endif()

add_executable(EraIntegration EXCLUDE_FROM_ALL tests/roster/integration.cpp)
target_link_libraries(EraIntegration PRIVATE EraLuau)
target_compile_features(EraIntegration PRIVATE cxx_std_17)
if(MINGW)
  target_link_options(EraIntegration PRIVATE -static)
endif()

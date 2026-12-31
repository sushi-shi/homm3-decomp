cmake_minimum_required(VERSION 3.20)
# The runtime of the ERA and WoG rules, which the game links (README.md), and
# EraLink, which checks a pack for pack.py. The folder is a project of its own
# too, for the tools alone:
#
#   cmake -S era -B build/runtime -G Ninja -DHOMM3_LUAU=... && cmake --build build/runtime
project(EraRules LANGUAGES C CXX)

set(HOMM3_LUAU "$ENV{HOMM3_LUAU}" CACHE PATH "Source folder of Luau 0.751")
if(NOT EXISTS "${HOMM3_LUAU}/VM/include/lua.h")
  message(FATAL_ERROR "HOMM3_LUAU names no source folder of Luau 0.751: \"${HOMM3_LUAU}\"")
endif()
find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(LUAU_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(LUAU_BUILD_CLI OFF CACHE BOOL "" FORCE)
add_compile_options("$<$<COMPILE_LANGUAGE:CXX>:${HOMM3_PLATFORM_LUAU}>")
add_subdirectory("${HOMM3_LUAU}" luau EXCLUDE_FROM_ALL)

# Luau allocates at least one page per occupied size class in *each*
# isolated VM. The default 16/32 KiB pages exhaust the pack budget with
# hundreds of tiny scripts. Use 2/4 KiB pages (at least three blocks of
# the largest class fit either page). Leave the source checkout pristine.
set(allocator "${HOMM3_LUAU}/VM/src/lmem.cpp")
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
  INCLUDE_DIRECTORIES "${HOMM3_LUAU}/VM/src")

# The records and names that the game and the rules share.
set(era_generated "${CMAKE_CURRENT_BINARY_DIR}/generated")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
  "${CMAKE_CURRENT_SOURCE_DIR}/schema.py" "${CMAKE_CURRENT_SOURCE_DIR}/events.py"
  "${CMAKE_CURRENT_SOURCE_DIR}/world.py" "${CMAKE_CURRENT_SOURCE_DIR}/bridge.h"
  "${CMAKE_CURRENT_SOURCE_DIR}/rule_api.h" "${CMAKE_CURRENT_SOURCE_DIR}/domains.py"
  "${CMAKE_CURRENT_SOURCE_DIR}/rules/api/game.luau")
execute_process(COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/schema.py"
                "${era_generated}" COMMAND_ERROR_IS_FATAL ANY)

add_library(EraRules STATIC
  native/book.cpp
  native/definitions.cpp
  native/development.cpp
  native/messages.cpp
  runtime/data.cpp
  runtime/events.cpp
  runtime/link.cpp
  runtime/luau.cpp
  runtime/resolve.cpp
  runtime/session.cpp
  runtime/world.cpp)
target_link_libraries(EraRules PRIVATE Luau.Compiler Luau.Ast Luau.VM)
# Luau's own headers keep their warnings to themselves.
foreach(library Luau.Compiler Luau.Ast Luau.VM Luau.Common Luau.Bytecode)
  target_include_directories(EraRules SYSTEM PRIVATE
    "$<TARGET_PROPERTY:${library},INTERFACE_INCLUDE_DIRECTORIES>")
endforeach()
target_include_directories(EraRules PUBLIC "${era_generated}" "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_features(EraRules PRIVATE cxx_std_17)
# char is signed as in the game's code.
target_compile_options(EraRules PRIVATE -fsigned-char -Wall -Wextra)
if(HOMM3_WARNINGS_AS_ERRORS)
  target_compile_options(EraRules PRIVATE -Werror)
endif()

# A tool for the computer that builds.
if(NOT CMAKE_CROSSCOMPILING)
  add_executable(EraLink runtime/linker_main.cpp)
  target_link_libraries(EraLink PRIVATE EraRules)
  target_compile_features(EraLink PRIVATE cxx_std_17)
endif()

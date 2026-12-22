# The POSIX build: zlib, the resource manager and the platform layer
# with the host's GCC or Clang and its C++ standard library, and the
# tests in tests/posix. docs/porting.md describes the layering.
include(CTest)

if(HOMM3_CXX17)
  message(FATAL_ERROR "HOMM3_CXX17 selects the Win32 clang-cl build. Use a separate build directory.")
endif()
if(NOT CMAKE_C_COMPILER_ID MATCHES "GNU|Clang" OR NOT CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  message(FATAL_ERROR "The POSIX build needs GCC or Clang, not ${CMAKE_CXX_COMPILER_ID}.")
endif()

if(NOT CMAKE_CONFIGURATION_TYPES AND NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE RelWithDebInfo CACHE STRING "Build configuration" FORCE)
endif()
# HOMM3_ASSERTIONS decides NDEBUG, as it does for the Win32 builds.
foreach(language C CXX)
  foreach(configuration RELEASE RELWITHDEBINFO MINSIZEREL)
    string(REPLACE "-DNDEBUG" "" CMAKE_${language}_FLAGS_${configuration}
           "${CMAKE_${language}_FLAGS_${configuration}}")
  endforeach()
endforeach()
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# The game's records, pointers and packed layouts are those of 32-bit
# x86, so the build is 32-bit. On a 64-bit host that takes -m32 and a
# multilib toolchain; say so here rather than at the first source file.
if(NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
  add_compile_options(-m32)
  add_link_options(-m32)

  include(CMakePushCheckState)
  include(CheckCXXSourceCompiles)
  cmake_push_check_state(RESET)
  set(CMAKE_REQUIRED_FLAGS -m32)
  check_cxx_source_compiles([[
    #include <string>
    static_assert(sizeof(void*) == 4, "a 32-bit target");
    int main() { return static_cast<int>(std::string("x").size()) - 1; }
  ]] HOMM3_HAVE_32BIT_TOOLCHAIN)
  cmake_pop_check_state()
  if(NOT HOMM3_HAVE_32BIT_TOOLCHAIN)
    message(FATAL_ERROR
      "This build is 32-bit and ${CMAKE_CXX_COMPILER_ID} cannot link a 32-bit C++ program here.\n"
      "Install the multilib toolchain (gcc-multilib and g++-multilib on Debian and Ubuntu, "
      "glibc-devel.i686 and libstdc++-devel.i686 on Fedora), or use `nix develop .#linux`.")
  endif()
endif()

# Shared headers and libraries use the same setting as the Win32 builds.
add_compile_definitions(HOMM3_FIX_BUGS=$<BOOL:${HOMM3_FIX_BUGS}>)

set(HOMM3_DATA "$ENV{HOMM3_DATA}" CACHE PATH
    "Installed Heroes III Complete, or its Data folder, for the resource tests; empty skips them")

# Shared game sources compiled for the host. The Win32 shim goes first
# on the include path so that <windows.h> finds it, and msvcrt.h stands
# in for the Microsoft runtime names. The code generation options keep
# what the game assumes of VC6 for x86: char is signed, signed overflow
# wraps and any pointer may alias any object.
function(homm3_posix_cpp target)
  set(vendor "${PROJECT_SOURCE_DIR}/vendor")
  target_include_directories(${target} PRIVATE
    "${PROJECT_SOURCE_DIR}/include/Platform/Win32Shim"
    "${PROJECT_SOURCE_DIR}/include/Game"
    "${PROJECT_SOURCE_DIR}/include/ResourceManager"
    "${PROJECT_SOURCE_DIR}/include/Editor"
    "${PROJECT_SOURCE_DIR}/include"
    "${vendor}/victor-4.11"
    "${vendor}/zlib-1.1.3")
  target_compile_options(${target} PRIVATE
    "SHELL:-include \"${PROJECT_SOURCE_DIR}/include/Platform/Win32Shim/msvcrt.h\""
    -fsigned-char -fwrapv -fno-strict-aliasing
    # std::auto_ptr, which C++17 removed and libstdc++ still offers,
    # reads whose byte count the game does not check, and int limits
    # that the game divides by as float, rounding as VC6 does.
    -Wno-deprecated-declarations -Wno-unused-result
    $<$<CXX_COMPILER_ID:Clang>:-Wno-implicit-const-int-float-conversion>)
  if(NOT HOMM3_ASSERTIONS)
    target_compile_definitions(${target} PRIVATE NDEBUG)
  endif()
  if(HOMM3_WARNINGS_AS_ERRORS)
    target_compile_options(${target} PRIVATE -Werror)
  endif()
  target_link_libraries(${target} PRIVATE Platform Win32Shim)
endfunction()

# Code written for the port: the platform layer and the tests.
function(homm3_posix_port target)
  target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic -Wshadow)
  if(HOMM3_WARNINGS_AS_ERRORS)
    target_compile_options(${target} PRIVATE -Werror)
  endif()
endfunction()

add_subdirectory(src/Platform Platform)
add_subdirectory(vendor/zlib-1.1.3 zlib)
add_subdirectory(src/ResourceManager ResourceManager)
add_subdirectory(tests/posix tests)

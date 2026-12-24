# The POSIX build: zlib, the resource manager and the platform layer
# with the host's GCC or Clang and its C++ standard library, and the
# tests in tests/posix. docs/porting.md describes the layering. With
# Emscripten's toolchain it is the browser build: the same sources for
# wasm32, which is a 32-bit little-endian target too.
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

# The program has the pointer size of the compiler's target. The 32-bit
# build is the reference: its records are those of the original. On a
# 64-bit host HOMM3_32BIT=ON takes -m32 and a multilib toolchain; say so
# here rather than at the first source file.
option(HOMM3_32BIT "Build a 32-bit program with a 64-bit compiler" OFF)
if(HOMM3_32BIT AND NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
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
# These builds always draw correctly, and can check their redraws.
add_compile_definitions(HOMM3_FIX_DRAWING=1 HOMM3_REDRAW_CHECKS=1)

set(HOMM3_DATA "$ENV{HOMM3_DATA}" CACHE PATH
    "Installed Heroes III Complete, or its Data folder, for the resource tests; empty skips them")

# The browser build catches C++ exceptions through JavaScript, the kind
# of exception handling that Asyncify can unwind through (docs/porting.md).
set(HOMM3_WEB_CXX "")
if(EMSCRIPTEN)
  set(HOMM3_WEB_CXX $<$<COMPILE_LANGUAGE:CXX>:-fexceptions>)
endif()

# The game's floating point on x86 hosts; see homm3_posix_cpp.
set(HOMM3_X86_FLOAT "")
# A Mac program for both kinds of processor takes no options for one, and
# 64-bit x86 computes with SSE2 anyway.
if(CMAKE_SYSTEM_PROCESSOR MATCHES "^(i.86|x86_64|AMD64)$" AND NOT APPLE)
  set(HOMM3_X86_FLOAT -msse2 -mfpmath=sse)
endif()

# Shared game sources compiled for the host. The Win32 shim goes first
# on the include path so that <dplay.h> finds it, and msvcrt.h stands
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
    # Bit-fields are laid out as Visual C++ lays them out: a field that
    # does not fit in the rest of its declared type starts a new unit, even
    # in a packed record. The game's records are written to saved games and
    # read from maps with sizeof, so type_point must keep its four bytes.
    $<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-mms-bitfields>
    # The game was built without checks for buffer overflows. Distribution
    # compilers add them, and they would stop the program where the game
    # writes past a buffer into the next field, as its readers sometimes do.
    -U_FORTIFY_SOURCE -D_FORTIFY_SOURCE=0 -fno-stack-protector
    # VC6 computes on the x87 at the 53-bit precision Windows sets, and /Op
    # rounds each value to its declared type when it is stored. SSE2 gives
    # the same double arithmetic, and evaluating float expressions as
    # double rounds them where VC6 does (docs/porting.md).
    ${HOMM3_X86_FLOAT}
    $<$<CXX_COMPILER_ID:Clang,AppleClang>:-ffp-eval-method=double> -ffp-contract=off
    # std::auto_ptr and <strstream>, which C++17 deprecates and the
    # libraries still offer, reads whose byte count the game does not
    # check, and int limits that the game divides by as float, rounding
    # as VC6 does. Microsoft's extensions give the i64 literal suffix.
    -Wno-deprecated -Wno-deprecated-declarations -Wno-unused-result
    $<$<CXX_COMPILER_ID:Clang,AppleClang>:-fms-extensions -Wno-implicit-const-int-float-conversion>
    ${HOMM3_WEB_CXX})
  if(EMSCRIPTEN OR APPLE)
    # libc++ removes std::auto_ptr, bind2nd and binary_function from C++17
    # unless asked to keep them.
    target_compile_definitions(${target} PRIVATE _LIBCPP_ENABLE_CXX17_REMOVED_AUTO_PTR
      _LIBCPP_ENABLE_CXX17_REMOVED_BINDERS _LIBCPP_ENABLE_CXX17_REMOVED_UNARY_BINARY_FUNCTION)
  endif()
  if(NOT HOMM3_ASSERTIONS)
    target_compile_definitions(${target} PRIVATE NDEBUG)
  endif()
  # The game's zlib 1.1.3 stays inside the
  # program. Exported, its inflate and deflate would take the place of
  # the system's zlib in the shared libraries that use it: FFmpeg, and the
  # PNG reader of the GTK decorations SDL loads on some Wayland desktops,
  # which then stopped the program.
  # A page has no shared libraries, and on a Mac each library keeps to the
  # one it was linked with.
  if(NOT EMSCRIPTEN AND NOT APPLE)
    target_link_options(${target} PRIVATE "LINKER:--exclude-libs,zlib.a")
  endif()
  if(HOMM3_WARNINGS_AS_ERRORS)
    target_compile_options(${target} PRIVATE -Werror)
  endif()
  target_link_libraries(${target} PRIVATE Platform Win32Shim)
endfunction()

# Code written for the port: the platform layer and the tests.
function(homm3_posix_port target)
  # char is signed as in the game's code; ARM hosts other than Apple's
  # would make it unsigned.
  target_compile_options(${target} PRIVATE -fsigned-char -Wall -Wextra -Wpedantic -Wshadow ${HOMM3_WEB_CXX})
  if(HOMM3_WARNINGS_AS_ERRORS)
    target_compile_options(${target} PRIVATE -Werror)
  endif()
endfunction()

add_subdirectory(src/Platform Platform)
add_subdirectory(vendor/zlib-1.1.3 zlib)
add_subdirectory(src/ResourceManager ResourceManager)
add_subdirectory(src/Game Game)
add_subdirectory(tests/posix tests)

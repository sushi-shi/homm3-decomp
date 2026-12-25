# The Nintendo Switch homebrew build (docs/switch.md): devkitPro's platform
# files, headers and libraries, with Clang as the compiler. GCC has no
# Visual C++ bit-field layout (-mms-bitfields) for AArch64, on which the
# game's saved games and maps depend. devkitA64's GCC still links, with
# libnx's start-up files and linker script.
include("$ENV{DEVKITPRO}/cmake/Switch.cmake")

set(HOMM3_DEVKITA64 "$ENV{DEVKITPRO}/devkitA64")
file(GLOB HOMM3_LIBSTDCXX "${HOMM3_DEVKITA64}/aarch64-none-elf/include/c++/*")
set(CMAKE_C_COMPILER clang-19)
set(CMAKE_CXX_COMPILER clang++-19)
set(CMAKE_C_COMPILER_TARGET aarch64-none-elf)
set(CMAKE_CXX_COMPILER_TARGET aarch64-none-elf)

# After devkitPro's own flags, which name options of GCC's: libnx keeps the
# thread pointer in its own place (-mtp=soft), which Clang does not know,
# so thread_local variables go through libgcc's emulation.
set(CMAKE_USER_MAKE_RULES_OVERRIDE "${CMAKE_CURRENT_LIST_DIR}/switch-rules.cmake")

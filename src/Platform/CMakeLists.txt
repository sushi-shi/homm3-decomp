# The platform layer of the POSIX build: the interfaces of include/Platform,
# the host services behind them (src/Platform/*.h) and their SDL3 and
# POSIX backends.
find_package(SDL3 REQUIRED CONFIG COMPONENTS SDL3-shared)
find_package(Threads REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(FFMPEG REQUIRED IMPORTED_TARGET libavformat libavcodec libswresample libavutil)

add_library(Platform STATIC
  Random.cpp
  Host.cpp
  InputReplay.cpp
  Ffmpeg/Movie.cpp
  Ffmpeg/Sound.cpp
  Posix/File.cpp
  Sdl3/Audio.cpp
  Sdl3/Window.cpp)
target_include_directories(Platform PUBLIC "${PROJECT_SOURCE_DIR}/include"
  PRIVATE "${PROJECT_SOURCE_DIR}/vendor/zlib-1.1.3")
target_link_libraries(Platform PUBLIC SDL3::SDL3 PkgConfig::FFMPEG Threads::Threads zlib)
homm3_posix_port(Platform)

# Temporary: the Win32, DirectX, Miles, RAD and Microsoft runtime names
# that shared sources still use, over the platform layer. Each goes when
# its callers move to an interface (docs/porting.md).
add_library(Win32Shim STATIC
  Win32Shim/advapi32.cpp
  Win32Shim/ddraw.cpp
  Win32Shim/dplay.cpp
  Win32Shim/io.cpp
  Win32Shim/kernel32.cpp
  Win32Shim/miles.cpp
  Win32Shim/msvcrt.cpp
  Win32Shim/rad.cpp
  Win32Shim/user32.cpp
  Win32Shim/victor_pcx.cpp)
target_include_directories(Win32Shim PRIVATE
  "${PROJECT_SOURCE_DIR}/include/Platform/Win32Shim"
  "${PROJECT_SOURCE_DIR}/include/Game"
  "${PROJECT_SOURCE_DIR}/vendor/victor-4.11")
target_include_directories(Win32Shim PUBLIC "${PROJECT_SOURCE_DIR}/include")
target_link_libraries(Win32Shim PUBLIC Platform)
homm3_posix_port(Win32Shim)

# The program's entry: main starts the platform, then the game's WinMain.
add_library(PosixMain OBJECT Posix/Main.cpp)
target_include_directories(PosixMain PRIVATE "${PROJECT_SOURCE_DIR}/include/Platform/Win32Shim")
target_link_libraries(PosixMain PRIVATE Platform)
homm3_posix_port(PosixMain)

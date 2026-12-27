# The platform layer of the builds other than Windows: the interfaces of
# include/Platform, the host services behind them (*.h) and their SDL3 and
# POSIX backends. ../${HOMM3_PLATFORM} holds what Linux, the Mac and the
# browser do in ways of their own (System.h).
list(TRANSFORM HOMM3_PLATFORM_SOURCES PREPEND "${PROJECT_SOURCE_DIR}/src/Platform/")
add_library(Platform STATIC
  Absent.cpp
  Controls.cpp
  Focus.cpp
  Gamepad.cpp
  Random.cpp
  Host.cpp
  Notice.cpp
  Pcx.cpp
  InputReplay.cpp
  Session.cpp
  CodePage.cpp
  FileName.cpp
  Ffmpeg/Movie.cpp
  Ffmpeg/Sound.cpp
  Posix/File.cpp
  Posix/Folder.cpp
  Posix/OpenFile.cpp
  Sdl3/Audio.cpp
  Sdl3/Window.cpp
  Settings.cpp
  Sound.cpp
  Surface.cpp
  Thread.cpp
  Trace.cpp
  Video.cpp
  Window.cpp
  ${HOMM3_PLATFORM_SOURCES})
target_include_directories(Platform PUBLIC "${PROJECT_SOURCE_DIR}/include" include
  PRIVATE "${PROJECT_SOURCE_DIR}/vendor/zlib-1.1.3" "${PROJECT_SOURCE_DIR}/vendor/victor-4.11")
target_link_libraries(Platform PUBLIC ${HOMM3_PLATFORM_LIBRARIES} zlib)
homm3_posix_port(Platform)

# DirectPlay and Windows Sockets, which answer that there is no network,
# and the Microsoft runtime's names (docs/porting.md).
add_library(Win32Shim STATIC
  Win32Shim/dplay.cpp
  Win32Shim/msvcrt.cpp)
target_include_directories(Win32Shim PRIVATE
  "${PROJECT_SOURCE_DIR}/include/Platform/Win32Shim")
target_include_directories(Win32Shim PUBLIC "${PROJECT_SOURCE_DIR}/include")
target_link_libraries(Win32Shim PUBLIC Platform)
homm3_posix_port(Win32Shim)

# The program's entry: main starts the platform, then the game's AppMain.
add_library(PosixMain OBJECT Posix/Main.cpp)
target_link_libraries(PosixMain PRIVATE Platform)
homm3_posix_port(PosixMain)

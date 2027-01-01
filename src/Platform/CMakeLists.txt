# The game's platform layer: the interfaces of include/Platform, the host
# services behind them (*.h) and their SDL3 and POSIX backends.
# ../${HOMM3_PLATFORM} holds what Windows, Linux, the Mac and the browser do
# in ways of their own (System.h).
list(TRANSFORM HOMM3_PLATFORM_SOURCES PREPEND "${PROJECT_SOURCE_DIR}/src/Platform/")
add_library(Platform STATIC
  Random.cpp
  Host.cpp
  Notice.cpp
  Pcx.cpp
  InputReplay.cpp
  Menu.cpp
  Network.cpp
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
target_include_directories(Platform PUBLIC "${PROJECT_SOURCE_DIR}/include"
  PRIVATE "${PROJECT_SOURCE_DIR}/vendor/zlib-1.1.3")
target_link_libraries(Platform PUBLIC ${HOMM3_PLATFORM_LIBRARIES} zlib)
homm3_port_cpp(Platform)

set(HOMM3_TOMLPLUSPLUS "$ENV{HOMM3_TOMLPLUSPLUS}" CACHE PATH "Source folder of toml++ 3.4.0")
if(NOT EXISTS "${HOMM3_TOMLPLUSPLUS}/include/toml++/toml.hpp")
  message(FATAL_ERROR "Set HOMM3_TOMLPLUSPLUS to the toml++ source folder")
endif()
target_include_directories(Platform SYSTEM PRIVATE "${HOMM3_TOMLPLUSPLUS}/include")
configure_file("${HOMM3_TOMLPLUSPLUS}/LICENSE" "${HOMM3_LICENCES}/toml++.txt" COPYONLY NO_SOURCE_PERMISSIONS)

# The program's entry: main starts the platform, then the game's AppMain.
add_library(PosixMain OBJECT Posix/Main.cpp)
target_link_libraries(PosixMain PRIVATE Platform)
homm3_port_cpp(PosixMain)

# The same for an editor and its EditorMain.
add_library(PosixEditorMain OBJECT Posix/EditorMain.cpp)
target_link_libraries(PosixEditorMain PRIVATE Platform)
homm3_port_cpp(PosixEditorMain)

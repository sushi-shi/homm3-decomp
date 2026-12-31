# The game's platform layer: the interfaces of include/Platform, the host
# services behind them (*.h) and their SDL3 and POSIX backends.
# ../${HOMM3_PLATFORM} holds what Windows, Linux, the Mac and the browser do
# in ways of their own (System.h).
list(TRANSFORM HOMM3_PLATFORM_SOURCES PREPEND "${PROJECT_SOURCE_DIR}/src/Platform/")
add_library(Platform STATIC
  Battery.cpp
  Link.cpp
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
  Ffmpeg/Picture.cpp
  Ffmpeg/Sound.cpp
  Posix/File.cpp
  Posix/Folder.cpp
  Posix/OpenFile.cpp
  Sdl3/Audio.cpp
  Sdl3/Programs.cpp
  Sdl3/ProgramTexts.cpp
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

# The filters of the window that are not ours: 2xSaI (GPL) and AMD's
# FidelityFX Super Resolution 1.0 (MIT). Nothing of them is kept in this
# tree: flake.nix fetches them and makes 2xsai_glsl.inc and fsr1_glsl.inc,
# which Sdl3/ProgramTexts.cpp includes. Without them the window shows "BSA"
# and FSR with the filter Hermite.
set(HOMM3_SCALING_FILTERS "$ENV{HOMM3_SCALING_FILTERS}" CACHE PATH
    "Folder with 2xsai_glsl.inc and fsr1_glsl.inc; empty builds without 2xSaI and FSR")
if(HOMM3_SCALING_FILTERS)
  target_include_directories(Platform PRIVATE "${HOMM3_SCALING_FILTERS}")
  target_compile_definitions(Platform PRIVATE HOMM3_HAS_2XSAI_GLSL=1 HOMM3_HAS_FSR1=1)
endif()

# The program's entry: main starts the platform, then the game's AppMain.
add_library(PosixMain OBJECT Posix/Main.cpp)
target_link_libraries(PosixMain PRIVATE Platform)
homm3_port_cpp(PosixMain)

# The same for an editor and its EditorMain.
add_library(PosixEditorMain OBJECT Posix/EditorMain.cpp)
target_link_libraries(PosixEditorMain PRIVATE Platform)
homm3_port_cpp(PosixEditorMain)

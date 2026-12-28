# Linux: the system's SDL3 and FFmpeg.
find_package(SDL3 REQUIRED CONFIG COMPONENTS SDL3-shared)
find_package(Threads REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(FFMPEG REQUIRED IMPORTED_TARGET libavformat libavcodec libswresample libavutil)
set(HOMM3_PLATFORM_LIBRARIES SDL3::SDL3 PkgConfig::FFMPEG Threads::Threads)
include("${CMAKE_CURRENT_LIST_DIR}/../Desktop/Sources.cmake")
set(HOMM3_PLATFORM_SOURCES Linux/System.cpp ${HOMM3_DESKTOP_SOURCES})

# Options for the C++ of the whole build, and for the shared game sources.
set(HOMM3_PLATFORM_CXX "")
set(HOMM3_PLATFORM_GAME_CXX "")
if(CMAKE_SYSTEM_PROCESSOR MATCHES "^(i.86|x86_64|AMD64)$")
  set(HOMM3_PLATFORM_GAME_CXX -msse2 -mfpmath=sse)
endif()

# The game's zlib 1.1.3 stays inside the program. Exported, its inflate and
# deflate would take the place of the system's zlib in the shared libraries
# that use it: FFmpeg, and the PNG reader of the GTK decorations SDL loads on
# some Wayland desktops, which then stopped the program.
set(HOMM3_PLATFORM_GAME_LINK "LINKER:--exclude-libs,zlib.a")

# "Heroes III Map Editor" is heroes3-map-editor.
function(homm3_platform_program target name)
  string(TOLOWER "${name}" file)
  string(REPLACE " iii" "3" file "${file}")
  string(REPLACE " " "-" file "${file}")
  set_target_properties(${target} PROPERTIES OUTPUT_NAME "${file}")
endfunction()

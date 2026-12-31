# Windows: MinGW-w64 with Clang, from any system. SDL3 and FFmpeg are linked
# statically, so the program needs no file but the installed game's.
find_package(SDL3 REQUIRED CONFIG COMPONENTS SDL3-static)
find_package(Threads REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(FFMPEG REQUIRED libavformat libavcodec libswresample libavutil)
add_library(Ffmpeg INTERFACE)
target_include_directories(Ffmpeg SYSTEM INTERFACE ${FFMPEG_STATIC_INCLUDE_DIRS})
target_link_libraries(Ffmpeg INTERFACE ${FFMPEG_STATIC_LDFLAGS})
set(HOMM3_PLATFORM_LIBRARIES SDL3::SDL3-static Ffmpeg Threads::Threads)
set(HOMM3_PLATFORM_SOURCES
  Windows/Crash.cpp
  Windows/Posix.cpp
  Windows/System.cpp
  Desktop/Flow.cpp
  Desktop/InstalledGame.cpp
  Desktop/Writer.cpp)

# The few POSIX names that MinGW-w64 lacks (include/posix.h).
include_directories(BEFORE "${CMAKE_CURRENT_LIST_DIR}/include")
add_compile_definitions(_POSIX_THREAD_SAFE_FUNCTIONS=1)
set(HOMM3_PLATFORM_CXX "SHELL:-include \"${CMAKE_CURRENT_LIST_DIR}/include/posix.h\"")
# Luau has a gmtime_r and a localtime_r of its own.
set(HOMM3_PLATFORM_LUAU -U_POSIX_THREAD_SAFE_FUNCTIONS)
set(HOMM3_PLATFORM_GAME_CXX -msse2 -mfpmath=sse)
set(HOMM3_PLATFORM_GAME_LINK "")
add_link_options(-static)

# A program such as "Heroes III.exe", which opens no console. The manifest
# makes the names of files UTF-8.
enable_language(RC)
set(HOMM3_WINDOWS_FOLDER "${CMAKE_CURRENT_LIST_DIR}")
function(homm3_platform_program target name)
  set_target_properties(${target} PROPERTIES OUTPUT_NAME "${name}" WIN32_EXECUTABLE TRUE)
  target_sources(${target} PRIVATE "${HOMM3_WINDOWS_FOLDER}/program.rc")
endfunction()

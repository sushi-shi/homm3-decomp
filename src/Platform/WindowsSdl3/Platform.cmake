# Windows over SDL3 and FFmpeg, as Linux and the Mac have it, for 64-bit
# processors, with the MinGW-w64 toolchain (tools/windows/build.sh). The
# original's game over DirectDraw is ../Windows. Static SDL3 and FFmpeg go
# into the program, which stands alone.
set(HOMM3_LIBRARIES "" CACHE PATH "Folder with static SDL3 and FFmpeg (tools/windows/build.sh)")
find_package(Threads REQUIRED)
find_package(SDL3 REQUIRED CONFIG COMPONENTS SDL3-static
             PATHS "${HOMM3_LIBRARIES}" NO_DEFAULT_PATH)
add_library(Ffmpeg INTERFACE)
target_include_directories(Ffmpeg SYSTEM INTERFACE "${HOMM3_LIBRARIES}/include")
foreach(library avformat avcodec swresample avutil)
  target_link_libraries(Ffmpeg INTERFACE "${HOMM3_LIBRARIES}/lib/lib${library}.a")
endforeach()
target_link_libraries(Ffmpeg INTERFACE bcrypt)
set(HOMM3_PLATFORM_LIBRARIES SDL3::SDL3 Ffmpeg Threads::Threads dbghelp)
set(HOMM3_PLATFORM_SOURCES
  WindowsSdl3/Crash.cpp
  WindowsSdl3/Posix.cpp
  WindowsSdl3/System.cpp
  Desktop/Flow.cpp
  Desktop/InstalledGame.cpp
  Desktop/Writer.cpp)

# The few POSIX names that MinGW-w64 lacks (include/posix.h).
include_directories(BEFORE "${CMAKE_CURRENT_LIST_DIR}/include")
add_compile_definitions(_POSIX_THREAD_SAFE_FUNCTIONS=1 HOMM3_WINDOWS_SDL3=1)
set(HOMM3_PLATFORM_CXX "SHELL:-include \"${CMAKE_CURRENT_LIST_DIR}/include/posix.h\"")
set(HOMM3_PLATFORM_GAME_CXX -msse2 -mfpmath=sse)
set(HOMM3_PLATFORM_GAME_LINK "")
add_link_options(-static)

# "Heroes III.exe", which opens no console. The manifest makes the names of
# files UTF-8.
enable_language(RC)
set(HOMM3_WINDOWS_SDL3 "${CMAKE_CURRENT_LIST_DIR}")
function(homm3_platform_program target)
  set_target_properties(${target} PROPERTIES OUTPUT_NAME "Heroes III" WIN32_EXECUTABLE TRUE)
  target_sources(${target} PRIVATE "${HOMM3_WINDOWS_SDL3}/program.rc")
endfunction()

# The Nintendo Switch: devkitPro's static FFmpeg and SDL2
# (tools/switch/Dockerfile, cmake/switch.cmake).
find_package(PkgConfig REQUIRED)
pkg_check_modules(FFMPEG REQUIRED libavformat libavcodec libswresample libavutil)
add_library(Ffmpeg INTERFACE)
target_include_directories(Ffmpeg SYSTEM INTERFACE ${FFMPEG_STATIC_INCLUDE_DIRS})
target_link_libraries(Ffmpeg INTERFACE ${FFMPEG_STATIC_LDFLAGS})
# The console has a released SDL2 only. Sdl2/ answers SDL3's calls through it.
option(HOMM3_SDL2 "SDL3's calls through SDL2" ON)
if(HOMM3_SDL2)
  set(HOMM3_SDL2_DEVICE "${CMAKE_CURRENT_LIST_DIR}/Sdl2Device.cpp")
  include("${CMAKE_CURRENT_LIST_DIR}/../Sdl2/Sdl2.cmake")
else()
  find_package(SDL3 REQUIRED CONFIG COMPONENTS SDL3-static)
endif()
set(HOMM3_PLATFORM_LIBRARIES SDL3::SDL3 Ffmpeg)
set(HOMM3_PLATFORM_SOURCES
  Switch/Console.cpp
  Switch/Controls.cpp
  Switch/Profile.cpp
  Switch/System.cpp
  Hosted/Controls.cpp
  Desktop/Flow.cpp
  Desktop/ReadAhead.cpp
  Desktop/Writer.cpp)

set(HOMM3_PLATFORM_CXX -DHOMM3_THREAD_STACK=1048576)
set(HOMM3_PLATFORM_GAME_CXX "")
# console::beforeExit is called from there.
set(HOMM3_PLATFORM_GAME_LINK "LINKER:--wrap=exit")

# FFmpeg's zlib is in the same static program, so the game's has names of its
# own, for zlib itself and for everything that uses it.
target_compile_options(zlib PUBLIC "SHELL:-include \"${CMAKE_CURRENT_LIST_DIR}/ZlibNames.h\"")

add_compile_options("SHELL:-include \"${CMAKE_CURRENT_LIST_DIR}/NewlibNames.h\"")

# homm3.nro, which the homebrew menu starts, and what the menu shows for it.
# Empty means the default.
set(HOMM3_TITLE "" CACHE STRING "Switch: the title in the homebrew menu (default: Heroes III)")
set(HOMM3_ICON "" CACHE FILEPATH "Switch: the icon, a 256x256 baseline JPEG (default: libnx's)")

function(homm3_platform_program target)
  set(title "Heroes III")
  if(NOT HOMM3_TITLE STREQUAL "")
    set(title "${HOMM3_TITLE}")
  endif()
  set(icon "${NX_DEFAULT_ICON}")
  if(NOT HOMM3_ICON STREQUAL "")
    set(icon "${HOMM3_ICON}")
    if(NOT EXISTS "${icon}")
      message(FATAL_ERROR "HOMM3_ICON: no such file: ${icon}")
    endif()
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${icon}")
    # The start of a JPEG, and the frame header of a baseline one with
    # 8 bits, 256 rows, 256 columns and three components.
    file(READ "${icon}" bytes HEX)
    if(NOT bytes MATCHES "^ffd8ff.*ffc00011080100010003")
      message(FATAL_ERROR "HOMM3_ICON: not a 256x256 baseline colour JPEG: ${icon}")
    endif()
  endif()
  nx_generate_nacp(OUTPUT homm3.nacp NAME "${title}" AUTHOR "homm3-decomp" VERSION "0.1.0")
  nx_create_nro(${target} OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/homm3.nro"
    NACP homm3.nacp ICON "${icon}")
endfunction()

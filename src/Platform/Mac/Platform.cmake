# The Mac: static SDL3 and FFmpeg inside the application, which stands alone.
set(HOMM3_LIBRARIES "" CACHE PATH "Folder with static SDL3 and FFmpeg (tools/mac/build.sh)")
find_package(Threads REQUIRED)
find_package(SDL3 REQUIRED CONFIG COMPONENTS SDL3-static
             PATHS "${HOMM3_LIBRARIES}" NO_DEFAULT_PATH)
add_library(Ffmpeg INTERFACE)
target_include_directories(Ffmpeg SYSTEM INTERFACE "${HOMM3_LIBRARIES}/include")
foreach(library avformat avcodec swresample avutil)
  target_link_libraries(Ffmpeg INTERFACE "${HOMM3_LIBRARIES}/lib/lib${library}.a")
endforeach()
set(HOMM3_PLATFORM_LIBRARIES SDL3::SDL3 Ffmpeg Threads::Threads)
include("${CMAKE_CURRENT_LIST_DIR}/../Desktop/Sources.cmake")
set(HOMM3_PLATFORM_SOURCES Mac/System.cpp ${HOMM3_DESKTOP_SOURCES})

# A program for both kinds of processor takes no options for one, and 64-bit
# Intel processors compute with SSE2 anyway.
set(HOMM3_PLATFORM_CXX "")
set(HOMM3_PLATFORM_GAME_CXX "")
# Each library keeps to the zlib it was linked with.
set(HOMM3_PLATFORM_GAME_LINK "")

# zlib 1.1.3 takes every Mac for Mac OS 9. Its users lack the name Byte, and
# zutil.h does without fdopen unless a macro has that name.
target_compile_options(zlib
  PUBLIC "SHELL:-include \"${CMAKE_CURRENT_LIST_DIR}/zlib_byte.h\""
  PRIVATE "SHELL:-include stdio.h" -Dfdopen=fdopen)

# "Heroes III.app" and the like. A Mac runs only signed programs; "-" signs
# without a developer's name, which is enough where the program was built.
set(HOMM3_MAC_PROPERTIES "${CMAKE_CURRENT_LIST_DIR}/Info.plist.in")
function(homm3_platform_program target name)
  # io.github.sushi-shi.homm3 is the game and homm3.Map-Editor an editor.
  string(REPLACE "Heroes III" "io.github.sushi-shi.homm3" identifier "${name}")
  string(REPLACE "homm3 " "homm3." identifier "${identifier}")
  string(REPLACE " " "-" identifier "${identifier}")
  set_target_properties(${target} PROPERTIES
    MACOSX_BUNDLE TRUE OUTPUT_NAME "${name}"
    MACOSX_BUNDLE_BUNDLE_NAME "${name}"
    MACOSX_BUNDLE_GUI_IDENTIFIER "${identifier}"
    MACOSX_BUNDLE_INFO_PLIST "${HOMM3_MAC_PROPERTIES}")
  add_custom_command(TARGET ${target} POST_BUILD
    COMMAND codesign --force --sign - "$<TARGET_BUNDLE_DIR:${target}>" VERBATIM)
endfunction()

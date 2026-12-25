# SDL3::SDL3 as an adapter over SDL2 (docs/switch.md). The platform that
# includes this has found PkgConfig, and set HOMM3_SDL2_DEVICE to the file
# with its answers to Device.h.
pkg_check_modules(SDL2 REQUIRED sdl2)
# SDL2's headers are for Sdl.cpp alone; the rest sees SDL3's names.
add_library(Sdl3On2 STATIC "${CMAKE_CURRENT_LIST_DIR}/Sdl.cpp" "${HOMM3_SDL2_DEVICE}")
target_compile_definitions(Sdl3On2 PRIVATE HOMM3_SDL2_ITSELF)
target_include_directories(Sdl3On2 PUBLIC "${CMAKE_CURRENT_LIST_DIR}/include"
  PRIVATE "${PROJECT_SOURCE_DIR}/include")
target_include_directories(Sdl3On2 SYSTEM PRIVATE ${SDL2_INCLUDE_DIRS})
target_compile_options(Sdl3On2 PRIVATE -fsigned-char -Wall -Wextra -Wpedantic -Wshadow)
if(HOMM3_PLATFORM STREQUAL "Switch")
  target_link_libraries(Sdl3On2 PRIVATE ${SDL2_STATIC_LDFLAGS})
else()
  target_link_libraries(Sdl3On2 PRIVATE ${SDL2_LDFLAGS})
endif()
add_library(SDL3::SDL3 ALIAS Sdl3On2)

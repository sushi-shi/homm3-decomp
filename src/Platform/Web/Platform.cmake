# The browser, with Emscripten's toolchain. The flake's web shell and app name
# both builds (CMakePresets.json). The toolchain searches only its own system
# root, so they are named here rather than found.
set(HOMM3_WEB_SDL3 "$ENV{HOMM3_WEB_SDL3}" CACHE PATH "SDL3 built with Emscripten")
set(HOMM3_WEB_FFMPEG "$ENV{HOMM3_WEB_FFMPEG}" CACHE PATH "FFmpeg built with Emscripten")
if(NOT EXISTS "${HOMM3_WEB_SDL3}/lib/cmake/SDL3" OR NOT EXISTS "${HOMM3_WEB_FFMPEG}/lib/libavcodec.a")
  message(FATAL_ERROR "The browser build needs Emscripten builds of SDL3 and FFmpeg: "
    "set HOMM3_WEB_SDL3 and HOMM3_WEB_FFMPEG, or use `nix develop .#wasm`.")
endif()
find_package(SDL3 REQUIRED CONFIG COMPONENTS SDL3-static
             PATHS "${HOMM3_WEB_SDL3}/lib/cmake/SDL3" NO_DEFAULT_PATH NO_CMAKE_FIND_ROOT_PATH)
add_library(Ffmpeg INTERFACE)
target_include_directories(Ffmpeg SYSTEM INTERFACE "${HOMM3_WEB_FFMPEG}/include")
foreach(library avformat avcodec swresample avutil)
  target_link_libraries(Ffmpeg INTERFACE "${HOMM3_WEB_FFMPEG}/lib/lib${library}.a")
endforeach()
set(HOMM3_PLATFORM_LIBRARIES SDL3::SDL3 Ffmpeg)
set(HOMM3_PLATFORM_SOURCES
  Web/Data.cpp
  Web/Flow.cpp
  Web/Page.cpp
  Web/System.cpp
  Web/Time.cpp
  Web/Writer.cpp)

# C++ exceptions are caught through JavaScript, the kind of exception handling
# that Asyncify can unwind through (docs/porting.md).
set(HOMM3_PLATFORM_CXX -fexceptions)
set(HOMM3_PLATFORM_LUAU -fexceptions)
set(HOMM3_PLATFORM_GAME_CXX "")
# A page has no shared libraries.
set(HOMM3_PLATFORM_GAME_LINK "")

# How the browser runs the game (docs/porting.md):
# - Asyncify lets the game keep its own loops. The program returns to
#   the browser at its waits and idle moments (Web/Time.cpp) and while a
#   piece of an installed file is on its way (Web/Data.cpp), and the
#   game's threads are fibers on the same mechanism.
# - C++ exceptions are caught through JavaScript, which Asyncify can
#   unwind through; WebAssembly's own exceptions it cannot.
# - No threads, so the page needs no cross-origin isolation.
# - Memory grows as the game needs it, up to 2 GiB so that no address
#   reads as negative where the game keeps one in a signed number.
# - The installed game is mounted from library.js, the player's folder
#   is IndexedDB, and the shell page starts the program.
add_library(WebLink INTERFACE)
target_link_options(WebLink INTERFACE
  -fexceptions
  "SHELL:-s ASYNCIFY=1"
  "SHELL:-s ASYNCIFY_STACK_SIZE=1048576"
  "SHELL:-s STACK_SIZE=1048576"
  "SHELL:-s INITIAL_MEMORY=134217728"
  "SHELL:-s ALLOW_MEMORY_GROWTH=1"
  "SHELL:-s MAXIMUM_MEMORY=2147483648"
  "SHELL:-s ENVIRONMENT=web"
  "SHELL:-s EXIT_RUNTIME=1"
  "SHELL:-s INVOKE_RUN=0"
  "SHELL:-s FORCE_FILESYSTEM=1"
  "SHELL:-s DEFAULT_LIBRARY_FUNCS_TO_INCLUDE=$H3USER"
  "SHELL:-s EXPORTED_RUNTIME_METHODS=callMain,ccall,FS,IDBFS,ENV,addRunDependency,removeRunDependency"
  -lidbfs.js
  # Function names, for stack traces in the console and in reports.
  --profiling-funcs
  "SHELL:--js-library ${PROJECT_SOURCE_DIR}/web/library.js"
  "SHELL:-Wl,--wrap=__wasi_fd_read,--wrap=__wasi_fd_pread,--wrap=__wasi_proc_exit,--wrap=exit")
set_property(TARGET WebLink APPEND PROPERTY INTERFACE_LINK_DEPENDS
  "${PROJECT_SOURCE_DIR}/web/library.js")

# The pages of web/shell.html, side by side in one folder with their .js and
# .wasm, so that they share the packaged game: heroes3.html for "Heroes III",
# heroes3-map-editor.html for "Heroes III Map Editor".
function(homm3_platform_program target name)
  string(TOLOWER "${name}" page)
  string(REPLACE " iii" "3" page "${page}")
  string(REPLACE " " "-" page "${page}")
  set(HOMM3_PAGE "${page}")
  string(REPLACE "Heroes III" "Heroes of Might and Magic III" HOMM3_TITLE "${name}")
  set(shell "${PROJECT_BINARY_DIR}/shell/${page}.html")
  configure_file("${PROJECT_SOURCE_DIR}/web/shell.html" "${shell}" @ONLY)
  target_link_libraries(${target} PRIVATE WebLink)
  set_target_properties(${target} PROPERTIES OUTPUT_NAME "${page}" SUFFIX ".html"
    RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/Game")
  target_link_options(${target} PRIVATE "SHELL:--shell-file ${shell}")
  set_property(TARGET ${target} APPEND PROPERTY LINK_DEPENDS "${shell}")
endfunction()

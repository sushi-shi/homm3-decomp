# The platform layer of the POSIX build: the interfaces of include/Platform,
# the host services behind them (src/Platform/*.h) and their SDL3 and
# POSIX backends. The browser build uses the same backends, Emscripten's
# builds of SDL3 and FFmpeg, and the installed game of Web/.
set(HOMM3_LIBRARIES "" CACHE PATH "Folder with static SDL3 and FFmpeg; empty takes the system's")
if(EMSCRIPTEN)
  # The flake's web shell and app name both builds (CMakePresets.json).
  # Emscripten's toolchain searches only its own system root, so they are
  # named here rather than found.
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
  set(HOMM3_FFMPEG Ffmpeg)
  set(HOMM3_THREADS "")
elseif(HOMM3_LIBRARIES)
  # Static SDL3 and FFmpeg in one folder (tools/mac/build.sh).
  find_package(Threads REQUIRED)
  find_package(SDL3 REQUIRED CONFIG COMPONENTS SDL3-static
               PATHS "${HOMM3_LIBRARIES}" NO_DEFAULT_PATH)
  add_library(Ffmpeg INTERFACE)
  target_include_directories(Ffmpeg SYSTEM INTERFACE "${HOMM3_LIBRARIES}/include")
  foreach(library avformat avcodec swresample avutil)
    target_link_libraries(Ffmpeg INTERFACE "${HOMM3_LIBRARIES}/lib/lib${library}.a")
  endforeach()
  set(HOMM3_FFMPEG Ffmpeg)
  set(HOMM3_THREADS Threads::Threads)
else()
  find_package(SDL3 REQUIRED CONFIG COMPONENTS SDL3-shared)
  find_package(Threads REQUIRED)
  find_package(PkgConfig REQUIRED)
  pkg_check_modules(FFMPEG REQUIRED IMPORTED_TARGET libavformat libavcodec libswresample libavutil)
  set(HOMM3_FFMPEG PkgConfig::FFMPEG)
  set(HOMM3_THREADS Threads::Threads)
endif()

add_library(Platform STATIC
  Random.cpp
  Host.cpp
  Hosted/Hosted.cpp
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
  Writer.cpp)
if(EMSCRIPTEN)
  target_sources(Platform PRIVATE Web/Data.cpp Web/Page.cpp)
else()
  target_sources(Platform PRIVATE InstalledGame.cpp)
endif()
target_include_directories(Platform PUBLIC "${PROJECT_SOURCE_DIR}/include" Hosted/include
  PRIVATE "${PROJECT_SOURCE_DIR}/vendor/zlib-1.1.3" "${PROJECT_SOURCE_DIR}/vendor/victor-4.11")
target_link_libraries(Platform PUBLIC SDL3::SDL3 ${HOMM3_FFMPEG} ${HOMM3_THREADS} zlib)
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

if(EMSCRIPTEN)
  # How the browser runs the game (docs/porting.md):
  # - Asyncify lets the game keep its own loops. The program returns to
  #   the browser at its waits and idle moments (Host.cpp) and while a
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
    "SHELL:-s EXPORTED_RUNTIME_METHODS=callMain,ccall,FS,IDBFS,ENV,addRunDependency,removeRunDependency"
    -lidbfs.js
    # Function names, for stack traces in the console and in reports.
    --profiling-funcs
    "SHELL:--js-library ${PROJECT_SOURCE_DIR}/web/library.js"
    "SHELL:-Wl,--wrap=__wasi_fd_read,--wrap=__wasi_fd_pread,--wrap=__wasi_proc_exit,--wrap=exit")
  set_property(TARGET WebLink APPEND PROPERTY INTERFACE_LINK_DEPENDS
    "${PROJECT_SOURCE_DIR}/web/library.js")
endif()

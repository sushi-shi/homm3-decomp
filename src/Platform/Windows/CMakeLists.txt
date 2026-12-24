# The platform layer of the Windows programs: the interfaces of
# include/Platform over Windows' own calls, DirectDraw, Miles, Smacker, Bink
# and Immersion's library. src/Platform/Hosted/CMakeLists.txt is the layer of the
# other platforms. The game compiles WinMain.cpp itself.
add_library(Platform STATIC)
set_target_properties(Platform PROPERTIES PREFIX "")
homm3_cpp(Platform)
target_compile_options(Platform PRIVATE /O2)

# The libraries' own headers.
set(vendor "${PROJECT_SOURCE_DIR}/vendor")
if(HOMM3_CXX17)
  set(bink "${HOMM3_SDK}/bink")
else()
  set(bink "${vendor}/bink-0.5a/include")
endif()
target_include_directories(Platform PRIVATE
  "${bink}"
  "${vendor}/miles-5.0e/include"
  "${vendor}/smacker-3.2h/include")
# Immersion's external SDK deliberately hides several overloads.
target_include_directories(Platform SYSTEM PRIVATE "${vendor}/ifc-2.0.3/include")

# This file calls zlib through its Win32 fastcall interface.
set_source_files_properties(GzFile.cpp PROPERTIES COMPILE_OPTIONS /Gr)

target_sources(Platform PRIVATE
  Clock.cpp
  Disc.cpp
  File.cpp
  Folder.cpp
  ForceFeedback.cpp
  GzFile.cpp
  Instance.cpp
  Keyboard.cpp
  Notice.cpp
  OpenFile.cpp
  Program.cpp
  Random.cpp
  Report.cpp
  Settings.cpp
  Sound.cpp
  Surface.cpp
  SurfaceError.cpp
  Thread.cpp
  Time.cpp
  Video.cpp
  Window.cpp)

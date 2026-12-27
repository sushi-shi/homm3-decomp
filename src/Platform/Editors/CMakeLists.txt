# What the two editors need of include/Platform, over Windows' own calls:
# files, message boxes, the Microsoft runtime's random numbers and clock, and
# the debug build's reports. The editors are MFC programs; the game's layer
# for every system is ...
add_library(Platform STATIC)
set_target_properties(Platform PROPERTIES PREFIX "")
homm3_cpp(Platform)
target_compile_options(Platform PRIVATE /O2)

# This file calls zlib through its Win32 fastcall interface.
set_source_files_properties(GzFile.cpp PROPERTIES COMPILE_OPTIONS /Gr)

target_sources(Platform PRIVATE
  File.cpp
  GzFile.cpp
  Notice.cpp
  OpenFile.cpp
  Random.cpp
  Report.cpp
  Time.cpp)

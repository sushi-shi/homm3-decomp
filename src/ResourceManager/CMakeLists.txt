add_library(ResourceManager STATIC)
set_target_properties(ResourceManager PROPERTIES OUTPUT_NAME "Libraries" PREFIX "")
if(NOT HOMM3_PLATFORM STREQUAL "Windows")
  homm3_posix_cpp(ResourceManager)
else()
  homm3_cpp(ResourceManager)
  target_compile_options(ResourceManager PRIVATE /O2 /GR)

  # These files call zlib through its Win32 fastcall interface.
  set_source_files_properties(lodfile.cpp PROPERTIES COMPILE_OPTIONS /Gr)
endif()

target_sources(ResourceManager PRIVATE
  bitmap16.cpp
  bitmap24.cpp
  bitmap816.cpp
  charset.cpp
  codepage.cpp
  csequence.cpp
  csprite.cpp
  cspriteframe.cpp
  font.cpp
  gamecontext.cpp
  genericresource.cpp
  lodfile.cpp
  messages.cpp
  palette.cpp
  resource.cpp
  resourcemanager.cpp
  sample.cpp
  textresource.cpp)

if(NOT HOMM3_PLATFORM STREQUAL "Windows")
  target_sources(ResourceManager PRIVATE drawprobe.cpp)
endif()

target_link_libraries(ResourceManager PRIVATE Platform zlib)

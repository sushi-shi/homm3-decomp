add_library(ResourceManager STATIC)
set_target_properties(ResourceManager PROPERTIES OUTPUT_NAME "Libraries" PREFIX "")
homm3_game_cpp(ResourceManager)

target_sources(ResourceManager PRIVATE
  bitmap16.cpp
  bitmap24.cpp
  bitmap816.cpp
  charset.cpp
  codepage.cpp
  csequence.cpp
  csprite.cpp
  cspriteframe.cpp
  drawprobe.cpp
  font.cpp
  gamecontext.cpp
  genericresource.cpp
  lodfile.cpp
  filepicture.cpp
  messages.cpp
  modpicture.cpp
  palette.cpp
  resource.cpp
  resourcemanager.cpp
  sample.cpp
  textresource.cpp)

target_link_libraries(ResourceManager PRIVATE Platform zlib)

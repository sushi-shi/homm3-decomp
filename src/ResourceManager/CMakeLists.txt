add_library(ResourceManager STATIC)
set_target_properties(ResourceManager PROPERTIES OUTPUT_NAME "Libraries" PREFIX "")
homm3_cpp(ResourceManager)
target_compile_options(ResourceManager PRIVATE /O2 /GR)

# zlib uses fastcall. Keep the editor's default convention on the
# ResourceManager functions exported by the picture readers.
set_source_files_properties(lodfile.cpp modpicture.cpp PROPERTIES COMPILE_DEFINITIONS ZEXPORT=__fastcall)

target_sources(ResourceManager PRIVATE
  bitmap16.cpp
  bitmap24.cpp
  bitmap816.cpp
  csequence.cpp
  csprite.cpp
  cspriteframe.cpp
  font.cpp
  gamecontext.cpp
  genericresource.cpp
  lodfile.cpp
  filepicture.cpp
  modpicture.cpp
  palette.cpp
  resource.cpp
  resourcemanager.cpp
  sample.cpp
  textresource.cpp)

target_link_libraries(ResourceManager PRIVATE zlib)

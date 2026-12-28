# What the editors take from the player's installation (docs/editors.md): the
# pictures of its two editor programs.
add_library(EditorResources STATIC
  CampaignEditorProgram.cpp
  Dib.cpp
  EditorPictures.cpp
  MapEditorProgram.cpp
  ProgramFile.cpp)
homm3_port_cpp(EditorResources)
target_link_libraries(EditorResources PRIVATE Platform)

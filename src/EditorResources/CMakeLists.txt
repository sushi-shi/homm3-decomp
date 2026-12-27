# What the editors take from the player's installation (docs/editors.md): the
# pictures of its two editor programs and the texts of its archives.
add_library(EditorResources STATIC
  CampaignEditorProgram.cpp
  CampaignEditorTexts.cpp
  Dib.cpp
  EditorPictures.cpp
  EditorTexts.cpp
  MapEditorProgram.cpp
  MapEditorTexts.cpp
  ProgramFile.cpp
  Sha256.cpp)
homm3_game_cpp(EditorResources)
homm3_port_cpp(EditorResources)
target_link_libraries(EditorResources PRIVATE ResourceManager)

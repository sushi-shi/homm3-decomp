# The pictures that the editors take from the player's installation, out of its
# two editor programs.
add_library(EditorResources STATIC
  CampaignEditorProgram.cpp
  Dib.cpp
  EditorPictures.cpp
  MapEditorProgram.cpp
  ProgramFile.cpp
  Sha256.cpp)
homm3_game_cpp(EditorResources)
homm3_port_cpp(EditorResources)
target_link_libraries(EditorResources PRIVATE ResourceManager)

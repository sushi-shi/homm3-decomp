# The campaign editor without its windows: the campaign, its rules, its
# texts and its files (docs/editors.md). The map editor has classes of the
# same names with other contents, so the two are two libraries, each with a
# copy of the game's tables that it reads.
add_library(CampaignModel STATIC)
homm3_game_cpp(CampaignModel)
foreach(source
    CampaignEditor/Campaign.cpp
    CampaignEditor/CampaignEditorText.cpp
    CampaignEditor/CampaignFile.cpp
    CampaignEditor/GameMapHeader.cpp
    Editor/FormattedStdString.cpp
    Editor/StringUtil.cpp
    Game/campaignmap.cpp
    Game/error.cpp
    Game/gzinflatebuf.cpp
    Game/herodefs.cpp
    Game/mapcodepage.cpp)
  target_sources(CampaignModel PRIVATE "${PROJECT_SOURCE_DIR}/src/${source}")
endforeach()
target_link_libraries(CampaignModel PRIVATE ResourceManager zlib)

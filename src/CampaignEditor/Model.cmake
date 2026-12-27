# The campaign editor without its windows: the campaign, its rules, its
# texts and its files (docs/editors.md). The map editor has classes of the
# same names with other contents, so the two are two libraries. The game's
# tables are the game's own objects.
add_library(CampaignModel STATIC)
homm3_game_cpp(CampaignModel)
foreach(source
    CampaignEditor/Campaign.cpp
    CampaignEditor/CampaignEditorText.cpp
    CampaignEditor/CampaignFile.cpp
    CampaignEditor/GameMapHeader.cpp
    Editor/FormattedStdString.cpp
    Editor/StringUtil.cpp
    Editor/WholeFile.cpp
    Game/campaignmap.cpp)
  target_sources(CampaignModel PRIVATE "${PROJECT_SOURCE_DIR}/src/${source}")
endforeach()
target_sources(CampaignModel PRIVATE $<TARGET_OBJECTS:GameTables>)
target_link_libraries(CampaignModel PRIVATE ResourceManager zlib)

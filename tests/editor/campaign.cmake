# The campaign editor's model and files (src/CampaignEditor/Model.cmake) on
# the campaigns of the installed game, with no window (docs/editors.md). The
# tests are skipped without the game.
add_executable(homm3_editor_campaigns "${PROJECT_SOURCE_DIR}/tests/editor/campaign.cpp")
homm3_game_cpp(homm3_editor_campaigns)
target_link_libraries(homm3_editor_campaigns PRIVATE CampaignModel ResourceManager zlib)
foreach(name files edits formats)
  set(work "${CMAKE_CURRENT_BINARY_DIR}/editor_campaign_${name}")
  add_test(NAME editor_campaign_${name} COMMAND homm3_editor_campaigns ${name} "${HOMM3_DATA}" "${work}")
  set_tests_properties(editor_campaign_${name} PROPERTIES ENVIRONMENT "HOMM3_USER_DATA=${work}"
    SKIP_RETURN_CODE 77)
endforeach()

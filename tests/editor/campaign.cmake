# The campaign editor's model and files (src/CampaignEditor/Model.cmake) on
# the campaigns of the installed game, with no window (docs/editors.md). The
# tests are skipped without the game.
add_executable(homm3_editor_campaigns "${PROJECT_SOURCE_DIR}/tests/editor/campaign.cpp"
  "${PROJECT_SOURCE_DIR}/tests/editor/shipped_campaigns.cpp")
homm3_game_cpp(homm3_editor_campaigns)
target_link_libraries(homm3_editor_campaigns PRIVATE CampaignModel ResourceManager zlib)
foreach(name files edits formats)
  set(work "${CMAKE_CURRENT_BINARY_DIR}/editor_campaign_${name}")
  add_test(NAME editor_campaign_${name} COMMAND homm3_editor_campaigns ${name} "${HOMM3_DATA}" "${work}")
  set_tests_properties(editor_campaign_${name} PROPERTIES ENVIRONMENT "HOMM3_USER_DATA=${work}"
    SKIP_RETURN_CODE 77)
endforeach()

# The campaign editor's dialogs, commands and window (src/CampaignEditor). The
# player's folder is the test's own.
if(TARGET CampaignWindows)
  add_executable(homm3_editor_campaign_app "${PROJECT_SOURCE_DIR}/tests/editor/campaign_app.cpp"
    "${PROJECT_SOURCE_DIR}/tests/editor/shipped_campaigns.cpp")
  homm3_game_cpp(homm3_editor_campaign_app)
  target_link_libraries(homm3_editor_campaign_app PRIVATE CampaignWindows)
  foreach(name unchanged edits commands)
    set(work "${CMAKE_CURRENT_BINARY_DIR}/campaign_app_${name}")
    add_test(NAME campaign_app_${name} COMMAND homm3_editor_campaign_app ${name} "${work}")
    set_tests_properties(campaign_app_${name} PROPERTIES SKIP_RETURN_CODE 77
      ENVIRONMENT "HOMM3_DATA=${HOMM3_DATA};HOMM3_USER_DATA=${work}/player")
  endforeach()

  add_executable(homm3_editor_campaign_window "${PROJECT_SOURCE_DIR}/tests/editor/campaign_app_window.cpp"
    "${PROJECT_SOURCE_DIR}/tests/editor/shipped_campaigns.cpp")
  homm3_game_cpp(homm3_editor_campaign_window)
  target_link_libraries(homm3_editor_campaign_window PRIVATE CampaignWindows SDL3::SDL3)
  set(work "${CMAKE_CURRENT_BINARY_DIR}/campaign_app_window")
  add_test(NAME campaign_app_window COMMAND homm3_editor_campaign_window "${work}")
  set_tests_properties(campaign_app_window PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 300
    ENVIRONMENT "SDL_VIDEODRIVER=dummy;HOMM3_DATA=${HOMM3_DATA};HOMM3_USER_DATA=${work}/player")
endif()

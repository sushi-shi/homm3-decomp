# The pages of the editors in the browser do the same as the editors on the
# desktop (docs/editors.md). Both play the steps of map.steps and campaign.steps,
# and the browser's test compares what it saved and saw with what the Linux
# build's test left behind.
# A clock that moves only when the editor waits gives both the same random numbers.
set(clock "${PROJECT_SOURCE_DIR}/tests/editor/map.replay")
if(HOMM3_PLATFORM STREQUAL "Web")
  # HOMM3_WEB_REFERENCE and the others are those of the game's test (tests/posix).
  find_package(Python3 REQUIRED COMPONENTS Interpreter)
  foreach(editor map campaign)
    add_test(NAME browser_${editor}_editor
      COMMAND "${HOMM3_NODE}" "${PROJECT_SOURCE_DIR}/web/test/editor-test.mjs"
        --editor ${editor} --page "$<TARGET_FILE_DIR:Heroes3>" --data "${HOMM3_DATA}"
        --chromium "${HOMM3_CHROMIUM}" --python "${Python3_EXECUTABLE}"
        --steps "${CMAKE_CURRENT_SOURCE_DIR}" --clock "${clock}" --work "${CMAKE_CURRENT_BINARY_DIR}/${editor}"
        --reference "${HOMM3_WEB_REFERENCE}")
    set_tests_properties(browser_${editor}_editor PROPERTIES SKIP_REGULAR_EXPRESSION "skipped:"
      RESOURCE_LOCK browser TIMEOUT 900)
  endforeach()
  return()
endif()

add_executable(homm3_editor_page_map map.cpp)
target_link_libraries(homm3_editor_page_map PRIVATE EditorWindows DialogPainter SDL3::SDL3)
add_executable(homm3_editor_page_campaign campaign.cpp ../shipped_campaigns.cpp)
target_link_libraries(homm3_editor_page_campaign PRIVATE CampaignWindows SDL3::SDL3)
set(map_arguments "${CMAKE_CURRENT_SOURCE_DIR}/map.steps" "${CMAKE_CURRENT_SOURCE_DIR}/map-editor.toml")
set(campaign_arguments "${CMAKE_CURRENT_SOURCE_DIR}/campaign.steps")
set(campaign_files H3bitmap.lod/Good1.h3c "${PROJECT_BINARY_DIR}/tests/editor_page_campaign/Good1.h3c")
foreach(editor map campaign)
  homm3_game_cpp(homm3_editor_page_${editor})
  set_target_properties(homm3_editor_page_${editor} PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/tests")
  set(work "${PROJECT_BINARY_DIR}/tests/editor_page_${editor}")
  add_test(NAME editor_page_${editor}
    COMMAND homm3_editor_page_${editor} ${${editor}_arguments} "${work}/pictures" ${${editor}_files})
  set_tests_properties(editor_page_${editor} PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 300
    ENVIRONMENT "HOMM3_DATA=${HOMM3_DATA};HOMM3_USER_DATA=${work}/player;HOMM3_INPUT_REPLAY=${clock};SDL_VIDEODRIVER=dummy;SDL_AUDIODRIVER=dummy")
endforeach()

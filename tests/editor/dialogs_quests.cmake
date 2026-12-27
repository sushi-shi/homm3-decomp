# The map editor's dialogs of seer's huts and quest guards (docs/editors.md) on
# the maps of the installed game. Without it the tests are skipped.
if(HOMM3_PLATFORM STREQUAL "Web")
  return()
endif()

add_executable(homm3_editor_dialogs_quests
  tests/editor/dialogs_quests.cpp
  tests/editor/dialogs_quests_edits.cpp
  tests/editor/map_test.cpp)
set_target_properties(homm3_editor_dialogs_quests PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/tests")
homm3_game_cpp(homm3_editor_dialogs_quests)
target_link_libraries(homm3_editor_dialogs_quests PRIVATE EditorDialogsQuests EditorModel DialogPainter
  ResourceManager SDL3::SDL3 zlib)

foreach(name unchanged rewritten edits captions)
  add_test(NAME editor_dialogs_quests_${name} COMMAND homm3_editor_dialogs_quests ${name})
  set_tests_properties(editor_dialogs_quests_${name} PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 600 ENVIRONMENT
    "HOMM3_DATA=${HOMM3_DATA};HOMM3_USER_DATA=${PROJECT_BINARY_DIR}/tests/editor_dialogs_quests_${name};SDL_VIDEODRIVER=dummy;SDL_AUDIODRIVER=dummy")
endforeach()

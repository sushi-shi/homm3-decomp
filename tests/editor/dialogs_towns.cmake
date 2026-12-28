# The map editor's dialogs of towns, dwellings and small objects
# (docs/editors.md) on the maps of the installed game. Without it the tests
# are skipped.
if(HOMM3_PLATFORM STREQUAL "Web")
  return()
endif()

add_executable(homm3_editor_dialogs_towns
  tests/editor/dialogs_towns.cpp
  tests/editor/dialogs_towns_edits.cpp
  tests/editor/map_test.cpp)
set_target_properties(homm3_editor_dialogs_towns PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/tests")
homm3_game_cpp(homm3_editor_dialogs_towns)
target_link_libraries(homm3_editor_dialogs_towns PRIVATE EditorDialogsTowns EditorModel DialogPainter
  ResourceManager SDL3::SDL3 zlib)

foreach(name unchanged rewritten edits captions)
  add_test(NAME editor_dialogs_towns_${name} COMMAND homm3_editor_dialogs_towns ${name})
  set(environment
    "HOMM3_DATA=${HOMM3_DATA}"
    "HOMM3_USER_DATA=${PROJECT_BINARY_DIR}/tests/editor_dialogs_towns_${name}"
    # A clock that moves only when the test waits.
    "HOMM3_INPUT_REPLAY=${PROJECT_SOURCE_DIR}/tests/editor/map.replay"
    SDL_VIDEODRIVER=dummy
    SDL_AUDIODRIVER=dummy)
  set_tests_properties(editor_dialogs_towns_${name} PROPERTIES ENVIRONMENT "${environment}"
    SKIP_RETURN_CODE 77 TIMEOUT 600)
endforeach()

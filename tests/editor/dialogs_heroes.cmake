# The map editor's dialogs of heroes, armies, skills, spells and artifacts
# (docs/editors.md) on the maps of the installed game, without which the
# tests are skipped. captions shows them with their font on SDL's dummy
# screen.
if(HOMM3_PLATFORM STREQUAL "Web")
  return()
endif()

add_executable(homm3_editor_dialogs_heroes
  tests/editor/dialogs_heroes.cpp
  tests/editor/dialogs_heroes_edits.cpp
  tests/editor/dialogs_heroes_maps.cpp
  tests/editor/dialogs_heroes_pictures.cpp
  tests/editor/map_test.cpp)
set_target_properties(homm3_editor_dialogs_heroes PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/tests")
homm3_game_cpp(homm3_editor_dialogs_heroes)
target_link_libraries(homm3_editor_dialogs_heroes PRIVATE EditorDialogsHeroes DialogPainter EditorModel ResourceManager
  SDL3::SDL3 zlib)
foreach(name maps edits captions)
  add_test(NAME editor_dialogs_heroes_${name} COMMAND homm3_editor_dialogs_heroes ${name})
  set_tests_properties(editor_dialogs_heroes_${name} PROPERTIES SKIP_RETURN_CODE 77 TIMEOUT 600 ENVIRONMENT
    "HOMM3_DATA=${HOMM3_DATA};HOMM3_USER_DATA=${PROJECT_BINARY_DIR}/tests/editor_dialogs_heroes_${name};SDL_VIDEODRIVER=dummy;SDL_AUDIODRIVER=dummy")
endforeach()

# The map editor's program (docs/editors.md) on SDL's dummy screen. Only basics
# runs without the installed game.
add_executable(homm3_editor_map_window
  tests/editor/map_test.cpp
  tests/editor/map_window_basics.cpp
  tests/editor/map_window_dialogs.cpp
  tests/editor/map_window_look.cpp
  tests/editor/map_window_objects.cpp
  tests/editor/map_window_pictures.cpp
  tests/editor/map_window_session.cpp
  tests/editor/map_window_test.cpp
  tests/editor/map_window_tools.cpp)
set_target_properties(homm3_editor_map_window PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/tests")
homm3_game_cpp(homm3_editor_map_window)
target_link_libraries(homm3_editor_map_window PRIVATE EditorWindows DialogPainter SDL3::SDL3)

foreach(name basics pictures session tools objects dialogs)
  if(name STREQUAL "basics")
    set(data "${PROJECT_BINARY_DIR}")
  else()
    set(data "${HOMM3_DATA}")
  endif()
  add_test(NAME editor_map_window_${name} COMMAND homm3_editor_map_window ${name})
  set(environment
    "HOMM3_DATA=${data}"
    "HOMM3_USER_DATA=${PROJECT_BINARY_DIR}/tests/editor_map_window_${name}"
    # A clock that moves only when the test waits.
    "HOMM3_INPUT_REPLAY=${PROJECT_SOURCE_DIR}/tests/editor/map.replay"
    SDL_VIDEODRIVER=dummy
    SDL_AUDIODRIVER=dummy)
  set_tests_properties(editor_map_window_${name} PROPERTIES ENVIRONMENT "${environment}"
    SKIP_RETURN_CODE 77 TIMEOUT 900)
endforeach()

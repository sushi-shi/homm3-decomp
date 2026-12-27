# The map editor's model (docs/editors.md): basics needs no game, the other
# tests take the maps of the installed one and are skipped without it. Each
# has a player's folder of its own. The browser's one test is the page itself
# (tests/posix).
if(HOMM3_PLATFORM STREQUAL "Web")
  return()
endif()

add_executable(homm3_editor_maps
  tests/editor/map_basics.cpp
  tests/editor/map_checks.cpp
  tests/editor/map_document.cpp
  tests/editor/map_drawing.cpp
  tests/editor/map_main.cpp
  tests/editor/map_roundtrip.cpp
  tests/editor/map_test.cpp
  tests/editor/map_types.cpp)
set_target_properties(homm3_editor_maps PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/tests")
homm3_game_cpp(homm3_editor_maps)
target_link_libraries(homm3_editor_maps PRIVATE EditorModel ResourceManager zlib)

function(editor_map_test name data)
  add_test(NAME editor_map_${name} COMMAND homm3_editor_maps ${name} ${ARGN})
  set(environment
    "HOMM3_DATA=${data}"
    "HOMM3_USER_DATA=${PROJECT_BINARY_DIR}/tests/editor_map_${name}"
    # A clock that moves only when the test waits.
    "HOMM3_INPUT_REPLAY=${PROJECT_SOURCE_DIR}/tests/editor/map.replay"
    SDL_VIDEODRIVER=dummy
    SDL_AUDIODRIVER=dummy)
  set_tests_properties(editor_map_${name} PROPERTIES ENVIRONMENT "${environment}"
    SKIP_RETURN_CODE 77 TIMEOUT 600)
endfunction()

editor_map_test(basics "${PROJECT_BINARY_DIR}")
editor_map_test(validation "${HOMM3_DATA}" "${PROJECT_SOURCE_DIR}/tests/editor/map_validation.txt")
foreach(name roundtrip texts document random drawing)
  editor_map_test(${name} "${HOMM3_DATA}")
endforeach()

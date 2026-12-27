# What the editors take from the player's installation (docs/editors.md):
# the readers on small files of the test's own, and with HOMM3_DATA the
# installed editors and archives.
add_executable(homm3_editor_resources "${PROJECT_SOURCE_DIR}/tests/editor/resources.cpp")
target_link_libraries(homm3_editor_resources PRIVATE EditorResources Platform)
homm3_port_cpp(homm3_editor_resources)
add_test(NAME editor_resources COMMAND homm3_editor_resources)

add_executable(homm3_editor_resources_installed "${PROJECT_SOURCE_DIR}/tests/editor/resources_installed.cpp")
homm3_game_cpp(homm3_editor_resources_installed)
target_link_libraries(homm3_editor_resources_installed PRIVATE EditorResources ResourceManager zlib)
add_test(NAME editor_resources_installed COMMAND homm3_editor_resources_installed "${HOMM3_DATA}")
set_tests_properties(editor_resources_installed PROPERTIES SKIP_RETURN_CODE 77)

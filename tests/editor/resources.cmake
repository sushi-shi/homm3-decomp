# The pictures of the editors: the readers on small files of the test's own.
add_executable(homm3_editor_resources "${PROJECT_SOURCE_DIR}/tests/editor/resources.cpp")
target_link_libraries(homm3_editor_resources PRIVATE EditorResources Platform)
homm3_port_cpp(homm3_editor_resources)
add_test(NAME editor_resources COMMAND homm3_editor_resources)


# The dialogs of the editors.
add_executable(dialog_tests dialogs.cpp EditCreatureStackDlg.cpp)
target_link_libraries(dialog_tests PRIVATE DialogTables)
homm3_port_cpp(dialog_tests)
add_test(NAME dialogs COMMAND dialog_tests)

add_executable(dialog_window_tests painter.cpp EditCreatureStackDlg.cpp)
target_link_libraries(dialog_window_tests PRIVATE DialogPainter DialogTables SDL3::SDL3)
homm3_port_cpp(dialog_window_tests)
add_test(NAME dialog_window COMMAND dialog_window_tests)
set_tests_properties(dialog_window PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=dummy" TIMEOUT 120)

find_package(Python3 REQUIRED COMPONENTS Interpreter)
add_test(NAME dialog_tables
  COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/test_dialog_tables.py")

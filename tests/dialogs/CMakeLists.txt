# The dialogs of the editors, without a window.
add_executable(dialog_tests dialogs.cpp EditCreatureStackDlg.cpp)
target_link_libraries(dialog_tests PRIVATE DialogTables)
homm3_port_cpp(dialog_tests)
add_test(NAME dialogs COMMAND dialog_tests)

find_package(Python3 REQUIRED COMPONENTS Interpreter)
add_test(NAME dialog_tables
  COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/test_dialog_tables.py")

# The dialogs of the editors.
find_package(Python3 REQUIRED COMPONENTS Interpreter)
add_test(NAME dialog_tables
  COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/test_dialog_tables.py")

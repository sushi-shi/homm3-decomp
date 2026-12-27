# The dialogs of the editors (docs/dialogs.md): the tests know no window, the
# gallery opens one.
add_executable(dialog_tests dialogs.cpp EditCreatureStackDlg.cpp)
target_link_libraries(dialog_tests PRIVATE DialogTables)
homm3_port_cpp(dialog_tests)
add_test(NAME dialogs COMMAND dialog_tests)

add_executable(dialog_window_tests canvas.cpp painter.cpp EditCreatureStackDlg.cpp)
target_link_libraries(dialog_window_tests PRIVATE DialogPainter DialogTables SDL3::SDL3)
homm3_port_cpp(dialog_window_tests)
add_test(NAME dialog_window COMMAND dialog_window_tests)
set_tests_properties(dialog_window PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=dummy" TIMEOUT 120)

add_executable(dialog_gallery gallery.cpp captions_campaign.cpp captions_map.cpp)
homm3_game_cpp(dialog_gallery)
target_link_libraries(dialog_gallery PRIVATE DialogPainter DialogTables ResourceManager zlib)

# The captions of the installed game in their controls, with the font.
foreach(program map campaign)
  add_test(NAME dialog_captions_${program} COMMAND dialog_gallery ${program} --misfits)
  set_tests_properties(dialog_captions_${program} PROPERTIES SKIP_RETURN_CODE 77
    ENVIRONMENT "SDL_VIDEODRIVER=dummy;HOMM3_DATA=${HOMM3_DATA}")
endforeach()

find_package(Python3 REQUIRED COMPONENTS Interpreter)
add_test(NAME dialog_tables
  COMMAND "${Python3_EXECUTABLE}" -B "${CMAKE_CURRENT_SOURCE_DIR}/test_dialog_tables.py")

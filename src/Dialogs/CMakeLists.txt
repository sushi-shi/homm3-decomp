# The dialogs of the editors. Dialogs knows no window: its tests link only it.
# DialogTables has the two editors' dialogs, menus and toolbars. The browser
# comes last.
if(HOMM3_PLATFORM STREQUAL "Web")
  return()
endif()

add_library(Dialogs STATIC
  Control.cpp
  Desktop.cpp
  Dialog.cpp
  Layout.cpp
  Lists.cpp
  MainWindow.cpp
  MessageBox.cpp
  Resources.cpp
  Script.cpp
  Sheet.cpp)
target_include_directories(Dialogs PUBLIC "${PROJECT_SOURCE_DIR}/include")
homm3_port_cpp(Dialogs)

add_library(DialogTables STATIC
  ../CampaignEditor/Resources/Commands.cpp
  ../CampaignEditor/Resources/Dialogs.cpp
  ../Editor/Resources/Commands.cpp
  ../Editor/Resources/Dialogs.cpp)
target_link_libraries(DialogTables PUBLIC Dialogs)
homm3_port_cpp(DialogTables)

add_subdirectory("${PROJECT_SOURCE_DIR}/tests/dialogs" tests)

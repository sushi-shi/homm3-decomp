# The dialogs of the editors: DialogTables has their dialogs, menus and
# toolbars as tables. The browser comes last.
if(HOMM3_PLATFORM STREQUAL "Web")
  return()
endif()

add_library(Dialogs STATIC
  Resources.cpp)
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

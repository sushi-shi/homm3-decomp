# The map editor's dialogs of towns, dwellings and small objects, and the
# timed events' sheet, whose pages the towns' events share (docs/editors.md).
# They link the model and the dialog library and know no window. The browser
# comes last, as with the library.
if(HOMM3_PLATFORM STREQUAL "Web")
  return()
endif()

add_library(EditorDialogsTowns STATIC
  src/Editor/AbandonedMinePropsDlg.cpp
  src/Editor/EditTimedEventGeneralPage.cpp
  src/Editor/EditTimedEventResourcesPage.cpp
  src/Editor/EditTimedEventSheet.cpp
  src/Editor/EditTownEventBuildingsPage.cpp
  src/Editor/EditTownEventCreaturesPage.cpp
  src/Editor/EditTownEventSheet.cpp
  src/Editor/FlaggablePropsDlg.cpp
  src/Editor/GarrisonPropsDlg.cpp
  src/Editor/HolyGrailPropsDlg.cpp
  src/Editor/RandomGeneratorPropsDlg.cpp
  src/Editor/ResourceQuantitiesDlg.cpp
  src/Editor/ScholarPropsDlg.cpp
  src/Editor/ShrinePropsDlg.cpp
  src/Editor/SignPropsDlg.cpp
  src/Editor/TownPropsBuildingsPage.cpp
  src/Editor/TownPropsGarrisonPage.cpp
  src/Editor/TownPropsGeneralPage.cpp
  src/Editor/TownPropsSheet.cpp
  src/Editor/TownPropsSpellsPage.cpp
  src/Editor/TownPropsTimedEventsPage.cpp
  src/Editor/WitchHutPropsDlg.cpp)
homm3_game_cpp(EditorDialogsTowns)
target_link_libraries(EditorDialogsTowns PUBLIC EditorDialogsHeroes PRIVATE EditorModel ResourceManager)
include(tests/editor/dialogs_towns.cmake)

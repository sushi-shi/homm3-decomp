# The map editor's dialogs of the map's specifications (docs/editors.md). They
# link the model and the dialog library and know no window; the timed events'
# sheet and the heroes' definitions are the other groups'. The browser comes
# last, as with the library.
if(HOMM3_PLATFORM STREQUAL "Web")
  return()
endif()

add_library(EditorDialogsSpecs STATIC
  src/Editor/EditRumorDlg.cpp
  src/Editor/MapObjectCombo.cpp
  src/Editor/MapSpecsArtifactsPage.cpp
  src/Editor/MapSpecsAvailableHeroesPage.cpp
  src/Editor/MapSpecsGeneralPage.cpp
  src/Editor/MapSpecsLossCondPage.cpp
  src/Editor/MapSpecsPlayerSpecsPage.cpp
  src/Editor/MapSpecsRumorsPage.cpp
  src/Editor/MapSpecsSecSkillsPage.cpp
  src/Editor/MapSpecsSheet.cpp
  src/Editor/MapSpecsSpellsPage.cpp
  src/Editor/MapSpecsTeamsPage.cpp
  src/Editor/MapSpecsTimedEventsPage.cpp
  src/Editor/MapSpecsVictoryCondPage.cpp)
homm3_game_cpp(EditorDialogsSpecs)
target_link_libraries(EditorDialogsSpecs PUBLIC EditorDialogsTowns PRIVATE EditorModel ResourceManager)
include(tests/editor/dialogs_specs.cmake)

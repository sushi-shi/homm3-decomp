# The map editor's property sheets of events, Pandora's boxes, monsters,
# artifacts, spell scrolls and resources (docs/editors.md). They link the
# model and the dialog library and know no window. The browser comes last, as
# with the library.
if(HOMM3_PLATFORM STREQUAL "Web")
  return()
endif()

add_library(EditorDialogsEvents STATIC
  src/Editor/ArtifactPropsGeneralPage.cpp
  src/Editor/ArtifactPropsSheet.cpp
  src/Editor/BlackBoxPropsContentsPage.cpp
  src/Editor/BlackBoxPropsGeneralPage.cpp
  src/Editor/BlackBoxPropsSheet.cpp
  src/Editor/EventPropsGeneralPage.cpp
  src/Editor/EventPropsSheet.cpp
  src/Editor/MonsterPropsGeneralPage.cpp
  src/Editor/MonsterPropsSheet.cpp
  src/Editor/MonsterPropsTreasurePage.cpp
  src/Editor/ResourcePropsGeneralPage.cpp
  src/Editor/ResourcePropsSheet.cpp
  src/Editor/SpellScrollPropsGeneralPage.cpp
  src/Editor/SpellScrollPropsSheet.cpp
  src/Editor/TreasurePropsGuardiansPage.cpp)
homm3_game_cpp(EditorDialogsEvents)
target_link_libraries(EditorDialogsEvents PUBLIC EditorDialogsHeroes PRIVATE EditorDialogsTowns EditorModel ResourceManager)
include(tests/editor/dialogs_events.cmake)

# The map editor's dialogs of heroes, armies, skills, spells and artifacts
# (docs/editors.md). They link the model and the dialog library and know no
# window. The browser comes last, as with the library.
if(HOMM3_PLATFORM STREQUAL "Web")
  return()
endif()

add_library(EditorDialogsHeroes STATIC
  src/Editor/ArmyDlg.cpp
  src/Editor/ArtifactsDlg.cpp
  src/Editor/CreatureCombo.cpp
  src/Editor/EditArtifactDlg.cpp
  src/Editor/EditCreatureStackDlg.cpp
  src/Editor/HeroPlaceholderPropsDlg.cpp
  src/Editor/HeroPortrait.cpp
  src/Editor/HeroPropsArtifactsPage.cpp
  src/Editor/HeroPropsBiographyPage.cpp
  src/Editor/HeroPropsCreaturesPage.cpp
  src/Editor/HeroPropsGeneralPage.cpp
  src/Editor/HeroPropsPriSkillsPage.cpp
  src/Editor/HeroPropsSecSkillsPage.cpp
  src/Editor/HeroPropsSheet.cpp
  src/Editor/HeroPropsSpellsPage.cpp
  src/Editor/HeroPrototypePropsArtifactsPage.cpp
  src/Editor/HeroPrototypePropsBiographyPage.cpp
  src/Editor/HeroPrototypePropsGeneralPage.cpp
  src/Editor/HeroPrototypePropsPriSkillsPage.cpp
  src/Editor/HeroPrototypePropsSecSkillsPage.cpp
  src/Editor/HeroPrototypePropsSheet.cpp
  src/Editor/HeroPrototypePropsSpellsPage.cpp
  src/Editor/PrimarySkillsDlg.cpp
  src/Editor/SecondarySkillsDlg.cpp
  src/Editor/SelectArtifactDlg.cpp
  src/Editor/SelectHeroClassDlg.cpp
  src/Editor/SpellsDlg.cpp)
homm3_game_cpp(EditorDialogsHeroes)
target_link_libraries(EditorDialogsHeroes PUBLIC DialogTables PRIVATE EditorModel ResourceManager)
include(tests/editor/dialogs_heroes.cmake)

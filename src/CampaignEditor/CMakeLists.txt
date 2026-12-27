# The campaign editor (docs/editors.md): its windows and dialogs over the
# model of Model.cmake, and the program. The tests link CampaignWindows.
# The browser comes last.
if(HOMM3_PLATFORM STREQUAL "Web")
  return()
endif()

add_library(CampaignWindows STATIC
  CampaignDoc.cpp
  CampaignMapWnd.cpp
  CampaignPropsDlg.cpp
  CampaignView.cpp
  DialogUtil.cpp
  EditCrossoverScenarioOptionDlg.cpp
  EditStartingBonusDlg.cpp
  EditStartingHeroOptionDlg.cpp
  MainFrame.cpp
  NewCampaignDlg.cpp
  ScenarioPropsCrossoverPage.cpp
  ScenarioPropsGeneralPage.cpp
  ScenarioPropsProloguePage.cpp
  ScenarioPropsSheet.cpp
  ScenarioPropsStartingOptionsPage.cpp
  # What both editors have.
  ../Editor/RecentFiles.cpp
  ../Editor/SplashWnd.cpp
  ../Editor/TextCodePage.cpp
  # The tables of what the dialogs list. Those in Editor are the map
  # editor's too.
  ../Editor/Army.cpp
  ../Editor/GameResource.cpp
  ../Editor/Player.cpp
  ../Editor/PrimarySkillTraits.cpp
  ../Editor/SkillMasteryTraits.cpp
  ../Editor/TownTypeTraits.cpp
  ../Game/artifact.cpp
  ../Game/campaignmovie.cpp
  ../Game/campaignmusic.cpp
  ../Game/creaturetype.cpp
  ../Game/spelldefs.cpp
  CampaignEditor.cpp)
homm3_game_cpp(CampaignWindows)
target_link_libraries(CampaignWindows
  PUBLIC CampaignModel DialogPainter DialogTables EditorResources ResourceManager Platform zlib)

add_executable(CampaignEditor)
homm3_game_cpp(CampaignEditor)
target_link_libraries(CampaignEditor PRIVATE PosixEditorMain CampaignWindows)
homm3_platform_program(CampaignEditor "Heroes III Campaign Editor")
homm3_licences(CampaignEditor)

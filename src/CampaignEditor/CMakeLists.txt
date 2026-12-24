homm3_executable(CampaignEditor h3ccmped.exe h3ccmped)
homm3_cpp(CampaignEditor)
target_compile_options(CampaignEditor PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:/O2;/GR>")
target_compile_definitions(CampaignEditor PRIVATE _MBCS)

# These files call zlib through its Win32 fastcall interface.
set_source_files_properties(../Game/gzinflatebuf.cpp PROPERTIES COMPILE_OPTIONS /Gr)
if(NOT HOMM3_CXX17)
  target_compile_options(CampaignEditor PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:/Op>")
endif()

target_sources(CampaignEditor PRIVATE
  ../Editor/Army.cpp
  ../Game/artifact.cpp
  Campaign.cpp
  CampaignDoc.cpp
  CampaignEditor.cpp
  CampaignEditorText.cpp
  ../Game/campaignmap.cpp
  CampaignMapWnd.cpp
  ../Game/campaignmovie.cpp
  ../Game/campaignmusic.cpp
  CampaignPropsDlg.cpp
  CampaignView.cpp
  ../Game/creaturetype.cpp
  ../Editor/DIBSection.cpp
  EditCrossoverScenarioOptionDlg.cpp
  EditStartingBonusDlg.cpp
  EditStartingHeroOptionDlg.cpp
  ../Game/error.cpp
  GameMapHeader.cpp
  ../Editor/GameResource.cpp
  ../Game/gzinflatebuf.cpp
  ../Game/herodefs.cpp
  MainFrame.cpp
  ../Editor/MapFileVersion.cpp
  ../Editor/MemoryDC.cpp
  ../Editor/MFCFileBuf.cpp
  NewCampaignDlg.cpp
  ../Editor/Player.cpp
  ../Editor/PrimarySkillTraits.cpp
  ScenarioPropsCrossoverPage.cpp
  ScenarioPropsGeneralPage.cpp
  ScenarioPropsProloguePage.cpp
  ScenarioPropsSheet.cpp
  ScenarioPropsStartingOptionsPage.cpp
  ../Editor/SkillMasteryTraits.cpp
  ../Game/spelldefs.cpp
  StdAfx.cpp
  ../Editor/T16bppPalette.cpp
  ../Editor/TownTypeTraits.cpp)

set_source_files_properties(../Editor/Army.cpp PROPERTIES
  INCLUDE_DIRECTORIES "${PROJECT_SOURCE_DIR}/include/CampaignEditor")

target_link_libraries(CampaignEditor PRIVATE
  nafxcw.lib
  version.lib
  Victor
  ResourceManager
  Platform
  zlib)
homm3_resources(CampaignEditor h3ccmped CampaignEditor.rc)

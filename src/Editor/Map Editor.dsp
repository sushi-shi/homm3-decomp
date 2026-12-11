# Microsoft Developer Studio Project File - Name="Map Editor" - Package Owner=<4>
# Microsoft Developer Studio Generated Build File, Format Version 6.00
# ** DO NOT EDIT **

# Reconstructed by `homm3 projects write` (homm3.projects) from the build's unit
# manifests and the recovered retail link lines. Not the original file:
# docs/reference/vc6-projects.md says what is evidenced and what is convention.

# TARGTYPE "Win32 (x86) Application" 0x0101

CFG=Map Editor - Win32 Release
!MESSAGE This is not a valid makefile. To build this project using NMAKE,
!MESSAGE use the Export Makefile command and run
!MESSAGE 
!MESSAGE NMAKE /f "Map Editor.mak".
!MESSAGE 
!MESSAGE You can specify a configuration when running NMAKE
!MESSAGE by defining the macro CFG on the command line. For example:
!MESSAGE 
!MESSAGE NMAKE /f "Map Editor.mak" CFG="Map Editor - Win32 Release"
!MESSAGE 
!MESSAGE Possible choices for configuration are:
!MESSAGE 
!MESSAGE "Map Editor - Win32 Release" (based on "Win32 (x86) Application")
!MESSAGE 

# Begin Project
# PROP AllowPerConfigDependencies 0
# PROP Scc_ProjName ""
# PROP Scc_LocalPath ""
CPP=cl.exe
RSC=rc.exe
# PROP BASE Use_MFC 5
# PROP BASE Use_Debug_Libraries 0
# PROP BASE Output_Dir "Release"
# PROP BASE Intermediate_Dir "Release"
# PROP BASE Target_Dir ""
# PROP Use_MFC 5
# PROP Use_Debug_Libraries 0
# PROP Output_Dir "Release"
# PROP Intermediate_Dir "Release"
# PROP Target_Dir ""
# ADD BASE CPP /nologo /MT /GR /GX /O1 /Ob2 /I "..\..\build\mfc-sp3\include" /I "..\..\build\homm3-toolchain-vc6-sp3\msvc\mfc\INCLUDE" /I "..\..\include\Game" /I "..\..\include\ResourceManager" /I "..\..\include\Editor" /I "..\..\include" /I "..\..\vendor\victor-4.11" /I "..\..\vendor\bink-0.5a\include" /I "..\..\vendor\ifc-2.0.3\include" /I "..\..\vendor\miles-5.0e\include" /I "..\..\vendor\smacker-3.2h\include" /I "..\..\vendor\zlib-1.1.3" /D "NDEBUG" /D "_WINDOWS" /Yu"Editor/stdafx.h" /c
# ADD CPP /nologo /MT /GR /GX /O1 /Ob2 /I "..\..\build\mfc-sp3\include" /I "..\..\build\homm3-toolchain-vc6-sp3\msvc\mfc\INCLUDE" /I "..\..\include\Game" /I "..\..\include\ResourceManager" /I "..\..\include\Editor" /I "..\..\include" /I "..\..\vendor\victor-4.11" /I "..\..\vendor\bink-0.5a\include" /I "..\..\vendor\ifc-2.0.3\include" /I "..\..\vendor\miles-5.0e\include" /I "..\..\vendor\smacker-3.2h\include" /I "..\..\vendor\zlib-1.1.3" /D "NDEBUG" /D "_WINDOWS" /Yu"Editor/stdafx.h" /c
LINK32=link.exe
# ADD BASE LINK32 nafxcw.lib version.lib victor.lib zlib.lib /nologo /subsystem:windows /machine:I386 /nodefaultlib:"LIBC" /out:"Release/h3maped.exe" /libpath:"..\..\build\h3maped\exe" /libpath:"..\..\build\mfc-sp3\lib" /opt:ref
# ADD LINK32 nafxcw.lib version.lib victor.lib zlib.lib /nologo /subsystem:windows /machine:I386 /nodefaultlib:"LIBC" /out:"Release/h3maped.exe" /libpath:"..\..\build\h3maped\exe" /libpath:"..\..\build\mfc-sp3\lib" /opt:ref
# Begin Target

# Name "Map Editor - Win32 Release"
# Begin Group "Source Files"

# PROP Default_Filter "cpp;c;cxx;rc;def;r;odl;idl;hpj;bat"
# Begin Source File

SOURCE=.\AbandonedMinePropsDlg.cpp
# End Source File
# Begin Source File

SOURCE=.\Army.cpp
# SUBTRACT CPP /YX /Yc /Yu
# End Source File
# Begin Source File

SOURCE=.\ArmyDlg.cpp
# End Source File
# Begin Source File

SOURCE=..\Game\artifact.cpp
# SUBTRACT CPP /YX /Yc /Yu
# End Source File
# Begin Source File

SOURCE=.\ArtifactPropsGeneralPage.cpp
# End Source File
# Begin Source File

SOURCE=.\ArtifactPropsSheet.cpp
# End Source File
# Begin Source File

SOURCE=.\ArtifactsDlg.cpp
# End Source File
# Begin Source File

SOURCE=.\BlackBox.cpp
# SUBTRACT CPP /YX /Yc /Yu
# End Source File
# Begin Source File

SOURCE=.\BlackBoxPropsContentsPage.cpp
# End Source File
# Begin Source File

SOURCE=.\BlackBoxPropsGeneralPage.cpp
# End Source File
# Begin Source File

SOURCE=.\BlackBoxPropsSheet.cpp
# End Source File
# Begin Source File

SOURCE=.\Colors.cpp
# End Source File
# Begin Source File

SOURCE=..\Game\creaturetype.cpp
# SUBTRACT CPP /YX /Yc /Yu
# End Source File
# Begin Source File

SOURCE=.\DIBSection.cpp
# End Source File
# Begin Source File

SOURCE=.\EditArtifactDlg.cpp
# End Source File
# Begin Source File

SOURCE=.\EditCreatureStackDlg.cpp
# End Source File
# Begin Source File

SOURCE=.\EditQuestDlg.cpp
# End Source File
# Begin Source File

SOURCE=.\EditRewardDlg.cpp
# End Source File
# Begin Source File

SOURCE=.\EditRumorDlg.cpp
# End Source File
# Begin Source File

SOURCE=.\EditTimedEventGeneralPage.cpp
# End Source File
# Begin Source File

SOURCE=.\EditTimedEventResourcesPage.cpp
# End Source File
# Begin Source File

SOURCE=.\EditTimedEventSheet.cpp
# End Source File
# Begin Source File

SOURCE=.\EditTownEventBuildingsPage.cpp
# End Source File
# Begin Source File

SOURCE=.\EditTownEventCreaturesPage.cpp
# End Source File
# Begin Source File

SOURCE=.\EditTownEventSheet.cpp
# End Source File
# Begin Source File

SOURCE=.\EraseToolkit.cpp
# End Source File
# Begin Source File

SOURCE=..\Game\error.cpp
# SUBTRACT CPP /YX /Yc /Yu
# End Source File
# Begin Source File

SOURCE=.\Event.cpp
# SUBTRACT CPP /YX /Yc /Yu
# End Source File
# Begin Source File

SOURCE=.\EventPropsGeneralPage.cpp
# End Source File
# Begin Source File

SOURCE=.\EventPropsSheet.cpp
# End Source File
# Begin Source File

SOURCE=.\FindDlg.cpp
# End Source File
# Begin Source File

SOURCE=.\FlaggablePropsDlg.cpp
# End Source File
# Begin Source File

SOURCE=.\FormattedStdString.cpp
# SUBTRACT CPP /YX /Yc /Yu
# End Source File
# Begin Source File

SOURCE=.\GameMap.cpp
# SUBTRACT CPP /YX /Yc /Yu
# End Source File
# Begin Source File

SOURCE=.\GameMapHeader.cpp
# End Source File
# Begin Source File

SOURCE=.\GameMapMask.cpp
# End Source File
# Begin Source File

SOURCE=.\GameObject.cpp
# SUBTRACT CPP /YX /Yc /Yu
# End Source File
# Begin Source File

SOURCE=.\GameResource.cpp
# End Source File
# Begin Source File

SOURCE=.\GarrisonPropsDlg.cpp
# End Source File
# Begin Source File

SOURCE=.\Generator.cpp
# SUBTRACT CPP /YX /Yc /Yu
# End Source File
# Begin Source File

SOURCE=.\GUIGameObject.cpp
# End Source File
# Begin Source File

SOURCE=..\Game\gzfile.cpp
# ADD CPP /Gr
# SUBTRACT CPP /YX /Yc /Yu
# End Source File
# Begin Source File

SOURCE=..\Game\gzinflatebuf.cpp
# ADD CPP /Gr
# SUBTRACT CPP /YX /Yc /Yu
# End Source File
# Begin Source File

SOURCE=.\Hero.cpp
# SUBTRACT CPP /YX /Yc /Yu
# End Source File
# Begin Source File

SOURCE=..\Game\herodefs.cpp
# SUBTRACT CPP /YX /Yc /Yu
# End Source File
# Begin Source File

SOURCE=.\HeroPlaceholderPropsDlg.cpp
# End Source File
# Begin Source File

SOURCE=.\HeroPropsArtifactsPage.cpp
# End Source File
# Begin Source File

SOURCE=.\HeroPropsBiographyPage.cpp
# End Source File
# Begin Source File

SOURCE=.\HeroPropsCreaturesPage.cpp
# End Source File
# Begin Source File

SOURCE=.\HeroPropsGeneralPage.cpp
# End Source File
# Begin Source File

SOURCE=.\HeroPropsPriSkillsPage.cpp
# End Source File
# Begin Source File

SOURCE=.\HeroPropsSecSkillsPage.cpp
# End Source File
# Begin Source File

SOURCE=.\HeroPropsSheet.cpp
# End Source File
# Begin Source File

SOURCE=.\HeroPropsSpellsPage.cpp
# End Source File
# Begin Source File

SOURCE=.\HeroPrototypePropsArtifactsPage.cpp
# End Source File
# Begin Source File

SOURCE=.\HeroPrototypePropsBiographyPage.cpp
# End Source File
# Begin Source File

SOURCE=.\HeroPrototypePropsGeneralPage.cpp
# End Source File
# Begin Source File

SOURCE=.\HeroPrototypePropsPriSkillsPage.cpp
# End Source File
# Begin Source File

SOURCE=.\HeroPrototypePropsSecSkillsPage.cpp
# End Source File
# Begin Source File

SOURCE=.\HeroPrototypePropsSheet.cpp
# End Source File
# Begin Source File

SOURCE=.\HeroPrototypePropsSpellsPage.cpp
# End Source File
# Begin Source File

SOURCE=.\HolyGrailPropsDlg.cpp
# End Source File
# Begin Source File

SOURCE=.\LinkableObject.cpp
# SUBTRACT CPP /YX /Yc /Yu
# End Source File
# Begin Source File

SOURCE=.\MainFrame.cpp
# End Source File
# Begin Source File

SOURCE=.\MapDoc.cpp
# End Source File
# Begin Source File

SOURCE=.\MapEditingWnd.cpp
# End Source File
# Begin Source File

SOURCE=.\MapEditor.cpp
# End Source File
# Begin Source File

SOURCE=.\MapEditor.rc
# End Source File
# Begin Source File

SOURCE=.\MapEditorText.cpp
# SUBTRACT CPP /YX /Yc /Yu
# End Source File
# Begin Source File

SOURCE=.\MapEditWnd.cpp
# End Source File
# Begin Source File

SOURCE=.\MapFileVersion.cpp
# End Source File
# Begin Source File

SOURCE=.\MapFrameWnd.cpp
# End Source File
# Begin Source File

SOURCE=.\MapSpecsArtifactsPage.cpp
# End Source File
# Begin Source File

SOURCE=.\MapSpecsAvailableHeroesPage.cpp
# End Source File
# Begin Source File

SOURCE=.\MapSpecsGeneralPage.cpp
# End Source File
# Begin Source File

SOURCE=.\MapSpecsLossCondPage.cpp
# End Source File
# Begin Source File

SOURCE=.\MapSpecsPlayerSpecsPage.cpp
# End Source File
# Begin Source File

SOURCE=.\MapSpecsRumorsPage.cpp
# End Source File
# Begin Source File

SOURCE=.\MapSpecsSecSkillsPage.cpp
# End Source File
# Begin Source File

SOURCE=.\MapSpecsSheet.cpp
# End Source File
# Begin Source File

SOURCE=.\MapSpecsSpellsPage.cpp
# End Source File
# Begin Source File

SOURCE=.\MapSpecsTeamsPage.cpp
# End Source File
# Begin Source File

SOURCE=.\MapSpecsTimedEventsPage.cpp
# End Source File
# Begin Source File

SOURCE=.\MapSpecsVictoryCondPage.cpp
# End Source File
# Begin Source File

SOURCE=.\MapValidation.cpp
# End Source File
# Begin Source File

SOURCE=.\MapView.cpp
# End Source File
# Begin Source File

SOURCE=.\MapViewingWnd.cpp
# SUBTRACT CPP /YX /Yc /Yu
# End Source File
# Begin Source File

SOURCE=.\MemoryDC.cpp
# End Source File
# Begin Source File

SOURCE=.\MFCFileBuf.cpp
# End Source File
# Begin Source File

SOURCE=.\MiniMapWnd.cpp
# End Source File
# Begin Source File

SOURCE=.\Monster.cpp
# SUBTRACT CPP /YX /Yc /Yu
# End Source File
# Begin Source File

SOURCE=.\MonsterPropsGeneralPage.cpp
# End Source File
# Begin Source File

SOURCE=.\MonsterPropsSheet.cpp
# End Source File
# Begin Source File

SOURCE=.\MonsterPropsTreasurePage.cpp
# End Source File
# Begin Source File

SOURCE=.\NewMapDlg.cpp
# End Source File
# Begin Source File

SOURCE=.\ObjectHelp.cpp
# End Source File
# Begin Source File

SOURCE=.\ObjectPaletteWnd.cpp
# End Source File
# Begin Source File

SOURCE=.\ObjectSpecializations.cpp
# SUBTRACT CPP /YX /Yc /Yu
# End Source File
# Begin Source File

SOURCE=.\ObjectSprites.cpp
# SUBTRACT CPP /YX /Yc /Yu
# End Source File
# Begin Source File

SOURCE=.\objecttype.cpp
# SUBTRACT CPP /YX /Yc /Yu
# End Source File
# Begin Source File

SOURCE=.\ObjectTypeTable.cpp
# SUBTRACT CPP /YX /Yc /Yu
# End Source File
# Begin Source File

SOURCE=..\Game\objnames.cpp
# SUBTRACT CPP /YX /Yc /Yu
# End Source File
# Begin Source File

SOURCE=.\ObstacleToolkit.cpp
# End Source File
# Begin Source File

SOURCE=.\Options.cpp
# End Source File
# Begin Source File

SOURCE=.\OptionsDlg.cpp
# End Source File
# Begin Source File

SOURCE=.\PannerCtrl.cpp
# SUBTRACT CPP /YX /Yc /Yu
# End Source File
# Begin Source File

SOURCE=.\Player.cpp
# End Source File
# Begin Source File

SOURCE=.\PlayerInfo.cpp
# SUBTRACT CPP /YX /Yc /Yu
# End Source File
# Begin Source File

SOURCE=.\PrimarySkillsDlg.cpp
# End Source File
# Begin Source File

SOURCE=.\PrimarySkillTraits.cpp
# End Source File
# Begin Source File

SOURCE=.\Quest.cpp
# SUBTRACT CPP /YX /Yc /Yu
# End Source File
# Begin Source File

SOURCE=.\QuestGuard.cpp
# SUBTRACT CPP /YX /Yc /Yu
# End Source File
# Begin Source File

SOURCE=.\QuestGuardPropsDlg.cpp
# End Source File
# Begin Source File

SOURCE=.\QuestLocation.cpp
# SUBTRACT CPP /YX /Yc /Yu
# End Source File
# Begin Source File

SOURCE=.\QuestLocationPropsDlg.cpp
# End Source File
# Begin Source File

SOURCE=.\random_object_placer.cpp
# SUBTRACT CPP /YX /Yc /Yu
# End Source File
# Begin Source File

SOURCE=.\RandomCreatureTraits.cpp
# End Source File
# Begin Source File

SOURCE=.\RandomGeneratorPropsDlg.cpp
# End Source File
# Begin Source File

SOURCE=.\ResourcePropsGeneralPage.cpp
# End Source File
# Begin Source File

SOURCE=.\ResourcePropsSheet.cpp
# End Source File
# Begin Source File

SOURCE=.\ResourceQuantities.cpp
# End Source File
# Begin Source File

SOURCE=.\ResourceQuantitiesDlg.cpp
# SUBTRACT CPP /YX /Yc /Yu
# End Source File
# Begin Source File

SOURCE=.\RiverToolkit.cpp
# End Source File
# Begin Source File

SOURCE=.\rmg.cpp
# SUBTRACT CPP /YX /Yc /Yu
# End Source File
# Begin Source File

SOURCE=.\rmg_river.cpp
# SUBTRACT CPP /YX /Yc /Yu
# End Source File
# Begin Source File

SOURCE=.\rmg_road.cpp
# SUBTRACT CPP /YX /Yc /Yu
# End Source File
# Begin Source File

SOURCE=.\rmg_support.cpp
# SUBTRACT CPP /YX /Yc /Yu
# End Source File
# Begin Source File

SOURCE=.\rmg_terrain.cpp
# SUBTRACT CPP /YX /Yc /Yu
# End Source File
# Begin Source File

SOURCE=.\rmg_voronoi.cpp
# SUBTRACT CPP /YX /Yc /Yu
# End Source File
# Begin Source File

SOURCE=.\RoadToolkit.cpp
# End Source File
# Begin Source File

SOURCE=.\Rumor.cpp
# End Source File
# Begin Source File

SOURCE=.\ScholarPropsDlg.cpp
# End Source File
# Begin Source File

SOURCE=.\SecondarySkillsDlg.cpp
# End Source File
# Begin Source File

SOURCE=.\SeersHut.cpp
# SUBTRACT CPP /YX /Yc /Yu
# End Source File
# Begin Source File

SOURCE=.\SeersHutPropsDlg.cpp
# End Source File
# Begin Source File

SOURCE=.\SelectArtifactDlg.cpp
# End Source File
# Begin Source File

SOURCE=.\SelectHeroClassDlg.cpp
# End Source File
# Begin Source File

SOURCE=.\ShrinePropsDlg.cpp
# End Source File
# Begin Source File

SOURCE=.\SignPropsDlg.cpp
# End Source File
# Begin Source File

SOURCE=.\SkillMasteryTraits.cpp
# End Source File
# Begin Source File

SOURCE=..\Game\spelldefs.cpp
# SUBTRACT CPP /YX /Yc /Yu
# End Source File
# Begin Source File

SOURCE=.\SpellScrollPropsGeneralPage.cpp
# End Source File
# Begin Source File

SOURCE=.\SpellScrollPropsSheet.cpp
# End Source File
# Begin Source File

SOURCE=.\SpellsDlg.cpp
# End Source File
# Begin Source File

SOURCE=.\StdAfx.cpp
# ADD CPP /Yc"Editor/stdafx.h"
# End Source File
# Begin Source File

SOURCE=.\T16bppPalette.cpp
# End Source File
# Begin Source File

SOURCE=.\TeamInfo.cpp
# SUBTRACT CPP /YX /Yc /Yu
# End Source File
# Begin Source File

SOURCE=.\TerrainToolkit.cpp
# End Source File
# Begin Source File

SOURCE=.\Tile.cpp
# SUBTRACT CPP /YX /Yc /Yu
# End Source File
# Begin Source File

SOURCE=.\TileHRuler.cpp
# End Source File
# Begin Source File

SOURCE=.\TilePoint.cpp
# SUBTRACT CPP /YX /Yc /Yu
# End Source File
# Begin Source File

SOURCE=.\TileVRuler.cpp
# End Source File
# Begin Source File

SOURCE=.\TimedEvent.cpp
# End Source File
# Begin Source File

SOURCE=.\ToolkitBase.cpp
# End Source File
# Begin Source File

SOURCE=.\ToolkitWnd.cpp
# End Source File
# Begin Source File

SOURCE=.\Town.cpp
# SUBTRACT CPP /YX /Yc /Yu
# End Source File
# Begin Source File

SOURCE=.\TownPropsBuildingsPage.cpp
# End Source File
# Begin Source File

SOURCE=.\TownPropsGarrisonPage.cpp
# End Source File
# Begin Source File

SOURCE=.\TownPropsGeneralPage.cpp
# End Source File
# Begin Source File

SOURCE=.\TownPropsSheet.cpp
# End Source File
# Begin Source File

SOURCE=.\TownPropsSpellsPage.cpp
# End Source File
# Begin Source File

SOURCE=.\TownPropsTimedEventsPage.cpp
# End Source File
# Begin Source File

SOURCE=.\TownTypeTraits.cpp
# SUBTRACT CPP /YX /Yc /Yu
# End Source File
# Begin Source File

SOURCE=.\TreasurePropsGuardiansPage.cpp
# End Source File
# Begin Source File

SOURCE=.\VictoryCondition.cpp
# SUBTRACT CPP /YX /Yc /Yu
# End Source File
# Begin Source File

SOURCE=.\WitchHutPropsDlg.cpp
# End Source File
# Begin Source File

SOURCE=.\WorldDirections.cpp
# End Source File
# End Group
# End Target
# End Project

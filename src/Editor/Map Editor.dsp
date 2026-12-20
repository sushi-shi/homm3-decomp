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
# Begin Group "Header Files"

# PROP Default_Filter "h;hpp;hxx;hm;inl"
# Begin Source File

SOURCE=..\..\include\Editor\AbandonedMinePropsDlg.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\abstractfile.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\adventure_info.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\adventureobjecttype.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\advmgr.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\advmgr_objects.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\advmgr_popup.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\AfxPrivMessages.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\Army.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\ArmyDlg.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\armygrp.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\Array.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\artifact.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\artifact_type.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\ArtifactPropsGeneralPage.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\ArtifactPropsSheet.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\ArtifactsDlg.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\autoarrayptr.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\basemgr.h
# End Source File
# Begin Source File

SOURCE=..\..\include\ResourceManager\bitmap16.h
# End Source File
# Begin Source File

SOURCE=..\..\include\ResourceManager\bitmap816.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\bitset_iterator.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\BitsetIterator.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\BlackBox.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\BlackBoxPropsContentsPage.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\BlackBoxPropsGeneralPage.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\BlackBoxPropsSheet.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\byteorder.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\Clamp.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\codewarrior_prefix.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\Colors.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\common.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\conditiontype.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\const_bitset_iterator.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\creature_bank.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\creature_bank_types.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\creature_flags.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\CreatureCombo.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\creaturegenerator.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\creaturetablerows.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\creaturetype.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\creaturetype_fwd.h
# End Source File
# Begin Source File

SOURCE=..\..\include\ResourceManager\csequence.h
# End Source File
# Begin Source File

SOURCE=..\..\include\ResourceManager\csprite.h
# End Source File
# Begin Source File

SOURCE=..\..\include\ResourceManager\cspriteframe.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\DC_precompiledheaders.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\DCAttributeSelector.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\DialogTemplate.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\DIBSection.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\difficulty.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\Digits.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\EditArtifactDlg.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\EditCreatureStackDlg.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\EditQuestDlg.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\EditRewardDlg.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\EditRumorDlg.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\EditTimedEventGeneralPage.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\EditTimedEventResourcesPage.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\EditTimedEventSheet.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\EditTownEventBuildingsPage.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\EditTownEventCreaturesPage.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\EditTownEventSheet.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\EraseToolkit.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\Event.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\EventPropsGeneralPage.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\EventPropsSheet.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\events.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\exceptions.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\FindDlg.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\FlaggablePropsDlg.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\FormattedStdString.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\FormattedString.h
# End Source File
# Begin Source File

SOURCE=..\..\include\ResourceManager\gamecontext.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\GameMap.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\GameMapHeader.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\GameMapMask.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\GameObject.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\GameResource.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\gameversion.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\GarrisonPropsDlg.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\GDIObjectSelector.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\Generator.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\global.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\GUIGameObject.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\gzfile.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\gzinflatebuf.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\Hero.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\hero.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\heroclass.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\herodefs.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\heroid.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\HeroPlaceholderPropsDlg.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\HeroPropsArtifactsPage.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\HeroPropsBiographyPage.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\HeroPropsCreaturesPage.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\HeroPropsGeneralPage.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\HeroPropsPriSkillsPage.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\HeroPropsSecSkillsPage.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\HeroPropsSheet.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\HeroPropsSpellsPage.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\HeroPrototypePropsArtifactsPage.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\HeroPrototypePropsBiographyPage.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\HeroPrototypePropsGeneralPage.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\HeroPrototypePropsPriSkillsPage.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\HeroPrototypePropsSecSkillsPage.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\HeroPrototypePropsSheet.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\HeroPrototypePropsSpellsPage.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\herospec.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\herotraits.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\HolyGrailPropsDlg.h
# End Source File
# Begin Source File

SOURCE=..\..\include\ResourceManager\hsv.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\includes.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\keycolor.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\lineplacement.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\MainFrame.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\map_io.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\mapcell.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\MapDoc.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\MapEditingWnd.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\MapEditor.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\MapEditorText.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\MapEditWnd.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\mapformat.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\MapFrameWnd.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\MapObjectRef.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\MapSpecsArtifactsPage.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\MapSpecsAvailableHeroesPage.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\MapSpecsGeneralPage.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\MapSpecsLossCondPage.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\MapSpecsPlayerSpecsPage.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\MapSpecsRumorsPage.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\MapSpecsSecSkillsPage.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\MapSpecsSheet.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\MapSpecsSpellsPage.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\MapSpecsTeamsPage.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\MapSpecsTimedEventsPage.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\MapSpecsVictoryCondPage.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\MapValidation.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\MapView.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\MapViewingWnd.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\MemoryDC.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\message_record.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\MFCFileBuf.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\MiniMapWnd.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\Monster.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\MonsterPropsGeneralPage.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\MonsterPropsSheet.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\MonsterPropsTreasurePage.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\NewMapDlg.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\ObjectHelp.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\objectmask.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\ObjectPaletteWnd.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\ObjectSpecializations.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\ObjectSprites.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\objecttype.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\ObjectTypeTable.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\objnames.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\ObstacleToolkit.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\Options.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\OptionsDlg.h
# End Source File
# Begin Source File

SOURCE=..\..\include\ResourceManager\palette.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\PannerCtrl.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\platform.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\Player.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\playercount.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\Point.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\primaryskill.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\PrimarySkillsDlg.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\progress_bar.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\Quest.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\QuestGuard.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\QuestGuardPropsDlg.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\QuestLocation.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\QuestLocationPropsDlg.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\questtype.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\random_object_placer.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\RandomGeneratorPropsDlg.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\RawStream.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\RawStream.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\RawStreamValue.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\RawStreamWriteValue.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\RefCountingPtr.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\resource.h
# End Source File
# Begin Source File

SOURCE=..\..\include\ResourceManager\resource.h
# End Source File
# Begin Source File

SOURCE=..\..\include\ResourceManager\resourcemanager.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\ResourcePropsGeneralPage.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\ResourcePropsSheet.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\resourceptr.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\ResourceQuantities.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\ResourceQuantitiesDlg.h
# End Source File
# Begin Source File

SOURCE=..\..\include\ResourceManager\resrce.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\retailobjecttype.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\RiverToolkit.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\rmg.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\rmg_point.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\rmg_request.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\rmg_terrain.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\RoadToolkit.h
# End Source File
# Begin Source File

SOURCE=..\..\include\ResourceManager\sample.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\ScholarPropsDlg.h
# End Source File
# Begin Source File

SOURCE=..\..\include\ResourceManager\screen.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\secondaryskill.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\SecondarySkillsDlg.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\seerrewardtype.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\SeersHut.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\SeersHutPropsDlg.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\SelectArtifactDlg.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\SelectHeroClassDlg.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\ShrinePropsDlg.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\SignPropsDlg.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\spell_type.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\spelldefs.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\spelleffect_flags.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\spelleffect_type.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\spellschool.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\SpellScrollPropsGeneralPage.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\SpellScrollPropsSheet.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\SpellsDlg.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\sskilltraits.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\stdafx.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\StringUtil.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\struct.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\T16bppBitmap.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\T16bppPalette.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\terrain.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\terrain_type.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\terrainmask.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\terrainplacement.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\TerrainToolkit.h
# End Source File
# Begin Source File

SOURCE=..\..\include\ResourceManager\textresource.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\Tile.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\TileHRuler.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\TilePoint.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\TileVRuler.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\TimedEvent.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\ToolkitBase.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\ToolkitWnd.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\Town.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\town.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\town_type.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\TownPropsBuildingsPage.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\TownPropsGarrisonPage.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\TownPropsGeneralPage.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\TownPropsSheet.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\TownPropsSpellsPage.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\TownPropsTimedEventsPage.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\TreasurePropsGuardiansPage.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\Uncopyable.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\UniqueSet.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\va.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\VictoryCondition.h
# End Source File
# Begin Source File

SOURCE=..\..\include\ResourceManager\videogamestate.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\window.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\WitchHutPropsDlg.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\WorldDirections.h
# End Source File
# End Group
# Begin Group "Resource Files"

# PROP Default_Filter "ico;cur;bmp;dlg;rc2;rct;bin;rgs;gif;jpg;jpeg;jpe"
# End Group
# End Target
# End Project

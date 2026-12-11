# Microsoft Developer Studio Project File - Name="Campaign Editor" - Package Owner=<4>
# Microsoft Developer Studio Generated Build File, Format Version 6.00
# ** DO NOT EDIT **

# Reconstructed by `homm3 projects write` (homm3.projects) from the build's unit
# manifests and the recovered retail link lines. Not the original file:
# docs/reference/vc6-projects.md says what is evidenced and what is convention.

# TARGTYPE "Win32 (x86) Application" 0x0101

CFG=Campaign Editor - Win32 Release
!MESSAGE This is not a valid makefile. To build this project using NMAKE,
!MESSAGE use the Export Makefile command and run
!MESSAGE 
!MESSAGE NMAKE /f "Campaign Editor.mak".
!MESSAGE 
!MESSAGE You can specify a configuration when running NMAKE
!MESSAGE by defining the macro CFG on the command line. For example:
!MESSAGE 
!MESSAGE NMAKE /f "Campaign Editor.mak" CFG="Campaign Editor - Win32 Release"
!MESSAGE 
!MESSAGE Possible choices for configuration are:
!MESSAGE 
!MESSAGE "Campaign Editor - Win32 Release" (based on "Win32 (x86) Application")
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
# ADD BASE CPP /nologo /MT /GR /GX /O2 /Op /I "..\..\build\mfc-sp3\include" /I "..\..\build\homm3-toolchain-vc6-sp3\msvc\mfc\INCLUDE" /I "..\..\include\Game" /I "..\..\include\ResourceManager" /I "..\..\include\Editor" /I "..\..\include" /I "..\..\vendor\victor-4.11" /I "..\..\vendor\bink-0.5a\include" /I "..\..\vendor\ifc-2.0.3\include" /I "..\..\vendor\miles-5.0e\include" /I "..\..\vendor\smacker-3.2h\include" /I "..\..\vendor\zlib-1.1.3" /D "NDEBUG" /D "_WINDOWS" /D "_MBCS" /Yu"CampaignEditor/stdafx.h" /c
# ADD CPP /nologo /MT /GR /GX /O2 /Op /I "..\..\build\mfc-sp3\include" /I "..\..\build\homm3-toolchain-vc6-sp3\msvc\mfc\INCLUDE" /I "..\..\include\Game" /I "..\..\include\ResourceManager" /I "..\..\include\Editor" /I "..\..\include" /I "..\..\vendor\victor-4.11" /I "..\..\vendor\bink-0.5a\include" /I "..\..\vendor\ifc-2.0.3\include" /I "..\..\vendor\miles-5.0e\include" /I "..\..\vendor\smacker-3.2h\include" /I "..\..\vendor\zlib-1.1.3" /D "NDEBUG" /D "_WINDOWS" /D "_MBCS" /Yu"CampaignEditor/stdafx.h" /c
LINK32=link.exe
# ADD BASE LINK32 nafxcw.lib version.lib victor.lib zlib.lib /nologo /subsystem:windows /machine:I386 /nodefaultlib:"LIBC" /out:"Release/h3ccmped.exe" /libpath:"..\..\build\h3ccmped\exe" /libpath:"..\..\build\mfc-sp3\lib" /opt:ref
# ADD LINK32 nafxcw.lib version.lib victor.lib zlib.lib /nologo /subsystem:windows /machine:I386 /nodefaultlib:"LIBC" /out:"Release/h3ccmped.exe" /libpath:"..\..\build\h3ccmped\exe" /libpath:"..\..\build\mfc-sp3\lib" /opt:ref
# Begin Target

# Name "Campaign Editor - Win32 Release"
# Begin Group "Source Files"

# PROP Default_Filter "cpp;c;cxx;rc;def;r;odl;idl;hpj;bat"
# Begin Source File

SOURCE=..\Editor\Army.cpp
# SUBTRACT CPP /YX /Yc /Yu
# End Source File
# Begin Source File

SOURCE=..\Game\artifact.cpp
# SUBTRACT CPP /YX /Yc /Yu
# End Source File
# Begin Source File

SOURCE=.\Campaign.cpp
# SUBTRACT CPP /YX /Yc /Yu
# End Source File
# Begin Source File

SOURCE=.\CampaignDoc.cpp
# End Source File
# Begin Source File

SOURCE=.\CampaignEditor.cpp
# End Source File
# Begin Source File

SOURCE=.\CampaignEditor.rc
# End Source File
# Begin Source File

SOURCE=.\CampaignEditorText.cpp
# SUBTRACT CPP /YX /Yc /Yu
# End Source File
# Begin Source File

SOURCE=..\Game\campaignmap.cpp
# SUBTRACT CPP /YX /Yc /Yu
# End Source File
# Begin Source File

SOURCE=.\CampaignMapWnd.cpp
# End Source File
# Begin Source File

SOURCE=..\Game\campaignmovie.cpp
# SUBTRACT CPP /YX /Yc /Yu
# End Source File
# Begin Source File

SOURCE=..\Game\campaignmusic.cpp
# SUBTRACT CPP /YX /Yc /Yu
# End Source File
# Begin Source File

SOURCE=.\CampaignPropsDlg.cpp
# End Source File
# Begin Source File

SOURCE=.\CampaignView.cpp
# End Source File
# Begin Source File

SOURCE=..\Game\creaturetype.cpp
# SUBTRACT CPP /YX /Yc /Yu
# End Source File
# Begin Source File

SOURCE=..\Editor\DIBSection.cpp
# SUBTRACT CPP /YX /Yc /Yu
# End Source File
# Begin Source File

SOURCE=.\EditCrossoverScenarioOptionDlg.cpp
# End Source File
# Begin Source File

SOURCE=.\EditStartingBonusDlg.cpp
# End Source File
# Begin Source File

SOURCE=.\EditStartingHeroOptionDlg.cpp
# End Source File
# Begin Source File

SOURCE=..\Game\error.cpp
# SUBTRACT CPP /YX /Yc /Yu
# End Source File
# Begin Source File

SOURCE=.\GameMapHeader.cpp
# End Source File
# Begin Source File

SOURCE=..\Editor\GameResource.cpp
# SUBTRACT CPP /YX /Yc /Yu
# End Source File
# Begin Source File

SOURCE=..\Game\gzinflatebuf.cpp
# ADD CPP /Gr
# SUBTRACT CPP /YX /Yc /Yu
# End Source File
# Begin Source File

SOURCE=..\Game\herodefs.cpp
# SUBTRACT CPP /YX /Yc /Yu
# End Source File
# Begin Source File

SOURCE=.\MainFrame.cpp
# End Source File
# Begin Source File

SOURCE=..\Editor\MapFileVersion.cpp
# SUBTRACT CPP /YX /Yc /Yu
# End Source File
# Begin Source File

SOURCE=..\Editor\MemoryDC.cpp
# ADD CPP /Yu"Editor/stdafx.h" /FpCampaignEditor_stdafx.pch
# End Source File
# Begin Source File

SOURCE=..\Editor\MFCFileBuf.cpp
# SUBTRACT CPP /YX /Yc /Yu
# End Source File
# Begin Source File

SOURCE=.\NewCampaignDlg.cpp
# End Source File
# Begin Source File

SOURCE=..\Editor\Player.cpp
# SUBTRACT CPP /YX /Yc /Yu
# End Source File
# Begin Source File

SOURCE=..\Editor\PrimarySkillTraits.cpp
# SUBTRACT CPP /YX /Yc /Yu
# End Source File
# Begin Source File

SOURCE=.\ScenarioPropsCrossoverPage.cpp
# End Source File
# Begin Source File

SOURCE=.\ScenarioPropsGeneralPage.cpp
# End Source File
# Begin Source File

SOURCE=.\ScenarioPropsProloguePage.cpp
# End Source File
# Begin Source File

SOURCE=.\ScenarioPropsSheet.cpp
# End Source File
# Begin Source File

SOURCE=.\ScenarioPropsStartingOptionsPage.cpp
# End Source File
# Begin Source File

SOURCE=..\Editor\SkillMasteryTraits.cpp
# SUBTRACT CPP /YX /Yc /Yu
# End Source File
# Begin Source File

SOURCE=..\Game\spelldefs.cpp
# SUBTRACT CPP /YX /Yc /Yu
# End Source File
# Begin Source File

SOURCE=.\StdAfx.cpp
# ADD CPP /Yc"CampaignEditor/stdafx.h"
# End Source File
# Begin Source File

SOURCE=..\Editor\T16bppPalette.cpp
# SUBTRACT CPP /YX /Yc /Yu
# End Source File
# Begin Source File

SOURCE=..\Editor\TownTypeTraits.cpp
# SUBTRACT CPP /YX /Yc /Yu
# End Source File
# End Group
# End Target
# End Project

# Microsoft Developer Studio Project File - Name="Heroes3" - Package Owner=<4>
# Microsoft Developer Studio Generated Build File, Format Version 6.00
# ** DO NOT EDIT **

# Reconstructed by `homm3 projects write` (homm3.projects) from the build's unit
# manifests and the recovered retail link lines. Not the original file:
# docs/reference/vc6-projects.md says what is evidenced and what is convention.

# TARGTYPE "Win32 (x86) Application" 0x0101

CFG=Heroes3 - Win32 Release
!MESSAGE This is not a valid makefile. To build this project using NMAKE,
!MESSAGE use the Export Makefile command and run
!MESSAGE 
!MESSAGE NMAKE /f "Heroes3.mak".
!MESSAGE 
!MESSAGE You can specify a configuration when running NMAKE
!MESSAGE by defining the macro CFG on the command line. For example:
!MESSAGE 
!MESSAGE NMAKE /f "Heroes3.mak" CFG="Heroes3 - Win32 Release"
!MESSAGE 
!MESSAGE Possible choices for configuration are:
!MESSAGE 
!MESSAGE "Heroes3 - Win32 Release" (based on "Win32 (x86) Application")
!MESSAGE 

# Begin Project
# PROP AllowPerConfigDependencies 0
# PROP Scc_ProjName ""
# PROP Scc_LocalPath ""
CPP=cl.exe
RSC=rc.exe
# PROP BASE Use_MFC 0
# PROP BASE Use_Debug_Libraries 0
# PROP BASE Output_Dir "Release"
# PROP BASE Intermediate_Dir "Release"
# PROP BASE Target_Dir ""
# PROP Use_MFC 0
# PROP Use_Debug_Libraries 0
# PROP Output_Dir "Release"
# PROP Intermediate_Dir "Release"
# PROP Target_Dir ""
# ADD BASE CPP /nologo /Gr /MT /GX /O2 /Ob2 /Oy- /Op /I "..\..\include\Game" /I "..\..\include\ResourceManager" /I "..\..\include\Editor" /I "..\..\include" /I "..\..\vendor\victor-4.12" /I "..\..\vendor\bink-0.5a\include" /I "..\..\vendor\ifc-2.0.3\include" /I "..\..\vendor\miles-5.0e\include" /I "..\..\vendor\smacker-3.2h\include" /I "..\..\vendor\zlib-1.1.3" /D "NDEBUG" /D "_WINDOWS" /FI"new" /c
# ADD CPP /nologo /Gr /MT /GX /O2 /Ob2 /Oy- /Op /I "..\..\include\Game" /I "..\..\include\ResourceManager" /I "..\..\include\Editor" /I "..\..\include" /I "..\..\vendor\victor-4.12" /I "..\..\vendor\bink-0.5a\include" /I "..\..\vendor\ifc-2.0.3\include" /I "..\..\vendor\miles-5.0e\include" /I "..\..\vendor\smacker-3.2h\include" /I "..\..\vendor\zlib-1.1.3" /D "NDEBUG" /D "_WINDOWS" /FI"new" /c
LINK32=link.exe
# ADD BASE LINK32 version.lib winmm.lib mss32.lib smackw32.lib ddraw.lib wsock32.lib kernel32.lib user32.lib gdi32.lib winspool.lib comdlg32.lib advapi32.lib shell32.lib ole32.lib oleaut32.lib uuid.lib odbc32.lib odbccp32.lib binkw32.lib ifc20.lib dxguid.lib victor.lib zlib.lib /nologo /subsystem:windows /machine:I386 /nodefaultlib:"LIBC" /libpath:"..\..\build\exe" /libpath:"..\..\build\exe\imports" /opt:ref
# ADD LINK32 version.lib winmm.lib mss32.lib smackw32.lib ddraw.lib wsock32.lib kernel32.lib user32.lib gdi32.lib winspool.lib comdlg32.lib advapi32.lib shell32.lib ole32.lib oleaut32.lib uuid.lib odbc32.lib odbccp32.lib binkw32.lib ifc20.lib dxguid.lib victor.lib zlib.lib /nologo /subsystem:windows /machine:I386 /nodefaultlib:"LIBC" /libpath:"..\..\build\exe" /libpath:"..\..\build\exe\imports" /opt:ref
# Begin Target

# Name "Heroes3 - Win32 Release"
# Begin Group "Source Files"

# PROP Default_Filter "cpp;c;cxx;rc;def;r;odl;idl;hpj;bat"
# Begin Source File

SOURCE=.\adventuremapwindow.cpp
# End Source File
# Begin Source File

SOURCE=.\adventureoptionswindow.cpp
# End Source File
# Begin Source File

SOURCE=.\advmgr.cpp
# End Source File
# Begin Source File

SOURCE=.\advspells.cpp
# End Source File
# Begin Source File

SOURCE=.\ai.cpp
# End Source File
# Begin Source File

SOURCE=.\ai_combat.cpp
# End Source File
# Begin Source File

SOURCE=.\ai_player.cpp
# End Source File
# Begin Source File

SOURCE=.\ai_tactical.cpp
# End Source File
# Begin Source File

SOURCE=.\army.cpp
# End Source File
# Begin Source File

SOURCE=.\armygrp.cpp
# End Source File
# Begin Source File

SOURCE=.\artifact.cpp
# End Source File
# Begin Source File

SOURCE=.\basemgr.cpp
# End Source File
# Begin Source File

SOURCE=.\binkmanager.cpp
# End Source File
# Begin Source File

SOURCE=..\ResourceManager\bitmap16.cpp
# ADD CPP /FI"string"
# End Source File
# Begin Source File

SOURCE=..\ResourceManager\bitmap24.cpp
# ADD CPP /FI"string"
# End Source File
# Begin Source File

SOURCE=.\bitmap8.cpp
# End Source File
# Begin Source File

SOURCE=..\ResourceManager\bitmap816.cpp
# ADD CPP /FI"string"
# End Source File
# Begin Source File

SOURCE=.\border.cpp
# End Source File
# Begin Source File

SOURCE=.\bottomviewsubwindow.cpp
# End Source File
# Begin Source File

SOURCE=.\button.cpp
# End Source File
# Begin Source File

SOURCE=.\campaign.cpp
# End Source File
# Begin Source File

SOURCE=.\campaignbrief.cpp
# End Source File
# Begin Source File

SOURCE=.\campaignmap.cpp
# End Source File
# Begin Source File

SOURCE=.\campaignmovie.cpp
# End Source File
# Begin Source File

SOURCE=.\campaignmusic.cpp
# End Source File
# Begin Source File

SOURCE=.\campaignwindow.cpp
# End Source File
# Begin Source File

SOURCE=.\castle.cpp
# End Source File
# Begin Source File

SOURCE=.\cmbtmgr.cpp
# End Source File
# Begin Source File

SOURCE=.\combatcontrolsubwindow.cpp
# End Source File
# Begin Source File

SOURCE=.\combatoptionswindow.cpp
# End Source File
# Begin Source File

SOURCE=.\combatresultswindow.cpp
# End Source File
# Begin Source File

SOURCE=.\combatwindow.cpp
# End Source File
# Begin Source File

SOURCE=.\command.cpp
# End Source File
# Begin Source File

SOURCE=.\creature_bank.cpp
# End Source File
# Begin Source File

SOURCE=.\creaturetype.cpp
# End Source File
# Begin Source File

SOURCE=..\ResourceManager\csequence.cpp
# ADD CPP /FI"string"
# End Source File
# Begin Source File

SOURCE=..\ResourceManager\csprite.cpp
# ADD CPP /FI"string"
# End Source File
# Begin Source File

SOURCE=..\ResourceManager\cspriteframe.cpp
# End Source File
# Begin Source File

SOURCE=.\cursor.cpp
# End Source File
# Begin Source File

SOURCE=.\customcampaign.cpp
# End Source File
# Begin Source File

SOURCE=.\customcampaignwindow.cpp
# End Source File
# Begin Source File

SOURCE=.\dialogbox.cpp
# End Source File
# Begin Source File

SOURCE=.\diff.cpp
# End Source File
# Begin Source File

SOURCE=.\dimensiondoorwindow.cpp
# End Source File
# Begin Source File

SOURCE=.\dpnetwin.cpp
# End Source File
# Begin Source File

SOURCE=.\drawing.cpp
# End Source File
# Begin Source File

SOURCE=.\dxplay.cpp
# End Source File
# Begin Source File

SOURCE=.\error.cpp
# End Source File
# Begin Source File

SOURCE=.\event_record.cpp
# End Source File
# Begin Source File

SOURCE=.\events.cpp
# End Source File
# Begin Source File

SOURCE=.\exec.cpp
# End Source File
# Begin Source File

SOURCE=.\findpath.cpp
# End Source File
# Begin Source File

SOURCE=.\fly.cpp
# End Source File
# Begin Source File

SOURCE=..\ResourceManager\font.cpp
# ADD CPP /FI"string"
# End Source File
# Begin Source File

SOURCE=.\forcefeedback.cpp
# End Source File
# Begin Source File

SOURCE=.\game.cpp
# End Source File
# Begin Source File

SOURCE=..\ResourceManager\gamecontext.cpp
# End Source File
# Begin Source File

SOURCE=.\gametypewindow.cpp
# End Source File
# Begin Source File

SOURCE=..\ResourceManager\genericresource.cpp
# ADD CPP /FI"string"
# End Source File
# Begin Source File

SOURCE=.\global.cpp
# End Source File
# Begin Source File

SOURCE=.\gzfile.cpp
# End Source File
# Begin Source File

SOURCE=.\gzinflatebuf.cpp
# End Source File
# Begin Source File

SOURCE=.\hero.cpp
# End Source File
# Begin Source File

SOURCE=.\herodefs.cpp
# End Source File
# Begin Source File

SOURCE=.\heroes3.rc
# End Source File
# Begin Source File

SOURCE=.\hexcell.cpp
# End Source File
# Begin Source File

SOURCE=.\hillfortwindow.cpp
# End Source File
# Begin Source File

SOURCE=.\hiscore.cpp
# End Source File
# Begin Source File

SOURCE=.\iconwdgt.cpp
# End Source File
# Begin Source File

SOURCE=.\initialize.cpp
# End Source File
# Begin Source File

SOURCE=.\inputmgr.cpp
# End Source File
# Begin Source File

SOURCE=.\kb.cpp
# End Source File
# Begin Source File

SOURCE=.\kbwin.cpp
# End Source File
# Begin Source File

SOURCE=.\levelupwindow.cpp
# End Source File
# Begin Source File

SOURCE=..\ResourceManager\lodfile.cpp
# End Source File
# Begin Source File

SOURCE=.\mainmenu.cpp
# End Source File
# Begin Source File

SOURCE=.\mapcell.cpp
# End Source File
# Begin Source File

SOURCE=.\misc.cpp
# End Source File
# Begin Source File

SOURCE=.\monframeinfo.cpp
# End Source File
# Begin Source File

SOURCE=.\mousemgr.cpp
# End Source File
# Begin Source File

SOURCE=.\multiplayerwindow.cpp
# End Source File
# Begin Source File

SOURCE=.\netmsg.cpp
# End Source File
# Begin Source File

SOURCE=.\newgame.cpp
# End Source File
# Begin Source File

SOURCE=..\Editor\objecttype.cpp
# ADD CPP /YX
# End Source File
# Begin Source File

SOURCE=.\objnames.cpp
# End Source File
# Begin Source File

SOURCE=.\overview.cpp
# End Source File
# Begin Source File

SOURCE=..\ResourceManager\palette.cpp
# ADD CPP /FI"string"
# End Source File
# Begin Source File

SOURCE=.\path.cpp
# End Source File
# Begin Source File

SOURCE=.\philai.cpp
# End Source File
# Begin Source File

SOURCE=.\playvideo.cpp
# End Source File
# Begin Source File

SOURCE=.\puzzlewindow.cpp
# End Source File
# Begin Source File

SOURCE=.\questlogwindow.cpp
# End Source File
# Begin Source File

SOURCE=.\quickherowindow.cpp
# End Source File
# Begin Source File

SOURCE=.\quickinfowindow.cpp
# End Source File
# Begin Source File

SOURCE=.\quicktownwindow.cpp
# End Source File
# Begin Source File

SOURCE=..\Editor\random_object_placer.cpp
# End Source File
# Begin Source File

SOURCE=.\recruit.cpp
# End Source File
# Begin Source File

SOURCE=.\remote.cpp
# End Source File
# Begin Source File

SOURCE=..\ResourceManager\resource.cpp
# ADD CPP /FI"string"
# End Source File
# Begin Source File

SOURCE=.\resourcedisplay.cpp
# End Source File
# Begin Source File

SOURCE=..\ResourceManager\resourcemanager.cpp
# End Source File
# Begin Source File

SOURCE=..\Editor\rmg.cpp
# ADD CPP /YX
# End Source File
# Begin Source File

SOURCE=..\Editor\rmg_river.cpp
# ADD CPP /YX
# End Source File
# Begin Source File

SOURCE=..\Editor\rmg_road.cpp
# ADD CPP /YX
# End Source File
# Begin Source File

SOURCE=..\Editor\rmg_support.cpp
# End Source File
# Begin Source File

SOURCE=..\Editor\rmg_terrain.cpp
# ADD CPP /YX
# End Source File
# Begin Source File

SOURCE=..\Editor\rmg_voronoi.cpp
# ADD CPP /YX
# End Source File
# Begin Source File

SOURCE=.\sacrifice_window.cpp
# End Source File
# Begin Source File

SOURCE=..\ResourceManager\sample.cpp
# ADD CPP /FI"string"
# End Source File
# Begin Source File

SOURCE=.\scenarioinfo.cpp
# End Source File
# Begin Source File

SOURCE=.\search.cpp
# End Source File
# Begin Source File

SOURCE=.\seerhut.cpp
# End Source File
# Begin Source File

SOURCE=.\seerhuttext.cpp
# End Source File
# Begin Source File

SOURCE=.\singleselectionpopups.cpp
# End Source File
# Begin Source File

SOURCE=.\singleselectionwindow.cpp
# End Source File
# Begin Source File

SOURCE=.\slider.cpp
# End Source File
# Begin Source File

SOURCE=.\smackmgr.cpp
# End Source File
# Begin Source File

SOURCE=.\soundmgr.cpp
# End Source File
# Begin Source File

SOURCE=.\spellbookwindow.cpp
# End Source File
# Begin Source File

SOURCE=.\spelldefs.cpp
# End Source File
# Begin Source File

SOURCE=.\spells.cpp
# End Source File
# Begin Source File

SOURCE=.\strip.cpp
# End Source File
# Begin Source File

SOURCE=.\subwindow.cpp
# End Source File
# Begin Source File

SOURCE=.\swapmgr.cpp
# End Source File
# Begin Source File

SOURCE=.\systemoptionswindow.cpp
# End Source File
# Begin Source File

SOURCE=.\text.cpp
# End Source File
# Begin Source File

SOURCE=.\textntry.cpp
# End Source File
# Begin Source File

SOURCE=..\ResourceManager\textresource.cpp
# End Source File
# Begin Source File

SOURCE=.\textscroller.cpp
# End Source File
# Begin Source File

SOURCE=.\textwdgt.cpp
# End Source File
# Begin Source File

SOURCE=.\tiles.cpp
# End Source File
# Begin Source File

SOURCE=.\town.cpp
# End Source File
# Begin Source File

SOURCE=.\towngatewindow.cpp
# End Source File
# Begin Source File

SOURCE=.\townmgr.cpp
# End Source File
# Begin Source File

SOURCE=.\tradpost.cpp
# End Source File
# Begin Source File

SOURCE=.\u2dvers.cpp
# End Source File
# Begin Source File

SOURCE=.\university_window.cpp
# End Source File
# Begin Source File

SOURCE=.\unnamed_59b2c0.cpp
# End Source File
# Begin Source File

SOURCE=.\victorylossconditions.cpp
# End Source File
# Begin Source File

SOURCE=.\viewarmywindow.cpp
# End Source File
# Begin Source File

SOURCE=.\viewwrld.cpp
# End Source File
# Begin Source File

SOURCE=.\widget.cpp
# End Source File
# Begin Source File

SOURCE=.\window.cpp
# End Source File
# Begin Source File

SOURCE=.\winfile.cpp
# End Source File
# Begin Source File

SOURCE=.\wingraph.cpp
# End Source File
# Begin Source File

SOURCE=.\winmgr.cpp
# End Source File
# End Group
# End Target
# End Project

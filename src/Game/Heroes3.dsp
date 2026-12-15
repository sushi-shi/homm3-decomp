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
# ADD BASE CPP /nologo /Gr /MT /GX /O2 /Ob2 /Oy- /Op /I "..\..\include\Game" /I "..\..\include\ResourceManager" /I "..\..\include\Editor" /I "..\..\include" /I "..\..\vendor\victor-4.11" /I "..\..\vendor\bink-0.5a\include" /I "..\..\vendor\ifc-2.0.3\include" /I "..\..\vendor\miles-5.0e\include" /I "..\..\vendor\smacker-3.2h\include" /I "..\..\vendor\zlib-1.1.3" /D "NDEBUG" /D "_WINDOWS" /FI"new" /c
# ADD CPP /nologo /Gr /MT /GX /O2 /Ob2 /Oy- /Op /I "..\..\include\Game" /I "..\..\include\ResourceManager" /I "..\..\include\Editor" /I "..\..\include" /I "..\..\vendor\victor-4.11" /I "..\..\vendor\bink-0.5a\include" /I "..\..\vendor\ifc-2.0.3\include" /I "..\..\vendor\miles-5.0e\include" /I "..\..\vendor\smacker-3.2h\include" /I "..\..\vendor\zlib-1.1.3" /D "NDEBUG" /D "_WINDOWS" /FI"new" /c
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
# ADD CPP /FI"string" /FI"iostream.h"
# End Source File
# Begin Source File

SOURCE=..\ResourceManager\bitmap24.cpp
# ADD CPP /FI"string" /FI"iostream.h"
# End Source File
# Begin Source File

SOURCE=.\bitmap8.cpp
# End Source File
# Begin Source File

SOURCE=..\ResourceManager\bitmap816.cpp
# ADD CPP /FI"string" /FI"iostream.h"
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
# ADD CPP /FI"string" /FI"iostream.h"
# End Source File
# Begin Source File

SOURCE=..\ResourceManager\csprite.cpp
# ADD CPP /FI"string" /FI"iostream.h"
# End Source File
# Begin Source File

SOURCE=..\ResourceManager\cspriteframe.cpp
# ADD CPP /FI"string" /FI"iostream.h" /YX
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
# ADD CPP /FI"string" /FI"iostream.h" /YX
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
# ADD CPP /FI"string" /FI"iostream.h"
# End Source File
# Begin Source File

SOURCE=.\forcefeedback.cpp
# ADD CPP /FI"string" /FI"iostream.h"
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
# ADD CPP /FI"string" /FI"iostream.h"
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
# ADD CPP /FI"string" /FI"iostream.h"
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

SOURCE=..\ResourceManager\hzkfont.cpp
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
# ADD CPP /YX
# End Source File
# Begin Source File

SOURCE=.\overview.cpp
# End Source File
# Begin Source File

SOURCE=..\ResourceManager\palette.cpp
# ADD CPP /FI"string" /FI"iostream.h"
# End Source File
# Begin Source File

SOURCE=.\path.cpp
# End Source File
# Begin Source File

SOURCE=.\philai.cpp
# End Source File
# Begin Source File

SOURCE=.\profile.cpp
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
# ADD CPP /YX
# End Source File
# Begin Source File

SOURCE=.\recruit.cpp
# End Source File
# Begin Source File

SOURCE=.\remote.cpp
# End Source File
# Begin Source File

SOURCE=..\ResourceManager\resource.cpp
# ADD CPP /FI"string" /FI"iostream.h"
# End Source File
# Begin Source File

SOURCE=.\resourcedisplay.cpp
# End Source File
# Begin Source File

SOURCE=..\ResourceManager\resourcemanager.cpp
# ADD CPP /YX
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
# ADD CPP /FI"string" /FI"iostream.h"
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
# Begin Group "Header Files"

# PROP Default_Filter "h;hpp;hxx;hm;inl"
# Begin Source File

SOURCE=..\..\include\Game\abstractfile.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\adventure_info.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\adventuremapwindow.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\adventureobjecttype.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\adventureoptionswindow.h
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

SOURCE=..\..\include\Game\advspells.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\ai.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\ai_combat.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\ai_creature_value.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\ai_player.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\ai_spellvalue.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\ai_tactical.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\army.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\armygrp.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\armygrp_split.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\array.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\artifact.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\artifact_type.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\autoarrayptr.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\basemgr.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\binkmanager.h
# End Source File
# Begin Source File

SOURCE=..\..\include\ResourceManager\bitmap16.h
# End Source File
# Begin Source File

SOURCE=..\..\include\ResourceManager\bitmap24.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\bitmap8.h
# End Source File
# Begin Source File

SOURCE=..\..\include\ResourceManager\bitmap816.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\bitset_iterator.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\border.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\bottomviewsubwindow.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\buildinginfo.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\button.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\campaign.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\campaignbrief.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\campaignmap.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\campaignmovie.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\campaignmusic.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\campaignwindow.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\castle.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\cmbtmgr.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\codewarrior_prefix.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\combatcontrolsubwindow.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\combatoptionswindow.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\combatresultswindow.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\combatwindow.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\combatwindowchatedit.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\command.h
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

SOURCE=..\..\include\Game\creaturegenerator4.h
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

SOURCE=..\..\include\Game\crt_process.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\crt_stdio.h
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

SOURCE=..\..\include\Game\cursor.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\customcampaign.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\customcampaign_legacy.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\customcampaignwindow.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\DC_precompiledheaders.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\dialogbox.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\diff.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\dimensiondoorwindow.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\domains.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\dplaycaps.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\drawing.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\dxplay.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\dxplay_com.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\event_record.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\events.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\exceptions.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\exec.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\findpath.h
# End Source File
# Begin Source File

SOURCE=..\..\include\ResourceManager\font.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\forcefeedback.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\game.h
# End Source File
# Begin Source File

SOURCE=..\..\include\ResourceManager\gamecontext.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\gametypewindow.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\gameversion.h
# End Source File
# Begin Source File

SOURCE=..\..\include\ResourceManager\genericresource.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\global.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\gzfile.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\gzinflatebuf.h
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

SOURCE=..\..\include\Game\herospec.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\herotraits.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\hexcell.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\hillfortwindow.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\hiscore.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\homm3_bool.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\homm3_int.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\homm3_limit.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\homm3_quotient.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\hotseat.h
# End Source File
# Begin Source File

SOURCE=..\..\include\ResourceManager\hsv.h
# End Source File
# Begin Source File

SOURCE=..\..\include\ResourceManager\hzkfont.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\iconwdgt.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\includes.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\initialize.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\inputmgr.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\kb.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\kbwin.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\keycolor.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\levelupwindow.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\lineplacement.h
# End Source File
# Begin Source File

SOURCE=..\..\include\ResourceManager\lodfile.h
# End Source File
# Begin Source File

SOURCE=..\..\include\ResourceManager\log.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\magicterrain.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\mainmenu.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\map_io.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\mapcell.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\message.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\message_record.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\misc.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\monframeinfo.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\mousemgr.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\multiplayerwindow.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\netgame.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\netmsg.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\netplayer.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\newgame.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\objectmask.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\objecttype.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\objnames.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\overview.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\ownership.h
# End Source File
# Begin Source File

SOURCE=..\..\include\ResourceManager\palette.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\path.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\philai.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\platform.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\platform_file_time.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\playercount.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\Point.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\prefs.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\primaryskill.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\profile.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\progress_bar.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\puzzlewindow.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\quest.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\questlogwindow.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\questtype.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\quickherowindow.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\quickinfowindow.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\quicktownwindow.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\random_object_placer.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\RawStream.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\RawStreamValue.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\recruit.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\remote.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\remotedlg.h
# End Source File
# Begin Source File

SOURCE=..\..\include\ResourceManager\resource.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\resourcedisplay.h
# End Source File
# Begin Source File

SOURCE=..\..\include\ResourceManager\resourcemanager.h
# End Source File
# Begin Source File

SOURCE=..\..\include\ResourceManager\resourcemanager_archive.h
# End Source File
# Begin Source File

SOURCE=..\..\include\ResourceManager\resourcemanager_sprite_headers.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\resourceptr.h
# End Source File
# Begin Source File

SOURCE=..\..\include\ResourceManager\resrce.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\retailobjecttype.h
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

SOURCE=..\..\include\Editor\rmg_terrain_tile.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\sacrifice_window.h
# End Source File
# Begin Source File

SOURCE=..\..\include\ResourceManager\sample.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\savegame.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\scenarioinfo.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\secondaryskill.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\seerhut.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\seerhuttext.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\seerrewardtype.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\singleselectionpopups.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\singleselectionwindow.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\slider.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\smackmgr.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\soundmgr.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\spell_type.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\spellbookwindow.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\spelldefs.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\spelleffect_type.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\spells.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\spellschool.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\sskilltraits.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\strip.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\struct.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\subwindow.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\swapmgr.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\systemoptionswindow.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\terrain.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\terrain_type.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\terrainplacement.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\text.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\textntry.h
# End Source File
# Begin Source File

SOURCE=..\..\include\ResourceManager\textresource.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\textscroller.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\textwdgt.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\TilePoint.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\timer.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\town.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\town_type.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\towngatewindow.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\townmgr.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\townmgr_globals.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\tradpost.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\turn_update_msg.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\u2dvers.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\Uncopyable.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Editor\UniqueSet.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\university_window.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\va.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\victorylossconditions.h
# End Source File
# Begin Source File

SOURCE=..\..\include\ResourceManager\videogamestate.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\viewarmywindow.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\viewwrld.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\widget.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\window.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\winfile.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\wingraph.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\winmgr.h
# End Source File
# Begin Source File

SOURCE=..\..\include\Game\winmm_thunks.h
# End Source File
# End Group
# Begin Group "Resource Files"

# PROP Default_Filter "ico;cur;bmp;dlg;rc2;rct;bin;rgs;gif;jpg;jpeg;jpe"
# End Group
# End Target
# End Project

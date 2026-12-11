# Microsoft Developer Studio Project File - Name="ResourceManager" - Package Owner=<4>
# Microsoft Developer Studio Generated Build File, Format Version 6.00
# ** DO NOT EDIT **

# Reconstructed by `homm3 projects write` (homm3.projects) from the build's unit
# manifests and the recovered retail link lines. Not the original file:
# docs/reference/vc6-projects.md says what is evidenced and what is convention.

# TARGTYPE "Win32 (x86) Static Library" 0x0104

CFG=ResourceManager - Win32 Release
!MESSAGE This is not a valid makefile. To build this project using NMAKE,
!MESSAGE use the Export Makefile command and run
!MESSAGE 
!MESSAGE NMAKE /f "ResourceManager.mak".
!MESSAGE 
!MESSAGE You can specify a configuration when running NMAKE
!MESSAGE by defining the macro CFG on the command line. For example:
!MESSAGE 
!MESSAGE NMAKE /f "ResourceManager.mak" CFG="ResourceManager - Win32 Release"
!MESSAGE 
!MESSAGE Possible choices for configuration are:
!MESSAGE 
!MESSAGE "ResourceManager - Win32 Release" (based on "Win32 (x86) Static Library")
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
# ADD BASE CPP /nologo /MT /GR /GX /O2 /I "..\..\build\mfc-sp3\include" /I "..\..\build\homm3-toolchain-vc6-sp3\msvc\mfc\INCLUDE" /I "..\..\include\Game" /I "..\..\include\ResourceManager" /I "..\..\include\Editor" /I "..\..\include" /I "..\..\vendor\victor-4.11" /I "..\..\vendor\bink-0.5a\include" /I "..\..\vendor\ifc-2.0.3\include" /I "..\..\vendor\miles-5.0e\include" /I "..\..\vendor\smacker-3.2h\include" /I "..\..\vendor\zlib-1.1.3" /D "NDEBUG" /D "_WINDOWS" /YX /c
# ADD CPP /nologo /MT /GR /GX /O2 /I "..\..\build\mfc-sp3\include" /I "..\..\build\homm3-toolchain-vc6-sp3\msvc\mfc\INCLUDE" /I "..\..\include\Game" /I "..\..\include\ResourceManager" /I "..\..\include\Editor" /I "..\..\include" /I "..\..\vendor\victor-4.11" /I "..\..\vendor\bink-0.5a\include" /I "..\..\vendor\ifc-2.0.3\include" /I "..\..\vendor\miles-5.0e\include" /I "..\..\vendor\smacker-3.2h\include" /I "..\..\vendor\zlib-1.1.3" /D "NDEBUG" /D "_WINDOWS" /YX /c
LIB32=link.exe -lib
# ADD BASE LIB32 /nologo
# ADD LIB32 /nologo /out:"Release\Libraries.lib"
# Begin Target

# Name "ResourceManager - Win32 Release"
# Begin Group "Source Files"

# PROP Default_Filter "cpp;c;cxx;rc;def;r;odl;idl;hpj;bat"
# Begin Source File

SOURCE=.\bitmap16.cpp
# End Source File
# Begin Source File

SOURCE=.\bitmap24.cpp
# End Source File
# Begin Source File

SOURCE=.\bitmap816.cpp
# End Source File
# Begin Source File

SOURCE=.\csequence.cpp
# End Source File
# Begin Source File

SOURCE=.\csprite.cpp
# End Source File
# Begin Source File

SOURCE=.\cspriteframe.cpp
# End Source File
# Begin Source File

SOURCE=.\font.cpp
# End Source File
# Begin Source File

SOURCE=.\gamecontext.cpp
# End Source File
# Begin Source File

SOURCE=.\genericresource.cpp
# End Source File
# Begin Source File

SOURCE=.\lodfile.cpp
# ADD CPP /Gr
# End Source File
# Begin Source File

SOURCE=.\palette.cpp
# End Source File
# Begin Source File

SOURCE=.\resource.cpp
# End Source File
# Begin Source File

SOURCE=.\resourcemanager.cpp
# End Source File
# Begin Source File

SOURCE=.\sample.cpp
# End Source File
# Begin Source File

SOURCE=.\textresource.cpp
# End Source File
# End Group
# Begin Source File

SOURCE=..\..\build\h3maped\exe\zlib.lib
# End Source File
# End Target
# End Project

# Microsoft Developer Studio Project File - Name="Platform" - Package Owner=<4>
# Microsoft Developer Studio Generated Build File, Format Version 6.00
# ** DO NOT EDIT **

# The platform layer of the game and the editors. Not an original project.
# README.md says how to build.

# TARGTYPE "Win32 (x86) Static Library" 0x0104

CFG=Platform - Win32 Release
!MESSAGE This is not a valid makefile. To build this project using NMAKE,
!MESSAGE use the Export Makefile command and run
!MESSAGE 
!MESSAGE NMAKE /f "Platform.mak".
!MESSAGE 
!MESSAGE You can specify a configuration when running NMAKE
!MESSAGE by defining the macro CFG on the command line. For example:
!MESSAGE 
!MESSAGE NMAKE /f "Platform.mak" CFG="Platform - Win32 Release"
!MESSAGE 
!MESSAGE Possible choices for configuration are:
!MESSAGE 
!MESSAGE "Platform - Win32 Release" (based on "Win32 (x86) Static Library")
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
# ADD BASE CPP /nologo /MT /GR /GX /O2 /I "..\..\..\include\Game" /I "..\..\..\include\ResourceManager" /I "..\..\..\include\Editor" /I "..\..\..\include" /I ".\include" /I "..\..\..\vendor\victor-4.11" /I "..\..\..\vendor\zlib-1.1.3" /D "NDEBUG" /D "_WINDOWS" /YX /c
# ADD CPP /nologo /MT /GR /GX /O2 /I "..\..\..\include\Game" /I "..\..\..\include\ResourceManager" /I "..\..\..\include\Editor" /I "..\..\..\include" /I ".\include" /I "..\..\..\vendor\victor-4.11" /I "..\..\..\vendor\zlib-1.1.3" /D "NDEBUG" /D "_WINDOWS" /YX /c
LIB32=link.exe -lib
# ADD BASE LIB32 /nologo
# ADD LIB32 /nologo
# Begin Target

# Name "Platform - Win32 Release"
# Begin Group "Source Files"

# PROP Default_Filter "cpp;c;cxx;rc;def;r;odl;idl;hpj;bat"
# Begin Source File

SOURCE=.\File.cpp
# End Source File
# Begin Source File

SOURCE=.\GzFile.cpp
# ADD CPP /Gr
# End Source File
# Begin Source File

SOURCE=.\Notice.cpp
# End Source File
# Begin Source File

SOURCE=.\OpenFile.cpp
# End Source File
# Begin Source File

SOURCE=.\Random.cpp
# End Source File
# Begin Source File

SOURCE=.\Report.cpp
# End Source File
# Begin Source File

SOURCE=.\Time.cpp
# End Source File
# End Group
# Begin Group "Header Files"

# PROP Default_Filter "h;hpp;hxx;hm;inl"
# Begin Source File

SOURCE=..\..\..\include\Platform\File.h
# End Source File
# Begin Source File

SOURCE=..\..\..\include\Platform\GzFile.h
# End Source File
# Begin Source File

SOURCE=..\..\..\include\Platform\Notice.h
# End Source File
# Begin Source File

SOURCE=..\..\..\include\Platform\OpenFile.h
# End Source File
# Begin Source File

SOURCE=..\..\..\include\Platform\Program.h
# End Source File
# Begin Source File

SOURCE=..\..\..\include\Platform\Random.h
# End Source File
# Begin Source File

SOURCE=..\..\..\include\Platform\Rect.h
# End Source File
# Begin Source File

SOURCE=..\..\..\include\Platform\Report.h
# End Source File
# Begin Source File

SOURCE=..\..\..\include\Platform\Rgb.h
# End Source File
# Begin Source File

SOURCE=..\..\..\include\Platform\Time.h
# End Source File
# Begin Source File

SOURCE=..\..\..\include\Platform\Window.h
# End Source File
# Begin Source File

SOURCE=.\Handles.h
# End Source File
# Begin Source File

SOURCE=.\include\PlatformTypes.h
# End Source File
# End Group
# End Target
# End Project

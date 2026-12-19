"""dsp2vcxproj: the Visual C++ 6 formats as parsed, and the emitted MSBuild XML.

Standard library only, like the module; runs from any directory:

    python3 -m unittest test_dsp2vcxproj                    (beside the module)
    python3 -m unittest homm3.projects.test_dsp2vcxproj     (with scripts/ on the path)

Three kinds of input: hand-written projects for every construct of the
format (FIXTURES), the two third-party workspaces of this tree's zlib 1.1.3
(`contrib/asm386`, `contrib/minizip`) and the tree's own generated
workspace. The last two are skipped where the module travels alone.

Nothing here runs Visual Studio or MSBuild: the tests prove what is read and
what is written, not that either program accepts it.
"""
import contextlib
import io
import os
import re
import sys
import tempfile
import unittest
import xml.etree.ElementTree as ET

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import dsp2vcxproj as upgrade     # noqa: E402

NS = {"m": upgrade.XMLNS}
HERE = os.path.dirname(os.path.abspath(__file__))


def tree_root() -> str | None:
    """The repository this file lies in, if it does."""
    current = HERE
    for _level in range(6):
        if os.path.isfile(os.path.join(current, "src", "Heroes3.dsw")):
            return current
        current = os.path.dirname(current)
    return None


ROOT = tree_root()

HEADER = r"""# Microsoft Developer Studio Project File - Name="{name}" - Package Owner=<4>
# Microsoft Developer Studio Generated Build File, Format Version 6.00
# ** DO NOT EDIT **

# TARGTYPE "{type}" {code}

CFG={name} - Win32 Debug
!MESSAGE This is not a valid makefile. To build this project using NMAKE,
!MESSAGE use the Export Makefile command and run
!MESSAGE
!MESSAGE NMAKE /f "{name}.mak".
!MESSAGE
!MESSAGE Possible choices for configuration are:
!MESSAGE
"""

APP = HEADER.format(name="App", type="Win32 (x86) Application", code="0x0101") + r"""!MESSAGE "App - Win32 Release" (based on "Win32 (x86) Application")
!MESSAGE "App - Win32 Debug" (based on "Win32 (x86) Application")
!MESSAGE "App - Win32 Unicode Debug" (based on\
 "Win32 (x86) Application")
!MESSAGE

# Begin Project
# PROP AllowPerConfigDependencies 0
# PROP Scc_ProjName ""$/App", BAAAAAAA"
# PROP Scc_LocalPath "."
CPP=cl.exe
MTL=midl.exe
RSC=rc.exe

!IF  "$(CFG)" == "App - Win32 Release"

# PROP BASE Use_MFC 6
# PROP BASE Use_Debug_Libraries 0
# PROP BASE Output_Dir "Release"
# PROP BASE Intermediate_Dir "Release"
# PROP BASE Target_Dir ""
# PROP Use_MFC 6
# PROP Use_Debug_Libraries 0
# PROP Output_Dir "Release"
# PROP Intermediate_Dir "Release\obj"
# PROP Ignore_Export_Lib 1
# PROP Target_Dir ""
# ADD BASE CPP /nologo /MD /W3 /GX /O2 /D "WIN32" /D "NDEBUG" /D "_WINDOWS" /D "_AFXDLL" /Yu"stdafx.h" /FD /c
# ADD CPP /nologo /G6 /Gz /Zp1 /MD /W3 /WX /GR /GX /Zi /O2 /Ob1 /Oy- /I "..\common" /I "C:\sdk\include\" /D "WIN32" /D "NDEBUG" /D "_WINDOWS" /D "_AFXDLL" /D "_MBCS" /D VERSION=\"1.0\" /U "OLD" /J /FR /Yu"stdafx.h" /Fp"Release\obj\App.pch" /FD /QIfist /c
# ADD BASE MTL /nologo /D "NDEBUG" /mktyplib203 /win32
# ADD MTL /nologo /D "NDEBUG" /mktyplib203 /win32
# ADD BASE RSC /l 0x409 /d "NDEBUG" /d "_AFXDLL"
# ADD RSC /l 0x409 /i "res" /d "NDEBUG" /d "_AFXDLL"
BSC32=bscmake.exe
# ADD BASE BSC32 /nologo
# ADD BSC32 /nologo /o"Release\App.bsc"
LINK32=link.exe
# ADD BASE LINK32 /nologo /subsystem:windows /machine:I386
# ADD LINK32 helper.lib ..\lib\extra.lib /nologo /base:"0x10000000" /entry:"WinMainCRTStartup" /subsystem:windows,4.0 /incremental:no /map:"Release\App.map" /debug /machine:I386 /nodefaultlib:"libc" /out:"..\bin\App.exe" /implib:"Release\App.lib" /pdb:"Release\App.pdb" /libpath:"..\lib" /stack:0x100000,0x1000 /opt:ref,icf /delayload:foo.dll /mapinfo:lines /fixed:no /swaprun:net
# SUBTRACT LINK32 /pdb:none
# Begin Special Build Tool
OutDir=.\Release
SOURCE="$(InputPath)"
PreLink_Desc=Stamping
PreLink_Cmds=stamp.exe $(IntDir)\ver.obj
PostBuild_Desc=Copying $(TargetName)
PostBuild_Cmds=copy $(TargetPath) ..\dist<TAB>echo 100%DATE% done > $(OutDir)\done.txt<TAB>"$(MSDEVDIR)\tool" $(WkspName)
# End Special Build Tool

!ELSEIF  "$(CFG)" == "App - Win32 Debug"

# PROP BASE Use_MFC 6
# PROP BASE Use_Debug_Libraries 1
# PROP BASE Output_Dir "Debug"
# PROP BASE Intermediate_Dir "Debug"
# PROP BASE Target_Dir ""
# PROP Use_MFC 6
# PROP Use_Debug_Libraries 1
# PROP Output_Dir "Debug"
# PROP Intermediate_Dir "Debug"
# PROP Target_Dir ""
# ADD BASE CPP /nologo /MDd /W3 /Gm /GX /ZI /Od /D "WIN32" /D "_DEBUG" /D "_WINDOWS" /D "_AFXDLL" /Yu"stdafx.h" /FD /GZ /c
# ADD CPP /nologo /MDd /W3 /Gm /GX /ZI /Od /D "WIN32" /D "_DEBUG" /D "_WINDOWS" /D "_AFXDLL" /D "_MBCS" /Fr /Yu"stdafx.h" /FD /GZ /c
# ADD BASE RSC /l 0x409 /d "_DEBUG" /d "_AFXDLL"
# ADD RSC /l 0x409 /d "_DEBUG" /d "_AFXDLL"
BSC32=bscmake.exe
# ADD BASE BSC32 /nologo
# ADD BSC32 /nologo
LINK32=link.exe
# ADD BASE LINK32 /nologo /subsystem:windows /debug /machine:I386 /pdbtype:sept
# ADD LINK32 /nologo /subsystem:windows /debug /machine:I386 /pdbtype:sept

!ELSEIF  "$(CFG)" == "App - Win32 Unicode Debug"

# PROP BASE Use_MFC 6
# PROP BASE Use_Debug_Libraries 1
# PROP BASE Output_Dir "App___Win32_Unicode_Debug"
# PROP BASE Intermediate_Dir "App___Win32_Unicode_Debug"
# PROP BASE Target_Dir ""
# PROP Use_MFC 5
# PROP Use_Debug_Libraries 1
# PROP Output_Dir "UDebug"
# PROP Intermediate_Dir "UDebug"
# PROP Target_Dir ""
# ADD BASE CPP /nologo /MDd /W3 /Gm /GX /ZI /Od /D "WIN32" /D "_DEBUG" /D "_WINDOWS" /Yu"stdafx.h" /FD /GZ /c
# ADD CPP /nologo /MTd /W4 /GX /Z7 /Od /D "WIN32" /D "_DEBUG" /D "_WINDOWS" /D "_UNICODE" /Yu"stdafx.h" /FD /c
# SUBTRACT CPP /Fr
# ADD BASE RSC /l 0x409 /d "_DEBUG"
# ADD RSC /l 0x409 /d "_DEBUG"
BSC32=bscmake.exe
# ADD BASE BSC32 /nologo
# ADD BSC32 /nologo
LINK32=link.exe
# ADD BASE LINK32 /nologo /subsystem:windows /debug /machine:I386 /pdbtype:sept
# ADD LINK32 /nologo /entry:"wWinMainCRTStartup" /subsystem:windows /debug /machine:I386 /out:"UDebug/AppU.exe"
# SUBTRACT LINK32 /incremental:no /map

!ENDIF

# Begin Target

# Name "App - Win32 Release"
# Name "App - Win32 Debug"
# Name "App - Win32 Unicode Debug"
# Begin Group "Source Files"

# PROP Default_Filter "cpp;c;cxx;rc;def;r;odl;idl;hpj;bat"
# Begin Source File

SOURCE=.\App.cpp
# End Source File
# Begin Source File

SOURCE=.\App.def
# End Source File
# Begin Source File

SOURCE=.\App.rc
# ADD BASE RSC /l 0x409
# ADD RSC /l 0x809 /i "res\uk"
# End Source File
# Begin Source File

SOURCE=.\StdAfx.cpp
# ADD CPP /Yc"stdafx.h"
# End Source File
# Begin Source File

SOURCE="..\common\My Util.cpp"

!IF  "$(CFG)" == "App - Win32 Release"

# ADD CPP /O1 /I "..\common\inc" /D "UTIL_FAST"
# SUBTRACT CPP /WX /Gz /D "NDEBUG"

!ELSEIF  "$(CFG)" == "App - Win32 Debug"

# PROP Exclude_From_Build 1

!ELSEIF  "$(CFG)" == "App - Win32 Unicode Debug"

# PROP Intermediate_Dir "UDebug\util"
# SUBTRACT CPP /YX /Yc /Yu

!ENDIF

# End Source File
# Begin Group "Generated"

# PROP Default_Filter ""
# Begin Source File

SOURCE=.\parser.y

!IF  "$(CFG)" == "App - Win32 Release"

# PROP Ignore_Default_Tool 1
USERDEP__PARSE="skeleton.c"<TAB>"..\common\tokens.h"<TAB>
# Begin Custom Build - Running bison on $(InputPath)
InputPath=.\parser.y
InputName=parser

"$(InputName).cpp" "$(InputName).h" : $(SOURCE) "$(INTDIR)" "$(OUTDIR)"
<TAB>bison -d $(InputPath) -o $(InputName).cpp
<TAB>echo built @(now) > $(IntDir)\parser.stamp

# End Custom Build

!ELSEIF  "$(CFG)" == "App - Win32 Debug"

# Begin Custom Build
InputPath=.\parser.y
InputName=parser

"$(InputName).cpp" : $(SOURCE) "$(INTDIR)" "$(OUTDIR)"
<TAB>bison -t $(InputPath) -o $(InputName).cpp

# End Custom Build

!ENDIF

# End Source File
# Begin Source File

SOURCE=.\iface.idl
# Begin Custom Build
InputPath=.\iface.idl

BuildCmds= \
<TAB>midl /h iface.h /iid iface_i.c $(InputPath) \
<TAB>echo generated \
<TAB>

"iface.h" : $(SOURCE) "$(INTDIR)" "$(OUTDIR)"
   $(BuildCmds)

"iface_i.c" : $(SOURCE) "$(INTDIR)" "$(OUTDIR)"
   $(BuildCmds)
# End Custom Build
# End Source File
# End Group
# Begin Source File

SOURCE=.\App.odl
# ADD MTL /tlb "App.tlb" /h "App_h.h" /Oicf
# End Source File
# End Group
# Begin Group "Header Files"

# PROP Default_Filter "h;hpp;hxx;hm;inl"
# Begin Source File

SOURCE=.\App.h
# ADD CPP /W4
# End Source File
# End Group
# Begin Source File

SOURCE=.\ReadMe.txt
# End Source File
# End Target
# End Project
"""

TOOL = HEADER.format(name="Tool", type="Win32 (x86) Console Application", code="0x0103") + r"""!MESSAGE "Tool - Win32 Release" (based on "Win32 (x86) Console Application")
!MESSAGE "Tool - Win32 Debug" (based on "Win32 (x86) Console Application")
!MESSAGE

# Begin Project
# PROP Scc_ProjName ""
# PROP Scc_LocalPath ""
CPP=xicl6.exe
RSC=rc.exe

!IF  "$(CFG)" == "Tool - Win32 Release"

# PROP Use_MFC 0
# PROP Use_Debug_Libraries 0
# PROP Output_Dir ""
# PROP Intermediate_Dir "obj"
# PROP Target_Dir "bin"
# ADD CPP /nologo /G5 /W0 /Ob1 /Ogity /Gy /GF /Gf /D "WIN32" -D NDEBUG /DFAST=1 /D "_CONSOLE" /D "_UNICODE" /D "UNICODE" /FI"prefix.h" /FI "..\common\pre.h" /YX"all.h" /Fo"obj/" /Fd"obj/tool.pdb" /FAs /Fa"obj/" /Za /Zl /TP /X /u /vmg /EHa /c
# ADD RSC /l 0x409 /d "NDEBUG"
BSC32=bscmake.exe
# ADD BSC32 /nologo
LINK32=link.exe
# ADD LINK32 kernel32.lib /nologo /subsystem:console /pdb:none /debug /debugtype:coff /machine:I386 /nodefaultlib /force:multiple /largeaddressaware /opt:nowin98 /verbose /incremental:yes /heap:0x200000 /version:1.2 /release /align:4096 /include:"_forced" /mapinfo:exports /map /link50compat /order:@order.txt

!ELSEIF  "$(CFG)" == "Tool - Win32 Debug"

# PROP Use_MFC 0
# PROP Use_Debug_Libraries 1
# PROP Output_Dir "Debug"
# PROP Intermediate_Dir "Debug"
# ADD CPP /nologo /MLd /W3 /Zd /Od /O2 /Oa /Ow /Op- /Gi /GX- /GR- /D "WIN32" /D "_DEBUG" /D "_CONSOLE" /Yd /c
# ADD RSC /l 0x409 /d "_DEBUG"
LINK32=link.exe
# ADD LINK32 kernel32.lib /nologo /subsystem:console /debug /machine:ALPHA

!ENDIF

# Begin Target

# Name "Tool - Win32 Release"
# Name "Tool - Win32 Debug"
# Begin Source File

SOURCE=.\main.c
# End Source File
# Begin Source File

SOURCE=.\fast.asm

!IF  "$(CFG)" == "Tool - Win32 Release" || "$(CFG)" == "Tool - Win32 Debug"

# Begin Custom Build - Assembling
IntDir=.\obj
InputPath=.\fast.asm
InputName=fast

"$(IntDir)\$(InputName).obj" : $(SOURCE) "$(INTDIR)" "$(OUTDIR)" ".\macros.inc"
<TAB>ml /c /coff /Fo"$(IntDir)\$(InputName).obj" $(InputPath)

# End Custom Build

!ENDIF

# End Source File
# Begin Source File

SOURCE=.\mixed.c

!IF  "$(CFG)" == "Tool - Win32 Release"

# Begin Custom Build
InputPath=.\mixed.c

"mixed.out" : $(SOURCE) "$(INTDIR)" "$(OUTDIR)"
<TAB>process $(InputPath)

# End Custom Build

!ENDIF

# End Source File
# End Target
# End Project
"""

LIB = HEADER.format(name="Helper", type="Win32 (x86) Static Library", code="0x0104") + r"""!MESSAGE "Helper - Win32 Release" (based on "Win32 (x86) Static Library")
!MESSAGE "Helper - Win32 Debug" (based on "Win32 (x86) Static Library")
!MESSAGE

# Begin Project
CPP=cl.exe
RSC=rc.exe

!IF  "$(CFG)" == "Helper - Win32 Release"

# PROP Use_MFC 2
# PROP Output_Dir "Release"
# PROP Intermediate_Dir "Release"
# ADD CPP /nologo /ML /W3 /O1 /D "NDEBUG" /D "_LIB" /YX /FD /c
LIB32=link.exe -lib
# ADD BASE LIB32 /nologo
# ADD LIB32 other.lib /nologo /out:"..\lib\helper.lib" /nodefaultlib:"libcd" /machine:IX86 /libpath:"..\thirdparty" /ignore:4006

!ELSEIF  "$(CFG)" == "Helper - Win32 Debug"

# PROP Use_MFC 1
# PROP Use_Debug_Libraries 1
# PROP Output_Dir "Debug"
# PROP Intermediate_Dir "Debug"
# ADD CPP /nologo /MLd /W3 /Z7 /Od /D "_DEBUG" /D "_LIB" /YX /FD /c
LIB32=link.exe -lib
# ADD LIB32 /nologo

!ENDIF

# Begin Target

# Name "Helper - Win32 Release"
# Name "Helper - Win32 Debug"
# Begin Source File

SOURCE=.\helper.cpp
# End Source File
# Begin Source File

SOURCE=.\debugonly.cpp

!IF  "$(CFG)" == "Helper - Win32 Release"

# PROP Exclude_From_Build 1

!ENDIF

# End Source File
# Begin Source File

SOURCE=..\thirdparty\prebuilt.lib
# End Source File
# Begin Source File

SOURCE=.\blob.obj
# End Source File
# End Target
# End Project
"""

PLUGIN = HEADER.format(name="Plugin", type="Win32 (x86) Dynamic-Link Library",
                       code="0x0102") + r"""!MESSAGE "Plugin - Win32 Release" (based on "Win32 (x86) Dynamic-Link Library")
!MESSAGE "Plugin - Win32 Debug" (based on "Win32 (x86) Dynamic-Link Library")
!MESSAGE

# Begin Project
CPP=cl.exe
MTL=midl.exe
RSC=rc.exe
# PROP Use_MFC 0
# PROP Output_Dir "Out"
# PROP Intermediate_Dir "Out"
# ADD CPP /nologo /MD /W3 /GX /D "WIN32" /D "_USRDLL" /c
# ADD MTL /nologo /D "NDEBUG" /I "idl" /char signed /out "gen" /proxy "p.c" /dlldata "d.c" /iid "i.c" /env win32
LINK32=link.exe
# ADD LINK32 /nologo /dll /machine:I386 /def:"exports\Plugin.def" /export:Extra
# Begin Custom Build - Registering $(TargetName)
OutDir=.\Out
TargetPath=.\Out\Plugin.dll
InputPath=.\Out\Plugin.dll
SOURCE="$(InputPath)"

"$(OutDir)\regsvr32.trg" : $(SOURCE) "$(INTDIR)" "$(OUTDIR)"
<TAB>regsvr32 /s /c "$(TargetPath)"
<TAB>echo regsvr32 exec. time > "$(OutDir)\regsvr32.trg"

# End Custom Build

!IF  "$(CFG)" == "Plugin - Win32 Release"

# ADD CPP /O2

!ELSEIF  "$(CFG)" == "Plugin - Win32 Debug"

# PROP Use_Debug_Libraries 1
# ADD CPP /Od /Zi
# SUBTRACT CPP /MD
# ADD CPP /MDd

!ENDIF

# Begin Target

# Name "Plugin - Win32 Release"
# Name "Plugin - Win32 Debug"
# Begin Source File

SOURCE=.\Plugin.cpp
# End Source File
# Begin Source File

SOURCE=.\Other.def
# End Source File
# End Target
# End Project
"""

DOCS = HEADER.format(name="Docs", type="Win32 (x86) Generic Project", code="0x010a") + r"""!MESSAGE "Docs - Win32 Release" (based on "Win32 (x86) Generic Project")
!MESSAGE "Docs - Win32 Debug" (based on "Win32 (x86) Generic Project")
!MESSAGE "Docs - Power Macintosh Release" (based on "Power Macintosh Generic Project")
!MESSAGE

# Begin Project
MTL=midl.exe
# PROP Output_Dir "Help"
# PROP Intermediate_Dir "Help"
# PROP Mystery_Setting 7
# Begin Target

# Name "Docs - Win32 Release"
# Name "Docs - Win32 Debug"
# Name "Docs - Power Macintosh Release"
# Begin Source File

SOURCE=.\manual.hpj
USERDEP__MANUA="manual.rtf"<TAB>
# Begin Custom Build - Making help file...
OutDir=.\Help
ProjDir=.
InputPath=.\manual.hpj
InputName=manual

"$(OutDir)\$(InputName).hlp" : $(SOURCE) "$(INTDIR)" "$(OUTDIR)"
<TAB>"$(ProjDir)\makehelp.bat" $(WkspDir)

# End Custom Build
# End Source File
# End Target
# End Project
"""
DOCS = DOCS.replace('# TARGTYPE "Win32 (x86) Generic Project" 0x010a',
                    '# TARGTYPE "Win32 (x86) Generic Project" 0x010a\n'
                    '# TARGTYPE "Power Macintosh Generic Project" 0x040a')

EXTERNAL = HEADER.format(name="Legacy", type="Win32 (x86) External Target", code="0x0106") + r"""!MESSAGE "Legacy - Win32 Release" (based on "Win32 (x86) External Target")
!MESSAGE

# Begin Project
# PROP Use_MFC 0
# PROP Output_Dir "Release"
# PROP Intermediate_Dir "Release"
# PROP Cmd_Line "NMAKE /f Legacy.mak"
# PROP Rebuild_Opt "/a"
# PROP Target_File "Legacy.exe"
# PROP Bsc_Name "Legacy.bsc"
# PROP Target_Dir ""
# Begin Target

# Name "Legacy - Win32 Release"
# Begin Source File

SOURCE=.\Legacy.mak
# End Source File
# End Target
# End Project
"""

WORKSPACE = r"""Microsoft Developer Studio Workspace File, Format Version 6.00
# WARNING: DO NOT EDIT OR DELETE THIS WORKSPACE FILE!

###############################################################################

Project: "App"=.\app\App.dsp - Package Owner=<4>

Package=<5>
{{{
    begin source code control
    "$/Suite/App", CAAAAAAA
    .
    end source code control
}}}

Package=<4>
{{{
    Begin Project Dependency
    Project_Dep_Name Helper
    End Project Dependency
    Begin Project Dependency
    Project_Dep_Name Plugin
    End Project Dependency
    Begin Project Dependency
    Project_Dep_Name Gone
    End Project Dependency
}}}

###############################################################################

Project: "Docs"=.\Docs.dsp - Package Owner=<4>

Package=<5>
{{{
}}}

Package=<4>
{{{
}}}

###############################################################################

Project: "Gone"=.\gone\Gone.dsp - Package Owner=<4>

Package=<5>
{{{
}}}

Package=<4>
{{{
}}}

###############################################################################

Project: "Helper"=.\HELPER\Helper.dsp - Package Owner=<4>

Package=<5>
{{{
}}}

Package=<4>
{{{
}}}

###############################################################################

Project: "Legacy"=.\Legacy.dsp - Package Owner=<4>

Package=<5>
{{{
}}}

Package=<4>
{{{
}}}

###############################################################################

Project: "Plugin"=".\plug in\Plugin.dsp" - Package Owner=<4>

Package=<5>
{{{
}}}

Package=<4>
{{{
    Begin Project Dependency
    Project_Dep_Name Helper
    End Project Dependency
}}}

###############################################################################

Project: "Tool"=.\Tool.dsp - Package Owner=<4>

Package=<5>
{{{
}}}

Package=<4>
{{{
}}}

###############################################################################

Global:

Package=<5>
{{{
}}}

Package=<3>
{{{
}}}

###############################################################################

"""

FIXTURES = {
    "Suite.dsw": WORKSPACE,
    "app/App.dsp": APP,
    "Docs.dsp": DOCS,
    "helper/Helper.dsp": LIB,       # the workspace spells it HELPER
    "Legacy.dsp": EXTERNAL,
    "plug in/Plugin.dsp": PLUGIN,
    "Tool.dsp": TOOL,
}


def as_written(text: str) -> bytes:
    """A fixture as Developer Studio saves it: tabs, CRLF."""
    return text.replace("<TAB>", "\t").replace("\n", "\r\n").encode("ascii")


def parse(text: str) -> upgrade.DspProject:
    return upgrade.parse_dsp(as_written(text).decode("ascii"))


def release(name: str = "Release") -> str:
    return f"'$(Configuration)|$(Platform)'=='{name}|Win32'"


class Xml:
    """An emitted project, for assertions."""

    def __init__(self, text: str):
        self.text = text
        self.root = ET.fromstring(text.encode("utf-8"))

    def all(self, path: str) -> list[ET.Element]:
        return self.root.findall(re.sub(r'(?<![\w:@\[\'])(\w+)(?=[/\[]|$)', r'm:\1', path), NS)

    def one(self, path: str) -> ET.Element:
        found = self.all(path)
        if len(found) != 1:
            raise AssertionError(f"{path}: {len(found)} elements")
        return found[0]

    def definition(self, configuration: str, tool: str) -> dict[str, str]:
        """{metadata: value} of one tool in one configuration's ItemDefinitionGroup."""
        group = self.one(f"ItemDefinitionGroup[@Condition=\"{release(configuration)}\"]")
        element = group.find(f"m:{tool}", NS)
        if element is None:
            raise AssertionError(f"no {tool} in {configuration}")
        return {child.tag.split("}")[1]: child.text or "" for child in element}

    def properties(self, configuration: str, label: str | None = None) -> dict[str, str]:
        groups = [g for g in self.all("PropertyGroup")
                  if g.get("Condition") == release(configuration) and g.get("Label") == label]
        if len(groups) != 1:
            raise AssertionError(f"{len(groups)} property groups")
        return {child.tag.split("}")[1]: child.text or "" for child in groups[0]}

    def item(self, kind: str, include: str) -> ET.Element:
        return self.one(f"ItemGroup/{kind}[@Include=\"{include}\"]")

    def metadata(self, kind: str, include: str,
                 configuration: str | None = None) -> dict[str, str]:
        """An item's metadata: all of it, or what holds in one configuration."""
        out = {}
        for child in self.item(kind, include):
            wanted = child.get("Condition")
            if configuration is None or wanted in (None, release(configuration)):
                out[child.tag.split("}")[1]] = child.text or ""
        return out


class Suite:
    """The fixtures on disk, upgraded once per layout."""
    directory = None
    cache: dict = {}

    @classmethod
    def path(cls, name: str = "") -> str:
        if cls.directory is None:
            cls.directory = tempfile.TemporaryDirectory(prefix="dsp2vcxproj-")
            for relative, text in FIXTURES.items():
                target = os.path.join(cls.directory.name, *relative.split("/"))
                os.makedirs(os.path.dirname(target), exist_ok=True)
                with open(target, "wb") as stream:
                    stream.write(as_written(text))
        return os.path.join(cls.directory.name, *name.split("/")) if name else \
            cls.directory.name

    @classmethod
    def converted(cls, out: str | None = None, **options) -> upgrade.Conversion:
        key = (out, tuple(sorted(options.items())))
        if key not in cls.cache:
            target = os.path.join(cls.path(), out) if out else None
            cls.cache[key] = upgrade.convert(cls.path("Suite.dsw"), target, **options)
        return cls.cache[key]

    @classmethod
    def xml(cls, suffix: str, out: str | None = None, **options) -> Xml:
        return Xml(cls.converted(out, **options).text(suffix))


def tearDownModule():
    if Suite.directory is not None:
        Suite.directory.cleanup()


class WordsTest(unittest.TestCase):
    def test_quotes_group_and_are_removed(self):
        self.assertEqual([value for value, _raw in upgrade.words(
            '/I "a b\\c" /Yu"std afx.h" x.lib /out:"Out Dir/a.exe"')],
            ["/I", "a b\\c", "/Yustd afx.h", "x.lib", "/out:Out Dir/a.exe"])

    def test_escaped_quotes_stay_and_a_path_may_end_in_a_backslash(self):
        found = upgrade.words(r'/D VERSION=\"1.0\" /D "NAME=\"a b\"" /I "..\inc\" /Fo"obj\"')
        self.assertEqual([value for value, _raw in found],
                         ["/D", 'VERSION="1.0"', "/D", 'NAME="a b"', "/I", "..\\inc\\",
                          "/Foobj\\"])
        self.assertEqual(found[1][1], r'VERSION=\"1.0\"')
        self.assertEqual([value for value, _raw in upgrade.words(
            r'/D VERSION=\"1.0\" /D "NAME=\"a b\"" /I "..\inc\"', escapes=True)],
            ["/D", r'VERSION=\"1.0\"', "/D", r'NAME=\"a b\"', "/I", "..\\inc\\"])


class OptionsTest(unittest.TestCase):
    def names(self, options):
        return [(o.name, o.value) for o in options]

    def test_compiler_line(self):
        self.assertEqual(self.names(upgrade.cl_options(r'/D "S=\"a b\"" /DT=\"c\" /I "d\"')),
                         [("D", r'S=\"a b\"'), ("D", r'T=\"c\"'), ("I", "d\\")])
        options = upgrade.cl_options(
            '/nologo /MTd /W3 /Gm /GX /Zi /Od /D "WIN32" -D X=1 /DY /I "inc" /FI"a.h" '
            '/Yu"stdafx.h" /Zp8 /Ogity /Ob2 /Oy- /QIfist /FD /c')
        self.assertEqual(self.names(options), [
            ("nologo", ""), ("MTd", ""), ("W", "3"), ("Gm", ""), ("GX", ""), ("Zi", ""),
            ("Od", ""), ("D", "WIN32"), ("D", "X=1"), ("D", "Y"), ("I", "inc"),
            ("FI", "a.h"), ("Yu", "stdafx.h"), ("Zp", "8"), ("Og", ""), ("Oi", ""),
            ("Ot", ""), ("Oy", ""), ("Ob2", ""), ("Oy-", ""), ("QIfist", ""), ("FD", ""),
            ("c", "")])
        self.assertEqual(options[7].raw, '/D "WIN32"')

    def test_linker_line_ignores_case(self):
        options = upgrade.link_options(
            'kernel32.lib /NOLOGO /SubSystem:Windows /OPT:REF,ICF /libpath:"a b" '
            '/NODEFAULTLIB /nodefaultlib:"libc"')
        self.assertEqual(self.names(options), [
            ("", "kernel32.lib"), ("nologo", ""), ("subsystem", "Windows"), ("opt", "ref"),
            ("opt", "icf"), ("libpath", "a b"), ("nodefaultlib", ""),
            ("nodefaultlib", "libc")])

    def test_resource_and_midl_lines(self):
        self.assertEqual(self.names(upgrade.rc_options('/l 0x40c /d "NDEBUG" /i "res" /fo"a.res"')),
                         [("l", "0x40c"), ("d", "NDEBUG"), ("i", "res"), ("fo", "a.res")])
        self.assertEqual(
            self.names(upgrade.midl_options('/nologo /D "NDEBUG" /mktyplib203 /win32 /tlb "a.tlb"'
                                            ' /Oicf /DX')),
            [("nologo", ""), ("D", "NDEBUG"), ("mktyplib203", ""), ("win32", ""),
             ("tlb", "a.tlb"), ("Oicf", ""), ("D", "X")])

    def evaluated(self, base: str, *lines: tuple[str, str]) -> list[str]:
        options = upgrade.evaluate(upgrade.cl_options(base),
                                   [(op, "CPP", text) for op, text in lines], "CPP", own=True)
        return [o.raw for o in options]

    def test_a_files_option_replaces_the_projects_where_it_stands(self):
        self.assertEqual(self.evaluated("/nologo /MT /O2 /Ob2 /Oy- /c", ("ADD", "/O1 /MD")),
                         ["/nologo", "/MD", "/O1", "/Ob2", "/Oy-", "/c"])

    def test_a_level_added_where_there_was_none_stands_ahead_of_its_modifiers(self):
        self.assertEqual(self.evaluated("/nologo /Ob1 /Oy- /c", ("ADD", "/O2")),
                         ["/nologo", "/O2", "/Ob1", "/Oy-", "/c"])

    def test_lists_grow_behind_the_projects_and_a_define_is_replaced_by_name(self):
        self.assertEqual(
            self.evaluated('/D "A" /D "N=1" /FI"new"', ("ADD", '/D "B" /D "N=2" /FI"string"')),
            ['/D "A"', '/D "N=2"', '/FI"new"', '/D "B"', '/FI"string"'])

    def test_subtract(self):
        self.assertEqual(
            self.evaluated('/GR /Yu"stdafx.h" /D "A" /D "B" /FR"x.sbr"',
                           ("SUBTRACT", '/YX /Yc /Yu /D "A" /Fr /O<none>')),
            ["/GR", '/D "B"', '/FR"x.sbr"'])

    def test_precompiled_header_switches_are_one_setting(self):
        self.assertEqual(self.evaluated('/W3 /Yu"stdafx.h" /c', ("ADD", '/Yc"stdafx.h"')),
                         ["/W3", '/Yc"stdafx.h"', "/c"])
        self.assertEqual(self.evaluated('/W3 /Yu"stdafx.h" /c', ("ADD", "/YX")),
                         ["/W3", "/YX", "/c"])


class MappingTest(unittest.TestCase):
    def cl(self, line: str, prefix: str = ""):
        report = upgrade.Report()
        context = upgrade.Context(report, "p", prefix)
        return upgrade.map_cl(upgrade.cl_options(line), context), report

    def test_optimization(self):
        cases = {
            "/Od": {"Optimization": "Disabled"},
            "/O1": {"Optimization": "MinSpace"},
            "/O2": {"Optimization": "MaxSpeed"},
            "/Ox": {"Optimization": "Full"},
            "/O2 /Ob0": {"Optimization": "MaxSpeed", "InlineFunctionExpansion": "Disabled"},
            "/O2 /Ob1": {"InlineFunctionExpansion": "OnlyExplicitInline"},
            "/O1 /Ob2": {"InlineFunctionExpansion": "AnySuitable"},
            "/O2 /Oy-": {"OmitFramePointers": "false"},
            "/Od /Oy": {"OmitFramePointers": "true"},
            "/Od /Oi": {"IntrinsicFunctions": "true"},
            "/O1 /Ot": {"FavorSizeOrSpeed": "Speed"},
            "/O2 /Os": {"FavorSizeOrSpeed": "Size"},
            "": {"Optimization": "Disabled"},
            "/Oy- /Ob1": {"Optimization": "Custom", "OmitFramePointers": "false"},
            "/Og": {"Optimization": "Custom"},
        }
        for line, expected in cases.items():
            with self.subTest(line=line):
                meta, _report = self.cl(line)
                self.assertEqual({key: meta.get(key) for key in expected}, expected)

    def test_a_level_overrides_the_switches_ahead_of_it(self):
        meta, report = self.cl("/Oy- /Ob1 /O2")
        self.assertNotIn("OmitFramePointers", meta)
        self.assertNotIn("InlineFunctionExpansion", meta)
        self.assertIn("overrides", report.of("p", upgrade.APPROXIMATED)[0].text)

    def test_global_optimization_and_aliasing(self):
        meta, report = self.cl("/Og /Oa /Ow")
        self.assertEqual(meta["AdditionalOptions"], ["/Og"])
        self.assertEqual([n.subject for n in report.of("p", upgrade.DROPPED)], ["/Oa", "/Ow"])

    def test_runtime_library(self):
        for switch, expected in [("/MT", "MultiThreaded"), ("/MTd", "MultiThreadedDebug"),
                                 ("/MD", "MultiThreadedDLL"), ("/MDd", "MultiThreadedDebugDLL"),
                                 ("/ML", "MultiThreaded"), ("/MLd", "MultiThreadedDebug"),
                                 ("", "MultiThreaded")]:
            with self.subTest(switch=switch):
                meta, report = self.cl(switch)
                self.assertEqual(meta["RuntimeLibrary"], expected)
                reported = bool(report.of("p", upgrade.APPROXIMATED))
                self.assertEqual(reported, switch in ("/ML", "/MLd", ""))

    def test_calling_convention_exceptions_rtti(self):
        self.assertNotIn("CallingConvention", self.cl("")[0])
        self.assertEqual(self.cl("/Gd")[0]["CallingConvention"], "Cdecl")
        self.assertEqual(self.cl("/Gr")[0]["CallingConvention"], "FastCall")
        self.assertEqual(self.cl("/Gz")[0]["CallingConvention"], "StdCall")
        meta, report = self.cl("/GX /GR")
        self.assertEqual((meta["ExceptionHandling"], meta["RuntimeTypeInfo"]), ("Sync", "true"))
        self.assertIn("/EHa", report.of("p", upgrade.APPROXIMATED)[0].text)
        meta, report = self.cl("")
        self.assertEqual((meta["ExceptionHandling"], meta["RuntimeTypeInfo"]), ("false", "false"))
        self.assertEqual(self.cl("/EHa")[0]["ExceptionHandling"], "Async")
        self.assertEqual(self.cl("/EHsc")[0]["ExceptionHandling"], "Sync")
        self.assertEqual(self.cl("/GX-")[0]["ExceptionHandling"], "false")

    def test_layout_and_language(self):
        meta, _report = self.cl("/Zp1 /J /Za /Zl /TC /X /u")
        self.assertEqual(
            {key: meta[key] for key in ("StructMemberAlignment", "DefaultCharIsUnsigned",
                                        "DisableLanguageExtensions", "OmitDefaultLibName",
                                        "CompileAs", "IgnoreStandardIncludePath",
                                        "UndefineAllPreprocessorDefinitions")},
            {"StructMemberAlignment": "1Byte", "DefaultCharIsUnsigned": "true",
             "DisableLanguageExtensions": "true", "OmitDefaultLibName": "true",
             "CompileAs": "CompileAsC", "IgnoreStandardIncludePath": "true",
             "UndefineAllPreprocessorDefinitions": "true"})
        self.assertEqual(self.cl("/Zp8")[0]["StructMemberAlignment"], "8Bytes")
        self.assertEqual(self.cl("/Zp")[0]["StructMemberAlignment"], "1Byte")

    def test_warnings_and_debug_information(self):
        for line, expected in [("", "Level1"), ("/W0", "TurnOffAllWarnings"), ("/W4", "Level4"),
                               ("/w", "TurnOffAllWarnings")]:
            self.assertEqual(self.cl(line)[0]["WarningLevel"], expected)
        self.assertEqual(self.cl("/WX")[0]["TreatWarningAsError"], "true")
        for line, expected in [("", "None"), ("/Zi", "ProgramDatabase"), ("/Z7", "OldStyle"),
                               ("/ZI", "EditAndContinue")]:
            self.assertEqual(self.cl(line)[0]["DebugInformationFormat"], expected)
        meta, report = self.cl("/Zd")
        self.assertEqual(meta["DebugInformationFormat"], "None")
        self.assertEqual(report.of("p", upgrade.DROPPED)[0].subject, "/Zd")

    def test_preprocessor_and_paths(self):
        meta, _report = self.cl('/D "A" /D B=%d /U "C" /I "..\\inc" /I "C:\\abs" /I "$(SDK)\\x" '
                                '/FI"new" /FI"..\\pre.h"', prefix="..\\..\\src")
        self.assertEqual(meta["PreprocessorDefinitions"], ["A", "B=%d"])
        self.assertEqual(meta["UndefinePreprocessorDefinitions"], ["C"])
        self.assertEqual(meta["AdditionalIncludeDirectories"],
                         ["..\\..\\inc", "C:\\abs", "$(SDK)\\x"])
        self.assertEqual(meta["ForcedIncludeFiles"], ["new", "..\\..\\pre.h"])
        self.assertEqual(upgrade.spell("PreprocessorDefinitions", meta["PreprocessorDefinitions"]),
                         "A;B=%25d;%(PreprocessorDefinitions)")

    def test_precompiled_headers(self):
        self.assertEqual(self.cl("")[0]["PrecompiledHeader"], "NotUsing")
        meta, _report = self.cl('/Yc"stdafx.h" /Fp"Release/a.pch"')
        self.assertEqual((meta["PrecompiledHeader"], meta["PrecompiledHeaderFile"],
                          meta["PrecompiledHeaderOutputFile"]),
                         ("Create", "stdafx.h", "Release\\a.pch"))
        meta, _report = self.cl('/Yu"dir/stdafx.h"')
        self.assertEqual((meta["PrecompiledHeader"], meta["PrecompiledHeaderFile"]),
                         ("Use", "dir/stdafx.h"))
        for line in ("/YX", '/YX"all.h"'):
            meta, report = self.cl(line)
            self.assertEqual(meta["PrecompiledHeader"], "NotUsing")
            self.assertNotIn("PrecompiledHeaderFile", meta)
            self.assertIn("no longer exist", report.of("p", upgrade.APPROXIMATED)[0].text)

    def test_output_files(self):
        meta, _report = self.cl('/Fo"obj/" /Fd"obj/a.pdb" /FR"sbr/" /FAcs /Fa"lst/"')
        self.assertEqual(
            {key: meta[key] for key in ("ObjectFileName", "ProgramDataBaseFileName",
                                        "BrowseInformation", "BrowseInformationFile",
                                        "AssemblerOutput", "AssemblerListingLocation")},
            {"ObjectFileName": "obj\\", "ProgramDataBaseFileName": "obj\\a.pdb",
             "BrowseInformation": "true", "BrowseInformationFile": "sbr\\",
             "AssemblerOutput": "All", "AssemblerListingLocation": "lst\\"})

    def test_options_without_an_equivalent(self):
        meta, report = self.cl("/Op /G5 /G6 /Gm /Gi /FD /GZ /Gf /QIfist /vmg /nologo /c")
        self.assertEqual(meta["FloatingPointModel"], "Strict")
        self.assertEqual(meta["BasicRuntimeChecks"], "EnableFastChecks")
        self.assertEqual(meta["StringPooling"], "true")
        self.assertEqual(meta["SuppressStartupBanner"], "true")
        self.assertEqual(meta["AdditionalOptions"], ["/QIfist", "/vmg"])
        self.assertEqual([n.subject for n in report.of("p", upgrade.DROPPED)],
                         ["/G5", "/G6", "/Gm", "/Gi", "/FD"])
        self.assertEqual([n.subject for n in report.of("p", upgrade.VERBATIM)],
                         ["/QIfist", "/vmg"])
        self.assertEqual([n.subject for n in report.of("p", upgrade.APPROXIMATED)],
                         ["/Op", "/GZ", "/Gf", "(no /M switch)"])
        self.assertIn("/fp:strict", report.of("p", upgrade.APPROXIMATED)[0].text)

    def link(self, line: str, librarian: bool = False):
        report = upgrade.Report()
        context = upgrade.Context(report, "p")
        return upgrade.map_link(upgrade.link_options(line), context, librarian), report

    def test_linker(self):
        meta, report = self.link(
            'a.lib sub\\b.lib /nologo /subsystem:console,4.0 /base:"0x400000" /entry:"main" '
            '/def:"a.def" /map:"a.map" /debug /incremental:no /opt:ref /opt:noicf '
            '/nodefaultlib:"libc" /nodefaultlib:libcd /machine:I386 /stack:0x1000,0x100 '
            '/out:"bin/a.exe" /pdb:"a.pdb" /dll /implib:"a.lib" /libpath:"lib" /unknownopt:1')
        self.assertEqual(meta, {
            "AdditionalDependencies": ["a.lib", "sub\\b.lib"],
            "SuppressStartupBanner": "true", "SubSystem": "Console",
            "MinimumRequiredVersion": "4.0", "BaseAddress": "0x400000",
            "EntryPointSymbol": "main", "ModuleDefinitionFile": "a.def",
            "GenerateMapFile": "true", "MapFileName": "a.map",
            "GenerateDebugInformation": "true", "@incremental": "false",
            "OptimizeReferences": "true", "EnableCOMDATFolding": "false",
            "IgnoreSpecificDefaultLibraries": ["libc", "libcd"],
            "TargetMachine": "MachineX86", "StackReserveSize": "0x1000",
            "StackCommitSize": "0x100", "@out": "bin/a.exe", "ProgramDatabaseFile": "a.pdb",
            "ImportLibrary": "a.lib", "AdditionalLibraryDirectories": ["lib"],
            "AdditionalOptions": ["/unknownopt:1"]})
        self.assertEqual([n.subject for n in report.of("p", upgrade.VERBATIM)],
                         ["/unknownopt:1"])
        self.assertEqual(upgrade.spell("AdditionalDependencies", meta["AdditionalDependencies"]),
                         "a.lib;sub\\b.lib")

    def test_linker_defaults_and_whole_default_library_exclusion(self):
        meta, _report = self.link("/nodefaultlib /opt:icf,4")
        self.assertEqual(meta, {"IgnoreAllDefaultLibraries": "true",
                                "EnableCOMDATFolding": "true",
                                "GenerateDebugInformation": "false"})

    def test_librarian(self):
        meta, report = self.link('x.lib /nologo /out:"lib\\a.lib" /machine:I386 /libpath:"l" '
                                 '/ignore:4006', librarian=True)
        self.assertEqual(meta, {"AdditionalDependencies": ["x.lib"],
                                "SuppressStartupBanner": "true", "@out": "lib\\a.lib",
                                "TargetMachine": "MachineX86",
                                "AdditionalLibraryDirectories": ["l"],
                                "AdditionalOptions": ["/ignore:4006"]})
        self.assertEqual(len(report.of("p", upgrade.VERBATIM)), 1)

    def test_resource_compiler(self):
        report = upgrade.Report()
        meta = upgrade.map_rc(upgrade.rc_options('/l 0x40c /d "NDEBUG" /D X /i "res" /I "more" '
                                                 '/fo"out\\a.res" /c1252'),
                              upgrade.Context(report, "p"))
        self.assertEqual(meta, {"Culture": "0x040c", "PreprocessorDefinitions": ["NDEBUG", "X"],
                                "AdditionalIncludeDirectories": ["res", "more"],
                                "ResourceOutputFileName": "out\\a.res",
                                "AdditionalOptions": ["/c1252"]})

    def test_a_files_metadata_over_its_projects(self):
        project, _report = self.cl('/nologo /MT /Gr /GR /O2 /Oy- /D "A" /D "B" /FI"new" '
                                   '/Yu"stdafx.h"')

        def over(*lines):
            options = upgrade.evaluate(
                upgrade.cl_options('/nologo /MT /Gr /GR /O2 /Oy- /D "A" /D "B" /FI"new" '
                                   '/Yu"stdafx.h"'),
                [(op, "CPP", text) for op, text in lines], "CPP", own=True)
            context = upgrade.Context(upgrade.Report(), "p")
            context.file_scope = True
            return upgrade.file_metadata(upgrade.map_cl(options, context), project,
                                         upgrade.implied_cl)
        self.assertEqual(over(("ADD", '/FI"string"')),
                         {"ForcedIncludeFiles": "%(ForcedIncludeFiles);string"})
        self.assertEqual(over(("ADD", '/D "C"')),
                         {"PreprocessorDefinitions": "%(PreprocessorDefinitions);C"})
        self.assertEqual(over(("SUBTRACT", '/D "A"')), {"PreprocessorDefinitions": "B"})
        self.assertEqual(over(("SUBTRACT", '/FI"new"')), {"ForcedIncludeFiles": ""})
        self.assertEqual(over(("SUBTRACT", "/YX /Yc /Yu")), {"PrecompiledHeader": "NotUsing"})
        self.assertEqual(over(("ADD", '/Yc"stdafx.h"')), {"PrecompiledHeader": "Create"})
        self.assertEqual(over(("ADD", "/YX")), {"PrecompiledHeader": "NotUsing"})
        self.assertEqual(over(("SUBTRACT", "/Gr /GR /Oy-")),
                         {"OmitFramePointers": "true", "RuntimeTypeInfo": "false",
                          "CallingConvention": "Cdecl"})
        self.assertEqual(over(("ADD", "/Od")),
                         {"Optimization": "Disabled"})
        self.assertEqual(over(("ADD", "/MD /Gz")),
                         {"RuntimeLibrary": "MultiThreadedDLL", "CallingConvention": "StdCall"})
        self.assertEqual(over(), {})


class ParseTest(unittest.TestCase):
    def test_application(self):
        project = parse(APP)
        self.assertEqual((project.name, project.version, project.default),
                         ("App", "6.00", "App - Win32 Debug"))
        self.assertEqual(project.target_types, {"Win32 (x86) Application": 0x0101})
        self.assertEqual(project.names, ["App - Win32 Release", "App - Win32 Debug",
                                         "App - Win32 Unicode Debug"])
        self.assertEqual(project.based_on["App - Win32 Unicode Debug"],
                         "Win32 (x86) Application")       # a continued !MESSAGE line
        self.assertEqual(project.unread, [])
        self.assertEqual(project.common.props["Scc_ProjName"], '"$/App", BAAAAAAA')
        self.assertEqual(project.common.macros, {"CPP": "cl.exe", "MTL": "midl.exe",
                                                 "RSC": "rc.exe"})
        release_ = project.configurations["App - Win32 Release"]
        self.assertEqual(release_.props, {
            "Use_MFC": "6", "Use_Debug_Libraries": "0", "Output_Dir": "Release",
            "Intermediate_Dir": "Release\\obj", "Ignore_Export_Lib": "1", "Target_Dir": ""})
        self.assertEqual(release_.base_props["Intermediate_Dir"], "Release")
        self.assertEqual([(op, tool) for op, tool, _text in release_.tools],
                         [("ADD", "CPP"), ("ADD", "MTL"), ("ADD", "RSC"), ("ADD", "BSC32"),
                          ("ADD", "LINK32"), ("SUBTRACT", "LINK32")])
        self.assertEqual([tool for _op, tool, _text in release_.base_tools],
                         ["CPP", "MTL", "RSC", "BSC32", "LINK32"])
        self.assertEqual(release_.events, {
            "PreLink_Desc": "Stamping", "PreLink_Cmds": "stamp.exe $(IntDir)\\ver.obj",
            "PostBuild_Desc": "Copying $(TargetName)",
            "PostBuild_Cmds": "copy $(TargetPath) ..\\dist\techo 100%DATE% done > "
                              "$(OutDir)\\done.txt\t\"$(MSDEVDIR)\\tool\" $(WkspName)"})
        self.assertEqual(release_.event_macros, {"OutDir": ".\\Release"})
        self.assertEqual(project.prop("App - Win32 Unicode Debug", "Use_MFC"), "5")

    def test_groups_and_files(self):
        project = parse(APP)
        self.assertEqual([(g.path, g.filter) for g in project.groups], [
            (("Source Files",), "cpp;c;cxx;rc;def;r;odl;idl;hpj;bat"),
            (("Source Files", "Generated"), ""),
            (("Header Files",), "h;hpp;hxx;hm;inl")])
        self.assertEqual([(f.path, f.group) for f in project.files], [
            (".\\App.cpp", ("Source Files",)), (".\\App.def", ("Source Files",)),
            (".\\App.rc", ("Source Files",)), (".\\StdAfx.cpp", ("Source Files",)),
            ("..\\common\\My Util.cpp", ("Source Files",)),
            (".\\parser.y", ("Source Files", "Generated")),
            (".\\iface.idl", ("Source Files", "Generated")),
            (".\\App.odl", ("Source Files",)), (".\\App.h", ("Header Files",)),
            (".\\ReadMe.txt", ())])

    def test_file_settings_in_and_out_of_configuration_blocks(self):
        files = {f.path: f for f in parse(APP).files}
        self.assertEqual(files[".\\StdAfx.cpp"].common.tools, [("ADD", "CPP", '/Yc"stdafx.h"')])
        self.assertEqual(files[".\\StdAfx.cpp"].configurations, {})
        self.assertEqual(files[".\\App.rc"].common.tools,
                         [("ADD", "RSC", '/l 0x809 /i "res\\uk"')])
        self.assertEqual(files[".\\App.rc"].common.base_tools, [("ADD", "RSC", "/l 0x409")])
        util = files["..\\common\\My Util.cpp"]
        self.assertEqual(util.common.tools, [])
        self.assertEqual(util.configurations["App - Win32 Release"].tools, [
            ("ADD", "CPP", '/O1 /I "..\\common\\inc" /D "UTIL_FAST"'),
            ("SUBTRACT", "CPP", '/WX /Gz /D "NDEBUG"')])
        self.assertEqual(util.configurations["App - Win32 Debug"].props,
                         {"Exclude_From_Build": "1"})
        self.assertEqual(util.configurations["App - Win32 Unicode Debug"].props,
                         {"Intermediate_Dir": "UDebug\\util"})

    def test_custom_build_steps(self):
        files = {f.path: f for f in parse(APP).files}
        step = files[".\\parser.y"].configurations["App - Win32 Release"]
        self.assertEqual(step.props, {"Ignore_Default_Tool": "1"})
        self.assertEqual(step.macros,
                         {"USERDEP__PARSE": '"skeleton.c"\t"..\\common\\tokens.h"'})
        self.assertEqual(step.custom.description, "Running bison on $(InputPath)")
        self.assertEqual(step.custom.macros, {"InputPath": [".\\parser.y"],
                                              "InputName": ["parser"]})
        self.assertEqual(step.custom.rules, [(
            ["$(InputName).cpp", "$(InputName).h"], ["$(SOURCE)", "$(INTDIR)", "$(OUTDIR)"],
            ["bison -d $(InputPath) -o $(InputName).cpp",
             "echo built @(now) > $(IntDir)\\parser.stamp"])])
        self.assertNotIn("App - Win32 Unicode Debug", files[".\\parser.y"].configurations)
        shared = files[".\\iface.idl"].common.custom
        self.assertEqual(shared.macros["BuildCmds"],
                         ["midl /h iface.h /iid iface_i.c $(InputPath)", "echo generated"])
        self.assertEqual([(outputs, commands) for outputs, _inputs, commands in shared.rules],
                         [(["iface.h"], ["$(BuildCmds)"]), (["iface_i.c"], ["$(BuildCmds)"])])

    def test_a_condition_naming_two_configurations(self):
        files = {f.path: f for f in parse(TOOL).files}
        self.assertEqual(sorted(files[".\\fast.asm"].configurations),
                         ["Tool - Win32 Debug", "Tool - Win32 Release"])
        rule = files[".\\fast.asm"].configurations["Tool - Win32 Debug"].custom.rules[0]
        self.assertEqual(rule[1], ["$(SOURCE)", "$(INTDIR)", "$(OUTDIR)", ".\\macros.inc"])

    def test_settings_outside_any_configuration_block(self):
        project = parse(PLUGIN)
        self.assertEqual(project.common.props["Output_Dir"], "Out")
        self.assertEqual(project.common.custom.description, "Registering $(TargetName)")
        self.assertEqual([text for _op, _tool, text in
                          project.configurations["Plugin - Win32 Debug"].tools],
                         ["/Od /Zi", "/MD", "/MDd"])

    def test_target_types(self):
        for text, code in [(APP, 0x0101), (PLUGIN, 0x0102), (TOOL, 0x0103), (LIB, 0x0104),
                           (EXTERNAL, 0x0106), (DOCS, 0x010a)]:
            project = parse(text)
            self.assertEqual(project.target_code(project.names[0]), code)
        docs = parse(DOCS)
        self.assertEqual(docs.target_code("Docs - Power Macintosh Release"), 0x040a)
        self.assertEqual(docs.all_configurations()[-1], "Docs - Power Macintosh Release")

    def test_what_is_not_understood_is_kept_for_the_report(self):
        project = upgrade.parse_dsp(as_written(TOOL).decode("ascii").replace(
            "# Begin Target", "!INCLUDE <win32.mak>\r\n# Begin Target"))
        self.assertEqual([line for _number, line in project.unread], ["!INCLUDE <win32.mak>"])

    def test_workspace(self):
        workspace = upgrade.parse_dsw(as_written(WORKSPACE).decode("ascii"))
        self.assertEqual(workspace.version, "6.00")
        self.assertEqual([(p.name, p.path, p.dependencies) for p in workspace.projects], [
            ("App", ".\\app\\App.dsp", ["Helper", "Plugin", "Gone"]),
            ("Docs", ".\\Docs.dsp", []), ("Gone", ".\\gone\\Gone.dsp", []),
            ("Helper", ".\\HELPER\\Helper.dsp", []), ("Legacy", ".\\Legacy.dsp", []),
            ("Plugin", ".\\plug in\\Plugin.dsp", ["Helper"]), ("Tool", ".\\Tool.dsp", [])])
        self.assertEqual(workspace.projects[0].source_control, ['"$/Suite/App", CAAAAAAA', "."])


class ConfigurationNameTest(unittest.TestCase):
    def test_names(self):
        for full, expected in [("App - Win32 Release", "Release"),
                               ("App - Win32 Unicode Debug", "Unicode Debug"),
                               ("App - Win32 ReleaseWithoutAsm", "ReleaseWithoutAsm"),
                               ("App - Power Macintosh Release", "Power Macintosh Release"),
                               ("Other - Win32 Debug", "Other - Win32 Debug"),
                               ("App - Win32 ", "Win32")]:
            self.assertEqual(upgrade.configuration_name("App", full).strip(), expected)


class SolutionTest(unittest.TestCase):
    def test_files_written(self):
        conversion = Suite.converted()
        root = Suite.path()
        self.assertEqual([os.path.relpath(path, root).replace(os.sep, "/")
                          for path in conversion.files], [
            "Suite.sln",
            "app/App.vcxproj", "app/App.vcxproj.filters",
            "Docs.vcxproj", "Docs.vcxproj.filters",
            "helper/Helper.vcxproj", "helper/Helper.vcxproj.filters",
            "Legacy.vcxproj", "Legacy.vcxproj.filters",
            "plug in/Plugin.vcxproj", "plug in/Plugin.vcxproj.filters",
            "Tool.vcxproj", "Tool.vcxproj.filters"])

    def test_encoding_and_line_ends(self):
        for path, data in Suite.converted().files.items():
            with self.subTest(path=os.path.basename(path)):
                self.assertTrue(data.startswith(upgrade.BOM))
                self.assertNotRegex(data, rb'(?<!\r)\n')
                self.assertNotIn(b"\r\r", data)
        solution = Suite.converted().files[Suite.converted().solution]
        self.assertTrue(solution.startswith(
            upgrade.BOM + b"\r\nMicrosoft Visual Studio Solution File, Format Version 12.00\r\n"
            b"# Visual Studio Version 17\r\n"))
        self.assertTrue(solution.endswith(b"EndGlobal\r\n"))

    def test_projects_and_dependencies(self):
        conversion = Suite.converted()
        text = conversion.text("Suite.sln")
        guids = {p.name: p.guid.upper() for p in conversion.projects}
        self.assertEqual(sorted(guids), ["App", "Docs", "Helper", "Legacy", "Plugin", "Tool"])
        for name, path in [("App", "app\\App.vcxproj"), ("Helper", "helper\\Helper.vcxproj"),
                           ("Plugin", "plug in\\Plugin.vcxproj"), ("Tool", "Tool.vcxproj")]:
            self.assertIn(f'Project("{upgrade.CPP_PROJECT_TYPE}") = "{name}", "{path}", '
                          f'"{guids[name]}"\r\n', text)
        self.assertIn(f'"{guids["App"]}"\r\n\tProjectSection(ProjectDependencies) = postProject'
                      f'\r\n\t\t{guids["Helper"]} = {guids["Helper"]}'
                      f'\r\n\t\t{guids["Plugin"]} = {guids["Plugin"]}'
                      "\r\n\tEndProjectSection\r\nEndProject\r\n", text)
        self.assertNotIn("Gone", text)

    def test_configurations(self):
        conversion = Suite.converted()
        text = conversion.text("Suite.sln")
        guid = {p.name: p.guid.upper() for p in conversion.projects}
        self.assertIn("\tGlobalSection(SolutionConfigurationPlatforms) = preSolution\r\n"
                      "\t\tDebug|Win32 = Debug|Win32\r\n\t\tRelease|Win32 = Release|Win32\r\n"
                      "\t\tUnicode Debug|Win32 = Unicode Debug|Win32\r\n\tEndGlobalSection", text)
        self.assertIn(f"{guid['App']}.Unicode Debug|Win32.ActiveCfg = Unicode Debug|Win32", text)
        self.assertIn(f"{guid['App']}.Unicode Debug|Win32.Build.0 = Unicode Debug|Win32", text)
        # A project without the configuration builds its default one (CFG=).
        self.assertIn(f"{guid['Helper']}.Unicode Debug|Win32.ActiveCfg = Debug|Win32", text)
        self.assertIn(f"{guid['Legacy']}.Debug|Win32.ActiveCfg = Release|Win32", text)

    def test_guids_are_stable_and_distinct(self):
        first = upgrade.convert(Suite.path("Suite.dsw"))
        again = upgrade.convert(Suite.path("Suite.dsw"), toolset="v141_xp")
        self.assertEqual([p.guid for p in first.projects], [p.guid for p in again.projects])
        self.assertEqual(len({p.guid for p in first.projects}), len(first.projects))
        self.assertEqual(first.files, Suite.converted().files)
        self.assertEqual(first.project("App").guid,
                         upgrade.guid("project", "app\\App.dsp"))
        self.assertRegex(first.project("App").guid, r'^\{[0-9a-f]{8}(-[0-9a-f]{4}){3}-[0-9a-f]{12}\}$')

    def test_workspace_notes(self):
        report = Suite.converted().report
        workspace = [note.text for note in report.of("", upgrade.STRUCTURE)]
        self.assertEqual(len(workspace), 2)
        self.assertIn("source-control", workspace[0])
        self.assertIn('project "Gone": `.\\gone\\Gone.dsp` does not exist', workspace[1])
        self.assertTrue(any('dependency on "Gone" is dropped' in note.text
                            for note in report.of("App", upgrade.STRUCTURE)))
        self.assertTrue(any("source-control binding" in note.text
                            for note in report.of("App", upgrade.STRUCTURE)))

    def test_a_project_the_workspace_calls_by_another_name(self):
        path = Suite.path("Renamed.dsw")
        with open(path, "wb") as stream:
            stream.write(as_written(
                "Microsoft Developer Studio Workspace File, Format Version 6.00\n\n"
                'Project: "Compiler"=.\\Tool.dsp - Package Owner=<4>\n'))
        conversion = upgrade.convert(path, os.path.join(Suite.path(), "renamed"))
        self.assertIn('= "Compiler", "Tool.vcxproj", "', conversion.text("Renamed.sln"))
        xml = Xml(conversion.text("Tool.vcxproj"))
        self.assertEqual(xml.one("PropertyGroup[@Label='Globals']/ProjectName").text, "Compiler")
        # Developer Studio built Tool.exe: the .dsp's own name.
        self.assertEqual(xml.properties("Debug")["TargetName"], "Tool")
        self.assertTrue(any('calls itself "Tool"' in note.text
                            for note in conversion.report.of("Compiler", upgrade.STRUCTURE)))
        self.assertIsNone(Suite.xml("Tool.vcxproj").root.find(
            "m:PropertyGroup[@Label='Globals']/m:ProjectName", NS))
        self.assertNotIn("TargetName", Suite.xml("Tool.vcxproj").properties("Debug"))

    def test_a_single_project(self):
        conversion = upgrade.convert(Suite.path("Tool.dsp"), os.path.join(Suite.path(), "one"))
        self.assertEqual([os.path.basename(path) for path in conversion.files],
                         ["Tool.sln", "Tool.vcxproj", "Tool.vcxproj.filters"])
        self.assertIn('= "Tool", "Tool.vcxproj", "', conversion.text("Tool.sln"))


class ProjectShapeTest(unittest.TestCase):
    """The .vcxproj in the order and with the labels Visual Studio writes."""

    def test_skeleton(self):
        text = Suite.converted().text("App.vcxproj")
        self.assertTrue(text.startswith(
            '<?xml version="1.0" encoding="utf-8"?>\r\n'
            f'<Project DefaultTargets="Build" xmlns="{upgrade.XMLNS}">\r\n'
            '  <ItemGroup Label="ProjectConfigurations">\r\n'
            '    <ProjectConfiguration Include="Release|Win32">\r\n'
            '      <Configuration>Release</Configuration>\r\n'
            '      <Platform>Win32</Platform>\r\n'
            '    </ProjectConfiguration>\r\n'))
        self.assertTrue(text.endswith(
            '  <Import Project="$(VCTargetsPath)\\Microsoft.Cpp.targets" />\r\n'
            '  <ImportGroup Label="ExtensionTargets">\r\n  </ImportGroup>\r\n</Project>'))
        order = [text.index(marker) for marker in (
            'Label="ProjectConfigurations"', 'Label="Globals"', "Microsoft.Cpp.Default.props",
            'Label="Configuration"', "Microsoft.Cpp.props", 'Label="ExtensionSettings"',
            'Label="Shared"', 'Label="PropertySheets"', '<PropertyGroup Label="UserMacros" />',
            "<OutDir>", "<ItemDefinitionGroup", "<ClCompile Include", "<ProjectReference",
            "Microsoft.Cpp.targets")]
        self.assertEqual(order, sorted(order))

    def test_configurations_and_globals(self):
        xml = Suite.xml("App.vcxproj")
        self.assertEqual([e.get("Include") for e in
                          xml.all("ItemGroup[@Label='ProjectConfigurations']/ProjectConfiguration")],
                         ["Release|Win32", "Debug|Win32", "Unicode Debug|Win32"])
        globals_ = xml.one("PropertyGroup[@Label='Globals']")
        self.assertEqual({c.tag.split("}")[1]: c.text for c in globals_}, {
            "VCProjectVersion": "17.0", "Keyword": "MFCProj",
            "ProjectGuid": Suite.converted().project("App").guid, "RootNamespace": "App"})
        self.assertEqual(xml.properties("Release", "Configuration"), {
            "ConfigurationType": "Application", "UseDebugLibraries": "false",
            "PlatformToolset": "v143", "UseOfMfc": "Dynamic", "CharacterSet": "MultiByte"})
        self.assertEqual(xml.properties("Unicode Debug", "Configuration"), {
            "ConfigurationType": "Application", "UseDebugLibraries": "true",
            "PlatformToolset": "v143", "UseOfMfc": "Static", "CharacterSet": "NotSet"})
        self.assertEqual(len(xml.all("ImportGroup[@Label='PropertySheets']")), 3)

    def test_toolset_and_sdk(self):
        xml = Suite.xml("Tool.vcxproj", toolset="v141_xp", sdk="7.0")
        self.assertEqual(xml.root.get("ToolsVersion"), "15.0")
        self.assertEqual(xml.properties("Release", "Configuration")["PlatformToolset"], "v141_xp")
        globals_ = {c.tag.split("}")[1]: c.text for c in xml.one("PropertyGroup[@Label='Globals']")}
        self.assertEqual((globals_["VCProjectVersion"], globals_["WindowsTargetPlatformVersion"]),
                         ("15.0", "7.0"))
        solution = Suite.converted(toolset="v141_xp", sdk="7.0").text("Suite.sln")
        self.assertIn("\r\n# Visual Studio 15\r\nVisualStudioVersion = 15.", solution)
        self.assertIsNone(Suite.xml("Tool.vcxproj").root.get("ToolsVersion"))
        self.assertEqual(Suite.xml("Tool.vcxproj", toolset="v142").one(
            "PropertyGroup[@Label='Globals']/VCProjectVersion").text, "16.0")

    def test_target_types(self):
        for suffix, configuration, expected in [
                ("App.vcxproj", "Release", "Application"),
                ("Tool.vcxproj", "Release", "Application"),
                ("Plugin.vcxproj", "Release", "DynamicLibrary"),
                ("Helper.vcxproj", "Release", "StaticLibrary"),
                ("Docs.vcxproj", "Release", "Utility"),
                ("Legacy.vcxproj", "Release", "Makefile")]:
            with self.subTest(project=suffix):
                general = Suite.xml(suffix).properties(configuration, "Configuration")
                self.assertEqual(general["ConfigurationType"], expected)
        self.assertEqual(Suite.xml("Tool.vcxproj").definition("Release", "Link")["SubSystem"],
                         "Console")
        self.assertEqual(Suite.xml("App.vcxproj").definition("Debug", "Link")["SubSystem"],
                         "Windows")


class ApplicationTest(unittest.TestCase):
    def setUp(self):
        self.xml = Suite.xml("App.vcxproj")
        self.report = Suite.converted().report

    def test_directories_and_target(self):
        self.assertEqual(self.xml.properties("Release"), {
            "OutDir": "Release\\", "IntDir": "Release\\obj\\", "IgnoreImportLibrary": "true",
            "LinkIncremental": "false"})
        self.assertEqual(self.xml.properties("Debug"), {"OutDir": "Debug\\", "IntDir": "Debug\\"})
        # /out inside the output directory becomes the target's name.
        self.assertEqual(self.xml.properties("Unicode Debug"), {
            "OutDir": "UDebug\\", "IntDir": "UDebug\\", "TargetName": "AppU"})
        self.assertNotIn("OutputFile", self.xml.definition("Unicode Debug", "Link"))
        # /out elsewhere stays an OutputFile, and is reported.
        self.assertEqual(self.xml.definition("Release", "Link")["OutputFile"], "..\\bin\\App.exe")
        self.assertTrue(any("MSB8012" in note.text and note.configuration == "Release"
                            for note in self.report.of("App", upgrade.STRUCTURE)))

    def test_compiler(self):
        self.assertEqual(self.xml.definition("Release", "ClCompile"), {
            "AdditionalIncludeDirectories":
                "..\\common;C:\\sdk\\include\\;%(AdditionalIncludeDirectories)",
            # A quote inside a define keeps its backslash: CL's command line needs it.
            "PreprocessorDefinitions": 'WIN32;NDEBUG;_WINDOWS;_AFXDLL;_MBCS;VERSION=\\"1.0\\";'
                                       "%(PreprocessorDefinitions)",
            "UndefinePreprocessorDefinitions": "OLD;%(UndefinePreprocessorDefinitions)",
            "Optimization": "MaxSpeed", "InlineFunctionExpansion": "OnlyExplicitInline",
            "OmitFramePointers": "false", "ExceptionHandling": "Sync",
            "RuntimeLibrary": "MultiThreadedDLL", "StructMemberAlignment": "1Byte",
            "RuntimeTypeInfo": "true", "DefaultCharIsUnsigned": "true",
            "CallingConvention": "StdCall", "PrecompiledHeader": "Use",
            "PrecompiledHeaderFile": "stdafx.h",
            "PrecompiledHeaderOutputFile": "Release\\obj\\App.pch",
            "BrowseInformation": "true", "WarningLevel": "Level3",
            "TreatWarningAsError": "true", "DebugInformationFormat": "ProgramDatabase",
            "SuppressStartupBanner": "true",
            "AdditionalOptions": "/QIfist %(AdditionalOptions)"})
        debug = self.xml.definition("Debug", "ClCompile")
        self.assertEqual((debug["Optimization"], debug["RuntimeLibrary"],
                          debug["DebugInformationFormat"], debug["BasicRuntimeChecks"],
                          debug["BrowseInformation"]),
                         ("Disabled", "MultiThreadedDebugDLL", "EditAndContinue",
                          "EnableFastChecks", "true"))
        wide = self.xml.definition("Unicode Debug", "ClCompile")
        self.assertEqual((wide["RuntimeLibrary"], wide["DebugInformationFormat"],
                          wide["WarningLevel"]), ("MultiThreadedDebug", "OldStyle", "Level4"))
        self.assertNotIn("BrowseInformation", wide)

    def test_linker(self):
        self.assertEqual(self.xml.definition("Release", "Link"), {
            "OutputFile": "..\\bin\\App.exe",
            "AdditionalDependencies": "helper.lib;..\\lib\\extra.lib",
            "AdditionalLibraryDirectories": "..\\lib;%(AdditionalLibraryDirectories)",
            "IgnoreSpecificDefaultLibraries": "libc;%(IgnoreSpecificDefaultLibraries)",
            "ModuleDefinitionFile": "App.def", "DelayLoadDLLs": "foo.dll;%(DelayLoadDLLs)",
            "GenerateDebugInformation": "true", "ProgramDatabaseFile": "Release\\App.pdb",
            "GenerateMapFile": "true", "MapFileName": "Release\\App.map",
            "SubSystem": "Windows", "MinimumRequiredVersion": "4.0",
            "StackReserveSize": "0x100000", "StackCommitSize": "0x1000",
            "OptimizeReferences": "true", "EnableCOMDATFolding": "true",
            "EntryPointSymbol": "WinMainCRTStartup", "BaseAddress": "0x10000000",
            "FixedBaseAddress": "false", "ImportLibrary": "Release\\App.lib",
            "TargetMachine": "MachineX86", "SuppressStartupBanner": "true",
            "AdditionalOptions": "/swaprun:net %(AdditionalOptions)"})
        self.assertEqual(self.xml.definition("Unicode Debug", "Link"), {
            "ModuleDefinitionFile": "App.def", "GenerateDebugInformation": "true",
            "SubSystem": "Windows", "EntryPointSymbol": "wWinMainCRTStartup",
            "TargetMachine": "MachineX86", "SuppressStartupBanner": "true"})

    def test_resources_midl_browse(self):
        self.assertEqual(self.xml.definition("Release", "ResourceCompile"), {
            "AdditionalIncludeDirectories": "res;%(AdditionalIncludeDirectories)",
            "PreprocessorDefinitions": "NDEBUG;_AFXDLL;%(PreprocessorDefinitions)",
            "Culture": "0x0409"})
        self.assertEqual(self.xml.definition("Release", "Midl"), {
            "PreprocessorDefinitions": "NDEBUG;%(PreprocessorDefinitions)",
            "SuppressStartupBanner": "true", "MkTypLibCompatible": "true",
            "TargetEnvironment": "Win32"})
        self.assertEqual(self.xml.definition("Release", "Bscmake"), {
            "OutputFile": "Release\\App.bsc", "SuppressStartupBanner": "true"})

    def test_build_events(self):
        self.assertEqual(self.xml.definition("Release", "PreLinkEvent"), {
            "Command": "stamp.exe Release\\obj\\ver.obj", "Message": "Stamping"})
        self.assertEqual(self.xml.definition("Release", "PostBuildEvent"), {
            "Command": "copy ..\\bin\\App.exe ..\\dist\n"
                       "echo 100%25DATE%25 done > .\\Release\\done.txt\n"
                       '"$(MSDEVDIR)\\tool" Suite',
            "Message": "Copying App"})
        self.assertIn('<Command>copy ..\\bin\\App.exe ..\\dist\r\necho 100%25DATE%25 done &gt; ',
                      self.xml.text)
        with self.assertRaises(AssertionError):
            self.xml.definition("Debug", "PostBuildEvent")
        self.assertTrue(any("`$(MSDEVDIR)`" in note.text
                            for note in self.report.of("App", upgrade.STRUCTURE)))

    def test_item_types(self):
        kinds = {}
        for group in self.xml.all("ItemGroup"):
            for item in group:
                if item.get("Include") and "ProjectConfiguration" not in item.tag:
                    kinds[item.get("Include")] = item.tag.split("}")[1]
        self.assertEqual(kinds, {
            "App.cpp": "ClCompile", "StdAfx.cpp": "ClCompile",
            "..\\common\\My Util.cpp": "ClCompile", "App.h": "ClInclude",
            "App.rc": "ResourceCompile", "App.odl": "Midl", "parser.y": "CustomBuild",
            "iface.idl": "CustomBuild", "App.def": "None", "ReadMe.txt": "None",
            "..\\helper\\Helper.vcxproj": "ProjectReference",
            "..\\plug in\\Plugin.vcxproj": "ProjectReference"})

    def test_project_references(self):
        conversion = Suite.converted()
        reference = self.xml.item("ProjectReference", "..\\helper\\Helper.vcxproj")
        self.assertEqual([c.text for c in reference], [conversion.project("Helper").guid])

    def test_per_file_settings_without_a_configuration_block_hold_in_every_configuration(self):
        item = self.xml.item("ClCompile", "StdAfx.cpp")
        self.assertEqual([(c.tag.split("}")[1], c.get("Condition"), c.text) for c in item], [
            ("PrecompiledHeader", release("Release"), "Create"),
            ("PrecompiledHeader", release("Debug"), "Create"),
            ("PrecompiledHeader", release("Unicode Debug"), "Create")])
        self.assertEqual(self.xml.metadata("ResourceCompile", "App.rc", "Debug"), {
            "AdditionalIncludeDirectories": "%(AdditionalIncludeDirectories);res\\uk",
            "Culture": "0x0809"})
        self.assertEqual(self.xml.metadata("Midl", "App.odl", "Release"), {
            "TypeLibraryName": "App.tlb", "HeaderFileName": "App_h.h",
            "GenerateStublessProxies": "true"})

    def test_per_file_settings_inside_configuration_blocks(self):
        include = "..\\common\\My Util.cpp"
        self.assertEqual(self.xml.metadata("ClCompile", include, "Release"), {
            "AdditionalIncludeDirectories": "%(AdditionalIncludeDirectories);..\\common\\inc",
            "PreprocessorDefinitions": 'WIN32;_WINDOWS;_AFXDLL;_MBCS;VERSION=\\"1.0\\";UTIL_FAST',
            "Optimization": "MinSpace", "CallingConvention": "Cdecl",
            "TreatWarningAsError": "false"})
        self.assertEqual(self.xml.metadata("ClCompile", include, "Debug"),
                         {"ExcludedFromBuild": "true"})
        self.assertEqual(self.xml.metadata("ClCompile", include, "Unicode Debug"), {
            "ObjectFileName": "UDebug\\util\\", "PrecompiledHeader": "NotUsing"})
        conditions = {c.get("Condition") for c in self.xml.item("ClCompile", include)}
        self.assertEqual(conditions, {release("Release"), release("Debug"),
                                      release("Unicode Debug")})
        self.assertEqual(self.xml.metadata("ClCompile", "App.cpp"), {})

    def test_custom_build_step_of_a_file(self):
        self.assertEqual(self.xml.metadata("CustomBuild", "parser.y", "Release"), {
            "FileType": "Document",
            "Command": "bison -d .\\parser.y -o parser.cpp\n"
                       "echo built %40(now) > Release\\obj\\parser.stamp",
            "Message": "Running bison on .\\parser.y",
            "Outputs": "parser.cpp;parser.h",
            "AdditionalInputs": "skeleton.c;..\\common\\tokens.h"})
        self.assertEqual(self.xml.metadata("CustomBuild", "parser.y", "Debug"), {
            "FileType": "Document", "Command": "bison -t .\\parser.y -o parser.cpp",
            "Outputs": "parser.cpp"})
        # No step in the third configuration: the file is not built there.
        self.assertEqual(self.xml.metadata("CustomBuild", "parser.y", "Unicode Debug"),
                         {"FileType": "Document", "ExcludedFromBuild": "true"})

    def test_custom_build_step_with_two_outputs_runs_its_commands_once(self):
        for configuration in ("Release", "Debug", "Unicode Debug"):
            self.assertEqual(self.xml.metadata("CustomBuild", "iface.idl", configuration), {
                "FileType": "Document",
                "Command": "midl /h iface.h /iid iface_i.c .\\iface.idl\necho generated",
                "Outputs": "iface.h;iface_i.c"})

    def test_a_def_file_of_the_project_goes_to_the_linker(self):
        self.assertTrue(any(note.subject == ".\\App.def" and "ModuleDefinitionFile" in note.text
                            for note in self.report.of("App", upgrade.STRUCTURE)))

    def test_report_lists_what_has_no_equivalent(self):
        def subjects(kind):
            return {note.subject for note in self.report.of("App", kind)}
        self.assertEqual(subjects(upgrade.APPROXIMATED), {"/GX", "/GZ", "/Fr", "CharacterSet"})
        self.assertEqual(subjects(upgrade.DROPPED),
                         {"/G6", "/FD", "/Gm", "/pdbtype:sept", "/mapinfo:lines"})
        self.assertEqual(subjects(upgrade.VERBATIM), {"/QIfist", "/swaprun:net"})
        self.assertEqual([note.configuration for note in self.report.of("App", upgrade.DROPPED)
                          if note.subject == "/G6"], ["Release"])

    def test_report_lists_every_per_file_setting(self):
        notes = self.report.of("App", upgrade.PER_FILE)
        by_file = {}
        for note in notes:
            by_file.setdefault(note.file, []).append(note)
        self.assertEqual(sorted(by_file), ["..\\common\\My Util.cpp", ".\\App.h", ".\\App.odl",
                                           ".\\App.rc", ".\\StdAfx.cpp", ".\\iface.idl",
                                           ".\\parser.y"])
        self.assertEqual({note.configuration for note in by_file[".\\StdAfx.cpp"]},
                         {"Release", "Debug", "Unicode Debug"})
        self.assertEqual(by_file[".\\StdAfx.cpp"][0].subject, '# ADD CPP /Yc"stdafx.h"')
        self.assertEqual(by_file[".\\StdAfx.cpp"][0].text, "PrecompiledHeader Create")
        header = by_file[".\\App.h"][0]
        self.assertIn("do not apply to a ClInclude item", header.text)
        util = {note.configuration: note for note in by_file["..\\common\\My Util.cpp"]}
        self.assertIn("replacing the project's list", util["Release"].text)
        self.assertEqual(util["Debug"].text, "ExcludedFromBuild true")
        markdown = self.report.markdown()
        self.assertIn("### Per-file settings", markdown)
        self.assertIn('- `# ADD CPP /Yc"stdafx.h"`: PrecompiledHeader Create '
                      "(1 file: .\\StdAfx.cpp)", markdown)
        self.assertIn("- `/G6`: Pentium Pro code selection no longer exists [Release]", markdown)

    def test_filters(self):
        xml = Suite.xml("App.vcxproj.filters")
        self.assertEqual(xml.root.get("ToolsVersion"), "4.0")
        filters = xml.all("ItemGroup/Filter")
        self.assertEqual([f.get("Include") for f in filters],
                         ["Source Files", "Source Files\\Generated", "Header Files"])
        self.assertEqual(filters[0].find("m:Extensions", NS).text,
                         "cpp;c;cxx;rc;def;r;odl;idl;hpj;bat")
        self.assertIsNone(filters[1].find("m:Extensions", NS))
        identifiers = [f.find("m:UniqueIdentifier", NS).text for f in filters]
        self.assertEqual(len(set(identifiers)), 3)
        self.assertEqual(identifiers, [f.find("m:UniqueIdentifier", NS).text for f in
                                       Xml(upgrade.convert(Suite.path("Suite.dsw"))
                                           .text("App.vcxproj.filters")).all("ItemGroup/Filter")])
        self.assertEqual(xml.metadata("CustomBuild", "parser.y"),
                         {"Filter": "Source Files\\Generated"})
        self.assertEqual(xml.metadata("ClInclude", "App.h"), {"Filter": "Header Files"})
        self.assertEqual(xml.metadata("None", "ReadMe.txt"), {})
        project_items = {i.get("Include") for g in self.xml.all("ItemGroup") for i in g
                         if i.tag.split("}")[1] in upgrade.ITEM_ORDER}
        filter_items = {i.get("Include") for g in xml.all("ItemGroup") for i in g
                        if i.tag.split("}")[1] != "Filter"}
        self.assertEqual(project_items, filter_items)


class OtherProjectsTest(unittest.TestCase):
    def test_console_tool(self):
        xml = Suite.xml("Tool.vcxproj")
        report = Suite.converted().report
        self.assertEqual(xml.properties("Release", "Configuration")["CharacterSet"], "Unicode")
        self.assertEqual(xml.properties("Release"), {
            "OutDir": ".\\", "IntDir": "obj\\", "LinkIncremental": "true"})
        self.assertEqual(xml.definition("Release", "ClCompile"), {
            "PreprocessorDefinitions": "WIN32;NDEBUG;FAST=1;_CONSOLE;_UNICODE;UNICODE;"
                                       "%(PreprocessorDefinitions)",
            "UndefineAllPreprocessorDefinitions": "true", "IgnoreStandardIncludePath": "true",
            "ForcedIncludeFiles": "prefix.h;..\\common\\pre.h;%(ForcedIncludeFiles)",
            "Optimization": "Custom", "InlineFunctionExpansion": "OnlyExplicitInline",
            "IntrinsicFunctions": "true", "FavorSizeOrSpeed": "Speed",
            "OmitFramePointers": "true", "StringPooling": "true",
            "FunctionLevelLinking": "true", "ExceptionHandling": "Async",
            "RuntimeLibrary": "MultiThreaded", "RuntimeTypeInfo": "false",
            "DisableLanguageExtensions": "true", "CompileAs": "CompileAsCpp",
            "PrecompiledHeader": "NotUsing", "ObjectFileName": "obj\\",
            "ProgramDataBaseFileName": "obj\\tool.pdb",
            "AssemblerOutput": "AssemblyAndSourceCode", "AssemblerListingLocation": "obj\\",
            "WarningLevel": "TurnOffAllWarnings", "DebugInformationFormat": "None",
            "OmitDefaultLibName": "true", "SuppressStartupBanner": "true",
            "AdditionalOptions": "/Og /vmg %(AdditionalOptions)"})
        self.assertEqual(xml.definition("Release", "Link"), {
            "AdditionalDependencies": "kernel32.lib", "IgnoreAllDefaultLibraries": "true",
            "ForceSymbolReferences": "_forced;%(ForceSymbolReferences)",
            "GenerateDebugInformation": "true", "GenerateMapFile": "true",
            "MapExports": "true", "SubSystem": "Console", "HeapReserveSize": "0x200000",
            "LargeAddressAware": "true", "FunctionOrder": "order.txt", "SetChecksum": "true",
            "TargetMachine": "MachineX86", "ForceFileOutput": "MultiplyDefinedSymbolOnly",
            "Version": "1.2", "SectionAlignment": "4096", "SuppressStartupBanner": "true",
            "AdditionalOptions": "/verbose %(AdditionalOptions)"})

        def subjects(kind, configuration):
            return [note.subject for note in report.of("Tool", kind)
                    if note.configuration == configuration]
        self.assertEqual(subjects(upgrade.DROPPED, "Release"),
                         ["/G5", "/pdb:none", "/debugtype:coff", "/opt:nowin98", "/link50compat"])
        self.assertEqual(subjects(upgrade.APPROXIMATED, "Release"),
                         ["/Gf", '/YX"all.h"', "(no /M switch)"])
        self.assertEqual(subjects(upgrade.VERBATIM, "Release"), ["/Og", "/vmg", "/verbose"])
        self.assertTrue(any(note.subject == "CPP=xicl6.exe"
                            for note in report.of("Tool", upgrade.STRUCTURE)))
        self.assertTrue(any(note.subject == "# PROP Target_Dir bin"
                            for note in report.of("Tool", upgrade.STRUCTURE)))

    def test_console_tool_debug(self):
        xml = Suite.xml("Tool.vcxproj")
        report = Suite.converted().report
        compiler = xml.definition("Debug", "ClCompile")
        # /Od /O2: the later level holds.
        self.assertEqual((compiler["Optimization"], compiler["RuntimeLibrary"],
                          compiler["ExceptionHandling"], compiler["RuntimeTypeInfo"],
                          compiler["DebugInformationFormat"]),
                         ("MaxSpeed", "MultiThreadedDebug", "false", "false", "None"))
        self.assertEqual(xml.definition("Debug", "Link")["AdditionalOptions"],
                         "/machine:ALPHA %(AdditionalOptions)")
        dropped = [note.subject for note in report.of("Tool", upgrade.DROPPED)
                   if note.configuration == "Debug"]
        self.assertEqual(dropped, ["/Zd", "/Oa", "/Ow", "/Op-", "/Gi", "/Yd"])
        self.assertTrue(any(note.subject == "/MLd" and "single-threaded" in note.text
                            for note in report.of("Tool", upgrade.APPROXIMATED)))

    def test_a_custom_build_step_replaces_the_files_own_tool(self):
        xml = Suite.xml("Tool.vcxproj")
        self.assertEqual(xml.metadata("CustomBuild", "fast.asm", "Debug"), {
            "FileType": "Document",
            "Command": 'ml /c /coff /Fo".\\obj\\fast.obj" .\\fast.asm',
            "Message": "Assembling", "Outputs": ".\\obj\\fast.obj",
            "AdditionalInputs": ".\\macros.inc"})
        self.assertEqual(xml.metadata("CustomBuild", "mixed.c", "Release")["Outputs"], "mixed.out")
        self.assertEqual(xml.metadata("CustomBuild", "mixed.c", "Debug"),
                         {"FileType": "Document", "ExcludedFromBuild": "true"})
        self.assertTrue(any(note.file == ".\\mixed.c" and "no longer built by its own tool"
                            in note.text
                            for note in Suite.converted().report.of("Tool", upgrade.STRUCTURE)))
        self.assertEqual([i.get("Include") for i in xml.all("ItemGroup/ClCompile")], ["main.c"])

    def test_static_library(self):
        xml = Suite.xml("Helper.vcxproj")
        report = Suite.converted().report
        self.assertEqual(xml.properties("Release", "Configuration"), {
            "ConfigurationType": "StaticLibrary", "UseDebugLibraries": "false",
            "PlatformToolset": "v143", "UseOfMfc": "Dynamic", "CharacterSet": "NotSet"})
        self.assertEqual(xml.properties("Debug", "Configuration")["UseOfMfc"], "Static")
        self.assertEqual(xml.properties("Release"), {
            "OutDir": "Release\\", "IntDir": "Release\\", "TargetName": "helper"})
        self.assertEqual(xml.definition("Release", "Lib"), {
            "OutputFile": "..\\lib\\helper.lib", "AdditionalDependencies": "other.lib",
            "AdditionalLibraryDirectories": "..\\thirdparty;%(AdditionalLibraryDirectories)",
            "IgnoreSpecificDefaultLibraries": "libcd;%(IgnoreSpecificDefaultLibraries)",
            "TargetMachine": "MachineX86", "SuppressStartupBanner": "true",
            "AdditionalOptions": "/ignore:4006 %(AdditionalOptions)"})
        self.assertEqual(xml.definition("Debug", "Lib"), {"SuppressStartupBanner": "true"})
        with self.assertRaises(AssertionError):
            xml.definition("Release", "Link")
        self.assertEqual(xml.definition("Release", "ClCompile")["RuntimeLibrary"], "MultiThreaded")
        self.assertEqual(xml.definition("Debug", "ClCompile")["RuntimeLibrary"],
                         "MultiThreadedDebug")
        self.assertEqual({note.subject for note in report.of("Helper", upgrade.APPROXIMATED)},
                         {"/ML", "/MLd", "/YX"})
        self.assertEqual(xml.metadata("ClCompile", "debugonly.cpp"), {"ExcludedFromBuild": "true"})
        self.assertEqual(xml.item("ClCompile", "debugonly.cpp")[0].get("Condition"),
                         release("Release"))
        self.assertEqual(xml.item("Library", "..\\thirdparty\\prebuilt.lib").get("Include"),
                         "..\\thirdparty\\prebuilt.lib")
        self.assertEqual(len(xml.all("ItemGroup/Object[@Include='blob.obj']")), 1)

    def test_dynamic_library_with_settings_outside_configuration_blocks(self):
        xml = Suite.xml("Plugin.vcxproj")
        report = Suite.converted().report
        self.assertEqual(xml.properties("Release"), {"OutDir": "Out\\", "IntDir": "Out\\"})
        release_ = xml.definition("Release", "ClCompile")
        debug = xml.definition("Debug", "ClCompile")
        self.assertEqual((release_["Optimization"], release_["RuntimeLibrary"]),
                         ("MaxSpeed", "MultiThreadedDLL"))
        self.assertEqual((debug["Optimization"], debug["RuntimeLibrary"],
                          debug["DebugInformationFormat"]),
                         ("Disabled", "MultiThreadedDebugDLL", "ProgramDatabase"))
        self.assertEqual(xml.properties("Debug", "Configuration")["UseDebugLibraries"], "true")
        # An explicit /def wins over the .def file listed in the project.
        self.assertEqual(xml.definition("Release", "Link"), {
            "ModuleDefinitionFile": "exports\\Plugin.def", "GenerateDebugInformation": "false",
            "TargetMachine": "MachineX86", "SuppressStartupBanner": "true",
            "AdditionalOptions": "/export:Extra %(AdditionalOptions)"})
        self.assertEqual(xml.definition("Release", "Midl"), {
            "AdditionalIncludeDirectories": "idl;%(AdditionalIncludeDirectories)",
            "PreprocessorDefinitions": "NDEBUG;%(PreprocessorDefinitions)",
            "SuppressStartupBanner": "true", "TargetEnvironment": "Win32",
            "OutputDirectory": "gen", "ProxyFileName": "p.c", "DllDataFileName": "d.c",
            "InterfaceIdentifierFileName": "i.c",
            "AdditionalOptions": "/char signed %(AdditionalOptions)"})
        for configuration in ("Release", "Debug"):
            self.assertEqual(xml.definition(configuration, "CustomBuildStep"), {
                "Command": 'regsvr32 /s /c ".\\Out\\Plugin.dll"\n'
                           'echo regsvr32 exec. time > ".\\Out\\regsvr32.trg"',
                "Message": "Registering Plugin", "Outputs": ".\\Out\\regsvr32.trg",
                "Inputs": "$(TargetPath)"})
        self.assertEqual([c.text for c in xml.item("ProjectReference",
                                                   "..\\helper\\Helper.vcxproj")],
                         [Suite.converted().project("Helper").guid])
        self.assertFalse([n for n in report.of("Plugin", upgrade.STRUCTURE) if "/dll" in n.subject])

    def test_generic_project(self):
        xml = Suite.xml("Docs.vcxproj")
        report = Suite.converted().report
        self.assertEqual([e.get("Include") for e in
                          xml.all("ItemGroup[@Label='ProjectConfigurations']/ProjectConfiguration")],
                         ["Release|Win32", "Debug|Win32"])
        self.assertEqual(xml.all("ItemDefinitionGroup"), [])
        self.assertEqual(xml.metadata("CustomBuild", "manual.hpj", "Release"), {
            "FileType": "Document", "Command": '".\\makehelp.bat" .',
            "Message": "Making help file...", "Outputs": ".\\Help\\manual.hlp",
            "AdditionalInputs": "manual.rtf"})
        notes = [note.text for note in report.of("Docs", upgrade.STRUCTURE)]
        self.assertTrue(any('"Docs - Power Macintosh Release" is based on "Power Macintosh '
                            'Generic Project", not an x86 target; left out' in text
                            for text in notes))
        self.assertTrue(any(note.subject == "# PROP Mystery_Setting 7"
                            for note in report.of("Docs", upgrade.STRUCTURE)))

    def test_external_target(self):
        xml = Suite.xml("Legacy.vcxproj")
        self.assertEqual(xml.properties("Release"), {
            "OutDir": "Release\\", "IntDir": "Release\\",
            "NMakeBuildCommandLine": "NMAKE /f Legacy.mak",
            "NMakeReBuildCommandLine": "NMAKE /f Legacy.mak /a", "NMakeOutput": "Legacy.exe"})
        self.assertEqual(xml.all("ItemDefinitionGroup"), [])
        self.assertEqual(xml.item("None", "Legacy.mak").get("Include"), "Legacy.mak")


class OtherDirectoryTest(unittest.TestCase):
    """--out: the project files lie elsewhere and name the same files."""

    def setUp(self):
        self.conversion = Suite.converted("vs/2022")
        self.xml = Xml(self.conversion.text("App.vcxproj"))

    def test_layout(self):
        root = os.path.join(Suite.path(), "vs", "2022")
        self.assertEqual([os.path.relpath(path, root).replace(os.sep, "/")
                          for path in self.conversion.files][:5], [
            "Suite.sln", "app/App.vcxproj", "app/App.vcxproj.filters", "Docs.vcxproj",
            "Docs.vcxproj.filters"])
        self.assertEqual([p.guid for p in self.conversion.projects],
                         [p.guid for p in Suite.converted().projects])

    def test_paths_name_the_same_files(self):
        back = "..\\..\\..\\app"
        self.assertEqual(self.xml.properties("Release")["OutDir"], f"{back}\\Release\\")
        self.assertEqual(self.xml.properties("Release")["IntDir"], f"{back}\\Release\\obj\\")
        compiler = self.xml.definition("Release", "ClCompile")
        self.assertEqual(compiler["AdditionalIncludeDirectories"],
                         "..\\..\\..\\common;C:\\sdk\\include\\;%(AdditionalIncludeDirectories)")
        self.assertEqual(compiler["PrecompiledHeaderFile"], "stdafx.h")
        self.assertEqual(compiler["PrecompiledHeaderOutputFile"], f"{back}\\Release\\obj\\App.pch")
        linker = self.xml.definition("Release", "Link")
        self.assertEqual(linker["OutputFile"], "..\\..\\..\\bin\\App.exe")
        self.assertEqual(linker["ModuleDefinitionFile"], f"{back}\\App.def")
        # A library named without a directory was found through the current
        # directory or LIB: the .dsp's directory heads the search path.
        self.assertEqual(linker["AdditionalDependencies"], "helper.lib;..\\..\\..\\lib\\extra.lib")
        self.assertEqual(linker["AdditionalLibraryDirectories"],
                         f"{back};..\\..\\..\\lib;%(AdditionalLibraryDirectories)")
        self.assertEqual(self.xml.definition("Release", "ResourceCompile")
                         ["AdditionalIncludeDirectories"],
                         f"{back};{back}\\res;%(AdditionalIncludeDirectories)")
        self.assertEqual(self.xml.metadata("ClCompile", "..\\..\\..\\common\\My Util.cpp",
                                           "Release")["AdditionalIncludeDirectories"],
                         "%(AdditionalIncludeDirectories);..\\..\\..\\common\\inc")
        self.assertEqual(self.xml.item("ProjectReference", "..\\helper\\Helper.vcxproj")
                         .get("Include"), "..\\helper\\Helper.vcxproj")

    def test_build_steps_run_in_the_original_directory(self):
        self.assertEqual(self.xml.definition("Release", "PreLinkEvent")["Command"],
                         'cd /d "$(ProjectDir)..\\..\\..\\app"\nstamp.exe Release\\obj\\ver.obj')
        step = self.xml.metadata("CustomBuild", "..\\..\\..\\app\\parser.y", "Debug")
        self.assertEqual(step["Command"], 'cd /d "$(ProjectDir)..\\..\\..\\app"\n'
                                          "bison -t .\\parser.y -o parser.cpp")
        self.assertEqual(step["Outputs"], "..\\..\\..\\app\\parser.cpp")
        self.assertTrue(any("not in the .dsp's directory" in note.text
                            for note in self.conversion.report.of("App", upgrade.STRUCTURE)))

    def test_write(self):
        target = os.path.join(Suite.path(), "written")
        conversion = upgrade.convert(Suite.path("Suite.dsw"), target)
        changed = upgrade.write(conversion, report=True)
        self.assertEqual(len(changed), len(conversion.files) + 1)
        self.assertTrue(os.path.isfile(os.path.join(target, "plug in", "Plugin.vcxproj.filters")))
        with open(os.path.join(target, "Suite.upgrade.md"), encoding="utf-8") as stream:
            self.assertEqual(stream.read(), conversion.report.markdown())
        self.assertEqual(upgrade.write(conversion, report=True), [])

    def test_command_line(self):
        target = os.path.join(Suite.path(), "cli")
        messages = io.StringIO()
        with contextlib.redirect_stderr(messages):
            self.assertEqual(upgrade.main([Suite.path("Suite.dsw"), "--out", target,
                                           "--toolset", "v142", "--quiet"]), 0)
            self.assertEqual(upgrade.main([Suite.path("Suite.sln")]), 1)
        self.assertIn("13 of 13 files written", messages.getvalue())
        self.assertIn("No such file", messages.getvalue())
        with open(os.path.join(target, "Tool.vcxproj"), encoding="utf-8-sig") as stream:
            text = stream.read()
        self.assertIn("<PlatformToolset>v142</PlatformToolset>", text)
        self.assertIn("<WindowsTargetPlatformVersion>10.0</WindowsTargetPlatformVersion>", text)


class DamagedFilesTest(unittest.TestCase):
    """A file cut short or missing a line is read as far as it goes."""

    def test_no_line_is_needed_for_the_rest_to_be_read(self):
        with tempfile.TemporaryDirectory(prefix="dsp2vcxproj-") as directory:
            path = os.path.join(directory, "Damaged.dsp")
            for name in ("app/App.dsp", "Tool.dsp", "plug in/Plugin.dsp"):
                lines = as_written(FIXTURES[name]).split(b"\r\n")
                for cut in range(len(lines)):
                    for damaged in (lines[:cut], lines[:cut] + lines[cut + 1:]):
                        with open(path, "wb") as stream:
                            stream.write(b"\r\n".join(damaged))
                        conversion = upgrade.convert(path)
                        self.assertTrue(conversion.report.markdown())
                        for data in conversion.files.values():
                            if not data.startswith(upgrade.BOM + b"\r\n"):
                                ET.fromstring(data)

    def test_an_output_named_through_a_macro(self):
        with tempfile.TemporaryDirectory(prefix="dsp2vcxproj-") as directory:
            path = os.path.join(directory, "Tool.dsp")
            with open(path, "wb") as stream:
                stream.write(as_written(TOOL.replace(
                    "/subsystem:console /debug /machine:ALPHA",
                    '/subsystem:console /out:"$(OUTDIR)\\tool2.exe" /pdb:"$(OutDir)\\t.pdb"')))
            xml = Xml(upgrade.convert(path).text("Tool.vcxproj"))
        self.assertEqual(xml.properties("Debug"), {
            "OutDir": "Debug\\", "IntDir": "Debug\\", "TargetName": "tool2"})
        self.assertNotIn("OutputFile", xml.definition("Debug", "Link"))
        self.assertEqual(xml.definition("Debug", "Link")["ProgramDatabaseFile"],
                         "$(OutDir)\\t.pdb")


class ReportTest(unittest.TestCase):
    def test_markdown(self):
        report = Suite.converted().report
        text = report.markdown()
        self.assertTrue(text.startswith("# Upgrade report: Suite.dsw -> Suite.sln\n"))
        self.assertIn(upgrade.LIMITS, text)
        self.assertIn("not a guaranteed build", text)
        self.assertIn("is not verified", text)
        self.assertIn("## Project App\n\n`app\\App.dsp` -> `app\\App.vcxproj`\n\n"
                      'Configurations: `Release|Win32` (was "App - Win32 Release"); ', text)
        self.assertIn("- `Suite.sln`\n- `app\\App.vcxproj`\n", text)
        self.assertIn("## Workspace\n\n- the workspace's source-control bindings", text)
        # A note that holds in every configuration is not tagged with them.
        self.assertRegex(text, r'- `/GX`: ExceptionHandling Sync \(/EHsc\)[^\n\[]*\n')

    def test_a_project_with_nothing_to_report_says_so(self):
        report = Suite.converted().report
        self.assertEqual(report.of("Legacy", upgrade.APPROXIMATED), [])
        text = report.markdown()
        section = text[text.index("## Project Legacy"):text.index("## Project Plugin")]
        self.assertIn("### Other", section)
        self.assertNotIn("### Options", section)


@unittest.skipIf(ROOT is None, "not inside the source tree")
class ZlibTest(unittest.TestCase):
    """zlib 1.1.3's contributed workspaces: Developer Studio 5 files, five
    configurations, one of them for the Alpha, cached dependency lists."""

    def source(self, directory: str, name: str) -> str:
        return os.path.join(ROOT, "vendor", "zlib-1.1.3", "contrib", directory, name)

    def test_parse(self):
        for directory in ("asm386", "minizip"):
            with self.subTest(directory=directory):
                with open(self.source(directory, "zlibvc.dsp"), "rb") as stream:
                    project = upgrade.parse_dsp(upgrade.decode(stream.read()))
                self.assertEqual((project.name, project.version), ("zlibvc", "5.00"))
                self.assertEqual(project.target_types, {
                    "Win32 (x86) Dynamic-Link Library": 0x0102,
                    "Win32 (ALPHA) Dynamic-Link Library": 0x0602})
                self.assertEqual(project.names, [
                    "zlibvc - Win32 Release", "zlibvc - Win32 Debug", "zlibvc - Win32 ReleaseAxp",
                    "zlibvc - Win32 ReleaseWithoutAsm", "zlibvc - Win32 ReleaseWithoutCrtdll"])
                self.assertEqual(project.target_code("zlibvc - Win32 ReleaseAxp"), 0x0602)
                self.assertEqual(project.target_code("zlibvc - Win32 ReleaseWithoutAsm"), 0x0102)
                self.assertEqual(project.unread, [])
                self.assertEqual(len(project.files), 28)
                self.assertEqual([g.path for g in project.groups],
                                 [("Source Files",), ("Header Files",), ("Resource Files",)])
                release_ = project.configurations["zlibvc - Win32 Release"]
                self.assertEqual(release_.props["Output_Dir"], ".\\Release")
                self.assertEqual(release_.macros["LINK32"], "link.exe")
                self.assertIn(("SUBTRACT", "CPP", "/YX"), release_.tools)
                self.assertIn(("SUBTRACT", "LINK32", "/pdb:none"), release_.tools)
                adler = project.files[0]
                self.assertEqual(adler.path, ".\\adler32.c")
                # The cached dependency lists (DEP_CPP_...) are not settings.
                self.assertEqual(adler.configurations, {})

    def test_workspace_names_a_project_file_that_is_not_shipped(self):
        with open(self.source("asm386", "zlibvc.dsw"), "rb") as stream:
            workspace = upgrade.parse_dsw(upgrade.decode(stream.read()))
        self.assertEqual(workspace.version, "5.00")
        self.assertEqual([(p.name, p.path) for p in workspace.projects],
                         [("zlibstat", ".\\zlibstat.dsp"), ("zlibvc", ".\\zlibvc.dsp")])

    def test_convert(self):
        for directory in ("asm386", "minizip"):
            with self.subTest(directory=directory):
                conversion = upgrade.convert(self.source(directory, "zlibvc.dsw"))
                self.assertEqual([os.path.basename(path) for path in conversion.files],
                                 ["zlibvc.sln", "zlibvc.vcxproj", "zlibvc.vcxproj.filters"])
                xml = Xml(conversion.text("zlibvc.vcxproj"))
                configurations = ["Release", "Debug", "ReleaseWithoutAsm", "ReleaseWithoutCrtdll"]
                self.assertEqual(
                    [e.get("Include") for e in xml.all(
                        "ItemGroup[@Label='ProjectConfigurations']/ProjectConfiguration")],
                    [f"{name}|Win32" for name in configurations])
                for name in configurations:
                    self.assertEqual(xml.properties(name, "Configuration")["ConfigurationType"],
                                     "DynamicLibrary")
                self.assertEqual(xml.properties("ReleaseWithoutAsm"), {
                    "OutDir": "zlibvc_0\\", "IntDir": "zlibvc_0\\", "TargetName": "zlib"})
                self.assertEqual(xml.properties("Release"), {
                    "OutDir": ".\\Release\\", "IntDir": ".\\Release\\", "TargetName": "zlib"})
                compiler = xml.definition("Release", "ClCompile")
                self.assertEqual(
                    compiler["PreprocessorDefinitions"],
                    "NDEBUG;WIN32;_WINDOWS;_WINDLL;_WIN32;BUILD_ZLIBDLL;ZLIB_DLL;"
                    "DYNAMIC_CRC_TABLE;ASMV;%(PreprocessorDefinitions)")
                self.assertEqual((compiler["AssemblerOutput"], compiler["BrowseInformation"],
                                  compiler["PrecompiledHeader"]), ("All", "true", "NotUsing"))
                self.assertNotIn("ASMV", xml.definition("ReleaseWithoutAsm", "ClCompile")
                                 ["PreprocessorDefinitions"])
                linker = xml.definition("Release", "Link")
                self.assertEqual(linker["AdditionalDependencies"].split(";")[0], "gvmat32.obj")
                self.assertEqual((linker["IgnoreAllDefaultLibraries"], linker["GenerateMapFile"],
                                  linker["ModuleDefinitionFile"]), ("true", "true", "zlibvc.def"))
                self.assertEqual(xml.definition("Release", "ResourceCompile")["Culture"], "0x040c")
                self.assertEqual(xml.definition("Debug", "Link")["GenerateDebugInformation"],
                                 "true")
                self.assertEqual(len(xml.all("ItemGroup/ClCompile")), 17)
                self.assertEqual(len(xml.all("ItemGroup/ClInclude")), 9)
                self.assertEqual(len(xml.all("ItemGroup/ClCompile/*")), 0)
                self.assertEqual(xml.item("ResourceCompile", "zlib.rc").get("Include"), "zlib.rc")
                report = conversion.report
                self.assertTrue(any("zlibstat" in note.text
                                    for note in report.of("", upgrade.STRUCTURE)))
                self.assertTrue(any('"zlibvc - Win32 ReleaseAxp" is based on "Win32 (ALPHA) '
                                    'Dynamic-Link Library"' in note.text
                                    for note in report.of("zlibvc", upgrade.STRUCTURE)))
                self.assertEqual({note.subject for note in report.of("zlibvc", upgrade.DROPPED)},
                                 {"/FD", "/Gm"})
                solution = conversion.text("zlibvc.sln")
                self.assertEqual(solution.count("\r\nProject("), 1)
                self.assertIn("ReleaseWithoutCrtdll|Win32.Build.0 = ReleaseWithoutCrtdll|Win32",
                              solution)
                self.assertNotIn("ReleaseAxp", solution + conversion.text("zlibvc.vcxproj"))


@unittest.skipIf(ROOT is None, "not inside the source tree")
class TreeWorkspaceTest(unittest.TestCase):
    """The tree's own reconstructed workspace: one configuration, settings
    outside `!IF` blocks, three kinds of per-file setting."""

    @classmethod
    def setUpClass(cls):
        cls.conversion = upgrade.convert(os.path.join(ROOT, "src", "Heroes3.dsw"))
        cls.dsp = {}
        for project in cls.conversion.projects:
            with open(os.path.join(ROOT, "src", *project.source.split("\\")), "rb") as stream:
                cls.dsp[project.name] = stream.read().decode("ascii")

    def xml(self, name: str) -> Xml:
        project = self.conversion.project(name)
        return Xml(self.conversion.text(ntpath_base(project.target)))

    def test_five_files_become_a_solution_and_four_projects(self):
        self.assertEqual(sorted(p.name for p in self.conversion.projects),
                         ["Campaign Editor", "Heroes3", "Map Editor", "ResourceManager"])
        self.assertEqual(len(self.conversion.files), 9)
        for project in self.conversion.projects:
            self.assertEqual(project.dsp.unread, [])
            self.assertEqual([c.name for c in project.configurations], ["Release"])

    def test_every_source_of_a_project_is_an_item(self):
        for project in self.conversion.projects:
            with self.subTest(project=project.name):
                sources = re.findall(r'^SOURCE=(.*?)\r?$', self.dsp[project.name], re.M)
                self.assertEqual([item.source for item in project.items],
                                 [source.strip('"') for source in sources])
                xml = self.xml(project.name)
                compiled = [s for s in sources if s.lower().endswith((".cpp", ".c"))]
                self.assertEqual(len(xml.all("ItemGroup/ClCompile")), len(compiled))
                self.assertGreater(len(compiled), 10)
                headers = [s for s in sources if s.lower().endswith(".h")]
                self.assertEqual(len(xml.all("ItemGroup/ClInclude")), len(headers))
                self.assertGreater(len(headers), 10)
                filters = Xml(self.conversion.text(ntpath_base(project.target) + ".filters"))
                # AppWizard's groups; a static library's wizard has no "Resource Files".
                groups = ["Source Files", "Header Files"] + (
                    [] if project.name == "ResourceManager" else ["Resource Files"])
                self.assertEqual([f.get("Include") for f in filters.all("ItemGroup/Filter")],
                                 groups)
                self.assertEqual({f.text for f in filters.all("ItemGroup/ClInclude/Filter")},
                                 {"Header Files"})

    def test_per_file_settings_carry_their_condition(self):
        for project in self.conversion.projects:
            with self.subTest(project=project.name):
                xml = self.xml(project.name)
                for metadata in xml.all("ItemGroup/ClCompile/*"):
                    self.assertEqual(metadata.get("Condition"), release("Release"))
                blocks = re.findall(r'^SOURCE=(.*?)\r?\n((?:# (?:ADD|SUBTRACT) .*\r?\n)+)',
                                    self.dsp[project.name], re.M)
                with_metadata = [item.source for item in project.items if item.metadata]
                expected = [source for source, lines in blocks if lines.strip() != "# ADD CPP /YX"]
                self.assertEqual(with_metadata, expected)

    def test_game(self):
        xml = self.xml("Heroes3")
        self.assertEqual(xml.properties("Release", "Configuration"), {
            "ConfigurationType": "Application", "UseDebugLibraries": "false",
            "PlatformToolset": "v143", "CharacterSet": "NotSet"})
        compiler = xml.definition("Release", "ClCompile")
        self.assertEqual(
            {key: compiler[key] for key in (
                "Optimization", "InlineFunctionExpansion", "OmitFramePointers",
                "FloatingPointModel", "CallingConvention", "RuntimeLibrary",
                "ExceptionHandling", "RuntimeTypeInfo", "PrecompiledHeader",
                "ForcedIncludeFiles", "PreprocessorDefinitions")},
            {"Optimization": "MaxSpeed", "InlineFunctionExpansion": "AnySuitable",
             "OmitFramePointers": "false", "FloatingPointModel": "Strict",
             "CallingConvention": "FastCall", "RuntimeLibrary": "MultiThreaded",
             "ExceptionHandling": "Sync", "RuntimeTypeInfo": "false",
             "PrecompiledHeader": "NotUsing", "ForcedIncludeFiles": "string;%(ForcedIncludeFiles)",
             "PreprocessorDefinitions": "NDEBUG;_WINDOWS;%(PreprocessorDefinitions)"})
        self.assertTrue(compiler["AdditionalIncludeDirectories"].startswith("..\\..\\include\\Game;"))
        linker = xml.definition("Release", "Link")
        self.assertEqual((linker["SubSystem"], linker["OptimizeReferences"],
                          linker["IgnoreSpecificDefaultLibraries"], linker["TargetMachine"]),
                         ("Windows", "true", "LIBC;%(IgnoreSpecificDefaultLibraries)",
                          "MachineX86"))
        libraries = linker["AdditionalDependencies"].split(";")
        self.assertEqual((libraries[0], libraries[-1]), ("version.lib", "zlib.lib"))
        # VC6 can share the automatic /YXstring file. Modern MSBuild
        # keeps the actual includes and has no automatic PCH switch.
        self.assertEqual(xml.metadata("ClCompile", "..\\ResourceManager\\bitmap16.cpp"), {})
        self.assertEqual(xml.metadata("ClCompile", "advmgr.cpp"), {})
        for item in ("..\\ResourceManager\\cspriteframe.cpp", "herodefs.cpp"):
            self.assertEqual(xml.metadata("ClCompile", item),
                             {"ForcedIncludeFiles": "%(ForcedIncludeFiles);iostream.h"})
        self.assertEqual(xml.metadata("ClCompile", "..\\Editor\\rmg.cpp"),
                         {"ForcedIncludeFiles": ""})
        automatic = [note.file for note in self.conversion.report.of("Heroes3", upgrade.APPROXIMATED)
                     if note.subject == "/YX"]
        count = len(re.findall(r"^# ADD CPP .*?/YX\s*$", self.dsp["Heroes3"], re.M))
        self.assertEqual(len(automatic), count)
        self.assertEqual({note.subject for note in
                          self.conversion.report.of("Heroes3", upgrade.APPROXIMATED)},
                         {"/GX", "/Op", "/YX", '/YX"string"'})
        self.assertEqual(self.conversion.report.of("Heroes3", upgrade.VERBATIM), [])

    def test_editors(self):
        guid = self.conversion.project("ResourceManager").guid
        for name, program, header in [("Map Editor", "h3maped", "Editor/stdafx.h"),
                                      ("Campaign Editor", "h3ccmped",
                                       "CampaignEditor/stdafx.h")]:
            with self.subTest(project=name):
                xml = self.xml(name)
                self.assertEqual(xml.properties("Release", "Configuration")["UseOfMfc"], "Static")
                self.assertEqual(xml.one("PropertyGroup[@Label='Globals']/Keyword").text,
                                 "MFCProj")
                self.assertEqual(xml.properties("Release"), {
                    "OutDir": "Release\\", "IntDir": "Release\\", "TargetName": program})
                self.assertNotIn("OutputFile", xml.definition("Release", "Link"))
                self.assertEqual(xml.metadata("ClCompile", "StdAfx.cpp"),
                                 {"PrecompiledHeader": "Create"})
                self.assertEqual(xml.metadata("ClCompile", "..\\Game\\gzinflatebuf.cpp"),
                                 {"CallingConvention": "FastCall", "PrecompiledHeader": "NotUsing"})
                reference = xml.item("ProjectReference", "..\\ResourceManager\\ResourceManager.vcxproj")
                self.assertEqual([c.text for c in reference], [guid])
                self.assertEqual(len(xml.all("ItemGroup/ResourceCompile")), 1)
        compiler = self.xml("Map Editor").definition("Release", "ClCompile")
        self.assertEqual((compiler["PrecompiledHeader"], compiler["PrecompiledHeaderFile"],
                          compiler["Optimization"], compiler["RuntimeTypeInfo"]),
                         ("Use", "Editor/stdafx.h", "MinSpace", "true"))
        without = len(re.findall(r'^# SUBTRACT CPP /YX /Yc /Yu', self.dsp["Map Editor"], re.M))
        self.assertEqual(len([m for m in self.xml("Map Editor").all(
            "ItemGroup/ClCompile/PrecompiledHeader") if m.text == "NotUsing"]), without)

    def test_library(self):
        xml = self.xml("ResourceManager")
        self.assertEqual(xml.properties("Release", "Configuration")["ConfigurationType"],
                         "StaticLibrary")
        self.assertEqual(xml.properties("Release")["TargetName"], "Libraries")
        self.assertEqual(xml.definition("Release", "Lib"), {"SuppressStartupBanner": "true"})
        self.assertEqual(xml.metadata("ClCompile", "lodfile.cpp"),
                         {"CallingConvention": "FastCall"})
        self.assertEqual(len(xml.all("ItemGroup/Library")), 1)

    def test_solution(self):
        text = self.conversion.text("Heroes3.sln")
        self.assertEqual(text.count("\r\nProject("), 4)
        self.assertEqual(text.count("ProjectSection(ProjectDependencies)"), 2)
        self.assertIn('"Map Editor", "Editor\\Map Editor.vcxproj"', text)
        self.assertIn("\t\tRelease|Win32 = Release|Win32\r\n", text)


def ntpath_base(path: str) -> str:
    return path.replace("\\", "/").rsplit("/", 1)[-1]


if __name__ == "__main__":
    unittest.main()

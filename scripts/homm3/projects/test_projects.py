"""The Visual C++ 6 project files: format, evaluation, and the committed
files against the generator and the configured build."""
import contextlib
import io
import tempfile
import unittest
from pathlib import Path

from homm3.core.common import HOMM3_DIR as ROOT
from homm3.projects import __main__ as command
from homm3.projects import check, dsp, dsp2vcxproj, model
from homm3.projects.model import APPLICATION, LIBRARY, Project, Unit, Workspace

GAME = ("/nologo", "/c", "/O2", "/Ob2", "/Oy-", "/Op", "/MT", "/Gr", "/GX",
        "/DNDEBUG", "/D_WINDOWS", "/FInew")
READER = ("/nologo", "/c", "/O1", "/Ob2", "/MT", "/GX", "/GR", "/DNDEBUG",
          "/Yuapp/stdafx.h")


def application() -> Project:
    plain = tuple(flag for flag in READER if not flag.startswith("/Yu"))
    return Project(
        name="Map Editor", kind=APPLICATION, images=("h3maped",), directory="src/editor",
        units=[Unit("Army", "src/editor/Army.cpp", plain),
               Unit("gzfile", "src/gzfile.cpp", plain + ("/Gr",)),
               Unit("MainFrame", "src/editor/MainFrame.cpp", READER),
               Unit("StdAfx", "src/editor/StdAfx.cpp", plain + ("/Ycapp/stdafx.h",))],
        base=READER, includes=["build/mfc/include", "include"], output="h3maped.exe",
        mfc=5, libraries=["nafxcw.lib", "zlib.lib"],
        options=["/NOLOGO", "/SUBSYSTEM:WINDOWS", "/BASE:0x400000", "/INCREMENTAL:NO",
                 "/OPT:REF", "/NODEFAULTLIB:LIBC"],
        libpaths=["build/h3maped/exe"], dependencies=["ResourceManager"],
        resource="src/editor/MapEditor.rc",
        headers=["include/editor/Army.h", "include/editor/resource.h",
                 "include/game/resource.h", "include/editor/stdafx.h"],
        pictures=["src/editor/res/MapEditor.ico"])


class SpellingTest(unittest.TestCase):
    def test_flags_round_trip_through_the_ide_spelling(self):
        line = " ".join(dsp.spell(flag) for flag in dsp.ordered(GAME + ("/Iinc dir",)))
        self.assertEqual(
            line, '/nologo /Gr /MT /GX /O2 /Ob2 /Oy- /Op /I "inc dir" /D "NDEBUG" '
                  '/D "_WINDOWS" /FI"new" /c')
        self.assertEqual(sorted(dsp.tokens(line)), sorted(GAME + ("/Iinc dir",)))
        self.assertEqual(dsp.tokens('/Yu"app/stdafx.h" /YX a.lib /out:"Release/a b.exe"'),
                         ["/Yuapp/stdafx.h", "/YX", "a.lib", "/out:Release/a b.exe"])

    def test_paths(self):
        self.assertEqual(dsp.windows("src/editor/Army.cpp", "src/editor"), ".\\Army.cpp")
        self.assertEqual(dsp.windows("src/gzfile.cpp", "src/editor"), "..\\gzfile.cpp")
        self.assertEqual(dsp.tree("..\\..\\include", "src/editor"), "include")


class OverrideTest(unittest.TestCase):
    def test_file_settings(self):
        plain = tuple(flag for flag in READER if not flag.startswith("/Yu"))
        cases = [
            (GAME, GAME + ("/YX",), (["/YX"], [])),
            (GAME, GAME + ("/FIstring",), (["/FIstring"], [])),
            (READER, plain, ([], ["/YX", "/Yc", "/Yu"])),
            (READER, plain + ("/Gr",), (["/Gr"], ["/YX", "/Yc", "/Yu"])),
            (READER, plain + ("/Ycapp/stdafx.h",), (["/Ycapp/stdafx.h"], [])),
            (READER, tuple("/O2" if f == "/O1" else f for f in READER), (["/O2"], [])),
        ]
        for base, flags, expected in cases:
            with self.subTest(flags=flags):
                adds, subtracts = dsp.override(base, flags)
                self.assertEqual((adds, subtracts), expected)
                self.assertTrue(dsp.same_flags(dsp.apply(base, adds, subtracts), flags))

    def test_a_removed_flag_without_a_file_setting_is_a_finding(self):
        with self.assertRaises(ValueError):
            dsp.override(GAME, tuple(flag for flag in GAME if flag != "/DNDEBUG"))

    def test_same_flags(self):
        self.assertTrue(dsp.same_flags(["/O2", "/Oy-", "/c"], ["/c", "/O2", "/Oy-"]))
        self.assertFalse(dsp.same_flags(["/O2", "/Oy-"], ["/Oy-", "/O2"]))
        self.assertFalse(dsp.same_flags(["/O2"], ["/O2", "/Gr"]))


class ProjectTextTest(unittest.TestCase):
    def setUp(self):
        self.project = application()
        self.text = dsp.project_text(self.project)

    def test_is_a_developer_studio_6_file(self):
        self.assertTrue(self.text.startswith(
            '# Microsoft Developer Studio Project File - Name="Map Editor" - '
            "Package Owner=<4>\r\n# Microsoft Developer Studio Generated Build File, "
            "Format Version 6.00\r\n# ** DO NOT EDIT **\r\n"))
        self.assertNotIn("\n", self.text.replace("\r\n", ""))
        self.assertIn(dsp.MARKER, self.text)
        self.assertIn('# TARGTYPE "Win32 (x86) Application" 0x0101\r\n', self.text)
        self.assertIn("# PROP Use_MFC 5\r\n", self.text)
        self.assertIn('SOURCE=.\\StdAfx.cpp\r\n# ADD CPP /Yc"app/stdafx.h"\r\n', self.text)
        self.assertIn("SOURCE=.\\Army.cpp\r\n# SUBTRACT CPP /YX /Yc /Yu\r\n", self.text)
        self.assertIn("SOURCE=..\\gzfile.cpp\r\n# ADD CPP /Gr\r\n"
                      "# SUBTRACT CPP /YX /Yc /Yu\r\n", self.text)
        self.assertIn(
            '# ADD LINK32 nafxcw.lib zlib.lib /nologo /subsystem:windows /machine:I386 '
            '/nodefaultlib:"LIBC" /out:"Release/h3maped.exe" '
            '/libpath:"..\\..\\build\\h3maped\\exe" /opt:ref\r\n', self.text)

    def test_reads_back_to_every_units_flags(self):
        read = dsp.read_project(self.text)
        self.assertEqual((read.name, read.kind, read.configuration),
                         ("Map Editor", APPLICATION, "Map Editor - Win32 Release"))
        self.assertEqual([dsp.tree(path, "src/editor") for path in read.includes],
                         self.project.includes)
        units = {unit.source: unit for unit in self.project.units}
        self.assertEqual([dsp.tree(f.path, "src/editor") for f in read.sources()],
                         ["src/editor/Army.cpp", "src/gzfile.cpp",
                          "src/editor/MainFrame.cpp", "src/editor/StdAfx.cpp"])
        for file in read.sources():
            unit = units[dsp.tree(file.path, "src/editor")]
            self.assertTrue(dsp.same_flags(read.compile_flags(file), unit.flags), unit.name)
        self.assertEqual(read.libraries, ["nafxcw.lib", "zlib.lib"])
        self.assertEqual(read.link_options(),
                         {option.upper() for option in self.project.options})
        self.assertEqual(read.output, "h3maped.exe")
        self.assertEqual(read.named(".rc"), [".\\MapEditor.rc"])

    def test_wizard_groups(self):
        """AppWizard's three groups with their filters; the resource script
        is a source file, headers and pictures are listed but not built."""
        groups = [line for line in self.text.split("\r\n")
                  if line.startswith(("# Begin Group", "# End Group", "# PROP Default_Filter"))]
        self.assertEqual(groups, [
            '# Begin Group "Source Files"',
            '# PROP Default_Filter "cpp;c;cxx;rc;def;r;odl;idl;hpj;bat"', "# End Group",
            '# Begin Group "Header Files"', '# PROP Default_Filter "h;hpp;hxx;hm;inl"',
            "# End Group", '# Begin Group "Resource Files"',
            '# PROP Default_Filter "ico;cur;bmp;dlg;rc2;rct;bin;rgs;gif;jpg;jpeg;jpe"',
            "# End Group"])
        self.assertIn('# End Group\r\n# Begin Group "Header Files"\r\n\r\n'
                      '# PROP Default_Filter "h;hpp;hxx;hm;inl"\r\n# Begin Source File\r\n'
                      "\r\nSOURCE=..\\..\\include\\editor\\Army.h\r\n# End Source File\r\n",
                      self.text)
        read = dsp.read_project(self.text)
        self.assertEqual({file.path: file.group for file in read.files
                          if file.group != "Source Files"}, {
            "..\\..\\include\\editor\\Army.h": "Header Files",
            "..\\..\\include\\game\\resource.h": "Header Files",
            "..\\..\\include\\editor\\resource.h": "Header Files",
            "..\\..\\include\\editor\\stdafx.h": "Header Files",
            ".\\res\\MapEditor.ico": "Resource Files"})
        self.assertEqual(len(read.sources()), 4)

    def test_library_project(self):
        library = Project(name="ResourceManager", kind=LIBRARY, images=("h3maped",),
                          directory="src", units=[Unit("font", "src/font.cpp", GAME)],
                          base=GAME, includes=["include"], output="Libraries.lib",
                          archives=["build/h3maped/exe/zlib.lib"])
        text = dsp.project_text(library)
        self.assertIn('# TARGTYPE "Win32 (x86) Static Library" 0x0104\r\n', text)
        self.assertIn('LIB32=link.exe -lib\r\n# ADD BASE LIB32 /nologo\r\n'
                      '# ADD LIB32 /nologo /out:"Release\\Libraries.lib"\r\n', text)
        read = dsp.read_project(text)
        self.assertEqual((read.kind, read.output), (LIBRARY, "Libraries.lib"))
        self.assertEqual(read.named(".lib"), ["..\\build\\h3maped\\exe\\zlib.lib"])
        self.assertIn('# Begin Group "Header Files"', text)
        self.assertNotIn("Resource Files", text)
        library.pictures = ["src/icon.ico"]
        with self.assertRaises(ValueError):
            dsp.project_text(library)

    def test_reads_the_selected_configuration_of_a_two_configuration_file(self):
        text = "\r\n".join([
            '# Microsoft Developer Studio Project File - Name="a" - Package Owner=<4>',
            "# Microsoft Developer Studio Generated Build File, Format Version 6.00",
            "# ** DO NOT EDIT **", "",
            '# TARGTYPE "Win32 (x86) Application" 0x0101', "", "CFG=a - Win32 Debug",
            "# Begin Project", "",
            '!IF  "$(CFG)" == "a - Win32 Release"', "",
            '# ADD CPP /nologo /MT /O2 /D "NDEBUG" /Yu"stdafx.h" /c', "",
            '!ELSEIF  "$(CFG)" == "a - Win32 Debug"', "",
            '# ADD CPP /nologo /MTd /Od /D "_DEBUG" /c', "", "!ENDIF ", "",
            "# Begin Target", "", '# Name "a - Win32 Release"', '# Name "a - Win32 Debug"',
            "# Begin Source File", "", "SOURCE=.\\a.cpp", "",
            '!IF  "$(CFG)" == "a - Win32 Release"', "",
            "# ADD CPP /O1", "# SUBTRACT CPP /YX /Yc /Yu", "",
            '!ELSEIF  "$(CFG)" == "a - Win32 Debug"', "", "!ENDIF ", "",
            "# End Source File", "# End Target", "# End Project", ""])
        release = dsp.read_project(text, "a - Win32 Release")
        self.assertEqual(release.compile_flags(release.files[0]),
                         ["/nologo", "/MT", "/O1", "/DNDEBUG", "/c"])
        debug = dsp.read_project(text)
        self.assertEqual(debug.compile_flags(debug.files[0]),
                         ["/nologo", "/MTd", "/Od", "/D_DEBUG", "/c"])
        with self.assertRaises(ValueError):
            dsp.read_project(text, "a - Win32 Profile")


class WorkspaceTextTest(unittest.TestCase):
    def test_projects_and_dependencies_read_back(self):
        library = Project(name="ResourceManager", kind=LIBRARY, images=(), directory="src",
                          units=[], base=GAME, includes=[], output="Libraries.lib")
        text = dsp.workspace_text(Workspace("Heroes3", "src", [application(), library]))
        self.assertTrue(text.startswith(
            "Microsoft Developer Studio Workspace File, Format Version 6.00\r\n"
            "# WARNING: DO NOT EDIT OR DELETE THIS WORKSPACE FILE!\r\n"))
        self.assertIn('Project: "Map Editor"=".\\editor\\Map Editor.dsp" - '
                      "Package Owner=<4>\r\n", text)
        self.assertIn('Project: "ResourceManager"=.\\ResourceManager.dsp - '
                      "Package Owner=<4>\r\n", text)
        self.assertEqual(dsp.read_workspace(text), (
            {"Map Editor": ".\\editor\\Map Editor.dsp",
             "ResourceManager": ".\\ResourceManager.dsp"},
            {"Map Editor": ["ResourceManager"], "ResourceManager": []}))


class ModelTest(unittest.TestCase):
    def test_base_profile(self):
        profiles = {"yc": ["/c", "/Ych"], "yu": ["/c", "/Yuh"], "plain": ["/c"],
                    "fast": ["/c", "/Gr"]}
        units = [{"flags": name} for name in ["yc", "yu", "plain", "plain", "plain"]]
        self.assertEqual(model.base_profile(profiles, units), "yu")
        self.assertEqual(model.base_profile(profiles, units[2:] + [{"flags": "fast"}]),
                         "plain")

    def test_headers_are_the_trees_own(self):
        """The include graph of the build's depfiles, less the headers of
        a vendor library the project does not compile and the build/ overlays."""
        found = model.headers(["src/ResourceManager/lodfile.cpp"],
                              ["build/mfc-sp3/include", "include/Game",
                               "include/ResourceManager", "include", "vendor/zlib-1.1.3"])
        self.assertIn("include/ResourceManager/lodfile.h", found)
        self.assertFalse([path for path in found if not path.startswith("include/")])
        self.assertEqual(found, sorted(found, key=lambda path: (model.ide_key(path),
                                                                 path.lower())))

    def test_pictures(self):
        # this tree lists only what it holds (no retail file is committed)
        self.assertEqual(model.pictures("src/Game/heroes3.rc"), [])
        # the standalone tree lists where tools/retail_inputs.py writes them
        self.assertEqual(model.pictures("src/Game/heroes3.rc", standalone=True),
                         ["src/Game/heroes3.ico"])
        found = model.pictures("src/Editor/MapEditor.rc", standalone=True)
        self.assertIn("src/Editor/res/MapEditor.ico", found)
        self.assertIn("src/Editor/res/cursor219.cur", found)

    def test_ide_order(self):
        names = ["creaturetype.cpp", "Campaign.cpp", "creature_bank.cpp",
                 "Campaign Editor.cpp", "bitmap816.cpp", "bitmap8.cpp"]
        self.assertEqual(sorted(names, key=model.ide_key),
                         ["bitmap8.cpp", "bitmap816.cpp", "Campaign Editor.cpp",
                          "Campaign.cpp", "creature_bank.cpp", "creaturetype.cpp"])


class CheckHelpersTest(unittest.TestCase):
    def test_ninja_compiles(self):
        graph = ("rule cl\n  command = x\n"
                 "build build/objdiff/base/a.obj | $\n    build/objdiff/base/a.pch: cl $\n    src/a$ b.cpp | x.py $\n    y.py\n"
                 "  flags = /nologo /c $\n      /O2\n  unit = a\n  retail = --compiled 1\n"
                 "build a: phony build/objdiff/base/a.obj\n")
        self.assertEqual(check.ninja_compiles(graph),
                         {"a": ("src/a b.cpp", ["/nologo", "/c", "/O2"])})

    def test_vcxproj_sources(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            (root / "src/Editor").mkdir(parents=True)
            (root / "src/Editor/Map Editor.vcxproj").write_text(
                '<?xml version="1.0" encoding="utf-8"?>\n'
                '<Project xmlns="http://schemas.microsoft.com/developer/msbuild/2003">'
                '<ItemGroup><ClCompile Include="Army.cpp" />'
                '<ClCompile Include="..\\..\\vendor\\zlib\\gzio.c" />'
                '<ClInclude Include="Army.h" /></ItemGroup></Project>\n')
            self.assertEqual(check.vcxproj_sources(root),
                             {"MapEditor": {"src/Editor/Army.cpp", "vendor/zlib/gzio.c"}})

    def test_displaced(self):
        retail = ["advmgr", "objnames", "advspells", "ai", "seerhuttext", "seerhut"]
        self.assertEqual(check.displaced(retail, lambda unit: unit),
                         [("objnames", "advmgr", "advspells"),
                          ("seerhuttext", "ai", "seerhut")])
        self.assertEqual(check.displaced(sorted(retail), lambda unit: unit), [])


class CommittedFilesTest(unittest.TestCase):
    """The repository's own workspace: regenerate with `homm3 projects write`."""

    def test_files_are_the_generators_output(self):
        self.assertEqual(check.stale(), [])

    def test_files_evaluate_to_the_configured_build(self):
        problems, summary = check.evaluate()
        self.assertEqual(problems, [])
        self.assertEqual(len(summary), 3)

    def test_workspace_shape(self):
        workspace = model.workspace()
        self.assertEqual(workspace.name, "Heroes3")
        self.assertEqual({p.name: p.kind for p in workspace.projects},
                         {"Heroes3": APPLICATION, "Map Editor": APPLICATION,
                          "Campaign Editor": APPLICATION, "ResourceManager": LIBRARY})
        for name in ("Map Editor", "Campaign Editor"):
            self.assertEqual(workspace.project(name).dependencies, ["ResourceManager"])
            self.assertEqual(workspace.project(name).mfc, 5)
        self.assertEqual(workspace.project("ResourceManager").images,
                         ("h3maped", "h3ccmped"))

    def test_an_edited_file_no_longer_evaluates_to_the_build(self):
        _workspace, projects, _depends = check.read()
        directory, _project = projects["Map Editor"]
        path = ROOT / directory / "Map Editor.dsp"
        text = path.read_bytes().decode("ascii")
        edges = check.configured("h3maped")
        units = [unit for unit, (source, _flags) in edges.items()
                 if any(dsp.tree(f.path, directory) == source
                        for f in dsp.read_project(text).sources())]
        includes = [dsp.tree(p, directory) for p in dsp.read_project(text).includes]

        def problems(edited):
            return check._compiles("h3maped", directory, dsp.read_project(edited),
                                   units, edges, includes)
        self.assertEqual(problems(text), [])
        self.assertIn("# SUBTRACT CPP /YX /Yc /Yu\r\n", text)
        without = text.replace("# SUBTRACT CPP /YX /Yc /Yu\r\n", "", 1)
        self.assertEqual(len(problems(without)), 1)
        self.assertEqual(len(problems(text.replace(" /O1 ", " /O2 "))), len(units))


class UpgradeTest(unittest.TestCase):
    """`homm3 projects upgrade`: the stand-alone converter on the committed
    files. Its own tests are homm3.projects.test_dsp2vcxproj."""

    def test_both_readers_evaluate_every_unit_to_the_same_compiler_line(self):
        """dsp2vcxproj reads the files with its own parser and its own rule
        for a file's settings over its project's; homm3.projects.dsp is the
        reader the build check uses. They share no code."""
        workspace, projects, depends = check.read()
        conversion = dsp2vcxproj.convert(str(ROOT / workspace))
        compared = 0
        for name, (_directory, read) in projects.items():
            upgraded = conversion.project(name)
            self.assertEqual(upgraded.references, depends[name])
            base = upgraded.configuration("Release").options["CPP"]
            for file in read.sources():
                parsed = next(f for f in upgraded.dsp.files if f.path == file.path)
                lines = [line for settings in parsed.settings(upgraded.configurations[0].vc6)
                         for line in settings.tools]
                options = dsp2vcxproj.evaluate(base, lines, "CPP")
                flags = [f"/{option.name}{option.value}" for option in options]
                expected = read.compile_flags(file) + [f"/I{path}" for path in read.includes]
                self.assertTrue(dsp.same_flags(flags, expected), (name, file.path, flags))
                compared += 1
        self.assertGreater(compared, 300)

    def test_command_writes_into_an_untracked_directory_by_default(self):
        self.assertEqual(command.UPGRADE_OUT, "build/vs")
        with tempfile.TemporaryDirectory() as directory, \
                contextlib.redirect_stdout(io.StringIO()) as printed, \
                contextlib.redirect_stderr(io.StringIO()):
            self.assertEqual(command.main(["upgrade", "--out", directory, "--report"]), 0)
            written = sorted(path.relative_to(directory).as_posix()
                             for path in Path(directory).rglob("*") if path.is_file())
            solution = (Path(directory) / "Heroes3.sln").read_bytes()
        self.assertEqual(written, [
            "CampaignEditor/Campaign Editor.vcxproj",
            "CampaignEditor/Campaign Editor.vcxproj.filters",
            "Editor/Map Editor.vcxproj", "Editor/Map Editor.vcxproj.filters",
            "Game/Heroes3.vcxproj", "Game/Heroes3.vcxproj.filters",
            "Heroes3.sln", "Heroes3.upgrade.md",
            "ResourceManager/ResourceManager.vcxproj",
            "ResourceManager/ResourceManager.vcxproj.filters"])
        self.assertTrue(solution.startswith(b"\xef\xbb\xbf\r\nMicrosoft Visual Studio "
                                            b"Solution File, Format Version 12.00\r\n"))
        self.assertIn("# Upgrade report: Heroes3.dsw -> Heroes3.sln", printed.getvalue())
        self.assertIn("not a guaranteed build", printed.getvalue())


if __name__ == "__main__":
    unittest.main()

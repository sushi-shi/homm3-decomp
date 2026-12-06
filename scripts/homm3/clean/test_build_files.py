"""The clean tree's build descriptions: the standalone workspace, its .dsp
files and CMake files read back to the configured build, and the retail
inputs tool."""
import ast
import tempfile
import unittest
from pathlib import Path

from homm3.clean import build_files
from homm3.core.common import HOMM3_DIR as ROOT
from homm3.projects import check, cmake, dsp, model
from homm3.projects.model import APPLICATION, LIBRARY, Project, Unit

GAME = ("/nologo", "/c", "/O2", "/Ob2", "/MT", "/Gr", "/GX", "/DNDEBUG", "/FInew")


class CMakeTextTest(unittest.TestCase):
    def project(self) -> Project:
        return Project(
            name="Map Editor", kind=APPLICATION, images=("h3maped",), directory="src/Editor",
            units=[Unit("Army", "src/Editor/Army.cpp", GAME, "plain"),
                   Unit("lodfile", "src/ResourceManager/lodfile.cpp", GAME + ("/YX",), "yx")],
            base=GAME, includes=["include"], output="h3maped.exe",
            libraries=["nafxcw.lib"], options=["/NOLOGO", "/OPT:REF"],
            libpaths=["retail/imports"], dependencies=["ResourceManager"],
            resource="src/Editor/MapEditor.rc", rc_includes=["retail/h3maped"])

    def test_project_text(self):
        text = cmake.project_text(self.project())
        self.assertIn("homm3_project(MapEditor EXECUTABLE h3maped.exe IMAGE h3maped)", text)
        self.assertIn("homm3_profile(MapEditor yx /nologo /c /O2", text)
        self.assertIn("  Army.cpp                        plain\n", text)
        self.assertIn("  ../ResourceManager/lodfile.cpp  yx)\n", text)
        self.assertIn("  DEPENDS\n    ResourceManager\n", text)
        self.assertIn("  LIBPATHS\n    ${HOMM3_RETAIL_DIR}/imports)", text)
        self.assertIn("homm3_resources(MapEditor MapEditor.rc\n  INCLUDES\n"
                      "    ${HOMM3_RETAIL_DIR}/h3maped)", text)

    def test_reads_back(self):
        with tempfile.TemporaryDirectory() as scratch:
            path = Path(scratch) / "src/Editor/CMakeLists.txt"
            path.parent.mkdir(parents=True)
            path.write_text(cmake.project_text(self.project()))
            self.assertEqual(check.cmake_compiles(Path(scratch)), {"MapEditor": {
                "src/Editor/Army.cpp": list(GAME),
                "src/ResourceManager/lodfile.cpp": list(GAME + ("/YX",))}})

    def test_two_profiles_of_one_name_are_an_error(self):
        project = self.project()
        project.units.append(Unit("x", "src/Editor/x.cpp", GAME + ("/Gr",), "plain"))
        with self.assertRaises(ValueError):
            cmake.project_text(project)


class DspResourceIncludeTest(unittest.TestCase):
    def test_rsc_includes_round_trip(self):
        project = Project(name="Heroes3", kind=APPLICATION, images=("game",),
                          directory="src/Game", units=[Unit("a", "src/Game/a.cpp", GAME)],
                          base=GAME, includes=["include"], output="HEROES3.EXE",
                          resource="src/Game/heroes3.rc", rc_includes=["retail/game"])
        text = dsp.project_text(project, dsp.CLEAN_COMMENT)
        self.assertIn('# ADD RSC /i "..\\..\\retail\\game"\r\n', text)
        self.assertNotIn(dsp.MARKER, text)
        read = dsp.read_project(text)
        self.assertEqual([dsp.tree(p, "src/Game") for p in read.rc_includes], ["retail/game"])


class StandaloneWorkspaceTest(unittest.TestCase):
    """The clean tree's workspace, from the repository's manifests."""

    @classmethod
    def setUpClass(cls):
        cls.workspace = model.workspace(standalone=True)

    def test_shape(self):
        kinds = {p.name: p.kind for p in self.workspace.projects}
        self.assertEqual(kinds, {"Heroes3": APPLICATION, "Map Editor": APPLICATION,
                                 "Campaign Editor": APPLICATION, "ResourceManager": LIBRARY,
                                 "Victor": LIBRARY, "zlib": LIBRARY})
        self.assertEqual(self.workspace.path, "src/Heroes3.dsw")
        self.assertEqual(self.workspace.project("Heroes3").dependencies, ["Victor", "zlib"])
        for name in ("Map Editor", "Campaign Editor"):
            self.assertEqual(self.workspace.project(name).dependencies,
                             ["Victor", "zlib", "ResourceManager"])
        self.assertEqual(self.workspace.project("ResourceManager").dependencies, ["zlib"])
        self.assertEqual(self.workspace.project("Victor").compiler, "msvc5.0")
        self.assertEqual(self.workspace.project("zlib").compiler, "msvc6-rtm")

    def test_nothing_names_the_build_directory(self):
        for project in self.workspace.projects:
            paths = (project.includes + project.libpaths + project.archives
                     + project.rc_includes + [unit.source for unit in project.units])
            self.assertFalse([p for p in paths if p.startswith("build/")], project.name)
            text = dsp.project_text(project, dsp.CLEAN_COMMENT)
            self.assertNotIn("build\\", text, project.name)

    def test_written_files_evaluate_to_the_configured_build(self):
        with tempfile.TemporaryDirectory() as scratch:
            root = Path(scratch)
            for path, data in build_files.files(ROOT).items():
                (root / path).parent.mkdir(parents=True, exist_ok=True)
                (root / path).write_bytes(data)
            problems, summary = check.evaluate_tree(root)
            self.assertEqual(problems, [])
            self.assertEqual(len(summary), 3)
            written = build_files.upgrade(root, self.workspace.path)
            self.assertIn("src/Heroes3.sln", written)
            self.assertIn("src/Game/Heroes3.vcxproj", written)


class RetailToolTest(unittest.TestCase):
    def test_standard_library_only(self):
        tree = ast.parse((ROOT / build_files.RETAIL_TOOL[0]).read_text())
        imported = {alias.name.split(".")[0] for node in ast.walk(tree)
                    if isinstance(node, ast.Import) for alias in node.names}
        imported |= {node.module.split(".")[0] for node in ast.walk(tree)
                     if isinstance(node, ast.ImportFrom) and node.module}
        self.assertFalse(imported - {"__future__", "argparse", "hashlib", "re", "struct",
                                     "sys", "pathlib"})

    def test_images_are_filled_in(self):
        text = build_files.retail_tool(ROOT, model.workspace(standalone=True))
        namespace: dict = {"__name__": "retail_inputs"}
        exec(compile(text, "retail_inputs.py", "exec"), namespace)
        images = namespace["IMAGES"]
        self.assertEqual(set(images), {"game", "h3maped", "h3ccmped"})
        self.assertEqual(images["game"]["script"], "src/Game/heroes3.rc")
        self.assertEqual(images["game"]["program"], "HEROES3.EXE")
        self.assertIn("MSS32.DLL", images["game"]["vendor"])
        self.assertNotIn("vendor", images["h3maped"])


if __name__ == "__main__":
    unittest.main()

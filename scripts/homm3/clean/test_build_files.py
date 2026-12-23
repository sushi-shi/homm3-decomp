"""The clean tree's build descriptions: the standalone workspace, its .dsp
files and CMake files read back to the configured build, and the retail
inputs tool."""
import ast
import hashlib
import runpy
import struct
import tempfile
import unittest
from unittest import mock
from pathlib import Path, PurePosixPath

from homm3.build import resources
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
            resource="src/Editor/MapEditor.rc")

    def test_project_text(self):
        text = cmake.project_text(self.project())
        self.assertIn("homm3_project(MapEditor EXECUTABLE h3maped.exe IMAGE h3maped)", text)
        self.assertIn("homm3_profile(MapEditor yx /nologo /c /O2", text)
        self.assertIn("  Army.cpp                        plain\n", text)
        self.assertIn("  ../ResourceManager/lodfile.cpp  yx)\n", text)
        self.assertIn("  DEPENDS\n    ResourceManager\n", text)
        self.assertIn("  LIBPATHS\n    ${HOMM3_RETAIL_DIR}/imports)", text)
        self.assertIn("homm3_resources(MapEditor MapEditor.rc)\n", text)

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

    def test_a_units_own_include_directories(self):
        project = self.project()
        project.units[0] = Unit("Army", "src/Editor/Army.cpp", GAME, "plain",
                                ("include/Editor",))
        text = cmake.project_text(project)
        self.assertIn("homm3_source_includes(MapEditor Army.cpp ../../include/Editor)\n", text)
        self.assertNotIn("lodfile.cpp ../", text)
        with tempfile.TemporaryDirectory() as scratch:
            path = Path(scratch) / "src/Editor/CMakeLists.txt"
            path.parent.mkdir(parents=True)
            path.write_text(text)
            self.assertEqual(check.cmake_source_includes(Path(scratch)), {"MapEditor": {
                "src/Editor/Army.cpp": ["include/Editor"]}})


class DspResourceFilesTest(unittest.TestCase):
    def test_pictures_beside_the_script_and_no_include_directory(self):
        project = Project(name="Map Editor", kind=APPLICATION, images=("h3maped",),
                          directory="src/Editor", units=[Unit("a", "src/Editor/a.cpp", GAME)],
                          base=GAME, includes=["include"], output="h3maped.exe",
                          resource="src/Editor/MapEditor.rc",
                          pictures=["src/Editor/res/MapEditor.ico"])
        text = dsp.project_text(project, dsp.CLEAN_COMMENT)
        self.assertNotIn("# ADD RSC", text)
        read = dsp.read_project(text)
        self.assertEqual(read.rc_includes, [])
        self.assertEqual([dsp.tree(f.path, "src/Editor") for f in read.files
                          if f.group == "Resource Files"], ["src/Editor/res/MapEditor.ico"])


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

    def test_units_beside_a_header_of_their_project_search_its_directory_first(self):
        # Retail compiled each editor's Army.cpp beside its own RawStream.h
        # and the map editor's ObjectType.cpp beside the map editor's.
        found = {(project.name, unit.name): unit.includes
                 for project in self.workspace.projects for unit in project.units
                 if unit.includes}
        self.assertEqual(found, {("Map Editor", "Army"): ("include/Editor",),
                                 ("Map Editor", "objecttype"): ("include/Editor",),
                                 ("Campaign Editor", "Army"): ("include/CampaignEditor",)})
        editor = self.workspace.project("Campaign Editor")
        self.assertIn("include/CampaignEditor/RawStream.h", editor.headers)
        self.assertNotIn("include/Game/RawStream.h", editor.headers)

    def test_nothing_names_the_build_directory(self):
        for project in self.workspace.projects:
            paths = (project.includes + project.libpaths + project.archives
                     + project.pictures + [unit.source for unit in project.units])
            self.assertFalse([p for p in paths if p.startswith("build/")], project.name)
            text = dsp.project_text(project, dsp.CLEAN_COMMENT)
            self.assertNotIn("build\\", text, project.name)

    def test_resource_files_beside_their_scripts_and_ignored(self):
        ignored = [line for line in
                   (ROOT / "scripts/homm3/clean/project/gitignore").read_text().splitlines()
                   if line and not line.startswith("#")]
        expected = {"Heroes3": "src/Game/heroes3.ico",
                    "Map Editor": "src/Editor/res/MapEditor.ico",
                    "Campaign Editor": "src/CampaignEditor/res/CampaignEditor.ico"}
        for name, picture in expected.items():
            project = self.workspace.project(name)
            self.assertIn(picture, project.pictures)
            for path in project.pictures:
                self.assertTrue(path.startswith(PurePosixPath(project.resource).parent.as_posix()
                                                + "/"), path)
                self.assertTrue(any(f"/{path}" == rule or f"/{path}".startswith(rule)
                                    and rule.endswith("/") for rule in ignored), path)

    def test_written_files_evaluate_to_the_configured_build(self):
        with tempfile.TemporaryDirectory() as scratch:
            root = Path(scratch)
            for path, data in build_files.files(ROOT).items():
                (root / path).parent.mkdir(parents=True, exist_ok=True)
                (root / path).write_bytes(data)
            for script in resources.SCRIPTS.values():   # cleaned, the same statements
                (root / script).write_bytes((ROOT / script).read_bytes())
            # The converted Visual Studio projects are checked too.
            written = build_files.upgrade(root, self.workspace.path)
            problems, summary = check.evaluate_tree(root)
            self.assertEqual(problems, [])
            self.assertEqual(len(summary), 3)
            # Seven original or inferred basenames and four known object
            # positions differ from a sort on the checkout filenames.
            game = [Path(p).stem for p in check.cmake_compiles(root)["Heroes3"]]
            self.assertEqual(len(game), 145)
            for left, middle, right in (
                ("advmgr", "objnames", "advspells"),
                ("cursor", "customcampaignwindow", "customcampaign"),
                ("global", "gzinflatebuf", "gzfile"),
                ("inputmgr", "gamecontext", "kb"),
                ("levelupwindow", "rmg_support", "lodfile"),
                ("quicktownwindow", "rmg", "random_object_placer"),
                ("search", "seerhuttext", "seerhut"),
                ("soundmgr", "unnamed_59b2c0", "spellbookwindow"),
                ("systemoptionswindow", "rmg_terrain", "text"),
                ("text", "textscroller", "textntry"),
                ("viewwrld", "rmg_voronoi", "widget"),
            ):
                pos = game.index(middle)
                self.assertEqual(game[pos - 1:pos + 2], [left, middle, right])
            self.assertIn("src/Heroes3.sln", written)
            self.assertIn("src/Game/Heroes3.vcxproj", written)


class WineDriverTest(unittest.TestCase):
    def test_depfile_tracks_nested_headers_and_spaces(self):
        driver = runpy.run_path(str(ROOT / "scripts/homm3/clean/project/cmake/vc6-wine.py"))
        with tempfile.TemporaryDirectory() as scratch:
            root = Path(scratch)
            source, obj = root / "player.cpp", root / "player.obj"
            inc = root / "local headers"
            inc.mkdir()
            (inc / "game.h").write_text('#include "Player.h"\n')
            (inc / "player.h").write_text('#include "game.h"\n')
            source.write_text('#include <string>\n#if MAP\n# include "GAME.H"\n#endif\n')
            driver["depfile"](obj, ["-I" + str(inc), "/Fo" + str(obj), str(source)])
            deps = Path(str(obj) + ".d").read_text()
            folder = str(inc).replace(" ", "\\ ")
            target = str(obj).replace(" ", "\\ ")
            self.assertEqual(deps, f"{target}: {folder}/game.h {folder}/player.h\n")


class GogToolTest(unittest.TestCase):
    def test_the_exported_table_holds_every_reviewed_edit(self):
        from homm3.core import gog_patch, post_link
        exported = gog_patch.parse_edits(build_files.gog_table(ROOT))
        self.assertEqual(exported, post_link.read_edits(ROOT / build_files.GOG_EDITS[0]))
        self.assertTrue(exported.spans)


class RetailToolTest(unittest.TestCase):
    def test_standard_library_only(self):
        tree = ast.parse((ROOT / build_files.RETAIL_TOOL[0]).read_text())
        imported = {alias.name.split(".")[0] for node in ast.walk(tree)
                    if isinstance(node, ast.Import) for alias in node.names}
        imported |= {node.module.split(".")[0] for node in ast.walk(tree)
                     if isinstance(node, ast.ImportFrom) and node.module}
        self.assertFalse(imported - {"__future__", "argparse", "hashlib", "re", "struct",
                                     "sys", "pathlib", "tempfile", "subprocess"})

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



def _pe(leaves) -> bytes:
    """A minimal PE image whose one section, .rsrc, holds `leaves`:
    (type, name, language, data), numeric identifiers only."""
    tree: dict = {}
    for rtype, name, language, data in leaves:
        tree.setdefault(rtype, {}).setdefault(name, {})[language] = data
    rsrc, payloads = bytearray(), []

    def directory(children: dict, level: int) -> int:
        at = len(rsrc)
        rsrc.extend(bytes(16 + 8 * len(children)))
        struct.pack_into("<IIHHHH", rsrc, at, 0, 0, 0, 0, 0, len(children))
        for index, (key, child) in enumerate(sorted(children.items())):
            if level < 2:
                target = directory(child, level + 1) | 0x80000000
            else:
                target = len(rsrc)
                rsrc.extend(bytes(16))
                payloads.append((target, child))
            struct.pack_into("<II", rsrc, at + 16 + 8 * index, key, target)
        return at

    directory(tree, 0)
    for entry, data in payloads:
        rsrc.extend(bytes(-len(rsrc) % 4))
        struct.pack_into("<II", rsrc, entry, 0x1000 + len(rsrc), len(data))
        rsrc.extend(data)
    head = bytearray(0x200)
    head[:2] = b"MZ"
    struct.pack_into("<I", head, 0x3C, 0x40)
    head[0x40:0x44] = b"PE\0\0"
    struct.pack_into("<HHIIIHH", head, 0x44, 0x14C, 1, 0, 0, 0, 224, 0x10F)
    struct.pack_into("<H", head, 0x58, 0x10B)
    struct.pack_into("<II", head, 0x58 + 96 + 16, 0x1000, len(rsrc))
    head[0x138:0x140] = b".rsrc\0\0\0"
    struct.pack_into("<IIII", head, 0x140, len(rsrc), 0x1000, len(rsrc), 0x200)
    return bytes(head) + bytes(rsrc)


class ExtractTest(unittest.TestCase):
    """tools/retail_inputs.py writes the files a script names beside it."""
    # A 2x2 one-bit icon image (colour rows, then mask rows), or a 2x4 bitmap.
    DIB = struct.pack("<IiiHHIIiiII", 40, 2, 4, 1, 1, 0, 16, 0, 0, 0, 0) + bytes(8) \
        + b"\xff" * 8 + bytes(8)
    SCRIPT = ('128 ICON DISCARDABLE "res\\\\Tool.ico"\n'
              '132 BITMAP DISCARDABLE "res\\\\Splash.bmp"\n'
              '133 BITMAP "picture.bmp"\n')

    def setUp(self):
        from homm3.build import retail_inputs
        self.module = retail_inputs
        self.scratch = tempfile.TemporaryDirectory()
        self.root = Path(self.scratch.name)
        group = struct.pack("<HHH", 0, 1, 1) + struct.pack("<BBBBHHIH", 2, 2, 2, 0, 1, 1,
                                                            len(self.DIB), 1)
        self.exe = self.root / "TOOL.EXE"
        self.exe.write_bytes(_pe([(3, 1, 0x409, self.DIB), (14, 128, 0x409, group),
                                  (2, 132, 0x409, self.DIB), (2, 133, 0x409, self.DIB)]))
        (self.root / "src/Tool").mkdir(parents=True)
        (self.root / "src/Tool/Tool.rc").write_text(self.SCRIPT)
        data = self.exe.read_bytes()
        self.images = {"tool": {"program": "TOOL.EXE", "size": len(data),
                                "sha256": hashlib.sha256(data).hexdigest(),
                                "script": "src/Tool/Tool.rc"}}
        for name, text in retail_inputs.manifest_texts({"tool": self.exe}, self.root,
                                                       self.images).items():
            (self.root / name).write_text(text)

    def tearDown(self):
        self.scratch.cleanup()

    def extract(self, exe, **options):
        with mock.patch.dict(self.module.IMAGES, self.images, clear=True):
            return self.module.extract("tool", exe, self.root / "retail", root=self.root,
                                       manifests=self.root, **options)

    def test_parser_reads_the_leaves_in_payload_order(self):
        leaves = self.module.resource_leaves(self.exe.read_bytes())
        self.assertEqual([(leaf["type"], leaf["name"], leaf["language"]) for leaf in leaves],
                         [(2, 132, 0x409), (2, 133, 0x409), (3, 1, 0x409), (14, 128, 0x409)])

    def test_files_go_beside_the_script(self):
        written = self.extract(self.exe)
        tool, out = self.root / "src/Tool", self.root / "retail"
        self.assertEqual(sorted(written), sorted([tool / "res/Tool.ico", tool / "res/Splash.bmp",
                                                  tool / "picture.bmp", out / "tool.stamp"]))
        self.assertEqual((tool / "res/Splash.bmp").read_bytes()[14:], self.DIB)
        self.assertEqual((tool / "res/Tool.ico").read_bytes()[-len(self.DIB):], self.DIB)
        self.assertFalse((out / "tool").exists())

    def test_placeholders_without_the_executable(self):
        self.extract(None)
        tool = self.root / "src/Tool"
        bitmap = (tool / "res/Splash.bmp").read_bytes()
        self.assertEqual(len(bitmap), 14 + len(self.DIB))
        self.assertEqual(bitmap[14:54], self.DIB[:40])          # the same header
        icon = (tool / "res/Tool.ico").read_bytes()
        self.assertEqual(icon[-len(self.DIB) - 16:-len(self.DIB) + 40],
                         self.module.icon_container(
                             self.module.resource_leaves(self.exe.read_bytes()))[6:62])
        self.assertEqual((self.root / "retail/tool.stamp").read_text(), "placeholder\n")

    def test_another_executable_is_refused(self):
        self.images["tool"]["sha256"] = "0" * 64
        with self.assertRaisesRegex(ValueError, "is not the pinned TOOL.EXE"):
            self.extract(self.exe)
        self.assertFalse((self.root / "src/Tool/res").exists())
        self.extract(self.exe, check=False)
        self.assertTrue((self.root / "src/Tool/res/Tool.ico").is_file())

    def test_an_executable_must_agree_with_the_manifest(self):
        manifest = self.root / self.module.FORMATS_MANIFEST
        manifest.write_text(manifest.read_text().replace("\t16\t", "\t20\t"))
        with self.assertRaisesRegex(ValueError, "resource-formats.tsv row 1 differs"):
            self.extract(self.exe)


if __name__ == "__main__":
    unittest.main()

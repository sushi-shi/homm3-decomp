"""The retail compile identity: CL's anonymous-namespace number, the reviewed
tables, and the staging of a retail path inside a Wine prefix."""
from __future__ import annotations

import os
from pathlib import Path
import tempfile
import unittest

from homm3.core import retail_source
from homm3.core.common import HOMM3_DIR
from homm3.core.images import path as image_path

GAME = r"C:\Dev\Heroes 3 Exp 2\Game\ForceFeedback.cpp"
EDITOR = r"C:\Dev\Heroes 3 Exp 2\Editor\Map Editor.cpp"
#: Retail's own names: the spelling, the recovered second and the digits
#: (config/retail/source-paths.tsv and the map editor's table).
RETAIL = ((GAME, 967771565, "210603558"), (EDITOR, 967772239, "284242958"),
          (r"C:\Dev\Heroes 3 Exp 2\Editor\ToolkitBase.cpp", 967772361, "94647960"))


class GeneratorTests(unittest.TestCase):
    def test_number_is_the_one_retail_holds(self):
        for spelling, second, digits in RETAIL:
            with self.subTest(spelling=spelling):
                self.assertEqual(retail_source.number(spelling, second), digits)

    def test_the_second_and_the_spelling_both_decide_it(self):
        self.assertNotEqual(retail_source.number(GAME, 967771566), "210603558")
        self.assertNotEqual(retail_source.number(GAME.lower(), 967771565), "210603558")

    def test_bit_31_of_the_clock_does_not_reach_the_number(self):
        self.assertEqual(retail_source.number(GAME, 967771565 | 1 << 31), "210603558")

    def test_inversion_finds_the_second_and_nothing_else_near_it(self):
        for spelling, second, digits in RETAIL:
            with self.subTest(spelling=spelling):
                found = retail_source.seconds(spelling, digits)
                self.assertIn(second, found)
                for candidate in found:
                    self.assertEqual(retail_source.number(spelling, candidate), digits)
                window = [s for s in found if 915148800 <= s <= 1072828800]   # 1999..2003
                self.assertEqual(window, [second])


class TableTests(unittest.TestCase):
    HEADER = "unit\tretail_source\tcompiled\tnumber\tevidence\n"

    def table(self, body: str) -> Path:
        folder = Path(self.enterContext(tempfile.TemporaryDirectory()))
        path = folder / "source-paths.tsv"
        path.write_text("# banner\n" + self.HEADER + body)
        return path

    def test_reads_a_row(self):
        rows = retail_source.read(self.table(
            f"forcefeedback\t{GAME}\t2000-09-01T01:26:05Z\t210603558\t0x6778c0\n"))
        row = rows["forcefeedback"]
        self.assertEqual((row.path, row.compiled, row.evidence), (GAME, 967771565, 0x6778C0))
        self.assertEqual(row.scope, GAME + "210603558")

    def test_absent_table_is_no_rows(self):
        self.assertEqual(retail_source.read(Path("/nonexistent/source-paths.tsv")), {})

    def test_number_must_follow_from_the_path_and_the_second(self):
        with self.assertRaisesRegex(ValueError, "not '210603558'"):
            retail_source.read(self.table(
                f"forcefeedback\t{GAME}\t2000-09-01T01:26:06Z\t210603558\t0x6778c0\n"))

    def test_rejects_relative_paths_bad_stamps_and_duplicates(self):
        row = f"a\t{GAME}\t2000-09-01T01:26:05Z\t210603558\t0x6778c0\n"
        for body, message in (
                ("a\tGame\\ForceFeedback.cpp\t2000-09-01T01:26:05Z\t1\t0x1\n", "drive-absolute"),
                (f"a\t{GAME}\t2000-09-01 01:26:05\t210603558\t0x1\n", "compiled must be UTC"),
                (row + row, "duplicate unit")):
            with self.subTest(message=message), self.assertRaisesRegex(ValueError, message):
                retail_source.read(self.table(body))

    def test_tracked_tables_agree_with_the_scoring_scopes(self):
        """config/retail/[<image>/]anon-ns-paths.tsv normalises names for
        scoring from the same retail strings: one scope per unit."""
        from homm3.compare.canonicalize import _read_anon_ns_canonical
        for image in ("game", "h3maped", "h3ccmped"):
            with self.subTest(image=image):
                rows = retail_source.load(HOMM3_DIR, image)
                scoring = _read_anon_ns_canonical((HOMM3_DIR / image_path(
                    "config/retail/anon-ns-paths.tsv", image)).read_text())
                self.assertTrue(rows)
                self.assertEqual({unit.lower(): row.scope for unit, row in rows.items()},
                                 {unit: scope for (unit, _basename), scope in scoring.items()})

    def test_tracked_rows_name_manifest_units(self):
        import tomllib
        for image in ("game", "h3maped", "h3ccmped"):
            with self.subTest(image=image):
                manifest = tomllib.loads((HOMM3_DIR / image_path(
                    "config/units.toml", image)).read_text())
                units = {unit["unit"] for unit in manifest["unit"]}
                self.assertLessEqual(set(retail_source.load(HOMM3_DIR, image)), units)


class StagingTests(unittest.TestCase):
    def setUp(self):
        self.root = Path(self.enterContext(tempfile.TemporaryDirectory()))
        self.prefix = self.root / "prefix"
        (self.prefix / "drive_c").mkdir(parents=True)
        (self.prefix / "dosdevices").mkdir()
        (self.prefix / "dosdevices/c:").symlink_to("../drive_c")
        self.source = self.root / "src/editor/MapEditor.cpp"
        self.source.parent.mkdir(parents=True)
        self.source.write_text("int main;\n")

    def test_the_retail_spelling_names_the_source(self):
        staged = retail_source.stage(self.prefix, EDITOR, self.source)
        self.assertEqual(staged, self.prefix / "dosdevices/c:/Dev/Heroes 3 Exp 2/Editor/Map Editor.cpp")
        self.assertEqual(staged.read_text(), "int main;\n")
        self.assertTrue((self.prefix / "drive_c/Dev/Heroes 3 Exp 2/Editor").is_dir())
        self.assertTrue(retail_source.is_staged(self.prefix, EDITOR, self.source))

    def test_staging_again_keeps_the_link(self):
        staged = retail_source.stage(self.prefix, EDITOR, self.source)
        before = os.lstat(staged).st_ino
        retail_source.stage(self.prefix, EDITOR, self.source)
        self.assertEqual(os.lstat(staged).st_ino, before)

    def test_a_link_to_another_checkout_is_replaced(self):
        other = self.root / "other.cpp"
        other.write_text("other\n")
        retail_source.stage(self.prefix, EDITOR, other)
        self.assertFalse(retail_source.is_staged(self.prefix, EDITOR, self.source))
        staged = retail_source.stage(self.prefix, EDITOR, self.source)
        self.assertEqual(staged.read_text(), "int main;\n")
        self.assertEqual(list(staged.parent.iterdir()), [staged])     # no scratch left

    def test_a_real_file_at_the_retail_path_is_not_overwritten(self):
        staged = retail_source.staged_path(self.prefix, EDITOR)
        staged.parent.mkdir(parents=True)
        staged.write_text("someone's file\n")
        with self.assertRaises(FileExistsError):
            retail_source.stage(self.prefix, EDITOR, self.source)
        self.assertEqual(staged.read_text(), "someone's file\n")

    def test_an_unmapped_drive_is_an_error(self):
        with self.assertRaisesRegex(FileNotFoundError, "no drive D:"):
            retail_source.stage(self.prefix, "D" + EDITOR[1:], self.source)

    def test_relative_spellings_are_refused(self):
        with self.assertRaises(ValueError):
            retail_source.stage(self.prefix, r"Editor\Map Editor.cpp", self.source)


class PresentationTests(unittest.TestCase):
    """Every unit is compiled under a spelling that does not depend on where
    the checkout is."""

    def setUp(self):
        self.root = Path(self.enterContext(tempfile.TemporaryDirectory())) / "a-checkout"
        (self.root / "config/retail").mkdir(parents=True)
        (self.root / "src/editor").mkdir(parents=True)
        self.units = [{"unit": "forcefeedback", "source": "src/forcefeedback.cpp"},
                      {"unit": "army", "source": "src/army.cpp"},
                      {"unit": "adler32", "source": "vendor/zlib-1.1.3/adler32.c"}]

    def write(self, name: str, text: str) -> None:
        (self.root / "config/retail" / name).write_text(text)

    def test_proven_then_table_then_tree(self):
        self.write("source-paths.tsv", "unit\tretail_source\tcompiled\tnumber\tevidence\n"
                   f"forcefeedback\t{GAME}\t2000-09-01T01:26:05Z\t210603558\t0x6778c0\n")
        self.write("compile-paths.tsv", "unit\tsource\tbasis\n"
                   "army\tC:\\Dev\\Heroes 3 Exp 2\\Game\\army.cpp\tinferred: directory\n")
        rows = retail_source.presentations(self.root, self.units)
        self.assertEqual(rows["forcefeedback"],
                         retail_source.Presentation(GAME, 967771565, "retail"))
        self.assertEqual(rows["army"], retail_source.Presentation(
            r"C:\Dev\Heroes 3 Exp 2\Game\army.cpp", retail_source.FIXED_SECOND, "table"))
        self.assertEqual(rows["adler32"], retail_source.Presentation(
            r"C:\Dev\Heroes 3 Exp 2\vendor\zlib-1.1.3\adler32.c",
            retail_source.FIXED_SECOND, "tree"))

    def test_the_spelling_does_not_hold_the_checkout_path(self):
        elsewhere = self.root.parent / "another-checkout-with-a-longer-name"
        self.assertEqual(retail_source.tree_spelling(self.root, self.root / "src/army.cpp"),
                         retail_source.tree_spelling(elsewhere, elsewhere / "src/army.cpp"))
        with self.assertRaises(ValueError):
            retail_source.tree_spelling(self.root, elsewhere / "src/army.cpp")

    def test_tables_must_name_units_once(self):
        self.write("compile-paths.tsv", "unit\tsource\tbasis\n"
                   "nosuch\tC:\\Dev\\x.cpp\tinferred\n")
        with self.assertRaisesRegex(ValueError, "names no manifest unit: nosuch"):
            retail_source.presentations(self.root, self.units)
        self.write("compile-paths.tsv", "unit\tsource\tbasis\n"
                   "army\tC:\\Dev\\x.cpp\t \n")
        with self.assertRaisesRegex(ValueError, "states its basis"):
            retail_source.presentations(self.root, self.units)

    def test_include_directories_take_table_or_tree_spellings(self):
        self.write("include-paths.tsv", "directory\tspelling\tbasis\n"
                   "toolchain:msvc6.0/include\tC:\\VC98\\INCLUDE\tinferred\n"
                   "build/mfc\tC:\\VC98\\MFC\\INCLUDE\tinferred\n")
        sdk = self.root.parent / "toolchain/msvc/include"
        got = retail_source.include_spellings(
            self.root, [sdk, self.root / "build/mfc", self.root / "include"], {sdk: "msvc6.0"})
        self.assertEqual([name for name, _directory in got], [
            r"C:\VC98\INCLUDE", r"C:\VC98\MFC\INCLUDE", r"C:\Dev\Heroes 3 Exp 2\include"])
        with self.assertRaisesRegex(ValueError, "no row for toolchain:msvc5.0/include"):
            retail_source.include_spellings(self.root, [sdk], {sdk: "msvc5.0"})
        with self.assertRaisesRegex(ValueError, "outside the checkout"):
            retail_source.include_spellings(self.root, [sdk], {})

    def test_an_inferred_spelling_keeps_the_source_identity(self):
        from homm3.core import msvc_names
        rows = retail_source.inferred_sources(HOMM3_DIR)
        # The inferred basename can change independently of the tree name.
        paths = retail_source.read_compile_paths(HOMM3_DIR / retail_source.COMPILE_TABLE)
        spelling, _basis = paths["rmg"]
        source = rows[spelling.lower()]
        self.assertTrue(source.startswith("src/") and source.endswith("/rmg.cpp"), source)
        spelled = source.replace("/", "\\")
        presented = f"?g@?%{spelling}282449279@@3HA"
        checkout = rf"?g@?%Z:\any\checkout\{spelled}17@@3HA"
        tree = rf"?g@?%C:\Dev\Heroes 3 Exp 2\{spelled}99@@3HA"
        self.assertEqual(msvc_names.anonymous_namespaces(presented),
                         msvc_names.anonymous_namespaces(checkout))
        self.assertEqual(msvc_names.anonymous_namespaces(tree),
                         msvc_names.anonymous_namespaces(checkout))
        self.assertTrue(msvc_names.anonymous_namespaces(checkout).startswith("?g@?A0x"))
        proven = r"?g@?%C:\Dev\Heroes 3 Exp 2\Game\ForceFeedback.cpp210603558@@3HA"
        self.assertEqual(msvc_names.anonymous_namespaces(proven), proven)

    def test_headers_beside_a_source_are_the_rows_of_its_directory(self):
        (self.root / "include/ce").mkdir(parents=True)
        (self.root / "include/ce/RawStream.h").write_text("\n")
        self.write("header-paths.tsv", "spelling\theader\tbasis\n"
                   "C:\\Dev\\Heroes 3 Exp 2\\CampaignEditor\\RawStream.h\t"
                   "include/ce/RawStream.h\tinferred: the editor's own copy\n")
        beside = retail_source.headers_beside(
            self.root, r"C:\Dev\Heroes 3 Exp 2\campaigneditor\Army.cpp")
        self.assertEqual(beside, [(r"C:\Dev\Heroes 3 Exp 2\CampaignEditor\RawStream.h",
                                   "include/ce/RawStream.h")])
        self.assertEqual(retail_source.headers_beside(
            self.root, r"C:\Dev\Heroes 3 Exp 2\Editor\Army.cpp"), [])
        (self.root / "include/ce/RawStream.h").unlink()
        with self.assertRaisesRegex(ValueError, "no header include/ce/RawStream.h"):
            retail_source.headers_beside(
                self.root, r"C:\Dev\Heroes 3 Exp 2\CampaignEditor\Army.cpp")

    def test_header_rows_need_a_drive_path_and_a_basis(self):
        self.write("header-paths.tsv", "spelling\theader\tbasis\n"
                   "RawStream.h\tinclude/RawStream.h\tinferred\n")
        with self.assertRaisesRegex(ValueError, "not a drive-absolute header path"):
            retail_source.read_header_paths(self.root / "config/retail/header-paths.tsv")
        self.write("header-paths.tsv", "spelling\theader\tbasis\n"
                   "C:\\Dev\\RawStream.h\tinclude/RawStream.h\t\n")
        with self.assertRaisesRegex(ValueError, "no basis"):
            retail_source.read_header_paths(self.root / "config/retail/header-paths.tsv")

    def test_tracked_tables_are_well_formed(self):
        import tomllib
        retail_source.read_include_paths(HOMM3_DIR / retail_source.INCLUDE_TABLE)
        for image in (None, "h3maped", "h3ccmped"):
            table = HOMM3_DIR / image_path(retail_source.HEADER_TABLE, image)
            for spelling, header in retail_source.read_header_paths(table).items():
                self.assertTrue((HOMM3_DIR / header).is_file(), f"{spelling}: {header}")
        for image, manifest in ((None, "config/units.toml"),
                                ("h3maped", "config/units.h3maped.toml"),
                                ("h3ccmped", "config/units.h3ccmped.toml")):
            units = tomllib.loads((HOMM3_DIR / manifest).read_text())["unit"]
            rows = retail_source.presentations(HOMM3_DIR, units, image)
            self.assertEqual(len(rows), len(units))
            self.assertEqual(len({row.source.lower() for row in rows.values()}), len(rows),
                             "two units of one image share a spelling")


class TreeStagingTests(unittest.TestCase):
    def setUp(self):
        self.base = Path(self.enterContext(tempfile.TemporaryDirectory()))
        self.root = self.base / "checkout"
        self.prefix = self.base / "prefix"
        (self.prefix / "drive_c").mkdir(parents=True)
        (self.prefix / "dosdevices").mkdir()
        (self.prefix / "dosdevices/c:").symlink_to("../drive_c")
        (self.root / "src/editor").mkdir(parents=True)
        (self.root / "src/editor/X.cpp").write_text("x\n")
        (self.root / "build/mfc-sp3/include").mkdir(parents=True)

    def test_a_top_level_directory_is_linked(self):
        spelling = retail_source.stage_tree(self.prefix, self.root, self.root / "src/editor/X.cpp")
        self.assertEqual(spelling, r"C:\Dev\Heroes 3 Exp 2\src\editor\X.cpp")
        self.assertTrue((self.prefix / "drive_c/Dev/Heroes 3 Exp 2/src").is_symlink())
        self.assertTrue(retail_source.names(self.prefix, spelling, self.root / "src/editor/X.cpp"))

    def test_below_build_the_directory_itself_is_linked(self):
        retail_source.stage_tree(self.prefix, self.root, self.root / "build/mfc-sp3/include")
        drive = self.prefix / "drive_c/Dev/Heroes 3 Exp 2"
        self.assertFalse((drive / "build").is_symlink())
        self.assertTrue((drive / "build/mfc-sp3/include").is_symlink())

    def test_another_checkout_takes_the_link_and_is_noticed(self):
        spelling = retail_source.stage_tree(self.prefix, self.root, self.root / "src/editor/X.cpp")
        other = self.base / "other"
        (other / "src/editor").mkdir(parents=True)
        (other / "src/editor/X.cpp").write_text("y\n")
        retail_source.stage_tree(self.prefix, other, other / "src/editor/X.cpp")
        self.assertFalse(retail_source.names(self.prefix, spelling, self.root / "src/editor/X.cpp"))
        self.assertTrue(retail_source.names(self.prefix, spelling, other / "src/editor/X.cpp"))

    def test_a_real_directory_is_not_replaced(self):
        (self.prefix / "drive_c/Dev/Heroes 3 Exp 2/src").mkdir(parents=True)
        with self.assertRaises(FileExistsError):
            retail_source.stage_tree(self.prefix, self.root, self.root / "src/editor/X.cpp")


class FrozenClockTests(unittest.TestCase):
    def test_environment_freezes_utc_wall_time_only(self):
        with tempfile.NamedTemporaryFile() as library:
            env = retail_source.frozen_clock(967772239, library.name)
        self.assertEqual(env, {"LD_PRELOAD": library.name, "TZ": "UTC",
                               "FAKETIME": "2000-09-01 01:37:19",
                               "FAKETIME_DONT_FAKE_MONOTONIC": "1"})

    def test_missing_library_names_the_build_shell(self):
        with self.assertRaisesRegex(RuntimeError, "nix develop"):
            retail_source.frozen_clock(0, "/nonexistent/libfaketime.so.1")


if __name__ == "__main__":
    unittest.main()

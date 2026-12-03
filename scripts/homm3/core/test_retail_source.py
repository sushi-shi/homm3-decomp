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

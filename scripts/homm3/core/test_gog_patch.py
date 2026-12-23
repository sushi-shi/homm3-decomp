"""The GOG patch tool: the CD check of a built game, and every edit."""
import ast
import contextlib
import io
import struct
import sys
import tempfile
import unittest
from pathlib import Path

from homm3.core import gog_patch

BASE = 0x400000


def _game(functions: int = 1, name: bytes = gog_patch.DISC_CHECK_FILE) -> bytes:
    """A PE image with `functions` copies of SetupCDDrive's first
    instructions, each loading `name`."""
    data = bytearray(0x600)
    data[:2] = b"MZ"
    struct.pack_into("<I", data, 0x3C, 0x80)
    data[0x80:0x84] = b"PE\0\0"
    struct.pack_into("<HH", data, 0x84, 0x14C, 2)
    struct.pack_into("<H", data, 0x94, 0xE0)
    struct.pack_into("<I", data, 0x98 + 28, BASE)
    struct.pack_into("<4I", data, 0x178 + 8, 0x200, 0x1000, 0x200, 0x200)
    struct.pack_into("<4I", data, 0x1A0 + 8, 0x200, 0x2000, 0x200, 0x400)
    data[0x410:0x410 + len(name)] = name
    for index in range(functions):
        at = 0x220 + 0x40 * index
        code = gog_patch.DISC_CHECK + struct.pack("<I", BASE + 0x2010)
        data[at:at + len(code)] = code
    return bytes(data)


class DiscCheckTest(unittest.TestCase):
    def test_only_the_first_instructions_change(self):
        game = _game()
        patched = gog_patch.remove_disc_check(game)
        self.assertEqual(patched[0x220:0x226], gog_patch.NO_DISC)
        self.assertEqual(patched[:0x220] + game[0x220:0x226] + patched[0x226:], game)

    def test_a_second_run_changes_nothing(self):
        patched = gog_patch.remove_disc_check(_game())
        self.assertEqual(gog_patch.remove_disc_check(patched), patched)

    def test_an_unknown_or_ambiguous_function_is_refused(self):
        for game in (_game(0), _game(2), _game(name=b"DATA\\OTHER.LOD\0")):
            with self.assertRaises(ValueError):
                gog_patch.remove_disc_check(game)

    def test_the_command_reports_a_check_it_leaves_in(self):
        with tempfile.TemporaryDirectory() as scratch:
            exe = Path(scratch) / "HEROES3.EXE"
            exe.write_bytes(_game(0))
            with contextlib.redirect_stderr(io.StringIO()) as output:
                self.assertEqual(gog_patch.main([str(exe)]), 0)
            self.assertIn("left the CD check", output.getvalue())
            self.assertEqual(exe.read_bytes(), _game(0))


class StandaloneTest(unittest.TestCase):
    def test_standard_library_only(self):
        tree = ast.parse(Path(gog_patch.__file__).read_text())
        modules = {alias.name for node in ast.walk(tree) if isinstance(node, ast.Import)
                   for alias in node.names}
        modules |= {node.module for node in ast.walk(tree) if isinstance(node, ast.ImportFrom)}
        self.assertLessEqual({name.split(".")[0] for name in modules}, sys.stdlib_module_names)


if __name__ == "__main__":
    unittest.main()

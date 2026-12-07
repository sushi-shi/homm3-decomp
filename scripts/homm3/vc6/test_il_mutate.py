import struct
import unittest

from homm3.vc6 import il_mutate
from homm3.vc6.il_mutate import Edit


class EditTest(unittest.TestCase):
    def test_parse(self):
        self.assertEqual(Edit.parse("dup:3:5"), Edit("dup", 3, 5))
        self.assertEqual(Edit.parse("move:3:5@1"), Edit("move", 3, 5, 1))
        for bad in ("dup:3", "move:3:5", "del:5:5", "copy:1:2"):
            with self.assertRaises(ValueError):
                Edit.parse(bad)

    def test_apply(self):
        self.assertEqual(il_mutate.apply_edits(5, [Edit("dup", 1, 3)]), [0, 1, 2, 1, 2, 3, 4])
        self.assertEqual(il_mutate.apply_edits(5, [Edit("del", 1, 3)]), [0, 3, 4])
        self.assertEqual(il_mutate.apply_edits(5, [Edit("move", 3, 5, 1)]), [0, 3, 4, 1, 2])
        self.assertEqual(il_mutate.apply_edits(3, [Edit("dup", 0, 1, 3)]), [0, 1, 2, 0])


class StructureTest(unittest.TestCase):
    def test_statements_stop_at_control_and_lines(self):
        ops = [0x4F, 0x26, 0x30, 0x4B, 0x53, 0x26, 0x38, 0x26, 0x4B, 0x4F, 0x26, 0x4B]
        lines = [10, 10, 10, 10, 10, 10, 10, 10, 10, 11, 11, 11]
        self.assertEqual(il_mutate.statements(lines, ops, 10, 10), [(1, 4, 10), (7, 9, 10)])
        self.assertEqual(il_mutate.statements(lines, ops, 10, 11),
                         [(1, 4, 10), (7, 9, 10), (10, 12, 11)])

    def test_scope_pairs_nest(self):
        self.assertEqual(il_mutate.scope_pairs([0x53, 0x53, 0x54, 0x54]), [(1, 2), (0, 3)])

    def test_relocate(self):
        ex = b"\x00" * 8 + b"BODY" + b"\x4d"
        gl = b"xx\x80" + struct.pack("<i", 8) + b"yy"
        out = il_mutate.relocate(dict(ex=ex, gl=gl), 8, 2, b"NEW")
        self.assertEqual(out["ex"], ex[:-1] + b"NEW\x4d")
        self.assertEqual(struct.unpack_from("<i", out["gl"], 3)[0], len(ex) - 1)
        with self.assertRaises(ValueError):
            il_mutate.relocate(dict(ex=ex, gl=gl), 9, 2, b"NEW")


if __name__ == "__main__":
    unittest.main()

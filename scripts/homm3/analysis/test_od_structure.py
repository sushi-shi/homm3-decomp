"""Tests for homm3.analysis.od_structure: source files and order from the /Od link."""
import unittest

from homm3.analysis import od_structure as s


def own(unit, name, od, index, rva=None):
    return s.Own(unit, name, od, index, rva, "identical", 100.0)


class RunTests(unittest.TestCase):
    def test_a_function_in_another_units_object_is_a_stray(self):
        owns = [own("a", "a1", 0x10, 1), own("a", "a2", 0x20, 2), own("b", "x", 0x30, 9),
                own("a", "a3", 0x40, 3), own("a", "a4", 0x50, 4),
                own("b", "b1", 0x60, 1), own("b", "b2", 0x70, 2)]
        seq = s.runs(owns)
        self.assertEqual([u for u, _fs in seq], ["a", "b", "a", "b"])
        strays = s.strays(seq)
        self.assertEqual([(f.name, before, after) for f, before, after in strays], [("x", "a", "a")])

    def test_unit_order_reads_file_names(self):
        owns = [own("b", "b1", 0x10, 1), own("a", "a1", 0x20, 1), own("c", "c1", 0x30, 1)]
        units, breaks = s.unit_order(s.runs(owns), {"a": "a.cpp", "b": "z.cpp", "c": "c.cpp"})
        self.assertEqual(units, ["b", "a", "c"])
        self.assertEqual(breaks, [("b", "a")])


class OrderTests(unittest.TestCase):
    def test_heaviest_rising_keeps_the_heavy_items(self):
        # 3 beats 1 and 2 when it weighs more than both
        self.assertEqual(s.heaviest_rising([3, 1, 2], [1, 1, 1]), {1, 2})
        self.assertEqual(s.heaviest_rising([3, 1, 2], [1000, 1, 1]), {0})

    def test_a_function_without_a_retail_address_moves(self):
        # ours: f, g, h; /Od: g, h, f. f has no retail address: it is the one to move
        owns = [own("u", "f", 0x30, 1), own("u", "g", 0x10, 2, 0x100), own("u", "h", 0x20, 3, 0x200)]
        rows = s.order_findings(owns, set())
        self.assertEqual([(r["name"], r["verdict"], r["od_after"]) for r in rows], [("f", "fix", "h")])

    def test_retail_order_stands_against_the_od_build(self):
        owns = [own("u", "f", 0x30, 1, 0x100), own("u", "g", 0x10, 2, 0x200), own("u", "h", 0x20, 3, 0x300)]
        rows = s.order_findings(owns, set())
        self.assertEqual([(r["name"], r["verdict"]) for r in rows], [("f", "sod")])


if __name__ == "__main__":
    unittest.main()

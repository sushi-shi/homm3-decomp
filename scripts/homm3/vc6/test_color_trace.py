"""Tooling contracts of the global-coloring tracer (no compiler runs)."""
from __future__ import annotations

import unittest

from homm3.vc6 import color_trace, inline_force

LOG = ("sym 00000010 ?root@@YAXXZ\n"
       "color root=00000010 k=1 chosen=7 eligible=00000182 priority=12 "
       "cost=0,0,0,0,0,0,0,0 group=00a0b0c0\n"
       "color root=00000010 k=2 chosen=8 eligible=00000190 priority=9 "
       "cost=0,0,0,2000,0,0,1000,0 group=00a0b0d0\n"
       "color root=00000010 k=3 chosen=1 eligible=0000000e priority=4\n")


class ParseTest(unittest.TestCase):
    def test_costs_and_group_are_optional_fields(self):
        rows = inline_force.parse_colors(LOG, "?root@@YAXXZ")
        self.assertEqual([r["k"] for r in rows], [1, 2, 3])
        self.assertEqual(rows[1]["cost"], [0, 0, 0, 2000, 0, 0, 1000, 0])
        self.assertEqual(rows[1]["eligible"], [4, 7, 8])
        self.assertEqual(rows[0]["group"], "00a0b0c0")
        self.assertNotIn("cost", rows[2])


class RuleTest(unittest.TestCase):
    def test_lowest_cost_then_preference_order(self):
        # ESI precedes EDI and EBX in C2's preference table.
        self.assertEqual(color_trace.expected_choice([4, 7, 8], [0] * 8), 7)
        # Cost beats preference: ESI and EBX are dearer than EDI.
        self.assertEqual(color_trace.expected_choice([4, 7, 8],
                                                     [0, 0, 0, 2000, 0, 0, 1000, 0]), 8)
        # Signed costs: a negative copy preference wins.
        self.assertEqual(color_trace.expected_choice([1, 2, 3],
                                                     [0, 0, -5, 0, 0, 0, 0, 0]), 3)
        self.assertEqual(color_trace.expected_choice([], [0] * 8), 0)

    def test_alternative_is_next_eligible_in_preference_order(self):
        self.assertEqual(color_trace.alternative(dict(chosen=7, eligible=[4, 7, 8])), 8)
        self.assertEqual(color_trace.alternative(dict(chosen=4, eligible=[4, 7, 8])), 7)
        self.assertEqual(color_trace.alternative(dict(chosen=7, eligible=[7])), 0)


class FootprintTest(unittest.TestCase):
    def test_moved_rows_name_the_group(self):
        base = ["push ebx", "mov esi, dword ptr [ebx]", "inc dword ptr [esi]", "ret"]
        forced = ["push ebx", "mov edi, dword ptr [ebx]", "inc dword ptr [edi]", "ret"]
        result = color_trace.footprint(base, forced, 7, 8)
        self.assertEqual((result["changed"], result["moved"], result["first_index"]), (2, 2, 1))
        self.assertEqual(result["signature"], "mov R, dword ptr [R]")

    def test_compare_flags_a_register_swap(self):
        probe = dict(signature="mov R, dword ptr [R]", first_base="mov esi, dword ptr [ebx]")
        a = dict(selector="a", decisions=[dict(k=1, priority=5, chosen=7, eligible=[7, 8],
                                               cost=[0] * 8, probe=probe)])
        b = dict(selector="b", decisions=[dict(k=1, priority=5, chosen=8, eligible=[7, 8],
                                               cost=[0] * 8, probe=probe)])
        text = color_trace.compare(a, b)
        self.assertIn("<<", text)
        self.assertIn("esi", text)


if __name__ == "__main__":
    unittest.main()

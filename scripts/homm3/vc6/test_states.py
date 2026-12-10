"""Tooling contracts of the compiler state oracle (no compiler runs)."""
from __future__ import annotations

import unittest

from homm3.vc6 import states


class WindowTest(unittest.TestCase):
    def test_runs_and_wrap(self):
        hits = {k: k in range(13, 27) for k in range(64)}
        self.assertEqual(states.windows(hits, 64), [(13, 26)])
        hits = {k: k < 5 or k > 37 for k in range(64)}
        self.assertEqual(states.windows(hits, 64), [(38, 4)])
        # Without a period, or with an incomplete sweep, nothing wraps.
        self.assertEqual(states.windows(hits), [(0, 4), (38, 63)])
        partial = {k: True for k in (0, 1, 62, 63)}
        self.assertEqual(states.windows(partial, 64), [(0, 1), (62, 63)])

    def test_sampled(self):
        hits = {1380: False, 1396: True, 1398: True, 1400: False, 1420: True}
        self.assertEqual(states.sampled_windows(hits), [(1396, 1398), (1420, 1420)])

    def test_format(self):
        self.assertEqual(states.format_window(13, 26), "+13..+26 (= -51..-38)")
        self.assertEqual(states.format_window(5, 5), "+5 (= -59)")
        self.assertEqual(states.format_window(38, 4), "-26..+4 (mod 64)")


class HandleTest(unittest.TestCase):
    def test_clusters(self):
        handles = {"a": 0x2864, "b": 0x28a4, "c": 0x28a5, "d": 0x28b2, "e": 0x28c4}
        clusters = states.cluster_handles(handles, gap=16)
        self.assertEqual([[n for n, _ in c] for c in clusters], [["a"], ["b", "c", "d"], ["e"]])


class RotationTest(unittest.TestCase):
    LOG = ("sym 00000010 ?f@@YAXXZ\n"
           "rotate root=00000010 n=1 cursor=0 key=00000105 busy=00000000\n"
           "rotate root=00000020 n=1 cursor=2 key=00000001 busy=00000000\n"
           "rotate root=00000010 n=2 cursor=1 shift=2 key=00000106 busy=00000002\n")

    def test_parse_filters_root(self):
        rows = states.parse_rotations(self.LOG, {"00000010"})
        self.assertEqual([(r["n"], r["cursor"], r["shift"]) for r in rows], [(1, 0, 0), (2, 1, 2)])
        self.assertEqual(rows[1]["busy"], 2)
        self.assertEqual(rows[0]["key"], 0x105)

    def test_labels(self):
        self.assertEqual(states.rotation_label(1), "one more rotating request")
        self.assertEqual(states.rotation_label(2), "one fewer rotating request")


class DiffTest(unittest.TestCase):
    def test_first_difference(self):
        self.assertEqual(states.first_difference(b"abc", b"abd"), 2)
        self.assertIsNone(states.first_difference(b"abc", b"abc"))
        self.assertEqual(states.first_difference(b"ab", b"abc"), 2)


class PriorityTest(unittest.TestCase):
    # setMap's three bonus groups (regalloc.md 3b): k=8 (h17/t61, 81)
    # takes ESI only colored before k=6 (h1c, 83).
    DECISIONS = [dict(k=6, chosen=7, priority=83, handle=0x1c, tie=0xc0),
                 dict(k=7, chosen=7, priority=81, handle=0x1d, tie=0xb9),
                 dict(k=8, chosen=8, priority=81, handle=0x17, tie=0x61)]

    def test_needs(self):
        # over 83 (h1c's tie key is larger) and over h1d's 81 (tie b9 > 61)
        # nearest holder first: over h1d's 81 (tie b9 > 61), then h1c's 83
        self.assertEqual(states.priority_needs(self.DECISIONS, 8, 7),
                         [(0x17, 1), (0x1d, -1), (0x17, 3), (0x1c, -3)])
        self.assertEqual(states.priority_needs(self.DECISIONS, 6, 8), [])


class OrderTest(unittest.TestCase):
    def test_pairs(self):
        good, total, bad = states.order_pairs(["a", "c", "b", "x"], ["a", "b", "c"])
        self.assertEqual((good, total), (2, 3))
        self.assertEqual(bad, [("c", "b")])

    def test_placement_order(self):
        table = ("# header\n"
                 "0x00000300\t0x10\tfunc\tc\tU\texternal\n"
                 "0x00000100\t0x10\tfunc\ta\tU\texternal\n"
                 "0x00000200\t0x10\tdata\td\tU\texternal\n"
                 "0x00000050\t0x10\tfunc\tz\tOther\texternal\n"
                 "0x00090000\t0x10\tfunc\tfar\tU\texternal\n")
        self.assertEqual(states.placement_order(table, "U"), ["a", "c"])

    def test_movable(self):
        moved = states.movable_pairs([["a", "b", "c"], ["b", "a", "c"], ["a", "b", "c"]])
        self.assertEqual(moved, {("a", "b")})


class CompilerNameTest(unittest.TestCase):
    def test_a_normalized_anonymous_scope_finds_the_compiled_spelling(self):
        compiled = "??0TMap@?%C:\\Dev\\Heroes 3 Exp 2\\Editor\\GameMap.cpp17579874@@QAE@XZ"
        functions = {compiled: b"", "??0TMap@@QAE@XZ": b""}
        self.assertEqual(states.compiler_name(functions, "??0TMap@?A0x751a4a4f@@QAE@XZ"), compiled)

    def test_a_present_or_unscoped_name_is_kept(self):
        self.assertEqual(states.compiler_name({"?f@@YAXXZ": b""}, "?f@@YAXXZ"), "?f@@YAXXZ")
        self.assertEqual(states.compiler_name({}, "?g@?A0x1@@YAXXZ"), "?g@?A0x1@@YAXXZ")


class BinTraceTest(unittest.TestCase):
    LOG = "\n".join([
        "binvar root=10 n=0 kind=5 sym=3 size=4 weight=9 var=0 as=3/_is_siege",
        "binvar root=10 n=1 kind=4 sym=8 size=4 weight=7 var=3 as=8/_my_hero",
        "binvar root=10 n=2 kind=3 sym=10c5 size=4 weight=2 var=4 as=?",
        "bin root=10 i=0 fixed size=4 refs=0 key=0 members=0:3/_is_siege,3:8/_my_hero",
        "bin root=10 i=1 movable size=4 refs=11 key=2750 members=4:10c5",
        "bin root=20 i=0 fixed size=4 refs=0 key=0",
    ])

    def test_the_selected_roots_list_and_bins_are_read(self):
        variables, bins = states.parse_bins(self.LOG, {"10"})
        self.assertEqual([v["name"] for v in variables], ["_is_siege", "_my_hero", None])
        self.assertEqual(variables[1]["handle"], 8)
        self.assertEqual(variables[1]["var"], 3)
        self.assertEqual((variables[1]["size"], variables[1]["weight"]), (4, 7))
        self.assertTrue(bins[0]["fixed"])
        self.assertEqual([m["name"] for m in bins[0]["members"]], ["_is_siege", "_my_hero"])
        self.assertEqual((bins[1]["refs"], bins[1]["key"]), (11, 2750))
        self.assertEqual(bins[1]["members"][0]["handle"], 0x10c5)

    def test_with_spells_the_bin_knobs(self):
        env, _ = states.parse_with(["binfirst=8,f2", "binswap=9:10"])
        self.assertEqual(env, {"HOMM3_VC6_BIN_FIRST": "8,f2", "HOMM3_VC6_BIN_SWAP": "9:10"})


class AddressTraceTest(unittest.TestCase):
    def test_the_last_listing_of_the_root_is_read(self):
        log = "\n".join([
            "addr root=10 n=1 site=31929 base=11 index=22 scale=0",
            "addr root=10 n=1 site=5332a base=33 index=44 scale=2",
            "addr root=10 n=2 site=7a7a4 base=55 index=66 scale=0 swapped",
            "addr root=20 n=1 site=31929 base=1 index=2 scale=0",
        ])
        rows = states.parse_addresses(log, {"10"})
        self.assertEqual([(r["n"], r["site"], r["base"], r["index"], r["scale"]) for r in rows],
                         [(1, 0x5332a, 0x33, 0x44, 2), (2, 0x7a7a4, 0x55, 0x66, 0)])

    def test_with_spells_the_address_knob(self):
        env, _ = states.parse_with(["addrswap=3,7"])
        self.assertEqual(env, {"HOMM3_VC6_ADDR_SWAP": "3,7"})


class WithTest(unittest.TestCase):
    def test_parse(self):
        env, shift = states.parse_with(["cb=1400", "handles=2864:12", "rotate=79:1"])
        self.assertEqual(env["HOMM3_VC6_CB_SET"], "*root*=1400")
        self.assertEqual(env["HOMM3_VC6_HANDLE_SHIFT"], "2864:12")
        self.assertEqual(shift, 12)
        env, shift = states.parse_with(["handles=5"])
        self.assertEqual((env["HOMM3_VC6_HANDLE_SHIFT"], shift), ("1:5", 5))
        with self.assertRaises(ValueError):
            states.parse_with(["bogus=1"])

    def test_merge_combines_lists(self):
        merged = states.merge_env({"HOMM3_VC6_ROTATE": "3:1", "HOMM3_VC6_CB_SET": "*root*=9"},
                                  {"HOMM3_VC6_ROTATE": "7:2", "HOMM3_VC6_CB_SET": "*root*=10"})
        self.assertEqual(merged, {"HOMM3_VC6_ROTATE": "3:1,7:2",
                                  "HOMM3_VC6_CB_SET": "*root*=10"})

    def test_heap_pads(self):
        self.assertEqual(states.heap_pads("0:1024:256"), [0, 256, 512, 768])
        self.assertEqual(len(states.heap_pads(None)), 64)


class LinkageTest(unittest.TestCase):
    # Two data records as tradpost's capture has them: a file static
    # (`$name`, storage 4, address taken) and an external definition
    # (decorated name, storage 1), each behind its record lead and handle.
    STATIC = b"\x01\x00\x46\xcd\x02\x00$g_priceRatio\x00\x01\x00\x02\x04\x04\x00\x21\x00"
    EXTERN = (b"\x01\x00\x32\xa0\x02\x00\x00?gpCurPlayer@@3PAVplayerData@@A\x00"
              b"\x03\x00\x02\x01\x04\x00\x01\x00")
    GL = b"\x11\x86junk\x00" + STATIC + EXTERN + b"\x00"

    def test_records(self):
        r = states.gl_data_record(self.GL, "_g_priceRatio")
        self.assertEqual((r["name"], r["storage"]), ("$g_priceRatio", 4))
        r = states.gl_data_record(self.GL, "?gpCurPlayer@@3PAVplayerData@@A")
        self.assertEqual((r["name"], r["storage"]), ("?gpCurPlayer@@3PAVplayerData@@A", 1))
        # A bare name finds either form.
        self.assertEqual(states.gl_data_record(self.GL, "gpCurPlayer")["storage"], 1)
        self.assertEqual(states.gl_data_record(self.GL, "g_priceRatio")["storage"], 4)
        self.assertIsNone(states.gl_data_record(self.GL, "g_missing"))

    def test_linkage_edit_changes_one_byte(self):
        gl = states.apply_gl_edits(self.GL, [("linkage", "g_priceRatio", "extern")])
        self.assertEqual(len(gl), len(self.GL))
        self.assertEqual(sum(a != b for a, b in zip(gl, self.GL)), 1)
        self.assertEqual(states.gl_data_record(gl, "g_priceRatio")["storage"], 1)
        gl = states.apply_gl_edits(gl, [("linkage", "gpCurPlayer", "static")])
        self.assertEqual(states.gl_data_record(gl, "gpCurPlayer")["storage"], 4)
        with self.assertRaises(ValueError):
            states.apply_gl_edits(self.GL, [("linkage", "g_priceRatio", "weak")])

    def test_rename_keeps_the_form(self):
        gl = states.apply_gl_edits(self.GL, [("rename", "g_priceRatio", "g_ratio")])
        self.assertEqual(states.gl_data_record(gl, "g_ratio")["name"], "$g_ratio")
        gl = states.apply_gl_edits(gl, [("rename", "gpCurPlayer", "gpPlayer")])
        r = states.gl_data_record(gl, "gpPlayer")
        self.assertEqual((r["name"], r["storage"]), ("?gpPlayer@@3PAVplayerData@@A", 1))

    def test_with(self):
        self.assertEqual(states.parse_gl_with(["linkage=g_priceRatio:extern", "cb=3",
                                               "rename=a:b"]),
                         [("linkage", "g_priceRatio", "extern"), ("rename", "a", "b")])
        env, _ = states.parse_with(["linkage=g_priceRatio:extern"])
        self.assertEqual(env, {})
        with self.assertRaises(ValueError):
            states.parse_gl_with(["linkage=g_priceRatio"])

    def test_collateral(self):
        base = {"f": 99.0, "g": 100.0, "h": 98.0}
        moved = states.collateral(base, {"f": 100.0, "g": 99.5, "h": 98.0}, "f")
        self.assertEqual(moved, [{"function": "g", "before": 100.0, "after": 99.5}])


class ReportTest(unittest.TestCase):
    def test_reach_line(self):
        report = dict(symbol="?f@@YAXXZ", unit="u", rva=0x1000, plain_score=94.0,
                      base_score=94.0,
                      handles=dict(relevant={"_g": 0x10}, clusters=[["_g"]], sweeps=[dict(
                          cluster=0, before="the top of the unit", h0=1, classes=2,
                          scores={0: 94.0, 1: 100.0}, exact=[(1, 1)], best=100.0,
                          best_windows=[(1, 1)])]),
                      rotate=dict(requests=3, best=[dict(n=2, d=2, score=100.0)]))
        text = states.format_report(report)
        self.assertIn("EXACT at +1 (= -63) handles before the top of the unit", text)
        self.assertIn("one fewer rotating request before scratch request 2", text)
        self.assertIn("not recovered source", text)


if __name__ == "__main__":
    unittest.main()

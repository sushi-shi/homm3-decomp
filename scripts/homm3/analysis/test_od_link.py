"""Tests for homm3.analysis.od_link and od_exe_diff: the Chinese SoD link and its comparison."""
import struct
import unittest

from homm3.analysis import od_build as ob, od_exe_diff as d, od_link as link


class LinkInputTests(unittest.TestCase):
    def test_objects_follow_the_source_file_names(self):
        units = [{"unit": u, "source": s} for u, s in (
            ("bitmap816", "src/Game/bitmap816.cpp"), ("bitmap8", "src/Game/bitmap8.cpp"),
            ("bitmap16", "src/ResourceManager/bitmap16.cpp"), ("Army", "src/Game/Army.cpp"))]
        self.assertEqual([u["unit"] for u in link.source_order(units)],
                         ["Army", "bitmap16", "bitmap8", "bitmap816"])
        rmg = {"unit": "rmg", "source": "src/Editor/rmg.cpp",
               "retail_source": "C:\\Dev\\Heroes 3 Exp 2\\Game\\random_map.cpp"}
        placer = {"unit": "random_object_placer", "source": "src/Editor/random_object_placer.cpp"}
        town = {"unit": "quicktownwindow", "source": "src/Game/quicktownwindow.cpp"}
        self.assertEqual([u["unit"] for u in link.source_order([placer, rmg, town])],
                         ["quicktownwindow", "rmg", "random_object_placer"])

    def test_the_clock_is_the_original_stamp_in_utc(self):
        header = bytearray(0x100)
        struct.pack_into("<I", header, 0x3C, 0x80)
        struct.pack_into("<I", header, 0x88, 0x3973F34F)
        self.assertEqual(link.od_stamp(bytes(header)), 0x3973F34F)
        import os
        os.environ.setdefault("HOMM3_FAKETIME_LIB", __file__)
        env = link.frozen_clock(0x3973F34F)
        self.assertEqual(env["FAKETIME"], "2000-07-18 06:03:59")
        self.assertEqual(env["TZ"], "UTC")

    def test_the_line_keeps_the_original_descriptor_order(self):
        dlls = [name[:-4] for name in link.LIBRARIES
                if name not in ("winspool.lib", "comdlg32.lib", "oleaut32.lib", "uuid.lib",
                                "odbc32.lib", "odbccp32.lib", "dxguid.lib")]
        self.assertEqual(dlls, ["version", "winmm", "mss32", "smackw32", "ddraw", "wsock32",
                                "kernel32", "user32", "gdi32", "advapi32", "shell32", "ole32",
                                "binkw32", "ifc21"])

    def test_the_od_compile_takes_the_debug_runtime(self):
        self.assertEqual([ob.DEBUG_RUNTIME.get(f, f) for f in ("/MT", "/GX", "/ML")],
                         ["/MTd", "/GX", "/MLd"])
        self.assertNotIn("/D_DEBUG", ob.OD_FLAGS)


class Function:
    def __init__(self, name, size, static=False):
        self.name, self.size, self.static = name, size, static


class Unit:
    def __init__(self, name, functions):
        self.name, self.functions = name, functions


class ComparisonTests(unittest.TestCase):
    def test_statics_take_the_spans_behind_the_last_public(self):
        units = [Unit("a", [Function("_$E1@a", 21, True), Function("f", 100)]),
                 Unit("b", [Function("f", 100), Function("_$E1@b", 40, True), Function("g", 8)])]
        # f is public at the model's own address; g has moved by 0x10
        items, checked, agreed = d.game_contributions(units, {"f": 0x1020, "g": 0x10B0}, 0x1000)
        self.assertEqual([(i.key, i.va) for i in items],
                         [("_$E1@a", 0x1000), ("f", 0x1020), ("_$E1@b", 0x10A0), ("g", 0x10B0)])
        self.assertEqual((checked, agreed), (2, 1))
        self.assertEqual(items[2].unit, "b")

    def test_an_order_break_is_a_step_back_in_original_order(self):
        pairs = [(0x10, 0x100), (0x20, 0x200), (0x30, 0x150), (0x40, 0x160), (0x50, 0x300)]
        self.assertEqual(d.order_breaks(pairs), [2])
        self.assertEqual(d.order_breaks([(0x30, 0x200), (0x10, 0x100), (0x20, 0x150)]), [])

    def test_library_pieces_pair_in_order(self):
        candidate = ["prologue", "ret", "ret", "nop"]
        original = ["prologue", "xor", "ret", "ret", "nop"]
        self.assertEqual(d.matched_runs(candidate, original), [(0, 0), (1, 2), (2, 3), (3, 4)])

    def test_equal_stubs_match_in_order_around_unique_anchors(self):
        a = ["x", "s", "s", "u", "s", "y", "s"]
        b = ["s", "x", "s", "s", "v", "u", "s", "s", "y"]
        pairs = d.matched_runs(a, b)
        self.assertEqual([(a[i], b[j]) for i, j in pairs if a[i] != b[j]], [])
        self.assertEqual([i for i, _j in pairs], sorted(i for i, _j in pairs))
        self.assertEqual([j for _i, j in pairs], sorted(j for _i, j in pairs))
        self.assertIn((3, 5), pairs)            # the unique "u" anchors the middle
        self.assertEqual(d.increasing([3, 1, 2, 5, 4]), [1, 2, 4])

    def test_a_moved_piece_keeps_its_identity(self):
        a = ["p", "q", "r", "s"]
        b = ["p", "r", "s", "q"]
        self.assertEqual(d.matched_runs(a, b), [(0, 0), (2, 1), (3, 2)])
        self.assertEqual(d.matched_pieces(a, b), [(0, 0), (1, 3), (2, 1), (3, 2)])
        # two equal leftovers on a side say nothing about which went where
        self.assertEqual(d.matched_pieces(["s", "x", "s"], ["y", "s", "s", "z"])[:1], [(0, 1)])
        self.assertEqual(d.matched_pieces(["x", "t", "t"], ["t", "y", "t"]), [(1, 0), (2, 2)])

    def test_the_summary_names_what_is_left(self):
        self.assertEqual(d.remaining_summary({}), "identical to the original.")
        line = d.remaining_summary({"code-order": 3, "ilt-jumps": 7, "section-sizes": 64})
        self.assertEqual(line, "not identical to the original yet. Left to fix: incremental "
                               "jumps 7 off; 3 breaks in code order; section sizes 64 bytes "
                               "off in total.")


class StateTests(unittest.TestCase):
    def test_the_state_renders_as_the_readme_bullet_and_table(self):
        import tempfile
        from pathlib import Path
        report = d.Report(counts={"code-order": 2, "ilt-jumps": 7},
                          figures={"file:measured": 20261214, "file:.text:same": 5,
                                   "file:.text:bytes": 10, "file:.text:size": 10,
                                   "file:.text:candidate": 10, "file:.text:vsize": 9,
                                   "file:.text:candidate-vsize": 8, "file:file:same": 6,
                                   "file:file:bytes": 12, "file:file:size": 12,
                                   "file:file:candidate": 12})
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "state.tsv"
            d.write_state(report, path)
            state = d.read_state(path)
        self.assertEqual(state["code-order"], 2)
        bullet, table = d.readme_lines(state)
        self.assertTrue(bullet.startswith("- Whole executable — not identical to the original "
                                          "yet. Left to fix: incremental jumps 7 off; 2 breaks"))
        self.assertIn("Last linked 2026-12-14", bullet)
        self.assertTrue(any("`.text`" in row and "9 / 8 (differs)" in row for row in table))
        self.assertIsNone(d.readme_lines({}))


def image(text: bytes, base=0x400000):
    """A one-section PE of `text` at RVA 0x1000, for exe_diff.Image."""
    from homm3.verify.exe_diff import Image, Section
    data = bytes(0x1000) + text
    return Image(data, base, [Section(".text", 0x1000, len(text), 0x1000, len(text), 0x60000020)])


class ByteComparisonTests(unittest.TestCase):
    def test_a_call_reaching_the_paired_body_is_equal(self):
        from homm3.verify.exe_diff import Mapping
        # original: call +0 to 0x401010; candidate: call to 0x401020, paired with 0x401010
        original = image(b"\xe8\x0b\x00\x00\x00" + bytes(11) + b"\xc3" + bytes(15) + b"\xc3")
        candidate = image(b"\xe8\x1b\x00\x00\x00" + bytes(27) + b"\xc3")
        mapping = Mapping([(0x401000, 0x401000), (0x401010, 0x401020)], original, candidate)
        self.assertEqual(d.compare_bytes(mapping, original, candidate, 0x401000, 0x401005,
                                         0x401000, 0x401005, set(), set()), (0, 0))
        # the same call to an unpaired place is one address field, not code
        mapping = Mapping([(0x401000, 0x401000)], original, candidate)
        self.assertEqual(d.compare_bytes(mapping, original, candidate, 0x401000, 0x401005,
                                         0x401000, 0x401005, set(), set()), (0, 1))

    def test_a_byte_behind_a_call_is_an_instruction_byte(self):
        from homm3.verify.exe_diff import Mapping
        original = image(b"\xe8\x00\x00\x00\x00\x33\xc0")
        candidate = image(b"\xe8\x00\x00\x00\x00\x31\xc0")
        mapping = Mapping([(0x401000, 0x401000)], original, candidate)
        self.assertEqual(d.compare_bytes(mapping, original, candidate, 0x401000, 0x401007,
                                         0x401000, 0x401007, set(), set()), (1, 0))

    def test_instruction_bytes_and_lengths_differ(self):
        from homm3.verify.exe_diff import Mapping
        original = image(b"\x33\xc0\xc3")
        candidate = image(b"\x31\xc0\xc3\x90")
        mapping = Mapping([(0x401000, 0x401000)], original, candidate)
        self.assertEqual(d.compare_bytes(mapping, original, candidate, 0x401000, 0x401003,
                                         0x401000, 0x401004, set(), set()), (2, 0))


if __name__ == "__main__":
    unittest.main()

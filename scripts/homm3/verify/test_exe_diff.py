"""exe-diff pairs retail and candidate bytes through anchors and names fields."""
import struct
import unittest

from homm3.verify import exe_diff

BASE = 0x400000


def _image(text: bytes, data: bytes, *, stamp: int = 0x39B53878,
           text_vsize: int | None = None) -> bytes:
    """A two-section PE32 image: .text at RVA 0x1000, .data at 0x2000, file
    alignment 0x200, raw data at 0x200 and 0x400."""
    out = bytearray(0x600)
    out[:2] = b"MZ"
    struct.pack_into("<I", out, 0x3C, 0x80)
    out[0x80:0x84] = b"PE\0\0"
    struct.pack_into("<HHI", out, 0x84, 0x14C, 2, stamp)
    struct.pack_into("<HH", out, 0x94, 0xE0, 0x10F)
    struct.pack_into("<H", out, 0x98, 0x10B)
    struct.pack_into("<III", out, 0x98 + 28, BASE, 0x1000, 0x200)
    struct.pack_into("<I", out, 0x98 + 92, 16)
    for i, (name, rva, raw, body, vsize, chars) in enumerate((
            (b".text", 0x1000, 0x200, text, text_vsize or len(text), 0x60000020),
            (b".data", 0x2000, 0x400, data, len(data), 0xC0000040))):
        at = 0x178 + 40 * i
        out[at:at + len(name)] = name
        struct.pack_into("<IIII", out, at + 8, vsize, rva, 0x200, raw)
        struct.pack_into("<I", out, at + 36, chars)
        out[raw:raw + len(body)] = body
    return bytes(out)


class HeaderTest(unittest.TestCase):
    def test_names_differing_fields(self):
        a = _image(b"\x90" * 16, b"\0" * 16)
        b = _image(b"\x90" * 16, b"\0" * 16, stamp=1, text_vsize=0x20)
        rows = {name: (x, y) for name, x, y in exe_diff.header_diff(a, b)}
        self.assertEqual(rows["TimeDateStamp"], (0x39B53878, 1))
        self.assertEqual(rows[".text VirtualSize"], (16, 0x20))
        self.assertNotIn("Machine", rows)

    def test_identical_images_have_no_differences(self):
        a = _image(b"\xcc" * 8, b"\1" * 8)
        self.assertEqual(exe_diff.header_diff(a, a), [])


class CompareTest(unittest.TestCase):
    def _pair(self, text_a, text_b, data_a, data_b, anchors):
        retail = exe_diff.Image.read(_image(text_a, data_a))
        candidate = exe_diff.Image.read(_image(text_b, data_b))
        return retail, candidate, exe_diff.Mapping(anchors, retail, candidate)

    def test_shifted_item_compares_through_its_anchor(self):
        # retail: f at 0x401000 (4 bytes), g at 0x401010; candidate: f grew
        # by 2 bytes, so g sits at 0x401012
        text_a = b"\x55\x8b\xec\xc3" + b"\xcc" * 12 + b"\x33\xc0\xc3"
        text_b = b"\x55\x8b\xec\x90\x90\xc3" + b"\xcc" * 12 + b"\x33\xc0\xc3"
        retail, candidate, mapping = self._pair(
            text_a, text_b, b"", b"", [(0x401000, 0x401000), (0x401010, 0x401012)])
        runs, _seen = exe_diff.compare_sections(retail, candidate, mapping)
        self.assertEqual([(r.start, r.end, r.differing) for r in runs], [(0x401003, 0x401006, 3)])

    def test_moved_pointer_target_is_equal(self):
        # .data holds a pointer to g; g moved by 2 in the candidate, and so
        # does the pointer's value
        text = b"\xcc" * 16 + b"\x33\xc0\xc3"
        retail, candidate, mapping = self._pair(
            text, b"\xcc\xcc" + text, struct.pack("<I", 0x401010), struct.pack("<I", 0x401012),
            [(0x401010, 0x401012)])
        runs, _seen = exe_diff.compare_sections(retail, candidate, mapping)
        self.assertEqual([r for r in runs if r.start >= 0x402000], [])

    def test_rel32_call_to_a_moved_target_is_equal(self):
        # call g: E8 rel32 from 0x401000 to 0x401010 (retail) / 0x401012
        retail_text = b"\xe8" + struct.pack("<i", 0x401010 - 0x401005) + b"\xcc" * 11 + b"\xc3"
        candidate_text = (b"\xe8" + struct.pack("<i", 0x401012 - 0x401005)
                          + b"\xcc" * 13 + b"\xc3")
        retail, candidate, mapping = self._pair(
            retail_text, candidate_text, b"", b"",
            [(0x401000, 0x401000), (0x401010, 0x401012)])
        runs, _seen = exe_diff.compare_sections(retail, candidate, mapping)
        self.assertEqual(runs, [])

    def test_unpaired_candidate_bytes_are_extra(self):
        # the candidate links three bytes between f and g that retail lacks
        retail, candidate, mapping = self._pair(
            b"\xc3" + b"\xcc" * 15 + b"\xc3",
            b"\xc3" + b"\xcc" * 15 + b"\x90\x90\xc3" + b"\xcc" * 13 + b"\xc3", b"", b"",
            [(0x401000, 0x401000), (0x401010, 0x401020)])
        _runs, seen = exe_diff.compare_sections(retail, candidate, mapping)
        extra = exe_diff.extra_runs(candidate, seen, {".text": 0xCC, ".data": 0})
        self.assertEqual([(r.start, r.differing) for r in extra], [(0x401010, 3)])

    def test_shift_lists_where_file_offsets_part(self):
        text_a = b"\x55\x8b\xec\xc3" + b"\xcc" * 12 + b"\x33\xc0\xc3"
        text_b = b"\x55\x8b\xec\x90\x90\xc3" + b"\xcc" * 12 + b"\x33\xc0\xc3"
        retail, candidate, mapping = self._pair(
            text_a, text_b, b"", b"", [(0x401000, 0x401000), (0x401010, 0x401012)])
        moved = [s for s in exe_diff.shifts(retail, candidate, mapping) if s.delta]
        self.assertEqual([(s.section, s.start, s.delta) for s in moved],
                         [(".text", 0x401010, 2)])


class ClassifyTest(unittest.TestCase):
    def test_kinds(self):
        retail = exe_diff.Image.read(_image(b"\x90" * 0x40, b"\0" * 0x20))
        items = [exe_diff.Item(0x401000, 0x10, "?f@@YAXXZ", "a", True, 100.0),
                 exe_diff.Item(0x401010, 0x10, "?g@@YAXXZ", "a", True, 97.0),
                 exe_diff.Item(0x401020, 0x10, "?h@@YAXXZ", "b", True, 100.0),
                 exe_diff.Item(0x402000, 0x10, "_table", "b", False)]
        runs = [exe_diff.Run(0x401004, 0x401008, 0x401004, 4),
                exe_diff.Run(0x401014, 0x401018, 0x401014, 4),
                exe_diff.Run(0x401024, 0x401028, 0x401024, 4),
                exe_diff.Run(0x402004, 0x402008, 0x402004, 4),
                exe_diff.Run(0x402018, 0x40201c, 0x402018, 4)]
        exe_diff.classify(runs, retail, items, {"?f@@YAXXZ", "?g@@YAXXZ", "_table"},
                          {".text": 0xCC, ".data": 0})
        self.assertEqual([r.kind for r in runs],
                         ["exact-code", "nonexact", "absent", "data", "padding"])
        self.assertEqual((runs[1].item, runs[1].offset), ("?g@@YAXXZ", 4))


class WriteStateTest(unittest.TestCase):
    def test_records_the_file_figures_only(self):
        import tempfile
        from pathlib import Path
        from unittest import mock
        from homm3.verify import link_diff
        retail = _image(b"\x90" * 16, b"\0" * 16)
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            candidate = root / "c.exe"
            candidate.write_bytes(_image(b"\x90" * 15 + b"\xcc", b"\0" * 16))
            state = root / "link_state.tsv"
            state.write_text("region\tcount\ncode-exact\t3\n")
            image = mock.Mock(data=retail)
            with mock.patch("homm3.core.common.load_image", return_value=(image, {})), \
                    mock.patch("homm3.core.common.HOMM3_DIR", root), \
                    mock.patch("homm3.core.post_link.read_edits",
                               return_value=link_diff.Edits()), \
                    mock.patch.object(link_diff, "STATE", state), \
                    mock.patch.object(link_diff, "_import_ranges", return_value=[]), \
                    mock.patch("builtins.print"):
                self.assertEqual(exe_diff.main(["--candidate", str(candidate),
                                                "--write-state"]), 0)
            written = link_diff.read_state(state)
        self.assertEqual(written["code-exact"], 3)
        self.assertEqual((written["file:.text:same"], written["file:.text:bytes"]),
                         (0x1FF, 0x200))
        self.assertEqual(written["file:file:bytes"], 0x600)


if __name__ == "__main__":
    unittest.main()

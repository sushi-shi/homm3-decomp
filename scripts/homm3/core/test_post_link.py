"""Post-link edits: LINK's views of the retail image and the step back."""
import struct
import tempfile
import unittest
from pathlib import Path

from homm3.core import common, post_link


def _edits(rows: str) -> post_link.Edits:
    with tempfile.TemporaryDirectory() as directory:
        path = Path(directory) / "edits.tsv"
        path.write_text("kind\toffset\tsize\tretail\tlink\twhat\tevidence\n" + rows)
        return post_link.read_edits(path)


def _image() -> bytearray:
    """Headers, .text at rva 0x1000 (raw 0x200) and .idata at rva 0x2000
    (raw 0x400) holding one KERNEL32 import by name and one by ordinal."""
    data = bytearray(0x600)
    data[:2] = b"MZ"
    struct.pack_into("<I", data, 0x3C, 0x80)
    data[0x80:0x84] = b"PE\0\0"
    struct.pack_into("<HH", data, 0x84, 0x14C, 2)
    struct.pack_into("<H", data, 0x94, 0xE0)
    struct.pack_into("<I", data, 0x98 + 28, 0x400000)
    struct.pack_into("<II", data, 0x98 + 96 + 8, 0x2000, 40)      # import directory
    data[0x178:0x17D] = b".text"
    struct.pack_into("<4I", data, 0x178 + 8, 0x100, 0x1000, 0x200, 0x200)
    data[0x1A0:0x1A6] = b".idata"
    struct.pack_into("<4I", data, 0x1A0 + 8, 0x100, 0x2000, 0x200, 0x400)
    idata = 0x400
    struct.pack_into("<5I", data, idata, 0x2040, 0, 0, 0x2080, 0x2060)
    struct.pack_into("<3I", data, idata + 0x40, 0x20A0, 0x80000005, 0)
    struct.pack_into("<3I", data, idata + 0x60, 0x20A0, 0x80000005, 0)
    data[idata + 0x80:idata + 0x8D] = b"KERNEL32.dll\0"
    struct.pack_into("<H", data, idata + 0xA0, 0x1234)
    data[idata + 0xA2:idata + 0xA9] = b"GetFoo\0"
    return data


_ROWS = ("bytes\t0x210\t2\teb90\t7512\tcode\t-\n"
         "bytes\t0x1fc\t2\t0505\t0000\theader pad\t-\n"
         "import-dll-name\tKERNEL32.dll\t-\tKeRNeL32.dll\tKERNEL32.dll\tname\t-\n"
         "import-hints\tKERNEL32.dll\t-\t0\tlibrary\thints\t-\n"
         "import-timestamp\t*\t-\t0xad2b0000\t0x0\tstamp\t-\n"
         "import-orphan\t0x20c0\t-\tGetBar\t-\torphan\t-\n")


def _linked() -> bytes:
    data = _image()
    data[0x210:0x212] = bytes.fromhex("7512")
    return bytes(data)


class PostLinkTest(unittest.TestCase):
    def test_apply_makes_every_stated_edit(self):
        shipped, findings = post_link.apply(_linked(), _edits(_ROWS))
        self.assertEqual(findings, [])
        self.assertEqual(shipped[0x210:0x212], bytes.fromhex("eb90"))
        self.assertEqual(shipped[0x1FC:0x1FE], bytes.fromhex("0505"))
        self.assertEqual(shipped[0x480:0x48C], b"KeRNeL32.dll")
        self.assertEqual(struct.unpack_from("<I", shipped, 0x404)[0], 0xAD2B0000)
        self.assertEqual(shipped[0x4A0:0x4A2], b"\0\0")
        self.assertEqual(shipped[0x4A2:0x4A8], b"GetFoo")
        self.assertEqual(shipped[0x4C0:0x4C7], b"GetBar\0")

    def test_link_view_undoes_the_byte_edits_and_apply_is_idempotent(self):
        edits = _edits(_ROWS)
        shipped, _ = post_link.apply(_linked(), edits)
        view, findings = post_link.link_view(shipped, edits)
        self.assertEqual(findings, [])
        self.assertEqual(view[0x210:0x212], bytes.fromhex("7512"))
        self.assertEqual(view[0x4C0:0x4C7], bytes(7))
        again, findings = post_link.apply(view, edits)
        self.assertEqual((again, findings), (shipped, []))

    def test_linked_view_reverts_the_import_rules_too(self):
        edits = _edits(_ROWS)
        shipped, _ = post_link.apply(_linked(), edits)
        hints = {("kernel32.dll", "GetFoo"): 0x1234}
        view, findings = post_link.linked_view(shipped, edits, hints)
        self.assertEqual(findings, [])
        self.assertEqual(view, _linked())            # every byte as LINK wrote it
        self.assertEqual(view[0x480:0x48C], b"KERNEL32.dll")
        self.assertEqual(struct.unpack_from("<I", view, 0x404)[0], 0)
        self.assertEqual(struct.unpack_from("<H", view, 0x4A0)[0], 0x1234)
        # link_view keeps the import rules for link-diff's own comparison
        self.assertEqual(post_link.link_view(shipped, edits)[0][0x480:0x48C], b"KeRNeL32.dll")

    def test_linked_view_reports_a_hint_no_library_gives(self):
        edits = _edits(_ROWS)
        shipped, _ = post_link.apply(_linked(), edits)
        view, findings = post_link.linked_view(shipped, edits, {})
        self.assertEqual(view[0x4A0:0x4A2], b"\0\0")
        self.assertEqual(len(findings), 1)
        self.assertIn("GetFoo", findings[0])

    def test_apply_reports_a_row_without_link_bytes(self):
        data = bytearray(_linked())
        data[0x210:0x212] = b"\x90\x90"
        shipped, findings = post_link.apply(bytes(data), _edits(_ROWS))
        self.assertEqual(shipped[0x210:0x212], b"\x90\x90")
        self.assertEqual(len(findings), 1)
        self.assertIn("0x210", findings[0])

    def test_code_view_reverts_only_rows_inside_function_extents(self):
        edits = _edits(_ROWS)
        shipped, _ = post_link.apply(_linked(), edits)
        functions = [{"rva": 0x1008, "size": 0x20}]
        view = post_link.code_view(shipped, edits, functions)
        self.assertEqual(view[0x210:0x212], bytes.fromhex("7512"))      # in 0x1008..0x1028
        self.assertEqual(view[0x1FC:0x1FE], bytes.fromhex("0505"))      # header: shipped
        self.assertEqual(view[0x480:0x48C], b"KeRNeL32.dll")
        self.assertEqual(post_link.code_view(shipped, edits, []), shipped)

    def test_code_view_refuses_moved_or_straddling_rows(self):
        edits = _edits(_ROWS)
        with self.assertRaisesRegex(ValueError, "0x210"):
            post_link.code_view(_linked(), edits, [{"rva": 0x1008, "size": 0x20}])
        shipped, _ = post_link.apply(_linked(), edits)
        with self.assertRaisesRegex(ValueError, "straddles"):
            post_link.code_view(shipped, edits, [{"rva": 0x1011, "size": 0x20}])

    def test_first_differences_names_sections(self):
        a = _linked()
        b = bytearray(a)
        b[0x211] ^= 1
        self.assertEqual(post_link.first_differences(a, bytes(b)), [".text+0x11 (1 B)"])
        self.assertEqual(post_link.first_differences(a, a), [])

    @unittest.skipUnless(common.BUILD_EXE.is_file(), "pinned exe not staged")
    def test_pinned_image_round_trip(self):
        retail = common.BUILD_EXE.read_bytes()
        edits = post_link.read_edits()
        view, findings = post_link.link_view(retail, edits)
        self.assertEqual(findings, [])
        shipped, findings = post_link.apply(view, edits)
        self.assertEqual(findings, [])
        self.assertEqual(shipped, retail)


if __name__ == "__main__":
    unittest.main()

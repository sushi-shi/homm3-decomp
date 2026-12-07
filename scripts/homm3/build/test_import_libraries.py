"""import_libraries reads and writes old long-format import libraries."""
import struct
import tempfile
import unittest
from pathlib import Path

from homm3.build import import_libraries
from homm3.build.import_libraries import (long_hint_name, long_members, manifest_text,
                                          read_manifest, verify_library, write_long_library)
from homm3.verify.library_code import archive_members


def _long_member(hint: int, name: str) -> bytes:
    """A one-section COFF object whose `.idata$6` holds hint + name, as LINK 5
    writes a by-name import member."""
    payload = struct.pack("<H", hint) + name.encode() + b"\0"
    payload += b"\0" * (len(payload) & 1)
    header = struct.pack("<HHIIIHH", 0x14C, 1, 0, 20 + 40 + len(payload), 0, 0, 0)
    section = b".idata$6" + struct.pack("<IIIIIIHHI", 0, 0, len(payload), 60, 0, 0, 0, 0,
                                         0xC0300040)
    return header + section + payload + struct.pack("<I", 4)


def _archive(members) -> bytes:
    out = b"!<arch>\n"
    for name, body in members:
        out += f"{name}/".ljust(16).encode() + b" " * 32 + str(len(body)).ljust(10).encode() + b"`\n"
        out += body + (b"\n" if len(body) & 1 else b"")
    return out


class LongFormatTests(unittest.TestCase):
    def test_the_hint_and_name_of_a_long_member(self):
        self.assertEqual(long_hint_name(_long_member(224, "_AIL_set_sample_volume@8")),
                         (224, "_AIL_set_sample_volume@8"))

    def test_a_short_member_is_not_long(self):
        self.assertIsNone(long_hint_name(b"\0\0\xff\xff" + b"\0" * 40))

    def test_verify_accepts_a_long_format_library(self):
        with tempfile.TemporaryDirectory() as tmp:
            lib = Path(tmp) / "mss32.lib"
            lib.write_bytes(_archive([("mss32.dll", _long_member(224, "_AIL_set_sample_volume@8"))]))
            verify_library(lib, "mss32.dll", {"_AIL_set_sample_volume@8": 224})
            with self.assertRaises(ValueError):
                verify_library(lib, "mss32.dll", {"_AIL_set_sample_volume@8": 225})


    def test_the_writer_makes_a_long_library_without_comp_id(self):
        hints = {"_SmackOpen@12": 9, "_SmackClose@4": 2}
        with tempfile.TemporaryDirectory() as tmp:
            lib = write_long_library(Path(tmp) / "smackw32.lib", "smackw32.dll", hints)
            verify_library(lib, "smackw32.dll", hints)
            data = lib.read_bytes()
            members = list(archive_members(lib))
        self.assertEqual([name for name, _body in members], ["smackw32.dll"] * 5)
        self.assertNotIn(b"@comp.id", data)
        # The second linker member lists every public symbol in byte order.
        second = data.index(b"/               ", 9)
        body = data[second + 60:]
        count, = struct.unpack_from("<I", body)
        symbols, = struct.unpack_from("<I", body, 4 + 4 * count)
        names = body[8 + 4 * count + 2 * symbols:].split(b"\0")[:symbols]
        self.assertEqual(names, sorted(names))
        self.assertIn(b"__imp__SmackOpen@12", names)
        self.assertIn(b"__IMPORT_DESCRIPTOR_smackw32", names)
        self.assertIn(b"\x7fsmackw32_NULL_THUNK_DATA", names)

    def test_an_import_member_names_its_descriptor_and_its_name_as_is(self):
        members = long_members("mss32.dll", {"_AIL_startup@0": 77})
        body, publics = members[3]
        self.assertEqual(publics, ["_AIL_startup@0", "__imp__AIL_startup@0"])
        self.assertEqual(long_hint_name(body), (77, "_AIL_startup@0"))
        self.assertIn(b"__IMPORT_DESCRIPTOR_mss32", body)
        self.assertEqual([p for _b, p in members[:3]],
                         [["__IMPORT_DESCRIPTOR_mss32"], ["__NULL_IMPORT_DESCRIPTOR"],
                          ["\x7fmss32_NULL_THUNK_DATA"]])


if __name__ == "__main__":
    unittest.main()


class ManifestTests(unittest.TestCase):
    """config/retail/imports/<dll>.def: exports in name order, hints by position."""

    HINTS = {"_BinkClose@4": 2, "_BinkOpen@8": 5, "_BinkWait@4": 6}

    def _read(self, text: str):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "binkw32.def"
            path.write_text(text)
            return read_manifest(path)

    def test_a_gap_line_moves_the_following_hints(self):
        text = manifest_text("binkw32.dll", self.HINTS, set())
        self.assertIn("; gap 2\n_BinkClose@4\n; gap 2\n_BinkOpen@8\n_BinkWait@4\n", text)
        self.assertEqual(self._read(text), ("binkw32.dll", self.HINTS, set()))

    def test_a_data_export_is_marked(self):
        hints = {"?flags@C@@0KA": 0, "?run@C@@QAEXXZ": 3}
        text = manifest_text("IFC20.dll", hints, {"?flags@C@@0KA"})
        self.assertIn("?flags@C@@0KA DATA\n", text)
        self.assertEqual(self._read(text), ("IFC20.dll", hints, {"?flags@C@@0KA"}))

    def test_exports_out_of_name_order_are_refused(self):
        with self.assertRaisesRegex(ValueError, "export-name order"):
            self._read("LIBRARY a.dll\nEXPORTS\n_b@0\n_a@0\n")
        with self.assertRaisesRegex(ValueError, "expected LIBRARY"):
            self._read("LIBRARY a.dll\nEXPORTS\n_a@0 @3\n")

    def test_a_manifest_may_name_more_than_retail_imports(self):
        retail = ("IFC20.dll", {"?flags@C@@0KA": 0, "?run@C@@QAEXXZ": 3}, {"?flags@C@@0KA"})
        whole = ("IFC20.dll", {"?flags@C@@0KA": 0, "?m@C@@0JA": 1, "?open@C@@QAEXXZ": 2,
                               "?run@C@@QAEXXZ": 3}, {"?flags@C@@0KA", "?m@C@@0JA"})
        self.assertTrue(import_libraries.holds_retail(retail, retail))
        self.assertTrue(import_libraries.holds_retail(whole, retail))
        moved = ("IFC20.dll", {"?flags@C@@0KA": 0, "?run@C@@QAEXXZ": 2}, {"?flags@C@@0KA"})
        self.assertFalse(import_libraries.holds_retail(moved, retail))
        code = ("IFC20.dll", dict(retail[1]), set())
        self.assertFalse(import_libraries.holds_retail(code, retail))
        self.assertFalse(import_libraries.holds_retail(("ifc20.dll",) + retail[1:], retail))

    def test_the_checked_in_manifests_read(self):
        for vendor in import_libraries.VENDOR_DLLS:
            dll, hints, _data = read_manifest(import_libraries.manifest_path(vendor))
            self.assertEqual(dll.lower(), vendor.lower())
            self.assertTrue(hints)

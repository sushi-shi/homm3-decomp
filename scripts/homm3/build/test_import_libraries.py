"""import_libraries reads and writes old long-format import libraries."""
import struct
import tempfile
import unittest
from pathlib import Path

from homm3.build.import_libraries import (long_hint_name, long_members, verify_library,
                                          write_long_library)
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

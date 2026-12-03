"""import_libraries.verify_library reads old long-format members too."""
import struct
import tempfile
import unittest
from pathlib import Path

from homm3.build.import_libraries import long_hint_name, verify_library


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


if __name__ == "__main__":
    unittest.main()

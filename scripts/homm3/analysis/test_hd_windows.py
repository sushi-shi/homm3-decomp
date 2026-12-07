"""HD Windows RTTI: descriptor names and the PE address mapping."""
import struct
import unittest

from homm3.analysis import hd_windows as hw


class DemangleTest(unittest.TestCase):
    def test_nested_and_anonymous(self):
        self.assertEqual(hw.demangle("TResourceReward@TSeersHut"), "TSeersHut::TResourceReward")
        self.assertEqual(hw.demangle("TManaBonusDlg@?A0xf9961b4a"),
                         "{anonymous}::TManaBonusDlg")
        self.assertEqual(hw.demangle("advManager"), "advManager")

    def test_descriptor_pattern(self):
        data = b"\x00.?AVTCell@TLayer@TGameMap@@\x00.?AUSGameSetupOptions@@\x00"
        found = [(m.group(1), m.group(2)) for m in hw._DESCRIPTOR.finditer(data)]
        self.assertEqual(found, [(b"V", b"TCell@TLayer@TGameMap"), (b"U", b"SGameSetupOptions")])


class PeTest(unittest.TestCase):
    def test_section_mapping(self):
        pe = hw.Pe(b"\0" * 0x600, 0x400000, [(".rdata", 0x401000, 0x200, 0x400, 0x200)])
        self.assertEqual(pe.offset(0x401010), 0x410)
        self.assertEqual(pe.va(0x410), 0x401010)
        self.assertIsNone(pe.offset(0x402000))


if __name__ == "__main__":
    unittest.main()

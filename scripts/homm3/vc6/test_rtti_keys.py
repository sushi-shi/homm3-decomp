"""rtti-keys must name each RTTI group's class and find its symbol record."""
import struct
import tempfile
import unittest
from pathlib import Path

from homm3.vc6 import rtti_keys


class RecordNames(unittest.TestCase):
    def test_group_records_name_their_class(self):
        self.assertEqual(rtti_keys.record_class("??_R4TMapIsUnplayable@TCampaignScenarioMap@@6B@"),
                         "TMapIsUnplayable@TCampaignScenarioMap")
        self.assertEqual(rtti_keys.record_class("??_R2?$TBitmap@GK@@8"), "?$TBitmap@GK")
        self.assertEqual(rtti_keys.record_class("??_R4TScenarioPropsSheet@@6BCPropertySheet@@@"),
                         "TScenarioPropsSheet")
        # base class and type descriptors belong to whichever group writes them
        self.assertIsNone(rtti_keys.record_class("??_R1A@?0A@A@CEdit@@8"))
        self.assertIsNone(rtti_keys.record_class("??_R0?AVCEdit@@@8"))

    def test_identifier_is_the_innermost_name_without_arguments(self):
        self.assertEqual(rtti_keys.simple_name("?$TBitmapBase@G"), "TBitmapBase")
        self.assertEqual(rtti_keys.simple_name("TClient@TStartingBonusTypeDlg"), "TClient")

    def test_flushes_split_at_functions(self):
        sections = [(".rdata$r", ["??_R4A@@6B@"]), (".text", ["?f@@YAXXZ"]),
                    (".rdata$r", ["??_R2B@@8"]), (".data", ["??_R0?AVB@@@8"]),
                    (".rdata$r", ["??_R4B@@6B@", "??_R2C@@8"])]
        self.assertEqual(rtti_keys.flushes(sections), [["A"], ["B", "C"]])


class HeapRecords(unittest.TestCase):
    def test_class_record_points_at_the_interned_node(self):
        base = 0x10000000
        words = [0] * 32
        heap = bytearray(struct.pack("<32I", *words))
        heap[0x40:0x46] = b"TFoo\0\0"                      # the identifier
        struct.pack_into("<I", heap, 0x10 + 4, base + 0x40)  # node +4: string
        struct.pack_into("<I", heap, 0x60, 0x1f3004)        # record kind
        struct.pack_into("<I", heap, 0x68, base + 0x10)     # record +8: node
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "dump.bin"
            path.write_bytes(struct.pack("<4I", 0, 0, base, len(heap)) + bytes(heap))
            dump = rtti_keys.HeapDump(path)
            self.assertEqual(dump.class_records("TFoo"), [base + 0x60])
            self.assertEqual(rtti_keys.key(base + 0x60), 0x18)


if __name__ == "__main__":
    unittest.main()

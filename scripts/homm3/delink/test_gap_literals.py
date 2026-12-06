"""Band gaps give referenced content-named constants their own rows."""
import unittest

from homm3.delink.data_manifest import gap_literal_carves

TENTH = bytes.fromhex("9a9999999999b93f")      # __real@8@3ffbccccccccccccd000


class GapLiteralCarveTests(unittest.TestCase):
    def test_referenced_aligned_copy_after_a_table_is_carved(self):
        # spells' 0x34-byte table followed by the 0.1 CastSpell reads.
        lo = 0x2422fc
        payload = bytes(range(0x34)) + TENTH
        carves = gap_literal_carves(
            lo, lo + len(payload), payload,
            [("__real@8@3ffbccccccccccccd000", TENTH, 8)], {0x242330})
        self.assertEqual(carves, [("__real@8@3ffbccccccccccccd000",
                                   0x242330, 8, 8)])

    def test_unreferenced_or_misaligned_bytes_stay_in_the_gap(self):
        lo = 0x1000
        payload = b"\0\0\0\0" + TENTH
        literal = [("__real@8@3ffbccccccccccccd000", TENTH, 8)]
        self.assertEqual(gap_literal_carves(lo, lo + 12, payload, literal,
                                            set()), [])
        # The same bytes at a 4-aligned address are not the 8-aligned COMDAT.
        self.assertEqual(gap_literal_carves(lo, lo + 12, payload, literal,
                                            {0x1004}), [])

    def test_two_referenced_copies_are_ambiguous(self):
        lo = 0x2000
        payload = TENTH + TENTH
        literal = [("__real@8@3ffbccccccccccccd000", TENTH, 8)]
        self.assertEqual(gap_literal_carves(lo, lo + 16, payload, literal,
                                            {0x2000, 0x2008}), [])

    def test_several_constants_come_back_in_address_order(self):
        ten = bytes.fromhex("0000000000002440")
        four = bytes.fromhex("0000000000001040")
        lo = 0x3000
        payload = ten + four
        carves = gap_literal_carves(
            lo, lo + 16, payload,
            [("__real@8@40018000000000000000", four, 8),
             ("__real@8@4002a000000000000000", ten, 8)], {0x3000, 0x3008})
        self.assertEqual([c[1] for c in carves], [0x3000, 0x3008])


if __name__ == "__main__":
    unittest.main()

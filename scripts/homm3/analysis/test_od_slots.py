"""homm3.analysis.od_slots against frames VC6 SP3 produced (CodeView
S_BPREL32 offsets of scratch units compiled 2026-12-09)."""
import unittest

from homm3.analysis import od_slots
from homm3.analysis.od_slots import Scope

NINE = ["first", "p", "r", "l", "replay", "x", "t", "zebra", "alpha"]     # nine ints, declared so


class BucketRule(unittest.TestCase):
    def test_nine_ints_at_od_zi_lowercase(self):
        # cl /Od /Zi and /Od /Z7
        got = od_slots.bucket_frame(Scope([(n, 4) for n in NINE]))
        self.assertEqual(got, {"p": -0x4, "alpha": -0x8, "r": -0xc, "zebra": -0x10, "first": -0x14,
                               "t": -0x18, "x": -0x1c, "l": -0x20, "replay": -0x24})

    def test_numbered_names_wrap_at_bucket_sixteen(self):
        names = [f"q{i}" for i in range(9)]
        self.assertEqual(od_slots.slot_order(names),
                         ["q5", "q6", "q7", "q8", "q0", "q1", "q2", "q3", "q4"])

    def test_member_with_eh_array_and_nested_block(self):
        # int K::meth(int): int first; Pause p; int zebra; char buf[20]; int alpha;
        # { int inner; int deep; }      cl /Od /Zi /GX
        scope = Scope([("first", 4), ("p", 1), ("zebra", 4), ("buf", 20), ("alpha", 4)],
                      [Scope([("inner", 4), ("deep", 4)])])
        got = od_slots.bucket_frame(scope, eh=True)
        self.assertEqual(got, {"p": -0x10, "alpha": -0x14, "buf": -0x28, "zebra": -0x2c,
                               "first": -0x30, "deep": -0x34, "inner": -0x38})


class ZiRule(unittest.TestCase):
    def test_nine_ints_at_od_zi_uppercase(self):
        # cl /Od /ZI: declaration order whatever the names
        got = od_slots.zi_frame(Scope([(n, 4) for n in NINE]))
        self.assertEqual([n for n, _o in sorted(got.items(), key=lambda kv: -kv[1])], NINE)
        self.assertEqual(got["alpha"], -0x24)

    def test_member_with_eh_array_and_nested_block(self):
        # the same K::meth, cl /Od /ZI /GX: this first, the block's locals in place
        scope = Scope([("first", 4), ("p", 1), ("zebra", 4), ("buf", 20), ("alpha", 4)],
                      [Scope([("inner", 4), ("deep", 4)])])
        got = od_slots.zi_frame(scope, eh=True, this=True)
        self.assertEqual(got, {"this": -0x10, "first": -0x14, "p": -0x18, "zebra": -0x1c,
                               "buf": -0x30, "alpha": -0x34, "inner": -0x38, "deep": -0x3c})

    def test_rule_of_tells_the_two_apart(self):
        self.assertEqual(od_slots.rule_of(NINE, NINE), "zi")
        self.assertEqual(od_slots.rule_of(NINE, od_slots.slot_order(NINE)), "bucket")
        self.assertEqual(od_slots.rule_of(["p", "r"], ["p", "r"]), "both")     # buckets 0, 2


if __name__ == "__main__":
    unittest.main()

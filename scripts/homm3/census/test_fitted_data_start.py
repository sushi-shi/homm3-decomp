"""placements.fitted_data_start: a diverged body's fields agree on one start."""
import unittest

from homm3.census.placements import fitted_data_start

# h3maped's hasMatchingDiagonalNeighbour initializes firstDiagonalOffsets
# (TPoint<int>[4][2], 64 bytes) with sixteen stores; retail stores to
# 0x1a3928..0x1a3964, and the compiled body holds +0x10 where retail's first
# paired field reaches +0x4 (0x1a392c), proposing 0x1a391c.
STORES = range(0, 0x40, 4)
RETAIL = {0x1a3928 + a for a in STORES} | {0x1a3984}


class FittedDataStartTests(unittest.TestCase):
    def test_the_start_every_store_lands_on_wins(self):
        self.assertEqual(fitted_data_start(STORES, RETAIL, 0x1a391c), 0x1a3928)

    def test_a_fitting_target_stands(self):
        self.assertEqual(fitted_data_start(STORES, RETAIL, 0x1a3928), 0x1a3928)

    def test_one_field_decides_nothing(self):
        self.assertEqual(fitted_data_start([0x10], RETAIL, 0x1a391c), 0x1a391c)

    def test_a_tie_keeps_the_target(self):
        # two starts fit both addends equally well: no evidence to move
        self.assertEqual(fitted_data_start([0, 8], {0x100, 0x108, 0x110}, 0x104), 0x104)

    def test_no_better_fit_keeps_the_target(self):
        self.assertEqual(fitted_data_start([0, 4], {0x200}, 0x1fc), 0x1fc)


if __name__ == "__main__":
    unittest.main()

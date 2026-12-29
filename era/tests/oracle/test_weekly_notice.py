"""Pin the observed frame and OK button positions in the weekly play check."""
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import play


def sample(points):
    pixels = bytearray([90]) * (200 * 138)
    for x, y, red in points:
        pixels[y // 4 * 200 + x // 4] = red
    return pixels


class WeeklyNotice(unittest.TestCase):
    def test_short_forecast(self):
        # The Advanced Classes ordinary week has a short line, a skull
        # and a check button. Values are from its English 800x600 dialog.
        points = [(276, 260, 0), (524, 340, 0), (296, 144, 0), (504, 456, 0),
                  (284, 300, 165), (400, 416, 230), (396, 420, 247)]
        self.assertTrue(play.weekly_notice(sample(points)))
        for i, point in enumerate(points):
            with self.subTest(missing=point):
                self.assertFalse(play.weekly_notice(sample(points[:i] + points[i + 1:])))

    def test_growth(self):
        # The 320x192 growth dialog can follow the forecast in the same turn.
        self.assertTrue(play.weekly_notice(sample([
            (244, 260, 0), (556, 340, 0), (296, 208, 0), (504, 392, 0),
            (252, 300, 168), (400, 352, 230), (396, 356, 247)])))

    def test_no_dialog(self):
        self.assertFalse(play.weekly_notice(sample([])))

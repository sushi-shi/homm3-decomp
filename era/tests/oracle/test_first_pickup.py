"""Verify the ore and Mithril paths of the launcher's first adventure turn."""
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import play


def first_turn(ore, bars=0, rules="", x=84):
    return {"hero0": f"104,{x},35,0,1335,74", "stock": f"20,10,{ore},10,10,10,20500",
            "scriptState": f"36,{bars},8,1", "rules": rules}


class FirstPickup(unittest.TestCase):
    def test_ore(self):
        play.check_first_pickup(first_turn(25), True)
        play.check_first_pickup(first_turn(29, rules="wog_mithril 7"), True)
        with self.assertRaises(RuntimeError):
            play.check_first_pickup(first_turn(24), True)
        with self.assertRaises(RuntimeError):
            play.check_first_pickup(first_turn(25), False)

    def test_converted_pile(self):
        setting = "wog_options 3638|wog_mithril 7|wog_bank 1|#option 170 1|"
        for ore, bars in [(20, 3), (20, 4), (25, 5)]:
            play.check_first_pickup(first_turn(ore, bars, setting), False)
        for ore, bars in [(20, 2), (25, 6), (19, 3)]:
            with self.assertRaises(RuntimeError):
                play.check_first_pickup(first_turn(ore, bars, setting), False)
        with self.assertRaises(RuntimeError):
            play.check_first_pickup(first_turn(27, 4, setting), True)

    def test_no_conversions(self):
        for rules in ["", "wog_mithril 0", "wog_mithril 5", "wog_options 2"]:
            with self.assertRaises(RuntimeError):
                play.check_first_pickup(first_turn(20, 4, rules), False)

    def test_wrong_square(self):
        with self.assertRaises(RuntimeError):
            play.check_first_pickup(first_turn(25, x=83), True)
        with self.assertRaises(RuntimeError):
            play.check_first_pickup(first_turn(20, 4, "wog_mithril 2", x=83), False)

"""A complete ledger must cover grouped, renamed and independently installed plugins."""
from io import StringIO
import unittest

import stage


def inventory(*labels):
    return StringIO("plugin\twhat\twhere\tstatus\tport\tnote\n"
                    + "".join(f"{label}\tbehavior\t\tsame\tgame\t\n" for label in labels))


class PluginInventory(unittest.TestCase):
    def test_grouped_and_shared_files(self):
        files = ["Mods/Game Enhancement Mod/eraplugins/AfterWog/first.bin",
                 "Mods/Game Enhancement Mod/eraplugins/AfterWog/second.bin",
                 "Mods/WoG/EraPlugins/same.dll", "Mods/WoG/EraPlugins/UI.era",
                 "Mods/WoG/EraPlugins/README.txt"]
        self.assertEqual(stage.check_plugins(files, inventory(
            "GEM/first.bin, second.bin", "same.dll", "WoG/UI.era", "WoG", "WoG/UI.era")), 4)

    def test_other_mod_cannot_cover_a_missing_entry(self):
        files = ["Mods/WoG/EraPlugins/shared.dll", "Mods/Advanced Classes Mod/EraPlugins/shared.dll"]
        with self.assertRaisesRegex(SystemExit, "no inventory row for Mods/Advanced Classes Mod"):
            stage.check_plugins(files, inventory("WoG/shared.dll"))

    def test_no_wildcard_or_stale_group_checked_as_a_match(self):
        files = ["Mods/WoG/EraPlugins/AfterWoG/fix one.bin"]
        with self.assertRaisesRegex(SystemExit, "no release file for .*fix two.bin"):
            stage.check_plugins(files, inventory("AfterWoG/fix one.bin, fix two.bin"))
        with self.assertRaisesRegex(SystemExit, "no inventory row for .*fix one.bin"):
            stage.check_plugins(files, inventory("AfterWoG/fix *.bin"))

    def test_empty_is_not_coverage(self):
        with self.assertRaisesRegex(SystemExit, "no release plugins"):
            stage.check_plugins([], inventory("era.dll"))

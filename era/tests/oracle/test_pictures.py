"""Checks for the picture fixture and comparison without running either game."""
from pathlib import Path
import hashlib
import struct
import tempfile
import unittest
from unittest.mock import patch
import zlib

import oracle
import pictures


class WallpaperTest(unittest.TestCase):
    def test_sizes_and_resource_keys_are_unchanged(self):
        source = b"Menu.pcx\r\nm1.pcx\r\n*\r\nLoad.pcx\nl1.pcx\nl2.pcx\n*\nOther.pcx"
        self.assertEqual(oracle.fixed_wallpapers(source),
                         b"Menu.pcx\r\nMenu.pcx\r\n*\r\nLoad.pcx\r\nLoad.pcx\r\nLoad.pcx\r\n*\r\nOther.pcx")
        self.assertEqual(oracle.fixed_wallpapers(source, last=True),
                         b"Menu.pcx\r\nm1.pcx\r\n*\r\nLoad.pcx\r\nl2.pcx\r\nl2.pcx\r\n*\r\nOther.pcx")

    def test_empty_group(self):
        with self.assertRaises(oracle.Problem):
            oracle.fixed_wallpapers(b"Menu.pcx\n*\n\n*\nOther.pcx")

    def test_matching_but_wrong_wallpapers_are_rejected(self):
        blank = bytearray(pictures.ROW * pictures.HEIGHT)
        changed = bytearray(blank)
        changed[9 * pictures.ROW + 2 * 319] = 1
        expected = hashlib.sha256(bytes(320 * 10 * 2)).hexdigest()
        with patch.dict(pictures.LAST_WALLPAPERS, {"sample": (0, 0, expected)}):
            self.assertIn("verified", pictures.verify_wallpaper(blank, blank, "sample"))
            for a, b in ((blank, changed), (changed, blank), (changed, changed)):
                with self.assertRaises(pictures.InvalidPicture):
                    pictures.verify_wallpaper(a, b, "sample")


class GoldTest(unittest.TestCase):
    # Two distinct ten-pixel figures suffice to exercise both bar positions,
    # the 3-pixel gap, a wrong total and damage to the revealed background.
    figures = {"0": {40 * y + x for x in (0, 4) for y in range(5)},
               "1": {40 * y + x for x in (2, 3) for y in range(5)}}

    def frame(self, left, text, blemish=None):
        screen = memoryview(bytearray(pictures.ROW * pictures.HEIGHT)).cast("H")
        x = 0
        for ch in text:
            for i in self.figures.get(ch, ()):
                screen[(582 + i // 40) * pictures.WIDTH + left + x + i % 40] = 0xf7de
            x += 3 if ch == " " else 6
        if blemish is not None:
            screen[582 * pictures.WIDTH + left + blemish] = 1
        return screen.tobytes()

    def test_only_the_same_amount_over_the_same_bar(self):
        letters = {ch: (6, [(i % 40, i // 40) for i in sorted(shape)]) for ch, shape in self.figures.items()}
        letters[" "] = 3, []
        with patch.object(pictures, "resource_font", return_value=letters), \
                patch.object(pictures, "player_bars", return_value=[[0] * 900]):
            for left, prefix in ((544, "10"), (492, "101")):
                plain = self.frame(left, prefix + "010")
                grouped = self.frame(left, prefix + " 010")
                checked, details = pictures.gold_amount(plain, grouped, grouped=True)
                self.assertIn(prefix + "010 gold", details)
                self.assertIn(prefix + " 010 with retained HD formatting", details)
                self.assertTrue(checked)
                self.assertFalse(pictures.differing(plain, grouped, exact=True, checked=checked)[0])
                for bad in (plain, self.frame(left, prefix + " 011"),
                            self.frame(left, prefix + " 010", 6 * len(prefix)),
                            self.frame(left, prefix + " 010", 49)):
                    with self.assertRaises(pictures.InvalidPicture):
                        pictures.gold_amount(plain, bad, grouped=True)
                self.assertFalse(pictures.gold_amount(plain, plain, grouped=False)[0])
                with self.assertRaises(pictures.InvalidPicture):
                    pictures.gold_amount(plain, grouped, grouped=False)

    def test_stray_mithril_suffix_outside_the_visible_zero(self):
        zero = [(i % 40, i // 40) for i in self.figures["0"]]
        with patch.object(pictures, "resource_font", return_value={"0": (6, zero)}), \
                patch.object(pictures, "player_bars", return_value=[[0] * (31 * 18)]), \
                patch.object(pictures, "released_data", return_value=b""), \
                patch.object(pictures, "mithril_icon", return_value={}):
            plain = self.frame(577, "")
            self.assertEqual(len(pictures.overview_mithril(plain, self.frame(577, "0"))), len(zero))
            with self.assertRaises(pictures.InvalidPicture):
                pictures.overview_mithril(plain, self.frame(577, "0", 49))

    def test_explicit_million_requires_the_suffix_and_every_exposed_pixel(self):
        figures = {**self.figures, "M": {0, 6, 43}}
        letters = {ch: (8 if ch == "M" else 6, [(i % 40, i // 40) for i in shape])
                   for ch, shape in figures.items()}
        with patch.object(self, "figures", figures), patch.object(pictures, "resource_font", return_value=letters), \
                patch.object(pictures, "player_bars", return_value=[[0] * 900]):
            for left, small in ((544, False), (492, True)):
                plain, short = self.frame(left, "1000000"), self.frame(left, "1M")
                checked, details = pictures.check_balance(plain, short, small, "1000000", "1M")
                self.assertIn("HD formatting", details)
                self.assertFalse(pictures.differing(plain, short, exact=True, checked=checked)[0])
                for bad in (plain, self.frame(left, "1"), self.frame(left, "1M", 49)):
                    with self.assertRaises(pictures.InvalidPicture):
                        pictures.check_balance(plain, bad, small, "1000000", "1M")


class GuildBarTest(unittest.TestCase):
    def test_only_the_originals_overread_is_undefined(self):
        a = bytearray(800 * 600 * 2)
        b = bytearray(len(a))
        original, port = (memoryview(screen).cast("H") for screen in (a, b))
        # At y=565 the first four pixels past default.pcx would be
        # x=741..744. Put one stroke over the last.
        first = 565 * 800 + 741
        original[first] = 123
        original[first + 3] = port[first + 3] = 0xf7de
        digest = hashlib.sha256(bytes(740 * 22 * 2)).hexdigest()
        with patch.object(pictures, "guild_art", return_value=({9 * 740 + 739}, [0] * 1024)), \
                patch.object(pictures, "GUILD_BACKGROUND", digest):
            checked, undefined = pictures.guild_resources(a, b)
            self.assertEqual(len(undefined), 2548 - 1)
            self.assertEqual(min(undefined), first)
            self.assertIn(first + 3, checked)
            self.assertFalse(checked & undefined)
            self.assertEqual(len(checked | undefined), 740 * 22)
            for screen, pixel in ((original, first - 1), (port, first), (original, first + 3), (port, first + 3)):
                screen[pixel] ^= 1
                with self.assertRaises(pictures.InvalidPicture):
                    pictures.guild_resources(a, b)
                screen[pixel] ^= 1


class MithrilTest(unittest.TestCase):
    def test_literal_and_repeated_runs(self):
        data = bytearray(817)
        struct.pack_into("<4I", data, 0, 71, 23, 15, 1)
        struct.pack_into("<I", data, 788, 1)
        struct.pack_into("<I", data, 813, 817)
        data[40:43] = bytes([255, 0, 0])
        data.extend(struct.pack("<8I", 68, 1, 23, 15, 23, 15, 0, 0))
        data.extend(struct.pack("<15I", *([60] * 15)))
        data.extend([255, 1, 0, 8, 8, 1, 0, 18])
        self.assertEqual(pictures.mithril_icon(data), {(x, y): 0xf800 for x in (1, 2, 3) for y in range(15)})
        with self.assertRaises(pictures.InvalidPicture):
            pictures.mithril_icon(data[:-1])
        data[-1] += 1
        with self.assertRaises(pictures.InvalidPicture):
            pictures.mithril_icon(data)


class DialogPicturesTest(unittest.TestCase):
    def test_promotion_state_only_for_advanced_classes(self):
        ordinary = oracle.kept_variables({"wog"})
        self.assertFalse(any(row.startswith("0 ") for row in ordinary.splitlines()))
        advanced = oracle.kept_variables({"wog", "advanced_classes"})
        self.assertTrue(advanced.startswith(ordinary))
        rows = advanced[len(ordinary):].splitlines()
        self.assertEqual(len(rows), 156 * 8)
        self.assertEqual(rows[8:16], ["0 8 acm_chosenClass_1", "0 9 acm_dontAskToChooseClassTillLevel_1",
                                      "0 10 Master_Warrior_Hero1", "0 11 Master_Mage_Hero1",
                                      "0 12 Master_Adventurer_Hero1", "0 13 Grandmaster_Warrior_Hero1",
                                      "0 14 Grandmaster_Mage_Hero1", "0 15 Grandmaster_Adventurer_Hero1"])
        self.assertEqual(rows[-1], "0 1247 Grandmaster_Adventurer_Hero155")

    def test_return_from_a_nested_window_and_a_dialog(self):
        for parent, child in (("799d8440", "799d82b4"), ("LanguageList", "ExportWindow")):
            log = f"""say\t\twindow\t{parent}\ttext Language
picture\t1\twindow {parent}
say\t\twindow\t{child}\ttext Export
picture\t2\twindow {child}
picture\t3\twindow {parent}
say\t\tdialog\t1\tSelect language\t\t7802
picture\t4\tdialog
picture\t5\twindow {parent}"""
            frames = oracle.read_records(log)[0].pictures
            self.assertEqual([(t.what, t.text) for t in frames],
                             [("window of a mod", "Language"), ("window of a mod", "Export"),
                              ("window of a mod", "Language"), ("dialog", "Select language"),
                              ("window of a mod", "Language")])

    def test_list_presented_as_a_plugin_window(self):
        log = "say\t\tchecks\t2\tSelect rules\tA\tB\npicture\t1\twindow RowsWindow"
        self.assertEqual(oracle.read_records(log)[0].pictures, [pictures.Taken(1, "dialog", "Select rules")])


class VersionTest(unittest.TestCase):
    def test_bearings_ink_and_shadow(self):
        font = bytearray(4128 + 30)
        struct.pack_into("<iIi", font, 32 + 12 * ord("x"), 1, 2, 1)
        font[4128:4132] = bytes([255, 0, 0, 1])
        first = 581 * pictures.WIDTH + 21
        self.assertEqual(pictures.version_letters(font, [(20, 8, "xx", 123)]),
                         {first: 123, first + pictures.WIDTH + 1: 0,
                          first + 4: 123, first + pictures.WIDTH + 5: 0})

    @patch.object(pictures, "menu_font", return_value=b"")
    def test_verify_both_sides_of_each_changed_letter(self, _):
        at = 585 * pictures.WIDTH + 40

        def image(x=0, y=0, extra=0):
            data = bytearray(pictures.ROW * pictures.HEIGHT)
            struct.pack_into("<HHH", data, at * 2, x, y, extra)
            return data

        def verify(a, b, *, behind=None, required=True):
            with patch.object(pictures, "version_letters", side_effect=[{at: 12}, {at + 1: 24}]):
                return pictures.menu_versions(a, b, [image(), behind or image()], required=required)

        self.assertEqual(verify(image(12), image(0, 24)), {at, at + 1})
        with self.assertRaises(pictures.InvalidPicture):
            verify(image(13), image(0, 24))
        with self.assertRaises(pictures.InvalidPicture):
            verify(image(12), image(1, 24), behind=image(1))
        with self.assertRaises(pictures.InvalidPicture):
            verify(image(12), image(0, 24, 1), required=False)
        with self.assertRaises(pictures.InvalidPicture):
            verify(image(12), image(12), required=False)
        self.assertEqual(verify(image(7), image(7), required=False), set())


class CoverageTest(unittest.TestCase):
    def test_truncated_and_doubled_packed_release_resources(self):
        archive = self.sides[0].folder / "test.lod"
        data = b"resource"
        stream = zlib.compress(data)
        for packed in (stream, stream[:-1], stream + stream):
            header = struct.pack("<4sII80x16sIIII", b"LOD\0", 0, 1, b"smalfont.fnt", 124, len(data), 0, len(packed))
            archive.write_bytes(header + packed)
            if packed == stream:
                self.assertEqual(pictures.released_data(archive, b"smalfont.fnt"), data)
            else:
                with self.assertRaises(pictures.InvalidPicture):
                    pictures.released_data(archive, b"smalfont.fnt")

    def test_wog_options_before_and_after_the_menus(self):
        records = ("beforemenu\t0\t0\nbeforemenu\t5\t3\nbeforemenu\t144\t0\nmenu\t49\n"
                   "menuoption\t144\t2\ndefault\t144\t2\noption\t5\t2\n")
        section, = oracle.read_records(records)
        self.assertEqual(section.before_menu, {0: 0, 5: 3, 144: 0})
        self.assertEqual(section.menu_options, {144: 2})
        self.assertEqual(section.defaults, {144: 2})
        self.assertEqual(section.options, {5: 2})

    def test_map_options_require_the_effective_choice_after_startup(self):
        original = {5: 2, 724: 1, 733: 1}
        port = dict.fromkeys(range(1000), 0)
        port.update(original)
        self.assertEqual(oracle.compare_map_options(original, port), [])
        port[105] = port[881] = 1
        self.assertEqual(oracle.compare_map_options(original, port),
                         ["option 105 on the running map: original 0, port 1",
                          "option 881 on the running map: original 0, port 1"])
        self.assertTrue(oracle.compare_map_options(original, original))

    def test_setup_folders_are_the_same_but_writable_separately(self):
        scenario = oracle.Scenario(Path("wog-options-files.txt"))
        for side in self.sides:
            fixture = oracle.menu_fixture(scenario, side)
            files = oracle.menu_files(side.folder, fixture)
            self.assertEqual(files["WoG.ini"].read_text().splitlines(),
                             ["[WoGification]", "Options_File_Path=Z:\\work\\game\\Setups\\"])
            folder = files["Setups"]
            self.assertTrue((folder / "More").is_dir())
            setup = folder / "WoGSetupEx.dat"
            choices = struct.unpack("<1000i", setup.read_bytes())
            self.assertEqual(sum(bool(x) for x in choices), 88)
            self.assertEqual((choices[1:6], choices[101], choices[144], choices[229]), ((0, 0, 0, 0, 3), 0, 2, 0))
            self.assertEqual("options.dat" in files, side.start == "start")
            if "options.dat" in files:
                self.assertEqual(files["options.dat"].read_bytes(), setup.read_bytes())
            setup.write_bytes(b"saved")
        self.assertEqual(oracle.menu_fixture(self.scenario, self.sides[0]), {})

    def test_setup_checks_all_1000_slots_and_the_selected_options(self):
        scenario = oracle.Scenario(Path("wog-options-transfer.txt"))
        raw = bytearray(4000)
        paths = []
        for side in self.sides:
            files = oracle.menu_files(side.folder, oracle.menu_fixture(scenario, side))
            paths.append(files["Setups"] / "WoGSetupEx.dat")
        self.assertTrue(oracle.compare_setups(*self.sides))
        for path in paths:
            path.write_bytes(raw)
        self.assertTrue(oracle.compare_setups(*self.sides))
        raw[4*131] = raw[4*144] = 1
        for path in paths:
            path.write_bytes(raw)
        self.assertEqual(oracle.compare_setups(*self.sides), [])
        raw[4*999] = 17
        paths[1].write_bytes(raw)
        self.assertEqual(oracle.compare_setups(*self.sides), ["setup 999: original 0, port 17"])
        paths[1].write_bytes(raw[:-1])
        self.assertTrue(oracle.compare_setups(*self.sides))

    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        work = patch.object(oracle, "WORK", Path(directory.name))
        work.start()
        self.addCleanup(work.stop)
        self.scenario = oracle.Scenario(Path("screens-released.txt"), pictures="windows")
        self.sides = oracle.sides_of(self.scenario)
        for side in self.sides:
            side.folder.mkdir(parents=True)

    def compare(self, case, taken=()):
        records = [oracle.Section("begin", pictures=list(taken))]
        return list(oracle.compare_pictures(self.scenario, case, records, records, self.sides))

    def test_missing_both(self):
        self.assertEqual([row[0] for row in self.compare(oracle.Case(oracle.START))],
                         ["- window TMainMenu", "- window TGameTypeWindow", "- window TSingleSelectionWindow"])
        self.assertEqual(self.compare(oracle.Case("a town"))[0][1], "missing")

    def test_missing_directly_requested_windows(self):
        case = oracle.Case("controls", event=["heroscreen 0", "townscreen 2", "meet 0 1", "battle 0 10",
                                              "button 3 +right", "button 3", "heroscreen 1",
                                              "button 5 +right", "button 5"])
        self.assertEqual([row[0] for row in self.compare(case)],
                         ["- window THeroScreenWindow", "- window THeroScreenWindow", "- window TTownScreenWindow",
                          "- window TSwapWindow", "- battle", "- window TOverviewWindow", "- window of a mod"])

    def test_battle_log_needs_the_window_with_either_input(self):
        self.scenario = oracle.read_scenario(oracle.HERE / "pictures/battle-log.txt")
        self.assertEqual(len(self.scenario.cases), 2)
        for case in self.scenario.cases:
            self.assertEqual([row[0] for row in self.compare(case)], ["- window of a mod", "- battle"])

    def test_presets_require_their_own_guild_in_every_town(self):
        case = oracle.Case("Castle with all buildings", event=["townscreen 2 3"])
        frame = bytes(range(256)) * (pictures.ROW * pictures.HEIGHT // 256)
        packed = zlib.compress(frame)
        town = pictures.Taken(1, "window TTownScreenWindow")
        ordinary = [town, pictures.Taken(2, "window TMageGuildWindow")]
        research = [town, pictures.Taken(2, "dialog", "{Introducing the spell research mechanic. }"),
                    pictures.Taken(3, "window of a mod", "20 000")]
        for side in self.sides:
            for shot in research:
                pictures.path_of(side.folder, oracle.slug(case.name), shot).write_bytes(packed)
        for preset in ("released", "era", "classes", "wog"):
            self.scenario = oracle.read_scenario(oracle.HERE / f"pictures/screens-{preset}.txt")
            active = preset in ("released", "era")
            self.assertEqual("gem_spell_research" in self.scenario.modules, active)
            self.assertEqual(sum(c.name.endswith(" with all buildings") for c in self.scenario.cases), 9)
            label = "spell research" if active else "mage guild"
            self.assertEqual([row[0] for row in self.compare(case)],
                             ["- window TTownScreenWindow", "- original " + label, "- port " + label])
            with patch.object(pictures, "guild_resources", return_value=(set(), set())) as verify:
                rows = self.compare(case, research if active else ordinary)
                self.assertEqual([row[1] for row in rows], ["equal"] * (3 if active else 2))
                self.assertEqual(verify.call_count, 2 if active else 0)
                rows = self.compare(case, ordinary if active else research)
                self.assertEqual([row[1] for row in rows[:2]], ["invalid", "invalid"])
                self.assertEqual(verify.call_count, 2 if active else 0)

    def test_university_requires_a_visit_to_tuition_and_back(self):
        self.scenario = oracle.read_scenario(oracle.HERE / "pictures/university-classes.txt")
        case = self.scenario.cases[-1]
        shots = [pictures.Taken(i, "window type_university_window") for i in range(1, 4)]
        frame = bytearray(range(256)) * (pictures.ROW * pictures.HEIGHT // 256)
        open_lesson = zlib.compress(frame[::-1])
        selection = zlib.compress(frame)
        for side in self.sides:
            for shot in shots:
                pictures.path_of(side.folder, oracle.slug(case.name), shot).write_bytes(selection)
        self.assertEqual([r[0] for r in self.compare(case, shots) if r[1] == "invalid"],
                         ["- original tuition", "- port tuition"])
        for side in self.sides:
            pictures.path_of(side.folder, oracle.slug(case.name), shots[1]).write_bytes(open_lesson)
        self.assertEqual([r[1] for r in self.compare(case, shots)], ["equal"] * 3)
        for side in self.sides:
            pictures.path_of(side.folder, oracle.slug(case.name), shots[2]).write_bytes(open_lesson)
        self.assertEqual(sum(r[1] == "invalid" for r in self.compare(case, shots)), 2)

    def test_town_help_cannot_skip_the_demolition_refusals(self):
        self.scenario = oracle.read_scenario(oracle.HERE / "pictures/screens-wog.txt")
        case = next(c for c in self.scenario.cases if c.name == "help in a town")
        self.assertEqual([row[0] for row in self.compare(case)],
                         ["- window TTownScreenWindow", "- original town help", "- port town help"])
        refusal = "Only a visiting Hero in the Castle can do it."
        fort = "{Fort} The Fort provides your town with defensive walls."
        shots = [pictures.Taken(1, "window TTownScreenWindow")]
        shots += [pictures.Taken(i, "dialog", text) for i, text in
                  enumerate((refusal, fort, refusal, refusal, refusal, fort), 2)]
        frame = bytearray(range(256)) * (pictures.ROW * pictures.HEIGHT // 256)
        packed = zlib.compress(frame)
        for side in self.sides:
            for shot in shots:
                pictures.path_of(side.folder, oracle.slug(case.name), shot).write_bytes(packed)
        frame[275 * pictures.ROW + 117 * 2] ^= 1
        pictures.path_of(self.sides[1].folder, oracle.slug(case.name), shots[-1]).write_bytes(zlib.compress(frame))
        rows = self.compare(case, shots)
        self.assertEqual([row[1] for row in rows], ["equal"] * 6 + ["differs"])
        self.assertIn("117,275 1x1", rows[-1][2])

    def test_resource_bars_require_both_displays_for_each_sum(self):
        self.scenario = oracle.read_scenario(oracle.HERE / "pictures/resource-bars.txt")
        self.assertEqual(len(self.scenario.cases), 6)
        for case in self.scenario.cases:
            self.assertEqual(case.event, ["picture resources", "button 3"])
            self.assertEqual([row[0] for row in self.compare(case)],
                             ["- map resources", "- window TOverviewWindow"])
        case.setup = ["erm OW:R0/6/123"]
        with self.assertRaises(oracle.Problem):
            self.compare(case)
        del self.scenario.modules["gem_fixes"]
        with self.assertRaisesRegex(oracle.Problem, "gem_fixes"):
            self.compare(self.scenario.cases[0])

    def test_menu_clicks_precede_the_map(self):
        events = [oracle.command(line) for line in ("inown key:4 key:3", "inwindow", "inwindow key:2 key:3")]
        self.assertIn("selection 51", oracle.settings_of(self.scenario, self.sides[0]))
        self.scenario.cases = [oracle.Case(oracle.START, event=events)]
        for side in self.sides:
            self.assertIn("selection 50", oracle.settings_of(self.scenario, side))
            self.assertEqual(oracle.settings_of(self.scenario, side)[-3:],
                             ["menu inown key5 key4", "menu inwindow", "menu inwindow key3 key4"])
        self.scenario.pictures = ""
        with self.assertRaises(oracle.Problem):
            oracle.settings_of(self.scenario, self.sides[0])

    def test_loading_picture_is_separate_from_menu_clicks(self):
        self.scenario = oracle.read_scenario(oracle.HERE / "pictures/loading.txt")
        self.assertEqual(oracle.plugin_of(self.scenario), "pictures-lastwallpaper")
        for side in self.sides:
            settings = oracle.settings_of(self.scenario, side)
            self.assertIn("selection 51", settings)
            self.assertEqual(settings[-1], "loading 1")
            self.assertEqual("wallpaper last" in settings, side.start == "start")
        case, = self.scenario.cases
        self.assertIn("- map loading", [row[0] for row in self.compare(case)])
        case.event.insert(0, "inown")
        self.assertEqual(oracle.settings_of(self.scenario, self.sides[0])[-3:],
                         ["selection 50", "loading 1", "menu inown"])
        case.event.reverse()
        with self.assertRaises(oracle.Problem):
            oracle.settings_of(self.scenario, self.sides[0])

    def test_multiplayer_wallpaper_uses_the_same_menu_clicks(self):
        folder = oracle.HERE.parent / "hotseat"
        with patch.object(oracle, "HOTSEAT_PLUGIN", folder / "original.c"):
            plain = oracle.read_scenario(folder / "cases/player-menu.txt")
            wallpaper = oracle.read_scenario(folder / "cases/player-wallpaper.txt")
        self.assertTrue(wallpaper.player_menu)
        self.assertTrue(wallpaper.last_wallpaper)
        self.assertFalse(plain.last_wallpaper)
        self.assertEqual(oracle.plugin_of(plain), "pictures-playermenu")
        self.assertEqual(oracle.plugin_of(wallpaper), "pictures-playermenu-lastwallpaper")
        self.assertIn("Random wallpaper", wallpaper.mods)
        self.assertEqual(wallpaper.cases, plain.cases)

    def test_timed_menu(self):
        timed = oracle.read_scenario(oracle.HERE / "pictures/generation-settings.txt")
        self.assertEqual(oracle.plugin_of(timed), "pictures-menuclock")
        for side in self.sides:
            self.assertTrue(any(line.startswith("menu inwindow 2600+wait ")
                                for line in oracle.settings_of(timed, side)))
        ordinary = oracle.read_scenario(oracle.HERE / "pictures/map-sizes.txt")
        self.assertEqual(oracle.plugin_of(ordinary), "pictures")
        for click in ("inown wait:20", "inwindow wait:0", "inwindow wait:-1",
                      "inwindow wait:20+ctrl", "inwindow 10+wait"):
            with self.subTest(click=click), self.assertRaises(oracle.Problem):
                oracle.command(click)

    def test_campaign_choosers(self):
        self.scenario = oracle.read_scenario(oracle.HERE / "pictures/campaigns-released.txt")
        self.assertEqual(self.scenario.cases[0].event,
                         ["inown", "inown key46", "inown key46", f"inown {492 + (554 << 16)}+at",
                          "inown", "inown key1"])
        self.assertEqual([row[0] for row in self.compare(self.scenario.cases[0])][-3:],
                         ["- window t_campaign_type_window", "- window t_custom_campaign_window",
                          "- window TCampaignBrief"])

    def test_campaign_map_uses_the_briefing(self):
        for number, player in enumerate((5, 0, 1, 3, 7, 2, 4, 6), 1):
            # The first chapter is highlighted on entry. The remaining
            # seven titles have 25-pixel rows in t_custom_campaign_window.
            row = f"{200 + ((134 + 25 * (number - 1)) << 16)}+at " if number > 1 else ""
            for suffix, x in (("", 539), ("-second", 607)):
                with self.subTest(chapter=number, bonus=x):
                    path = oracle.HERE / f"pictures/campaign-hc{number}{suffix}.txt"
                    self.scenario = oracle.read_scenario(path)
                    self.assertEqual(self.scenario.loose_map(), {})
                    self.assertEqual(oracle.plugin_of(self.scenario), "pictures-chronicles")
                    for side in self.sides:
                        settings = oracle.settings_of(self.scenario, side)
                        self.assertIn(f"scenario HC{number}", settings)
                        self.assertIn(f"human {player}", settings)
                        self.assertEqual("chapterbonus 1" in settings, x == 607 and side.start == "start")
                        self.assertEqual(settings[-2], f"menu inown {row}{492 + (554 << 16)}+at")
                        self.assertEqual(settings[-1], f"menu inown {x + (484 << 16)}+at {544 + (555 << 16)}+at")
                    self.assertEqual([row[0] for row in self.compare(self.scenario.cases[0])],
                                     ["- window TMainMenu", "- window TGameTypeWindow",
                                      "- window t_campaign_type_window", "- window t_custom_campaign_window",
                                      "- window TCampaignBrief"])

    def test_campaign_load_requires_tarnum(self):
        for number, hero in enumerate((102, 6, 147, 148, 102, 102, 112, 151), 1):
            for suffix in ("", "-second"):
                with self.subTest(chapter=number, suffix=suffix):
                    path = oracle.HERE / f"pictures/campaign-hc{number}{suffix}.txt"
                    self.scenario = oracle.read_scenario(path)
                    self.assertEqual(self.scenario.cases[1].event, [f"heroscreen {hero}"])
                    self.assertEqual([row[0] for row in self.compare(self.scenario.cases[1])],
                                     ["- window THeroScreenWindow"])

    def test_recheck_chapter_inputs_after_play(self):
        story = oracle.read_scenario(oracle.HERE / "pictures/campaign-hc3.txt")
        chapter = oracle.WORK / "HC3.h3c"
        chapter.write_bytes(b"first chapter")
        chapters = {"Maps/HC3.h3c": chapter}
        facts = oracle.campaign_hashes(story, chapters)
        self.assertEqual(facts, oracle.campaign_hashes(story, chapters))
        self.assertEqual(list(chapters), ["Maps/HC3.h3c"])
        self.assertEqual([name for name, _ in facts], ["Maps/HC3.h3c", "chronicle_data.h"])
        with patch.object(oracle, "CHAPTER_DATA", chapter):
            self.assertNotEqual(facts, oracle.campaign_hashes(story, chapters))
        chapter.write_bytes(b"changed")
        self.assertNotEqual(facts, oracle.campaign_hashes(story, chapters))

    def test_bad_chapter_or_owner(self):
        case = oracle.WORK / "invalid.txt"
        for name, player in (("HC0", 0), ("HC9", 0), ("HC10", 5), ("HC2", 5), ("HC8", 0)):
            case.write_text(f"map {name}\nhuman {player}\nreleased\npictures windows\ncampaigns\ncase map start\n")
            with self.subTest(name=name, player=player), self.assertRaises(oracle.Problem):
                oracle.read_scenario(case)

        case.write_text("map towns\nreleased\npictures windows\ncampaigns second\ncase map start\n")
        with self.assertRaisesRegex(oracle.Problem, "campaigns second"):
            oracle.read_scenario(case)

    def test_chapter_recording_keys(self):
        # Hold the driver bytes and all other settings constant to isolate
        # the chosen chapter and the driver table in the start key.
        scenario = oracle.Scenario(Path("recording.txt"), campaigns=True)
        side = self.sides[0]
        plugin = oracle.WORK / "observer.era"
        plugin.touch()
        table = oracle.WORK / "chronicle_data.h"
        table.write_bytes(oracle.CHAPTER_DATA.read_bytes())

        def key(name):
            scenario.map = name
            with patch.object(side, "fresh", return_value=True) as fresh:
                oracle.play_original(scenario, [], side, look=True, plugin=plugin)
                return fresh.call_args.args[1]

        with patch.object(oracle.sandbox, "game_id", return_value="release"), \
                patch.object(oracle, "campaign_files", return_value={}), \
                patch.object(oracle, "CHAPTER_DATA", table), \
                patch.object(scenario, "loose_map", return_value={}):
            before = key("towns")
            chapters = {key(f"HC{i}") for i in range(1, 9)}
            self.assertEqual(len(chapters), 8)
            table.write_bytes(b"changed")
            self.assertNotIn(key("HC1"), chapters)
            self.assertEqual(key("towns"), before)

    def test_missing_campaigns_are_read_only_overlays(self):
        self.scenario.campaigns = True
        root = oracle.WORK
        cache, resources = root / "cache", root / "resources"
        names = [f"Mods/WoG/Maps/HC{i}.h3c" for i in range(1, 9)]
        blobs = [(name, oracle.stage.blob_id(name.encode())) for name in names]
        for name in names:
            path = (cache / "game" if name == names[0] else resources) / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(name.encode())
        with (patch.object(oracle.sandbox, "CACHE", cache), patch.object(oracle, "WORK", root / "output"),
              patch.object(oracle.stage, "inventory", return_value=blobs),
              patch.dict(oracle.os.environ, ERA_ORACLE_CAMPAIGNS=str(resources), ERA_2306="reference")):
            self.assertEqual(oracle.campaign_files(self.scenario), {name: resources / name for name in names[1:]})
            with patch.object(oracle, "WORK", resources), self.assertRaisesRegex(oracle.Problem, "outside"):
                oracle.campaign_files(self.scenario)
            path.write_bytes(b"changed")
            with self.assertRaisesRegex(oracle.Problem, "differs from"):
                oracle.campaign_files(self.scenario)
            path.unlink()
            with self.assertRaisesRegex(oracle.Problem, "missing"):
                oracle.campaign_files(self.scenario)

    def test_explicit_density_uses_the_originals_saved_choice(self):
        for density in ("", "0", "2"):
            self.scenario.modules["wog_garrisons"] = density
            for side in self.sides:
                settings = oracle.settings_of(self.scenario, side)
                self.assertEqual([s for s in settings if s.startswith("garrisons ")],
                                 ["garrisons 2"] if density == "2" and side.start == "base" else [])
        self.scenario.pictures = ""
        self.assertNotIn("garrisons 2", oracle.settings_of(self.scenario, self.sides[0]))

    def test_positions_in_a_window(self):
        self.assertEqual(oracle.command("inwindow 50,45+hover 0,0 key:3 799,599+right"),
                         f"inwindow {50 + (45 << 16)}+at+hover 0+at key4 {799 + (599 << 16)}+at+right")
        self.assertEqual(oracle.command("inown 475,198 key:6 key:6 key:2"),
                         f"inown {475 + (198 << 16)}+at key7 key7 key3")
        self.assertEqual(oracle.command("inwindow 250,202 key:Esc"),
                         f"inwindow {250 + (202 << 16)}+at key1")
        for position in ("-1,15", "1,600", "800,0", "1,", "10,25,30"):
            with self.subTest(position=position), self.assertRaises(oracle.Problem):
                oracle.command("inown " + position)

    def test_optional_windows(self):
        self.scenario.apart = True        # --pictures on a non-visual case
        self.assertEqual(self.compare(oracle.Case("a day")), [])
        self.assertEqual(self.compare(oracle.Case("map", event=["picture home"]))[0][:2],
                         ("- map home", "missing"))

    def test_duplicates_and_shared_frame_number_gaps(self):
        for ids in ((0,), (2,), (1, 1), (1, 3), (1, 3, 2)):
            shots = [pictures.Taken(i, "window TCastleWindow") for i in ids]
            row, = self.compare(oracle.Case("a town"), shots)
            self.assertEqual(row[:2], ("- frame order", "invalid"))
            self.assertIn("expected", row[2])

    def test_checked_neighbours_cannot_stand_in_for_a_missing_line(self):
        screens = [memoryview(bytearray(pictures.ROW * pictures.HEIGHT)).cast("H") for _ in range(2)]
        checked = set()
        for y in range(pictures.FEW):
            i = y * pictures.WIDTH + 30
            screens[0][i], screens[1][i] = 0xf800, 0x07e0
            screens[0][i + 1], screens[1][i + 1] = 0x07e0, 0xf800
            checked.add(i + 1)
        a, b = [screen.tobytes() for screen in screens]
        self.assertFalse(pictures.differing(a, b)[0])
        self.assertEqual(pictures.differing(a, b, checked=checked)[:3],
                         ([(30, 0, 1, pictures.FEW)], pictures.FEW, pictures.FEW))

    def test_identical_dialogs_in_the_wrong_order(self):
        day = oracle.Case("day")
        left = [pictures.Taken(1, "dialog", "first"), pictures.Taken(2, "dialog", "second")]
        right = [pictures.Taken(1, "dialog", "second"), pictures.Taken(2, "dialog", "first")]
        tile = bytes(range(256))
        frame = tile * (pictures.ROW * pictures.HEIGHT // len(tile))
        for side, sequence in zip(self.sides, (left, right)):
            for dialog in sequence:
                pixels = frame if dialog.text == "first" else frame[::-1]
                pictures.path_of(side.folder, day.name, dialog).write_bytes(zlib.compress(pixels))
        sections = [[oracle.Section("begin", pictures=items)] for items in (left, right)]
        rows = list(oracle.compare_pictures(self.scenario, day, *sections, self.sides))
        self.assertEqual([row[1] for row in rows], ["equal", "differs"])
        self.assertIn("out of order", rows[-1][2])

    def test_repeated_promotion_on_one_side_fails(self):
        frame = pictures.Taken(1, "window of a mod", "Merciless warriors")
        seen = [oracle.Section("begin", pictures=[frame])]
        case = oracle.Case("a hero with much")
        scenario = oracle.Scenario(Path("screens-classes.txt"), pictures="windows")
        data = bytes(range(256)) * (pictures.ROW * pictures.HEIGHT // 256)
        for side in self.sides:
            (side.folder / "a-hero-with-much.001.pic").write_bytes(zlib.compress(data))
        for left, right, verdict in ((seen, [], "only in the original"), ([], seen, "only in the port")):
            rows = list(oracle.compare_pictures(scenario, case, left, right, self.sides))
            self.assertEqual([row[1] for row in rows], [verdict])

    def test_exact_pictures_reuses_stored_shots_and_rejects_one_shade(self):
        day = oracle.Case("day")
        shot = pictures.Taken(1, "window TCastleWindow")
        seen = [oracle.Section("begin", pictures=[shot])]
        frame = bytearray(range(256)) * (pictures.ROW * pictures.HEIGHT // 256)
        for side in self.sides:
            pictures.path_of(side.folder, day.name, shot).write_bytes(zlib.compress(frame))
            frame[2 * (90 * 800 + 40)] ^= 1
        args = (self.scenario, day, seen, seen, self.sides)
        normal, = oracle.compare_pictures(*args)
        self.assertEqual(normal[1], "alike")
        exact, = oracle.compare_pictures(*args, exact=True)
        self.assertEqual(exact[1], "differs")
        self.assertIn("40,90 1x1", exact[2])

    def test_mixed_differences_report_both_counts(self):
        day = oracle.Case("day")
        shot = pictures.Taken(1, "window TCastleWindow")
        frame = bytearray(range(256)) * (pictures.ROW * pictures.HEIGHT // 256)
        first, second = [pictures.path_of(side.folder, day.name, shot) for side in self.sides]
        first.write_bytes(zlib.compress(frame))
        frame[:2 * pictures.FEW] = b"\xff\xff" * pictures.FEW
        frame[90 * pictures.ROW + 40 * 2] ^= 1
        second.write_bytes(zlib.compress(frame))
        row, = self.compare(day, [shot])
        self.assertEqual(row[1], "differs")
        self.assertIn(f"{pictures.FEW} pixels at 0,0 {pictures.FEW}x1", row[2])
        self.assertIn(f"({pictures.FEW + 1} before tolerances)", row[2])

    def test_only_the_two_observed_original_guide_endings(self):
        self.scenario = oracle.Scenario(Path("help-creatures.txt"), pictures="windows")
        case = oracle.Case("a creature in the library")
        shot = pictures.GUIDE_OPEN
        full = bytearray(range(256)) * (pictures.ROW * pictures.HEIGHT // 256)
        clipped = full.copy()
        for i in range(97):
            clipped[(248 + i // 13) * pictures.ROW + (763 + i % 13) * 2 + 1] ^= 0x80

        def signature(frame):
            rows = (y * pictures.ROW for y in range(248, 288))
            crop = b"".join(frame[row + 2 * 763:row + 2 * 776] for row in rows)
            return hashlib.sha256(crop).hexdigest()

        def result(original, port, frame=shot):
            for side, data in zip(self.sides, (original, port)):
                path = pictures.path_of(side.folder, oracle.slug(case.name), frame)
                path.unlink(missing_ok=True)   # equal shots can share an inode
                path.write_bytes(zlib.compress(data))
            row, = self.compare(case, [frame])
            return row[1:3]

        with patch.object(pictures, "GUIDE_FULL", signature(full)), \
                patch.object(pictures, "GUIDE_CLIPPED", signature(clipped)):
            self.assertEqual(result(full, full)[0], "equal")
            verdict, details = result(clipped, full)
            self.assertEqual(verdict, "accepted")
            self.assertIn("97 pixels at 763,248 13x40", details)
            self.assertEqual(result(full, clipped)[0], "differs")
            self.assertEqual(result(clipped, clipped)[0], "differs")
            other = pictures.Taken(1, shot.what, "another article")
            self.assertEqual(result(clipped, full, other)[0], "differs")
            damaged = clipped.copy()
            damaged[287 * pictures.ROW + 775 * 2] ^= 1
            self.assertEqual(result(damaged, full)[0], "differs")
            self.scenario = oracle.Scenario(Path("translated-ranks.txt"), pictures="windows")
            case = oracle.Case("a translated experience table")
            self.assertEqual(result(clipped, full)[0], "accepted")
            self.assertEqual(result(full, clipped)[0], "differs")
            self.assertEqual(result(damaged, full)[0], "differs")
            full[248 * pictures.ROW + 762 * 2] ^= 1
            self.assertEqual(result(clipped, full)[0], "differs")

    def test_damaged_and_absent_files(self):
        path = self.sides[0].folder / "town.001.pic"
        size = pictures.ROW * pictures.HEIGHT
        frame = zlib.compress(bytes(size))
        for data in (b"", b"bad", zlib.compress(bytes(size - 2)), frame[:-1], frame + frame):
            with self.subTest(data=len(data)):
                path.write_bytes(data)
                self.assertEqual(self.compare(oracle.Case("town"), [pictures.Taken(1, "window TCastleWindow")])[0][1],
                                 "invalid")
        path.write_bytes(frame)
        self.assertEqual(self.compare(oracle.Case("town"), [pictures.Taken(1, "window TCastleWindow")])[0][1],
                         "invalid")       # the other side is missing
        (self.sides[1].folder / path.name).write_bytes(frame)
        self.assertEqual(self.compare(oracle.Case("town"), [pictures.Taken(1, "window TCastleWindow")])[0][1],
                         "empty")         # byte-identical black screens

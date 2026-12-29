"""Two-person replay dispatch and seat translation, without Wine."""
from contextlib import redirect_stdout
import io
import os
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import DEFAULT, patch

import oracle

sys.path.insert(0, str(oracle.HERE.parent / "hotseat"))
import hotseat  # noqa: E402


class TwoSeats(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.root = Path(directory.name)
        config = patch.multiple(oracle, WORK=self.root / "build/hotseat",
                                FIELDS=oracle.FIELDS, HOTSEAT_PLUGIN=oracle.HOTSEAT_PLUGIN)
        config.start()
        self.addCleanup(config.stop)

    def test_computers_play_after_both_local_turns(self):
        source = hotseat.HERE / "cases/computers.txt"
        with patch.object(oracle, "HOTSEAT_PLUGIN", hotseat.HERE / "original.c"):
            handoff, day = oracle.read_scenario(source).cases[-2:]
        self.assertEqual((handoff.event, handoff.active), (["endturn"], 1))
        self.assertEqual((day.event, day.active), (["endturn", "computers"], 0))

        def play(*seats):
            text = "run\t10\tcomputers\n" + "".join(f"computer\t{i}\n" for i in seats)
            return oracle.read_records(text + "played\t3983\n")

        full, skipped, wrong = play(2, 3, 4, 5, 7), play(), play(2, 3, 5, 4, 7)
        self.assertFalse(list(oracle.compare_computers(day, full, full)))
        for left, right in ((full, skipped), (wrong, full), (wrong, wrong), (skipped, skipped), ([], [])):
            self.assertTrue(list(oracle.compare_computers(day, left, right)))
        ordinary = oracle.Case("interactive", event=["computers"])
        self.assertTrue(list(oracle.compare_computers(ordinary, skipped, skipped)))
        self.assertFalse(list(oracle.compare_computers(ordinary, play(2), play(2))))
        self.assertTrue(list(oracle.compare_computers(ordinary, play(2), play(3))))

    def test_bad_computer_seats(self):
        source = self.root / "test.txt"
        for players in ("2 2", "8", "-1", "two"):
            source.write_text("map field\ncase a day\ncomputers " + players + "\n")
            with self.assertRaisesRegex(oracle.Problem, "distinct computer players"):
                oracle.read_scenario(source)

    def test_worker_still_has_two_people_even_with_one_job(self):
        source = self.root / "test.txt"
        source.write_text("map field\ncase see hero\nheroscreen 0 79\n")
        argv = ["hotseat.py", "--reference", str(self.root), str(source), "--jobs", "1", "--second"]
        with patch.object(sys, "argv", argv), patch.dict(os.environ), redirect_stdout(io.StringIO()), \
                patch.multiple(oracle, ROOT=self.root, Scripts=DEFAULT, Names=DEFAULT, Ledger=DEFAULT, read_scenario=DEFAULT,
                               same_build=DEFAULT, pack_is_current=DEFAULT, play=DEFAULT, check=DEFAULT,
                               write_tables=DEFAULT, build_plugin=DEFAULT, file_hash=DEFAULT), \
                patch.object(oracle.subprocess, "run") as worker:
            worker.return_value.returncode = 0
            worker.return_value.stdout = ""
            with self.assertRaises(SystemExit) as done:
                hotseat.main()
            self.assertEqual(done.exception.code, 0)
        self.assertEqual(oracle.HOTSEAT_PLUGIN, hotseat.HERE / "original.c")
        self.assertEqual(oracle.FIELDS, oracle.WORK / "fields.tsv")
        worker.assert_called_once()
        generated = oracle.WORK / "second/second-test.txt"
        self.assertEqual(worker.call_args.args[0][:4],
                         [sys.executable, str(hotseat.HERE / "hotseat.py"), "--play", str(generated)])
        self.assertNotIn("--second", worker.call_args.args[0])
        self.assertIn("endturn\nheroscreen 48 79\n", generated.read_text())

    def test_hot_seat_setup_requires_both_multiplayer_windows(self):
        source = hotseat.HERE / "cases/player-menu.txt"
        with self.assertRaisesRegex(oracle.Problem, "unknown setting playermenu"):
            oracle.read_scenario(source)
        with patch.object(oracle, "HOTSEAT_PLUGIN", hotseat.HERE / "original.c"):
            scenario = oracle.read_scenario(source)
            self.assertEqual(oracle.plugin_of(scenario), "pictures-playermenu")
            original, port = oracle.sides_of(scenario)
            self.assertIn("playermenu 1", oracle.settings_of(scenario, port))
            self.assertNotIn("playermenu 1", oracle.settings_of(scenario, original))
            records = [oracle.Section("begin")]
            missing = oracle.compare_pictures(scenario, scenario.cases[0], records, records, (original, port))
            self.assertEqual([row[0] for row in missing], [
                "- window TMainMenu", "- window TGameTypeWindow", "- window TSingleSelectionWindow",
                "- window TMultiPlayerWindow", "- window CHotSeatDlg"])
            bad = self.root / "bad.txt"
            bad.write_text("map field\nplayermenu\ncase map start\n")
            with self.assertRaisesRegex(oracle.Problem, "playermenu requires"):
                oracle.read_scenario(bad)

    def test_multiplayer_load_needs_the_actual_picker(self):
        with patch.object(oracle, "HOTSEAT_PLUGIN", hotseat.HERE / "original.c"):
            scenario = oracle.read_scenario(hotseat.HERE / "cases/player-load.txt")
            case = scenario.cases[-1]
            self.assertEqual(case.event[-4:],
                             ["inown key80 186", "save resume.gm2", "loadmenu resume.gm2", "experience 48 100"])
            self.assertEqual(oracle.game_save(scenario, "input.original.gm1"), "Games/input.original.tmp")
            self.assertEqual(oracle.game_save(scenario, "resume.gm2"), "Games/resume.gm2")
            sides = oracle.sides_of(scenario)
            records = [oracle.Section("begin")]
            missing = oracle.compare_pictures(scenario, case, records, records, sides)
            self.assertEqual([row[0] for row in missing], [
                "- window TGameTypeWindow", "- window TMultiPlayerWindow", "- window CHotSeatDlg",
                "- window TSingleSelectionWindow"])
            eight = self.root / "eight.txt"
            eight.write_text("map field\nseats 8\nplayermenu\npictures windows\n"
                             "case map start\ninown key:N\ncase resume\nreload menu\n")
            self.assertEqual(oracle.read_scenario(eight).cases[-1].event,
                             ["save resume.gm8", "loadmenu resume.gm8"])
            bad = self.root / "bad.txt"
            bad.write_text("map field\ncase resume\nreload menu\n")
            with self.assertRaisesRegex(oracle.Problem, "use reload"):
                oracle.read_scenario(bad)

    def test_stock_save_uses_the_right_hot_seat_extension(self):
        source = self.root / "classic.txt"
        source.write_text("map field\ncase old\nreload classic\n")
        with self.assertRaises(oracle.Problem):
            oracle.read_scenario(source)
        with patch.object(oracle, "HOTSEAT_PLUGIN", hotseat.HERE / "original.c"):
            self.assertEqual(oracle.read_scenario(source).cases[0].event,
                             ["save42 resume.gm2", "load resume.gm2"])
            source.write_text("map field\nseats 8\ncase old\nreload classic\n")
            self.assertEqual(oracle.read_scenario(source).cases[0].event,
                             ["save42 resume.gm8", "load resume.gm8"])

    def test_local_players_only_in_hot_seat(self):
        source = self.root / "test.txt"
        source.write_text("map field\nseats 3\ncase map start\n")
        with self.assertRaisesRegex(oracle.Problem, "unknown setting seats"):
            oracle.read_scenario(source)
        with patch.object(oracle, "HOTSEAT_PLUGIN", hotseat.HERE / "original.c"):
            self.assertEqual(oracle.read_scenario(source).settings["seats"], 3)
            source.write_text("map field\nseats 3\ncase third\nendturn\nendturn\nreload\n")
            self.assertEqual(oracle.read_scenario(source).cases[0].event,
                             ["endturn", "endturn", "save resume.gm3", "load resume.gm3"])
            source.write_text("map field\ncase another\nrestart\nendturn\nactive 1\n")
            again = oracle.read_scenario(source)
            self.assertEqual(oracle.plugin_of(again), "restart")
            self.assertEqual(again.cases[0].event, ["restart", "endturn"])
            self.assertEqual(again.cases[0].active, 1)
            for count in (1, 9):
                source.write_text(f"map field\nseats {count}\ncase map start\n")
                with self.assertRaisesRegex(oracle.Problem, "2 through 8"):
                    oracle.read_scenario(source)

    def test_distinct_maps_for_distinct_seat_counts(self):
        oracle.WORK.mkdir(parents=True)
        with patch.object(oracle.field_map, "template", return_value=bytes(42)):
            first = oracle.find_map("field")
            before = first.read_bytes()
            eight = oracle.find_map("field", 8)
            self.assertNotEqual(first, eight)
            self.assertNotEqual(before, eight.read_bytes())
            self.assertEqual(before, first.read_bytes())

    def test_plugin_wrappers_leave_draw_queue_numbers_alone(self):
        oracle.WORK.mkdir(parents=True)

        def compile_plugin(args, check):
            Path(args[args.index("-o") + 1]).touch()

        with patch.object(oracle, "compiler", return_value=["test-cc"]), \
                patch.object(oracle.subprocess, "run", side_effect=compile_plugin) as build:
            oracle.build_plugin()
            self.assertIn(str(oracle.HERE / "original/oracle.c"), build.call_args.args[0])
            with patch.object(oracle, "HOTSEAT_PLUGIN", hotseat.HERE / "original.c"):
                oracle.build_plugin("mapplace")
                self.assertIn(str(oracle.HOTSEAT_PLUGIN), build.call_args.args[0])
                self.assertIn("-DMAPPLACE", build.call_args.args[0])
                self.assertEqual(oracle.PLUGIN, 3)

    def test_includes_and_turn_boundaries(self):
        source = self.root / "test.txt"
        (self.root / "rules.txt").write_text("map field\nsetup erm HE0:S3/1\n")
        source.write_text("like rules.txt\ncase map start # no action\ncase first\n"
                          "setup rank 0 7 5\nanswer yes\nreply HE0: 14 14 0\nvisit 50 14 0\n"
                          "case next\ninbattle 12 12 0\nbattle 14 14 0 1\n")
        result = hotseat.as_second(source)
        self.assertEqual(result.read_text().splitlines(), [
            "map field", "setup erm HE48:S3/1", "case map start", "case first",
            "setup rank 48 7 5", "answer yes", "endturn", "reply HE0: 14 14 0",
            "visit 14 14 0", "case next", "endturn", "inbattle 12 12 0", "battle 14 14 0 1"])
        source.write_text("map towns\ncase map start\n")
        with self.assertRaisesRegex(oracle.Problem, "map field"):
            hotseat.as_second(source)

    def test_a_day_returns_control_to_the_second_person(self):
        source = self.root / "test.txt"
        source.write_text("map field\ncase tomorrow\nendturn\nselect 0\nendturn\nexperience 0 30\n")
        lines = hotseat.as_second(source).read_text().splitlines()
        self.assertEqual(lines[2:], ["endturn", "endturn", "endturn", "select 48",
                                     "endturn", "endturn", "experience 48 30"])

    def test_two_single_player_runs_cannot_pass_as_a_handover(self):
        initial = {"player.0.human": "1", "player.1.human": "0"}
        final = {"currentPlayer": "0"}
        failures = list(oracle.check_seats(initial, final, 2, 1))
        self.assertEqual([field for field, _ in failures], ["hotseat", "currentPlayer"])
        initial["player.1.human"] = "1"
        final["currentPlayer"] = "1"
        self.assertEqual(list(oracle.check_seats(initial, final, 2, 1)), [])

    def test_command_operands(self):
        for line, expected in [
            ("setup erm OW:R0/6/10 R0/0/1 R1/1/1", "setup erm OW:R1/6/10 R1/0/1 R0/1/1"),
            ("setup erm HE*:P12/12/0/1", "setup erm HE48:P52/12/0/1"),
            ("setup erm HE1:O0", "setup erm HE1:O1"),
            ("setup erm IF:W0", "setup erm IF:W48"),
            ("setup erm CA52/12/0:O1", "setup erm CA12/12/0:O0"),
            ("setup erm UN:S14/14/0/0/10", "setup erm UN:S50/14/0/1/10"),
            ("setup erm FU(ACM_SetCommanderClass):P0/26", "setup erm FU(ACM_SetCommanderClass):P48/26"),
            ("setup erm SN:W^Commander_Kill_Counter_0^/40", "setup erm SN:W^Commander_Kill_Counter_48^/40"),
            ("setup erm SN:W^Neutral_Growth_10000^/1", "setup erm SN:W^Neutral_Growth_10000^/1"),
            ("port state CareerState 33 26", "port state CareerState 24609 26"),
            ("port state CareerState 24610 40", "port state CareerState 34 40"),
            ("port state HermitWealth 0 3", "port state HermitWealth 48 3"),
            ("port state HenchState 1 1", "port state HenchState 385 1"),
            ("port spy 0", "port spy 48"),
            ("port state SpyRecord 0 -2", "port state SpyRecord 240 -3"),
            ("aivisit 48 14 14 0", "aivisit 0 50 14 0"),
            ("visit 12/12 0", "visit 12/12 0"),
            ("meet 0 48 48", "meet 48 0 48"),
            ("click 114 14 0 +right", "click 114 14 0 +right"),
            ("case HE0:O0", "case HE0:O0"),
        ]:
            with self.subTest(line=line):
                self.assertEqual(hotseat.swap(line), expected)

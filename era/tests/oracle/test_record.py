"""Private player protocol and replay command tests. No games or display required."""
from concurrent.futures import Future
import gzip
import json
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch
import zlib

import oracle
import pictures
import player
import record


class FolderTest(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.work = Path(directory.name)


class PromptTest(FolderTest):
    def ask(self, line="1\tmap\t0\t0\t\n"):
        (self.work / "prompt.txt").write_bytes(line.encode("cp1251"))
        (self.work / "preview.raw").write_bytes(bytes(pictures.ROW * pictures.HEIGHT))
        return player.Prompt.read(self.work, 1)

    def test_delivery(self):
        prompt = self.ask()
        inputs = self.work / "inputs.jsonl"
        reply = [player.STOP, 0, 0, 0]
        player.drive(self.work, inputs, player.replay([{**prompt.identity(), "choice": reply}]), Future())
        self.assertFalse((self.work / "prompt.txt").exists())
        self.assertEqual((self.work / "reply.txt").read_text(), "1 0 0 0 0\n")
        self.assertEqual(json.loads(inputs.read_text()), {**prompt.identity(), "choice": reply})

    def test_choices(self):
        prompt = self.ask("1\tchecks\t2\t1\tOptions\\nPick two\nA\\tB\nВторой\n")
        self.assertEqual(prompt.title, "Options\nPick two")
        self.assertEqual(prompt.labels, ["A\tB", "Второй"])
        self.assertEqual(prompt.reply([player.CHOOSE, 3, 0, 0])[1], 3)
        for choice in ([player.CHOOSE, 4, 0, 0], [player.STOP, 0, 0, 0], [player.PRESS, 0, 0, 0]):
            with self.assertRaises(oracle.Problem):
                prompt.reply(choice)
        prompt.kind = "radio"
        with self.assertRaises(oracle.Problem):
            prompt.reply([player.CHOOSE, 2, 0, 0])

    def test_click_bounds(self):
        prompt = self.ask()
        for choice in ([True, 1, 1, 0], [player.PRESS, -1, 1, 0], [player.PRESS, 800, 1, 0],
                       [player.PAN, 1, 600, 0], [player.PRESS, 1, 1, 0x10000], ["run"], None):
            with self.subTest(choice=choice), self.assertRaises(oracle.Problem):
                prompt.reply(choice)

    def test_stale_input(self):
        prompt = self.ask()
        one = {**prompt.identity(), "choice": [player.STOP, 0, 0, 0]}
        for saved in ([], [one, one], [{**one, "number": 2}], [{**one, "kind": "town"}],
                      [{**one, "screen": "different"}], [{**one, "dialog": "changed"}]):
            with self.assertRaises(oracle.Problem):
                player.replay(saved)(prompt, None)

    def test_changed_window_stops_before_reply_and_reports_the_exact_region(self):
        prompt = self.ask("1\twindow\t0\t0\t\n")
        entry = {**prompt.identity(), "choice": [player.BACK, 0, 0, 0]}
        (self.work / "move-0001.001.pic").write_bytes(b"broken")
        (self.work / "move-0001.006.pic").write_bytes(zlib.compress(prompt.preview))
        preview = bytearray(prompt.preview)
        for x, y in ((272, 89), (527, 208)):
            preview[2 * (y * pictures.WIDTH + x)] = 1
        (self.work / "preview.raw").write_bytes(preview)
        with self.assertRaisesRegex(oracle.Problem, r"2 changed pixels at 272,89 256x120 .*move-0001\.006"):
            player.drive(self.work, self.work / "inputs.jsonl", player.replay([entry], self.work), Future())
        self.assertEqual((self.work / "inputs.jsonl").read_bytes(), b"")
        self.assertFalse((self.work / "reply.txt").exists())

    def test_bad_prompt_or_link(self):
        with self.assertRaises(oracle.Problem):
            self.ask("1\tquestion\t3\t0\tWrong size\nYes\nNo\n")
        self.ask()
        with self.assertRaises(oracle.Problem):
            player.Prompt.read(self.work, 2)
        (self.work / "preview.raw").unlink()
        (self.work / "preview.raw").symlink_to(self.work / "prompt.txt")
        with self.assertRaises(OSError):
            player.Prompt.read(self.work, 1)


def example():
    return """run\t10\tcase move-0001
run\t11\tsave move-0001.before.original.gm1
run\t12\tvariables move-0001.before
run\t13\tpictures move-0001 1
run\t14\tbegin
run\t15\tview 14 14 0
run\t16\tpointer 336 272
play\taction\tmapclick 336 272 0
run\t17\tmapclick 336 272 0
play\twindow\t1\tinscreen
play\tpart\t1\t0\t4
play\twindow\t2\tinrecruit
play\tpart\t2\t12\t513
play\tanswer\t30725
play\tpart\t1\t14\t0
play\twindow\t3\tinwindow
play\twindow\t4\tinown
play\tpart\t4\t55\t32
play\tanswer\t3
run\t18\tpicture after
picture\t1\tmap after
run\t19\tfinish
run\t20\tsave move-0001.after.original.gm1
run\t21\tvariables move-0001.after
play\tcomplete\t1
"""


class RecordingTest(FolderTest):
    def test_another_checkout_supplies_inputs_only(self):
        old = self.work / "reference"
        new = self.work / "candidate"
        source = old / "route" / "recording"
        source.mkdir(parents=True)
        with patch.object(record, "PLAYS", new):
            with self.assertRaises(oracle.Problem):
                record.replay_source("route", old)
            for name in ("config.json", "inputs.jsonl", "moves.json"):
                (source / name).touch()
            self.assertEqual(source, record.replay_source("route", old))
            self.assertEqual(new / "route", record.title("route"))
            self.assertFalse(new.exists())
            for name in ("route", "../route"):
                with self.assertRaises(oracle.Problem):
                    record.replay_source(name, None)
            self.assertEqual(list(source.parent.iterdir()), [source])

    def test_replay_rejects_linked_recording(self):
        source = self.work / "base" / "recording"
        source.mkdir(parents=True)
        for name in ("config.json", "inputs.jsonl", "moves.json"):
            (source / name).touch()
        (self.work / "alias").symlink_to(source.parent, target_is_directory=True)
        with self.assertRaises(oracle.Problem):
            record.replay_source("alias", self.work)

    def test_nesting(self):
        case = record.move(1, example())
        self.assertEqual(case.answers, ["30725", "3"])
        self.assertEqual(case.event, ["view 14 14 0", "pointer 336 272", "inscreen 0+ctrl 14",
                                     "inrecruit 12+shift+right", "inwindow", "inown 55+alt",
                                     "mapclick 336 272 0", "picture after"])

    def test_reject_incomplete_or_unexpected_actions(self):
        for old, new in (("play\tcomplete", "lost"), ("play\tpart\t1", "play\tpart\t5"),
                         ("mapclick 336 272 0", "mapclick 336 272 128"),
                         ("mapclick 336 272 0", "erm text"), ("mapclick 336 272 0", "button 37"),
                         ("picture after", "picture none"), ("view 14 14 0", "view 10 10 -1")):
            with self.subTest(replaced=old), self.assertRaises(oracle.Problem):
                record.move(1, example().replace(old, new))

    def test_battle_click_keeps_attack_angle(self):
        battle = "play\twindow\t5\tplaybattle\nplay\tcombat\t5\t150\t193\t0\t512\nplay\tcombat\t5\t770\t578\t2010\t0\n"
        records = example().replace("run\t18", battle + "run\t18")
        self.assertEqual(record.move(1, records).event[-5:-2],
                         ["playbattle", "battlepoint 150 193 0 512", "battlepoint 770 578 2010 0"])
        with self.assertRaises(oracle.Problem):
            record.move(1, records.replace("150\t193", "850\t193"))

    def test_mod_buttons_keep_their_names(self):
        combat = "play\twindow\t5\tplaybattle\nplay\tcombat\t5\t786\t568\t@gem_alldefend\t512\n"
        records = example().replace("run\t18", combat + "run\t18").replace("\t55\t32", "\t@Stars\t32")
        event = record.move(1, records).event
        self.assertIn("inown @Stars+alt", event)
        self.assertIn("battlepoint 786 568 0 512 @gem_alldefend", event)
        with self.assertRaises(oracle.Problem):
            record.move(1, records.replace("@Stars", "@Stars next"))

    def test_radar_only_accepts_right_button(self):
        self.assertEqual(record.action("button 1 +right"), "button 1 +right")
        with self.assertRaises(oracle.Problem):
            record.action("button 1")

    def test_smoke_must_reach_the_tile_and_defend(self):
        commands = ["mapclick 336 272 0", "mapclick 336 272 0", "mapclick 304 272 512", "endturn"]
        moves = [{"event": ["view 14 14 0", action, "picture after"]} for action in commands]
        with self.assertRaises(oracle.Problem):
            record.check_smoke(moves, "field", False)
        moves[2]["event"][0] = "view 15 14 0"
        record.check_smoke(moves, "field", False)
        with self.assertRaises(oracle.Problem):
            record.check_smoke(moves, "field", True)
        record.check_smoke([{"event": ["playbattle", "battlepoint 770 578 2010 0"]}], "field", True)

    def test_paths(self):
        for bad in ("/tmp", "../outside", "a\nb", ""):
            with self.assertRaises(oracle.Problem):
                record.title(bad)
        for bad in ("../game.h3m", "map\nsetup example.h3m", "file.h3m#"):
            with self.assertRaises(oracle.Problem):
                record.Settings(bad, "core", 1).scenario(self.work)

    def test_no_reload_or_reseed_between_clicks(self):
        # Ask only for the command file. No process starts in this test.
        cases = [oracle.Case(f"move-{i:04d}", event=["mapclick 336 272 0", "picture after"]) for i in [1, 2]]
        game = self.work / "build/src/Game"
        game.mkdir(parents=True)
        program = self.work / "port"
        program.mkdir()
        original = oracle.Side(self.work / "original", "the original", "base")
        original.folder.mkdir()
        for path in (game / "EraLuau.dll", game / "era.pack", program / "EraOracle.exe", program / "EraOracle.map",
                     original.folder / "base.wog", original.folder / "base.gm1", self.work / "chart"):
            path.touch()
        for case in cases:
            for when in ["before", "after"]:
                (original.folder / f"{case.name}.{when}.wog").touch()
                (original.folder / f"{case.name}.{when}.original.gm1").touch()
        scenario = record.Session(self.work / "play.txt", map="field", pictures="windows", pack=game / "era.pack",
                                  cases=[oracle.Case(oracle.START), *cases])
        self.assertEqual(scenario.picture_folder, self.work / "pictures")
        side = record.Port(self.work / "output", "the port", "start")
        records = [oracle.Section("start"), oracle.Section("begin"), oracle.Section("finish")]
        with (patch.object(oracle, "WORK", self.work), patch.object(oracle, "ROOT", self.work),
              patch.object(oracle, "find_map", return_value=self.work / "chart"),
              patch.object(oracle, "port_archives", return_value=set()),
              patch.object(oracle, "build_plugin", return_value=program / "EraOracle.exe"),
              patch.object(oracle, "draws_of", return_value=""), patch.object(original, "read", return_value=records),
              patch.object(side, "play", side_effect=lambda cs, keys, prepare, start: prepare(self.work, cs))):
            oracle.play_port(scenario, cases, side, original, continuous=True)
        lines = (self.work / "commands.txt").read_text().splitlines()
        start = lines.index("case move-0001")
        self.assertEqual(lines[start - 3:start], ["load move-0001.before.original.gm1",
                                                "carry move-0001.before.wog", "dump move-0001.before"])
        self.assertEqual(lines.count("load move-0001.before.original.gm1"), 1)
        moves = lines[lines.index("case move-0001"):lines.index("case read-move-0001")]
        self.assertFalse(any(line.startswith(("load ", "seed ")) for line in moves))
        self.assertEqual(moves.count("mapclick 336 272 0"), 2)
        for case in cases:
            self.assertIn(f"save {case.name}.port.gm1", moves)
            self.assertIn(f"dump {case.name}.original", lines)

    def test_delta_report_includes_equal_changes(self):
        scenario = record.Session(self.work / "play.txt", cases=[oracle.Case(oracle.START), record.move(1, example())])
        (self.work / "report").mkdir()
        for when, new, different in (("before", 1, 1), ("original", 2, 3), ("port", 2, 4)):
            data = f"same=0\nagreed={new}\nother={different}\n".encode()
            (self.work / f"move-0001.{when}.txt.gz").write_bytes(gzip.compress(data))
        record.write_changes(scenario, oracle.Side(self.work, "the port", "start"))
        rows = gzip.decompress((self.work / "report/changes.tsv.gz").read_bytes()).decode().splitlines()
        self.assertEqual(rows[1:], ["move-0001\tagreed\t1\t2\t2", "move-0001\tother\t1\t3\t4"])

    def test_count_every_pixel_below_the_visible_threshold(self):
        for name in ("pictures", "report", "original", "port"):
            (self.work / name).mkdir()
        path = self.work / "pictures/play.tsv"
        path.write_text("case\tpicture\tverdict\tdetails\toriginal\tport\trun\n"
                        "move-0001\t1 map after\talike\t\tmove-0001.001.pic\tmove-0001.001.pic\trecording\n")
        pixels = bytearray(pictures.ROW * pictures.HEIGHT)
        (self.work / "original/move-0001.001.pic").write_bytes(zlib.compress(pixels))
        pixels[2 * (pictures.WIDTH * 9 + 12)] = 1
        (self.work / "port/move-0001.001.pic").write_bytes(zlib.compress(pixels))
        self.assertFalse(record.write_pixels(self.work))
        self.assertEqual((self.work / "report/pixels.tsv").read_text().splitlines()[-1],
                         "move-0001\t1\talike\t1\t12\t9")


if __name__ == "__main__":
    unittest.main()

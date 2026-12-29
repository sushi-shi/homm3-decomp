"""Contract tests for the map recording and replay checks."""
import gzip
from pathlib import Path
import struct
import tempfile
import unittest
from unittest.mock import patch

import random_maps as maps


class MapReplay(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = Path(folder.name)

    def test_description_keeps_the_seed_the_player_sees(self):
        def chart(seed):
            desc = f"Random seed was {seed}".encode()
            header = struct.pack("<IBIBII", 28, 1, 36, 0, 0, len(desc))
            return gzip.compress(header + desc + b"same map rules")

        (self.root / "example.h3m").write_bytes(chart(1045))
        (self.root / "example.parts").touch()
        port = self.root / "example.port.h3m"
        port.write_bytes(chart(1045))
        self.assertEqual(maps.compare_maps("example", self.root, self.root), [])
        port.write_bytes(chart(1046))
        difference, = maps.compare_maps("example", self.root, self.root)
        self.assertIn("1045", difference)
        self.assertIn("1046", difference)

    def test_map_evidence_distinguishes_a_fault_prefix_from_a_complete_map(self):
        # A small tile array, two object definitions, one object, no events.
        header = struct.pack("<IBIBII", 28, 1, 36, 0, 0, 0)
        definition = struct.pack("<I", 6) + b"ab.def" + bytes(42)
        tables = struct.pack("<I", 2) + definition * 2
        data = header + bytes(36 * 36 * 7) + tables + struct.pack("<I", 1) + bytes(12 + 4)
        request = "sample 41 36 1 1 1 2 2 0 0"
        (self.root / "sample.parts").write_text("12 60 0 2 4 0\n")
        (self.root / "sample.h3m").write_bytes(gzip.compress(data, mtime=1))
        (self.root / "sample.port.h3m").write_bytes(gzip.compress(data, mtime=2))
        (self.root / "sample.pool").write_bytes(bytes(maps.POOL.size))
        feed = self.root / "sample.feed"
        feed.write_bytes(struct.pack("<II", 1045, 37))
        rolls = self.root / "sample.rolls"
        complete = struct.pack("<I", 1045)
        rolls.write_bytes(complete)
        (self.root / "sample.answer").write_text("0\t1\t42")
        row = maps.map_evidence("sample", request, self.root, self.root)
        self.assertEqual(row["request"], request)
        self.assertEqual(row["original"]["map"], row["port"]["map"])
        self.assertEqual(row["port"]["objects"], 1)
        self.assertEqual(row["original"]["rolls"], row["port"]["rolls"])
        for bad in (b"", complete[:-1]):
            rolls.write_bytes(bad)
            with self.assertRaisesRegex(maps.Problem, "incomplete port draws"):
                maps.map_evidence("sample", request, self.root, self.root)
        for different in (bytes(4), complete + bytes(4)):
            rolls.write_bytes(different)
            with self.assertRaisesRegex(maps.Problem, "independent roll trace"):
                maps.map_evidence("sample", request, self.root, self.root)
        (self.root / "sample.fault").write_text("C0000005\t00549BD8\t1")
        row = maps.map_evidence("sample", request, self.root, self.root, interrupted=True)
        self.assertNotIn("map", row["original"])
        self.assertEqual(row["original"]["fault"]["address"], "00549BD8")
        self.assertEqual(row["original"]["draws"], 1)
        self.assertEqual(row["port"]["draws"], 2)
        rolls.write_bytes(bytes(8))
        with self.assertRaisesRegex(maps.Problem, "independent roll trace"):
            maps.map_evidence("sample", request, self.root, self.root, interrupted=True)
        with self.assertRaisesRegex(maps.Problem, "header"):
            maps.completed_map("sample", request.replace("36 1", "36 2"), self.root)
        wrong = data[:-20] + struct.pack("<I", 2) + data[-16:]
        (self.root / "sample.port.h3m").write_bytes(gzip.compress(wrong))
        with self.assertRaisesRegex(maps.Problem, "object count"):
            maps.completed_map("sample", request, self.root)
        feed.write_bytes(bytes(7))
        with self.assertRaisesRegex(maps.Problem, "incomplete original draws"):
            maps.map_evidence("sample", request, self.root, self.root)

    def test_map_comparison_rejects_duplicate_and_unrequested_results(self):
        finished = ["map", "sample", "0", "1", "1", "1", "42"]
        with patch.object(maps, "compare_choice", return_value=True):
            for name, rows in (("sample", [finished, finished]), ("another", [finished])):
                with self.assertRaisesRegex(maps.Problem, "duplicate or unrequested map"):
                    maps.compare({name: "request"}, self.root, self.root, rows)

    def callers(self, *addresses, plugins="6f8b2e8"):
        path = self.root / "sample.draws"
        path.write_bytes(b"".join(struct.pack("<2I", at, 5) for at in addresses))
        path.with_suffix(".plugins").write_text(plugins)
        return maps.Callers(path)

    def test_river_replay_requires_that_exact_fault_and_every_other_result(self):
        names = {maps.RIVER, "another"}
        record = self.root / f"{maps.RIVER}.fault"
        record.write_text("C0000005\t00549BD8\t1323268")
        with self.assertRaises(maps.Problem):
            maps.check_river_fault(self.root, names)
        (self.root / "another.answer").touch()
        maps.check_river_fault(self.root, names)
        for signature in ("C0000005 00549BD8 1323267", "C0000005 00549BE0 1323268", "C0000094 00549BD8 1323268"):
            record.write_text(signature)
            with self.assertRaises(maps.Problem):
                maps.check_river_fault(self.root, names)
        record.write_text("C0000005\t00549BD8\t1323268")
        (self.root / f"{maps.RIVER}.answer").touch()
        with self.assertRaises(maps.Problem):
            maps.check_river_fault(self.root, names)

    def test_first_changed_candidate_even_when_the_same_function_drew(self):
        port = self.root / "port"
        port.mkdir()
        (self.root / "choice.tsv").write_text("treasure\t54\t2\t1000\t7\ntreasure\t60\t4\t1500\t3\n")
        rows = [maps.POOL.pack(120 + i, 3, 500, 3000, 5, *values)
                for i, values in enumerate([(0, 1000, 0), (1, 1500, 7), (-1, 0, 10)])]
        (self.root / "one.pool").write_bytes(b"".join(rows))
        output = port / "one.pool"
        output.write_bytes(b"".join(rows))
        self.assertEqual(maps.compare_pool("one", self.root, port), [])
        output.write_bytes(rows[0] + maps.POOL.pack(121, 3, 500, 3000, 5, 0, 1200, 7) + rows[2])
        first, second = maps.compare_pool("one", self.root, port)
        self.assertIn("draw 121 zone 3 range 500..3000 flags 5 definition 1 (60/4)", first)
        self.assertIn("definition 0 (54/2) value 1200 weight 7", second)
        output.write_bytes(rows[0])
        self.assertIn("end of choices", maps.compare_pool("one", self.root, port)[1])
        output.write_bytes(b"partial")
        self.assertIn("incomplete", maps.compare_pool("one", self.root, port)[0])

    def test_relocated_scroll(self):
        treasure, scroll, stub = 0x546979 + 5, 0x5353F6 + 5, 0x80000000
        relocated = self.callers(treasure, stub, treasure, stub)
        self.assertEqual(relocated.index(stub), self.callers(treasure, scroll, plugins="").index(scroll))

    def test_unrelated_calls_remain_unknown(self):
        treasure, scroll, stub = 0x546979 + 5, 0x5353F6 + 5, 0x80000000
        for calls in (self.callers(stub),
                      self.callers(treasure, stub, stub),
                      self.callers(treasure, scroll, treasure, stub),
                      self.callers(treasure, stub, plugins="other.era+123"),
                      self.callers(treasure, stub, stub + 1, plugins="1234\n4567")):
            with self.assertRaises(maps.Problem):
                calls.index(stub)

    @patch.object(maps, "compare_choice", return_value=True)
    @patch("builtins.print")
    def test_missing_original_is_not_a_pass(self, output, choice):
        self.assertFalse(maps.compare({"absent": ""}, self.root, self.root, []))

    def test_dwelling_fixture_must_add_both_kinds_to_the_draw(self):
        path = self.root / "choice.tsv"
        rows = "prototype\t17\t301\nprototype\t20\t302\ntreasure\t17\t301\n"
        path.write_text(rows)
        with self.assertRaisesRegex(maps.Problem, "treasure for dwelling 20/302"):
            maps.check_objects(self.root, "dwellings")
        path.write_text(rows + "treasure\t20\t302\n")
        maps.check_objects(self.root, "dwellings")

    def test_extra_bank_needs_a_full_subtype_in_the_draw(self):
        path = self.root / "choice.tsv"
        path.write_text("prototype\t16\t303\ntreasure\t16\t47\n")
        with self.assertRaisesRegex(maps.Problem, "treasure for bank 16/303"):
            maps.check_objects(self.root, "banks")
        path.write_text("prototype\t16\t303\ntreasure\t16\t303\n")
        maps.check_objects(self.root, "banks")

    def restart(self, run, next_choice):
        choice = "treasure\t54\t2\t1000\t7\n" * 2
        results = iter([choice + "begin\tone\nmap\tone\t0\nbegin\tbroken\nfault\tbroken\tC0000005\t549648\n",
                        next_choice + "begin\ttwo\nmap\ttwo\t0\nend\t0\n"])
        def play(folder, *args, **kwargs):
            (folder / "records.txt").write_text(next(results))
        run.side_effect = play
        return maps.play(self.root, "test", {s: s for s in ("one", "broken", "two")}, {}, "test")

    @patch.object(maps.sandbox, "run")
    @patch("builtins.print")
    def test_restart_preserves_the_original_duplicate_rows_once(self, output, run):
        records = self.restart(run, "treasure\t54\t2\t1000\t7\n" * 2)
        self.assertEqual(len([r for r in records if r[0] == "treasure"]), 2)
        self.assertEqual([r[1] for r in records if r[0] == "map"], ["one", "two"])
        self.assertIn("C0000005", output.call_args.args[0])

    @patch.object(maps.sandbox, "run")
    @patch("builtins.print")
    def test_changed_multiplicity_on_restart_is_an_error(self, output, run):
        with self.assertRaisesRegex(maps.Problem, "definitions changed"):
            self.restart(run, "treasure\t54\t2\t1000\t7\n")

    @patch.object(maps.sandbox, "run")
    def test_clean_exit_requires_every_map(self, run):
        def stop(folder, *args, **kwargs):
            (folder / "records.txt").write_text("begin\tone\nend\t0\n")
        run.side_effect = stop
        with self.assertRaisesRegex(maps.Problem, "no result for one"):
            maps.play(self.root, "test", {"one": "one"}, {}, "test")

    @patch.object(maps, "play_port")
    def test_fault_does_not_allow_divergence_in_the_last_draw(self, run):
        (self.root / "one.fault").write_text("C0000005\t00549BD8\t3")
        (self.root / "one.draws").write_bytes(b"\0" * 24)
        run.return_value = self.root, [["break", "one", "2", "outlet"], ["map", "one", "0", "2", "3"]]
        with self.assertRaisesRegex(maps.Problem, "outlet diverged on draw 3 of 3"):
            maps.after_fault("one", "one 40 252 2", self.root)

    @patch.object(maps, "play_port")
    def test_fault_needs_all_original_draws_and_one_finished_port_map(self, run):
        (self.root / "one.fault").write_text("C0000005\t00549BD8\t3")
        (self.root / "one.draws").write_bytes(b"\0" * 16)
        with self.assertRaisesRegex(maps.Problem, "incomplete"):
            maps.after_fault("one", "one 40 252 2", self.root)
        run.assert_not_called()
        (self.root / "one.draws").write_bytes(b"\0" * 24)
        run.return_value = self.root, [["break", "one", "3", "next"], ["map", "one", "3", "3", "3", "1", "70"]]
        with self.assertRaisesRegex(maps.Problem, "port result 3"):
            maps.after_fault("one", "one 40 252 2", self.root)

    @patch.object(maps, "play_port")
    def test_fault_requires_the_original_numbers_from_one_seed(self, run):
        (self.root / "one.fault").write_text("C0000005\t00549BD8\t3")
        (self.root / "one.draws").write_bytes(b"\0" * 24)
        run.return_value = self.root, [["different", "one", "2", "3", "4"]]
        with self.assertRaisesRegex(maps.Problem, "draw 3: original 3, port 4"):
            maps.after_fault("one", "one 40 252 2", self.root)
        run.return_value = self.root, [["map", "one", "0", "3", "3", "2", "70"]]
        with self.assertRaisesRegex(maps.Problem, "expected one seed"):
            maps.after_fault("one", "one 40 252 2", self.root)

    @patch.object(maps.sandbox, "run")
    def test_stop_after_last_answer(self, run):
        def stop(*args, **kwargs):
            (self.root / "records.txt").write_text("begin\tone\nmap\tone\t0\n")
        run.side_effect = stop
        with self.assertRaisesRegex(maps.Problem, "last map"):
            maps.play(self.root, "test", {"one": "one"}, {}, "test")

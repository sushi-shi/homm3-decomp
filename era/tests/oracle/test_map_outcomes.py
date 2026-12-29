"""Guards on intentional changes to generated maps."""

from contextlib import redirect_stdout
from copy import deepcopy
import io
import json
from pathlib import Path
import tempfile
import unittest

import map_outcomes as outcomes
from oracle import Problem


class MapChanges(unittest.TestCase):
    def setUp(self):
        work = tempfile.TemporaryDirectory()
        self.addCleanup(work.cleanup)
        self.root = Path(work.name)
        self.reference = self.root / "before.json"
        self.path = self.root / "now.json"
        self.changes = self.root / "changes.json"
        self.before = {"draws": 2, "objects": 1, "map": "0"*64, "pool": "1"*64, "rolls": "2"*64}
        original = {key: value for key, value in self.before.items() if key != "objects"}
        original["feed"] = "3"*64
        self.row = {"original": original, "port": deepcopy(self.before), "request": "one 1045"}
        self.candidate = {"sha256": {"generator.era": "4"*64, "functions.txt": "5"*64},
                          "fixture": None, "definitions": "6"*64, "maps": {"one": self.row}}
        self.reference.write_text(json.dumps(self.candidate))
        self.candidate["first"] = {}
        self.finished = ["map", "one", "0", "2", "2", "1", "99"]
        (self.root / "one.feed").write_bytes(bytes(16))
        (self.root / "one.rolls").write_bytes(bytes(8))

    def test_exact_and_relocated_callers(self):
        self.assertEqual(outcomes.review(self.reference, self.candidate, {})["changes"], [])
        self.assertEqual(outcomes.check_run({"one": ""}, [self.finished], self.root), {})
        self.finished[3] = "1"
        for addr in ("432100", "666600"):
            result = outcomes.check_run({"one": ""}, [["break", "one", "1", "roll", addr], self.finished], self.root)
            self.assertEqual(result, {"one": {"draw": 2, "caller": "roll"}})

    def test_reject_incomplete_replays(self):
        requests = {"one": ""}
        for row in (["say", "dialog"], ["fault", "one"], ["different", "one", "0", "2", "5"],
                    ["break", "one", "0", "bad", "432100"], self.finished):
            with self.assertRaises(Problem):
                outcomes.check_run(requests, [row, self.finished], self.root)
        for column, value in enumerate(("two", "3", "1", "3", "2"), 1):
            answer = self.finished[:]
            answer[column] = value
            with self.assertRaises(Problem):
                outcomes.check_run(requests, [answer], self.root)
        with self.assertRaises(Problem):
            outcomes.check_run(requests, [], self.root)
        (self.root / "one.rolls").write_bytes(bytes(4))
        self.finished[3] = "1"
        result = outcomes.check_run(requests, [self.finished], self.root)
        self.assertEqual(result["one"], {"draw": 2, "caller": "end of map"})

    def test_reference_inputs_cannot_change(self):
        for table, field in ((self.row, "request"), (self.row["original"], "feed"),
                             (self.row["port"], "rolls"), (self.candidate, "fixture"),
                             (self.candidate, "definitions"), (self.candidate["sha256"], "generator.era"),
                             (self.candidate["sha256"], "functions.txt")):
            saved, table[field] = table[field], "7"*64
            with self.assertRaises(Problem):
                outcomes.review(self.reference, self.candidate, {})
            table[field] = saved
        self.row["port"]["objects"] = True
        with self.assertRaises(Problem):
            outcomes.review(self.reference, self.candidate, {})
        self.changes.write_text('{"one": {}, "one": {}}')
        with self.assertRaisesRegex(Problem, "duplicate"):
            outcomes.load(self.changes)

    def test_only_the_reviewed_difference_is_accepted(self):
        after = self.row["port"]
        after.update({"map": "8"*64, "pool": "9"*64, "objects": 3, "draws": 3, "rolls": "a"*64})
        with self.assertRaisesRegex(Problem, "first treasure"):
            outcomes.review(self.reference, self.candidate, {})
        first = {"pool": ["end", "draw 2, zone 12"]}
        self.candidate["first"]["one"] = first
        with self.assertRaisesRegex(Problem, "first changed draw"):
            outcomes.review(self.reference, self.candidate, {})
        first["caller"] = {"draw": 2, "caller": "weight"}
        with redirect_stdout(io.StringIO()), self.assertRaisesRegex(Problem, "unreviewed maps"):
            outcomes.compare(self.reference, self.candidate, self.path, None)
        decision = {"one": {"before": self.before, "after": after, "first": first, "reason": "new water zone"}}
        self.changes.write_text(json.dumps(decision))
        with redirect_stdout(io.StringIO()):
            outcomes.compare(self.reference, self.candidate, self.path, self.changes)
        self.path.write_text(json.dumps(self.candidate))
        self.assertEqual(outcomes.verify(self.reference, self.path, self.changes), 1)
        for table, field, value in ((first["caller"], "draw", 3), (after, "map", "f"*64),
                                    (after, "objects", 4), (self.before, "draws", 11),
                                    (decision["one"], "reason", ""), (decision, "other", {})):
            previous = table.get(field)
            table[field] = value
            self.changes.write_text(json.dumps(decision))
            with self.assertRaises(Problem):
                outcomes.verify(self.reference, self.path, self.changes)
            table[field] = previous

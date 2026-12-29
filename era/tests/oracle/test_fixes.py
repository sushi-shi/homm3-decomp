"""Frozen original observations, ownership and regression evidence."""
import json
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
import bugs
import fixes


class IssueTable(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = Path(folder.name)
        (self.root / "fixes").mkdir()
        (self.root / "roll.py").write_text("def test_boundary(): pass\n")
        self.data = self.root / "fixes/reference.json"
        self.entries = [bugs.Marker(f"x.luau:{i}", "bug", "", "off by one") for i in (1, 2)]
        self.keys = {"roll-2": "x.luau:2", "roll-1": "x.luau:1"}

    def freeze(self):
        with patch.object(fixes, "revision", return_value="1" * 40), patch.object(bugs, "inventory", return_value=self.entries):
            fixes.freeze(self.keys, self.data)
        return json.loads(self.data.read_text())

    def rows(self, *lines):
        file = self.root / "fixes/roll.tsv"
        file.write_text("\t".join(fixes.COLUMNS) + "\n" + "\n".join(lines))
        with patch.object(fixes, "ROOT", self.root):
            return list(fixes.decisions(file))

    def test_inventory_survives_grouping_but_cannot_be_overwritten(self):
        self.assertEqual(list(fixes.snapshot(self.freeze())), list(self.keys))
        with self.assertRaises(FileExistsError):
            self.freeze()

    def test_repeated_frozen_id(self):
        self.keys["roll-2"] = self.keys["roll-1"]
        with self.assertRaises(ValueError):
            self.freeze()

    def test_moved_issue_numbers(self):
        data = self.freeze()
        markers = data["markers"]
        markers["roll-2"], markers["roll-1"] = markers["roll-1"], markers["roll-2"]
        with self.assertRaisesRegex(ValueError, "marker numbers"):
            fixes.snapshot(data)

    def test_reject_edited_source_evidence(self):
        data = self.freeze()
        data["markers"]["roll-2"]["text"] = "fixed"
        with self.assertRaises(ValueError):
            fixes.snapshot(data)

    def test_several_observations_can_point_to_one_fix(self):
        markers = fixes.snapshot(self.freeze())
        rows = self.rows("boundary\t2 1\tfixed\t101\t100\tinclusive maximum\troll.py#test_boundary")
        issues, missing = fixes.review(markers, rows)
        self.assertEqual(list(issues), ["roll/boundary"])
        self.assertFalse(missing)

    def test_missing_and_repeated_observations(self):
        markers = fixes.snapshot(self.freeze())
        row = "boundary\t1\topen\t101\t100\tmust verify\tcheck threshold"
        self.assertEqual(fixes.review(markers, self.rows(row))[1], {"roll-2"})
        for other in (row, row.replace("boundary", "bonus"), row.replace("1\topen", "3\topen").replace("boundary", "size")):
            with self.assertRaises(ValueError):
                fixes.review(markers, self.rows(row, other))

    def test_duplicate_links_need_the_owning_issue(self):
        markers = fixes.snapshot(self.freeze())
        row = "table\t2\tduplicate\t101\troll/boundary\tsame roll\tcase"
        with self.assertRaises(ValueError):
            fixes.review(markers, self.rows(row))
        with self.assertRaises(ValueError):
            fixes.review(markers, self.rows(row, "boundary\t1\tduplicate\t101\troll/table\tloop\tcase"))

    def test_no_fix_without_a_regression_check(self):
        for evidence in ("none", "missing.py#roll", "../outside.py#roll", "roll.py#",
                         "fixes/roll.tsv#boundary", "roll.py#test_misspelled"):
            with self.assertRaises(ValueError):
                self.rows(f"boundary\t1\tfixed\t101\t100\tinclusive maximum\t{evidence}")

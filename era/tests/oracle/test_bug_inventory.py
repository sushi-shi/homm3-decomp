from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
import bugs


class BugInventory(unittest.TestCase):
    def test_multiple_failures_in_a_trigger(self):
        items = list(bugs.markers("a.tsv", 6,
            "Dead in the original (never true, line 7): empty set. "
            "Original bug (8): stale. Original bug, probably: wrong label.", "map.erm:4"))
        self.assertEqual([x.kind for x in items], ["dormant", "bug", "uncertain"])
        self.assertEqual([x.id for x in items], ["a.tsv:6", "a.tsv:6.2", "a.tsv:6.3"])
        self.assertEqual(items[1].text, "stale.")
        self.assertEqual(items[1].location, "map.erm:4 8")

    def test_next_source_line_has_its_own_number(self):
        items = list(bugs.markers("s", 14, "Original bug: read before setting. Original bug: stale.", limit=26))
        self.assertEqual([(i.id, i.text) for i in items], [("s:14", "read before setting.")])

    def test_a_valid_first_marker_cannot_hide_a_malformed_second_one(self):
        with self.assertRaisesRegex(ValueError, "malformed"):
            list(bugs.markers("s", 8, "Original bug: edge case. Original bug (12) also seen here."))

    def test_a_marker_can_wrap_between_lines(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            (root / "r.luau").write_text("-- Original\n-- bug (62): a previous roll survives.\n")
            with patch.object(bugs, "CODE", [(root, "*.luau", "--")]), patch.object(bugs, "ROOT", root / "era"):
                item, = bugs.comments()
            self.assertEqual(item.id, "r.luau:1")
            self.assertEqual(item.location, "62")

    def test_all_markers_have_distinct_locations(self):
        items = bugs.inventory()
        self.assertEqual(len(items), len({i.id for i in items}))
        self.assertTrue(any("es_hidden_enemies.luau:" in i.id for i in items))
        self.assertTrue(any(i.id.startswith("era/texts.py:") and "0x777030" in i.location for i in items))
        self.assertTrue(any("option 763 - hidden enemies.erm:53" in i.location for i in items))

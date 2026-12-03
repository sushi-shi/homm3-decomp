"""Stale claim fragments go whichever units an extraction was asked for."""
import tempfile
import unittest
from pathlib import Path

from homm3.retail_labels.source import prune_stale_fragments


class PruneStaleFragmentsTest(unittest.TestCase):
    def test_fragment_of_a_unit_that_left_the_manifest_is_deleted(self):
        with tempfile.TemporaryDirectory() as tmp:
            directory = Path(tmp)
            for stem in ("victor_lock3", "victor_locks", "gzfile"):
                (directory / f"{stem}.tsv").write_text("rva\tsize\n")
            (directory / "notes.txt").write_text("")
            pruned = prune_stale_fragments(directory, {"victor_lock3", "gzfile"})
            self.assertEqual(pruned, ["victor_locks"])
            self.assertEqual(sorted(p.name for p in directory.iterdir()),
                             ["gzfile.tsv", "notes.txt", "victor_lock3.tsv"])

    def test_missing_directory_prunes_nothing(self):
        with tempfile.TemporaryDirectory() as tmp:
            self.assertEqual(prune_stale_fragments(Path(tmp) / "claims", set()), [])


if __name__ == "__main__":
    unittest.main()

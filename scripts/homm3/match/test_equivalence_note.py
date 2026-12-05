"""The README's separate proven-equivalent count (never folded into exact)."""
import tempfile
import unittest
from pathlib import Path
from unittest import mock

from homm3.match import status


class Row:
    def __init__(self, maximum):
        self.max = maximum


class ProvenEquivalentNote(unittest.TestCase):
    def test_counts_only_current_non_exact_equivalent_rows_of_the_image(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / "config/matching").mkdir(parents=True)
            (root / "config/matching/equivalence.tsv").write_text(
                "# header\n"
                "image\tunit\tfunction\trva\tmax\tbase_hash\ttarget_hash\tprover\tverdict\n"
                "game\tu\tf\t0x1\t99.0\ta\tb\teq1\tequivalent\n"
                "game\tu\tg\t0x2\t99.0\ta\tb\teq1\tunknown\n"
                "game\tu\th\t0x3\t99.0\ta\tb\teq1\tequivalent\n"
                "h3maped\tu\tf\t0x1\t99.0\ta\tb\teq1\tequivalent\n")
            rows = {("u", "f"): Row(99.0), ("u", "g"): Row(98.0), ("u", "h"): Row(100.0)}
            with mock.patch.object(status.common, "HOMM3_DIR", root), \
                    mock.patch.dict("os.environ", {"HOMM3_IMAGE": "game"}):
                self.assertEqual(status.proven_equivalent_note(rows),
                                 "; 1 non-exact proven equivalent")


if __name__ == "__main__":
    unittest.main()

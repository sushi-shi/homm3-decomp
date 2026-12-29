"""Pin the release's handling of quotes before changing the Luau text tables."""

from pathlib import Path
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
import texts


class TextRecords(unittest.TestCase):
    def test_sentences_starting_with_a_quote(self):
        with tempfile.TemporaryDirectory() as work:
            path = Path(work) / "dialog.ert"
            path.write_bytes(b'1\t"Wait!" says the guard.\tDialogue\r\n'
                             b'2\t"A ""plain"" cell"\tEscapes\r\n'
                             b'3\tA "short" line.\r\n'
                             b'4\t"Well," she says, "go!"\r\n'
                             b'5\tMissing record delimiter')
            self.assertEqual(texts.strings(path), {
                1: '"Wait!" says the guard.',
                2: 'A "plain" cell',
                3: 'A "short" line.',
                4: '"Well," she says, "go!"',
            })

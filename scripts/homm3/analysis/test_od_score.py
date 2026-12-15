"""Tests for homm3.analysis.od_score: the /Od /ZI score and its ledger."""
import tempfile
import unittest
from pathlib import Path

from homm3.analysis import od_score

# push ebp; mov ebp, esp; call X; pop ebp; ret
CALL = bytes.fromhex("55 8b ec e8 00000000 5d c3")
# ... with a local spilled in between
SPILL = bytes.fromhex("55 8b ec 89 45 fc e8 00000000 5d c3")


class ScoreTests(unittest.TestCase):
    def test_oldnames_alias_can_be_named_from_either_caller(self):
        aliases = {"_chdir": "__chdir", "_lseek": "__lseek"}
        self.assertTrue(od_score.paired_alias("_chdir", "__chdir", aliases))
        self.assertTrue(od_score.paired_alias("__chdir", "_chdir", aliases))
        self.assertFalse(od_score.paired_alias("__lseek", "_chdir", aliases))
        self.assertFalse(od_score.paired_alias("__other", "_other", aliases))

    def test_equal_bytes_are_exact(self):
        s = od_score.score(CALL, CALL)
        self.assertTrue(s.exact)
        self.assertEqual(s.percent, 100.0)

    def test_an_extra_instruction_lowers_the_score(self):
        s = od_score.score(CALL, SPILL)
        self.assertFalse(s.exact)
        # 5 instructions of ours, 6 of theirs, 5 aligned
        self.assertAlmostEqual(s.percent, 100.0 * 10 / 11, places=4)

    def test_equal_bytes_calling_another_function_differ(self):
        same = lambda symbol, va: symbol == "f" and va == 0x1000
        s = od_score.score(CALL, CALL, same, {4: "g"}, {4: ("c", 0x1000)})
        self.assertFalse(s.exact)
        self.assertEqual(s.callees, 1)
        self.assertAlmostEqual(s.percent, 80.0)
        s = od_score.score(CALL, CALL, same, {4: "f"}, {4: ("c", 0x1000)})
        self.assertTrue(s.exact)

    def test_data_sites_are_not_callees(self):
        same = lambda symbol, va: False
        s = od_score.score(CALL, CALL, same, {4: "g"}, {4: ("d", 0x1000)})
        self.assertTrue(s.exact)

    def test_undecodable_tail_is_compared_in_pieces(self):
        table = CALL + bytes(8)
        self.assertEqual(od_score.instructions(bytes.fromhex("c3") + b"\xff\xff")[-1], (1, b"\xff\xff"))
        self.assertTrue(od_score.score(table, table).exact)


def row(unit, name, percent, state="paired", retail=None, exception=None):
    s = None if percent is None else od_score.Score(percent, percent == 100.0, 1, 1, 0)
    return od_score.Row(unit, name, state, None if percent is None else 0x401000, s,
                        "identical", retail, exception)


class LedgerTests(unittest.TestCase):
    def test_max_holds_for_an_unchanged_or_unknown_fingerprint(self):
        old = od_score.Banked("u", "f", 90.0, 95.0, 97.0, "-", "paired", "tokens1:a")
        new = od_score.advance(old, row("u", "f", 80.0), "tokens1:a")
        self.assertEqual((new.cur, new.max, new.hist), (80.0, 95.0, 97.0))
        new = od_score.advance(old, row("u", "f", 80.0), None)
        self.assertEqual(new.max, 95.0)

    def test_a_changed_fingerprint_resets_max_and_keeps_hist(self):
        old = od_score.Banked("u", "f", 90.0, 95.0, 97.0, "-", "paired", "tokens1:a")
        new = od_score.advance(old, row("u", "f", 80.0), "tokens1:b")
        self.assertEqual((new.cur, new.max, new.hist), (80.0, 80.0, 97.0))

    def test_unpaired_rows_bank_without_a_score(self):
        new = od_score.advance(None, row("u", "f", None, "unpaired"), None)
        self.assertEqual((new.cur, new.max, new.od_va), (None, 0.0, "-"))

    def test_a_unit_selection_keeps_the_other_units(self):
        previous = {("a", "f"): od_score.Banked("a", "f", 50.0, 50.0, 50.0, "-", "paired", None),
                    ("b", "g"): od_score.Banked("b", "g", 60.0, 60.0, 60.0, "-", "paired", None),
                    ("b", "gone"): od_score.Banked("b", "gone", 1.0, 1.0, 1.0, "-", "paired", None)}
        out = od_score.update_ledger(previous, [row("a", "f", 70.0), row("b", "g", 100.0)], {}, {"b"})
        self.assertEqual(out[("a", "f")].max, 50.0)
        self.assertEqual(out[("b", "g")].max, 100.0)
        self.assertNotIn(("b", "gone"), out)

    def test_the_ledger_round_trips(self):
        rows = od_score.update_ledger({}, [row("a", "f", 70.0), row("a", "h", None, "unpaired")],
                                      {("a", "f"): "tokens1:x"})
        text = od_score.format_ledger(rows)
        self.assertEqual(od_score.parse_ledger(text), rows)


class SummaryTests(unittest.TestCase):
    def test_exceptions_and_states_are_counted_apart(self):
        rows = {
            ("a", "exact"): od_score.Banked("a", "exact", 100.0, 100.0, 100.0, "-", "paired", None),
            ("a", "lead"): od_score.Banked("a", "lead", 90.0, 90.0, 90.0, "-", "paired", None),
            ("a", "twin"): od_score.Banked("a", "twin", 100.0, 100.0, 100.0, "-", "ambiguous", None),
            ("a", "none"): od_score.Banked("a", "none", None, 0.0, 0.0, "-", "unpaired", None),
            ("font", "glyph"): od_score.Banked("font", "glyph", 10.0, 10.0, 10.0, "-", "paired", None),
        }
        retail = {("a", "exact"): 100.0, ("a", "lead"): 100.0}
        s = od_score.summary(rows, {"unit:font": "Chinese glyphs"}, retail)
        self.assertEqual((s["functions"], s["scored"], s["exact"], s["unpaired"], s["ambiguous"]),
                         (4, 3, 2, 1, 1))
        self.assertEqual((s["exceptions"], s["both"], s["leads"], s["retail"]), (1, 1, 1, 2))
        self.assertIn("2 / 3 paired functions exact", od_score.summary_line(s))

    def test_an_exact_exception_counts_as_exact(self):
        rows = {
            ("font", "hunk"): od_score.Banked("font", "hunk", 100.0, 100.0, 100.0, "-", "paired", None),
            ("font", "glyph"): od_score.Banked("font", "glyph", 10.0, 10.0, 10.0, "-", "paired", None),
        }
        s = od_score.summary(rows, {"unit:font": "Chinese glyphs"}, {})
        self.assertEqual((s["exceptions"], s["exceptions_matched"], s["scored"], s["exact"]),
                         (1, 1, 1, 1))
        self.assertIn("reviewed SoD changes 1 (and 1 matched by version hunks)",
                      od_score.summary_line(s))

    def test_file_local_and_struct_names_find_their_retail_row(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "b.tsv"
            path.write_text("# header\nu\t?f@@YIXPAVmessage@@@Z\t99.0\t100.0\t100.0\t0x10\t-\n"
                            "u\t?s@@YIXXZ\t90.0\t95.0\t95.0\t0x20\t-\n")
            retail = od_score.retail_maxima(path)
        self.assertEqual(od_score.retail_of(retail, "u", "?f@@YIXPAUmessage@@@Z"), 100.0)
        self.assertEqual(od_score.retail_of(retail, "u", "?s@@YIXXZ@u"), 95.0)
        self.assertIsNone(od_score.retail_of(retail, "v", "?s@@YIXXZ"))

    def test_the_readme_block_follows_the_game_block(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "README.md"
            path.write_text("a\n<!-- match-score:start -->\nx\n<!-- match-score:end -->\nb\n")
            s = od_score.summary({}, {}, {})
            self.assertTrue(od_score.write_readme(s, path))
            text = path.read_text()
            self.assertLess(text.index(od_score.ANCHOR), text.index(od_score.START))
            self.assertFalse(od_score.write_readme(s, path))


class ExceptionTests(unittest.TestCase):
    def test_rows_need_a_reason(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "e.tsv"
            path.write_text("# symbol\treason\n?f@@YIXXZ\tSoD 3.1 lacks it\nunit:font\tglyphs\n")
            table = od_score.load_exceptions(path)
            self.assertEqual(od_score.exception_for(table, "x", "?f@@YIXXZ"), "SoD 3.1 lacks it")
            self.assertEqual(od_score.exception_for(table, "font", "?g@@YIXXZ"), "glyphs")
            path.write_text("?f@@YIXXZ\n")
            with self.assertRaises(SystemExit):
                od_score.load_exceptions(path)


if __name__ == "__main__":
    unittest.main()

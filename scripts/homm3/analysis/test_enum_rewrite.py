"""Enum rewriter: references are attributed to their block before an edit."""
from collections import Counter, defaultdict
import json
from pathlib import Path
import tempfile
import unittest

from homm3.analysis import constants
from homm3.analysis import enum_census as census
from homm3.analysis import enum_rewrite as rewrite

HEADER = """
enum EReply { REPLY_CLOSE = 0x7800, REPLY_CANCEL = 0x7801, REPLY_OK = 0x7802 };
class TShip { public: enum { CANCEL_ID = 0x7801, BUY_ID = 0x7802 }; int handler(); };
class TTavern { public: enum { HIRE_ID = 12, CANCEL_ID = 0x7800 }; int handler(); };
"""
SOURCE = """
VA(0x00401000, 0x10)
int TShip::handler()
{
    switch (m_code) { case CANCEL_ID: return 0; case BUY_ID: return 1; }
    return 2;
}

VA(0x00402000, 0x10)
int TTavern::handler()
{
    if (m_code == CANCEL_ID) return 0;   // CANCEL_ID in a comment stays
    return HIRE_ID;
}

VA(0x00403000, 0x10)
int town::main()
{
    if (g_reply == TShip::BUY_ID) return 1;
    return g_reply == TTavern::CANCEL_ID;
}

int loose() { return CANCEL_ID; }
"""


def _census(sources):
    raws = []
    for path, source in sources.items():
        raws.extend(constants.scan_source(source, path))
    constants.resolve(raws)
    entries = [constants.Entry(r.value if r.resolved else None, r.name, r.kind, "tree",
                               r.where, r.scope, " ".join(r.expression), r.block)
               for r in raws]
    return census.blocks_from_entries(entries)


class RewriteTests(unittest.TestCase):
    def setUp(self):
        self.sources = {"include/t.h": HEADER, "src/t.cpp": SOURCE}
        self.blocks = _census(self.sources)

    def specs(self):
        ship = rewrite.select_block(self.blocks, "TShip::")
        tavern = rewrite.select_block(self.blocks, "TTavern::")
        return [(ship, {"CANCEL_ID": "REPLY_CANCEL", "BUY_ID": "REPLY_OK"}),
                (tavern, {"CANCEL_ID": "REPLY_CLOSE"})]

    def test_one_name_in_two_classes_takes_each_class_value(self):
        edits = rewrite.collect(self.sources, self.blocks, self.specs())
        text = rewrite.apply_edits(SOURCE, [e for e in edits if e.path == "src/t.cpp"])
        self.assertIn("case REPLY_CANCEL: return 0; case REPLY_OK: return 1;", text)
        self.assertIn("if (m_code == REPLY_CLOSE) return 0;   // CANCEL_ID in a comment", text)
        self.assertIn("return HIRE_ID;", text)
        # The qualifier goes with the name.
        self.assertIn("g_reply == REPLY_OK) return 1;", text)
        self.assertIn("return g_reply == REPLY_CLOSE;", text)

    def test_unattributed_reference_is_reported_and_kept(self):
        edits = rewrite.collect(self.sources, self.blocks, self.specs())
        ambiguous = [e for e in edits if e.state == "AMBIGUOUS"]
        self.assertEqual([(e.old, e.va) for e in ambiguous], [("CANCEL_ID", None)])
        text = rewrite.apply_edits(SOURCE, [e for e in edits if e.path == "src/t.cpp"])
        self.assertIn("int loose() { return CANCEL_ID; }", text)

    def test_reference_in_a_function_below_its_max_is_blocked(self):
        with tempfile.TemporaryDirectory() as tmp:
            status = Path(tmp) / "sf.json"
            status.write_text(json.dumps([
                {"va": "0x00403000", "cur": 99.5, "max": 100.0},
                # CUR equal to MAX after rounding: a rename loses nothing.
                {"va": "0x00401000", "cur": 99.46355, "max": 99.4635},
                {"va": "0x00402000", "cur": None, "max": 100.0}]))
            blocked = rewrite.blocked_functions([status])
        self.assertEqual(set(blocked), {0x403000})
        edits = rewrite.collect(self.sources, self.blocks, self.specs(), blocked)
        states = Counter((e.va, e.state) for e in edits)
        self.assertEqual(states[(0x403000, "BLOCKED")], 2)
        self.assertEqual(states[(0x401000, "edit")], 2)
        text = rewrite.apply_edits(SOURCE, [e for e in edits if e.path == "src/t.cpp"])
        self.assertIn("g_reply == TShip::BUY_ID", text)

    def test_spec_and_block_selection(self):
        self.assertEqual(rewrite.parse_spec("a.h:E A=B C=x::D"), ("a.h:E", {"A": "B", "C": "x::D"}))
        with self.assertRaises(ValueError):
            rewrite.parse_spec("a.h:E")
        with self.assertRaises(ValueError):
            rewrite.select_block(self.blocks, "include/t.h")      # three blocks
        with self.assertRaises(ValueError):
            rewrite.collect(self.sources, self.blocks,
                            [(rewrite.select_block(self.blocks, "EReply"), {"NOPE": "X"})])

    def test_claim_spans(self):
        self.assertEqual([(va, first) for first, _, va in rewrite.claim_spans(SOURCE)],
                         [(0x401000, 2), (0x402000, 9), (0x403000, 16)])


if __name__ == "__main__":
    unittest.main()

import unittest

from homm3.cleanliness import claim_comments as cc

BAD = """int before;

VA(0x00597570, 0x75)
DC_ADDRESS(0x14ac3c, 0x4)
// The stub records no parameter names.
// Second line.
void VideoOpen(int id)
{
}
"""

GOOD = """int before;

// The stub records no parameter names.
// Second line.
VA(0x00597570, 0x75)
DC_ADDRESS(0x14ac3c, 0x4)
void VideoOpen(int id)
{
}
"""


class ClaimCommentsTest(unittest.TestCase):
    def test_comment_between_claims_and_definition_is_found(self):
        self.assertEqual(cc.findings(BAD), [(2, 4, 6)])

    def test_comment_above_the_claims_is_clean(self):
        self.assertEqual(cc.findings(GOOD), [])

    def test_fix_moves_the_run_above_the_claim_block(self):
        self.assertEqual(cc.fix(BAD), GOOD)
        self.assertEqual(cc.fix(GOOD), GOOD)

    def test_block_comment_counts(self):
        text = "VA(0x1, 0x2)\n/* why\n   it is */\nvoid f() {}\n"
        self.assertEqual(cc.findings(text), [(0, 1, 3)])
        self.assertEqual(cc.fix(text), "/* why\n   it is */\nVA(0x1, 0x2)\nvoid f() {}\n")

    def test_note_between_two_claims_describes_the_claim_under_it(self):
        text = ("VA(0x1, 0xa)\n// the second instance\nVA(0x2, 0xa)\n"
                "template <class T> void f() {}\n")
        self.assertEqual(cc.findings(text), [])

    def test_note_between_claims_does_not_hide_one_before_the_definition(self):
        text = ("VA(0x1, 0xa)\n// the second instance\nVA(0x2, 0xa)\n"
                "// misplaced\nvoid f() {}\n")
        self.assertEqual(cc.findings(text), [(0, 3, 4)])

    def test_trailing_comment_on_a_claim_line_is_clean(self):
        text = ("VA(0x1, 0xa)\nMAC_ADDRESS(0x2, 0x3) // MAC_ABSTRACTION_FROM(x): y\n"
                "void f() {}\n")
        self.assertEqual(cc.findings(text), [])

    def test_comment_then_blank_line_or_directive_is_not_a_definition(self):
        self.assertEqual(cc.findings("VA_COMPGEN(0x1, 0x2, K, o)\n// note\n\nint x;\n"), [])
        self.assertEqual(cc.findings("VA(0x1, 0x2)\n// note\n#if 0\nvoid f();\n#endif\n"), [])

    def test_indented_claims_in_a_class_body(self):
        text = "    VA(0x1, 0x2)\n    // note\n    void f() {}\n"
        self.assertEqual(cc.findings(text), [(0, 1, 2)])

    def test_macro_names_are_whole_words(self):
        self.assertEqual(cc.findings("VALIDATE(0x1, 0x2)\n// note\nvoid f() {}\n"), [])

    def test_gate_entry_reports_this_checkout_clean(self):
        self.assertEqual(cc.run_gate(), [])


if __name__ == "__main__":
    unittest.main()

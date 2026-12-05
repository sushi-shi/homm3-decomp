import unittest
from types import SimpleNamespace

from homm3.cleanliness import loc

MISC = "E:\\gamedcs\\misc.cpp"
TERRAIN = "E:\\gamedcs\\terrain.h"
MARK = "E:\\gamedcs\\pickanumber.h"
SPANS = {
    0x100: loc.Span(0x100, "misc.obj", "Random", MISC, 58, 10, (58, 60, 61, 67)),
    0x200: loc.Span(0x200, "misc.obj", "GenerateUniqueSystemID", MISC, 151, 17, (151, 167)),
    0x300: loc.Span(0x300, "misc.obj", "TPickANumber::MarkOut", MISC, 884, 7, (884, 890)),
    0x400: loc.Span(0x400, "misc.obj", "$E445", TERRAIN, 70, 1, (70,)),
    0x401: loc.Span(0x401, "army.obj", "$E445", TERRAIN, 70, 1, (70,)),
    0x500: loc.Span(0x500, "misc.obj", "SRand", MISC, 784, 8, (784, 791)),
}


def rewrite(text, path="src/Game/misc.cpp"):
    return loc.rewrite(text, path, SPANS)


class SpanTest(unittest.TestCase):
    def test_line_size_and_gaps(self):
        span = SPANS[0x100]
        self.assertEqual(span.last, 67)
        self.assertEqual(span.gaps, [(59, 59), (62, 66)])

    def test_source_names(self):
        self.assertEqual(loc.source_name("E:\\gamedcs\\h3\\x.cpp"), "h3/x.cpp")
        self.assertEqual(loc.source_name("..\\stlport\\stl_bvector.h"), "stlport/stl_bvector.h")
        self.assertEqual(loc.source_name("c:\\wcedreamcast\\inc\\x.h"), "x.h")

    def test_header_owner_gets_a_trailing_comment(self):
        self.assertEqual(loc.loc_text(SPANS[0x400], "src/Game/misc.cpp"), "DC_LOC(70, 1)  // terrain.h")
        self.assertEqual(loc.loc_text(SPANS[0x400], "include/Game/terrain.h"), "DC_LOC(70, 1)")
        self.assertEqual(loc.loc_text(SPANS[0x100], "src/Game/MISC.CPP"), "DC_LOC(58, 10)")


class InsertTest(unittest.TestCase):
    def test_inserts_as_the_block_last_line(self):
        text = "VA(0x0050b230, 0x28)\nDC_ADDRESS(0x100, 0x3c)\nMAC_ADDRESS(0x1, 0x6c)\nint Random();\n"
        new, report = rewrite(text)
        self.assertEqual(new, "VA(0x0050b230, 0x28)\nDC_ADDRESS(0x100, 0x3c)\n"
                              "MAC_ADDRESS(0x1, 0x6c)\nDC_LOC(58, 10)\nint Random();\n")
        self.assertEqual((report.claims, report.inserted), (1, 1))
        self.assertEqual(len(report.findings), 1)
        again, report = rewrite(new)
        self.assertEqual((again, report.findings), (new, []))

    def test_indentation_follows_the_claim(self):
        new, _ = rewrite("struct S {\n    DC_ADDRESS(0x500, 0x4)\n    void f() {}\n};\n")
        self.assertIn("\n    DC_ADDRESS(0x500, 0x4)\n    DC_LOC(784, 8)\n", new)

    def test_stale_and_misplaced_loc_are_rewritten(self):
        text = "DC_LOC(1, 1)\nDC_ADDRESS(0x100, 0x3c)\nDC_LOC(57, 10)\nint Random();\n"
        new, report = rewrite(text)
        self.assertEqual(new, "DC_ADDRESS(0x100, 0x3c)\nDC_LOC(58, 10)\nint Random();\n")
        self.assertEqual((report.updated, report.removed), (1, 1))

    def test_identical_positions_share_one_loc(self):
        text = "DC_ADDRESS(0x400, 0x28)\nDC_ADDRESS(0x401, 0x28)\nvoid f() {}\n"
        new, _ = rewrite(text, "include/Game/terrain.h")
        self.assertEqual(new, "DC_ADDRESS(0x400, 0x28)\nDC_ADDRESS(0x401, 0x28)\nDC_LOC(70, 1)\nvoid f() {}\n")

    def test_different_positions_each_get_one(self):
        text = "DC_ADDRESS(0x100, 0x3c)\nDC_ADDRESS(0x200, 0xb4)\nvoid f() {}\n"
        new, _ = rewrite(text)
        self.assertEqual(new, "DC_ADDRESS(0x100, 0x3c)\nDC_ADDRESS(0x200, 0xb4)\n"
                              "DC_LOC(58, 10)\nDC_LOC(151, 17)\nvoid f() {}\n")

    def test_loc_before_another_claim_moves_last(self):
        text = ("VA(0x0050b230, 0x28)\nDC_ADDRESS(0x100, 0x3c)\nDC_LOC(58, 10)\n"
                "MAC_ADDRESS(0x1, 0x6c)\nVA_AT(h3maped, 0x2, 0x3)\nint Random();\n")
        new, report = rewrite(text)
        self.assertEqual(new, "VA(0x0050b230, 0x28)\nDC_ADDRESS(0x100, 0x3c)\n"
                              "MAC_ADDRESS(0x1, 0x6c)\nVA_AT(h3maped, 0x2, 0x3)\nDC_LOC(58, 10)\n"
                              "int Random();\n")
        self.assertEqual(len(report.findings), 1)
        self.assertIn("last line", report.findings[0])
        self.assertEqual(rewrite(new)[1].findings, [])

    def test_note_comments_between_claims_stay_in_the_block(self):
        text = ("// first\nDC_ADDRESS(0x400, 0x28)\n// second emission\n"
                "DC_ADDRESS(0x401, 0x28)\nvoid f() {}\n")
        new, _ = rewrite(text, "include/Game/terrain.h")
        self.assertEqual(new, text.replace("void f", "DC_LOC(70, 1)\nvoid f"))

    def test_unknown_offset_and_comments_are_ignored(self):
        text = "// DC_ADDRESS(0x100, 0x3c)\nDC_ADDRESS(0x999, 0x4)\nvoid f() {}\n"
        self.assertEqual(rewrite(text)[0], text)


class CommentTest(unittest.TestCase):
    def test_bare_path_comment_is_replaced(self):
        text = "// E:\\gamedcs\\misc.cpp:151\nDC_ADDRESS(0x200, 0xb4)\nvoid GenerateUniqueSystemID()\n{\n}\n"
        new, report = rewrite(text)
        self.assertEqual(new, "DC_ADDRESS(0x200, 0xb4)\nDC_LOC(151, 17)\nvoid GenerateUniqueSystemID()\n{\n}\n")
        self.assertEqual(report.comments, {("path", "removed"): 1})

    def test_range_and_same_original_are_replaced(self):
        text = ("// E:\\gamedcs\\misc.cpp:58..67. Original: Random.\n"
                "DC_ADDRESS(0x100, 0x3c)\nint Random(int a, int b)\n{\n}\n")
        new, report = rewrite(text)
        self.assertEqual(new.splitlines()[0], "// Original: Random.")
        self.assertEqual(report.comments, {("path", "trimmed"): 1})

    def test_prose_is_kept_and_position_dropped(self):
        text = ("// E:\\gamedcs\\misc.cpp:151. Dreamcast proves the order.\n"
                "DC_ADDRESS(0x200, 0xb4)\nvoid GenerateUniqueSystemID();\n")
        self.assertEqual(rewrite(text)[0].splitlines()[0], "// Dreamcast proves the order.")

    def test_inseparable_or_other_positions_are_left(self):
        for comment in ("// E:\\gamedcs\\misc.cpp:151/152. Both bodies.",
                        "// E:\\gamedcs\\misc.cpp:150",
                        "// E:\\gamedcs\\misc.cpp:151, and the next one",
                        "// E:\\gamedcs\\other.cpp:151"):
            text = comment + "\nDC_ADDRESS(0x200, 0xb4)\nvoid GenerateUniqueSystemID();\n"
            new, report = rewrite(text)
            self.assertEqual(new.splitlines()[0], comment)
            self.assertEqual(report.comments, {("path", "left"): 1})

    def test_original_same_name_in_class_is_dropped(self):
        text = ("class TPickANumber {\n"
                "    // Original: TPickANumber::MarkOut; misc.cpp:884\n"
                "    DC_ADDRESS(0x300, 0x40)\n"
                "    void MarkOut(int n) {}\n};\n")
        new, report = rewrite(text)
        self.assertNotIn("Original", new)
        self.assertIn("    DC_ADDRESS(0x300, 0x40)\n    DC_LOC(884, 7)\n", new)
        self.assertEqual(report.comments, {("original", "removed"): 1})

    def test_original_qualified_definition_is_dropped(self):
        text = ("// Original: MarkOut; misc.cpp:884. Prose.\n"
                "DC_ADDRESS(0x300, 0x40)\nvoid TPickANumber::MarkOut(int n)\n{\n}\n")
        new, report = rewrite(text)
        self.assertEqual(new.splitlines()[0], "// Prose.")
        self.assertEqual(report.comments, {("original", "trimmed"): 1})

    def test_original_differing_name_is_kept(self):
        text = ("// Original: TPickANumber::MarkOut; misc.cpp:884\n"
                "DC_ADDRESS(0x300, 0x40)\nvoid TPickANumber::markOut(int n)\n{\n}\n")
        new, report = rewrite(text)
        self.assertEqual(new.splitlines()[0], "// Original: TPickANumber::MarkOut.")
        self.assertEqual(report.comments, {("original", "renamed"): 1})
        text = ("// Original: initialize_hero, misc.cpp:884.\n"
                "DC_ADDRESS(0x300, 0x40)\nvoid initializeHero()\n{\n}\n")
        self.assertEqual(rewrite(text)[0].splitlines()[0], "// Original: initialize_hero.")

    def test_member_original_drops_only_the_position(self):
        text = ("struct S {\n"
                "    // Original: m_UncompressedSize; resource.h:12\n"
                "    int m_uncompressedSize;\n"
                "    // Original: count; resource.h:13\n"
                "    int count;\n"
                "};\n")
        new, report = rewrite(text, "include/resource.h")
        self.assertEqual(new, "struct S {\n    // Original: m_UncompressedSize.\n"
                              "    int m_uncompressedSize;\n    int count;\n};\n")
        self.assertEqual(report.comments, {("declaration", "renamed"): 1,
                                           ("declaration", "removed"): 1})

    def test_unclaimed_function_keeps_its_position(self):
        text = "// Original: Foo; misc.cpp:12\nvoid foo()\n{\n}\n"
        self.assertEqual(rewrite(text)[0], text)


class SizeTest(unittest.TestCase):
    def test_statement_count(self):
        body = ["{}", "", ["decl", "x"], ["if", "", ["call", "f"], ["{}", "", ["return", ""],
                                                                      ["call", "g"]]],
                ["for", "", ["=", ""], ["<", ""], ["inc", ""], ["call", "h"]],
                ["switch", "", ["x", ""], ["{}", "", ["case", "", ["1", ""], ["break", ""]]]]]
        self.assertEqual(loc.statement_count(body), 8)

    def test_sizes_rank_by_distance_from_the_module_median(self):
        import tempfile
        from pathlib import Path
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            source = root / "misc.cpp"
            source.write_text(
                "DC_ADDRESS(0x100, 0x3c)\nint Random()\n{\n    return 1;\n}\n\n"
                "DC_ADDRESS(0x200, 0xb4)\nvoid GenerateUniqueSystemID()\n{\n    f();\n}\n\n"
                "DC_ADDRESS(0x500, 0x18)\nvoid SRand()\n{\n" + "    f();\n" * 6 + "}\n")
            functions = [
                SimpleNamespace(file="misc.cpp", line=2, end=5, body=["{}", "", ["return", ""]]),
                SimpleNamespace(file="misc.cpp", line=8, end=11, body=["{}", "", ["call", "f"]]),
                SimpleNamespace(file="misc.cpp", line=14, end=22,
                                body=["{}", "", *[["call", "f"]] * 6]),
            ]
            found = loc.sizes(root, spans=SPANS, functions=functions)
        # Ratios 10/3, 17/3 and 8/8 around a median of 10/3: SRand is the
        # outlier, a Dreamcast span far shorter than our body.
        self.assertEqual([s.span.name for s in found],
                         ["SRand", "GenerateUniqueSystemID", "Random"])
        top = found[0]
        self.assertEqual((top.lines, top.statements, top.flag), (8, 6, "dc-shorter"))
        self.assertEqual(found[1].flag, "")


class GapTest(unittest.TestCase):
    def test_dc_and_unclaimed_gaps(self):
        owners = {0x100: loc.Owner("src/Game/misc.cpp", 10, None),
                  0x300: loc.Owner("src/Game/misc.cpp", 40, None)}
        from pathlib import Path
        import tempfile
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / "src/Game").mkdir(parents=True)
            (root / "src/Game/misc.cpp").write_text("\n" * 60)
            found = loc.gaps(root, spans=SPANS, owners=owners, natives=False)
            everything = loc.gaps(root, spans=SPANS, owners=owners, natives=False,
                                  headers=True, include_all=True)
        dc = [(g.first, g.last) for g in found if g.kind == "dc" and g.source == "misc.cpp"]
        self.assertIn((68, 150), dc)
        self.assertNotIn((1, 57), dc)        # leading: includes, shown with --leading
        self.assertIn((1, 57), [(g.first, g.last) for g in everything if g.source == "misc.cpp"])
        self.assertIn("terrain.h", {g.source for g in everything})
        self.assertNotIn("terrain.h", {g.source for g in found})
        first = next(g for g in found if (g.first, g.last) == (68, 150))
        self.assertEqual((first.before.name, first.after.name),
                         ("Random", "GenerateUniqueSystemID"))
        unclaimed = [g for g in found if g.kind == "unclaimed"]
        self.assertEqual([[s.name for s in g.inside] for g in unclaimed],
                         [["GenerateUniqueSystemID"], ["SRand"]])
        self.assertTrue(found[0].lines >= found[1].lines or found[1].leading)


if __name__ == "__main__":
    unittest.main()


class StubMarkerTest(unittest.TestCase):
    def test_a_dreamcast_stub_is_marked(self):
        stub = loc.Span(0x10dc, "adventuremapwindow.obj", "TAdventureMapWindow::DoHeroKnob",
                        "E:\\gamedcs\\adventuremapwindow.cpp", 805, 2, (805, 806), stub=True)
        self.assertEqual(loc.loc_text(stub, "src/Game/adventuremapwindow.cpp"),
                         "DC_LOC(805, 2)  // DC stub")

    def test_a_stub_in_another_file_names_both(self):
        stub = loc.Span(0x10, "army.obj", "f", "E:\\gamedcs\\terrain.h", 70, 1, (70,), stub=True)
        self.assertEqual(loc.loc_text(stub, "src/Game/army.cpp"),
                         "DC_LOC(70, 1)  // terrain.h, DC stub")

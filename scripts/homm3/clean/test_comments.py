"""Which comments the clean tree keeps: units, the rule table, rendering and
the fall-through markers."""
import collections
import unittest

from homm3.clean import comments, fallthrough, source


def units(text):
    return comments.find_units(text)


def decide(text, keep_offsets=False):
    """The decision on the first comment unit of `text`."""
    return comments.classify(units(text)[0], keep_offsets)


def cleaned(text, keep_offsets=False):
    policy = source.CommentPolicy(keep_offsets=keep_offsets)
    return source.clean_text(text, "test.cpp", collections.Counter(), policy)


class UnitTest(unittest.TestCase):
    def test_runs_trailing_and_blocks(self):
        text = ("// one\n// two\n\n// three\nint x; // tail\n       // more\n"
                "int y; /* block */\n/* own\n line */\nf(/* arg */ 1);\n")
        found = units(text)
        self.assertEqual([u.kind for u in found],
                         ["run", "run", "trailing", "trailing", "block", "inline-block"])
        self.assertEqual(found[0].lines, [" one", " two"])
        self.assertEqual(found[2].text, "tail more")
        self.assertEqual(found[2].before, "int x;")

    def test_trailing_absorbs_only_aligned_lines(self):
        found = units("int x; // tail\n// next\n")
        self.assertEqual([u.text for u in found], ["tail", "next"])


class KeepTest(unittest.TestCase):
    def test_explanation_and_tag(self):
        d = decide("// Picks a spell among the available ones.\nint f();\n")
        self.assertEqual((d.action, d.category), ("keep", "explanation"))
        self.assertEqual(decide("    // Fortress\n    {1, 2},\n").category, "tag")
        self.assertEqual(decide('// editor.txt "View Menu"\nenum E {};\n').action, "keep")

    def test_retail_bug_keeps_the_note_without_its_evidence(self):
        d = decide("// Retail bug: sw is passed as the source x (retail 0x47d0e6). "
                   "DC 5012 retains it.\nf();\n")
        self.assertEqual((d.action, d.category), ("rewrite", "retail bug"))
        self.assertEqual(d.text, "Retail bug: sw is passed as the source x.")

    def test_unused_code_keeps_its_reason(self):
        d = decide("// Dead in retail (never read; SoD 3.1 /Od 0x6512f0, unconfirmed in\n"
                   "// Complete): a flag cleared here that nothing reads (name not recovered).\n"
                   "int x;\n")
        self.assertEqual((d.action, d.category), ("rewrite", "dead in retail"))
        self.assertEqual(d.text, "Never read. A flag cleared here that nothing reads.")

    def test_dead_code_heading_outlives_a_dense_paragraph(self):
        d = decide("// Dreamcast reads it at 0x19c5f0. Dead in retail (SoD 3.1 /Od 0x495750):\n"
                   "// the unread palette pointer. The early return is /Od's form.\nint x;\n")
        self.assertEqual(d.text, "Unused. The unread palette pointer.")

    def test_history_stays_in_the_annotated_source(self):
        text = ("// Combat can resume after the warning.\n"
                "// SoD 3.1 (replaced in Complete): /Od 0x63a070 tests the result\n"
                "// and returns false. The window stays open.\n"
                "//\n"
                "// Retail bug: A tie leaves the text unchanged.\nint x;\n")
        self.assertEqual(cleaned(text), "// Combat can resume after the warning.\n//\n"
                         "// Retail bug: A tie leaves the text unchanged.\nint x;\n")
        self.assertEqual(cleaned("// SoD 3.1 (replaced in Complete): a test.\nint x;\n"),
                         "int x;\n")

    def test_drawings_keep_their_spacing_and_game_percentages(self):
        diagram = ("// Compare z first. A 25% chance applies on this level.\n"
                   "//\n"
                   "//     A --+      #  #  .\n"
                   "//         |      .  @  .\n"
                   "//         v      .  .  #\n")
        self.assertEqual(cleaned(diagram + "//\n// Evidence: SoD 3.1 0x412000.\nint x;\n"),
                         diagram + "int x;\n")

    def test_match_scores_in_game_prose(self):
        for evidence in ("This form drops the load 100 -> 96.47%.",
                         "Both readings move the format (97.7%).",
                         "The other choice gives 98.87/98.96."):
            with self.subTest(evidence=evidence):
                self.assertEqual(cleaned("// The hero has a 12.5% chance to flee. "
                                         + evidence + "\nint x;\n"),
                                 "// The hero has a 12.5% chance to flee.\nint x;\n")

    def test_lever_paragraph_is_dropped_from_its_marker(self):
        d = decide("// The bit is read through the shared byte. FLAGGED FOR CLEANUP\n"
                   "// (accepted for 100%): the return type is fitted. The bare read keeps\n"
                   "// it exact.\n//\n// The flood marks every cell once.\nint x;\n")
        self.assertEqual(" ".join(d.text.split()),
                         "The bit is read through the shared byte. The flood marks every "
                         "cell once.")

    def test_evidence_paragraph_is_dropped(self):
        d = decide("// The flood marks every cell once.\n//\n// Evidence: the game keeps\n"
                   "// the order.\nint x;\n")
        self.assertEqual(" ".join(d.text.split()), "The flood marks every cell once.")

    def test_docs_paths_are_pruned(self):
        d = decide("// Id 1 is unused. Diagrams: docs/reference/rmg-terrain-shapes.md\n"
                   "// The basic blend shapes as their main rules find them.\nint x;\n")
        self.assertEqual(" ".join(d.text.split()),
                         "Id 1 is unused. The basic blend shapes as their main rules find them.")

    def test_original_spelling_evidence_is_dropped(self):
        d = decide("// Original: TAdvMenu::SetAdvWinButtonPalette. Mac receives id and\n"
                   "// player and loads the window through gpAdvManager.\nint x;\n")
        self.assertEqual(d.action, "drop")

    def test_match_outcomes_are_process(self):
        for text in ("Exact in both images.", "A by-value getBounds() is flat.",
                     "The setters lower six functions.",
                     "This factory reproduces all 83 bytes.",
                     "HD Android names the allocator."):
            with self.subTest(text=text):
                self.assertIsNotNone(comments.evidence(text))
        for text in ("The adventure window's own flat sleep.",
                     "The hero keeps the exact tile he stood on."):
            with self.subTest(text=text):
                self.assertIsNone(comments.evidence(text))

    def test_od_is_a_compiler_switch(self):
        self.assertEqual(comments.evidence("Written as the /Od SoD 3.1 game has it."),
                         "compiler")

    def test_fall_through_is_normalized(self):
        self.assertEqual(decide("    // fall through\n    case 2:\n").action, "keep")
        d = decide("        /* FALLS THROUGH into ADV_COMMAND_WALK_ROUTE - retail's own */\n")
        self.assertEqual((d.action, d.category, d.text), ("rewrite", "fall through",
                                                          "fall through"))
        d = decide("    // Falls through: the guard then answers as its gate.\n")
        self.assertEqual(d.text, "fall through: the guard then answers as its gate.")

    def test_closers_licence_and_separators(self):
        self.assertEqual(decide("}  // namespace\n").category, "namespace closer")
        self.assertEqual(decide("#endif // HOMM3_CASTLE_H\n").category, "directive closer")
        self.assertEqual(decide("// Copyright (C) 1999 RAD Game Tools\n").category, "licence")
        self.assertEqual(decide("// ------------------------------\n").category, "separator")

    def test_device_context_is_not_dreamcast(self):
        self.assertEqual(decide("// Blits the back buffer to the DC through a memory DC.\n").action,
                         "keep")
        self.assertEqual(decide("// The DC names this helper.\n").action, "drop")


class EvidenceTest(unittest.TestCase):
    # One fixture per evidence rule: the first rule each sentence hits.
    FIXTURES = {
        "address": "0x4d1230 tests the flag.",
        "offset": "The flag sits at +0x2c in the record.",
        "dc-path": "E:\\gamedcs\\army.cpp",
        "source-line": "The loop is army.cpp:4864 in the original file.",
        "dreamcast": "Dreamcast names the four war machines.",
        "mac": "Mac keeps the helper as a call.",
        "loki": "Loki's port reports the missing file.",
        "retail": "Retail tests the byte count before loading.",
        "build-variant": "Complete-only group fit predicate.",
        "compiler": "VC6 schedules the store first.",
        "linker": "COMDAT pairing: vector<int>::insert.",
        "inline": "Inlined twice in the town gate's statement pair.",
        "register": "The count arrives in ECX.",
        "score": "Reordering the tests scores 97.8723%.",
        "process": "Failed probe: two named fields keep the branch.",
        "native-name": "Original ?Turn@@QAAX_N@Z.",
        "annotation": "The VA belongs to the next body.",
    }

    def test_every_rule_has_a_fixture(self):
        self.assertEqual(set(self.FIXTURES), {name for name, _p, _f in comments.EVIDENCE_TABLE})

    def test_fixtures(self):
        for rule, text in self.FIXTURES.items():
            with self.subTest(rule=rule):
                self.assertEqual(comments.evidence(text), rule)
                d = decide(f"// {text}\nint x;\n")
                self.assertEqual(d.action, "drop")

    def test_game_words_are_not_evidence(self):
        for text in ("The hero's native terrain gives a speed bonus.",
                     "The expansion neutrals follow Conflux.",
                     "A placeholder names its hero, or only a power rank.",
                     "Score columns for the high-score table.",
                     "The scenario prologue stores its own music selection.",
                     "Campaign victory triggers a save before the epilogue.",
                     "The claimed town and its old owner are recorded.",
                     "Both mine and town claims store the old owner.",
                     "Claim a free or expendable slot on one side.",
                     "The initial movement budget includes an extra 1000 points.",
                     "The AI keeps a resource budget for each player.",
                     "Neutral towns keep their garrison."):
            with self.subTest(text=text):
                self.assertIsNone(comments.evidence(text))


    def test_compiler_and_claim_contexts_still_drop(self):
        for text in ("The function prologue saves the arguments.",
                     "The shared epilogue pops the result.",
                     "The claimed extent runs past this return.",
                     "The inline budget changes with the include order."):
            with self.subTest(text=text):
                self.assertEqual(decide(f"// {text}\nint x;\n").action, "drop")


class MixedTest(unittest.TestCase):
    def check(self, text, kept):
        d = decide(text)
        self.assertEqual(d.action, "rewrite", d.pieces)
        self.assertEqual(d.text, kept)

    def test_sentences(self):
        self.check("// The two remote combat-control player positions. Dreamcast publishes the "
                   "array name.\nint x;\n", "The two remote combat-control player positions.")

    def test_parenthetical_and_address_phrase(self):
        self.check("// A new cell is plain water (h3maped 0x4395c8 stores the word 8).\n",
                   "A new cell is plain water.")
        self.check("// The four installed-game feature masks at 0x699240.\n",
                   "The four installed-game feature masks.")

    def test_trailing_and_leading_phrases(self):
        self.check("// Placement modes outside 0..3 leave the coordinates unassigned, as in DC "
                   "0x44d0c and Mac 0x4a570.\n",
                   "Placement modes outside 0..3 leave the coordinates unassigned.")
        self.check("// Inlined into every CreateWin: push the widget onto the window's vector.\n",
                   "Push the widget onto the window's vector.")

    def test_evidence_adjective(self):
        self.check("// The retail artslots.txt table: nineteen display names.\n",
                   "The artslots.txt table: nineteen display names.")

    def test_clause_after_evidence_and_continuation(self):
        self.check("// The idle frame. DC records it; the hero uses it. Both expand.\n",
                   "The idle frame.")
        self.check("// Kept local. Keep the canonical helper here.\n", "Kept local.")

    def test_dense_unit_keeps_its_lead(self):
        self.check("// E:\\gamedcs\\kb.cpp:4102 The victory screen. DC 4123 records the score. "
                   "Mac 0xd5290 tests it. Later arms reload it.\n", "The victory screen.")

    def test_colon_introducing_evidence(self):
        self.check("// The eighteen combat hero animations, indexed [townType][sex]: DC's "
                   "?sCmbtHero@combatManager@@0QAY01$$CBUSCmbtHero@1@A is a [][2] table.\n",
                   "The eighteen combat hero animations, indexed [townType][sex].")

    def test_dense_paragraph_after_an_offset_note(self):
        self.check("    // +0x47a. AI_value_of_combat (0x42730f) reads this as a float and uses "
                   "it as the side's combat modifier. DC-attested accessor name: get_aggression.\n"
                   "    float aggression;\n",
                   "AI_value_of_combat reads this as a float and uses it as the side's combat "
                   "modifier.")

    def test_dense_rule_is_per_paragraph(self):
        d = decide("// The fort page. Mac 0x1234567 keeps it. DC 7354 too.\n//\n"
                   "// Each row is a dwelling, its creature and its growth.\nint x;\n")
        self.assertEqual(" ".join(d.text.split()),
                         "The fort page. Each row is a dwelling, its creature and its growth.")

    def test_layout_diagrams_keep_their_coordinates(self):
        for diagram in (
            "// player    AI      contents\n// +0x108    +0x18   production\n"
            "// +0x128    +0x38   values\n",
            "// +0x1f6a0  +----------------------+ 0x1cc\n//           | setup options        |\n"
            "// +0x1f86c  +----------------------+\n",
            "//       x=23\n//        +-------------------------+\n"
            "// y=25   | row 0   IDs 200..399    |\n//        +-------------------------+\n",
            "//   0..12    color and hero IDs\n// 126..141   visit flags\n"
            "// 142        placement help\n// 143..144   artifact offers\n",
            "// Byte offsets\n//   +0x18           +0x34\n//   [ skill slots ] | [ towns ]\n"
            "//             ^        ^\n//            -1        0\n",
        ):
            with self.subTest(diagram=diagram):
                source = diagram + "//\n// Evidence: Copy at 0x58f750.\nint x;\n"
                self.assertEqual(cleaned(source), diagram + "int x;\n")

    def test_address_table_is_still_evidence(self):
        text = "// +0x18    0x45f880\n// +0x34    0x58f750\nint x;\n"
        self.assertEqual(cleaned(text), "int x;\n")

    def test_hex_dump_rows(self):
        d = decide("// The rows of the base class's table:\n//     0056cbe0 004ec560 00617d9a\n"
                   "//     0056cd00 0056ce50\n")
        self.assertEqual(d.text, "The rows of the base class's table:")
        self.assertEqual([p.rule for p in d.pieces if not p.keep], ["address", "address"])

    def test_stub_and_orphan(self):
        d = decide("// CampaignEditor.rc - the retail h3ccmped.exe resources as source.\n")
        self.assertEqual(d.action, "drop")


class OffsetTest(unittest.TestCase):
    def test_offset_tags(self):
        self.assertEqual(decide("    int m_y; // +0x0c\n").action, "drop")
        self.assertEqual(decide("    int m_y; // +0x0c\n", keep_offsets=True).action, "keep")
        self.assertEqual(decide("    virtual void f(); // slot 6\n").category, "offset tag")
        self.assertEqual(decide("    int m_y; // 0x0c\n").category, "offset tag")
        d = decide("    int m_x; // +0x24, defaults to gold (6)\n")
        self.assertEqual(d.text, "defaults to gold (6)")
        d = decide("    int m_x; // +0x24, defaults to gold (6)\n", keep_offsets=True)
        self.assertEqual(d.text, "+0x24: defaults to gold (6)")


class ContextTest(unittest.TestCase):
    def test_annotation_trailer_and_directive_interior(self):
        self.assertEqual(decide("MAC_ADDRESS(0x1, 0x2)  // switch ids\n").category,
                         "annotation trailer")
        self.assertEqual(decide("    DC_LOC(70, 1)  // terrain.h\n").category, "annotation trailer")
        self.assertEqual(decide("#define A 1 /* one\ntwo */ + 2\n").category, "inside a directive")
        self.assertEqual(decide("x; // hidden \\\nreturn 1;\n").category, "continued line comment")


class RenderTest(unittest.TestCase):
    def test_rewrap_keeps_indent_and_width(self):
        text = ("    // The hero's portrait index into the portrait table (retail 0x4d1230 reads it\n"
                "    // through the traits); the two id spaces are the same.\n    int p;\n")
        out = cleaned(text)
        self.assertEqual(out, "    // The hero's portrait index into the portrait table; the two id "
                              "spaces are\n    // the same.\n    int p;\n")

    def test_kept_paragraphs_stay_verbatim(self):
        text = ("// First   paragraph, kept as written.\n//\n// DC 0x1234 proves it.\n//\n"
                "// Third paragraph.\nint x;\n")
        self.assertEqual(cleaned(text), "// First   paragraph, kept as written.\n//\n"
                                        "// Third paragraph.\nint x;\n")

    def test_dropped_inline_comment_leaves_no_gap_before_punctuation(self):
        self.assertEqual(cleaned("f(static_cast<E>(s) /* HOMM3_ENUM_CAST_REVISION_BOUNDARY */, 1);\n"),
                         "f(static_cast<E>(s), 1);\n")

    def test_trailing_rewrite_is_one_line(self):
        self.assertEqual(cleaned("int m; // +0x60  cleared by the constructor\n"),
                         "int m; // cleared by the constructor\n")

    def test_rewritten_comments_are_a_fixed_point(self):
        text = ("// The layout pass (DC font.cpp:302). Retail bug: two of the bearing\n"
                "// adjustments read the signed char (retail 0x4b4f5a).\nvoid f();\n")
        out = cleaned(text)
        self.assertEqual(source.residue_in_text(out), {})


class FallThroughTest(unittest.TestCase):
    def test_marks_falling_arms_only(self):
        text = ("void g(int x) {\n    switch (x) {\n    case 0:\n    case 1:\n        a();\n"
                "    case 2:\n        b();\n        break;\n    case 3:\n        if (x) return;\n"
                "        else c();\n    case 4:\n        if (x) return; else return;\n"
                "    case 5:\n        {\n            d();\n            break;\n        }\n"
                "    case 6:\n        e();\n        // fall through\n    case 7:\n"
                "        for (;;) { }\n    case 8:\n        f();\n    default:\n        z();\n"
                "    }\n}\n")
        out, added = fallthrough.mark(text)
        self.assertEqual(added, 3)
        self.assertIn("        a();\n        // fall through\n    case 2:", out)
        self.assertIn("        else c();\n        // fall through\n    case 4:", out)
        self.assertIn("        f();\n        // fall through\n    default:", out)
        self.assertNotIn("{ }\n        // fall through", out)

    def test_marker_takes_the_statement_indent(self):
        text = "switch (k) {\ncase 1:\n    if (k != 27)\n        break;\ncase 2:\n    b();\n}\n"
        self.assertIn("        break;\n    // fall through\ncase 2:", fallthrough.mark(text)[0])

    def test_labeled_block_and_exhaustive_nested_switch(self):
        text = ("switch (x) {\ncase 1:\nhere: {\n    a();\n    break;\n}\ncase 2:\n"
                "    switch (y) {\n    case 1: return 1;\n    default: return 0;\n    }\n"
                "case 3:\n    b();\n}\n")
        self.assertEqual(fallthrough.mark(text)[1], 0)

    def test_existing_comment_and_shared_lines(self):
        text = ("switch (x) {\ncase 1:\n    a(); // falls through\ncase 2:\n    b(); case 3:\n"
                "    c();\n}\n")
        self.assertEqual(fallthrough.mark(text), (text, 0))

    def test_directives_leave_a_switch_alone(self):
        text = "switch (x) {\ncase 1:\n    a();\n#ifdef _WIN32\n    b();\n#endif\ncase 2:\n}\n"
        self.assertEqual(fallthrough.mark(text)[1], 0)

    def test_nested_switch_completes(self):
        text = ("switch (x) {\ncase 1:\n    switch (y) {\n    case 1:\n        return;\n"
                "    }\ncase 2:\n    break;\n}\n")
        out, added = fallthrough.mark(text)
        self.assertEqual(added, 1)
        self.assertIn("    }\n    // fall through\ncase 2:", out)

    def test_marker_joins_the_arms_own_comment(self):
        out = cleaned("switch (x) {\ncase 1:\n    a();\n    // The right-click arm shares the tail.\n"
                      "case 2:\n    b();\n}\n")
        self.assertIn("    a();\n    // fall through: the right-click arm shares the tail.\ncase 2:",
                      out)
        text = "switch (x) {\ncase 1:\n    a();\n    // Without a colour the run falls through.\n"
        self.assertEqual(fallthrough.mark(text + "case 2:\n    b();\n}\n")[1], 0)

    def test_clean_text_adds_the_marker(self):
        counts = collections.Counter()
        out = source.clean_text("switch (x) {\ncase 1:\n    a(); // DC 0x1234\ncase 2:\n"
                                "    b();\n}\n", "test.cpp", counts)
        self.assertEqual(out, "switch (x) {\ncase 1:\n    a();\n    // fall through\ncase 2:\n"
                              "    b();\n}\n")
        self.assertEqual(counts["// fall through (added)"], 1)


if __name__ == "__main__":
    unittest.main()

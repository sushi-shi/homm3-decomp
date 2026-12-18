"""Tests for homm3.analysis.emission_order: the emission model and its readers."""
from __future__ import annotations

import tempfile
import unittest
from pathlib import Path

from homm3.analysis import emission_order as eo


def body(name, index, linkage="external", line=0, refs=(), file="game/a.cpp", qualified=""):
    return eo.Body(name, index, linkage, file, line, tuple(refs), False, qualified or name)


def keys(bodies):
    return {b.name: (1, b.line, 0) for b in bodies}


class Simulate(unittest.TestCase):
    def test_ordinary_functions_come_out_in_source_order(self):
        bodies = [body("b", 0, line=20), body("a", 1, line=10)]
        self.assertEqual(eo.simulate(bodies, keys(bodies)), ["a", "b"])

    def test_static_defined_ahead_of_its_user_follows_the_user(self):
        # static helper at 10, caller at 30, next ordinary function at 40
        bodies = [body("helper", 0, "static", 10), body("caller", 1, line=30, refs=["helper"]),
                  body("next", 2, line=40)]
        self.assertEqual(eo.simulate(bodies, keys(bodies)), ["caller", "helper", "next"])

    def test_static_defined_behind_the_next_function_stays_at_its_place(self):
        bodies = [body("caller", 0, line=10, refs=["helper"]), body("next", 1, line=20),
                  body("helper", 2, "static", 30)]
        self.assertEqual(eo.simulate(bodies, keys(bodies)), ["caller", "next", "helper"])

    def test_helpers_of_one_user_come_out_lowest_place_first_nested_ones_when_needed(self):
        # ai_player: AI_choose_destination needs find_all_destinations, which
        # needs mark_destinations, defined first
        bodies = [body("mark", 0, "static", 10), body("find", 1, "static", 30, refs=["mark"]),
                  body("strategic", 2, "static", 40),
                  body("choose", 3, line=50, refs=["find", "strategic"])]
        self.assertEqual(eo.simulate(bodies, keys(bodies)), ["choose", "find", "mark", "strategic"])

    def test_unreferenced_inline_bodies_are_not_needed(self):
        bodies = [body("f", 0, line=10), body("inline", 1, "inline", 5)]
        order = eo.simulate(bodies, keys(bodies))
        self.assertEqual(order[0], "f")


class Comparisons(unittest.TestCase):
    def test_later_definition_can_expand_at_all_calls(self):
        # The unoptimized helper follows its caller in either source
        # order. A fully expanded call has no optimized placement to test.
        unit = eo.UnitOrder.__new__(eo.UnitOrder)
        unit.own = "game/a.cpp"
        unit.od = [body("caller", 0, line=20, refs=["helper"]),
                   body("helper", 1, "static", 10), body("next", 2, line=30)]
        unit.rt = [body("caller", 0, line=20), body("next", 1, line=30)]
        unit.keys, unit.rkeys = keys(unit.od), keys(unit.rt)
        unit.sod = {"caller": 1, "helper": 2, "next": 3}
        unit.complete = {"caller": 1, "next": 2}
        unit.claims = {10: eo.Claims(10, dc_line=25), 20: eo.Claims(20, dc_line=20),
                       30: eo.Claims(30, dc_line=30)}
        unit._misplaced_cache = {}
        rows, _ = eo.check(unit)
        helper = next(r for r in rows if r.name == "helper")
        self.assertEqual(helper.hypothesis, "SoD fits")
        self.assertEqual(helper.verdict, "restore")

    def test_rising_and_successors(self):
        self.assertEqual(eo.rising([1, 5, 2, 3]), {0, 2, 3})
        native = {"a": 1, "b": 2, "c": 3}
        self.assertEqual(eo.successors(["a", "b", "c"], native), (2, 2))
        self.assertEqual(eo.successors(["b", "a", "c"], native), (0, 2))

    def test_names_join_across_calling_conventions_and_unit_suffixes(self):
        self.assertEqual(eo.name_key("?f@@YAXH@Z"), eo.name_key("?f@@YIXH@Z"))
        self.assertEqual(eo.name_key("?f@@YIXH@Z@ai_player"), eo.name_key("?f@@YAXH@Z"))

    def test_template_members_are_told_from_template_parameter_types(self):
        self.assertTrue(eo.is_template("std::vector<int>::insert"))
        self.assertFalse(eo.is_template("find_all_destinations"))
        self.assertFalse(eo.is_template("type_point::operator<"))
        self.assertFalse(eo.is_template("textWidget::operator<<"))


class Sources(unittest.TestCase):
    def test_claim_blocks_key_the_definition_by_its_opening_brace(self):
        text = ("// comment\n"
                "VA(0x00401000, 0x10)\n"
                "MAC_ADDRESS(0x02ae28, 0x1d0)\n"
                "DC_LOC(97, 30)\n"
                "static long f(int a,\n"
                "              int b)\n"
                "{\n"
                "}\n"
                "DC_LOC(12, 3)  // other.cpp\n"
                "void g() {}\n")
        blocks = eo.claim_blocks(text)
        self.assertEqual(sorted(blocks), [7, 10])
        self.assertEqual((blocks[7].va, blocks[7].mac, blocks[7].dc_line), (0x401000, 0x2ae28, 97))
        self.assertEqual(blocks[10].dc_file, "other.cpp")

    def test_reading_order_expands_includes_at_first_inclusion(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / "a.h").write_text('#include "b.h"\ninline int a() { return 0; }\n')
            (root / "b.h").write_text("inline int b() { return 1; }\n")
            (root / "unit.cpp").write_text('#include "a.h"\n#include "b.h"\nint f() { return a(); }\n')
            reading = eo.Reading(root / "unit.cpp", [root])
            b = reading.position(eo.file_key(str(root / "b.h")), 1)
            a = reading.position(eo.file_key(str(root / "a.h")), 2)
            f = reading.position(eo.file_key(str(root / "unit.cpp")), 3)
            self.assertLess(b, a)
            self.assertLess(a, f)

    def test_function_templates_and_class_ends_are_read_from_the_declarator(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / "unit.cpp").write_text(
                "template <class T>\n"
                "inline const T& pick(const T& a)\n"
                "{\n"
                "    return a;\n"
                "}\n"
                "class Edit : public Base {\n"
                "public:\n"
                "    Edit()\n"
                "    {\n"
                "    }\n"
                "};\n")
            reading = eo.Reading(root / "unit.cpp", [root])
            key = eo.file_key(str(root / "unit.cpp"))
            self.assertTrue(reading.function_template(key, 3))
            self.assertFalse(reading.function_template(key, 9))
            self.assertEqual(reading.class_end(key, 9, "Edit"), 11)

    def test_a_deleting_destructor_is_written_at_the_end_of_an_inline_constructors_class(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / "unit.cpp").write_text(
                "class Edit {\n"                      # 1
                "public:\n"
                "    Edit() { }\n"                    # 3: inline constructor
                "    virtual void key() { }\n"        # 4: inline virtual
                "};\n"                                # 5: deleting destructor written
                "void window()\n"
                "{\n"                                 # 7
                "}\n")
            reading = eo.Reading(root / "unit.cpp", [root])
            file = eo.file_key(str(root / "unit.cpp"))
            bodies = [body("?window@@YAXXZ", 0, line=7, refs=["??0Edit@@QAE@XZ"], file=file),
                      body("??0Edit@@QAE@XZ", 1, "inline", 3,
                           refs=["??_GEdit@@UAEPAXI@Z", "?key@Edit@@UAEXXZ"], file=file),
                      body("?key@Edit@@UAEXXZ", 2, "inline", 4, file=file),
                      body("??_GEdit@@UAEPAXI@Z", 3, "inline", 0, file=file)]
            order = eo.simulate(bodies, eo.keys_for(bodies, reading))
            self.assertEqual(order, ["?window@@YAXXZ", "??0Edit@@QAE@XZ", "?key@Edit@@UAEXXZ",
                                     "??_GEdit@@UAEPAXI@Z"])


if __name__ == "__main__":
    unittest.main()


class Document(unittest.TestCase):
    def test_ownership_order_leads_are_listed_with_their_reviewed_verdict(self):
        leads = [dict(file="src/Game/mapcell.cpp", line="3371", function="NewfullMap::readSeerData",
                      dc_line="2124", preceding="NewfullMap::loadMonsterData",
                      preceding_dc_line="2768")]
        text = eo.render([], {}, leads)
        self.assertIn("## Header and inline bodies against Dreamcast's line order", text)
        self.assertIn("| src/Game/mapcell.cpp | NewfullMap::readSeerData | 3371 | 2124 "
                      "| NewfullMap::loadMonsterData (2768) | **open** |", text)
        notes = {("src/Game/mapcell.cpp", "NewfullMap::readSeerData"):
                 ("disagreement", "SoD emits it behind loadMonsterData")}
        self.assertIn("**disagreement**: SoD emits it behind loadMonsterData", eo.render([], notes, leads))
        self.assertIn("None in the last build", eo.render([], {}, []))

    def test_order_leads_read_from_the_gate_report(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "leads.tsv"
            self.assertEqual(eo.read_order_leads(path), [])
            path.write_text("file\tline\tfunction\tdc_line\tpreceding\tpreceding_dc_line\n"
                            "a.h\t3\tf\t9\tg\t12\n")
            self.assertEqual(eo.read_order_leads(path)[0]["preceding_dc_line"], "12")

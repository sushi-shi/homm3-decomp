"""Hermetic tests for `homm3 dreamcast records/includes/layout/statics`."""
from __future__ import annotations

from collections import Counter
import struct
import unittest

from homm3.analysis import dc_includes, dc_layout, dc_records, dc_statics
from homm3.core.test_nb11 import _name, fixture


class RecordsTest(unittest.TestCase):
    def test_inventory_counts_every_kind_and_names_its_reader(self):
        result = dc_records.inventory(fixture(), modules=True)
        symbols = {row["name"]: row for row in result["symbols"]}
        self.assertEqual(symbols["S_GPROC32"]["count"], 1)
        self.assertEqual(symbols["S_BLOCK32"]["where"], {"module": 1})
        self.assertEqual(symbols["S_PUB32"]["where"], {"sstGlobalPub": 1})
        self.assertIn("nb11.parse", symbols["S_REGREL32"]["read_by"])
        subsections = {row["name"] for row in result["subsections"]}
        self.assertEqual(subsections, {"sstModule", "sstAlignSym", "sstSrcModule", "sstGlobalPub"})
        module, = result["modules"]
        self.assertEqual((module["name"], module["text_bytes"], module["files"]),
                         ("C:\\unit.obj", 32, ["C:\\unit.cpp"]))

    def test_field_leaves_are_counted_through_the_type_decoder(self):
        member = struct.pack("<HHI", 0x1405, 3, 0x74) + struct.pack("<H", 4) + _name("value")
        record = struct.pack("<HH", len(member) + 2, 0x1203) + member
        counts = Counter()
        dc_records._field_leaves(record, counts)
        self.assertEqual(counts, Counter({0x1405: 1}))


class IncludesTest(unittest.TestCase):
    def test_classification(self):
        self.assertEqual(dc_includes.classify("E:\\gamedcs\\hero.cpp", "hero"), ("own", "hero.cpp"))
        self.assertEqual(dc_includes.classify("E:\\gamedcs\\Hero.h", "town"), ("header", "hero.h"))
        self.assertEqual(dc_includes.classify("..\\stlport\\stl_vector.c", "town"),
                         ("library", "vector"))
        self.assertEqual(dc_includes.classify("E:\\gamedcs\\DC_precompiledheaders.h", "town"),
                         ("platform", "dc_precompiledheaders.h"))

    def test_lower_bound_comparison(self):
        headers = {"hero.h": ["include/Game/hero.h"], "town.h": ["include/Game/town.h"]}
        report = dc_includes.compare(
            "town", ["E:\\gamedcs\\town.cpp", "E:\\gamedcs\\Town.h", "E:\\gamedcs\\Hero.h",
                     "E:\\gamedcs\\Gone.h", "..\\stlport\\stl_bitset.h"],
            ["/x/include/Game/town.h", "/x/msvc/bitset"], headers)
        statuses = [row["status"] for row in report["files"]]
        self.assertEqual(statuses, ["own", "included", "missing", "no-such-file", "included"])
        self.assertEqual(report["counts"]["missing"], 1)

    def test_closure_failure_is_explicit(self):
        report = dc_includes.compare("town", ["E:\\gamedcs\\Town.h"], None, {})
        self.assertEqual(report["files"][0]["status"], "unchecked")


def dc_class(name, size, members, bases=(), slots=(), special=None):
    return {"name": name, "kind": "class", "size": size, "members": list(members),
            "bases": list(bases), "vfptr": bool(slots), "slots": list(slots),
            "statics": [], "nested": [], "special": dict(special or {"ctors": [], "implicit": []})}


def dc_member(name, offset, size, type_="int", bit=None):
    return {"name": name, "offset": offset, "size": size, "type": type_, "bit": bit}


def our_member(name, offset, size, type_="int", keys=None, bit=None):
    return {"name": name, "keys": keys or [dc_layout.name_key(name)], "offset": offset,
            "bit_offset": offset * 8 + (bit[0] if bit else 0), "bit": bit,
            "size": size, "type": type_}


def our_class(name, size, members, bases=(), virtuals=(), special=None):
    return {"name": name, "size": size, "file": "x.h", "line": 1, "members": list(members),
            "bases": list(bases), "virtuals": list(virtuals),
            "special": dict(special or {"ctors": []})}


class LayoutTest(unittest.TestCase):
    def test_identical_layout_has_no_findings(self):
        dc = dc_class("T", 8, [dc_member("bShown", 0, 4), dc_member("count", 4, 4)])
        ours = our_class("T", 8, [our_member("m_shown", 0, 4), our_member("m_count", 4, 4)])
        result = dc_layout.compare_class(dc, ours, {"T": ours}, {}, {})
        self.assertEqual(result["findings"], [])
        self.assertEqual(result["members"]["paired"], 2)

    def test_library_growth_is_one_attributed_shift(self):
        dc = dc_class("T", 20, [dc_member("items", 0, 12, "std::vector<int>"),
                                dc_member("a", 12, 4), dc_member("b", 16, 4)])
        ours = our_class("T", 24, [our_member("items", 0, 16, "std::vector<int>"),
                                   our_member("a", 16, 4), our_member("b", 20, 4)])
        findings = dc_layout.compare_class(dc, ours, {"T": ours}, {}, {})["findings"]
        shifts = [f for f in findings if f["kind"] == "shift"]
        self.assertEqual(len(shifts), 1)
        self.assertEqual((shifts[0]["member"], shifts[0]["by"], shifts[0]["cause"]),
                         ("a", 4, "library type size"))

    def test_inserted_member_and_rename_lead(self):
        dc = dc_class("T", 8, [dc_member("oldName", 0, 4), dc_member("b", 4, 4)])
        ours = our_class("T", 12, [our_member("newName", 0, 4), our_member("added", 4, 4),
                                   our_member("b", 8, 4)])
        result = dc_layout.compare_class(dc, ours, {"T": ours}, {}, {})
        shift, = [f for f in result["findings"] if f["kind"] == "shift"]
        self.assertIn("added", shift["authored_between"])
        self.assertEqual(result["rename_leads"][0]["ours"], "newName")

    def test_reviewed_alias_pairs_members(self):
        dc = dc_class("T", 4, [dc_member("ugly", 0, 4)])
        ours = our_class("T", 4, [our_member("pretty", 0, 4)])
        aliases = {("t", "pretty"): {"ugly"}}
        result = dc_layout.compare_class(dc, ours, {"T": ours}, aliases, {})
        self.assertEqual(result["members"]["paired"], 1)
        self.assertEqual(result["spelling_differs"], [{"dc": "ugly", "ours": "pretty", "offset": 0}])

    def test_folded_member_pairs_report_spelling(self):
        dc = dc_class("T", 8, [dc_member("bShown", 0, 4), dc_member("count", 4, 4)])
        ours = our_class("T", 8, [our_member("m_shown", 0, 4), our_member("count", 4, 4)])
        result = dc_layout.compare_class(dc, ours, {"T": ours}, {}, {})
        self.assertEqual(result["spelling_differs"], [{"dc": "bShown", "ours": "m_shown", "offset": 0}])

    def test_vtable_order_ignores_destructor_slots(self):
        base = our_class("B", 4, [], virtuals=[
            {"name": "~B", "destructor": True, "signature": ([], False)},
            {"name": "f", "destructor": False, "signature": ([], False)}])
        derived = our_class("D", 4, [], bases=[{"name": "B", "offset": 0}], virtuals=[
            {"name": "h", "destructor": False, "signature": ([], False)},
            {"name": "g", "destructor": False, "signature": ([], False)},
            {"name": "f", "destructor": False, "signature": ([], False)}])
        records = {"B": base, "D": derived}
        dc = dc_class("D", 4, [], bases=[{"name": "B", "offset": 0}], slots=[
            {"name": "__vecDelDtor", "slot": 0, "arity": 1},
            {"name": "g", "slot": 2, "arity": 0}, {"name": "h", "slot": 3, "arity": 0}])
        result = dc_layout.compare_class(dc, derived, records, {}, {})
        kinds = {f["kind"] for f in result["findings"]}
        self.assertEqual(kinds, {"vtable-order"})
        self.assertEqual(sorted(r["status"] for r in result["slots"]), ["agree", "moved"])


    def test_special_members_use_compgenx(self):
        dc = dc_class("T", 4, [], special={"ctors": [0, 1], "implicit": ["dtor", "assign"]})
        ours = our_class("T", 4, [], special={"ctors": [0, 1], "dtor": "user"})
        findings = dc_layout.compare_class(dc, ours, {"T": ours}, {}, {})["findings"]
        self.assertEqual(findings, [{"kind": "special-dtor", "dc": "implicit", "authored": "user"}])
        self.assertEqual(dc_layout.special_role("~T", "T"), "dtor")
        self.assertIsNone(dc_layout.special_role("Tx", "T"))


class StaticsTest(unittest.TestCase):
    def test_body_and_static_locals(self):
        text = "int f(int a)\n{\n    static int lastIMHoverID = -1;\n    static char buf[4];\n" \
               "    { int x; }\n    return a;\n}\nstatic int later;\n"
        span = dc_statics.body_span(text, 0)
        self.assertEqual(dc_statics.static_locals(text, span), ["lastIMHoverID", "buf"])
        declared = dc_statics.file_declarations(text)
        self.assertTrue(declared["later"])
        self.assertNotIn("x", declared)

    def test_name_correlation(self):
        self.assertTrue(dc_statics.correlates("gbPlayedThrough", "g_playedThrough", {}))
        self.assertTrue(dc_statics.correlates("aNameAutoStrs", "spellNames",
                                              {"anameautostrs": {"spellNames"}}))
        self.assertFalse(dc_statics.correlates("aNameAutoStrs", "spellNames", {}))

    def test_recorded_rows_are_data_kind(self):
        import tempfile
        from pathlib import Path
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "docs/reference/dreamcast-unused.tsv"
            path.parent.mkdir(parents=True)
            path.write_text("# comment\nqualified\tkind\tstatus\treason\n"
                            "dreamcast:F::count\tdata\tnot restored\tx\n"
                            "dreamcast:XData\tdata\tplatform\tx\n"
                            "dreamcast:T::m\tmember\tplatform\tx\n")
            self.assertEqual(dc_statics.recorded_statics(Path(tmp)), {"F::count", "XData"})


if __name__ == "__main__":
    unittest.main()

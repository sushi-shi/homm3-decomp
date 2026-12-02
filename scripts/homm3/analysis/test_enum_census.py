"""Enum census: blocks, use contexts, look-alike reports and the ledger."""
from collections import Counter, defaultdict
from pathlib import Path
import tempfile
import unittest

from homm3.analysis import constants
from homm3.analysis import enum_census as census


def _blocks(sources):
    """Blocks of {path: source}, with use contexts scanned from all files."""
    raws = []
    for path, source in sources.items():
        raws.extend(constants.scan_source(source, path))
    constants.resolve(raws)
    entries = [constants.Entry(r.value if r.resolved else None, r.name, r.kind, "tree",
                               r.where, r.scope, " ".join(r.expression), r.block)
               for r in raws]
    blocks = census.blocks_from_entries(entries)
    by_name = defaultdict(list)
    for block in blocks:
        for name, _ in block.members:
            by_name[name].append(block)
    stats = Counter()
    for path, source in sources.items():
        census.scan_uses(source, path, by_name, {b.key: b for b in blocks}, stats)
    return {b.key: b for b in blocks}, entries, stats


class BlockTests(unittest.TestCase):
    def test_keys_for_named_nested_and_anonymous_enums(self):
        blocks, _, _ = _blocks({"include/a.h": """
            enum EColor { RED, GREEN = 4, BLUE };
            class win { enum { EXIT_ID = 0x7800 }; enum EIds { A_ID = 1 }; };
            enum { LONE = 2 };
        """})
        self.assertEqual(set(blocks), {
            "include/a.h:EColor", "include/a.h:win::<EXIT_ID>",
            "include/a.h:win::EIds", "include/a.h:<LONE>"})
        self.assertEqual(blocks["include/a.h:EColor"].members,
                         [("RED", 0), ("GREEN", 4), ("BLUE", 5)])
        self.assertEqual(blocks["include/a.h:win::EIds"].scope, "win")
        self.assertEqual(blocks["include/a.h:win::<EXIT_ID>"].name, "")

    def test_two_anonymous_enums_of_one_scope_stay_apart(self):
        blocks, _, _ = _blocks({"a.h": "enum { A = 1 };\nenum { B = 2 };"})
        self.assertEqual(set(blocks), {"a.h:<A>", "a.h:<B>"})


class ContextTests(unittest.TestCase):
    SOURCE = """
        enum EKind { KIND_A, KIND_B, KIND_C };
        enum EFlag { FLAG_X = 1, FLAG_Y = 2 };
        int f(int kind) {
            switch (obj->m_kind) { case KIND_A: break; }
            if (kind == KIND_B) return KIND_C;
            if (KIND_A != getKind()) {}
            obj->m_flags |= FLAG_X | FLAG_Y;
            if (obj->m_flags & FLAG_X) {}
            setKind(1, KIND_B);
            table[KIND_C] = 0;
            return 0;
        }
    """

    def test_member_inside_a_switch_condition_is_a_reference(self):
        blocks, _, _ = _blocks({"a.cpp": """
            enum EMask { CLASS_MASK = 0x18, CLASS_A = 8 };
            int f() { switch (obj->m_flags & CLASS_MASK) { case CLASS_A: return 1; } return 0; }
        """})
        contexts = blocks["a.cpp:EMask"].contexts
        self.assertEqual(contexts["mask:m_flags"], 1)
        self.assertEqual(sum(contexts.values()), 2)

    def test_contexts(self):
        blocks, _, stats = _blocks({"a.cpp": self.SOURCE})
        kind = blocks["a.cpp:EKind"].contexts
        self.assertEqual(kind["switch:m_kind"], 1)
        self.assertEqual(kind["cmp:kind"], 1)
        self.assertEqual(kind["cmp:getKind()"], 1)
        self.assertEqual(kind["return:f"], 1)
        self.assertEqual(kind["arg:setKind#1"], 1)
        self.assertEqual(kind["index:table"], 1)
        flag = blocks["a.cpp:EFlag"].contexts
        self.assertEqual(flag["store:m_flags"], 2)
        self.assertEqual(flag["mask:m_flags"], 1)
        self.assertEqual(stats["ambiguous references"], 0)

    def test_enum_bodies_are_not_uses_but_aliases_are_recorded(self):
        blocks, _, _ = _blocks({"a.h": """
            enum EOwner { OWNER_FLAG = 0x2000 };
            enum ELocal { LOCAL_FLAG = OWNER_FLAG };
        """})
        self.assertFalse(blocks["a.h:EOwner"].contexts)
        self.assertEqual(dict(blocks["a.h:ELocal"].aliases), {"a.h:EOwner": 1})

    def test_ambiguous_member_resolves_by_qualifier_then_class_then_file(self):
        blocks, _, stats = _blocks({
            "include/a.h": "class A { public: enum { EXIT_ID = 1 }; void f(); };\n"
                           "class B { public: enum { EXIT_ID = 1 }; void g(); };",
            "src/a.cpp": "void A::f() { set(EXIT_ID); }\n"
                         "void h() { set(B::EXIT_ID); set(EXIT_ID); }",
        })
        self.assertEqual(blocks["include/a.h:A::<EXIT_ID>"].contexts["arg:set#0"], 1)
        self.assertEqual(blocks["include/a.h:B::<EXIT_ID>"].contexts["arg:set#0"], 1)
        self.assertEqual(stats["ambiguous references"], 1)

    def test_data_member_of_the_same_name_is_not_a_reference(self):
        blocks, _, _ = _blocks({"a.cpp": "enum E { count = 3 };\nint f(S* s) { return s->count; }"})
        self.assertFalse(blocks["a.cpp:E"].contexts)


class LookAlikeTests(unittest.TestCase):
    def test_identical_sets_role_pairs_and_clusters(self):
        blocks, _, _ = _blocks({"a.h": """
            enum ETileDir { TILE_DIR_NORTH, TILE_DIR_EAST, TILE_DIR_SOUTH };
            enum EMapDir { MAP_DIRECTION_NORTH, MAP_DIRECTION_EAST, MAP_DIRECTION_SOUTH };
            class W1 { enum { EXIT_ID = 0x7800 }; };
            class W2 { enum { EXIT_ID = 0x7800 }; };
            enum EOther { OTHER_FIRST = 7, OTHER_SECOND = 9 };
        """})
        values = list(blocks.values())
        identical = census.identical_groups(values)
        self.assertEqual([sorted(b.key for b in g) for g in identical],
                         [["a.h:W1::<EXIT_ID>", "a.h:W2::<EXIT_ID>"]])
        pairs = census.role_pairs(values)
        named = {(a.key, b.key): len(items) for a, b, items in pairs}
        self.assertEqual(named[("a.h:EMapDir", "a.h:ETileDir")], 3)
        groups = census.clusters(values, identical, pairs)
        self.assertEqual(sorted(sorted(b.key for b in g) for g in groups),
                         [["a.h:EMapDir", "a.h:ETileDir"],
                          ["a.h:W1::<EXIT_ID>", "a.h:W2::<EXIT_ID>"]])

    def test_ordinal_placeholders_and_lone_counts_do_not_cluster(self):
        blocks, _, _ = _blocks({"a.h": """
            enum ESlot { SLOT_0, SLOT_1, SLOT_2 };
            enum ETier { TIER_0, TIER_1, TIER_2 };
            struct T1 { enum { kNumStrings = 5 }; };
            struct T2 { enum { kNumStrings = 5 }; };
        """})
        values = list(blocks.values())
        self.assertEqual(census.placeholder_members(blocks["a.h:ESlot"]), 3)
        groups = census.clusters(values, census.identical_groups(values),
                                 census.role_pairs(values))
        self.assertEqual(groups, [])

    def test_one_member_alias_does_not_join_a_dialog_to_the_resource_ids(self):
        blocks, _, _ = _blocks({"a.h": """
            enum { IDD_ONE = 100, IDD_TWO = 101, IDC_A = 1000, IDC_B = 1001 };
            class D1 { enum { IDD = IDD_ONE }; };
            class D2 { enum { IDD = IDD_TWO }; };
        """})
        values = list(blocks.values())
        self.assertEqual(census.clusters(values, census.identical_groups(values),
                                         census.role_pairs(values)), [])

    def test_shared_context_pairs_and_transports(self):
        sources = {"a.cpp": """
            enum EA { A_ONE = 1 };
            enum EB { B_ONE = 1 };
            void f() { setMode(A_ONE); setMode(B_ONE); }
        """}
        blocks, _, _ = _blocks(sources)
        pairs = census.context_pairs(list(blocks.values()))
        self.assertEqual([(a.key, b.key, contexts, overlap) for a, b, contexts, overlap in pairs],
                         [("a.cpp:EA", "a.cpp:EB", ["arg:setMode#0"], 1)])

    def test_const_copy_of_an_enumerator(self):
        blocks, entries, _ = _blocks({"a.h": """
            enum creatureFlags { creatureUndead = 0x40000, creatureAlive = 0x10 };
            const unsigned int g_ctaUndead = 0x40000;
            const int g_unrelatedLimit = 0x10;
        """})
        copies = census.const_copies(entries, list(blocks.values()))
        self.assertEqual([(e.name, name) for e, _, name, _ in copies],
                         [("g_ctaUndead", "creatureUndead")])

    def test_native_match_reports_respelled_members(self):
        blocks, entries, _ = _blocks({"a.h": "enum EEffect { eNone = -1, eAcid = 81, ePoof = 82 };"})
        entries += [constants.Entry(-1, "eNone", "enumerator", "dc", "NB11", "TEffect"),
                    constants.Entry(81, "ePoof", "enumerator", "dc", "NB11", "TEffect")]
        rows, summary = census.native_matches(entries, list(blocks.values()))
        self.assertEqual(summary, {"a.h:EEffect": "TEffect (1/2)"})
        self.assertEqual(rows[0][5], ["eAcid=81 (DC ePoof)"])

    def test_class_nested_native_enum_matches_only_its_class(self):
        blocks, entries, _ = _blocks({"a.h": """
            class TQuickHero { enum { BACKGROUND_ID = 2000, NAME_ID = 2002 }; };
            class TTownGate { enum { BACKGROUND_ID = 2000, TITLE_ID = 2002 }; };
        """})
        entries += [constants.Entry(2000, "BACKGROUND_ID", "enumerator", "dc", "NB11",
                                    "TQuickHero::EWidgetIDs"),
                    constants.Entry(2002, "NAME_ID", "enumerator", "dc", "NB11",
                                    "TQuickHero::EWidgetIDs")]
        _, summary = census.native_matches(entries, list(blocks.values()))
        self.assertEqual(summary, {"a.h:TQuickHero::<BACKGROUND_ID>":
                                   "TQuickHero::EWidgetIDs (2/2)"})


class ImageTests(unittest.TestCase):
    def test_images_follow_quoted_includes(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            for name, text in {
                "config/units.toml": '[[unit]]\nunit = "a"\nsource = "src/a.cpp"\n',
                "config/units.h3maped.toml":
                    '[[unit]]\nunit = "e"\nsource = "src/editor/e.cpp"\n',
                "src/a.cpp": '#include "a.h"\n',
                "src/editor/e.cpp": '#include "editor/e.h"\n#include "shared.h"\n',
                "include/a.h": '#include "shared.h"\n',
                "include/shared.h": "",
                "include/editor/e.h": "",
            }.items():
                path = root / name
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_text(text)
            images = census.file_images(root)
            self.assertEqual(images["include/shared.h"], ("game", "h3maped"))
            self.assertEqual(images["include/a.h"], ("game",))
            self.assertEqual(images["include/editor/e.h"], ("h3maped",))


class LedgerTests(unittest.TestCase):
    def _census(self, source):
        blocks, entries, stats = _blocks({"a.h": source})
        return census.Census(list(blocks.values()), entries, stats)

    def test_extend_then_check_and_ceiling(self):
        with tempfile.TemporaryDirectory() as directory:
            ledger = Path(directory) / "enum-reuse.tsv"
            data = self._census("enum EA { A_ONE = 1 };\nenum EB { B_ONE = 1 };")
            self.assertEqual(census.extend_ledger(data, ledger), 2)
            rows, ceiling, problems = census.read_ledger(ledger)
            self.assertEqual((len(rows), ceiling, problems), (2, 2, []))
            self.assertEqual(census.check_ledger(data, rows, ceiling), [])
            self.assertEqual(census.check_ledger(data, rows, 1),
                             ["2 pending rows exceed the ceiling of 1"])
            self.assertEqual(census.extend_ledger(data, ledger), 0)

    def test_reuse_target_with_an_unevaluated_initializer_is_not_missing(self):
        data = self._census("enum EKey { KEY_ESCAPE = NATIVE(0x01, 0x35), KEY_TAB = 15 };")
        canonical = census.Row("a.h:EKey", "KEY_ESCAPE=?;KEY_TAB=15", "canonical",
                               "a.h:EKey", "", "owner")
        copy = census.Row("b.h:EOld", "CLOSE_KEY=1", "reuse", "a.h:EKey",
                          "CLOSE_KEY->a.h:EKey::KEY_ESCAPE", "same field")
        self.assertEqual(census.check_ledger(data, [canonical, copy], 0), [])
        gone = census.Row("b.h:EOld", "CLOSE_KEY=1", "reuse", "a.h:EKey",
                          "CLOSE_KEY->a.h:EKey::KEY_NONE", "same field")
        self.assertEqual(census.check_ledger(data, [canonical, gone], 0),
                         ["b.h:EOld: CLOSE_KEY maps to missing a.h:EKey::KEY_NONE"])

    def test_decisions_file_sets_rows_refreshes_members_and_lowers_ceiling(self):
        with tempfile.TemporaryDirectory() as directory:
            ledger = Path(directory) / "enum-reuse.tsv"
            before = self._census("enum EA { A_ONE = 1 };\nenum EB { B_ONE = 1, B_TWO = 2 };")
            census.extend_ledger(before, ledger)
            # EA is merged away and EB lost a member since the rows were written.
            after = self._census("enum EB { B_ONE = 1 };")
            decisions = Path(directory) / "decisions.tsv"
            decisions.write_text(
                "# comment\n"
                "a.h:EA\treuse\ta.h:EB\tA_ONE->a.h:EB::B_ONE\tsame field\n"
                "a.h:EB\tcanonical\t\t\towner\n", encoding="utf-8")
            self.assertEqual(census.apply_decisions(after, ledger, decisions), (2, 0))
            rows, ceiling, problems = census.read_ledger(ledger)
            self.assertEqual((ceiling, problems), (0, []))
            self.assertEqual([(r.source, r.members, r.decision, r.current) for r in rows],
                             [("a.h:EA", "A_ONE=1", "reuse", "a.h:EB"),
                              ("a.h:EB", "B_ONE=1", "canonical", "a.h:EB")])
            self.assertEqual(census.check_ledger(after, rows, ceiling), [])
            decisions.write_text("a.h:ENone\tretain\t\t\twhy\n", encoding="utf-8")
            with self.assertRaises(ValueError):
                census.apply_decisions(after, ledger, decisions)

    def test_missing_row_changed_members_and_reuse_mapping(self):
        data = self._census("enum EA { A_ONE = 1, A_TWO = 2 };")
        retained = census.Row("a.h:EA", "A_ONE=1", "retain", "a.h:EA", "", "why")
        self.assertEqual(census.check_ledger(data, [retained], 0),
                         ["a.h:EA: members changed since the review"])
        self.assertEqual(census.check_ledger(data, [], 0),
                         ["a.h:EA: no ledger row (homm3 enums --extend-ledger)"])
        canonical = census.Row("a.h:EA", "A_ONE=1;A_TWO=2", "canonical", "a.h:EA", "", "owner")
        good = census.Row("b.h:EOld", "OLD_ONE=1;OLD_GONE=2", "reuse", "a.h:EA",
                          "OLD_ONE->a.h:EA::A_ONE;OLD_GONE->-", "copy of EA")
        self.assertEqual(census.check_ledger(data, [canonical, good], 0, {"A_ONE"}), [])
        bad = census.Row("b.h:EOld", "OLD_ONE=2", "reuse", "a.h:EA",
                         "OLD_ONE->a.h:EA::A_ONE", "copy of EA")
        self.assertEqual(census.check_ledger(data, [canonical, bad], 0),
                         ["b.h:EOld: OLD_ONE=2 maps to a.h:EA::A_ONE=1"])
        spelled = census.check_ledger(data, [canonical, good], 0, {"OLD_GONE"})
        self.assertEqual(spelled, ["b.h:EOld: retired member OLD_GONE is still spelled"])

    def test_decision_needs_a_reason(self):
        with tempfile.TemporaryDirectory() as directory:
            ledger = Path(directory) / "enum-reuse.tsv"
            ledger.write_text("#pending-ceiling 0\n" + census.LEDGER_HEADER
                              + "\na.h:EA\tA_ONE=1\tretain\ta.h:EA\t\t\n")
            _, _, problems = census.read_ledger(ledger)
            self.assertEqual(problems,
                             ["enum-reuse.tsv:3: a.h:EA: a decision needs a reason"])


if __name__ == "__main__":
    unittest.main()

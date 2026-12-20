"""Resolved enum contexts: declaration identities, roles and the census join."""
from collections import Counter, defaultdict
from pathlib import Path
import tempfile
import unittest

from homm3.analysis import constants
from homm3.analysis import enum_census as census
from homm3.analysis import enum_contexts as contexts

_CI = None


def _cindex():
    global _CI
    if _CI is None:
        from homm3.analysis.access_facts import load_cindex
        try:
            _CI = load_cindex()
        except (SystemExit, Exception) as error:        # no libclang in this shell
            raise unittest.SkipTest(f"libclang unavailable: {error}")
    return _CI


def _scan(sources, unit="src/a.cpp", library=None, beside=None):
    """(facts, census) of {path: source}; `unit` is the parsed translation
    unit and `library` holds headers outside the project root."""
    ci = _cindex()
    with tempfile.TemporaryDirectory() as directory:
        root = Path(directory).resolve() / "project"
        outside = Path(directory).resolve() / "library"
        outside.mkdir()
        for name, source in (library or {}).items():
            (outside / name).write_text(source)
        for path, source in sources.items():
            (root / path).parent.mkdir(parents=True, exist_ok=True)
            (root / path).write_text(source)
        data = contexts.scan_unit(ci, root / unit, ["-x", "c++", "-std=c++98",
                                                    f"-I{root / 'include'}", f"-I{outside}"], root,
                                  beside=beside)
    facts = contexts.Facts()
    facts.add(data)
    raws = []
    for path, source in sources.items():
        raws.extend(constants.scan_source(source, path))
    constants.resolve(raws)
    entries = [constants.Entry(r.value if r.resolved else None, r.name, r.kind, "tree",
                               r.where, r.scope, " ".join(r.expression), r.block)
               for r in raws]
    blocks = census.blocks_from_entries(entries)
    result = census.Census(blocks, entries, Counter())
    result.joined = contexts.join(blocks, facts)
    return data, result


def _contexts(data, name):
    """Sorted `role:display` of every reference to the value `name`."""
    return sorted(f"{ref[7]}:{data['displays'].get(ref[8], ref[8])}"
                  for ref in data["refs"] if ref[3] == name)


class SourceTests(unittest.TestCase):
    def test_calls_in_local_initializers_keep_argument_positions(self):
        data, _ = _scan({"src/a.cpp": """
            enum Sequence { FIRST = 0, FINAL = 1 };
            struct Sprite {
                int frames(int seq);
                int pair(int first, int last);
            };
            #define PAIR(x, y) sprite->pair(x, y)
            void f(Sprite* sprite) {
                int count = sprite->frames(0);
                int next = sprite->frames(FIRST);
                int both = sprite->pair(2, 3);
                int viaMacro = PAIR(FIRST, FINAL);
                int nested = sprite->frames(sprite->pair(FIRST, 4));
            }
        """})
        self.assertFalse(data["errors"], data["first_errors"])
        self.assertEqual(_contexts(data, "FIRST"), [
            "arg:Sprite::frames(#0 seq)", "arg:Sprite::pair(#0 first)",
            "arg:Sprite::pair(#0 first)",
        ])
        self.assertEqual(_contexts(data, "FINAL"), ["arg:Sprite::pair(#1 last)"])
        arguments = [(value, data["displays"][key])
                     for value, _, _, _, role, key, _ in data["literals"] if role == "arg"]
        self.assertEqual(arguments, [
            (0, "Sprite::frames(#0 seq)"), (2, "Sprite::pair(#0 first)"),
            (3, "Sprite::pair(#1 last)"), (4, "Sprite::pair(#1 last)"),
        ])

    def test_constants_passed_through_wrappers(self):
        # A Windows resource ID passes through a macro defined in an SDK
        # header. All the operands below start at the outer call in the AST.
        source = """#include <sdk.h>
#define MENU 110
#define ALT (1 << 2)
enum Menu { NORMAL = 110 };
const int choice = NORMAL;
void load(const char*);
void open() {
    load(RESOURCE(MENU));
    load(RESOURCE(NORMAL));
    load(RESOURCE(choice));
    load(RESOURCE(110));
    load(RESOURCE(ALT));
    load(RESOURCE(ALT + MENU));
    load(RESOURCE(MENU + MENU));
}
"""
        data, _ = _scan({"src/a.cpp": source}, library={
            "sdk.h": "#define RESOURCE(x) ((const char*)((unsigned short)(x)))\n"})
        self.assertFalse(data["errors"], data["first_errors"])
        refs = [(r[3], r[5], r[6], r[12]) for r in data["refs"] if r[5] >= 8]
        self.assertEqual(refs, [
            ("MENU", 8, 19, 110), ("NORMAL", 9, 19, None),
            ("choice", 10, 19, None), ("ALT", 12, 19, 4),
            ("ALT", 13, 19, 4), ("MENU", 13, 25, 110),
            ("MENU", 14, 19, 110), ("MENU", 14, 26, 110)])
        literal, = [r for r in data["literals"] if r[2] == 11]
        self.assertEqual(literal[:5], [110, "src/a.cpp", 11, 19, "arg"])
        self.assertEqual([ref[8] for ref in data["refs"] if ref[7] == "arg"],
                         [literal[5]] * 4)

    def test_vc6_loop_scope_keeps_source_columns(self):
        body = """enum Side { LEFT = 1 };
int side;
void f() {
    for (int i = 0; i < 3; ++i) { side = LEFT; side = 1; }
    for (i = 0; i < 2; ++i) side = LEFT;
}
"""
        data, _ = _scan({"src/a.cpp": body})
        self.assertEqual(data["first_errors"], [])
        self.assertEqual([row[5:7] for row in data["refs"] if row[3] == "LEFT"],
                         [[i, line.index("LEFT") + 1]
                          for i, line in enumerate(body.splitlines(), 1) if "side = LEFT" in line])
        self.assertIn([4, body.splitlines()[3].index("1;") + 1],
                      [row[2:4] for row in data["literals"]])

    def test_beside_header_shadows_only_one_include_and_invalidates_facts(self):
        sources = {"src/a.cpp": '#include "A.h"\n#include "B.h"\nint x = A, y = B;\n',
                   "include/A.h": "enum { A = 1 };",
                   "include/B.h": "enum { B = 2 };",
                   "include/editor/A.h": "enum { A = 3 };",
                   "include/editor/B.h": "enum { B = 4 };"}
        beside = {"A.h": "include/editor/A.h"}
        data, _ = _scan(sources, beside=beside)
        self.assertEqual(data["first_errors"], [])
        self.assertEqual({row[1] for row in data["refs"]},
                         {"include/editor/A.h", "include/B.h"})
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            for name, text in sources.items():
                (root / name).parent.mkdir(parents=True, exist_ok=True)
                (root / name).write_text(text)
            before = contexts.closure_hash(root, "src/a.cpp", {}, {}, beside)
            self.assertNotEqual(before, contexts.closure_hash(root, "src/a.cpp", {}, {}))
            (root / "include/editor/A.h").write_text("enum { A = 6 };")
            self.assertNotEqual(before, contexts.closure_hash(root, "src/a.cpp", {}, {}, beside))


class IdentityTests(unittest.TestCase):
    def test_same_named_fields_of_two_classes_are_two_contexts(self):
        data, result = _scan({"src/a.cpp": """
            enum EA { A_ONE = 1 };
            enum EB { B_ONE = 1 };
            struct TA { int m_flags; };
            struct TB { int m_flags; };
            int f(TA* a, TB* b) { return (a->m_flags & A_ONE) && b->m_flags == B_ONE; }
        """})
        self.assertEqual(_contexts(data, "A_ONE"), ["mask:TA::m_flags"])
        self.assertEqual(_contexts(data, "B_ONE"), ["cmp:TB::m_flags"])
        self.assertEqual(census.context_pairs(result.blocks,
                                              census.resolved_context_table(result)), [])

    def test_two_enums_meeting_one_field_pair(self):
        _, result = _scan({"src/a.cpp": """
            enum EA { A_ONE = 1 };
            enum EB { B_TWO = 2 };
            struct T { int m_kind; };
            int f(T* t) { if (t->m_kind == A_ONE) return 1; t->m_kind = B_TWO; return 0; }
        """})
        pairs = census.context_pairs(result.blocks, census.resolved_context_table(result))
        self.assertEqual([(a.name, b.name) for a, b, _, _ in pairs], [("EA", "EB")])
        self.assertEqual(census.context_label(result, pairs[0][2][0]), "cmp,store:T::m_kind")

    def test_switch_over_a_local_copy_of_a_field(self):
        data, _ = _scan({"src/a.cpp": """
            enum EA { A_ONE = 1, A_TWO };
            struct T { int m_kind; };
            int f(T* t) {
                int kind = t->m_kind;
                switch (kind) { case A_ONE: return 1; case A_TWO: return 2; }
                return 0;
            }
        """})
        self.assertEqual(_contexts(data, "A_ONE"), ["switch:T::m_kind"])
        self.assertEqual([ref[9] for ref in data["refs"] if ref[3] == "A_ONE"], ["kind"])

    def test_a_local_assigned_from_two_quantities_stands_for_itself(self):
        data, _ = _scan({"src/a.cpp": """
            enum EA { A_ONE = 1 };
            struct T { int m_kind; int m_other; };
            int f(T* t) {
                int value;
                value = t->m_kind;
                value = t->m_other;
                return value == A_ONE;
            }
        """})
        self.assertEqual(_contexts(data, "A_ONE"), ["cmp:f::value"])

    def test_argument_and_parameter_are_one_context(self):
        data, result = _scan({"include/a.h": """
            enum EA { A_ONE = 1 };
            enum EB { B_ONE = 1 };
            struct T { void set(int kind); };
        """, "src/a.cpp": """
            #include "a.h"
            void T::set(int which) { if (which == B_ONE) return; }
            void g(T* t) { t->set(A_ONE); }
        """})
        self.assertEqual(_contexts(data, "A_ONE"), ["arg:T::set(#0 kind)"])
        self.assertEqual(len({ref[8] for ref in data["refs"] if ref[3] in ("A_ONE", "B_ONE")}), 1)
        pairs = census.context_pairs(result.blocks, census.resolved_context_table(result))
        self.assertEqual(len(pairs), 1)

    def test_return_and_call_result_are_one_context(self):
        data, _ = _scan({"src/a.cpp": """
            enum EA { A_ONE = 1 };
            enum EB { B_ONE = 1 };
            int kind() { return A_ONE; }
            int g() { return kind() == B_ONE ? 3 : 4; }
        """})
        self.assertEqual(_contexts(data, "A_ONE"), ["return:kind()"])
        self.assertEqual(_contexts(data, "B_ONE"), ["cmp:kind()"])

    def test_or_of_members_takes_the_context_of_the_whole_expression(self):
        data, _ = _scan({"src/a.cpp": """
            enum EA { A_ONE = 1, A_TWO = 2 };
            struct T { int m_flags; };
            void f(T* t) { t->m_flags |= A_ONE | A_TWO; t->m_flags &= ~A_ONE; }
        """})
        self.assertEqual(_contexts(data, "A_ONE"), ["store:T::m_flags", "store:T::m_flags"])
        self.assertEqual(_contexts(data, "A_TWO"), ["store:T::m_flags"])

    def test_library_functions_are_not_contexts(self):
        data, _ = _scan({"src/a.cpp": """
            #include <fake.h>
            enum EA { A_ONE = 1 };
            int f(char* p) { memset(p, 0, A_ONE); return atoi(p) == A_ONE; }
        """}, library={"fake.h": """
            int atoi(const char*);
            void* memset(void*, int, unsigned);
        """})
        self.assertEqual(_contexts(data, "A_ONE"), ["other:", "other:"])


class ArrayTests(unittest.TestCase):
    SOURCE = """
        enum { NUM_A = 3, NUM_B = 5 };
        enum EIndex { INDEX_ONE = 1 };
        struct T { int m_a[NUM_A]; int m_b[NUM_B]; };
        int f(T* t) {
            int i, total = 0;
            for (i = 0; i < NUM_A; ++i) total += t->m_a[i];
            for (i = 0; i < NUM_B; ++i) total += t->m_b[i];
            return total + t->m_a[INDEX_ONE];
        }
    """

    def test_extent_index_and_loop_bound_name_the_index_domain(self):
        data, _ = _scan({"src/a.cpp": self.SOURCE})
        self.assertEqual(_contexts(data, "NUM_A"), ["bound:T::m_a", "extent:T::m_a", "limit:"])
        self.assertEqual(_contexts(data, "NUM_B"), ["bound:T::m_b", "extent:T::m_b", "limit:"])
        self.assertEqual(_contexts(data, "INDEX_ONE"), ["index:T::m_a"])

    def test_subscripts_through_a_row_keep_the_element_and_index_separate(self):
        data, _ = _scan({"src/a.cpp": """
            enum { SIDE = 0, SLOT = 0, VALUE = 7 };
            struct T { int a[2][7]; };
            void use(T& t, int i) {
                int* row = t.a[SIDE];
                int* other = &t.a[i][0];
                row[SLOT] = VALUE;
                other[SLOT] = VALUE;
                t.a[i][SLOT] = VALUE;
            }
        """})
        self.assertFalse(data["errors"], data["first_errors"])
        self.assertEqual(_contexts(data, "SIDE"), ["index:T::a"])
        self.assertEqual(_contexts(data, "SLOT"), ["index:T::a[]"] * 3)
        self.assertEqual(_contexts(data, "VALUE"), ["store:T::a"] * 3)

    def test_declared_dimensions_with_macros_omitted_bounds_and_parameters(self):
        data, _ = _scan({"src/a.cpp": """
            enum { X = 3, Y = 4, Z = 5, ZERO = 0 };
            #define TABLE(a, b, c) name[a][b][c]
            struct T { int TABLE(X, Y, Z); };
            int grid[][Y] = {{ZERO}};
            void fill(int cells[][Y], int (*ptr)[Z], int value = ZERO) {}
            typedef int Row[4];
            Row board[X];
        """})
        self.assertFalse(data["errors"], data["first_errors"])
        self.assertEqual(_contexts(data, "X"), ["extent:T::name", "extent:board"])
        self.assertEqual(_contexts(data, "Y"),
                         ["extent:T::name[]", "extent:fill(#0 cells)[]", "extent:grid[]"])
        self.assertEqual(_contexts(data, "Z"),
                         ["extent:T::name[][]", "extent:fill(#1 ptr)[]"])
        self.assertEqual(_contexts(data, "ZERO"), ["arg:fill(#2 value)", "init:grid"])

    def test_a_reused_counter_does_not_cross_loops(self):
        _, result = _scan({"src/a.cpp": self.SOURCE})
        joined = result.joined
        by_display = {joined.facts.display(key): sorted(
            member for feeder in joined.feeders[key] for member in joined.members[(key, feeder)])
            for key in joined.feeders}
        self.assertEqual(by_display["T::m_a[]"], ["INDEX_ONE", "NUM_A"])
        self.assertEqual(by_display["T::m_b[]"], ["NUM_B"])

    def test_template_argument_in_element_type_is_not_an_extent_or_store(self):
        data, _ = _scan({"src/a.cpp": """
            enum { BITS = 8, COUNT = 4 };
            template<int N> struct Bits { int bits; };
            Bits<BITS> pool[COUNT];
            void use(Bits<BITS> rows[][COUNT]) {}
        """})
        self.assertFalse(data["errors"], data["first_errors"])
        self.assertEqual(_contexts(data, "BITS"), ["other:", "other:"])
        self.assertEqual(_contexts(data, "COUNT"), ["extent:pool", "extent:use(#0 rows)[]"])

    def test_parameter_default_from_an_earlier_declaration_is_an_argument(self):
        data, _ = _scan({
            "include/a.h": "enum { DEFAULT = 7 }; void step(int n = DEFAULT);",
            "src/a.cpp": """#include "a.h"
                void step(int n) {}
                void set(int n = DEFAULT);
                void set(int n) {}
            """,
        })
        self.assertFalse(data["errors"], data["first_errors"])
        self.assertEqual(set(_contexts(data, "DEFAULT")), {"arg:step(#0 n)", "arg:set(#0 n)"})

    def test_brace_initializer_names_the_column_field(self):
        data, _ = _scan({"src/a.cpp": """
            enum EA { A_ONE = 1 };
            enum EB { B_ONE = 1 };
            struct TRow { int m_kind; int m_cost; };
            static const TRow g_rows[] = { { A_ONE, 10 }, { A_ONE, B_ONE } };
            static const int g_list[] = { B_ONE };
        """})
        self.assertEqual(_contexts(data, "A_ONE"), ["init:TRow::m_kind", "init:TRow::m_kind"])
        self.assertEqual(_contexts(data, "B_ONE"), ["init:TRow::m_cost", "init:g_list"])


class ValueTests(unittest.TestCase):
    SOURCE = {"include/a.h": """
        enum EKind { KIND_ONE = 1, KIND_TWO = 2 };
        struct T { int m_kind; int m_count; };
    """, "src/a.cpp": """
        #include "a.h"
        static const int g_kindTwo = 2;
        static const int g_unrelated = 2;
        int f(T* t) {
            if (t->m_kind == KIND_ONE) return 1;
            if (t->m_kind == g_kindTwo) return 2;
            if (t->m_kind == 2) return 3;
            return t->m_count == g_unrelated;
        }
    """}

    def test_constant_meeting_an_enums_field_is_evidence(self):
        _, result = _scan(self.SOURCE)
        rows = census.const_evidence(result, census.const_copies(result.entries, result.blocks))
        found = {(entry.name, member, len(shared)) for entry, _, _, member, _, shared in rows}
        self.assertIn(("g_kindTwo", "KIND_TWO", 1), found)
        self.assertNotIn("g_unrelated", {entry.name for entry, *_ in rows if _[-1]})

    def test_literal_meeting_an_enums_field_is_listed_with_its_member(self):
        _, result = _scan(self.SOURCE)
        rows = census.literal_evidence(result)
        self.assertEqual([(result.joined.facts.display(pair), member, value, len(places))
                          for pair, _, member, value, _, places in rows],
                         [("T::m_kind", "KIND_TWO", 2, 1)])

    def test_members_are_attributed_to_the_block_that_declares_them(self):
        _, result = _scan({"include/a.h": """
            struct TA { enum { EXIT_ID = 1 }; int m_id; };
            struct TB { enum { EXIT_ID = 2 }; int m_id; };
        """, "src/a.cpp": """
            #include "a.h"
            int f(TA* a, TB* b) { return a->m_id == TA::EXIT_ID || b->m_id == TB::EXIT_ID; }
        """})
        joined = result.joined
        feeders = {joined.facts.display(key): sorted(blocks) for key, blocks in joined.feeders.items()}
        self.assertEqual(feeders, {"TA::m_id": ["include/a.h:TA::<EXIT_ID>"],
                                   "TB::m_id": ["include/a.h:TB::<EXIT_ID>"]})

    def test_arithmetic_relates_without_pairing(self):
        data, result = _scan({"src/a.cpp": """
            enum EA { A_BASE = 10 };
            enum EB { B_ONE = 1 };
            struct T { int m_kind; };
            int f(T* t) { return t->m_kind + A_BASE == 11 || t->m_kind == B_ONE; }
        """})
        self.assertEqual(_contexts(data, "A_BASE"), ["arith:T::m_kind"])
        self.assertEqual(census.context_pairs(result.blocks,
                                              census.resolved_context_table(result)), [])


class KeyTests(unittest.TestCase):
    def test_pair_keys(self):
        self.assertEqual(contexts.pair_key("cmp", "F:x"), "F:x")
        self.assertEqual(contexts.pair_key("extent", "F:x"), "F:x[]")
        self.assertEqual(contexts.pair_key("bound", "F:x"), "F:x[]")
        self.assertEqual(contexts.pair_key("arith", "F:x"), "F:x+")
        self.assertEqual(contexts.pair_key("other", ""), "")
        self.assertFalse(contexts.is_evidence("F:x+"))
        self.assertTrue(contexts.is_evidence("F:x[]"))

    def test_literal_spellings(self):
        self.assertEqual(contexts._parse_literal("0x7800"), 0x7800)
        self.assertEqual(contexts._parse_literal("12UL"), 12)
        self.assertEqual(contexts._parse_literal("017"), 15)
        self.assertIsNone(contexts._parse_literal("MB_OK"))


if __name__ == "__main__":
    unittest.main()

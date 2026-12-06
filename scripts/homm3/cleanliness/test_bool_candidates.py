import tempfile
import unittest
from pathlib import Path

from homm3.cleanliness import bool_candidates as bc

FIXTURE = r"""
typedef unsigned char BYTE;
#define TRUE 1
#define FALSE 0

void takeBool(bool flag);
void takeInt(int count);
bool proven();

struct Hero {
    unsigned char m_critical;      // strong: 0/1 writes, truth reads
    unsigned char m_count;         // rejected: incremented
    BYTE m_visible;                // proof: passed to takeBool (native _N)
    unsigned char m_ready;         // proof: assigned from proven()
    unsigned char m_index;         // rejected: indexes an array
    unsigned char m_copy;          // strong through a copy from m_critical
    unsigned char m_level;         // rejected: copied into m_count's chain? no: stored into int
    unsigned char m_unused;        // unused
    Hero() : m_critical(0), m_count(0), m_visible(TRUE), m_ready(), m_index(0),
             m_copy(0), m_level(0), m_unused(0) {}
    void Set(bool value) { m_visible = value; }
    bool IsCritical() const { return m_critical; }
};

static unsigned char helper(unsigned char flag) { return flag != 0; }

int table[4];

void use(Hero* h, int a, int b)
{
    unsigned char nearby = 0;
    if (a < b)
        nearby = 1;
    h->m_critical = a == b;
    if (!h->m_critical && nearby)
        h->m_count++;
    takeBool(h->m_visible);
    h->m_ready = proven();
    takeInt(table[h->m_index]);
    h->m_copy = h->m_critical;
    if (h->m_copy == 0)
        return;
    int level = h->m_level;
    takeInt(level);
    if (helper(nearby))
        return;
}
"""


def scan(source: str):
    ci = __import__("homm3.analysis.access_facts", fromlist=["load_cindex"]).load_cindex()
    with tempfile.TemporaryDirectory() as directory:
        root = Path(directory)
        path = root / "fixture.cpp"
        path.write_text(source)
        return bc.scan_unit(ci, path, ["-x", "c++", "--target=i686-pc-windows-msvc",
                                       "-fsyntax-only"], root, frozenset())


SYMBOLS = [
    {"kind": "function", "name": "takeBool", "params": ["bool"], "return": "void",
     "source": "dreamcast", "mangled": "?takeBool@@YAX_N@Z"},
    {"kind": "function", "name": "proven", "params": [], "return": "bool",
     "source": "dreamcast", "mangled": "?proven@@YA_NXZ"},
    {"kind": "function", "name": "Hero::Set", "params": ["bool"], "return": "void",
     "source": "loki", "mangled": "Set__4Herob"},
    {"kind": "function", "name": "byteTaker", "params": ["unsigned char"],
     "return": "void", "source": "dreamcast", "mangled": "?byteTaker@@YAXE@Z"},
]


class Scan(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        facts = scan(FIXTURE)
        cls.nodes = {n["key"]: dict(n, images={"game"}) for n in facts["nodes"]}
        cls.events = facts["events"]
        cls.by_name = {n["name"]: k for k, n in cls.nodes.items()}
        bools, _bytes, _data = bc.native_positions(SYMBOLS)
        cls.results = bc.evaluate(cls.nodes, cls.events, bools, {})

    def tier(self, name):
        return self.results[self.by_name[name]]["tier"]

    def test_tiers(self):
        self.assertEqual(self.tier("Hero::m_critical"), "strong")
        self.assertEqual(self.tier("Hero::m_copy"), "strong")
        self.assertEqual(self.tier("use::nearby"), "strong")
        self.assertEqual(self.tier("Hero::m_visible"), "proof")
        self.assertEqual(self.tier("Hero::m_ready"), "proof")
        self.assertIsNone(self.tier("Hero::m_count"))
        self.assertIsNone(self.tier("Hero::m_index"))
        self.assertIsNone(self.tier("Hero::m_level"))
        self.assertEqual(self.tier("Hero::m_unused"), "unused")

    def test_static_function_parameter_and_return(self):
        self.assertEqual(self.tier("helper(flag)"), "strong")
        self.assertEqual(self.tier("helper"), "strong")

    def test_blockers_name_the_use(self):
        kinds = {e["kind"] for e in self.results[self.by_name["Hero::m_count"]]["blockers"]}
        self.assertIn("increment", kinds)
        kinds = {e["kind"] for e in self.results[self.by_name["Hero::m_index"]]["blockers"]}
        self.assertIn("index", kinds)

    def test_type_spans(self):
        node = self.nodes[self.by_name["Hero::m_visible"]]
        self.assertEqual([s[3] for s in node["spans"]], ["BYTE"])


OVERRIDES = r"""
struct Base {
    virtual unsigned char Ready() const { return 0; }
    virtual unsigned char Count() const { return 0; }
    int Morale(bool cursed, unsigned char grouped, bool limits) const;
    int Army(unsigned char grouped) const { int m = Morale(false, grouped, true); return m; }
};
struct Derived : Base {
    unsigned char Ready() const { return 1; }
    unsigned char Count() const { return 2; }
};
void caller(Base* b)
{
    b->Ready();
    if (b->Ready() && b->Army(1))
        return;
}
"""


AGGREGATE = r"""
struct Obstacle { int hex; unsigned char visible; unsigned char native; };
unsigned char sides[2];
void place(int side, bool shown)
{
    Obstacle o = { 3, shown, sides[side] };
    if (o.visible && o.native)
        return;
}
"""


class Aggregates(unittest.TestCase):
    def test_braced_elements_write_their_fields(self):
        facts = scan(AGGREGATE)
        nodes = {n["key"]: n for n in facts["nodes"]}
        by_name = {n["name"]: k for k, n in nodes.items()}
        results = bc.evaluate(nodes, facts["events"], {}, {})
        self.assertEqual(results[by_name["Obstacle::visible"]]["tier"], "strong")
        self.assertIsNone(results[by_name["Obstacle::native"]]["tier"])


class Overrides(unittest.TestCase):
    def test_a_virtual_family_shares_its_tier(self):
        facts = scan(OVERRIDES)
        nodes = {n["key"]: n for n in facts["nodes"]}
        by_name = {n["name"]: k for k, n in nodes.items()}
        results = bc.evaluate(nodes, facts["events"], {}, {})
        self.assertEqual(results[by_name["Base::Ready"]]["tier"], "strong")
        self.assertEqual(results[by_name["Derived::Ready"]]["tier"], "strong")
        self.assertIsNone(results[by_name["Base::Count"]]["tier"])   # Derived returns 2

    def test_member_call_argument_reaches_the_parameter(self):
        facts = scan(OVERRIDES)
        nodes = {n["name"]: n["key"] for n in facts["nodes"]}
        kinds = {e["kind"] for e in facts["events"][nodes["Base::Army(grouped)"]]}
        self.assertEqual(kinds, {"to-node", "literal"})


class Pure(unittest.TestCase):
    def test_comment_column(self):
        self.assertEqual(
            bc.keep_comment_column("    unsigned char m_x;   // +0x4", "    bool m_x;   // +0x4"),
            "    bool m_x;            // +0x4")
        self.assertEqual(
            bc.keep_comment_column("    unsigned char m_x;  // +0x4", "    bool m_x;  // +0x4"),
            "    bool m_x;  // +0x4")
        self.assertEqual(bc.keep_comment_column("    unsigned char m_x;", "    bool m_x;"),
                         "    bool m_x;")

    def test_continuation_lines_follow_the_parenthesis(self):
        old = ["unsigned char f(int a,", "                int b);"]
        new = ["bool f(int a,", "                int b);"]
        bc.keep_continuations(old, new, 0)
        self.assertEqual(new, ["bool f(int a,", "       int b);"])

    def test_native_positions(self):
        bools, bytes_, data = bc.native_positions(SYMBOLS + [
            {"kind": "data", "name": "g_flag", "type": "unsigned char", "source": "dreamcast",
             "mangled": "?g_flag@@3EA"}])
        self.assertEqual(bools[("takeBool", 1)], {0})
        self.assertEqual(bools[("proven", 0)], {"return"})
        self.assertEqual(bytes_[("byteTaker", 1)], {0, "return"})   # E and the void return
        self.assertEqual(data["g_flag"], "byte")

    def test_counter_evidence(self):
        node = {"key": "P:x", "kind": "param", "function": "byteTaker", "arity": 1, "index": 0}
        self.assertIn("other than bool",
                      bc.counter_evidence(node, {("byteTaker", 1): {0}}, {}, {}))
        self.assertIn("bool-literals", bc.counter_evidence(
            node, {}, {}, {}, {("byteTaker", 1): {0}}))
        member = {"key": "F:m", "kind": "field"}
        cv = {"F:m": {"base": "signed char", "ind": [], "cv": [[]], "kind": "int"}}
        self.assertIn("signed char", bc.counter_evidence(member, {}, {}, cv))
        cv = {"F:m": {"base": "unsigned char", "ind": [], "cv": [[]], "kind": "int"}}
        self.assertIsNone(bc.counter_evidence(member, {}, {}, cv))

    def test_edge_to_a_rejected_node_rejects(self):
        nodes = {"A": {}, "B": {}}
        events = {"A": [{"role": "write", "kind": "from-node", "other": "B"}],
                  "B": [{"role": "write", "kind": "increment"},
                        {"role": "read", "kind": "to-node", "other": "A"}]}
        results = bc.evaluate(nodes, events, {}, {})
        self.assertIsNone(results["A"]["tier"])
        self.assertIsNone(results["B"]["tier"])

    def test_shared_declaration_is_left_for_hand_edit(self):
        nodes = {"A": {"name": "a", "file": "f", "line": 1, "spans": [["f", 0, 13, "unsigned char"]]},
                 "B": {"name": "b", "file": "f", "line": 1, "spans": [["f", 0, 13, "unsigned char"]]}}
        edits, problems = bc.fix_edits(nodes, {"A"})
        self.assertEqual(edits, [])
        self.assertTrue(problems)
        edits, problems = bc.fix_edits(nodes, {"A", "B"})
        self.assertEqual(edits, [("f", 0, 13, "unsigned char", "bool")])

    def test_second_declarator_keeps_the_statement_together(self):
        nodes = {"A": {"name": "a", "kind": "local", "file": "f", "line": 3,
                       "spans": [["f", 0, 13, "unsigned char"]]},
                 "B": {"name": "b", "kind": "local", "file": "f", "line": 3,
                       "spans": [["f", 20, 20, ""]]}}
        edits, problems = bc.fix_edits(nodes, {"A"})
        self.assertEqual(edits, [])
        self.assertTrue(problems)


if __name__ == "__main__":
    unittest.main()

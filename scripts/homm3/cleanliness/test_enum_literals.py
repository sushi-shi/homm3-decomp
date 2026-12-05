import tempfile
import unittest
from pathlib import Path

from homm3.cleanliness import enum_literals as el

FIXTURE = r"""
#define WRAP(x) take(x)

enum TSkillMastery { eMasteryNone = 0, eMasteryBasic = 1, eMasteryAdvanced = 2,
                     kNumMasteries = 3 };
struct widget {
    enum ETypes { BORDER = 0x800, FOCUS = 0x1000, CLICK = 0x2000, HIDDEN = 0x4000 };
};
struct font { enum TColor { WHITE = 1, GOLD = 2 }; };

void take(int mastery);
void takeCount(int count);
void paint(int style);
void color(font::TColor c);
template <class T> void generic(T value) { take(0); }

struct hero {
    int mastery;
    int plain;
    hero() : mastery(1), plain(1) {}
    int get_skill(int which);
    int level(int mastery = 2);
};

struct box : widget {
    void make() { paint(0x1800); paint(0x800); }
    static const int table[1];
    static int style;
};
int box::style = 0x800;         // a static member's initializer: bare

int hero::get_skill(int which)
{
    take(2);                    // fix: argument
    takeCount(2);               // not natively typed: not a site
    WRAP(1);                    // macro argument: not a site
    if (mastery == 1) {}        // fix: comparison
    if (mastery >= 0) {}        // sign test: not a site
    if (mastery < 3) {}         // limit: a count names a bound
    if ((mastery & 1) != 0) {}  // mask on a plain enum: not a site
    plain = 2;                  // not natively typed
    mastery = 7;                // no enumerator: no-value
    for (int m = 0; m < 3; ++m) {} // loop start
    for (mastery = 1; mastery != 2; ) {} // a member's for start
    int id = which;
    if (id == 2) {}             // native `id` is an array: a scalar is not a site
    int ids[2] = { 0, 0 };
    if (ids[1] == 2) {}         // an element of the native array: fix
    take(TSkillMastery(0));     // a zero cast passed: fix
    mastery = TSkillMastery(0); // a zero cast stored: review
    switch (get_skill(0)) {
    case 1: break;              // fix: case
    case 3: break;              // count, not a bound
    }
    paint(0x800);               // fix outside widget: qualified
    color((font::TColor)2);     // fix: the cast goes too
    return 0;                   // fix: return
}
"""

NATIVE = {
    "enums": {"TSkillMastery": [["eMasteryNone", 0], ["eMasteryBasic", 1],
                                ["eMasteryAdvanced", 2], ["kNumMasteries", 3]],
              "widget::ETypes": [["BORDER", 0x800], ["FOCUS", 0x1000], ["CLICK", 0x2000],
                                 ["HIDDEN", 0x4000]],
              "font::TColor": [["WHITE", 1], ["GOLD", 2]]},
    "functions": {
        "take": [{"params": [["integer", "TSkillMastery"]], "return": ["void", None],
                  "variadic": False}],
        "paint": [{"params": [["integer", "widget::ETypes"]], "return": ["void", None],
                   "variadic": False}],
        "color": [{"params": [["integer", "font::TColor"]], "return": ["void", None],
                   "variadic": False}],
        "hero::get_skill": [{"params": [["integer", None]],
                             "return": ["integer", "TSkillMastery"], "variadic": False}],
        "hero::level": [{"params": [["integer", "TSkillMastery"]],
                         "return": ["integer", None], "variadic": False}]},
    "members": {"hero": {"iMastery": "TSkillMastery", "plain": None},
                "box": {"style": "widget::ETypes"}},
    "variables": {"hero::get_skill": [{"arity": 1, "vars": {"m": "TSkillMastery",
                                                            "id": "TSkillMastery[]",
                                                            "ids": "TSkillMastery[]"}}]},
    "globals": {},
}


def names(native):
    return frozenset([f"F:{n}" for n in native["functions"]] +
                     [f"C:{n}" for n in native["members"]] +
                     [f"L:{n}" for n in native["variables"]] +
                     [f"I:{n}" for n in native.get("ids", {})])


IDS_FIXTURE = r"""
struct message { int id; int codeX; int codeY; };
struct button { button(int x, int y, int w, int h, int id); };
struct border { border(int x, int id, const char *image); };
struct TWin {
    enum EWidgetIDs { OK_ID = 30, CANCEL_ID = 31, ALSO_31 = 31 };
    void ShowWidget(int id);
    void Delay(int ms);
    void DrawWindow(bool update, int iLowID, int iHighID);
    void Init();
    void Handle(message *msg);
};
void TWin::Init()
{
    ShowWidget(30);             // id-fix
    ShowWidget(99);             // id-no-value
    ShowWidget(31);             // id-ambiguous
    Delay(30);                  // not an id position
    DrawWindow(true, 30, 99);   // a range end named by coincidence: id-range
    new button(1, 2, 3, 4, 30); // id-fix: the constructor's id argument
    new border(1, 30, "x");     // id-fix: Dreamcast's extra trailing parameter
}
void TWin::Handle(message *msg)
{
    if (msg->codeY == 30) {}    // id-fix
    if (msg->codeX == 30) {}    // codeX: not an id position
    switch (msg->codeY) {
    case 30: break;             // id-fix
    }
}
void outside(TWin *w) { w->ShowWidget(30); }   // not TWin's own member
"""

IDS_NATIVE = {"enums": {"TWin::EWidgetIDs": [["OK_ID", 28], ["CANCEL_ID", 29]]},
              "functions": {}, "members": {}, "variables": {}, "globals": {},
              "ids": {"button::button": [{"arity": 5, "positions": [4]}],
                      "border::border": [{"arity": 4, "positions": [1],
                                          "params": ["integer", "integer", "pointer",
                                                     "integer"]}],
                      "TWin::ShowWidget": [{"arity": 1, "positions": [0]}],
                      "TWin::DrawWindow": [{"arity": 3, "positions": [1, 2],
                                            "bounds": [1, 2]}]}}


def scan(source: str, root: Path, native=None):
    ci = __import__("homm3.analysis.access_facts", fromlist=["load_cindex"]).load_cindex()
    path = root / "fixture.cpp"
    path.write_text(source)
    facts = el.scan_unit(ci, path, ["-x", "c++", "--target=i686-pc-windows-msvc",
                                    "-fsyntax-only"], root, names(native or NATIVE))
    return facts, path.read_bytes(), root


def resolved(facts, native=None):
    table = {row["key"]: row for row in facts["enum_table"]}
    unit = ("game", "fixture")
    visible = {unit: set(facts["enums"])}
    sites = [dict(s, units={unit}) for s in facts["sites"]]
    return el.resolve(sites, table, visible, native or NATIVE), table


class PureTest(unittest.TestCase):
    def test_literal_values(self):
        self.assertEqual(el.literal_value("0x800"), 0x800)
        self.assertEqual(el.literal_value("10L"), 10)
        self.assertEqual(el.literal_value("017"), 15)
        self.assertEqual(el.literal_value("0"), 0)
        self.assertIsNone(el.literal_value("1.5"))

    def test_normal_names(self):
        self.assertEqual(el.normal_name("m_mastery"), el.normal_name("iMastery"))
        self.assertEqual(el.normal_name("m_showTroopCount"), el.normal_name("bShowTroopCount"))
        self.assertEqual(el.lookup_name({"iMastery": "E"}, "m_mastery"), "E")
        self.assertIsNone(el.lookup_name({"iMastery": "E", "mastery": "F"}, "m_Mastery"))

    def test_flags(self):
        members = NATIVE["enums"]["widget::ETypes"]
        self.assertTrue(el.is_flag_enum(members))
        self.assertFalse(el.is_flag_enum(NATIVE["enums"]["TSkillMastery"]))
        self.assertEqual(el.decompose(0x1800, members), ["FOCUS", "BORDER"])
        self.assertIsNone(el.decompose(0x1801, members))
        self.assertIsNone(el.decompose(0x800, members))       # one enumerator: no OR

    def test_choose(self):
        members = [["eGriffin", 4], ["kNumSiege", 4], ["eNone", -1], ["kNum", 9]]
        self.assertEqual(el.choose(4, members, {}), ("fix", ["eGriffin"]))
        self.assertEqual(el.choose(4, members, {}, bound=True), ("fix", ["kNumSiege"]))
        self.assertEqual(el.choose(9, members, {}), ("count", ["kNum"]))
        self.assertEqual(el.choose(5, members, {}), ("no-value", []))
        self.assertEqual(el.choose(0, [["A", 0], ["B", 0]], {"B": 0}), ("fix", ["B"]))
        self.assertEqual(el.choose(0, [["A", 0], ["B", 0]], {})[0], "ambiguous")

    def test_spelling(self):
        self.assertEqual(el.spelling("BORDER", "widget", ["box", "widget"]), "BORDER")
        self.assertEqual(el.spelling("BORDER", "widget", ["hero"]), "widget::BORDER")
        self.assertEqual(el.spelling("eMasteryNone", "", ["hero"]), "eMasteryNone")

    def test_tree_enum_by_member_names(self):
        table = {"a:1": {"key": "a:1", "name": "ESpellId", "scope": "",
                         "members": [["eSpellNone", -1], ["eSpellBoat", 0]]},
                 "b:1": {"key": "b:1", "name": "Other", "scope": "",
                         "members": [["eSpellNone", -1]]}}
        mapping = el.tree_enums(table, {"SpellID": [["eSpellNone", -1], ["eSpellBoat", 0]]})
        self.assertEqual(mapping, {"SpellID": "a:1"})


class ScanTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.directory = tempfile.TemporaryDirectory()
        cls.facts, cls.data, cls.root = scan(FIXTURE, Path(cls.directory.name))
        cls.rows, cls.table = resolved(cls.facts)

    @classmethod
    def tearDownClass(cls):
        cls.directory.cleanup()

    def line_of(self, row):
        return FIXTURE.splitlines()[row["line"] - 1]

    def find(self, text):
        return [r for r in self.rows if text in self.line_of(r)]

    def test_no_errors(self):
        self.assertEqual(self.facts["errors"], 0, self.facts["first_errors"])

    def test_fixes(self):
        expect = {"take(2);": "eMasteryAdvanced", "mastery == 1": "eMasteryBasic",
                  "case 1:": "eMasteryBasic", "return 0;": "eMasteryNone",
                  "paint(0x800);               // fix": "widget::BORDER",
                  "(font::TColor)2": "font::GOLD", "mastery < 3": "kNumMasteries",
                  "int level(int mastery = 2)": "eMasteryAdvanced"}
        for text, new in expect.items():
            rows = self.find(text)
            self.assertEqual([(r["status"], r["new"]) for r in rows], [("fix", new)], text)
        cast = self.find("(font::TColor)2")[0]
        self.assertEqual(cast["old"], "(font::TColor)2")

    def test_inside_derived_class_and_flags(self):
        self.assertEqual([r["new"] for r in self.find("static member's initializer")],
                         ["BORDER"])
        rows = self.find("void make()")
        self.assertEqual(sorted(r["new"] for r in rows), ["BORDER", "FOCUS | BORDER"])

    def test_constructor_initializer(self):
        rows = self.find("hero() : mastery(1)")
        self.assertEqual([(r["status"], r["new"], r["target"][2]) for r in rows],
                         [("fix", "eMasteryBasic", "mastery")])

    def test_statuses(self):
        self.assertEqual([r["status"] for r in self.find("mastery = 7")], ["no-value"])
        self.assertEqual([r["status"] for r in self.find("case 3:")], ["count"])
        self.assertEqual(sorted(r["status"] for r in self.find("member's for start")),
                         ["fix", "loop"])      # mastery != 2 is a compare
        self.assertEqual([r["status"] for r in self.find("zero cast passed")], ["fix"])
        self.assertEqual([r["status"] for r in self.find("zero cast stored")], ["zero"])
        rows = self.find("for (int m = 0")
        self.assertEqual(sorted((r["role"], r["status"]) for r in rows),
                         [("limit", "fix"), ("loop", "loop")])     # m < 3 is a bound

    def test_non_sites(self):
        self.assertEqual([(r["status"], r["new"]) for r in self.find("ids[1] == 2")],
                         [("fix", "eMasteryAdvanced")])
        for text in ("id == 2", "takeCount(2)", "WRAP(1)", "mastery >= 0", "mastery & 1", "plain = 2",
                     "generic(T value)"):
            self.assertEqual(self.find(text), [], text)

    def test_rewrite(self):
        fixes = [r for r in self.rows if r["status"] == "fix"]
        changed, problems = el.rewrite_sites(self.root, [dict(r, file="fixture.cpp")
                                                         for r in fixes])
        self.assertEqual(problems, [])
        self.assertEqual(changed, len(fixes))
        text = (self.root / "fixture.cpp").read_text()
        self.assertIn("take(eMasteryAdvanced);", text)
        self.assertIn("color(font::GOLD);", text)
        self.assertIn("paint(FOCUS | BORDER)", text)
        self.assertIn("mastery = 7;", text)


class IdTierTest(unittest.TestCase):
    def test_widget_ids(self):
        with tempfile.TemporaryDirectory() as directory:
            facts, _data, _root = scan(IDS_FIXTURE, Path(directory), IDS_NATIVE)
        self.assertEqual(facts["errors"], 0, facts["first_errors"])
        rows, _table = resolved(facts, IDS_NATIVE)
        lines = IDS_FIXTURE.splitlines()
        got = sorted((lines[r["line"] - 1].strip().split(";")[0].split(")")[0], r["status"],
                      r["new"]) for r in rows)
        self.assertEqual(got, [
            ("DrawWindow(true, 30, 99", "id-no-value", None),
            ("DrawWindow(true, 30, 99", "id-range", None),
            ("ShowWidget(30", "id-fix", "OK_ID"),
            ("ShowWidget(31", "id-ambiguous", None),
            ("ShowWidget(99", "id-no-value", None),
            ("case 30: break", "id-fix", "OK_ID"),
            ("if (msg->codeY == 30", "id-fix", "OK_ID"),
            ("new border(1, 30, \"x\"", "id-fix", "OK_ID"),
            ("new button(1, 2, 3, 4, 30", "id-fix", "OK_ID")])

    def test_id_names(self):
        for name in ("id", "iID", "widgetID", "itemId", "nId"):
            self.assertTrue(el.is_id_name(name), name)
        for name in ("idle", "valid", "width", "hidden", "Idx"):
            self.assertFalse(el.is_id_name(name), name)


if __name__ == "__main__":
    unittest.main()

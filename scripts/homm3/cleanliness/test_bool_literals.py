import tempfile
import unittest
from pathlib import Path

from homm3.cleanliness import bool_literals as bl

FIXTURE = r"""
typedef int BOOL;
typedef unsigned char BYTE;
#define TRUE 1
#define FALSE 0
#define WRAP(x) take(x)

void take(bool flag);
void takeInt(int count);
void takeBool32(BOOL enabled);
void takeByte(unsigned char update, int low);
template <bool B> struct Fixed { enum { value = B }; };

struct Window {
    bool m_open;
    Window() : m_open(0) {}
    void Draw(unsigned char update, int low, int high);
    void Enable(BOOL enable);
    void Receive(int* count, unsigned char* retreat);
    int ManaCost(int spell, int magicTerrain);
    bool Ready() { return 1; }
    int Count() { return 0; }
};

void caller(Window *w)
{
    take(1);                    // literal: argument
    take(FALSE);                // literal: FALSE to bool
    takeInt(1);                 // int: not a site
    takeBool32(TRUE);           // BOOL: not a site
    takeByte(1, 0);             // unsigned char: not a site (until retyped)
    WRAP(0);                    // macro argument: not a site
    Fixed<1> fixed;             // template argument: not a site
    bool local = 0;             // literal: initializer
    local = 1;                  // literal: assignment
    w->m_open = TRUE;           // literal: TRUE to a bool member
    while (1) { break; }        // condition: not a site
    if (local == 1) {}          // comparison: not a site
    w->Draw(1, 0, 2);
    (void)fixed;
}
"""


def scan(source: str, names=frozenset()):
    ci = __import__("homm3.analysis.access_facts", fromlist=["load_cindex"]).load_cindex()
    with tempfile.TemporaryDirectory() as directory:
        root = Path(directory)
        path = root / "fixture.cpp"
        path.write_text(source)
        facts = bl.scan_unit(ci, path, ["-x", "c++", "--target=i686-pc-windows-msvc",
                                        "-fsyntax-only"], root, frozenset(names))
        return facts, path.read_bytes()


class UnitTextTest(unittest.TestCase):
    def test_macro_argument_keeps_its_physical_path_and_offset(self):
        from homm3.analysis.access_facts import load_cindex

        ci = load_cindex()
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory).resolve()
            path = root / "argument.cpp"
            source = "#define PASS(x) (x)\nint n = PASS(42);\n"
            path.write_text(source)
            unit = ci.Index.create().parse(str(path), args=["-std=c++98"])
            literal, = (c for c in unit.cursor.walk_preorder()
                        if c.kind == ci.CursorKind.INTEGER_LITERAL)
            self.assertEqual(bl.UnitText(ci, root).locate(literal.location),
                             (str(path), source.index("42")))


class CacheTest(unittest.TestCase):
    def test_only_successful_scans_are_fresh(self):
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "facts.json"
            self.assertFalse(bl._fresh(path, "old"))
            for content in ('{', '[]', '{"fingerprint":"old"}', '{"fingerprint":"old","errors":1}'):
                path.write_text(content)
                self.assertFalse(bl._fresh(path, "old"))
            path.write_text('{"fingerprint":"old","errors":0}')
            self.assertTrue(bl._fresh(path, "old"))
            self.assertFalse(bl._fresh(path, "new"))


class NativeParsingTest(unittest.TestCase):
    def test_dreamcast_method(self):
        row = bl.parse_msvc("public: void __cdecl TSubWindow::Draw(bool, int, int)")
        self.assertEqual(row, {"kind": "function", "name": "TSubWindow::Draw",
                               "params": ["bool", "int", "int"], "return": "void"})

    def test_dreamcast_virtual_and_const(self):
        row = bl.parse_msvc("public: virtual bool __cdecl army::can_shoot(class army const *) const")
        self.assertEqual(row["params"], ["class army const *"])
        self.assertEqual(row["return"], "bool")

    def test_dreamcast_data_and_void(self):
        self.assertEqual(bl.parse_msvc("bool gbInReplay"),
                         {"kind": "data", "name": "gbInReplay", "type": "bool"})
        self.assertEqual(bl.parse_msvc("public: __cdecl CTimer::CTimer(void)")["params"], [])

    def test_dreamcast_function_pointer_parameter(self):
        row = bl.parse_msvc("void __cdecl f(bool (__cdecl *)(int, int), bool)")
        self.assertEqual(row["params"], ["bool (__cdecl *)(int, int)", "bool"])

    def test_templates_and_locals_are_skipped(self):
        self.assertIsNone(bl.parse_msvc("public: bool __cdecl CAutoArray<int>::Add(int *)"))
        self.assertIsNone(bl.parse_msvc("int `void __cdecl f(void)'::`2'::x"))

    def test_loki(self):
        row = bl.parse_loki("TGameMap::_TImpl::getPObject(bool, unsigned int) const")
        self.assertEqual(row["name"], "TGameMap::_TImpl::getPObject")
        self.assertEqual(row["params"], ["bool", "unsigned int"])

    def test_categories(self):
        self.assertEqual(bl.native_category("bool"), "bool")
        self.assertEqual(bl.native_category("unsigned char"), "integer")
        self.assertEqual(bl.native_category("enum SpellID"), "integer")
        self.assertEqual(bl.native_category("class army const *"), "pointer")
        self.assertEqual(bl.native_category("struct type_point"), "record")

    def test_class_names_separate_overloads(self):
        self.assertEqual(bl.base_name("class army const *"), "army")
        self.assertEqual(bl.base_name("struct _GUID const &"), "_GUID")
        guid = [bl.describe_param("pointer", "struct _GUID const &")] * 2
        self.assertFalse(bl.compatible(guid, [("pointer", "TQuest")] * 2))
        self.assertTrue(bl.compatible(guid, [("pointer", "_GUID")] * 2))
        self.assertTrue(bl.compatible([("bool", "")], [("integer", "")]))

    def test_type_rewrite(self):
        self.assertEqual(bl.type_rewrite("unsigned char"), "bool")
        self.assertEqual(bl.type_rewrite("const BYTE"), "const bool")
        self.assertEqual(bl.type_rewrite("int"), "bool")
        self.assertEqual(bl.type_rewrite("unsigned char*"), "bool*")
        self.assertEqual(bl.type_rewrite("const BYTE &"), "const bool &")
        self.assertIsNone(bl.type_rewrite("unsigned char (*)"))

    def test_pointer_categories(self):
        self.assertEqual(bl.native_category("bool *"), "pointer:bool")
        self.assertEqual(bl.native_category("unsigned char const &"), "pointer:integer")
        self.assertEqual(bl.native_category("class hero **"), "pointer")
        self.assertTrue(bl.compatible([("pointer:bool", "")], [("pointer:integer", "")]))


class ScanTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.facts, cls.data = scan(FIXTURE, {"Window::Draw", "Window::Enable", "Window::Receive", "Window::ManaCost"})

    def sites(self):
        return [(s["line"], s["spelling"], s["role"]) for s in self.facts["sites"]]

    def test_literal_sites(self):
        lines = FIXTURE.split("\n")

        def line_of(text):
            return next(i + 1 for i, line in enumerate(lines) if text in line)
        self.assertEqual(self.facts["errors"], 0, self.facts["first_errors"])
        self.assertEqual(sorted(self.sites()), sorted([
            (line_of("m_open(0)"), "0", "constructor"),
            (line_of("return 1;"), "1", "return_stmt"),
            (line_of("take(1);"), "1", "argument"),
            (line_of("take(FALSE);"), "FALSE", "argument"),
            (line_of("bool local = 0;"), "0", "var_decl"),
            (line_of("local = 1;"), "1", "assignment"),
            (line_of("w->m_open = TRUE;"), "TRUE", "assignment"),
        ]))

    def test_declaration_against_native_bool(self):
        symbols = [{"kind": "function", "name": "Window::Draw", "source": "dreamcast",
                    "mangled": "?Draw@Window@@QAAX_NHH@Z",
                    "params": ["bool", "int", "int"], "return": "void"}]
        findings = bl.declaration_findings(self.facts["decls"], symbols)
        self.assertEqual([(f["kind"], f["name"], f["position"]) for f in findings],
                         [("declare", "Window::Draw", 0)])
        edits = bl.declaration_edits(findings[0], self.facts["decls"], {})
        self.assertEqual([(e[3], e[4]) for e in edits], [("unsigned char", "bool")])
        start, end = edits[0][1], edits[0][2]
        self.assertEqual(self.data[start:end], b"unsigned char")

    def test_pointer_to_bool(self):
        symbols = [{"kind": "function", "name": "Window::Receive", "source": "dreamcast",
                    "mangled": "?Receive@Window@@QAAXPAHPA_N@Z",
                    "params": ["int *", "bool *"], "return": "void"}]
        findings = bl.declaration_findings(self.facts["decls"], symbols)
        self.assertEqual([(f["name"], f["position"]) for f in findings],
                         [("Window::Receive", 1)])
        edits = bl.declaration_edits(findings[0], self.facts["decls"], {})
        self.assertEqual([(e[3], e[4]) for e in edits], [("unsigned char*", "bool*")])

    def test_wider_integer_is_review_only(self):
        symbols = [{"kind": "function", "name": "Window::ManaCost", "source": "dreamcast",
                    "mangled": "?ManaCost@Window@@QAAHH_N@Z",
                    "params": ["int", "bool"], "return": "int"}]
        findings = bl.declaration_findings(self.facts["decls"], symbols)
        self.assertEqual([(f["kind"], f["position"]) for f in findings], [("declare-wide", 1)])

    def test_win32_bool_is_not_retyped(self):
        symbols = [{"kind": "function", "name": "Window::Enable", "source": "loki",
                    "mangled": "Enable__6Windowb", "params": ["bool"], "return": None}]
        self.assertEqual(bl.declaration_findings(self.facts["decls"], symbols), [])

    def test_reviewed_position_is_kept(self):
        symbols = [{"kind": "function", "name": "Window::Draw", "source": "dreamcast",
                    "mangled": "?Draw@Window@@QAAX_NHH@Z",
                    "params": ["bool", "int", "int"], "return": "void"}]
        self.assertEqual(bl.declaration_findings(self.facts["decls"], symbols,
                                                 {("Window::Draw", "1")}), [])
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "r.tsv"
            path.write_text("# note\nname\tposition\treason\nWindow::Draw\t1\tmeasured\n")
            self.assertEqual(bl.load_reviews(path), {("Window::Draw", "1")})

    def test_no_finding_where_native_agrees(self):
        symbols = [{"kind": "function", "name": "Window::Draw", "source": "dreamcast",
                    "mangled": "?Draw@Window@@QAAXEHH@Z",
                    "params": ["unsigned char", "int", "int"], "return": "void"}]
        self.assertEqual(bl.declaration_findings(self.facts["decls"], symbols), [])

    def test_retyped_parameter_makes_its_literals_sites(self):
        retyped = FIXTURE.replace("void Draw(unsigned char update", "void Draw(bool update")
        facts, _ = scan(retyped)
        self.assertIn(("1", "argument"),
                      [(s["spelling"], s["role"]) for s in facts["sites"]
                       if "w->Draw" in retyped.split("\n")[s["line"] - 1]])

    def test_respell(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            (root / "f.cpp").write_bytes(self.data)
            sites = [dict(s, file="f.cpp") for s in self.facts["sites"]]
            changed, problems = bl.respell_sites(root, sites)
            self.assertEqual((changed, problems), (len(sites), []))
            text = (root / "f.cpp").read_text()
            self.assertIn("take(true);", text)
            self.assertIn("take(false);", text)
            self.assertIn("takeBool32(TRUE);", text)
            self.assertIn("takeInt(1);", text)
            self.assertIn("WRAP(0);", text)
            self.assertIn("Fixed<1>", text)
            self.assertIn("while (1)", text)


if __name__ == "__main__":
    unittest.main()

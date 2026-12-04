"""homm3 null-constants: spelling classification, respelling and the libclang scan."""
from pathlib import Path
import tempfile
import unittest

from homm3.analysis import null_constants as N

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


class ClassifyTests(unittest.TestCase):
    def test_literal_zero_to_pointer(self):
        self.assertEqual(N.classify("0", "pointer"), "zero-pointer")
        self.assertEqual(N.classify("0", "cast"), "zero-cast")
        self.assertIsNone(N.classify("0", "int"))
        self.assertEqual(N.classify("0", "char"), "char-zero")
        self.assertEqual(N.classify("'\\0'", "char"), "char-nul")

    def test_null_by_target(self):
        self.assertEqual(N.classify("NULL", "pointer"), "null-pointer")
        self.assertEqual(N.classify("NULL", "cast"), "null-pointer")
        self.assertEqual(N.classify("NULL", "int"), "null-integer")
        self.assertEqual(N.classify("NULL", "bool"), "null-integer")
        self.assertEqual(N.classify("NULL", "char"), "null-char")

    def test_other_zero_spellings(self):
        for spelling in ("0L", "0x0", "00", "'\\0'"):
            self.assertEqual(N.classify(spelling, "pointer"), "zero-other", spelling)
        self.assertIsNone(N.classify("1", "pointer"))


class OpenSitesTests(unittest.TestCase):
    def test_open_kinds_without_fill_values(self):
        import json
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            self.assertIsNone(N.open_sites(root))
            out = N.sites_path(root, "game", "src/a.cpp")
            out.parent.mkdir(parents=True)
            rows = [{"file": "src/a.cpp", "offset": n, "line": n, "column": 1, "kind": kind,
                     "macro": macro}
                    for n, (kind, macro) in enumerate([("zero-pointer", None),
                                                       ("zero-pointer", "MEMSET"),
                                                       ("null-pointer", None),
                                                       ("null-integer", "CHECK")])]
            out.write_text(json.dumps({"source": "src/a.cpp", "sites": rows}))
            found = [(s["kind"], s["macro"]) for s in N.open_sites(root)]
        self.assertEqual(found, [("zero-pointer", None), ("null-integer", "CHECK")])


class TextTests(unittest.TestCase):
    def test_token_at(self):
        data = b"p = NULL; q = 0x10; c = '\\0';"
        self.assertEqual(N.token_at(data, 4), "NULL")
        self.assertEqual(N.token_at(data, 14), "0x10")
        self.assertEqual(N.token_at(data, 24), "'\\0'")
        self.assertEqual(N.token_at(data, len(data)), "")

    def test_respell_last_first_and_reports_stale(self):
        data = b"a = 0; b = 0; c = 10;\n"
        out, bad = N.respell(data, [4, 11, 19], "0", "NULL")
        self.assertEqual(out, b"a = NULL; b = NULL; c = 10;\n")
        self.assertEqual(bad, [19])

    def test_line_column(self):
        self.assertEqual(N.line_column(b"ab\ncd 0", 6), (2, 4))


SOURCE = """\
#define NULL 0
#define ZERO 0
#define CHECK(x) ((x) ? 1 : 0)
typedef int BOOL;
struct S { int m; void f(); };
typedef void (S::*Method)();
char *g = 0;
int *h = NULL;
static char buffer[4];
int take(char *p = 0);
template <class T> T *make() { return 0; }
struct W { char *p; W() : p(0) {} };
char *table[2] = { 0, NULL };
char *run(char *p, Method m, BOOL b, int i)
{
    unsigned char byte = 0; char text[2] = { 'a', '\\0' }; text[1] = 0;
    if (p == 0) return 0;
    if (m != 0) i = NULL;
    p = ZERO;
    take(0);
    CHECK(p != 0);
    b = NULL;
    buffer[0] = NULL;
    p = (char *)0;
    return i == NULL ? (char *)NULL : p;
}
"""


TEMPLATE_SOURCE = """\
#define NULL 0
template <class T> struct P {
    T *m_p;
    int m_n;
    P() : m_p(NULL), m_n(NULL) {}
    void reset();
    T *get() { return m_p == NULL ? NULL : m_p; }
};
template <class T> void P<T>::reset()
{
    if (m_p != NULL) m_p->drop(NULL);
    m_p = 0;
}
"""


class ScanTests(unittest.TestCase):
    def test_template_contexts(self):
        ci = _cindex()
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory).resolve()
            (root / "a.cpp").write_text(TEMPLATE_SOURCE)
            data = N.scan_unit(ci, root / "a.cpp", ["-x", "c++", "-std=c++98"], root)
        found = sorted((s["line"], s["column"], s["kind"]) for s in data["sites"])
        self.assertEqual(found, [
            (5, 15, "null-pointer"),    # m_p(NULL)
            (5, 26, "null-integer"),    # m_n(NULL)
            (7, 30, "null-pointer"),    # m_p == NULL
            (11, 16, "null-pointer"),   # m_p != NULL (out-of-class member)
            (12, 11, "zero-pointer"),   # m_p = 0
        ])
        self.assertTrue(all(s["template"] for s in data["sites"]))

    def test_kinds_and_roles(self):
        ci = _cindex()
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory).resolve()
            (root / "a.cpp").write_text(SOURCE)
            data = N.scan_unit(ci, root / "a.cpp", ["-x", "c++", "-std=c++98"], root)
        self.assertEqual(data["errors"], 0, data["first_errors"])
        found = sorted((s["line"], s["kind"]) for s in data["sites"])
        self.assertEqual(found, [
            (7, "zero-pointer"),        # char *g = 0
            (8, "null-pointer"),        # int *h = NULL
            (10, "zero-pointer"),       # default argument
            (11, "zero-pointer"),       # template return
            (12, "zero-pointer"),       # member initializer
            (13, "null-pointer"),       # aggregate element NULL
            (13, "zero-pointer"),       # aggregate element 0
            (16, "char-nul"),           # text[] = { ..., '\\0' }
            (16, "char-zero"),          # text[1] = 0
            (17, "zero-pointer"),       # p == 0
            (17, "zero-pointer"),       # return 0
            (18, "null-integer"),       # i = NULL
            (18, "zero-pointer"),       # pointer-to-member m != 0
            (20, "zero-pointer"),       # call argument
            (21, "zero-pointer"),       # macro argument: written in the source
            (22, "null-integer"),       # BOOL b = NULL
            (23, "null-char"),          # buffer[0] = NULL
            (24, "zero-cast"),          # (char *)0
            (25, "null-integer"),       # i == NULL
            (25, "null-pointer"),       # (char *)NULL
        ])
        template = [s for s in data["sites"] if s["line"] == 11]
        self.assertTrue(template[0]["template"])
        checked = [s for s in data["sites"] if s["line"] == 21][0]
        self.assertEqual(checked["macro"], "CHECK")
        call = [s for s in data["sites"] if s["line"] == 20][0]
        self.assertIsNone(call["macro"])
        self.assertEqual(call["function_name"], "run(char *, Method, BOOL, int)")


if __name__ == "__main__":
    unittest.main()

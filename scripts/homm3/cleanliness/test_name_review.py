"""The naming review's scope, evidence and decision contract."""
from functools import cache
from pathlib import Path
import tempfile
from types import SimpleNamespace
import unittest

from homm3.analysis.native_census import Native
from homm3.cleanliness import name_review as nr


SOURCE = """
#define DC_ADDRESS(a,b) __attribute__((annotate("dc")))
#define PICK(x, y) ((x) + (y))
#if 0
#define OFF(arg) arg
int hidden;
#endif
// #define COMMENTED 1
typedef int Count;
enum Color { RED = 1 };
struct Window {
    typedef Count Width;
    int width;
    static Count total;
    int show(int declarationName);
};
Count Window::total = 0;
DC_ADDRESS(0x10, 4)
int Window::show(int amount) {
    static int clicks = 0;
    int result = width + amount;
    { int temp = 2; result += temp; }
    { int temp = 3; result += temp; }
done:
    return clicks + result;
}
int other(int amount) { return amount; }
"""


@cache
def cindex():
    from homm3.analysis.access_facts import load_cindex
    return load_cindex()


def scan(source=SOURCE):
    with tempfile.TemporaryDirectory() as folder:
        root = Path(folder)
        path = root / "example.cpp"
        path.write_text(source)
        data = nr.scan_unit(cindex(), path, ["-x", "c++", "--target=i686-pc-windows-msvc",
                                             "-fsyntax-only"], root, frozenset())
        data["source"] = path.name
        inventory = nr.Inventory()
        inventory.add(data)
        inventory.finish(root)
        return inventory


class InventoryTest(unittest.TestCase):
    def test_macro_argument_declaration_and_uses_share_spelling_offset(self):
        source = "#define DECL(name) int name\nDECL(width);\nint readWidth(){return width;}\n"
        marks = []
        for text in (source, source.replace("return width;", "return width + 1;")):
            inv = scan(text)
            self.assertEqual(inv.errors, [])
            item, = (d for d in inv.decls if d.name == "width")
            self.assertEqual(item.offset, text.index("width"))
            self.assertEqual(inv.refs[item.path, item.offset], {(item.path, text.rindex("width"))})
            marks.append(inv.fingerprint(item))
        self.assertNotEqual(*marks)

    def test_vc6_extensions_keep_the_original_declarations_and_uses(self):
        source = """int count(int* p) {
    if (p < 0) return 1;
    for (unsigned int index = 0; index < 3; ++index) {}
    for (index = 0; index < 3; ++index) p[index] = 2;
    return index;
}
int after() { return count(0); }
"""
        inv = scan(source)
        self.assertEqual(inv.errors, [])
        self.assertEqual(inv.extensions, [
            ("example.cpp", 2, "null pointer comparison"),
            ("example.cpp", 3, "loop counter index")])
        counter, = (d for d in inv.decls if d.name == "index")
        self.assertEqual(counter.offset, source.index("index"))
        self.assertEqual(counter.scope, "count")
        self.assertEqual(source[counter.start:counter.end], source[:source.index("\n}") + 2])
        uses = sorted(offset for _, offset in inv.refs[counter.path, counter.offset])
        self.assertEqual(len(uses), 7)
        self.assertTrue(all(source[i:i + 5] == "index" for i in uses))
        after, = (d for d in inv.decls if d.name == "after")
        self.assertEqual(after.offset, source.index("after"))
        self.assertEqual(source[after.start:after.end], "int after() { return count(0); }")

    def test_an_unrelated_diagnostic_cannot_extend_a_nested_scope(self):
        inv = scan("""int f() {
    { for (int i = 0; i < 3; ++i) {} }
    return i;
}""")
        self.assertEqual(inv.extensions, [])
        self.assertTrue(any("undeclared identifier 'i'" in text for _, _, text in inv.errors))

    def test_extension_retry_still_reports_other_errors(self):
        inv = scan("""int f() {
    for (int i = 0; i < 3; ++i) {}
    return missing + i;
}""")
        self.assertEqual(inv.extensions, [("example.cpp", 2, "loop counter i")])
        self.assertTrue(any("undeclared identifier 'missing'" in text
                            for _, _, text in inv.errors))

    def test_explicit_declarations_and_conditionals(self):
        inv = scan()
        self.assertEqual(inv.errors, [])
        found = {(d.kind, d.qualified, d.stage) for d in inv.decls}
        self.assertTrue({
            ("macro", "PICK", "definition"), ("macro-parameter", "PICK::x", "definition"),
            ("macro", "OFF", "inactive"), ("macro-parameter", "OFF::arg", "inactive"),
            ("function", "Window::show", "declaration"), ("function", "Window::show", "definition"),
            ("parameter", "Window::show::declarationName", "declaration"),
            ("parameter", "Window::show::amount", "definition"),
            ("typedef", "Count", "definition"), ("enumerator", "Color::RED", "definition"),
            ("local-static", "Window::show::clicks", "definition"),
            ("field", "Window::width", "definition"), ("label", "Window::show::done", "declaration"),
            ("static-field", "Window::total", "definition"),
        } <= found)
        self.assertNotIn("hidden", {d.name for d in inv.decls})
        self.assertNotIn("COMMENTED", {d.name for d in inv.decls})
        self.assertTrue(list(nr.inactive(inv)))
        self.assertEqual(len([d for d in inv.decls if d.name == "temp"]), 2)

    def test_identity_survives_line_drift_and_reviews_track_behavior(self):
        def marks(source):
            inv = scan(source)
            return {i: (d.qualified, inv.fingerprint(d)) for i, d in nr.identities(inv.decls)}
        original = marks(SOURCE)
        shifted = marks("\n// prefix\n" + SOURCE.replace("width +", "width /* ; } */ +"))
        self.assertEqual(original, shifted)
        revised = marks(SOURCE.replace("width +", "width -"))
        self.assertEqual(original.keys(), revised.keys())
        changed = {name for i, (name, mark) in original.items() if revised[i][1] != mark}
        self.assertTrue({"Window::width", "Window::show", "Window::show::result",
                         "Window::show::declarationName"} <= changed)
        self.assertNotIn("other::amount", changed)

    def test_only_scoped_spelling_evidence_counts(self):
        inv = scan()
        def var(kind, name):
            return SimpleNamespace(kind=kind, name=name)
        proc = SimpleNamespace(name="Window::show",
                               variables=[var("param", "this"), var("param", "__$ReturnUdt"),
                                          var("param", "amount"), var("local", "temp")])
        ev = nr.Evidence(inv, {16: proc}, [
            Native("dreamcast", "member", "Other", "width"),
            Native("dreamcast", "data", "", "width", module="example.obj"),
            Native("dreamcast", "member", "Window", "m_width"),
            Native("dreamcast", "member", "Window", "Width", detail="nested_type"),
        ])
        proof = {d.qualified: ev.classify(d)[0] for d in inv.decls}
        self.assertEqual(proof["Window::show::amount"], "attested")
        self.assertEqual(proof["Window::show::declarationName"], "candidate")
        self.assertEqual(proof["Window::show::temp"], "candidate")
        self.assertEqual(proof["Window::width"], "candidate")
        self.assertEqual(proof["Window::Width"], "attested")
        self.assertEqual(proof["other::amount"], "pending")
        self.assertEqual(proof["OFF::arg"], "inactive")

    def test_request_pointer_does_not_inherit_the_reply_spelling(self):
        def classify(name):
            inv = scan("""
#define DC_ADDRESS(a,b) __attribute__((annotate("dc")))
struct Request {};
struct Reply {};
DC_ADDRESS(0x10, 4)
void handle() { Request* packet = 0; }
""".replace("packet", name))
            proc = SimpleNamespace(name="handle", variables=[
                SimpleNamespace(kind="local", name="pMsg"),
                SimpleNamespace(kind="local", name="msg"),
            ])
            ev = nr.Evidence(inv, {16: proc}, [
                nr.LocalRecord(16, "pMsg", "Request *"),
                nr.LocalRecord(16, "msg", "Reply"),
            ])
            return ev.classify(next(d for d in inv.decls if d.kind == "local"))

        proof, citations, leads = classify("msg")
        self.assertEqual((proof, citations), ("candidate", ""))
        self.assertIn("pMsg has type Request *", leads)
        self.assertEqual(classify("pMsg")[0], "attested")

    def test_same_token_can_describe_a_different_local(self):
        inv = scan("""
#define DC_ADDRESS(a,b) __attribute__((annotate("dc")))
DC_ADDRESS(0x10, 4)
void handle() { int result = 0; char x = 0; int id = 0; const bool ok = true; }
""")
        types = {"result": "std::string", "x": "int", "id": "THeroID [2]",
                 "ok": "const unsigned char", "char_buffer": "char"}
        proc = SimpleNamespace(name="handle", variables=[
            SimpleNamespace(kind="local", name=n) for n in types
        ])
        ev = nr.Evidence(inv, {16: proc}, [
            nr.LocalRecord(16, name, ty) for name, ty in types.items()
        ])
        proof = {d.name: ev.classify(d) for d in inv.decls if d.kind == "local"}
        for name in ("result", "x", "id"):
            self.assertEqual(proof[name][:2], ("candidate", ""))
            self.assertIn(f"{name} has type {types[name]}", proof[name][2])
        self.assertIn("char_buffer has type char", proof["x"][2])
        self.assertEqual(proof["ok"][0], "attested")

    def test_nested_anonymous_enum_requires_owner_name_and_evaluated_value(self):
        inv = scan("struct Menu { enum { START = 2, SIZE }; }; struct Panel { enum { SIZE = 3 }; };")
        constants = [nr.NestedConstant("Menu", "SIZE", 3, 10, 11),
                     nr.NestedConstant("Menu", "START", 1, 10, 11)]
        ev = nr.Evidence(inv, {}, constants)
        rows = {d.qualified: ev.classify(d) for d in inv.decls}
        self.assertEqual(rows["Menu::SIZE"][0], "attested")
        self.assertIn("type 10 enum 11", rows["Menu::SIZE"][1])
        self.assertEqual(rows["Panel::SIZE"][0], "pending")
        self.assertEqual(rows["Menu::START"][0], "candidate")

    def test_reports_distinguish_attestation_exclusions_gaps_and_manual_review(self):
        inv = scan()
        identifier, d = next((i, d) for i, d in nr.identities(inv.decls) if d.name == "width")
        row = (identifier, inv.fingerprint(d), d.locator, "keep", "show reads width", "horizontal extent")
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            path = root / "decisions.tsv"
            nr._write(path, nr.HEADER, [row])
            facts = {"mac": [Native("mac", "class", "", "Window")], "hd": []}
            counts, invalid = nr.report(root, inv, facts, {}, {"vendor/tool.c"}, nr.Reviews(path))
            self.assertEqual(invalid, [])
            self.assertEqual(counts["attested"], 1)
            self.assertEqual(counts["reviewed"], 1)
            self.assertEqual(counts["inactive"], 2)
            self.assertGreater(counts["open"], 0)
            out = root / "build/name-review"
            self.assertEqual(len(list(nr._read(out / "open.tsv"))), counts["open"])
            self.assertEqual({row["kind"] for row in nr._read(out / "gaps.tsv")},
                             {"dc-claim", "evidence"})
            self.assertIn("vendor/tool.c", (out / "files.tsv").read_text())

    def test_inferred_report_lists_every_spelling_without_a_native_source(self):
        inv = scan()
        ids = {d.name: (i, d) for i, d in nr.identities(inv.decls)}
        rows = []
        for name, decision, rationale in (
                ("width", "nh3api", "NH3API calls the extent width."),
                ("total", "unresolved", "No reader is known. Settled by: a reader of the count."),
                ("RED", "native", "Mac names it.")):
            identifier, d = ids[name]
            rows.append((identifier, inv.fingerprint(d), d.locator, decision, "evidence", rationale))
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            path = root / "decisions.tsv"
            nr._write(path, nr.HEADER, rows)
            counts, invalid = nr.report(root, inv, {"mac": []}, {}, set(), nr.Reviews(path))
            self.assertEqual(invalid, [])
            listed = {r["locator"].split()[2]: r for r in nr._read(root / "build/name-review/inferred.tsv")}
            self.assertEqual(listed["Window::width"]["status"], "reviewed")
            self.assertEqual(listed["Window::total"]["settled_by"], "a reader of the count.")
            self.assertNotIn("RED", listed)
            self.assertEqual(listed["Window::show"]["decision"], "undecided")
            self.assertEqual((counts["inferred-nh3api"], counts["inferred-unsettled"]), (1, 0))

    def test_invalid_reviews_never_close_a_row(self):
        inv = scan()
        identifier, d = next((i, d) for i, d in nr.identities(inv.decls) if d.name == "width")
        mark = inv.fingerprint(d)
        row = (identifier, mark, d.locator, "keep", "show adds it to amount", "horizontal extent")
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "decisions.tsv"
            nr._write(path, nr.HEADER, [row])
            decisions = nr.Reviews(path)
            self.assertEqual(decisions.gaps()[0][1], "stale")
            self.assertEqual(decisions.check(identifier, d, mark, "pending")[0], "keep")
            self.assertEqual(decisions.gaps(), [])
            for rows, reason in (([row, row], "duplicate"), ([row[:-1]], "malformed"),
                                 ([(*row[:3], "guess", *row[4:])], "invalid"),
                                 ([(identifier, "old", *row[2:])], "changed")):
                nr._write(path, nr.HEADER, rows)
                decisions = nr.Reviews(path)
                self.assertEqual(decisions.check(identifier, d, mark, "pending")[0], "")
                self.assertEqual(decisions.gaps()[0][1], reason)


if __name__ == "__main__":
    unittest.main()

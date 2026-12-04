"""homm3 default-args: forwarding shapes, native grades, uniform trailing
constants, native overloads the tree lacks, claims and the libclang scan."""
from pathlib import Path
import tempfile
import unittest

from homm3.analysis import default_args as D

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


def params(*types):
    return [{"name": f"a{index}", "type": spelling} for index, spelling in enumerate(types)]


def fn(usr, name, types=(), **extra):
    return D.Function(usr=usr, name=name, params=params(*types), **extra)


def forward(callee, *args, **extra):
    fields = {"usr": callee.usr, "name": callee.name, "kind": callee.kind, "returns": False,
              "cast": False, "object": "self", "args": [list(a) for a in args]}
    fields.update(extra)
    return fields


def constant(value, text=None):
    return ("c", "i", value, text or str(value))


def site(callee, *args, file="src/a.cpp", line=1, caller="caller"):
    return D.Site(callee.usr, caller, file, line,
                  [None if a is None else ["i", a, str(a)] for a in args])


class ForwardShapeTests(unittest.TestCase):
    def setUp(self):
        self.long = fn("long", "W::Update", ("int", "int", "int", "int"))

    def test_trailing_constants_of_an_overload_are_convertible(self):
        short = fn("short", "W::Update", (), forward=forward(
            self.long, constant(0), constant(0), constant(800), constant(600)))
        shape = D.classify_forward(short, self.long)
        self.assertEqual((shape["kind"], shape["shape"]), ("overload", "trailing"))
        self.assertTrue(shape["convertible"])
        self.assertEqual(D.default_declaration(short, self.long),
                         "void Update(int a0 = 0, int a1 = 0, int a2 = 800, int a3 = 600)")

    def test_leading_parameters_pass_through(self):
        short = fn("short", "W::Update", ("int", "int"), forward=forward(
            self.long, ("p", 0), ("p", 1), constant(800), constant(600)))
        self.assertTrue(D.classify_forward(short, self.long)["convertible"])

    def test_constant_ahead_of_a_parameter_is_not_a_default(self):
        short = fn("short", "W::Update", ("int",), forward=forward(
            self.long, constant(0), ("p", 0), constant(800), constant(600)))
        shape = D.classify_forward(short, self.long)
        self.assertEqual(shape["shape"], "leading-constant")
        self.assertFalse(shape["convertible"])

    def test_reordered_dropped_and_computed_arguments(self):
        swapped = fn("s", "W::Update", ("int", "int"), forward=forward(
            self.long, ("p", 1), ("p", 0), constant(1), constant(2)))
        self.assertEqual(D.classify_forward(swapped, self.long)["shape"], "reordered")
        dropped = fn("d", "W::Update", ("int", "int"), forward=forward(
            self.long, ("p", 0), constant(1), constant(2), constant(3)))
        self.assertEqual(D.classify_forward(dropped, self.long)["shape"], "dropped")
        computed = fn("c", "W::Update", ("int",), forward=forward(
            self.long, ("p", 0), ("x", "m_y"), constant(2), constant(3)))
        self.assertEqual(D.classify_forward(computed, self.long)["shape"], "computed")

    def test_qualifier_differences_block_the_conversion(self):
        short = fn("short", "W::Update", (), result="int", forward=forward(
            self.long, constant(0), constant(0), constant(800), constant(600)))
        shape = D.classify_forward(short, self.long)
        self.assertFalse(shape["convertible"])
        self.assertIn("result int vs void", shape["blockers"])

    def test_other_names_and_objects_are_wrappers(self):
        other = fn("o", "W::Send", ("int", "int"))
        hide = fn("h", "W::Hide", (), forward=forward(other, constant(1), constant(6)))
        self.assertEqual(D.classify_forward(hide, other)["kind"], "constants")
        rename = fn("r", "W::Post", ("int", "int"), forward=forward(other, ("p", 0), ("p", 1)))
        self.assertEqual(D.classify_forward(rename, other)["kind"], "rename")
        member = fn("m", "W::Size", (), forward=forward(other, object="m_items"))
        self.assertEqual(D.classify_forward(member, other)["kind"], "delegate")
        ctor = fn("k", "W::W", ("int",), kind="CONSTRUCTOR",
                  forward=forward(other, ("p", 0), constant(0)))
        self.assertEqual(D.classify_forward(ctor, other)["kind"], "constructor")

    def test_a_body_that_is_not_one_call_has_no_shape(self):
        self.assertIsNone(D.classify_forward(fn("f", "W::f"), None))


class GradeTests(unittest.TestCase):
    def facts(self, methods=(), bodies=(), loki=()):
        return {"dc_methods": [list(m) for m in methods],
                "dc_bodies": [(0x100 + i, list(b), 0x20) for i, b in enumerate(bodies)],
                "loki": [list(s) for s in loki]}

    def test_long_only_method_list_is_default_arguments(self):
        grade, notes = D.grade(0, 4, self.facts(methods=[("int",) * 4]),
                               retail_body=False, mac_body=False)
        self.assertEqual(grade, "A")
        self.assertIn("dc-methods: long only", notes)

    def test_no_native_symbol_is_arithmetic_only(self):
        self.assertEqual(D.grade(0, 4, self.facts(), retail_body=False, mac_body=False)[0], "B")

    def test_both_declared_needs_the_reason(self):
        facts = self.facts(methods=[(), ("int",) * 4], bodies=[(), ("x", "y", "w", "h")])
        grade, notes = D.grade(0, 4, facts, retail_body=False, mac_body=False)
        self.assertEqual(grade, "C")
        self.assertIn("dc-body: short", notes)

    def test_a_retail_or_mac_body_is_an_overload(self):
        facts = self.facts(methods=[("int",) * 4])
        self.assertEqual(D.grade(0, 4, facts, retail_body=True, mac_body=False)[0], "D")
        self.assertEqual(D.grade(0, 4, facts, retail_body=False, mac_body=True)[0], "D")

    def test_loki_long_only_counts(self):
        grade, _notes = D.grade(1, 2, self.facts(loki=[("int", "bool")]),
                                retail_body=False, mac_body=False)
        self.assertEqual(grade, "A")


class NativeNameTests(unittest.TestCase):
    def test_demangled_signature(self):
        self.assertEqual(D.demangled_signature("TMapDoc::SetModifiedFlag(bool)"),
                         ("TMapDoc::SetModifiedFlag", ["bool"]))
        self.assertEqual(D.demangled_signature("A::f(void)"), ("A::f", []))
        self.assertEqual(D.demangled_signature("A::g(void (*)(int, int), T<a, b> const &) const"),
                         ("A::g", ["void (*)(int, int)", "T<a, b> const &"]))
        self.assertIsNone(D.demangled_signature("g_table"))

    def test_loki_table_keeps_each_signature_once(self):
        text = ("# comment\n"
                "0812\t10\tFUNC\tf__1Ai\tA::f(int)\n"
                "0813\t10\tFUNC\tf__1Aii\tA::f(int, int)\n"
                "0814\t10\tFUNC\tf__1Ai\tA::f(int)\n"
                "0815\t4\tOBJECT\tg\tA::g\n")
        self.assertEqual(D.read_loki(text), {"a::f": [["int"], ["int", "int"]]})

    def test_dreamcast_claim_supplies_the_native_spelling(self):
        native = D.Native(dc_methods={"w::updatescreen": [["int"] * 4]},
                          dc_names={0x10: "W::UpdateScreen"})
        ours = fn("u", "W::updateScreen", ("int",) * 4, dc=0x10)
        self.assertEqual(native.of(ours)["dc_methods"], [["int"] * 4])
        sibling = fn("v", "W::updateScreen", ())
        self.assertEqual(native.of(sibling, ours)["dc_methods"], [["int"] * 4])


class UniformTests(unittest.TestCase):
    def test_trailing_parameters_every_site_gives_one_constant(self):
        f = fn("f", "f", ("int", "int", "bool"))
        sites = [site(f, None, 3, 1), site(f, None, 3, 1), site(f, 7, 3, 1)]
        found = D.uniform_trailing(f, sites)
        self.assertEqual([c["index"] for c in found["constants"]], [1, 2])
        self.assertEqual(found["sites"], 3)

    def test_a_differing_or_computed_last_argument_ends_the_run(self):
        f = fn("f", "f", ("int", "bool"))
        self.assertIsNone(D.uniform_trailing(f, [site(f, 1, 1), site(f, 1, 0)]))
        self.assertIsNone(D.uniform_trailing(f, [site(f, 1, 1), site(f, 1, None)]))

    def test_default_spelled_out_by_some_sites(self):
        f = fn("f", "f", ("int", "int"), defaults={1: ["i", 1, "1"]})
        found = D.uniform_trailing(f, [site(f, None), site(f, None, 1)])
        self.assertEqual(found["constants"][0]["explicit"], 1)
        self.assertEqual(found["constants"][0]["default"], ["i", 1, "1"])
        # A site that overrides the default ends the run.
        self.assertIsNone(D.uniform_trailing(f, [site(f, None), site(f, None, 2)]))

    def test_sites_that_all_use_the_default_are_not_a_finding(self):
        f = fn("f", "f", ("int", "int"), defaults={1: ["i", 1, "1"]})
        self.assertIsNone(D.uniform_trailing(f, [site(f, None), site(f, None)]))

    def test_report_orders_overloaded_names_first(self):
        model = D.Model()
        plain = fn("p", "plain", ("int", "bool"))
        over = fn("o1", "W::draw", ("int", "bool"))
        other = fn("o2", "W::draw", ("int",))
        for function in (plain, over, other):
            model.functions[function.usr] = function
        for index in range(3):
            model.sites[plain.usr].append(site(plain, None, 1, line=index))
            model.sites[over.usr].append(site(over, None, 0, line=index))
        rows = D.find_uniform(model, min_sites=3)
        self.assertEqual([(r["function"].usr, r["kind"]) for r in rows],
                         [("o1", "has overloads"), ("p", "no overload")])


class MissingOverloadTests(unittest.TestCase):
    def test_accepts_counts_defaults_and_compares_indirection(self):
        f = fn("f", "W::Update", ("int", "int", "int", "int"),
               defaults={i: ["i", 0, "0"] for i in range(4)})
        self.assertTrue(D.accepts(f, []))
        self.assertTrue(D.accepts(f, ["int", "unsigned char"]))
        self.assertFalse(D.accepts(f, ["const SLimitData &"]))
        self.assertFalse(D.accepts(f, ["int"] * 6))

    def test_native_overload_the_tree_lacks(self):
        model = D.Model()
        ours = fn("d", "T::DoCommand", ("int", "unsigned char", "W *"))
        model.functions[ours.usr] = ours
        native = D.Native(dc_methods={"t::docommand": [
            ["int", "unsigned char"], ["int", "unsigned char", "W *"]]})
        rows = D.find_missing(model, native)
        self.assertEqual(len(rows), 1)
        self.assertEqual(rows[0]["kind"], "overload")
        self.assertEqual(rows[0]["absent"], [["int", "unsigned char"]])

    def test_default_arguments_cover_the_shorter_native_signature(self):
        model = D.Model()
        ours = fn("d", "T::DoCommand", ("int", "unsigned char", "W *"),
                  defaults={2: ["i", 0, "NULL"]})
        model.functions[ours.usr] = ours
        native = D.Native(dc_methods={"t::docommand": [
            ["int", "unsigned char"], ["int", "unsigned char", "W *"]]})
        self.assertEqual(D.find_missing(model, native), [])
        # ... which is what the reverse report then lists.
        self.assertEqual([r["function"].usr for r in D.find_reverse(model, native)], ["d"])

    def test_constructors_are_skipped_unless_asked_for(self):
        model = D.Model()
        ours = fn("c", "T::T", ("int",), kind="CONSTRUCTOR")
        model.functions[ours.usr] = ours
        native = D.Native(dc_methods={"t::t": [["int"], ["const T &"]]})
        self.assertEqual(D.find_missing(model, native), [])
        self.assertEqual(len(D.find_missing(model, native, constructors=True)), 1)


class ClaimTests(unittest.TestCase):
    def test_claims_above_and_at_the_definition(self):
        lines = ["// Comment.", "VA(0x00401000, 0x20)", "DC_ADDRESS(0x19b1f0, 0x3e)",
                 "void f() {}"]
        self.assertEqual(D.claims(lines, 4), {"VA": 0x401000, "DC_ADDRESS": 0x19b1f0})
        self.assertEqual(D.claims(lines, 2), {"VA": 0x401000, "DC_ADDRESS": 0x19b1f0})

    def test_va_at_counts_as_a_retail_body(self):
        lines = ["VA_AT(h3maped, 0x004587ed, 0x0a)", "MAC_ADDRESS(0x0186d8, 0x40)", "int g()"]
        self.assertEqual(D.claims(lines, 3), {"VA": 0x4587ed, "MAC_ADDRESS": 0x186d8})

    def test_an_unrelated_line_ends_the_block(self):
        lines = ["VA(0x00401000, 0x20)", "void f() {}", "", "void g() {}"]
        self.assertEqual(D.claims(lines, 4), {})


class ModelTests(unittest.TestCase):
    def test_declaration_and_definition_merge(self):
        model = D.Model()
        declared = {"usr": "u", "name": "W::U", "file": "include/w.h", "line": 3,
                    "definition": False, "method": True,
                    "params": [{"name": "x", "type": "int", "default": ["i", 0, "0"]}]}
        defined = {"usr": "u", "name": "W::U", "file": "src/w.cpp", "line": 9,
                   "definition": True, "in_class": False, "inline": False,
                   "params": [{"name": "x", "type": "int", "default": None}], "forward": None}
        model.add_declaration(declared, "game")
        function = model.add_declaration(defined, "h3maped")
        self.assertEqual(function.defaults, {0: ["i", 0, "0"]})
        self.assertEqual(function.declared, ("include/w.h", 3))
        self.assertEqual(function.defined, ("src/w.cpp", 9))
        self.assertEqual(function.images, {"game", "h3maped"})
        self.assertEqual(function.first_default, 0)

    def test_a_header_site_seen_by_two_units_is_one_site(self):
        model = D.Model()
        row = {"callee": "u", "caller": "c", "file": "include/w.h", "line": 5, "offset": 80,
               "args": []}
        model.add_call(row, "game", "a")
        model.add_call(row, "h3maped", "b")
        self.assertEqual(len(model.sites["u"]), 1)
        self.assertEqual(model.sites["u"][0].images, {"game", "h3maped"})
        self.assertEqual(model.sites["u"][0].units, {"a", "b"})


SOURCE = """\
enum { WIDE = 800 };
struct SLimit { int x; };
struct W {
    void Update() { Update(0, 0, WIDE, 600); }
    void Update(int x, int y, int w, int h);
    void Fade(int time, bool wait = true, int table[4] = 0);
    void Show() { Send(1, 2 | 4); }
    void Send(int a, int b);
    int Count() { return m_count.size(); }
    struct { int size(); } m_count;
    W(int a) { Init(a, -1); }
    void Init(int, int);
};
void g(W* w, int n) {
    w->Update();
    w->Update(1, n, WIDE, 600);
    w->Fade(n);
    w->Fade(n, false);
}
"""


class ScanTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        ci = _cindex()
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            (root / "t.cpp").write_text(SOURCE)
            facts = D.scan_unit(ci, root / "t.cpp", ["-std=c++14", "-fsyntax-only"], root)
        cls.model = D.Model()
        for row in facts["declarations"]:
            cls.model.add_declaration(row)
        for row in facts["calls"]:
            cls.model.add_call(row, unit="t")

    def named(self, display):
        return next(f for f in self.model.functions.values() if f.display == display)

    def test_forwarding_overload_is_found_with_its_constants(self):
        rows = [r for r in D.find_forwarders(self.model)
                if r["kind"] == "overload" and r["shape"] == "trailing"]
        self.assertEqual([r["function"].display for r in rows], ["Update()"])
        self.assertTrue(rows[0]["convertible"])
        self.assertEqual([c[1][1] for c in rows[0]["constants"]], [0, 0, 800, 600])
        self.assertEqual(D.default_declaration(rows[0]["function"], rows[0]["callee"]),
                         "void Update(int x = 0, int y = 0, int w = WIDE, int h = 600)")
        self.assertEqual(len(rows[0]["sites"]), 1)

    def test_default_arguments_are_read_from_the_equals_sign(self):
        fade = self.named("Fade(int, bool, int *)")
        self.assertEqual(sorted(fade.defaults), [1, 2])
        self.assertEqual(fade.defaults[1][:2], ["i", 1])
        self.assertEqual(self.named("Update(int, int, int, int)").defaults, {})

    def test_written_arguments_exclude_defaulted_ones(self):
        fade = self.named("Fade(int, bool, int *)")
        lengths = sorted(len(s.args) for s in self.model.sites[fade.usr])
        self.assertEqual(lengths, [1, 2])

    def test_call_constants_fold_enumerators(self):
        update = self.named("Update(int, int, int, int)")
        outside = [s for s in self.model.sites[update.usr] if s.caller.endswith("g#*$@S@W#I#")]
        self.assertEqual(len(outside), 1)
        self.assertEqual([a and a[1] for a in outside[0].args], [1, None, 800, 600])

    def test_wrappers_and_delegates(self):
        kinds = {r["function"].display: (r["kind"], r["shape"])
                 for r in D.find_forwarders(self.model)}
        self.assertEqual(kinds["Show()"], ("constants", "trailing"))
        self.assertEqual(kinds["Count()"], ("delegate", "trailing"))
        self.assertEqual(kinds["W(int)"], ("constructor", "trailing"))
        names = [r["function"].display for r in D.find_wrappers(self.model)]
        self.assertIn("Show()", names)
        self.assertNotIn("Count()", names)
        self.assertNotIn("Update()", names)


if __name__ == "__main__":
    unittest.main()

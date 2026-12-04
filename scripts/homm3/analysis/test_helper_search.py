"""homm3 helper-search: tree normalization, helper patterns, unification,
statement-run search, clusters, annotations and the ledger join."""
import tempfile
import unittest
from pathlib import Path

from homm3.analysis import helper_search as H


def T(*parts):
    return tuple(parts)


THIS = H.THIS_OBJ


def member(name, obj=THIS):
    return (".", name, obj)


def fn(name, body, **extra):
    fields = dict(display=name, mangled="", file="src/x.cpp", line=1, end=2,
                  kind="CXX_METHOD", method=True, static=False, in_class=False,
                  params=[], result="int")
    fields.update(extra)
    return H.Function(name=name, body=body, **fields)


class UnifyTests(unittest.TestCase):
    def test_metavariable_binds_consistently(self):
        pattern = ("+", "", (H.META, "P0"), (H.META, "P0"))
        self.assertIsNotNone(H.unify(pattern, ("+", "", ("l", "a"), ("l", "a")), {}))
        self.assertIsNone(H.unify(pattern, ("+", "", ("l", "a"), ("l", "b")), {}))

    def test_commutative_operands_match_in_either_order(self):
        pattern = ("==", "", member("A::m"), ("i", "3"))
        target = ("==", "", ("i", "3"), member("A::m"))
        self.assertIsNotNone(H.unify(H.to_pattern(pattern), target, {}))

    def test_non_commutative_order_is_kept(self):
        pattern = ("-", "", (H.META, "P0"), ("i", "1"))
        self.assertIsNone(H.unify(pattern, ("-", "", ("i", "1"), ("l", "x")), {}))

    def test_this_object_binds_a_pointer_dereference(self):
        helper = H.to_pattern(member("A::m"))
        target = member("A::m", ("*", "", ("l", "p")))
        env = H.unify(helper, target, {})
        self.assertEqual(env["S"], ("*", "", ("l", "p")))

    def test_bare_this_matches_the_pointer_itself(self):
        helper = H.to_pattern(("call", "f", ("this", "")))
        env = H.unify(helper, ("call", "f", ("l", "p")), {})
        self.assertEqual(env["S"], ("*", "", ("l", "p")))

    def test_helper_local_binds_only_a_variable(self):
        pattern = (H.META, "Lit")
        self.assertIsNotNone(H.unify(pattern, ("l", "x"), {}))
        self.assertIsNone(H.unify(pattern, ("i", "0"), {}))


class PatternTests(unittest.TestCase):
    def test_return_expression_helper(self):
        body = ("{}", "", ("return", "", ("[]", "", member("A::cells"), ("p", "0"))))
        [pattern] = H.helper_patterns(fn("A::cell", body))
        self.assertEqual(pattern.form, "expr")
        self.assertEqual(pattern.trees[0], ("[]", "", ("." , "A::cells", H.SELF), (H.META, "P0")))
        self.assertEqual(pattern.size, 2)

    def test_if_return_pair_becomes_ternary_and_condition(self):
        body = ("{}", "",
                ("if", "", ("==", "", ("p", "0"), ("i", "-1")),
                 ("return", "", ("i", "0"))),
                ("return", "", ("[]", "", member("A::v"), ("p", "0"))))
        forms = [p.form for p in H.helper_patterns(fn("A::get", body))]
        self.assertEqual(forms, ["ternary", "cond"])

    def test_bool_if_return_pair_is_its_condition(self):
        body = ("{}", "", ("if", "", ("<", "", ("p", "0"), ("i", "3")),
                           ("return", "", ("b", "true")), ("return", "", ("b", "false"))))
        [pattern] = H.helper_patterns(fn("ok", body))
        self.assertEqual(pattern.form, "expr")

    def test_void_statement_list(self):
        body = ("{}", "", ("=", "", member("P::x"), ("p", "0")),
                ("=", "", member("P::y"), ("p", "1")))
        [pattern] = H.helper_patterns(fn("P::set", body))
        self.assertEqual(pattern.form, "stmts")
        self.assertEqual(len(pattern.trees), 2)


class SearchTests(unittest.TestCase):
    def setUp(self):
        self.helper = fn("P::set", ("{}", "", ("=", "", member("P::x"), ("p", "0")),
                                    ("=", "", member("P::y"), ("p", "1"))))
        obj = ("*", "", ("l", "pt"))
        self.caller = fn("caller", ("{}", "",
                                    ("decl", "pt", ("call", "make")),
                                    ("=", "", member("P::x", obj), ("i", "4")),
                                    ("=", "", member("P::y", obj), ("i", "5")),
                                    ("call", "use", ("l", "pt"))))
        self.other = fn("other", ("{}", "", ("=", "", member("P::x", obj), ("i", "4"))))

    def test_statement_run_is_found_with_bindings(self):
        families = H.find_helper_matches([self.helper, self.caller, self.other])
        [family] = [f for f in families if f["helpers"][0] is self.helper]
        [site] = family["sites"]
        self.assertIs(site["caller"], self.caller)
        self.assertEqual(site["bindings"]["P0"], "4")

    def test_identical_helpers_form_one_family_without_self_matches(self):
        twin = fn("Q::set", self.helper.body, file="src/y.cpp")
        [family] = H.find_helper_matches([self.helper, twin, self.caller])
        self.assertEqual({h.name for h in family["helpers"]}, {"P::set", "Q::set"})
        self.assertEqual([s["caller"].name for s in family["sites"]], ["caller"])

    def test_count_calls(self):
        self.assertEqual(H.count_calls(self.caller, fn("use", ("{}", ""))), 1)


class ClusterTests(unittest.TestCase):
    def test_canonical_renames_variables_by_first_use(self):
        a = ("+", "", ("l", "x"), ("p", "0"))
        b = ("+", "", ("l", "y"), ("p", "2"))
        self.assertEqual(H.canonical(a), H.canonical(b))

    def test_repeated_statement_in_three_functions_clusters(self):
        stmt = ("call", "g", ("call", "h", (".", "A::a", ("*", "", ("l", "q")))),
                ("call", "k", ("i", "1"), ("i", "2")))
        functions = [fn(f"f{i}", ("{}", "", stmt), file=f"src/f{i}.cpp") for i in range(3)]
        clusters = H.find_clusters(functions, min_size=4, min_functions=3)
        self.assertTrue(clusters)
        self.assertEqual(clusters[0]["functions"], 3)


class SourceTests(unittest.TestCase):
    def test_annotations_read_macros_above_and_at_the_extent(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / "a.cpp").write_text(
                "// note\nDC_ADDRESS(0x10, 0x4)\nVA(0x00401000, 0x20)\n"
                "MAC_ADDRESS(0x20, 0x8)\nint f()\n{ return 0; }\n")
            self.assertEqual(H.annotations(root, "a.cpp", 3, {}),
                             {"VA": 0x401000, "MAC_ADDRESS": 0x20, "DC_ADDRESS": 0x10})
            self.assertEqual(H.annotations(root, "a.cpp", 5, {}),
                             {"VA": 0x401000, "MAC_ADDRESS": 0x20, "DC_ADDRESS": 0x10})

    def test_destructor_joins_the_ledger_by_class(self):
        self.assertEqual(H.ledger_key("??_DTDialogBox@@QAEXXZ"), "dtor:TDialogBox")
        self.assertEqual(H.ledger_key("?f@@YAXXZ"), "?f@@YAXXZ")


class BuilderTests(unittest.TestCase):
    """libclang normalization on a small source (skipped without libclang)."""

    @classmethod
    def setUpClass(cls):
        try:
            from homm3.analysis.access_facts import find_libclang
            if not find_libclang():
                raise unittest.SkipTest("no libclang")
            from homm3.analysis.access_facts import load_cindex
            cls.ci = load_cindex()
        except (ImportError, SystemExit, OSError) as error:
            raise unittest.SkipTest(f"libclang unavailable: {error}")

    def build(self, source):
        ci = self.ci
        unit = ci.Index.create().parse("t.cpp", args=["-xc++", "-std=c++98"],
                                       unsaved_files=[("t.cpp", source)])
        builder = H.Builder(ci, lambda name: "t.cpp")
        out = {}
        pending = list(unit.cursor.get_children())
        while pending:
            cursor = pending.pop()
            if cursor.kind in (ci.CursorKind.CXX_METHOD, ci.CursorKind.FUNCTION_DECL) \
                    and cursor.is_definition():
                out[cursor.spelling] = builder.function(cursor)["body"]
            elif cursor.kind == ci.CursorKind.STRUCT_DECL:
                pending.extend(cursor.get_children())
        return {k: H.freeze(v) for k, v in out.items()}

    def test_member_access_paths_and_enumerators(self):
        bodies = self.build(
            "enum E { K = 5 };\n"
            "struct A { int m; A* n; int get() { return this->m + K; }"
            " int via() { return n->m > 2; } };\n")
        self.assertEqual(bodies["get"], ("{}", "", ("return", "", (
            "+", "", (".", "A::m", THIS), ("i", "5")))))
        self.assertEqual(bodies["via"], ("{}", "", ("return", "", (
            "<", "", ("i", "2"), (".", "A::m", ("*", "", (".", "A::n", THIS)))))))

    def test_calls_carry_the_object_and_drop_casts(self):
        bodies = self.build(
            "struct A { int f(int); int g(A* p) { return f((char)1) + p->f(2); } };\n")
        self.assertEqual(bodies["g"], ("{}", "", ("return", "", (
            "+", "", ("call", "A::f", THIS, ("i", "1")),
            ("call", "A::f", ("*", "", ("p", "0")), ("i", "2"))))))


if __name__ == "__main__":
    unittest.main()

"""The integer value map joins declaration uses, never just equal spellings."""
from contextlib import redirect_stderr, redirect_stdout
import csv
import io
import json
from pathlib import Path
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import patch

from homm3.analysis import enum_contexts
from homm3.analysis import enum_values as ev
from homm3.analysis.test_enum_contexts import _scan


def _groups(source, threshold=6, repeats=1):
    data, census = _scan({"src/a.cpp": source})
    if data["errors"]:
        raise AssertionError(data["first_errors"])
    values = ev.ValueMap()
    for _ in range(repeats):
        values.add(data, "game")
    return values.groups(census.entries, census.joined.facts.display, threshold)


class ValueTests(unittest.TestCase):
    def test_incomplete_cache_cannot_replace_the_reports(self):
        opts = SimpleNamespace(duplicates=False, value=[], summary=True, json=False,
                               no_cache=True)
        with tempfile.TemporaryDirectory() as d:
            root = Path(d)
            for state in ("missing", "stale"):
                facts = enum_contexts.Facts()
                facts.units = 1
                getattr(facts, state).append("game:src/b.cpp")
                with patch.object(enum_contexts, "load", return_value=facts), \
                        redirect_stderr(text := io.StringIO()):
                    self.assertEqual(ev.run(root, opts), 2)
                self.assertIn(f"1 {state}", text.getvalue())
            self.assertFalse(list(root.iterdir()))

    def test_exact_member_and_domain(self):
        groups = _groups("""
            struct A { enum { ID = 1 }; }; struct B { enum { ID = 2 }; };
            enum Kind { FIRST = 1, SECOND };
            int field, other;
            void f() { field = FIRST; field = A::ID; field = 1; field = 2;
                       other = B::ID; }
        """, repeats=2)
        one, two = sorted(groups, key=lambda g: g["value"])
        self.assertEqual(one["domains"], 2)
        self.assertEqual(one["shared_named_contexts"], 1)
        self.assertEqual(one["shared_literal_contexts"], 1)
        r, = one["collisions"]
        self.assertEqual(r["context"], "field")
        self.assertEqual(len(r["literals"]), 1)
        self.assertEqual(len(r["references"]), 2)
        self.assertEqual(two["domains"], 2)
        self.assertEqual(two["collisions"], [])  # SECOND was never assigned to field

    def test_declaration_name_is_a_macro_argument(self):
        groups = _groups("""#define NUM(name) enum { name = 5 }
#define CONST(name) const int name = 5
#define WRAP(x) ((x))
NUM(TOKEN);
CONST(ITEM);
int field;
void f() { field = TOKEN; field = WRAP(ITEM); field = WRAP(TOKEN); }
""")
        group, = groups
        by_name = {m["name"]: m for m in group["members"]}
        self.assertEqual(by_name["TOKEN"]["where"], "src/a.cpp:4:5")
        self.assertEqual(by_name["ITEM"]["where"], "src/a.cpp:5:7")
        self.assertEqual(len(by_name["TOKEN"]["references"]), 2)
        self.assertEqual(len(by_name["ITEM"]["references"]), 1)

    def test_constant_expressions_and_macro_expansions(self):
        groups = _groups("""
            #define FLAG (1 << 2)
            #define UNUSED (sizeof(int) + 1)
            #define TEXT "four"
            #define CALL(x) (x)
            struct A { static const int cap = sizeof(int); };
            enum Mask { BIT = FLAG, ALSO = BIT };
            int flags;
            void f() { const Mask local = BIT;
                       flags = FLAG; flags = A::cap; flags = local; flags = 4;
                       flags = CALL(4); }
        """, threshold=2)
        by_value = {g["value"]: g for g in groups}
        self.assertEqual(set(by_value), {4, 5})
        self.assertEqual(by_value[5]["members"][0]["name"], "UNUSED")
        four = by_value[4]
        self.assertEqual({m["name"] for m in four["members"]},
                         {"FLAG", "BIT", "ALSO", "cap", "local"})
        self.assertEqual(four["domains"], 4)
        match, = four["collisions"]
        # Both the direct store and CALL(4) store a physical literal.
        self.assertEqual(len(match["literals"]), 2)
        self.assertTrue(match["transport"])
        self.assertEqual({k.rsplit("::", 1)[1] for k in match["references"]},
                         {"cap", "FLAG", "local"})

    def test_object_macros_are_valued_as_whole_expressions(self):
        groups = _groups("""
            #define NO_LOCATION Point(-1, -1, -1)
            #define CHANNEL 7
            #define GET_VALUE (read(CHANNEL) + 1)
            #define PICK 3, 5
            #define BOARD grid[2][4]
            #define BIT (1 << 2)
            #define PASS(x) (x)
            struct Point { Point(int x, int y, int z); };
            struct T { int BOARD; };
            int read(int);
            int add(int, int);
            int work() { return GET_VALUE + add(PICK) + PASS(BIT); }
            Point missing() { return NO_LOCATION; }
        """)
        # A constructor's arguments, array bounds and pieces of an
        # unevaluated expression are not values of the macro itself.
        self.assertEqual([(m["name"], g["value"]) for g in groups for m in g["members"]],
                         [("BIT", 4), ("CHANNEL", 7)])
        self.assertEqual(len(groups[0]["members"][0]["references"]), 1)

    def test_offsets_are_not_values_of_the_enclosing_argument_or_index(self):
        groups = _groups("""
            enum Victory { NONE = -1, FIRST = 0, SECOND = 1 };
            int dialog[3], selected;
            void pick(int kind);
            void f() {
                selected = SECOND;
                selected += 1;
                if (selected + 1 == 1) pick(FIRST + 1);
                pick(SECOND + 1);
                pick(1);
                dialog[FIRST + 1] = dialog[SECOND];
            }
        """)
        one = next(g for g in groups if g["value"] == 1)
        self.assertEqual(one["collisions"], [])
        self.assertEqual(set(one["members"][0]["contexts"]),
                         {"game:dialog[]", "game:selected"})

    def test_images_and_header_variants_stay_separate(self):
        values = ev.ValueMap()
        for image, value in (("game", 1), ("editor", 2)):
            data, census = _scan({"src/a.cpp": f"""
                enum Choice {{ PICK = {value} }};
                int field;
                void f() {{ field = PICK; field = {3 - value}; }}
            """})
            data["source"] = "src/a.cpp"
            values.add(data, image)
        groups = values.groups(census.entries, census.joined.facts.display, 6)
        self.assertEqual([g["value"] for g in groups], [1, 2])
        for g, image in zip(groups, ("game", "editor")):
            self.assertEqual(g["members"][0]["units"], [f"{image}:src/a.cpp"])
            self.assertEqual(g["collisions"], [])

    def test_local_declarations_and_redefined_alias(self):
        groups = _groups("""
            #define ALIAS OTHER
            #define OTHER -3
            int field;
            void f() { field = ALIAS; field = -3; }
            #undef OTHER
            #define OTHER 2
            void g() { field = ALIAS; field = 2; }
            void h() { { const int x = 1; field=x; } { const int x = 1; field=x; } field=1; }
        """)
        uses = {g["value"]: g["collisions"][0]["references"] for g in groups}
        self.assertEqual(len(uses[1]), 2)
        for value, line in ((-3, 5), (2, 8)):
            (label, sites), = uses[value].items()
            self.assertTrue(label.endswith("::ALIAS"))
            self.assertEqual(len(sites), 1)
            self.assertIn(f"src/a.cpp:{line}:", sites[0])

    def test_inventory_and_selection(self):
        groups = _groups("""
            enum First { ALIAS = 0, ALSO = 0, EMPTY = -1 };
            #if 0
            enum Inactive { OFF = -1 };
            #endif
            int field;
            void f() { field = EMPTY; field = -1; }
        """)
        opts = SimpleNamespace(duplicates=True, value=[], summary=False, json=True)
        text = io.StringIO()
        with redirect_stdout(text):
            ev.show(groups, opts)
        selected, = json.loads(text.getvalue())
        self.assertEqual(selected["value"], -1)
        self.assertEqual(selected["shared_named_contexts"], 0)
        self.assertEqual(selected["shared_literal_contexts"], 1)
        self.assertEqual([m["name"] for m in selected["members"] if not m["units"]], ["OFF"])
        opts.value = [0]
        opts.duplicates = False
        with redirect_stdout(text := io.StringIO()):
            ev.show(groups, opts)
        self.assertEqual(json.loads(text.getvalue())[0]["domains"], 1)
        opts.value = [-1]
        opts.json = False
        with redirect_stdout(text := io.StringIO()):
            ev.show(groups, opts)
        self.assertIn("1 inventory-only", text.getvalue())
        self.assertIn("game  field", text.getvalue())
        self.assertIn("literal  store@src/a.cpp:", text.getvalue())
        with tempfile.TemporaryDirectory() as d:
            out = Path(d)
            ev.write_reports(groups, out)
            self.assertEqual(json.loads((out / "constant_values.json").read_text()), groups)
            with (out / "enum_value_collisions.tsv").open() as f:
                collision, = csv.DictReader(f, delimiter="\t")
            self.assertEqual(collision["context"], "field")
            self.assertIn("inventory-only", (out / "constant_values.tsv").read_text())


if __name__ == "__main__":
    unittest.main()

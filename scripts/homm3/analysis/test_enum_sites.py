"""The complete integer map is broader than the resolved collision list."""
from contextlib import redirect_stderr, redirect_stdout
import csv
import io
import json
from pathlib import Path
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import patch

from homm3.analysis import enum_census, enum_contexts, enum_sites, enum_values
from homm3.analysis.test_enum_contexts import _scan


class LiteralTests(unittest.TestCase):
    def test_only_integer_tokens_in_code(self):
        source = """// 5
            const char* text = "5";
            VA_AT(game, 5, 5)
            VA_COMPGEN_AT(editor, 5, 5, name, unused)
            OD_ADDRESS(5, 5)
            DC_LOC(5, 5)
            DATA_COMPGEN(5, name, 5);
            #if 0
            array[05u] = 0x5L; /* 5 */
            #endif
            float f = 5.0f;
            char ch = '5';
        """
        sites = list(enum_sites.integers(source))
        self.assertEqual([(v, spelling) for v, _, _, spelling in sites],
                         [(5, '5'), (0, '0'), (5, '05u'), (5, '0x5L')])
        for _, line, col, spelling in sites:
            self.assertTrue(source.splitlines()[line - 1][col - 1:].startswith(spelling))

    def test_negative_literal_and_subtraction(self):
        source = """#define NONE -5
            enum E { LOW = -0x5 };
            int a[] = { -5, x - 5, (x) - 5, x-- - 5, 5 - 5 };
            void f() { return -5; }
        """
        self.assertEqual([v for v, *_ in enum_sites.integers(source)],
                         [-5, -5, -5, 5, 5, 5, 5, 5, -5])

    def test_integer_cast_and_function_call(self):
        source = "int a[] = { (short)-1, (unsigned char) -1, get()-1, (x)-1, sizeof(int)-1 };"
        self.assertEqual([v for v, *_ in enum_sites.integers(source)], [-1, -1, 1, 1, 1])

    def test_literal_cache_reuses_tokens_but_rejoins_active_contexts(self):
        with tempfile.TemporaryDirectory() as d:
            root = Path(d)
            file = root / "src/a.cpp"
            file.parent.mkdir()
            file.write_text("int a = 5;")
            self.assertFalse(enum_sites.Sites().scan(root)[5][0]["roles"])
            sites = enum_sites.Sites()
            sites.raw[5, "src/a.cpp", 1, 9].add(("game", "store"))
            with patch.object(enum_sites, "integers", wraps=enum_sites.integers) as scan:
                self.assertEqual(sites.scan(root)[5][0]["roles"], ["game:store"])
                scan.assert_not_called()
                file.write_text("int a = 7;")
                self.assertEqual(list(sites.scan(root)), [7])
                scan.assert_called_once()
                self.assertEqual(list(sites.scan(root, use_cache=False)), [7])
                self.assertEqual(scan.call_count, 2)


class UseTests(unittest.TestCase):
    def test_expansion_marks_a_macro_starting_with_the_member_name(self):
        body = """enum E { FIVE = 5 };
            #define FIVE_PLUS(x) (FIVE + (x))
            int x = FIVE_PLUS(3) + FIVE;
        """
        unit = "src/a.cpp"
        data, _ = _scan({unit: body})
        self.assertFalse(data["errors"], data["first_errors"])
        values = enum_values.ValueMap()
        values.add(data, "game")
        values.sites.lines[unit] = body.splitlines()
        member, = values.units
        expansion, direct = values.sites.references(member)
        self.assertTrue(expansion["expansion"])
        self.assertNotIn("expansion", direct)

    def test_warm_query_checks_sources_facts_and_generated_reports(self):
        body = "enum E { FIVE = 5 }; int x = FIVE;"
        unit = "src/a.cpp"
        data, _ = _scan({unit: body})
        options = SimpleNamespace(duplicates=False, value=[5], summary=False, json=True,
                                  cross_file=False, no_cache=False)
        with tempfile.TemporaryDirectory() as d, \
                patch.object(enum_census, "UNITS", {"game": "units.toml"}):
            root = Path(d)
            (root / "units.toml").write_text(f'[[unit]]\nsource = "{unit}"\n')
            (root / unit).parent.mkdir()
            (root / unit).write_text(body)
            facts = enum_contexts.fact_path(root, "game", unit)
            facts.parent.mkdir(parents=True)
            data.update(source=unit, version=enum_contexts.FACTS_VERSION,
                        closure=enum_contexts.closure_hash(root, unit, {}, {}))
            facts.write_text(json.dumps(data))
            with redirect_stdout(first := io.StringIO()):
                self.assertEqual(enum_values.run(root, options), 0)
            with patch.object(enum_contexts, "load", wraps=enum_contexts.load) as load:
                with redirect_stdout(second := io.StringIO()):
                    self.assertEqual(enum_values.run(root, options), 0)
                load.assert_not_called()
                self.assertEqual(first.getvalue(), second.getvalue())
                sites = root / enum_census.REPORT_DIR / "constant_sites.tsv"
                sites.write_text("truncated")
                with redirect_stdout(io.StringIO()):
                    self.assertEqual(enum_values.run(root, options), 0)
                self.assertIn("FIVE", sites.read_text())
                load.assert_called_once()
            with redirect_stderr(io.StringIO()), redirect_stdout(io.StringIO()):
                (root / unit).write_text(body.replace("5", "6"))
                self.assertEqual(enum_values.run(root, options), 2)
                (root / unit).write_text(body)
                facts.write_text(json.dumps(dict(data, errors=1)))
                self.assertEqual(enum_values.run(root, options), 1)
                facts.unlink()
                self.assertEqual(enum_values.run(root, options), 2)

    def test_alias_is_visible_without_claiming_an_independent_use(self):
        data, _ = _scan({"src/a.cpp": "enum A { X = 5 }; enum B { Y = X };"})
        self.assertFalse(data["errors"], data["first_errors"])
        facts = enum_contexts.Facts()
        facts.add(data)
        self.assertFalse(facts.refs)
        values = enum_values.ValueMap()
        values.add(data, "game")
        group, = values.groups([], facts.display, 6)
        first, second = group["members"]
        self.assertEqual(first["references"][0]["roles"], ["game:alias"])
        self.assertFalse(second["references"])
        self.assertFalse(group["collisions"])

    def test_named_uses_and_plain_sites_survive_without_collisions(self):
        files = {
            "include/shared.h": """enum A { N = 5 };
                enum B { OTHER = 0x5 };
                #define COUNT 05
                inline int width() { return N * 2; }
            """,
            "src/x.cpp": """#include "shared.h"
                int x[COUNT], y[N];
                int f(int a) { return OTHER + a * 5 + 5; }
            """,
            "src/y.cpp": """#include "shared.h"
                int z[N];
                #if 0
                int hidden = 77777;
                #endif
            """,
        }
        with tempfile.TemporaryDirectory() as d:
            root = Path(d)
            for path, body in files.items():
                (root / path).parent.mkdir(exist_ok=True)
                (root / path).write_text(body)
            values = enum_values.ValueMap()
            for src in ("src/x.cpp", "src/y.cpp"):
                data, census = _scan(files, src)
                self.assertFalse(data["errors"], data["first_errors"])
                data["source"] = src
                values.add(data, "game")
            groups = values.groups(census.entries, census.joined.facts.display, 6, root)
            by_value = {g["value"]: g for g in groups}
            five = by_value[5]
            self.assertFalse(five["collisions"])
            self.assertEqual(len(five["literals"]), 5)
            self.assertEqual([s["spelling"] for s in five["literals"]],
                             ["5", "0x5", "05", "5", "5"])
            self.assertNotEqual(five["literals"][-1]["column"], five["literals"][-2]["column"])
            refs = {m["name"]: m["references"] for m in five["members"]}
            self.assertEqual([m["files"] for m in five["members"]], [3, 1, 1])
            self.assertEqual(five["members"][0]["name"], "N")
            self.assertEqual([r["path"] for r in refs["N"]],
                             ["include/shared.h", "src/x.cpp", "src/y.cpp"])
            self.assertEqual(len(refs["COUNT"]), 1)
            self.assertEqual(len(refs["OTHER"]), 1)
            self.assertFalse(by_value[77777]["members"])
            self.assertEqual(by_value[77777]["literals"][0]["source"], "int hidden = 77777;")
            enum_values.write_reports(groups, root)
            with (root / "constant_sites.tsv").open() as stream:
                rows = list(csv.DictReader(stream, delimiter="\t"))
            self.assertEqual(len([r for r in rows if r["value"] == "5"]), 10)
            options = SimpleNamespace(duplicates=False, value=[5], summary=False, json=False)
            with redirect_stdout(text := io.StringIO()):
                enum_values.show(groups, options)
            self.assertIn("3 uses in 3 files", text.getvalue())
            self.assertIn("return OTHER + a * 5 + 5", text.getvalue())
            self.assertNotIn("hidden", text.getvalue())

    def test_numeric_field_extent_meets_named_loop_bound(self):
        files = {
            "include/slots.h": """enum { SLOT_COUNT = 7 };
                struct Bar { int slots[7]; int other[7]; };
                void reset(Bar& bar);
            """,
            "src/x.cpp": """#include "slots.h"
                void reset(Bar& bar) {
                    for (int i = 0; i < SLOT_COUNT; ++i) bar.slots[i] = 0;
                }
            """,
        }
        data, census = _scan(files, "src/x.cpp")
        self.assertFalse(data["errors"], data["first_errors"])
        values = enum_values.ValueMap()
        values.add(data, "game")
        row, = values.cross_file(census.joined.facts.display, 6)
        self.assertEqual((row["value"], row["files"]), (7, 2))
        self.assertIn("Bar::slots", row["context"])
        self.assertIn("SLOT_COUNT", next(iter(row["references"])))
        self.assertEqual(row["literals"], ["extent@include/slots.h:2:40"])

    def test_first_side_does_not_meet_first_stack(self):
        data, census = _scan({
            "include/battle.h": """enum Side { ATTACKER = 0, SIDES = 2 };
                enum Slot { FIRST_STACK = 0, STACKS = 2 };
                struct Battle { int armies[2][2]; };
                inline int attack(Battle& b) { return b.armies[ATTACKER][FIRST_STACK]; }
            """,
            "src/a.cpp": """#include "battle.h"
                void reset(Battle& b) {
                    for (int i = 0; i < SIDES; ++i)
                        for (int j = 0; j < STACKS; ++j)
                            b.armies[i][j] = 0;
                }
                int first(Battle& b, int side) { return b.armies[side][0]; }
            """,
        })
        self.assertFalse(data["errors"], data["first_errors"])
        values = enum_values.ValueMap()
        values.add(data, "game")
        rows = {(r["value"], r["context"]): r
                for r in values.cross_file(census.joined.facts.display, 6)}
        self.assertEqual(set(rows), {(2, "Battle::armies[]"), (2, "Battle::armies[][]"),
                                     (0, "Battle::armies[][]")})
        for key, name, column in [("Battle::armies[]", "SIDES", 44),
                                  ("Battle::armies[][]", "STACKS", 47)]:
            row = rows[2, key]
            member, = row["references"]
            self.assertIn(name, member)
            self.assertEqual(row["literals"], [f"extent@include/battle.h:3:{column}"])
        member, = rows[0, "Battle::armies[][]"]["references"]
        self.assertIn("FIRST_STACK", member)

    def test_shared_receiver_is_physical_and_image_specific(self):
        files = {
            "include/shared.h": """enum Choice { FIRST = 5 };
                void select(int option);
                void delay(int seconds);
                inline void first() { select(FIRST); }
            """,
            "src/x.cpp": """#include "shared.h"
                void x() { select(5); delay(5); }
            """,
            "src/y.cpp": """#include "shared.h"
                void y() { delay(5); }
            """,
        }
        values = enum_values.ValueMap()
        displays = {}
        for src in ("src/x.cpp", "src/y.cpp"):
            data, census = _scan(files, src)
            self.assertFalse(data["errors"], data["first_errors"])
            displays.update(data["displays"])
            data["source"] = src
            values.add(data, "game")
            if src == "src/y.cpp":
                values.add(data, "editor")
        rows = list(values.cross_file(displays.get, 6))
        self.assertEqual(len(rows), 2)
        self.assertTrue(all(r["image"] == "game" and r["files"] == 2 for r in rows))
        mixed, raw = sorted(rows, key=lambda row: len(row["literals"]))
        self.assertEqual(len(mixed["references"]), 1)
        self.assertEqual(len(next(iter(mixed["references"].values()))), 1)
        self.assertEqual(len(raw["literals"]), 2)
        self.assertFalse(raw["references"])
        options = SimpleNamespace(value=[5], json=True, summary=False, min_files=None,
                                  mixed=False)
        with redirect_stdout(text := io.StringIO()):
            enum_sites.show_cross_file(rows, options)
        self.assertEqual(json.loads(text.getvalue()), rows)

    def test_prioritize_shared_uses(self):
        mixed = dict(value=5, files=3, references={"FIVE": ["a", "b"]}, literals=["c"])
        rows = [dict(mixed, files=4, references={}), mixed, dict(mixed, value=6),
                dict(mixed, files=2), dict(mixed, references={"X": ["a"], "Y": ["b", "c"]},
                                           literals=[])]

        def display(root, args):
            self.assertTrue(args.cross_file)
            enum_sites.show_cross_file(rows, args)
            return 0

        def query(*args):
            with patch.object(enum_values, "run", display), redirect_stdout(io.StringIO()) as out:
                self.assertEqual(enum_census.main(args), 0)
            return out.getvalue()

        self.assertEqual(json.loads(query("--min-files", "3", "--mixed", "--value", "5",
                                         "--json")), [mixed])
        self.assertEqual(json.loads(query("--mixed", "--json")), rows[1:4])
        self.assertEqual(query("--min-files", "4", "--summary"), "1 cross-file context\n")
        self.assertEqual(query("--cross-file", "--summary"), "5 cross-file contexts\n")
        for args in (["--min-files", "1"], ["--mixed", "--duplicates"]):
            with self.subTest(args=args), redirect_stderr(io.StringIO()), self.assertRaises(
                    SystemExit) as error:
                enum_census.main(args)
            self.assertEqual(error.exception.code, 2)


if __name__ == "__main__":
    unittest.main()

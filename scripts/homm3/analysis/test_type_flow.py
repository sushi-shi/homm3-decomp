"""Small compiler inputs for the type-flow tool, independent of the VC6 build."""
from contextlib import redirect_stderr, redirect_stdout
import csv
import io
import json
import os
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

from homm3.analysis import type_flow as flow
from homm3.analysis import type_flow_scan as scan


def inventory(*items):
    return {name: flow.Contract(domain, name, storage, "-", extent[0] if extent else "-",
                                extent[1] if len(extent) > 1 else "-", "fixture")
            for domain, name, storage, *extent in items}


def compile_sources(sources):
    from homm3.analysis.access_facts import load_cindex
    try:
        ci = load_cindex()
    except (Exception, SystemExit) as exc:
        raise unittest.SkipTest(f"libclang unavailable: {exc}")
    graph = flow.Graph()
    with tempfile.TemporaryDirectory() as directory:
        root = Path(directory).resolve() / "project"
        for name, source in sources.items():
            path = root / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text(source)
        args = ["-x", "c++", "-std=c++98", "-target", "i686-pc-windows-msvc",
                "-fms-extensions", "-I" + str(root / "include"), "-I" + directory]
        for name in sources:
            if name.endswith(".cpp"):
                graph.add(name, scan.scan_unit(ci, root / name, args, root))
    return graph


def fixture(code, *contracts, headers=None):
    graph = compile_sources({"src/main.cpp": code, **(headers or {})})
    roots, domains, boundaries, report = flow.analyse(graph, inventory(*contracts), {})
    if report["errors"]:
        raise AssertionError(report["errors"])
    return graph, roots, domains, boundaries


class Transfers(unittest.TestCase):
    def test_mask_mixing_is_not_a_copy(self):
        graph, _, domains, boundaries = fixture("""
            enum Seat { Red = 0, Green = 1 };
            enum Flag { Open = 1, Remote = 2 };
            void f(int mask) {
                int mixed = Open | Green;
                mask |= Green;
                mask ^= Open;
                int good = Open & Remote;
            }
        """, ("seat", "enum Seat", "32"), ("flags", "enum Flag", "32"), ("flags", "f#0", "int"))
        self.assertEqual({(b.source, b.target, b.rule) for b in boundaries},
                         {("Flag::Open", "Seat::Green", "bitwise"), ("f#0", "Seat::Green", "bitwise")})
        self.assertFalse({"f::mixed", "f::good"} & {graph.decls[k].name for k in domains})

    def test_file_io_selects_between_rows(self):
        _, _, _, boundaries = fixture("""
            struct File { unsigned read(void*, unsigned); unsigned write(const void*, unsigned); };
            short a[2], b[2];
            void f(File& io, bool flag) {
                io.read(&(flag ? a : b)[0], 2);
                io.write(&(flag ? b : a)[1], 2);
            }
        """, ("hero", "a", "short[2]", "literal"), ("town", "b", "short[2]", "literal"))
        self.assertEqual({(k.domain, k.rule, k.context) for k in boundaries},
                         {(d, "io", op + " in f") for d in ("hero", "town") for op in ("read", "write")})

    def test_selected_lvalues_keep_storage_and_block_inference(self):
        graph, _, domains, boundaries = fixture("""
            void f(bool pick, int hero, int town) {
                int local = hero;
                (pick ? local : town) = hero;
                (pick ? (unsigned char&)hero : (unsigned char&)town) = town;
            }
        """, ("hero", "f#1", "int"), ("town", "f#2", "int"))
        self.assertNotIn("f::local", {graph.decls[key].name for key in domains})
        self.assertIn(("f#1", "f#2", "domain"),
                      {(b.source, b.target, b.rule) for b in boundaries})
        self.assertIn(("f#2", "f#1", "domain+narrow"),
                      {(b.source, b.target, b.rule) for b in boundaries})

    def test_selected_rows_keep_both_read_and_write_transfers(self):
        graph, _, domains, boundaries = fixture("""
            char a[2][2], b[2][2];
            void f(bool flag, int value, int i) {
                (flag ? a : b)[i][0] = value;
                (flag ? a[i][1] : b[i][1]) = value;
                int mixed = (flag ? a : b)[i][0];
                int known = (flag ? a : a)[i][1];
            }
        """, ("hero", "a", "char[2][2]", "literal,literal"),
            ("town", "b", "char[2][2]", "literal,literal"), ("count", "f#1", "int"))
        self.assertEqual({b.target: len(es) for b, es in boundaries.items() if b.rule == "domain+narrow"},
                         {"a": 2, "b": 2})
        by_name = {graph.decls[k].name: d for k, d in domains.items()}
        self.assertNotIn("f::mixed", by_name)
        self.assertEqual(by_name["f::known"], "hero")

    def test_literal_comparisons_retain_casts_and_unsigned_promotions(self):
        _, _, _, boundaries = fixture("""
            enum Hero { A };
            bool f(int seat) {
                return seat < 8u || (unsigned char)seat == 0 || (Hero)0 == seat
                    || -1 == (unsigned short)seat || seat > 0;
            }
        """, ("seat", "f#0", "int"), ("hero", "enum Hero", "32"))
        self.assertEqual({(b.source, b.target, b.conversion) for b in boundaries}, {
            ("f#0", "8", "int -> unsigned int (implicit) < unsigned int"),
            ("f#0", "0", "int -> unsigned char == int"),
            ("0", "f#0", "int -> Hero == int"),
            ("-1", "f#0", "int == int -> unsigned short")})

    def test_literal_range_writes_check_storage_without_inferring_values(self):
        graph, _, domains, boundaries = fixture("""
            struct Point { short x:10; unsigned int level:2; };
            unsigned char ids[4] = {0, 255, 256, -1};
            void take(signed char value);
            unsigned char f(Point &p, int input) {
                p.x = -512; p.x = 511; p.x = -513; p.x = +512;
                p.level = 3; p.level = 4;
                take(-128); take(-129);
                int copy = input; copy = 0;
                short other = -99999;
                ids[1] = (unsigned char)-1;
                return -1;
            }
        """, ("tile", "Point::x", "short:10"), ("level", "Point::level", "unsigned int:2"),
            ("id", "ids", "unsigned char[4]", "literal"), ("id", "take#0", "signed char"),
            ("id", "f()", "unsigned char"), ("id", "f#1", "int"))
        self.assertEqual({(b.source, b.target) for b in boundaries if b.rule == "narrow"},
                         {("-513", "Point::x"), ("512", "Point::x"), ("4", "Point::level"),
                          ("256", "ids"), ("-1", "ids"), ("-129", "take#0"), ("-1", "f()")})
        self.assertEqual({(b.source, b.target, b.rule) for b in boundaries if b.rule != "narrow"},
                         {("f#1", "f::copy", "untyped-target")})
        for name in ("f::copy", "f::other"):
            key, = flow.select(graph, domains, name, None)
            self.assertNotIn(key, domains)
            self.assertIn(key, graph.blocked)
        self.assertFalse(any(d.kind == "literal" and d.value in (0, 255, -512, 511, -128)
                             for d in graph.decls.values()))

    def test_literal_range_keeps_unsigned_values_above_signed_maximum(self):
        _, _, _, boundaries = fixture("""
            unsigned long long wide;
            unsigned int normal;
            void f() { wide = 0xffffffffffffffffULL; normal = -1ULL; }
        """, ("wide", "wide", "unsigned long long"), ("normal", "normal", "unsigned int"))
        key, = boundaries
        self.assertEqual((key.rule, key.source, key.target), ("narrow", str(2**64 - 1), "normal"))

    def test_constant_index_range_checks_each_array_dimension(self):
        _, _, _, boundaries = fixture("""
            int grid[2][4], unrelated[4];
            void f(int (&ref)[2][4], int a[2][4], int *ptr) {
                grid[1][3] = 0;
                grid[2][-1] = 0;
                4[grid[0]] = 0;
                (*ref)[5] = 0;
                ref[-2][0] = 0;
                a[42][4] = 0;
                ptr[-1] = 0;
                unrelated[4] = 0;
                grid[(unsigned char)256][0] = 0;
                int *end = &(grid[0][4]);
                int *bad = &grid[0][5];
                int size = sizeof(grid[6][7]);
            }
        """, ("tile", "grid", "int[2][4]", "literal,literal", "x,y"),
            ("tile", "f#0", "int (&)[2][4]", "literal,literal"),
            ("tile", "f#1", "int[2][4]", "literal,literal"), ("tile", "f#2", "int *"))
        self.assertEqual({b.rule for b in boundaries}, {"index-range"})
        self.assertEqual({(b.target, b.source, e.dimension, e.index_limit)
                          for b, edges in boundaries.items() for e in edges},
                         {("grid", "2", 0, 2), ("grid", "-1", 1, 4), ("grid", "4", 1, 4),
                          ("grid", "5", 1, 4), ("f#0", "-2", 0, 2), ("f#0", "5", 1, 4),
                          ("f#1", "4", 1, 4)})

    def test_constant_index_range_keeps_named_sources(self):
        _, _, _, boundaries = fixture("""
            #define COUNT 4
            enum { OUT = 5 };
            const int below = -1;
            int data[COUNT];
            void f() { data[COUNT] = 0; data[OUT] = 0; data[below] = 0; }
        """, ("slot", "COUNT", "int"), ("slot", "below", "const int"),
            ("different", "OUT", "enum:32"), ("item", "data", "int[4]", "COUNT", "slot"))
        self.assertEqual({(b.source, b.rule) for b in boundaries},
                         {("COUNT", "index-range"), ("below", "index-range"), ("OUT", "index+range")})

    def test_conditional_subscripts_and_address_of_assignment(self):
        _, _, _, boundaries = fixture("""
            enum { OUT=3 };
            int a[3];
            void f(bool c) {
                a[c ? 3 : 0] = 1;
                a[c ? OUT : 2] = 1;
                int *ok = &a[c ? 3 : OUT];
                int *bad = &a[c ? 4 : OUT];
                int *write = &(a[3] = 1);
            }
        """, ("tile", "a", "int[3]", "literal"))
        self.assertEqual({(b.source, b.rule, e.line, e.index_limit)
                          for b, edges in boundaries.items() for e in edges},
                         {(name, "index-range", line, 3) for name, line in
                          [("3", 5), ("OUT", 6), ("4", 8), ("3", 9)]})

    def test_constant_qualifiers_through_typedef(self):
        graph, _, _, boundaries = fixture("""
            typedef const int C;
            typedef volatile int V;
            C n = 3;
            const V changing = 3;
            int a[3];
            unsigned char b;
            void f() { a[n] = 0; a[changing] = 0; b = n; }
        """, ("tile", "a", "int[3]", "literal"), ("count", "b", "unsigned char"))
        self.assertEqual({d.name: d.value for d in graph.decls.values() if d.name in ("n", "changing")},
                         {"n": 3, "changing": None})
        self.assertEqual({(b.source, b.rule) for b in boundaries},
                         {("n", "index-range"), ("n", "untyped-source")})

    def test_alias_chain_preserves_named_and_literal_array_dimensions(self):
        graph, _, _, boundaries = fixture("""
            enum { ROWS=2, COLUMNS=3 };
            typedef int Row[COLUMNS];
            typedef Row Alias;
            typedef Alias Table[ROWS];
            typedef int Fixed[3];
            struct S { Table cells; Row other[ROWS]; Fixed raw; };
            void f(S &s) { s.cells[1][3] = 0; s.raw[3] = 1; }
        """, ("tile", "S::cells", "int[2][3]", "ROWS,COLUMNS"),
            ("tile", "S::other", "int[2][3]", "ROWS,COLUMNS"), ("tile", "S::raw", "int[3]", "literal"))
        self.assertEqual({(b.target, b.rule) for b in boundaries},
                         {("S::cells", "index-range"), ("S::raw", "index-range")})
        self.assertEqual({graph.selector(e.source) for e in graph.edges
                          if e.role == "extent" and graph.selector(e.target) == "S::cells"},
                         {"ROWS", "COLUMNS"})

    def test_parameter_redeclaration_keeps_all_written_extents(self):
        graph = compile_sources({"src/main.cpp": """
            enum { N = 3 };
            void f(int row[N]);
            void f(int row[N+1]) {}
        """})
        _, errors = graph.roots(inventory(("tile", "f#0", "int[3]", "N")))
        self.assertTrue(any("int[4]" in e for e in errors), errors)

    def test_multi_unit_fixed_point_and_parameter_identity(self):
        graph = compile_sources({
            "include/shared.h": """
                enum Hero { A };
                struct Player { Hero slot[2]; };
                int copy(int value);
                int copy(double other);
                inline int get(Player p) { return copy(p.slot[0]); }
            """,
            "src/use.cpp": """
                #include "shared.h"
                int use(Player p) { int id = get(p); return id; }
            """,
            "src/impl.cpp": """
                #include "shared.h"
                int copy(int renamed) { int local; local = renamed; return local; }
                int copy(double other) { return 0; }
            """,
        })
        roots, domains, boundaries, report = flow.analyse(
            graph, inventory(("hero", "enum Hero", "32")), {})
        self.assertEqual(report["errors"], [])
        self.assertEqual(report["propagated"], 6)
        self.assertEqual({graph.decls[k].name for k in domains.keys() - roots.keys()},
                         {"copy#0", "copy::local", "copy()", "get()", "use::id", "use()"})
        self.assertEqual([(k.target, k.rule, len(v)) for k, v in boundaries.items()],
                         [("copy#0", "erased", 1)])
        self.assertEqual(len(flow.select(graph, domains, "copy#0", None)), 2)
        self.assertEqual(len(flow.select(graph, domains, "copy#0", "hero")), 1)
        self.assertEqual(next(iter(boundaries)).context, "argument in get to int (int)")
        seed = flow.select(graph, domains, "Player::slot", None)
        self.assertEqual(flow.follow(graph.copies, seed), seed | (domains.keys() - roots.keys()))

    def test_chained_assignments_and_comma_expressions(self):
        graph, _, domains, boundaries = fixture("""
            void take(short);
            bool f(int hero, int town) {
                int current, other;
                short remaining;
                remaining = current = hero;
                take((0, current = hero));
                int casted = (0, (short)(current = hero));
                return (0, current = hero) == (0, other = town);
            }
        """, ("hero", "f#0", "int"), ("town", "f#1", "int"),
            ("town", "f::remaining", "short"), ("town", "take#0", "short"))
        self.assertFalse(flow.select(graph, domains, "f::casted", "hero"))
        self.assertEqual({(k.source, k.target, k.rule) for k in boundaries},
                         {("f::current", "f::remaining", "domain+narrow"),
                          ("f::current", "take#0", "domain+narrow"),
                          ("f::current", "f::casted", "narrow"),
                          ("f::current", "f::other", "compare")})

    def test_operator_calls_do_not_escape_the_callee(self):
        _, _, _, boundaries = fixture("""
            struct W { int operator[](int x) { return x; } };
            int operator+(const W &, int x) { return x; }
            int f(W w, int a) { return w[a]; }
            int g(W w, int a) { return w + a; }
        """, ("hero", "f#1", "int"), ("town", "f()", "int"),
            ("hero", "g#1", "int"), ("town", "g()", "int"))
        self.assertEqual({(k.source, k.target, k.rule) for k in boundaries},
                         {("W::operator[]()", "f()", "domain"), ("operator+()", "g()", "domain")})

    def test_blockers_and_conditional_writers(self):
        graph, roots, domains, _ = fixture("""
            enum Hero { A, B };
            enum Town { C };
            void change(int &);
            void f(bool cond) {
                int ok = cond ? A : B;
                int mixed = A; if (cond) mixed = C;
                int computed = A; computed = ok + 1;
                int casted = static_cast<int>(A);
                int partial = cond ? A : 0;
                int counter = A; ++counter;
                int number = A; number += 1;
                int escaped = A; int *addr = &escaped;
                int indirect = A; change(indirect);
                int alias = A; int &ref = alias;
                int loop = A; loop = loop;
            }
        """, ("hero", "enum Hero", "32"), ("town", "enum Town", "32"))
        self.assertEqual([graph.decls[k].name for k in domains.keys() - roots.keys()], ["f::ok"])

    def test_mutable_aliases_macros_and_dynamic_calls(self):
        graph, roots, domains, _ = fixture("""
            enum Hero { A, B };
            #define STEP(v) ((v)++)
            struct Alias { int &ref; };
            struct Base { virtual int id() { return A; } };
            int &get() { static int n = A; return n; }
            void write(int &);
            int indirect(int i) { return i; }
            void use(bool c, Base *p, void (*fp)(int&)) {
                int a = A, b = B; (c ? a : b) = 2;
                int x = A, y = B; int &r = c ? x : y;
                int z = A; Alias alias = { z };
                int m = A; STEP(m);
                int n = B; fp(n);
                int j = B; (0, j) = 5;
                int k = A; (k = B) = 5;
                int result = p->id();
                int (*q)(int) = indirect;
                int v = indirect(A); q(3);
            }
        """, ("hero", "enum Hero", "32"))
        self.assertEqual([graph.decls[k].name for k in domains.keys() - roots.keys()], [])

    def test_member_pointer_calls_preserve_mutable_and_const_parameters(self):
        graph, roots, domains, boundaries = fixture("""
            struct M {};
            typedef void (M::*Operation)(const int&, int&) const;
            void use(M &m, M *p, Operation op, int id) {
                int keep = id, a = id, b = id;
                (m.*op)(keep, a);
                (p->*op)(keep, b);
                int afterA = a, afterB = b, afterKeep = keep;
            }
        """, ("hero", "use#3", "int"))
        self.assertEqual({graph.selector(k) for k in domains.keys() - roots.keys()},
                         {"use::keep", "use::afterKeep"})
        self.assertEqual({(k.rule, k.target) for k in boundaries},
                         {("untyped-target", "use::a"), ("untyped-target", "use::b")})

    def test_reference_arguments_of_returned_callbacks_and_variadic_operators(self):
        graph, roots, domains, boundaries = fixture("""
            typedef void (*Callback)(int&);
            Callback get(int);
            Callback &borrow();
            struct Write { void operator()(int&, ...) const; };
            void use(int id, Write w) {
                int a = id, b = id, c = id, d = id;
                get(id)(a);
                borrow()(b);
                w(c, 0);
                w.operator()(d, 0);
            }
        """, ("hero", "use#0", "int"))
        self.assertEqual({graph.selector(k) for k in domains.keys() - roots.keys()}, {"get#0"})
        self.assertEqual({(k.rule, k.target) for k in boundaries},
                         {("untyped-target", "use::" + name) for name in "abcd"})
        self.assertEqual({graph.selector(edge.source) for edge in graph.edges
                          if graph.selector(edge.target) == "Write::operator()#0"},
                         {"use::c", "use::d"})

    def test_basename_and_enum_name_collisions(self):
        graph = compile_sources({
            "include/shared.h": "enum Hero { A }; enum Town { B };",
            "src/one/test.cpp": """
                #include <shared.h>
                static int id(int t){return t;}
                int a(){return id(A);}
                int local(){enum Hero { C }; int n = C; return n;}
            """,
            "src/two/test.cpp": """
                #include <shared.h>
                static int id(int t){return t;}
                int b(){return id(B);}
            """,
        })
        _, domains, _, report = flow.analyse(
            graph, inventory(("hero", "enum Hero", "32"), ("town", "enum Town", "32")), {})
        self.assertEqual(report["errors"], [])
        self.assertEqual(len(flow.select(graph, domains, "id#0", None)), 2)
        self.assertEqual(len(flow.select(graph, domains, "a()", "hero")), 1)
        self.assertEqual(len(flow.select(graph, domains, "b()", "town")), 1)
        self.assertFalse(flow.select(graph, domains, "local()", "hero"))

    def test_static_forward_declaration_joins_its_definition(self):
        graph, _, domains, boundaries = fixture("""
            #include "copy.h"
            int hero;
            short save() { return copy(hero); }
            static int copy(int value) { return value; }
        """, ("hero", "hero", "int"), headers={"src/copy.h": "static int copy(int);"})
        for name in ("copy#0", "copy()"):
            key, = flow.select(graph, domains, name, None)
            self.assertEqual(domains[key], "hero")
        key, = boundaries
        self.assertEqual((key.rule, key.source, key.target), ("narrow", "copy()", "save()"))

    def test_constant_definitions_and_overload_selectors(self):
        graph = compile_sources({
            "include/shared.h": """
                extern const unsigned portraits;
                struct Hero { void init(short); void init(const char*); };
                int flags(int);
                unsigned short flags(int, int, int);
            """,
            "src/use.cpp": '#include "shared.h"\nunsigned n(){ return portraits; }',
            "src/defs.cpp": '#include "shared.h"\nconst unsigned portraits = 163;',
        })
        specs = inventory(("count", "portraits", "const unsigned int"),
                          ("id", "Hero::init(short)#0", "short"),
                          ("flags", "flags/3()", "unsigned short"))
        specs["portraits"] = specs["portraits"]._replace(value="163")
        roots, errors = graph.roots(specs)
        self.assertEqual(errors, [])
        self.assertEqual(len(roots), 3)
        self.assertIn("ambiguous", graph.roots(inventory(("id", "Hero::init/1#0", "short")))[1][0])

    def test_const_overloads_can_be_named_independently(self):
        graph = compile_sources({"src/map.cpp": """
            struct Map {
                int cell(int x);
                int cell(int x) const;
            };
        """})
        roots, errors = graph.roots(inventory(
            ("x", "Map::cell(int)#0", "int"), ("x", "Map::cell(int) const#0", "int"),
            ("cell", "Map::cell(int)", "int"), ("cell", "Map::cell(int) const", "int")))
        self.assertFalse(errors)
        self.assertEqual(len(roots), 4)
        self.assertEqual(len(flow.select(graph, roots, "Map::cell(int) const#0", None)), 1)
        self.assertIn("ambiguous", graph.roots(inventory(("x", "Map::cell/1#0", "int")))[1][0])

    def test_enum_family_rejects_conflicting_members_across_units(self):
        graph = compile_sources({"src/a.cpp": "enum Hero { NONE=-1 }; Hero a;",
                                 "src/b.cpp": "enum Hero { NONE=-2 }; Hero b;"})
        roots, errors = graph.roots(inventory(("hero", "enum Hero", "32"), ("other", "a", "Hero")))
        self.assertEqual(len(errors), 1)
        self.assertIn("Hero::NONE: incompatible", errors[0])
        self.assertIn("src/a.cpp:1 Hero = -1", errors[0])
        self.assertIn("src/b.cpp:1 Hero = -2", errors[0])
        self.assertEqual({graph.selector(k) for k in flow.select(graph, roots, "enum Hero", None)},
                         {"a", "b", "Hero::NONE"})

    def test_pointer_elements_and_reversed_subscripts(self):
        _, _, _, boundaries = fixture("""
            enum Town { B };
            unsigned short *ids;
            void f(Town t) {
                unsigned char a = ids[0], b = *ids;
                t[ids] = t;
                unsigned short *other = ids;
            }
        """, ("town", "enum Town", "32"), ("hero", "ids", "unsigned short *", "-", "hero"))
        self.assertEqual({(k.source, k.target, k.rule) for k in boundaries},
                         {("ids[]", "f::a", "narrow"), ("ids[]", "f::b", "narrow"),
                          ("f#0", "ids[]", "domain+narrow"), ("f#0", "ids", "index")})

    def test_direct_pointer_copies_keep_only_the_element_domain(self):
        graph, roots, domains, boundaries = fixture("""
            struct File { void write(const void *, unsigned); };
            unsigned short *GetMapExtraPtr();
            unsigned short *other;
            void use(File &f, bool flag) {
                unsigned short *tmp = GetMapExtraPtr(), *p;
                p = tmp;
                f.write(&p, 4);
                f.write(p, 2);
                unsigned char value = *p;
                unsigned short *mixed = flag ? tmp : other;
                unsigned short *escaped = tmp, **alias = &escaped;
                unsigned short *moved = tmp; ++moved;
                unsigned short *casted = (unsigned short *)tmp;
                unsigned char a = *mixed, b = *escaped, c = *moved, d = *casted;
            }
        """, ("map-extra", "GetMapExtraPtr()", "unsigned short *"), ("other", "other", "unsigned short *"))
        self.assertEqual({(k.rule, k.source, k.target) for k in boundaries},
                         {("io", "use::p[]", "File::write#0"), ("narrow", "use::p[]", "use::value")})
        self.assertEqual({graph.selector(k) for k in domains.keys() - roots.keys()}, {"use::p[]", "use::value"})
        seed = flow.select(graph, domains, "GetMapExtraPtr()", None)
        self.assertEqual(flow.follow(graph.copies, seed), seed | (domains.keys() - roots.keys()))
        last = flow.select(graph, domains, "use::value", None)
        self.assertEqual(flow.follow(graph.copies, last, upstream=True), seed | (domains.keys() - roots.keys()))
        self.assertTrue(all(k in graph.decls for pair in graph.copies for k in pair))

    def test_pointer_elements_keep_overload_and_shadow_identity(self):
        graph, _, domains, boundaries = fixture("""
            unsigned short *read(int);
            unsigned short *read(double);
            void f() {
                unsigned char out;
                out = *read(0);
                out = *read(1.0);
                { unsigned short *ids; out = ids[0]; }
                { unsigned short *ids; out = *ids; }
            }
        """, ("hero", "f::out", "unsigned char"))
        self.assertEqual(len(boundaries), 4)
        self.assertEqual({k.context for k in boundaries},
                         {f"assign in f from {src} (untyped source)" for src in
                          ("unsigned short *(int)", "unsigned short *(double)", "local 1", "local 2")})
        for n in (1, 2):
            name = f"f::ids@{n}[]"
            key, = flow.select(graph, domains, name, None)
            self.assertEqual(graph.selector(key), name)

    def test_intermediate_cast_domain_and_signedness(self):
        _, _, _, boundaries = fixture("""
            enum Hero { A };
            enum Town { T };
            void save(unsigned char);
            long f(short m) { return (unsigned short)m; }
            bool g(int n, Hero h) {
                save(static_cast<Hero>(n));
                return h == (Town)n;
            }
        """, ("hero", "enum Hero", "32"), ("town", "enum Town", "32"),
            ("count", "f#0", "short"))
        self.assertEqual({(k.rule, k.domain, k.conversion) for k in boundaries},
                         {("sign", "count", "short -> unsigned short -> long"),
                          ("narrow+erased+ordinal", "hero", "int -> Hero -> unsigned char"),
                          ("compare", "hero/town", "Hero == int -> Town")})

    def test_sign_change_after_widening(self):
        _, _, _, boundaries = fixture("""
            signed char save(unsigned char id) { return (int)id; }
            unsigned short load(signed char seat) { return (int)seat; }
            unsigned char copy(unsigned char id) { return (int)id; }
        """, ("id", "save#0", "unsigned char"), ("id", "save()", "signed char"),
            ("seat", "load#0", "signed char"), ("seat", "load()", "unsigned short"),
            ("id", "copy#0", "unsigned char"), ("id", "copy()", "unsigned char"))
        self.assertEqual({(k.rule, k.conversion) for k in boundaries}, {
            ("sign", "unsigned char -> int -> signed char"),
            ("sign", "signed char -> int -> unsigned short")})

    def test_reinterpreted_destination_checks_access_width_and_blocks_inference(self):
        code = """
            enum Hero { A, B=500 };
            int f() { int x=A; reinterpret_cast<unsigned char&>(x)=B; return x; }
        """
        graph, _, domains, boundaries = fixture(code, ("hero", "enum Hero", "32"))
        for name in ("f::x", "f()"):
            self.assertFalse(flow.select(graph, domains, name, "hero"))
        self.assertIn("narrow+erased", {k.rule for k in boundaries})
        _, _, _, boundaries = fixture(code, ("hero", "enum Hero", "32"), ("hero", "f::x", "int"))
        key, = boundaries
        self.assertEqual((key.rule, key.conversion), ("narrow", "Hero -> unsigned char (int storage)"))

    def test_enum_values_check_ranges_including_casts(self):
        graph, _, _, boundaries = fixture("""
            enum Id { NONE=-1, LAST=255, COUNT=256 };
            enum { N = 2 };
            unsigned char ids[N] = {LAST, COUNT};
            void f(bool c) {
                ids[0] = NONE;
                int x = (unsigned char)(c ? COUNT : LAST);
                signed char y = LAST;
            }
        """, ("id", "enum Id", "32"), ("id", "ids", "unsigned char[2]", "N"))
        self.assertEqual({(k.source, k.target) for k in boundaries},
                         {("Id::COUNT", "ids"), ("Id::NONE", "ids"),
                          ("Id::COUNT", "f::x"), ("Id::LAST", "f::x"), ("Id::LAST", "f::y")})
        self.assertEqual({k.rule for k in boundaries if k.target == "f::x"},
                         {"narrow+erased", "erased"})
        counts = inventory(("count", "N", "enum:32"))
        counts["N"] = counts["N"]._replace(value="2")
        self.assertFalse(graph.roots(counts)[1])
        counts["N"] = counts["N"]._replace(value="3")
        self.assertIn("N is 2, expected 3", graph.roots(counts)[1][0])

    def test_unsized_declaration_only_omits_first_extent(self):
        graph = compile_sources({"src/decl.cpp": "extern short items[];",
                                 "src/data.cpp": "int items[2];"})
        expected = inventory(("item", "items", "int[2]", "literal"))
        self.assertIn("incompatible", graph.roots(expected)[1][0])
        self.assertTrue(flow.compatible("int[][3]", "int[2][3]"))
        self.assertFalse(flow.compatible("int[][3]", "int[2][4]"))
        self.assertFalse(flow.compatible("int[]", "short[2]"))

    def test_unsized_extern_retains_template_and_trailing_bounds(self):
        source = """
            template<int N> struct Mask {};
            enum { PLAYERS=8, HEROES=2, SLOTS=7, RESOURCES=7 };
            extern Mask<PLAYERS> table[][SLOTS];
            extern Mask<8> table[][SLOTS];
            extern Mask<PLAYERS> table[][RESOURCES];
        """
        spec = inventory(("masks", "table", "Mask<8>[2][7]", "PLAYERS,HEROES,SLOTS"))
        definition = "Mask<PLAYERS> table[HEROES][SLOTS];"
        for suffix in ("", definition):
            graph = compile_sources({"src/main.cpp": source + suffix})
            self.assertFalse(graph.errors)
            _, errors = graph.roots(spec, partial=not suffix)
            self.assertEqual(len(errors), 2)
            self.assertIn("literal,[],SLOTS", errors[0])
            self.assertIn("PLAYERS,[],RESOURCES", errors[1])

    def test_explicit_and_mixed_writers_still_require_review(self):
        graph, _, domains, boundaries = fixture("""
            enum Id { A };
            struct Record { int code; };
            void use(int raw, Record &r, Id id) {
                Id restored = static_cast<Id>(raw);
                int mixed = id; mixed = 3;
                r.code = int(id);
            }
        """, ("id", "enum Id", "32"))
        self.assertFalse(flow.select(graph, domains, "use::mixed", "id"))
        self.assertEqual({(k.rule, k.target) for k in boundaries},
                         {("erased", "use::mixed"), ("erased", "Record::code"),
                          ("ordinal", "use::restored")})

    def test_conflicting_integer_writers_cannot_silently_remove_inference(self):
        code = """
            int choose(bool b, int x, int y) { return b ? x : y; }
        """
        specs = (("column", "choose#1", "int"), ("row", "choose#2", "int"))
        graph, _, domains, boundaries = fixture(code, *specs)
        key, = flow.select(graph, domains, "choose()", None)
        self.assertNotIn(key, domains)
        self.assertEqual({(k.rule, k.domain, k.target) for k in boundaries},
                         {("mixed", "column", "choose()"), ("mixed", "row", "choose()")})
        _, _, copies, boundaries = fixture(code.replace("x : y", "x : x"), *specs)
        self.assertEqual(copies[key], "column")
        self.assertFalse(boundaries)

    def test_width_preserving_copies_needing_a_type_or_an_individual_decision(self):
        source = """
            int currentHero;
            int unknown;
            void f(int id) {
                currentHero = id;
                unknown = currentHero;
                int copy = currentHero;
            }
        """
        contract = ("hero", "currentHero", "int")
        graph, _, domains, boundaries = fixture(source, contract)
        self.assertEqual({(k.source, k.target, k.rule) for k in boundaries}, {
            ("f#0", "currentHero", "untyped-source"),
            ("currentHero", "unknown", "untyped-target")})
        self.assertTrue(flow.select(graph, domains, "f::copy", "hero"))
        self.assertEqual(len(flow.assess(boundaries, {})), 2)
        _, _, _, boundaries = fixture(source, contract, ("hero", "f#0", "int"),
                                      ("hero", "unknown", "int"))
        self.assertFalse(boundaries)

    def test_same_domain_casts_can_still_lose_index_or_comparison_bits(self):
        _, _, _, boundaries = fixture("""
            int map[256];
            bool f(int x, int y) {
                map[(unsigned char)x] = 0;
                return (short)y < x;
            }
        """, ("x", "f#0", "int"), ("x", "f#1", "int"),
            ("tile", "map", "int[256]", "literal", "x"))
        self.assertEqual({(k.rule, k.conversion) for k in boundaries},
                         {("index", "int -> unsigned char -> x"), ("compare", "int -> short < int")})

    def test_subscripts_shadowing_and_initializer_list(self):
        graph, _, domains, boundaries = fixture("""
            enum Hero { A, B };
            struct Entry { unsigned char id; };
            Hero ids[2];
            void f(int i, Hero h) {
                { int value = ids[i]; }
                { int value = 5; }
                Entry a = { h };
            }
        """, ("hero", "enum Hero", "32"))
        self.assertEqual(len(flow.select(graph, domains, "f::value", None)), 2)
        self.assertEqual(len(flow.select(graph, domains, "f::value", "hero")), 1)
        self.assertFalse(flow.select(graph, domains, "f#0", "hero"))
        self.assertTrue(any(e.role == "index" and graph.decls[e.source].name == "f#0"
                            and graph.decls[e.target].name == "ids" for e in graph.edges))
        self.assertEqual({(k.rule, k.target) for k in boundaries},
                         {("erased", "f::value"), ("narrow+erased", "Entry::id")})
        _, errors = graph.roots(inventory(("x", "f::value", "int")))
        self.assertIn("ambiguous", errors[0])

    def test_brace_elision_consumes_subobjects_before_next_field(self):
        graph, _, _, _ = fixture("""
            enum Hero { A, B };
            enum Town { C };
            struct Pair { int ids[2]; };
            struct Row { char label[5]; Pair pair; int : 0; int cost; };
            Row a = { "hero", A, B, C };
            Row b = { "hero", {{A, B}}, C };
            Row table[] = { "abc", A,B,C, "xyz", A,B,C };
        """, ("hero", "enum Hero", "32"), ("town", "enum Town", "32"))
        found = [(graph.selector(e.source), graph.selector(e.target)) for e in graph.edges if e.role == "init"]
        self.assertCountEqual(found, [("Hero::A", "Pair::ids"), ("Hero::B", "Pair::ids"),
                                      ("Town::C", "Row::cost")] * 4)

    def test_elided_string_rows_do_not_consume_the_next_field(self):
        _, _, _, boundaries = fixture("""
            enum Hero { A=300 };
            struct Row { char names[2][4]; unsigned char id; };
            struct List { const char *names[2]; unsigned char id; };
            Row row = { ("aa"), "bb", A };
            List list = { "cc", "dd", A };
        """, ("hero", "enum Hero", "32"))
        self.assertEqual({(k.rule, k.target) for k in boundaries},
                         {("narrow+erased", "Row::id"), ("narrow+erased", "List::id")})

    def test_constructor_arguments_bit_fields_and_references(self):
        graph, _, _, boundaries = fixture("""
            enum Ground { Grass, Water };
            struct Point {
                short x:10;
                Ground terrain:4;
                Point(short a, int b) : x(a) {}
                Point(int a) {}
            };
            void take(const unsigned &);
            void f(int row, Point p) {
                Point q(row, 0);
                take(row);
                int g = p.terrain;
                int truncated = (short)row;
            }
        """, ("column", "Point::Point/2#0", "short"), ("column", "Point::x", "short:10"),
            ("row", "f#0", "int"), ("terrain", "enum Ground", "32"))
        self.assertEqual({(k.target, k.rule) for k in boundaries},
                         {("Point::Point#0", "domain+narrow"), ("Point::x", "narrow"),
                          ("take#0", "sign"), ("f::g", "erased"), ("f::truncated", "narrow")})
        _, errors = graph.roots(inventory(("x", "Point::Point#0", "short")))
        self.assertIn("ambiguous", errors[0])
        _, errors = graph.roots(inventory(("x", "Point::x", "short:11"),
                                          ("y", "Point::y", "int"),
                                          ("terrain", "enum Ground", "16")))
        self.assertEqual(len(errors), 3)
        self.assertEqual(len(flow.select(graph, {}, "Point::Point/2#0", None)), 1)

    def test_extent_dependencies_include_macros_and_expressions(self):
        graph, _, _, _ = fixture("""
            #define SLOTS 8
            enum { PLAYERS = 8, LIMIT = 7 };
            struct Data {
                int armies[SLOTS][LIMIT + 1];
                int table[PLAYERS][PLAYERS];
                int mixed[8][PLAYERS];
                char signature[8];
            };
        """, ("army", "Data::armies", "int[8][8]", "SLOTS,LIMIT"),
            ("table", "Data::table", "int[8][8]", "PLAYERS,PLAYERS"),
            ("table", "Data::mixed", "int[8][8]", "literal,PLAYERS"),
            ("sig", "Data::signature", "char[8]", "literal"))
        _, errors = graph.roots(inventory(("sig", "Data::signature", "char[8]", "PLAYERS"),
                                          ("army", "Data::armies", "int[8][8]", "LIMIT"),
                                          ("table", "Data::mixed", "int[8][8]", "PLAYERS,literal"),
                                          ("table", "Data::table", "int[8][8]", "PLAYERS")))
        self.assertEqual(len(errors), 4)

    def test_macro_dimensions_follow_brackets_even_when_extents_are_equal(self):
        source = """
            enum { WIDTH = 8, HEIGHT = 8 };
            #define GRID(a,b) int table[a][b]
            GRID(WIDTH,HEIGHT);
        """
        spec = inventory(("tile", "table", "int[8][8]", "WIDTH,HEIGHT"))
        graph = compile_sources({"src/t.cpp": source})
        self.assertEqual(graph.roots(spec)[1], [])
        swapped = compile_sources({"src/t.cpp": source.replace("[a][b]", "[b][a]")})
        self.assertIn("table bound by HEIGHT,WIDTH", swapped.roots(spec)[1][0])

    def test_macro_keeps_template_arguments_before_reversed_array_children(self):
        fixture("""
            enum { SIDES = 2, PLAYERS = 8, WIDTH = 8, HEIGHT = 8 };
            template<class T, int N, int M> struct Mask {};
            #define GRID(n,m,w,h) Mask<char,n,m> table[][w][h]
            extern GRID(SIDES,PLAYERS,WIDTH,HEIGHT);
            Mask<char,SIDES,PLAYERS> table[2][WIDTH][HEIGHT];
        """, ("tile", "table", "Mask<char, 2, 8>[2][8][8]",
              "SIDES,PLAYERS,literal,WIDTH,HEIGHT"))

    def test_dimensions_in_macro_body_keep_their_named_dependencies(self):
        source = """
            #include "sizes.h"
            #define AXES [WIDTH][HEIGHT]
            int table AXES;
        """
        spec = inventory(("tile", "table", "int[8][8]", "AXES+WIDTH,AXES+HEIGHT"))
        swapped = source.replace("[WIDTH][HEIGHT]", "[HEIGHT][WIDTH]")
        for header in ("enum { WIDTH = 8, HEIGHT = 8 };", "#define WIDTH 8\n#define HEIGHT 8"):
            with self.subTest(header=header):
                graph = compile_sources({"include/sizes.h": header, "src/t.cpp": source})
                self.assertEqual(graph.roots(spec)[1], [])
                changed = compile_sources({"include/sizes.h": header, "src/t.cpp": swapped})
                self.assertIn("table bound by AXES+HEIGHT,AXES+WIDTH", changed.roots(spec)[1][0])

    def test_compound_macro_keeps_arguments_and_following_bounds(self):
        graph = compile_sources({"src/t.cpp": """
            #define BASE (4 + 5)
            #define ADD(x) ((x) + 1)
            enum { SLOTS = 8, PLAYERS = 8 };
            extern int table[BASE + SLOTS];
            int table[BASE + PLAYERS];
            int more[ADD(SLOTS)];
        """})
        _, errors = graph.roots(inventory(("slot", "table", "int[17]", "BASE+SLOTS"),
                                          ("slot", "more", "int[9]", "ADD+SLOTS")))
        self.assertEqual(len(errors), 1)
        self.assertIn("table bound by BASE+PLAYERS", errors[0])

    def test_numeric_macros_and_template_bounds_keep_their_own_identity(self):
        source = """
            #define TOWNS 48
            #define SLOTS 8u
            #define BOTH (1 + 1)
            template<int N> struct Mask { int words[N]; };
            enum { EXTRA = 1 };
            struct Hero { Mask<TOWNS> visits; char seats[SLOTS + EXTRA]; int levels[BOTH]; };
            int capacity() { return TOWNS; }
        """
        specs = inventory(("visits", "Hero::visits", "Mask<48>", "TOWNS"),
                          ("slot", "Hero::seats", "char[9]", "SLOTS+EXTRA"),
                          ("level", "Hero::levels", "int[2]", "BOTH"),
                          ("town-count", "TOWNS", "int"), ("slot-count", "SLOTS", "unsigned int"))
        specs["TOWNS"] = specs["TOWNS"]._replace(value="48")
        graph = compile_sources({"src/t.cpp": source})
        roots, errors = graph.roots(specs)
        self.assertEqual(errors, [])
        domains = graph.propagate(roots)
        self.assertTrue(flow.select(graph, domains, "capacity()", "town-count"))
        key, = flow.select(graph, domains, "BOTH", None)
        self.assertIsNone(graph.decls[key].value)
        changed = compile_sources({"src/t.cpp": source.replace("Mask<TOWNS>", "Mask<48>")})
        self.assertIn("Hero::visits bound by literal", changed.roots(specs)[1][0])
        changed = compile_sources({"src/t.cpp": source.replace("TOWNS 48", "TOWNS 49")})
        self.assertTrue(any("TOWNS is 49" in e for e in changed.roots(specs)[1]))

    def test_subscript_domains_are_per_dimension_and_separate_from_contents(self):
        graph, _, domains, boundaries = fixture("""
            enum Hero { A };
            enum { N = 8 };
            Hero data[N][N];
            const Hero (&heroes)[N][N] = data;
            void f(int side, int slot, Hero id) {
                int ok = heroes[side][slot];
                int swapped = heroes[slot][side];
                int bad = heroes[side][id];
            }
        """, ("hero", "enum Hero", "32"), ("side", "f#0", "int"), ("slot", "f#1", "int"),
            ("hero", "heroes", "const Hero (&)[8][8]", "N,N", "side,slot"))
        self.assertEqual({(k.source, k.domain) for k in boundaries if k.rule == "index"},
                         {("f#0", "side/slot"), ("f#1", "slot/side"), ("f#2", "hero/slot")})
        self.assertEqual(len(flow.select(graph, domains, "f::ok", "hero")), 1)

    def test_dereferenced_and_conditional_rows_keep_their_dimensions(self):
        _, _, _, boundaries = fixture("""
            int table[2][4], row[4];
            void f(int side, int slot) {
                (*table)[slot] = 1;
                (*table)[side] = 2;
                (side ? table[0] : row)[side] = 3;
                reinterpret_cast<char *>(table)[slot] = 4;
            }
        """, ("data", "table", "int[2][4]", "literal,literal", "side,slot"),
            ("data", "row", "int[4]", "literal", "slot"),
            ("side", "f#0", "int"), ("slot", "f#1", "int"))
        self.assertEqual({(k.target, k.domain, len(v)) for k, v in boundaries.items()},
                         {("table", "side/slot", 2), ("row", "side/slot", 1)})

    def test_equal_but_unrelated_extent_in_definition(self):
        graph = compile_sources({
            "include/shared.h": "enum { SLOTS=8, PLAYERS=8 }; extern int slots[SLOTS];",
            "src/other.cpp": '#include "shared.h"\nint get(){ return slots[0]; }',
            "src/def.cpp": '#include "shared.h"\nint slots[PLAYERS];',
        })
        _, errors = graph.roots(inventory(("slot", "slots", "int[8]", "SLOTS")))
        self.assertEqual(len(errors), 1)
        self.assertIn("src/def.cpp:2", errors[0])
        self.assertIn("PLAYERS", errors[0])

    def test_unknown_indices_and_comparisons_do_not_infer_writers(self):
        graph, _, domains, boundaries = fixture("""
            enum Hero { A };
            Hero data[4];
            bool f(int i, int player, int last) {
                return data[i] == player || i < last || player < last;
            }
        """, ("hero", "enum Hero", "32"), ("hero", "data", "Hero[4]", "literal", "player"),
            ("player", "f#1", "int"), ("count", "f#2", "int"))
        self.assertEqual({(k.rule, k.domain, k.source, k.target) for k in boundaries},
                         {("untyped-index", "player", "f#0", "data"),
                          ("compare", "hero/player", "data", "f#1"),
                          ("compare", "player/count", "f#1", "f#2")})
        key, = flow.select(graph, domains, "f#0", None)
        self.assertNotIn(key, domains)

    def test_comparisons_retain_operator_and_both_casts(self):
        _, _, _, boundaries = fixture("""
            bool f(int n, unsigned count) {
                if ((short)n < (long)count) return true;
                return (short)n <= (long)count;
            }
        """, ("index", "f#0", "int"), ("count", "f#1", "unsigned int"))
        self.assertEqual({k.conversion for k in boundaries},
                         {"int -> short < unsigned int -> long", "int -> short <= unsigned int -> long"})

    def test_cast_on_either_operand_and_unsigned_comparison_promotions(self):
        _, _, _, boundaries = fixture("""
            struct Cell { short index:10; unsigned flags:10; };
            bool f(Cell c, int raw, unsigned size, unsigned short limit) {
                return c.index == (short)raw || (unsigned char)raw == c.index
                    || c.index < size || size > c.index
                    || c.index < limit || c.index < c.flags;
            }
        """, ("index", "Cell::index", "short:10"))
        self.assertEqual({k.conversion for k in boundaries}, {
            "short:10 == int -> short", "int -> unsigned char == short:10",
            "short:10 -> unsigned int (implicit) < unsigned int",
            "unsigned int > short:10 -> unsigned int (implicit)"})

    def test_signed_enum_storage_and_explicit_unsigned_comparison(self):
        _, _, _, boundaries = fixture("""
            enum Hero { None = -1, First = 0 };
            bool f(Hero id, unsigned long raw) {
                unsigned x = static_cast<unsigned>(id);
                return raw != static_cast<unsigned long>(id) || raw == id || raw == First;
            }
        """, ("hero", "enum Hero", "32"), ("hero", "f::x", "unsigned int"))
        self.assertEqual({(k.rule, k.conversion) for k in boundaries}, {
            ("sign", "Hero -> unsigned int -> unsigned int"),
            ("compare", "unsigned long != Hero -> unsigned long"),
            ("compare", "unsigned long == Hero -> unsigned long (implicit)")})

    def test_comparison_conditional_arms_keep_their_own_sites(self):
        _, _, _, boundaries = fixture("""
            enum Hero { A };
            enum Town { B };
            bool f(bool b, Hero h, Town x, Town y) {
                if (h == (long)(b ? x : y)) return true;
                return h != (b ? y : y);
            }
        """, ("hero", "enum Hero", "32"), ("town", "enum Town", "32"))
        self.assertEqual({(k.target, k.conversion): len(es) for k, es in boundaries.items()},
                         {("f#2", "Hero == Town -> long"): 1, ("f#3", "Hero == Town -> long"): 1,
                          ("f#3", "Hero != Town"): 2})

    def test_overloaded_callers_and_shadowed_indices_get_distinct_reviews(self):
        _, _, _, boundaries = fixture("""
            enum Hero { A };
            int raw, pool[5];
            void f(int) {
                raw = A;
                { int i = 4; pool[i] = 0; }
                { int i = 3; pool[i] = 0; }
            }
            void f(double) { raw = A; }
        """, ("hero", "enum Hero", "32"), ("hero", "pool", "int[5]", "literal", "hero"))
        self.assertEqual({k.context for k in boundaries},
                         {"assign in f overload void (int) (untyped target)",
                          "assign in f overload void (double) (untyped target)",
                          "index 0 in f from local 1 overload void (int)",
                          "index 0 in f from local 2 overload void (int)"})

    def test_review_cannot_move_into_empty_overload(self):
        def scan_bodies(first, second):
            return fixture("enum Hero { A }; int raw; void f() {" + first +
                           "} void f(int) {" + second + "}", ("hero", "enum Hero", "32"))[3]

        before = scan_bodies("raw = A;", "")
        after = scan_bodies("", "raw = A;")
        key, = before
        self.assertEqual(key.context, "assign in f overload void () (untyped target)")
        self.assertEqual(len(flow.assess(after, {key: flow.Review(1, "Only f() stores a hero.")})), 2)

    def test_overloaded_parameter_unique_to_longer_signature(self):
        def scan(other):
            return fixture(f"""
                void write(int);
                void write({other}, unsigned char);
                int id;
                void save() {{ write(0, id); }}
            """, ("hero", "id", "int"))[3]
        before, = scan("short")
        self.assertIn("void (short, unsigned char)", before.context)
        self.assertNotIn(before, scan("long"))

    def test_review_tracks_canonical_type_of_alias_cast(self):
        def scan(storage):
            return fixture(f"""
                typedef {storage} Code;
                int id, raw;
                void save() {{ raw = (Code)id; }}
            """, ("hero", "id", "int"))[3]
        before, = scan("unsigned short")
        self.assertIn("Code", before.conversion)
        self.assertIn("unsigned short", before.conversion)
        self.assertNotIn(before, scan("unsigned char"))

    def test_lost_inference_invalidates_prior_narrowing_review(self):
        def scan(source):
            return fixture(f"""
                int external();
                int hero;
                unsigned char slot;
                void save() {{ int id = {source}; slot = id; }}
            """, ("hero", "hero", "int"), ("hero", "slot", "unsigned char"))[3]
        before, = scan("hero")
        after = scan("external()")
        self.assertEqual(before.rule, "narrow")
        self.assertEqual(len(flow.assess(after, {before: flow.Review(1, "A reviewed hero index.")})), 2)

    def test_select_individual_shadowed_locals_and_catch_wrong_sentinel(self):
        source = """
            enum Creature { NONE = -1 };
            int show() {
                { int slot = 2; if (slot != NONE) return slot; }
                { int slot = 3; return slot; }
            }
        """
        graph, _, domains, boundaries = fixture(source, ("creature", "enum Creature", "32"),
                                               ("roster", "show::slot@1", "int"),
                                               ("battle", "show::slot@2", "int"))
        first, = flow.select(graph, domains, "show::slot@1", None)
        second, = flow.select(graph, domains, "show::slot@2", None)
        self.assertEqual((domains[first], domains[second]), ("roster", "battle"))
        self.assertEqual(flow.select(graph, domains, "show::slot", None), {first, second})
        comparison, = (k for k in boundaries if k.rule == "compare")
        self.assertEqual(comparison.domain, "roster/creature")
        self.assertIn("from local 1", comparison.context)
        self.assertIn("ambiguous", graph.roots(inventory(("roster", "show::slot", "int")))[1][0])

    def test_mixed_tables_keep_individual_sites_and_out_of_range_constants(self):
        graph, _, _, boundaries = fixture("""
            enum Creature { Imp, Gremlin, Angel=40000 };
            short scores[][2] = {{4, Imp}, {8, Gremlin}, {12, Angel}};
        """, ("creature", "enum Creature", "32"))
        self.assertEqual({(k.source, k.rule, len(group)) for k, group in boundaries.items()},
                         {("enum Creature", "erased", 2),
                          ("Creature::Angel", "narrow+erased", 1)})
        self.assertEqual({graph.decls[e.source].name for es in boundaries.values() for e in es},
                         {"Creature::Imp", "Creature::Gremlin", "Creature::Angel"})

    def test_library_reads_keep_actual_types(self):
        _, _, _, boundaries = fixture("""
            enum Hero { A };
            #include "outside.h"
            void save(unsigned char);
            void f(Record r) { short count = r.size(); save(r.id); }
        """, ("count", "f::count", "short"), ("hero", "enum Hero", "32"),
            headers={"../outside.h": "struct Record { unsigned size(); const Hero id; };"})
        self.assertEqual({(k.source, k.target, k.rule) for k in boundaries},
                         {("Record::size()", "f::count", "narrow"),
                          ("Record::id", "save#0", "narrow+erased")})

    def test_vector_buffers_belong_to_their_owning_container(self):
        _, _, _, boundaries = fixture("""
            #include "vector.h"
            struct File { void read(void *, unsigned); void write(const void *, unsigned); };
            struct Cell { unsigned short object; char x, y; };
            struct Map { std::vector<Cell> cells, objects; };
            void use(File &file, Map &map, const Map &other) {
                file.read(&map.cells[0], sizeof(Cell));
                file.write(&other.cells[0], 2);
                file.write(&map.objects.operator[](0), sizeof(Cell));
            }
        """, ("map-cell", "Map::cells", "std::vector<Cell>"),
            ("object", "Map::objects[]", "Cell"), headers={"../vector.h": """
            namespace std { template<class T> struct vector {
                T &operator[](int); const T &operator[](int) const;
            }; }
        """})
        self.assertEqual({(k.domain, k.conversion) for k in boundaries},
                         {("map-cell", "4 bytes -> Cell"), ("map-cell", "Cell -> 2 bytes"),
                          ("object", "Cell -> 4 bytes")})

    def test_raw_buffers_preserve_direction_and_transfer_size(self):
        source = """
            struct File {
                virtual unsigned read(void *, unsigned) = 0;
                virtual unsigned write(const void *, unsigned) = 0;
            };
            struct Record { short count; char id[8]; };
            void use(File &file, Record &r, int n) {
                file.read(&r.count, sizeof(r.count));
                file.write(r.id, sizeof(r.id));
                file.write(&r.count, 1);
                file.write(r.id, n);
            }
        """
        contracts = (("count", "Record::count", "short"), ("sig", "Record::id", "char[8]", "literal"))
        _, _, _, boundaries = fixture(source, *contracts)
        self.assertEqual({(k.source, k.target, k.conversion) for k in boundaries},
                         {("File::read#0", "Record::count", "2 bytes -> short"),
                          ("Record::id", "File::write#0", "char[8] -> 8 bytes"),
                          ("Record::id", "File::write#0", "char[8] -> variable bytes"),
                          ("Record::count", "File::write#0", "short -> 1 byte")})
        _, _, _, changed = fixture(source.replace("sizeof(r.count)", "1"), *contracts)
        reviews = {k: flow.Review(1, "Known file size.") for k in boundaries}
        self.assertEqual(len(flow.assess(changed, reviews)), 2)

    def test_const_file_write_keeps_an_unescaped_buffer_domain(self):
        source = """
            struct File { void read(void *, unsigned); void write(const void *, unsigned); };
            struct Other { void write(void *, unsigned); };
            void save(File &f, Other &other, unsigned short id) {
                unsigned short buf, escaped = id, loaded = id, mutableBuf = id;
                buf = id;
                f.write(&buf, sizeof(buf));
                f.write(&escaped, 2);
                unsigned short *p = &escaped;
                f.read(&loaded, 2);
                other.write(&mutableBuf, 2);
            }
        """
        contract = ("object-prototype", "save#2", "unsigned short")
        _, _, _, boundaries = fixture(source, contract)
        key, = (k for k in boundaries if k.rule == "io")
        self.assertEqual((key.rule, key.source, key.conversion), ("io", "save::buf", "unsigned short -> 2 bytes"))
        self.assertEqual({k.target for k in boundaries if k.rule == "untyped-target"},
                         {"save::escaped", "save::loaded", "save::mutableBuf"})
        _, _, _, changed = fixture(source.replace("sizeof(buf)", "1"), contract)
        reviewed = {k: flow.Review(1, "Saved type index.") for k in boundaries}
        self.assertEqual(len(flow.assess(changed, reviewed)), 2)

    def test_file_buffers_follow_assignment_and_comma_results(self):
        _, _, _, boundaries = fixture("""
            struct File { void read(void *, unsigned); void write(const void *, unsigned); };
            void flush();
            void save(File &f, short id, short loaded) {
                short buf;
                f.write(&(buf = id), sizeof(buf));
                f.write((flush(), &buf), 1);
                f.read(&(flush(), loaded), sizeof(loaded));
            }
        """, ("object", "save#1", "short"), ("count", "save#2", "short"))
        self.assertEqual({(k.source, k.target, k.conversion) for k in boundaries if k.rule == "io"},
                         {("save::buf", "File::write#0", "short -> 2 bytes"),
                          ("save::buf", "File::write#0", "short -> 1 byte"),
                          ("File::read#0", "save#2", "2 bytes -> short")})

    def test_conditional_buffers_and_pointer_storage(self):
        _, _, _, boundaries = fixture("""
            struct File { void read(void *, unsigned); void write(const void *, unsigned); };
            enum Hero { A };
            void f(File &file, int *p, Hero *ids, short x, short y, bool b) {
                file.write(p, 4);
                file.write(&p, 4);
                file.write(ids, 4);
                file.write(&*ids, 4);
                file.write(b ? &x : &y, 2);
                file.read(&(b ? x : y), 2);
            }
        """, ("id", "f#1", "int *"), ("hero", "enum Hero", "32"),
            ("col", "f#3", "short"), ("row", "f#4", "short"))
        self.assertEqual({(k.source, k.target, k.conversion): len(es) for k, es in boundaries.items()},
                         {("f#1", "File::write#0", "int * -> 4 bytes"): 1,
                          ("f#1[]", "File::write#0", "int -> 4 bytes"): 1,
                          ("f#2[]", "File::write#0", "Hero -> 4 bytes"): 2,
                          ("f#3", "File::write#0", "short -> 2 bytes"): 1,
                          ("f#4", "File::write#0", "short -> 2 bytes"): 1,
                          ("File::read#0", "f#3", "2 bytes -> short"): 1,
                          ("File::read#0", "f#4", "2 bytes -> short"): 1})

    def test_review_counts_and_deterministic_index(self):
        graph, roots, domains, boundaries = fixture("""
            struct Point { short x:10; short y:10; };
            void f(Point p) { p.y = p.x; p.y = p.x; }
        """, ("x", "Point::x", "short:10"), ("y", "Point::y", "short:10"))
        key, = boundaries
        self.assertEqual(key.rule, "domain")
        reviews = {key: flow.Review(2, "Two intentional crossings.")}
        self.assertEqual(flow.assess(boundaries, reviews), [])
        self.assertIn("stale", flow.assess({}, reviews)[0])
        self.assertIn("2 sites, 0 reviewed", flow.assess(boundaries, {})[0])
        self.assertIn("1 site, 2 reviewed", flow.assess({key: boundaries[key][:1]}, reviews)[0])
        with tempfile.TemporaryDirectory() as directory:
            out = Path(directory)
            def write():
                flow.write_index(out, graph, roots, domains, boundaries, reviews, {})
                return {p.name: p.read_bytes() for p in out.iterdir()}
            saved = write()
            self.assertEqual(write(), saved)
            with (out / "boundaries.tsv").open() as stream:
                row, = csv.DictReader(stream, delimiter="\t")
            self.assertEqual(row["reason"], reviews[key].reason)
            self.assertEqual(len(row["locations"].split(",")), 2)

    def test_check_emits_only_groups_requiring_review(self):
        source = """
            struct Point { short x:10; short y:10; };
            void f(Point p) { p.y = p.x; p.y = p.x; }
        """
        spec = inventory(("x", "Point::x", "short:10"), ("y", "Point::y", "short:10"))
        graph = compile_sources({"src/main.cpp": source})
        key, = flow.analyse(graph, spec, {})[2]
        decisions = {}
        with tempfile.TemporaryDirectory() as directory, patch.object(flow, "extract", return_value=[]), \
                patch.object(flow, "Graph", return_value=graph), patch.object(flow, "contracts", return_value=spec), \
                patch.object(flow, "reviews", return_value=decisions):
            def check(status, *options):
                with redirect_stdout(io.StringIO()) as out:
                    self.assertEqual(flow.main(["--out", directory, "--json", *options]), status)
                with (Path(directory) / "review-queue.tsv").open() as stream:
                    queue = list(csv.DictReader(stream, delimiter="\t"))
                self.assertEqual(len(queue), len(json.loads(out.getvalue())["review_changes"] or []))
                return queue

            new, = check(1, "--check")
            self.assertEqual((new["status"], new["source"], new["target"]), ("new", "Point::x", "Point::y"))
            self.assertEqual((new["current_count"], new["reviewed_count"], new["previous_reason"]), ("2", "0", ""))
            self.assertEqual(len(new["locations"].split(",")), 2)
            decisions[key] = flow.Review(1, "The original copy.")
            changed, = check(1, "--check")
            self.assertEqual((changed["status"], changed["reviewed_count"], changed["previous_reason"]),
                             ("changed", "1", "The original copy."))
            decisions[key] = flow.Review(2, "Both copies.")
            decisions[key._replace(path="gone.cpp")] = flow.Review(1, "Removed copy.")
            stale, = check(1, "--check")
            self.assertEqual((stale["status"], stale["path"], stale["current_count"], stale["locations"]),
                             ("stale", "gone.cpp", "0", ""))
            self.assertEqual(check(0, "--unit", "main"), [])
            del decisions[key._replace(path="gone.cpp")]
            self.assertEqual(check(0, "--check"), [])

    def test_saved_index_and_live_query_agree_in_both_directions(self):
        graph = compile_sources({"src/main.cpp": """
            enum Hero { A, B };
            int choose(int id) { return id; }
            int choose(double) { return -1; }
            short box[2];
            void use(bool flag) {
                int id = flag ? A : B;
                int local = choose(id);
                box[0] = (unsigned char)local;
            }
        """})
        inv = inventory(("hero", "enum Hero", "32"), ("town", "box", "short[2]", "literal"))
        boundaries = flow.analyse(graph, inv, {})[2]
        decisions = {b: flow.Review(len(edges), "Checked transfer.") for b, edges in boundaries.items()}

        def run(*options):
            with redirect_stdout(io.StringIO()) as out:
                self.assertEqual(flow.main([*options, "--json"]), 0)
            return json.loads(out.getvalue())

        with tempfile.TemporaryDirectory() as directory:
            queries = [("--show", "use::local", "--upstream", "--locations"),
                       ("--show", "choose(int)#0", "--follow"), ("--domain", "hero"),
                       ("--show", "enum Hero"), ("--show", "ox"), ("--show", "box", "--locations")]
            with patch.object(flow, "extract", return_value=[]), patch.object(flow, "Graph", return_value=graph), \
                    patch.object(flow, "contracts", return_value=inv), patch.object(flow, "reviews", return_value=decisions):
                run("--out", directory, "--check")
                live = [run(*q) for q in queries]
            self.assertEqual({d["name"] for d in live[0]["matches"]},
                             {"Hero::A", "Hero::B", "use::id", "choose#0", "choose()", "use::local"})
            self.assertEqual(len(live[0]["propagation"]), 5)
            self.assertTrue(live[0]["locations"])
            self.assertTrue(any(e["reason"] for e in live[0]["transfers"]))
            with patch.object(flow, "extract", side_effect=AssertionError), \
                    patch.object(flow, "contracts", side_effect=AssertionError):
                for query, expected in zip(queries, live):
                    saved = run("--from-index", directory, *query)
                    self.assertEqual(saved.pop("snapshot"), directory)
                    self.assertEqual(saved, expected)
                with redirect_stdout(io.StringIO()) as out:
                    self.assertEqual(flow.main(["--from-index", directory, "--show", "missing"]), 1)
                    self.assertIn("current sources unchecked", out.getvalue())
                with redirect_stderr(io.StringIO()):
                    path = Path(directory) / "flows.tsv"
                    path.write_text(path.read_text().splitlines()[0] + "\n")
                    with self.assertRaises(SystemExit):
                        flow.main(["--from-index", directory, "--show", "box"])

    def test_saved_index_is_never_an_input_to_a_check(self):
        with redirect_stderr(io.StringIO()):
            for other in (["--check"], ["--refresh"], ["--list"], ["--out", "nowhere"],
                          ["--unit", "test"], ["--jobs", "1"], ["--follow", "--upstream"]):
                with self.assertRaises(SystemExit):
                    flow.main(["--from-index", "old", "--show", "foo", *other])

    def test_reverse_index_lookup_includes_alternatives_and_unused_axes(self):
        graph = compile_sources({"src/main.cpp": """
            int roster[2][4];
            int portraits[4];
            int lookup(int side, int id) { return roster[side][id]; }
        """})
        spec = inventory(("side", "lookup#0", "int"), ("hero-id", "lookup#1", "int"),
                         ("record", "roster", "int[2][4]", "literal,literal", "side,hero-id|portrait"),
                         ("portrait", "portraits", "int[4]", "literal", "portrait"))

        def find(*options):
            with redirect_stdout(io.StringIO()) as out:
                self.assertEqual(flow.main([*options, "--json"]), 0)
            return json.loads(out.getvalue())["matches"]

        with tempfile.TemporaryDirectory() as directory, patch.object(flow, "extract", return_value=[]), \
                patch.object(flow, "Graph", return_value=graph), patch.object(flow, "contracts", return_value=spec), \
                patch.object(flow, "reviews", return_value={}):
            listing = find("--list", "--indexed-by", "portrait")
            self.assertEqual({row["declaration"] for row in listing}, {"roster", "portraits"})
            scan = find("--out", directory, "--indexed-by", "portrait")
            self.assertEqual({row["name"] for row in scan}, {"roster", "portraits"})
            self.assertEqual(find("--from-index", directory, "--indexed-by", "portrait"), scan)
            one, = find("--from-index", directory, "--domain", "record", "--indexed-by", "portrait")
            self.assertEqual((one["name"], one["indices"]), ("roster", "side,hero-id|portrait"))
            for axis in ("hero-id", "side"):
                self.assertEqual(find("--indexed-by", axis), [one])
            with redirect_stdout(io.StringIO()):
                self.assertEqual(flow.main(["--indexed-by", "hero"]), 1)

    def test_parse_errors_are_visible(self):
        graph = compile_sources({"src/error.cpp": "void foo(){ unknown(); }"})
        report = flow.analyse(graph, {}, {})[-1]
        self.assertTrue(any("unknown" in e for e in report["errors"]))

    def test_anonymous_record_spellings_are_checkout_relative(self):
        sources = {"src/main.cpp": """
            struct { short value; } slot;
            static short get(__typeof__(slot)& ref) { return ref.value; }
        """}
        first, second = compile_sources(sources), compile_sources(sources)
        self.assertFalse(first.errors or second.errors)
        self.assertEqual(first.decls, second.decls)
        self.assertEqual(first.edges, second.edges)
        slot = next(node for node in first.decls.values() if node.name == "slot")
        self.assertIn("at src/main.cpp:", slot.canonical)

    def test_included_files_outside_quoted_closure_invalidate_cache(self):
        from homm3.analysis.access_facts import load_cindex
        try:
            ci = load_cindex()
        except (Exception, SystemExit) as exc:
            raise unittest.SkipTest(f"libclang unavailable: {exc}")
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory).resolve()
            (root / "src").mkdir()
            (root / "include").mkdir()
            source = root / "src/main.cpp"
            source.write_text('#define HEADER <alias.h>\n#include HEADER\nSize count;\n')
            header = root / "include/alias.h"
            header.write_text("typedef short Size;")
            args = ["-x", "c++", "-std=c++98", "-I" + str(root / "include")]
            facts = scan.scan_unit(ci, source, args, root)
            self.assertEqual(facts["errors"], [])
            self.assertEqual(facts["includes"], ["include/alias.h"])
            key = scan.dependency_key(root, facts["includes"], {})
            stamp = header.stat()
            header.write_text("typedef int   Size;")
            os.utime(header, ns=(stamp.st_atime_ns, stamp.st_mtime_ns))
            self.assertNotEqual(key, scan.dependency_key(root, facts["includes"], {}))

            # A new higher-priority header can change the lookup without
            # touching the source or any of the previously read files.
            (root / ".mirror-stamp").touch()
            with patch("homm3.core.compiler_profile.Profiles") as profiles, \
                    patch.object(scan, "ProcessPoolExecutor") as pool, patch.object(scan, "_CI", ci):
                profile = profiles.return_value
                profile.mirror = root
                profile.data = {"unit": [{"unit": "main", "source": "src/main.cpp"}]}
                profile.for_source.return_value = [*args[:-1], "-I" + str(root / "src"), args[-1]]
                pool.return_value.__enter__.return_value.map.side_effect = map
                (_, before), = scan.extract(root, "game", 1)
                self.assertEqual(before["includes"], ["include/alias.h"])
                (_, cached), = scan.extract(root, "game", 1)
                self.assertEqual(cached, before)
                pool.assert_called_once()
                (root / "src/alias.h").write_text("typedef short Size;")
                (_, after), = scan.extract(root, "game", 1)
                self.assertEqual(after["includes"], ["src/alias.h"])


class ReviewFiles(unittest.TestCase):
    def test_inventory_listing_does_not_parse_or_imply_a_check(self):
        data = inventory(("column", "Point::x", "short:10"), ("row", "Point::y", "short:10"))
        with patch.object(flow, "contracts", return_value=data), patch.object(flow, "extract") as parse, \
                patch.object(flow, "reviews") as ledger, redirect_stderr(io.StringIO()):
            with redirect_stdout(io.StringIO()) as out:
                self.assertEqual(flow.main(["--list"]), 0)
            self.assertEqual(out.getvalue(), "domain\tcontracts\ncolumn\t1\nrow\t1\n")
            with redirect_stdout(io.StringIO()) as out:
                self.assertEqual(flow.main(["--list", "--domain", "column", "--json"]), 0)
            result = json.loads(out.getvalue())
            self.assertEqual(result["scope"], "inventory")
            self.assertEqual(result["matches"], [data["Point::x"]._asdict()])
            with redirect_stdout(io.StringIO()) as out:
                self.assertEqual(flow.main(["--list", "--show", "Point::y"]), 0)
                self.assertEqual(flow.main(["--list", "--show", "absent"]), 1)
            self.assertIn("row\tPoint::y\tshort:10", out.getvalue())
            with self.assertRaises(SystemExit):
                flow.main(["--list", "--check"])
            parse.assert_not_called()
            ledger.assert_not_called()

    def test_check_rejects_new_and_stale_reviews(self):
        source = scan.Decl("Hero::id", "field", "int", "int", "signed", 32, "include/h.h", 3, 5)
        target = scan.Decl("f::id", "local", "short", "short", "signed", 16, "src/h.cpp", 1, 3)
        edge = scan.Edge("source", "target", "init", (), "src/h.cpp", 1, 8, scope="f")
        data = {"decls": {"source": source, "target": target}, "edges": [edge],
                "uses": [], "blocked": [], "errors": []}
        decisions = {}
        key = flow.Boundary("hero", "narrow", "src/h.cpp", "Hero::id", "f::id", "int -> short", "init in f")
        with patch.object(flow, "extract", return_value=[("src/h.cpp", data)]), \
                patch.object(flow, "contracts", return_value=inventory(("hero", "Hero::id", "int"))), \
                patch.object(flow, "reviews", return_value=decisions), redirect_stdout(io.StringIO()):
            self.assertEqual(flow.main(["--check"]), 1)
            decisions[key] = flow.Review(1, "The file holds a signed word.")
            self.assertEqual(flow.main(["--check"]), 0)
            data["edges"].clear()
            self.assertEqual(flow.main(["--check"]), 1)

    def test_malformed_contracts_and_reviews(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "inventory.tsv"
            header = "\t".join(flow.Contract._fields) + "\n"
            record = "x\tPoint::x\tshort:10\t-\t-\t-\tColumn.\n"
            for body in ["", header, header + record * 2, header + "x\ty",
                         header + record.replace("short:10", "int[4]"),
                         header + record.replace("\t-\t", "\tabc\t", 1),
                         header + "x\titems\tint[4]\t-\tliteral\tunknown\tColumn.\n",
                         header + record.replace("Point::x", "enum Point")]:
                path.write_text(body)
                with self.assertRaises(ValueError):
                    flow.contracts(path)
            header = "\t".join(flow.Boundary._fields + flow.Review._fields) + "\n"
            record = "x\tnarrow\tf.cpp\ta\tb\tint -> short\tassign in f\t1\tColumn.\n"
            for body in [header + record * 2, header + record.replace("1", "0")]:
                path.write_text(body)
                with self.assertRaises(ValueError):
                    flow.reviews(path)

    def test_cli_partial_and_full_checks(self):
        node = scan.Decl("f::x", "local", "int", "int", "signed", 32, "src/f.cpp", 1, 2)
        data = {"decls": {"k": node}, "edges": [], "uses": [], "blocked": [], "errors": []}
        with patch.object(flow, "extract", return_value=[("src/f.cpp", data)]), \
                patch.object(flow, "contracts", return_value=inventory(("x", "f::x", "int"))), \
                patch.object(flow, "reviews", return_value={}), redirect_stderr(io.StringIO()):
            with self.assertRaises(SystemExit):
                flow.main(["--unit", "f", "--check"])
            with redirect_stdout(io.StringIO()) as out:
                self.assertEqual(flow.main(["--show", "f::x", "--json", "--check"]), 0)
            self.assertEqual(json.loads(out.getvalue())["matches"][0]["domain"], "x")
            with redirect_stdout(io.StringIO()):
                self.assertEqual(flow.main(["--show", "absent"]), 1)
                data["errors"].append("diagnostic")
                self.assertEqual(flow.main(["--check"]), 1)

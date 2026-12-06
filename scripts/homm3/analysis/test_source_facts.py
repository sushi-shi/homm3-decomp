"""Source-fact audit controls, including a real authored C++ AST fixture."""
from __future__ import annotations

import contextlib
import io
import json
from pathlib import Path
import shutil
import subprocess
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import patch

from homm3.analysis import dreamcast, source_facts as facts


class TypeFactsTest(unittest.TestCase):
    def test_local_conventions_work_without_alias_comments(self):
        expected = {"locals": [{"name": "pCurrentHero", "type": "Hero*"}]}
        candidate = {"locals": [{"name": "currentHero", "type": "Hero*"}]}
        result = facts.compare_facts(expected, candidate)
        # The convention correlates the pair; the original spelling still wins.
        self.assertEqual([(r["kind"], r["dreamcast"], r["candidate"]) for r in result["findings"]],
                         [("spelling", "pCurrentHero", "currentHero")])
        self.assertFalse(any("local pCurrentHero:" in s for s in result["coverage_gaps"]))
        candidate["locals"].append({"name": "current_hero", "type": "Hero*"})
        result = facts.compare_facts(expected, candidate)
        self.assertTrue(any("ambiguous" in s for s in result["coverage_gaps"]))
        candidate["locals"] = [{"name": "anotherHero", "type": "Hero*"}]
        result = facts.compare_facts(expected, candidate)
        self.assertTrue(any("no named" in s for s in result["coverage_gaps"]))

    def test_string_defaults_preserve_custom_arguments_and_cv_layers(self):
        full = "std::basic_string<char, std::char_traits<char>, std::allocator<char> >"
        for abbreviated in ("std::string",
                            "std::basic_string<char>",
                            "std::basic_string<char, std::char_traits<char> >"):
            self.assertEqual(facts.type_differences(full, abbreviated), ([], []))
            self.assertEqual(facts.type_differences("Box<" + full + ">",
                                                  "Box<" + abbreviated + ">"), ([], []))
        for different in ("std::basic_string<wchar_t>",
                          "std::basic_string<char, OtherTraits>",
                          "std::basic_string<char, std::char_traits<char>, OtherAllocator>",
                          "basic_string<char>"):
            self.assertIn("base-type", facts.type_differences(full, different)[0])
        self.assertEqual(facts.type_differences("const " + full + "&",
                                              "std::basic_string<char>*")[0],
                         ["qualifiers", "reference/pointer"])
        self.assertEqual(
            facts.type_differences("std::vector<long, std::allocator<long> >",
                                   "std::vector<long>"), ([], []))

    def test_cv_layers_references_arrays_and_template_qualifiers(self):
        for a, b in (("const T &", "T const&"), ("const int [8][18]", "int const[8][18]"),
                     ("std::vector<const T *> &", "std::vector< const T* >&")):
            self.assertEqual(facts.type_differences(a, b), ([], []))
        self.assertIn("qualifiers", facts.type_differences("const T*", "T* const")[0])
        self.assertIn("reference/pointer", facts.type_differences("T&", "T*")[0])
        self.assertIn("array-extent", facts.type_differences("const int[8][18]", "const int[9][18]")[0])
        self.assertEqual(facts.type_differences("T (*)(int)", "T (*)(int)")[0], [])
        self.assertTrue(facts.type_differences("T (*)(int)", "T (*)(int)")[1])

    def test_shadowed_and_missing_locals_are_unchecked_not_clean(self):
        expected = {"locals": [{"name": "x", "type": "const int"}]}
        for locals_ in ([], [{"name": "x", "type": "int"}] * 2):
            result = facts.compare_facts(expected, {"locals": locals_})
            self.assertTrue(result["coverage_gaps"])
            self.assertFalse(result["findings"])

    def test_order_uses_distinct_source_statements_not_argument_or_machine_order(self):
        def dc(name, line):
            return {"name": name, "line": line, "file": "unit.cpp"}

        def cpp(name, offset, statement):
            return {"name": name, "line": offset, "offset": offset, "statement": statement}
        expected = {"calls": [dc("b", 20), dc("a", 10)]}  # reversed machine address order
        candidate = {"calls": [cpp("a", 1, 1), cpp("b", 2, 2)]}
        self.assertFalse(facts.compare_facts(expected, candidate)["findings"])
        candidate["calls"].reverse()
        candidate["calls"][0]["offset"] = 0
        self.assertEqual(facts.compare_facts(expected, candidate)["findings"][0]["kind"], "source-order")
        candidate["calls"][0]["statement"] = 1
        self.assertFalse(facts.compare_facts(expected, candidate)["findings"])
        candidate["calls"][0]["statement"] = 2
        expected["calls"].append(dc("a", 30))
        self.assertFalse(facts.compare_facts(expected, candidate)["findings"])

    def test_return_reference_member_const_and_parameter_order(self):
        expected = {"return": "const T&", "method_cv": ["const"],
                    "parameters": [{"name": "a", "type": "int"}, {"name": "b", "type": "int"}]}
        candidate = {"return": "T*", "method_cv": [], "parameters": list(reversed(expected["parameters"]))}
        result = facts.compare_facts(expected, candidate)
        self.assertEqual({r["kind"] for r in result["findings"]}, {"type", "member-qualifiers", "parameter-order"})

    def test_formal_signature_survives_partial_optimized_parameter_inventory(self):
        types = SimpleNamespace(get=lambda i: {
            1: {"kind": "function", "arguments": 2, "returns": 4},
            2: {"types": [3, 4]}, 0: {"kind": "primitive"}}[i],
            declaration=lambda i: {3: "const int&", 4: "int"}[i])
        proc = SimpleNamespace(type_index=1, name="f", variables=[SimpleNamespace(kind="param", name="second")])
        dossier = SimpleNamespace(shape=SimpleNamespace(source_file="u.cpp", statements=[], locals=[], line_map=None))
        result = facts.expected_facts(dossier, proc, types)
        self.assertEqual(result["parameters"], [{"name": "", "type": "const int&"}, {"name": "", "type": "int"}])
        self.assertTrue(result["gaps"])

    def test_explicit_aliases_prevent_swapped_local_names_from_correlating(self):
        expected = {"locals": [{"name": "player", "type": "Player*"}, {"name": "iThisPlayer", "type": "int"}]}
        candidate = {"locals": [{"name": "thisPlayer", "type": "Player*", "aliases": ["player"]},
                                 {"name": "player", "type": "int", "aliases": ["iThisPlayer"]}]}
        result = facts.compare_facts(expected, candidate)
        self.assertEqual({(r["kind"], r["dreamcast"], r["candidate"]) for r in result["findings"]},
                         {("spelling", "player", "thisPlayer"), ("spelling", "iThisPlayer", "player")})
        self.assertFalse(result["coverage_gaps"])
        self.assertEqual(result["checked"]["local types"], 2)

    def test_folded_parameter_and_local_spellings_are_findings(self):
        expected = {"parameters": [{"name": "raw_value", "type": "int"}, {"name": "who", "type": "int"}],
                    "locals": [{"name": "best_distance", "type": "int"}, {"name": "same", "type": "int"}]}
        candidate = {"parameters": [{"name": "rawValue", "type": "int", "line": 3},
                                    {"name": "player", "type": "int"}],
                     "locals": [{"name": "bestDistance", "type": "int", "line": 7},
                                {"name": "same", "type": "int"}]}
        result = facts.compare_facts(expected, candidate)
        found = sorted((r["subject"], r["candidate"], r["candidate_line"]) for r in result["findings"])
        # An unrelated positional name (who/player) is not a respelling.
        self.assertEqual(found, [("local best_distance", "bestDistance", 7),
                                 ("parameter raw_value", "rawValue", 3)])
        self.assertEqual(result["checked"]["parameter spellings"], 2)
        self.assertEqual(result["checked"]["local spellings"], 2)

    def test_minimal_dc_body_does_not_certify_the_authored_implementation(self):
        types = SimpleNamespace(get=lambda i: {1: {"kind": "function", "arguments": 2, "returns": 3},
                                               2: {"types": []}, 0: {"kind": "primitive"}}[i],
                                declaration=lambda i: "void")
        proc = SimpleNamespace(type_index=1, name="f", variables=[])
        shape = SimpleNamespace(source_file="u.cpp", statements=[], locals=[], line_map=SimpleNamespace(bodyless=True))
        result = facts.expected_facts(SimpleNamespace(shape=shape), proc, types)
        self.assertTrue(any("bodyless" in gap for gap in result["gaps"]))


@unittest.skipUnless(shutil.which("clang"), "Clang is required for authored AST integration")
class AuthoredAstTest(unittest.TestCase):
    def test_batch_keeps_exact_overload_identity_and_reports_parse_errors(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            path = root / 'unit.cpp'
            path.write_text('struct Widget { int f(int); int f(double); int g(); };\n'
                            'int Widget::f(int x) { return x; }\n'
                            'int Widget::f(double x) { return int(x); }\n'
                            'int Widget::g() { return f(1); }\n')
            args = [shutil.which('clang'), '--target=i686-pc-windows-msvc', '/c', str(path)]
            with patch.object(facts.clang, 'clang_bin', return_value=args[0]), \
                    patch.object(facts.clang, 'mirror', return_value=root), \
                    patch('homm3.manifest.load'), \
                    patch.object(facts.compilation_database, 'commands',
                                 return_value=[{'file': str(path), 'arguments': args}]):
                names = ['?f@Widget@@QAEHH@Z', '?f@Widget@@QAEHN@Z', '?g@Widget@@QAEHXZ']
                separate = [facts.parse_candidate(path, name, root) for name in names]
                parser = facts.CandidateParser(root, batch=True)
                with patch.object(facts.subprocess, 'run', wraps=subprocess.run) as launches:
                    self.assertEqual([parser(path, name) for name in names], separate)
                    alias = root / 'alias'
                    alias.symlink_to(root, target_is_directory=True)
                    aliased_path = alias / path.name
                    candidate = parser(aliased_path, names[0])
                    self.assertEqual(candidate, {**separate[0], 'path': str(aliased_path)})
                    self.assertEqual(launches.call_count, 1)
                    with self.assertRaisesRegex(ValueError, 'found 0'):
                        parser(path, '?missing@Widget@@QAEHXZ')
                path.write_text(path.read_text() + '\nint broken = unknown_name;\n')
                # New invocation sees changed source and retains TU diagnostics.
                changed = facts.CandidateParser(root, batch=True)(path, names[0])
                self.assertTrue(any('Clang reported TU errors' in g for g in changed['gaps']))
                self.assertNotEqual(changed['source_sha256'], separate[0]['source_sha256'])

    def extract(self, source):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "unit.cpp"
            path.write_text(source)
            run = subprocess.run([shutil.which("clang"), "--target=i686-pc-windows-msvc", "-fsyntax-only",
                                  "-Xclang", "-ast-dump=json", "-Xclang", "-ast-dump-filter=Window::Window", str(path)],
                                 capture_output=True, text=True)
            self.assertEqual(run.returncode, 0, run.stderr)
            docs = facts.json_documents(run.stdout)
            root = next(d for d in docs if any(c["kind"] == "CompoundStmt" for c in d.get("inner", [])))
            result = facts.extract_function(docs, root["mangledName"], path, source)
            with self.assertRaisesRegex(ValueError, "found 0"):
                facts.extract_function(docs, "missing", path, source)
            return result

    def test_const_arrays_and_flattened_helpers_negative_control(self):
        prefix = '''struct Widget { void setVisible(int); void sendMessage(int); };
struct Button { void setHotkey(int); void push(int); };
struct Text { const char* operator[](int); const char* getText(int); };
struct Timer { static int get(); };
struct Window { Window(Widget& w, Button& b, Text& t); };
Window::Window(Widget& w, Button& b, Text& t) {
'''
        before = prefix + '''int hallX[8][18], hallY[8][18], slotX[3], slotY[3];
w.sendMessage(0); b.push(1); t.getText(4); Timer::get();
}'''
        after = prefix + '''const int hallX[8][18] = {}, hallY[8][18] = {}, slotX[3] = {}, slotY[3] = {};
w.setVisible(0); b.setHotkey(1); t[4]; Timer::get();
}'''
        expected = {"parameters": [{"name": n, "type": t + "&"} for n, t in (("w", "Widget"), ("b", "Button"), ("t", "Text"))],
                    "locals": [{"name": n, "type": "const int" + dim} for n, dim in (("hallX", "[8][18]"), ("hallY", "[8][18]"), ("slotX", "[3]"), ("slotY", "[3]"))],
                    "calls": [{"name": n, "line": 10, "file": "unit.cpp"} for n in ("Widget::set_visible", "Button::set_hotkey", "Text::operator[]", "Timer::Get")]}
        failed = facts.compare_facts(expected, self.extract(before))
        self.assertFalse(failed["coverage_gaps"])
        self.assertEqual(sum(r["kind"] == "type" for r in failed["findings"]), 4)
        self.assertEqual(sum(r["kind"] == "helper" for r in failed["findings"]), 3)
        fixed = facts.compare_facts(expected, self.extract(after))
        self.assertFalse(fixed["findings"])
        self.assertFalse(fixed["coverage_gaps"])

    def test_clang_string_alias_uses_default_template_arguments(self):
        source = '''namespace std {
template<class T> struct char_traits {};
template<class T> struct allocator {};
template<class C, class T = char_traits<C>, class A = allocator<C> > struct basic_string {};
typedef basic_string<char> string;
}
struct OtherTraits {};
struct Window { Window(); };
Window::Window() {
 std::string result;
 std::basic_string<char, OtherTraits> custom;
}'''
        expected_type = "std::basic_string<char,std::char_traits<char>,std::allocator<char> >"
        candidate = self.extract(source)
        result = facts.compare_facts({"locals": [{"name": name, "type": expected_type}
                                                  for name in ("result", "custom")]}, candidate)
        self.assertFalse(result["coverage_gaps"])
        self.assertEqual(len(result["findings"]), 1)
        self.assertEqual(result["findings"][0]["subject"], "local custom")
        self.assertEqual(result["findings"][0]["aspects"], ["base-type"])

    def test_int64_aliases_compare_equal(self):
        self.assertEqual(facts.type_differences("__int64", "long long"), ([], []))

    def test_known_nested_types_compare_equal_inside_their_owner(self):
        pairs = (
            ("TSpellbookWindow::TSpellbookEntry", "TSpellbookEntry"),
            ("game::TRumour*", "TRumour*"),
            ("const combatManager::TWallTraits* const",
             "const TWallTraits* const"),
        )
        from homm3.core import common
        from homm3.core.project import Project
        aliases = Project(common.HOMM3_DIR).aliases("dreamcast")
        for qualified, owner_relative in pairs:
            self.assertIn("base-type", facts.type_differences(qualified, owner_relative)[0])
            self.assertEqual(facts.type_differences(qualified, owner_relative, aliases=aliases),
                             ([], []))

    def test_owning_alias_comment_matches_normalized_local(self):
        source = '''struct Window { Window(); };
Window::Window() {
 // Before normalization: bb.
 const int background = 1;
}'''
        result = facts.compare_facts({"locals": [{"name": "bb", "type": "const int"}]}, self.extract(source))
        # The alias pairs the local (its type agrees); the spelling is not the original's.
        self.assertEqual([(r["kind"], r["candidate"]) for r in result["findings"]],
                         [("spelling", "background")])
        self.assertFalse(result["coverage_gaps"])
        self.assertEqual(result["checked"]["local types"], 1)

    def test_standard_selectors_preserve_namespace_and_wrapper_boundary(self):
        prefix = '''namespace std {
template<class T> const T& _cpp_max(const T& a, const T& b) { return a < b ? b : a; }
template<class T> const T& _cpp_min(const T& a, const T& b) { return a < b ? a : b; }
}
int max(int a, int b) { return std::_cpp_max(a, b); }
int min(int a, int b) { return std::_cpp_min(a, b); }
struct Window { Window(int a, int b); };
Window::Window(int a, int b) {
'''
        expected = {"parameters": [{"name": n, "type": "int"} for n in ("a", "b")],
                    "calls": [{"name": "std::" + n, "file": "unit.cpp", "line": 10}
                              for n in ("min", "max")]}
        for calls in ("std::_cpp_min(a, b); std::_cpp_max(a, b);",
                      "::std::_cpp_min<int>(a, b); std::_cpp_max<int>(a, b);"):
            result = facts.compare_facts(expected, self.extract(prefix + calls + "\n}"))
            self.assertFalse(result["findings"])
            self.assertFalse(result["coverage_gaps"])
            self.assertEqual(result["checked"]["named helper groups"], 2)
        # Nested selector calls in the by-value wrapper do not satisfy the
        # caller's direct reference-selector boundary. Flattening also fails.
        for calls in ("min(a, b); max(a, b);", "int lo = a < b ? a : b; int hi = a < b ? b : a;"):
            result = facts.compare_facts(expected, self.extract(prefix + calls + "\n}"))
            self.assertEqual({row["subject"] for row in result["findings"]}, {"std::min", "std::max"})
            self.assertTrue(all(row["kind"] == "helper" for row in result["findings"]))

    OVERLOAD_PREFIX = '''template<class T> const T& cppMax(const T& a, const T& b) { return a < b ? b : a; }
template<class T> const T& cppMin(const T& a, const T& b) { return b < a ? b : a; }
inline int max(int a, int b) { return cppMax(a, b); }
inline int min(int a, int b) { return cppMin(a, b); }
namespace std {
template<class T> const T& max(const T& a, const T& b) { return a < b ? b : a; }
template<class T> const T& min(const T& a, const T& b) { return b < a ? b : a; }
}
using namespace std;
extern int MAP_WIDTH;
struct Window { Window(short x); };
Window::Window(short x) {
'''

    @staticmethod
    def dc_call(name, signature, line, registers=None, site=0):
        row = {"name": name, "file": "unit.cpp", "line": line, "site": site,
               "signature": facts.parse_signature(signature)}
        row["signature"]["source"] = "decorated"
        if registers is not None:
            row["registers"] = registers
        return row

    def test_overloads_compare_the_resolved_callee_not_its_name(self):
        # DC calls the int wrappers (?max@@YAHHH@Z, ?min@@YAHHH@Z).
        expected = {"calls": [self.dc_call("max", "int __cdecl max(int, int)", 13, site=2),
                              self.dc_call("min", "int __cdecl min(int, int)", 14, site=4),
                              self.dc_call("_cpp_max", "int const & __cdecl _cpp_max(int const &, int const &)",
                                           15, site=6)]}
        wrong = ("int a = max(0L, static_cast<long>(x) - 1);\n"
                 "int b = min(static_cast<long>(x) + 2, 9L);\n"
                 "long c = cppMax<long>(x, 1L);\n}")
        result = facts.compare_facts(expected, self.extract(self.OVERLOAD_PREFIX + wrong))
        found = {row["subject"]: row for row in result["findings"] if row["kind"] == "helper-overload"}
        self.assertEqual(set(found), {"max", "min", "cppMax"})
        # One selector family: each call must resolve to some selector DC calls.
        self.assertEqual(found["max"]["dreamcast"], "int (int, int) | int const & (int const &, int const &)")
        self.assertEqual(found["max"]["candidate"], "const long & (const long &, const long &)")
        self.assertIn("parameter 1: qualifiers/reference/pointer/base-type", found["max"]["aspects"])
        self.assertEqual(found["cppMax"]["candidate_lines"], [15])
        right = ("int a = max(0, x - 1);\nint b = min(9, x + 2);\nint c = cppMax<int>(x, 1);\n}")
        result = facts.compare_facts(expected, self.extract(self.OVERLOAD_PREFIX + right))
        self.assertFalse(result["findings"])
        self.assertEqual(result["checked"]["helper call overloads"], 3)

    def test_a_selector_family_member_is_compared_with_dreamcasts_wrapper(self):
        # DC 5654 calls the int `max` wrapper; `cppMax(value, 0L)` is cppMax<long>.
        expected = {"calls": [self.dc_call("max", "int __cdecl max(int, int)", 13,
                                           {5: {"kind": "immediate", "value": 0}})]}
        source = "long value = x;\nvalue = cppMax(value, 0L);\n}"
        found = facts.compare_facts(expected, self.extract(self.OVERLOAD_PREFIX + source))["findings"]
        overloads = [row for row in found if row["kind"] == "helper-overload"]
        self.assertEqual(len(overloads), 1)
        self.assertEqual(overloads[0]["candidate"], "const long & (const long &, const long &)")
        source = "long value = x;\nvalue = max(value, 0);\n}"
        found = facts.compare_facts(expected, self.extract(self.OVERLOAD_PREFIX + source))["findings"]
        self.assertFalse([row for row in found if row["kind"] == "helper-overload"])

    def test_a_lone_declaration_difference_is_a_callee_signature_finding(self):
        dc = [{"name": "hero::HasArtifact", "line": 1,
               "signature": {"return": "int", "parameters": ["int"], "variadic": False,
                             "member": True, "source": "decorated", "overloaded": False}}]
        call = {"name": "hero::HasArtifact", "line": 7, "member": True, "result": "unsigned char",
                "template": False, "callee_type": "unsigned char (int)",
                "arguments": [{"type": "int", "constant": None}]}
        found, checked = {}, facts.Counter()
        facts._compare_overloads("helper-overload", dc, [call], found, checked)
        self.assertEqual([key[0] for key in found], ["callee-signature"])
        # The same difference against a name DC overloads is an overload choice.
        dc[0]["signature"]["overloaded"] = True
        found.clear()
        facts._compare_overloads("helper-overload", dc, [call], found, checked)
        self.assertEqual([key[0] for key in found], ["helper-overload"])

    def test_codeview_unsigned_char_reads_as_lowered_bool(self):
        signature = {"return": "void", "parameters": ["unsigned char"], "variadic": False,
                     "member": False, "source": "codeview"}
        call = {"member": False, "result": "void", "arguments": [{"type": "bool", "constant": None}]}
        self.assertEqual(facts._signature_differences(signature, call), [])
        self.assertEqual(facts._signature_differences({**signature, "source": "decorated"}, call),
                         ["parameter 1: base-type"])
        # A by-value top-level const is not part of the converted argument.
        signature = {**signature, "parameters": ["int * const"], "source": "decorated"}
        call["arguments"] = [{"type": "int *", "constant": None}]
        self.assertEqual(facts._signature_differences(signature, call), [])
        # A different parameter count is the callee's declaration, unchecked.
        call["arguments"] *= 2
        self.assertIsNone(facts._signature_differences(signature, call))

    def test_argument_order_follows_dreamcast_constant_registers(self):
        global_width = {"kind": "global", "symbol": "?MAP_WIDTH@@3HA", "name": "MAP_WIDTH"}
        expected = {"calls": [self.dc_call("min", "int __cdecl min(int, int)", 13, {4: global_width}),
                              self.dc_call("max", "int __cdecl max(int, int)", 14,
                                           {4: {"kind": "immediate", "value": 0}})]}
        swapped = "int a = min(x + 2, MAP_WIDTH);\nint b = max(x - 1, 0);\n}"
        result = facts.compare_facts(expected, self.extract(self.OVERLOAD_PREFIX + swapped))
        found = {row["subject"]: row for row in result["findings"]}
        self.assertEqual(set(found), {"min", "max"})
        self.assertEqual(found["min"]["kind"], "argument-order")
        self.assertEqual(found["min"]["dreamcast"], ["MAP_WIDTH", "?"])
        self.assertEqual(found["min"]["candidate"], ["?", "MAP_WIDTH"])
        self.assertEqual(found["max"]["dreamcast"], ["0", "?"])
        native = "int a = min(MAP_WIDTH, x + 2);\nint b = max(0, x - 1);\n}"
        result = facts.compare_facts(expected, self.extract(self.OVERLOAD_PREFIX + native))
        self.assertFalse(result["findings"])
        self.assertEqual(result["checked"]["argument registers"], 2)
        # An unprovable register, or two constants, never claims a swap.
        expected["calls"][1]["registers"] = {}
        both = "int a = min(MAP_WIDTH, x + 2);\nint b = max(x - 1, 0);\n}"
        self.assertFalse(facts.compare_facts(expected, self.extract(self.OVERLOAD_PREFIX + both))["findings"])

    def test_casts_to_the_native_variable_type_report_the_declaration(self):
        expected = {"parameters": [{"name": "x", "type": "short"}],
                    "locals": [{"name": "damage", "type": "int"}, {"name": "limit", "type": "long"}]}
        wrong = "long damage = x; long limit = 2;\nint a = min(static_cast<int>(damage), 5);\n" \
                "int b = min(static_cast<int>(damage), 6) + static_cast<int>(limit);\n}"
        result = facts.compare_facts(expected, self.extract(self.OVERLOAD_PREFIX + wrong))
        found = [row for row in result["findings"] if row["kind"] == "cast-declaration"]
        self.assertEqual(len(found), 1)
        self.assertEqual(found[0]["subject"], "variable damage")
        self.assertEqual(found[0]["dreamcast"], "int")
        self.assertEqual(found[0]["candidate"], {"declared": "long", "cast": "int"})
        self.assertEqual(found[0]["candidate_lines"], [14, 15])
        native = "int damage = x;\nint a = min(damage, 5);\n}"
        result = facts.compare_facts(expected, self.extract(self.OVERLOAD_PREFIX + native))
        self.assertFalse([row for row in result["findings"] if row["kind"] == "cast-declaration"])

    def test_member_casts_compare_with_dreamcasts_field_type(self):
        source = ("struct Army { long hitPoints; short level; };\n"
                  "struct Window { Window(Army& army); };\n"
                  "Window::Window(Army& army) {\n"
                  "int a = static_cast<int>(army.hitPoints);\n"
                  "int b = static_cast<int>(army.level);\n}")
        candidate = self.extract(source)
        self.assertEqual({cast["owner"] for cast in candidate["casts"]}, {"Army"})
        expected = {"fields": {("Army", "hitPoints"): "int", ("Army", "level"): "short"}}
        found = facts.compare_facts(expected, candidate)["findings"]
        self.assertEqual([row["subject"] for row in found], ["member Army::hitPoints"])
        self.assertEqual(found[0]["candidate"], {"declared": "long", "cast": "int"})

    def test_signatures_parse_undname_and_codeview_renderings(self):
        self.assertEqual(facts.parse_signature("int __cdecl max(int, int)"),
                         {"return": "int", "parameters": ["int", "int"], "variadic": False, "member": False})
        self.assertEqual(facts.parse_signature("public: static int __cdecl Timer::Get(void)"),
                         {"return": "int", "parameters": [], "variadic": False, "member": False})
        self.assertEqual(facts.parse_signature(
            "public: struct HeroDestination & __cdecl std::vector<struct HeroDestination, "
            "class std::allocator<struct HeroDestination>>::operator[](unsigned int)")["parameters"],
            ["unsigned int"])
        self.assertEqual(facts.parse_signature("public: bool __cdecl S::operator()(int, char const *) const"),
                         {"return": "bool", "parameters": ["int", "char const *"], "variadic": False,
                          "member": True})
        self.assertEqual(facts.parse_signature("void __cdecl f(char const *, ...)")["variadic"], True)
        self.assertEqual(facts.parse_signature("public: __cdecl hero::hero(void)")["return"], None)
        self.assertEqual(facts.parse_signature("const int &__shcall (const int &, const int &)"),
                         {"return": "const int &", "parameters": ["const int &", "const int &"],
                          "variadic": False, "member": False})

    def test_automatic_objects_supply_destructor_boundaries_but_heap_pointers_do_not(self):
        prefix = '''struct Guard { Guard(); ~Guard(); };
struct Window { Window(); };
Window::Window() {
'''
        expected = {"calls": [{"name": "Guard::~Guard", "line": 10, "file": "unit.cpp"}]}
        for declaration in ("Guard local;", "Guard();"):
            result = facts.compare_facts(expected, self.extract(prefix + declaration + "\n}"))
            self.assertFalse(result["findings"])
            self.assertEqual(result["checked"]["automatic destructor boundaries"], 1)
            self.assertNotIn("source-order pairs", result["checked"])
        for declaration in ("Guard* pointer = new Guard;", "static Guard local;"):
            result = facts.compare_facts(expected, self.extract(prefix + declaration + "\n}"))
            self.assertEqual(result["findings"][0]["kind"], "helper")


class DcOnlyClaimTest(unittest.TestCase):
    SOURCE = ('struct Cell { int amount() const { return 0; } };\n'
              '// Inlined into its callers; Dreamcast keeps the body.\n'
              'DC_ADDRESS(0x00bcac, 0xd8)\n'
              'MAC_ADDRESS(0x00bc5c, 0x114)\n'
              'static int\n'
              'help_text(const Cell* cell)\n'
              '{\n'
              '    return cell->amount();\n'
              '}\n'
              'DC_ADDRESS(0x00bd00, 0x10)\n'
              'int orphan;\n')

    def test_definition_name_skips_annotations_and_comments(self):
        self.assertEqual(facts.definition_name(self.SOURCE, 3), 'help_text')
        self.assertEqual(facts.definition_name(
            'DC_ADDRESS(0x1, 0x2)\nvoid Owner::member(int x)\n{}\n', 1), 'Owner::member')
        self.assertIsNone(facts.definition_name(self.SOURCE, 10))

    def test_locate_binds_the_body_below_a_dc_only_claim(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            path = root / 'unit.cpp'
            path.write_text('#define DC_ADDRESS(a, b)\n#define MAC_ADDRESS(a, b)\n' + self.SOURCE)
            args = [shutil.which('clang'), '--target=i686-pc-windows-msvc', '/c', str(path)]
            with patch.object(facts.clang, 'clang_bin', return_value=args[0]), \
                    patch.object(facts.clang, 'mirror', return_value=root), \
                    patch('homm3.manifest.load'), \
                    patch.object(facts.compilation_database, 'commands',
                                 return_value=[{'file': str(path), 'arguments': args}]):
                parser = facts.CandidateParser(root)
                mangled = parser.locate(path, 5)
                self.assertEqual(mangled, '?help_text@@YAHPBUCell@@@Z')
                candidate = parser(path, mangled)
                self.assertEqual([call['name'] for call in candidate['calls']], ['Cell::amount'])
                with self.assertRaisesRegex(ValueError, 'no definition follows'):
                    parser.locate(path, 12)

    def test_header_body_parses_through_an_including_unit(self):
        from unittest.mock import PropertyMock
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / 'include').mkdir()
            header = root / 'include/cell.h'
            header.write_text('#define DC_ADDRESS(a, b)\nstruct Cell { int value; };\n'
                              'DC_ADDRESS(0x1, 0x2)\ninline int amount(const Cell* cell)\n'
                              '{\n    int doubled = cell->value * 2;\n    return doubled;\n}\n')
            units = {}
            for name in ('alpha', 'beta', 'gamma'):
                units[name] = root / f'{name}.cpp'
                units[name].write_text('#include "cell.h"\n' if name != 'gamma' else 'int x;\n')
            rows = [{'file': str(path), 'arguments': [shutil.which('clang'), '--target=i686-pc-windows-msvc',
                                                      '-I' + str(root / 'include'), '/c', str(path)]}
                    for path in units.values()]
            with patch.object(facts.clang, 'clang_bin', return_value=shutil.which('clang')), \
                    patch.object(facts.clang, 'mirror', return_value=root), \
                    patch('homm3.manifest.load'), \
                    patch.object(facts.Project, 'includes', new_callable=PropertyMock,
                                 return_value=[root / 'include']), \
                    patch.object(facts.compilation_database, 'commands', return_value=rows):
                parser = facts.CandidateParser(root)
                self.assertEqual(parser.translation_unit_for(header), units['alpha'].resolve())
                self.assertEqual(parser.translation_unit_for(header, 'BETA.obj'), units['beta'].resolve())
                # A module whose unit does not include the header falls back.
                self.assertEqual(parser.translation_unit_for(header, 'gamma.obj'), units['alpha'].resolve())
                # The header's own tree wins the fallback over an earlier path.
                own_header = root / 'include/Game/own.h'
                own_header.parent.mkdir()
                own_header.write_text('int own;\n')
                (root / 'src/Game').mkdir(parents=True)
                for name, path in (('aaa', root / 'aaa.cpp'), ('zzz', root / 'src/Game/zzz.cpp')):
                    path.write_text('#include "Game/own.h"\n')
                    rows.append({'file': str(path), 'arguments': [shutil.which('clang'),
                                 '--target=i686-pc-windows-msvc', '-I' + str(root / 'include'),
                                 '/c', str(path)]})
                parser = facts.CandidateParser(root)
                self.assertEqual(parser.translation_unit_for(own_header),
                                 (root / 'src/Game/zzz.cpp').resolve())
                mangled = parser.locate(header, 3, module='beta.obj')
                self.assertEqual(mangled, '?amount@@YAHPBUCell@@@Z')
                candidate = parser(header, mangled, module='beta.obj')
                self.assertEqual([local['name'] for local in candidate['locals']], ['doubled'])
                self.assertEqual(candidate['path'], str(header))
                with self.assertRaisesRegex(ValueError, 'found 0'):
                    parser(root / 'include/orphan.h', mangled)

    def test_corpus_keeps_dc_only_claims_apart_from_retail_claims(self):
        with tempfile.TemporaryDirectory() as tmp:
            src = Path(tmp) / 'src'
            src.mkdir()
            (Path(tmp) / 'include').mkdir()
            (src / 'unit.cpp').write_text(
                'VA(0x00401000, 0x10)\nDC_ADDRESS(0x100, 0x10)\nvoid bound() {}\n'
                'DC_ADDRESS(0x200, 0x10)\nstatic void inlined() {}\n'
                'DC_ADDRESS(0x300, 0x10)\nstatic void unknown() {}\n')
            functions = [{'module': 'unit.obj', 'offset': '0x100'},
                         {'module': 'unit.obj', 'offset': '0x200'}]
            dc_only = []
            claims = dreamcast._source_claims(src, functions=functions, dc_only=dc_only)
            self.assertEqual([(c.va, c.dc_offset) for c in claims], [(0x401000, 0x100)])
            self.assertEqual([(c.va, c.dc_offset, c.path, c.line) for c in dc_only],
                             [(None, 0x200, 'src/unit.cpp', 4)])


class CommandTest(unittest.TestCase):
    def test_audit_is_a_dispatched_command(self):
        dreamcast._redirect(["audit"])
        args = dreamcast._build_parser().parse_args(["audit", "--module", "townmgr", "--json"])
        self.assertEqual(args.module, "townmgr")
        self.assertTrue(args.json)
        self.assertEqual(args.suppressions, facts.DEFAULT_SUPPRESSIONS)
        args = dreamcast._build_parser().parse_args(
            ["audit", "town::save", "--no-suppressions"])
        self.assertIsNone(args.suppressions)

    def test_suppressions_are_function_scoped_and_stale_entries_fail(self):
        results = [
            {"module": "a.obj", "dc_offset": 0x10, "source_sha256": "a",
             "findings": [{"id": "0123456789ab"}, {"id": "0123456789ab"}]},
            {"module": "b.obj", "dc_offset": 0x20, "source_sha256": "b",
             "findings": [{"id": "0123456789ab"}]},
            # Selected, but its definition did not parse: nothing was compared.
            {"module": "c.obj", "dc_offset": 0x40, "findings": [],
             "coverage_gaps": ["selected function contains invalid/recovered AST nodes"]},
        ]
        suppressions = {
            ("a.obj", 0x10, "0123456789ab"): facts.Suppression(9, "retail ABI"),
            ("b.obj", 0x20, "ba9876543210"): facts.Suppression(6, "stale"),
            ("c.obj", 0x40, "ba9876543210"): facts.Suppression(6, "unchecked"),
            ("outside.obj", 0x30, "ba9876543210"): facts.Suppression(5, "not selected"),
        }
        self.assertEqual(facts.apply_suppressions(results, suppressions),
                         [("b.obj", 0x20, "ba9876543210")])
        self.assertFalse(results[0]["findings"])
        self.assertEqual(len(results[0]["suppressed_findings"]), 2)
        self.assertEqual(results[0]["suppressed_findings"][0]["suppression_confidence"], 9)
        self.assertEqual(results[1]["findings"], [{"id": "0123456789ab"}])

    def test_suppression_tsv_is_strict(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "s.tsv"
            path.write_text("module\tdc_offset\tfinding_id\tconfidence\treason\n"
                            "unit.obj\t0x123\t0123456789ab\t9\tretail ABI\n")
            self.assertEqual(facts.load_suppressions(path),
                             {("unit.obj", 0x123, "0123456789ab"):
                              facts.Suppression(9, "retail ABI")})
            path.write_text("module\tdc_offset\tfinding_id\tconfidence\treason\n"
                            "unit.obj\tbad\t0123456789ab\t9\tretail ABI\n")
            with self.assertRaises(facts.SuppressionError):
                facts.load_suppressions(path)
            path.write_text("module\tdc_offset\tfinding_id\tconfidence\treason\n"
                            "unit.obj\t0x123\t0123456789ab\t11\tretail ABI\n")
            with self.assertRaises(facts.SuppressionError):
                facts.load_suppressions(path)

    def test_exit_codes_do_not_hide_gaps_or_findings(self):
        # Gaps used to exit 2, indistinguishable from input errors.
        for findings, gaps, code in (([], [], 0), ([{}], [], 1), ([], ["parse failure"], 3),
                                     ([{}], ["parse failure"], 4)):
            row = {"findings": findings, "coverage_gaps": gaps}
            with patch("homm3.analysis.dc_lines.load_symbols"), patch("homm3.core.inputs.read_dreamcast_exe"), \
                 patch("homm3.core.nb11_types.Types.from_symbols"), patch.object(facts, "audit", return_value=row), \
                 contextlib.redirect_stdout(io.StringIO()) as out:
                self.assertEqual(facts.run(None, [{}], as_json=True), code)
            self.assertEqual(json.loads(out.getvalue())["summary"]["coverage_gaps"], len(gaps))
        self.assertEqual(facts.audit_exit_code(1, 1, 1), 2)

    def test_coverage_gaps_are_logged_as_answers_not_failures(self):
        from homm3.core import usage
        for rc, outcome in ((3, "difference"), (4, "difference"), (2, "error")):
            records = []
            with self.subTest(rc=rc), contextlib.redirect_stderr(io.StringIO()):
                self.assertEqual(usage.run_logged(
                    lambda argv: rc, [], lambda code, **meta: records.append(meta),
                    difference_codes=(3, 4)), rc)
            self.assertEqual(records[0]["outcome"], outcome)


if __name__ == "__main__":
    unittest.main()

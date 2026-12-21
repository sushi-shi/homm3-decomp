"""The clean-source generator: lexer passes, rules, self-checks and guards."""
import collections
import re
import tempfile
import unittest
from pathlib import Path

from homm3.clean import source
from homm3.clean.source import CleanError

REPO = Path(__file__).resolve().parents[3]


def clean(text: str, counts=None) -> str:
    return source.clean_text(text, "test.cpp", counts)


class CommentTest(unittest.TestCase):
    def test_comments_never_join_tokens(self):
        self.assertEqual(source.strip_comments("a/**/b")[0], "a b")
        self.assertEqual(clean("int/* 0x00401000 */value;\n"), "int value;\n")

    def test_literals_are_untouched(self):
        text = 'const char* a = "// not a comment /* nor this */";\nchar b = \'/\';\n'
        self.assertEqual(clean(text), text)

    def test_block_comment_keeps_line_breaks_in_code(self):
        self.assertEqual(source.strip_comments("a; /* one\ntwo */ b;")[0], "a;\n b;")
        self.assertEqual(source.strip_comments("a;/* one\ntwo */b;")[0], "a; \nb;")

    def test_block_comment_in_directive_is_one_space(self):
        text = "#define A 1 /* one\ntwo */ + 2\nint x;\n"
        self.assertEqual(clean(text), "#define A 1 + 2\nint x;\n")

    def test_line_comment_swallows_its_continuation(self):
        self.assertEqual(clean("x; // hidden \\\nreturn 1;\ny;\n"), "x;\ny;\n")

    def test_comment_count(self):
        counts = collections.Counter()
        clean("// DC 0x1234\nint x; /* b */\n// The map width.\nint w;\n", counts)
        self.assertEqual(counts["comment (dropped)"], 1)
        self.assertEqual(counts["comment (kept)"], 2)

    def test_dropped_own_line_comment_takes_its_line(self):
        self.assertEqual(clean("a;\n    // Mac 0x123456 calls it.\n    b;\n"), "a;\n    b;\n")
        self.assertEqual(clean("a; // retail 0x4d1230\nb;\n"), "a;\nb;\n")


class ConditionalTest(unittest.TestCase):
    def resolve(self, text):
        return source.resolve_conditionals(text, "test.cpp", collections.Counter())

    def test_mac_arm_is_dropped_and_windows_arm_unwrapped(self):
        text = "#if defined(HOMM3_TARGET_MAC)\nmac();\n#else\nwin();\n#endif\n"
        self.assertEqual(self.resolve(text), "win();\n")
        self.assertEqual(self.resolve("#ifndef HOMM3_TARGET_MAC\nwin();\n#endif\n"), "win();\n")
        self.assertEqual(self.resolve("#ifdef __clang__\nx;\n#endif\ny;\n"), "y;\n")

    def test_carcass_block_is_deleted(self):
        counts = collections.Counter()
        text = "a;\n#if 0  // @carcass\nVA(0x1, 0x2)\nvoid f() {}\n#endif  // @carcass\nb;\n"
        self.assertEqual(clean(text, counts), "a;\nb;\n")
        self.assertEqual(counts["#if 0 block"], 1)

    def test_unrelated_conditionals_pass_through(self):
        text = "#ifdef min\n#undef min\n#endif\n#if defined(_MSC_VER) && _MSC_VER <= 1200\nx;\n#endif\n"
        self.assertEqual(self.resolve(text), text)

    def test_nested_resolution_keeps_outer_structure(self):
        text = ("#ifdef _WIN32\n#if defined(__POWERPC__)\nppc;\n#else\nx86;\n#endif\n"
                "#endif\n")
        self.assertEqual(self.resolve(text), "#ifdef _WIN32\nx86;\n#endif\n")

    def test_dead_arm_hides_nested_conditionals(self):
        text = "#if defined(__MWERKS__)\n#ifdef anything\nx;\n#else\ny;\n#endif\n#endif\nz;\n"
        self.assertEqual(self.resolve(text), "z;\n")

    def test_elif_chain(self):
        text = "#if defined(__clang__)\na;\n#elif defined(FOO)\nb;\n#else\nc;\n#endif\n"
        self.assertEqual(self.resolve(text), "#if defined(FOO)\nb;\n#else\nc;\n#endif\n")
        text = "#if defined(FOO)\na;\n#elif defined(HOMM3_TARGET_MAC)\nb;\n#else\nc;\n#endif\n"
        self.assertEqual(self.resolve(text), "#if defined(FOO)\na;\n#else\nc;\n#endif\n")

    def test_three_valued_logic(self):
        self.assertEqual(
            self.resolve("#if defined(FOO) && defined(__clang__)\na;\n#endif\nb;\n"), "b;\n")
        self.assertEqual(
            self.resolve("#if defined(FOO) || !defined(__clang__)\na;\n#endif\n"), "a;\n")

    def test_undecidable_mix_fails_closed(self):
        with self.assertRaisesRegex(CleanError, "test.cpp:1"):
            self.resolve("#if defined(FOO) || defined(HOMM3_TARGET_MAC)\na;\n#endif\n")

    def test_source_definition_of_a_switch_fails(self):
        with self.assertRaisesRegex(CleanError, "HOMM3_RMG_HOTFIX"):
            clean("#define HOMM3_RMG_HOTFIX\n")

    def test_unbalanced_fails(self):
        with self.assertRaises(CleanError):
            self.resolve("#if defined(FOO)\na;\n")
        with self.assertRaises(CleanError):
            self.resolve("#endif\n")


class RuleTest(unittest.TestCase):
    def test_annotation_lines_are_deleted(self):
        text = ("VA(0x0047bc00, 0xb8)\nDC_ADDRESS(0x072538, 0x52)\nDC_LOC(605, 16)\n"
                "MAC_ADDRESS(0x08a684, 0xa8)\nVA_AT(h3maped, 0x1, 0x2)\nvoid f()\n{\n}\n")
        self.assertEqual(clean(text), "void f()\n{\n}\n")
        self.assertEqual(clean("VA_COMPGEN(0x1, 0x2, STATIC_CTOR, g_x)\nint y;\n"), "int y;\n")
        self.assertEqual(clean("DC_ADDRESS(0x1, 0x2)\nDC_LOC(70, 1)  // terrain.h\nint z();\n"),
                         "int z();\n")
        self.assertEqual(clean("MAC_COMPGEN_ADDRESS(0x1, 0x2, STATIC_CTOR, g_x)\nint y;\n"),
                         "int y;\n")
        self.assertEqual(clean("VA_COMPGEN_AT(h3maped, 0x1, 0x2, STATIC_CTOR, g_x)\nint y;\n"),
                         "int y;\n")

    def test_data_prefix(self):
        self.assertEqual(clean("DATA(0x006aac70) Bitmap16Bit g_initWin(0, 0);\n"),
                         "Bitmap16Bit g_initWin(0, 0);\n")

    def test_data_compgen_is_its_value(self):
        text = 'f(DATA_COMPGEN(0x0068c87c, wingraphSourceFile,\n         "a, (b)"));\n'
        self.assertEqual(clean(text), 'f("a, (b)");\n')

    def test_guard_is_dropped(self):
        self.assertEqual(clean("{\n    DATA_COMPGEN_GUARD(0x1, g, owner)\n    static int x;\n}\n"),
                         "{\n    static int x;\n}\n")

    def test_size_takes_its_semicolon(self):
        self.assertEqual(clean("struct A {};\nSIZE(A, 0x14);\nint x;\n"), "struct A {};\nint x;\n")
        self.assertEqual(clean("struct A {}; SIZE(A, 4);\n"), "struct A {};\n")

    def test_override_is_dropped(self):
        self.assertEqual(clean("virtual int f() OVERRIDE;\nvirtual void g() OVERRIDE {}\n"),
                         "virtual int f();\nvirtual void g() {}\n")

    def test_release_verify(self):
        self.assertEqual(clean("    HOMM3_RELEASE_VERIFY(p != NULL);\n"),
                         "    static_cast<void>(p != NULL);\n")

    def test_memset(self):
        self.assertEqual(
            clean("    MEMSET(m_heroes, heroIdNone, sizeof(m_heroes), i);\n"),
            "    for (i = 0; i < static_cast<int>(sizeof(m_heroes) / sizeof(m_heroes[0])); ++i)\n"
            "        m_heroes[i] = heroIdNone;\n")
        self.assertEqual(
            clean("MEMSET(&m_t[1], 0, 4 * sizeof(m_t[0]), r);\n"),
            "for (r = 0; r < static_cast<int>((4 * sizeof(m_t[0])) / sizeof((&m_t[1])[0])); ++r)\n"
            "    (&m_t[1])[r] = 0;\n")

    def test_memcpy(self):
        self.assertEqual(
            clean("MEMCPY(a, t[i].cost,\n       N * sizeof(a[0]), r);\n"),
            "for (r = 0; r < static_cast<int>((N * sizeof(a[0])) / sizeof(a[0])); ++r)\n"
            "    a[r] = t[i].cost[r];\n")

    def test_memset_local_takes_its_semicolon(self):
        self.assertEqual(
            clean("    MEMSET_LOCAL(f, 0, num * sizeof(f[0]), num, i);\n"),
            "    for (int i = 0; i < num; ++i) {\n        f[i] = 0;\n    }\n")

    def test_native_key_code(self):
        self.assertEqual(clean("case H3_NATIVE_KEY_CODE(VK_UP, 0x7e):\n"), "case VK_UP:\n")

    def test_codewarrior_bitfield_read(self):
        self.assertEqual(clean(
            "#if defined(__MWERKS__)\n"
            "#define H3_ENUM_BITFIELD(type, field) static_cast<type>(field)\n"
            "#else\n"
            "#define H3_ENUM_BITFIELD(type, field) (field)\n"
            "#endif\n"
            "return H3_ENUM_BITFIELD(TArtifact, skeleton_info.artifact);\n"
            "#undef H3_ENUM_BITFIELD\n"),
            "return skeleton_info.artifact;\n")

    def test_rules_nest_innermost_first(self):
        self.assertEqual(
            clean('HOMM3_RELEASE_VERIFY(f(DATA_COMPGEN(0x1, n, "s")));\n'),
            'static_cast<void>(f("s"));\n')

    def test_arity_and_call_form_fail_closed(self):
        with self.assertRaisesRegex(CleanError, "test.cpp:2: VA takes 2"):
            clean("int a;\nVA(0x1)\n")
        with self.assertRaisesRegex(CleanError, "without arguments"):
            clean("int VA;\n")

    def test_rule_names_inside_literals_are_untouched(self):
        text = 'const char* s = "VA(0x1, 0x2) OVERRIDE";\nSIZE size;\n'
        with self.assertRaises(CleanError):
            clean(text)                      # bare SIZE is not a rule call
        self.assertEqual(clean('const char* s = "VA(0x1, 0x2) OVERRIDE";\n'),
                         'const char* s = "VA(0x1, 0x2) OVERRIDE";\n')

    def test_rule_table_covers_the_annotation_headers(self):
        for header in ("include/Game/va.h",):
            text = source.strip_comments((REPO / header).read_text())[0]
            for name in re.findall(r"^\s*#\s*define\s+(\w+)", text, re.M):
                if name.endswith("_H") or name in source.RESOLVED_SWITCHES:
                    continue
                with self.subTest(header=header, name=name):
                    self.assertTrue(name in source.CALL_RULES or name in source.WORD_RULES)


class DirectiveTest(unittest.TestCase):
    def test_include_walk_keeps_header_spelling_across_repeated_lookups(self):
        with tempfile.TemporaryDirectory() as directory:
            repo = Path(directory)
            (repo / 'Include').mkdir()
            (repo / 'Include' / 'HEADER.H').touch()
            cache = {}
            for name in ('header.h', 'HEADER.H'):
                target = source._resolve_include(repo, 'src/f.cpp', '"', name,
                                                 ['Include'], cache)
                self.assertEqual(target, 'Include/HEADER.H')

    def test_dropped_includes(self):
        counts = collections.Counter()
        text = '#include "va.h"\n#include "codewarrior_prefix.h"\n#include "a.h"\n'
        self.assertEqual(clean(text, counts), '#include "va.h"\n#include "a.h"\n')
        self.assertEqual(counts["#include of a dropped header"], 1)

    def test_stand_in_keeps_the_header_handle_and_nothing_else(self):
        # VC6 numbers each header it opens: the stand-in exists for that,
        # so it declares nothing and is written with its own text.
        for relative, text in source.STAND_INS.items():
            with self.subTest(header=relative):
                self.assertNotIn(relative, source.DROP_FILES)
                code = source.strip_comments(text)[0]
                self.assertEqual(re.findall(r"^\s*#\s*(\w+)", code, re.M),
                                 ["ifndef", "define", "endif"])
                self.assertEqual(source.residue_in_text(text).keys() -
                                 {"comment the classifier would change"}, set())

    def test_rule_macro_definition_is_dropped(self):
        self.assertEqual(clean("#define H3_NATIVE_KEY_CODE(w, m) (w)\nint x;\n"), "int x;\n")

    def test_steering_pragmas_go_and_semantic_ones_stay(self):
        counts = collections.Counter()
        text = "#pragma inline_depth(0)\n#pragma auto_inline(off)\n#pragma pack(push, 1)\n"
        self.assertEqual(clean(text, counts), "#pragma pack(push, 1)\n")
        self.assertEqual(counts["#pragma inline_depth"], 1)
        self.assertEqual(counts["#pragma auto_inline"], 1)

    def test_unknown_pragma_fails_closed(self):
        with self.assertRaisesRegex(CleanError, "unknown pragma"):
            clean("#pragma optimize(\"\", off)\n")


class TidyTest(unittest.TestCase):
    def test_blank_runs_collapse(self):
        self.assertEqual(source.tidy("\n\na;\n\n\n\nb;\n\n"), "a;\n\nb;\n")

    def test_blanks_at_block_edges_go(self):
        self.assertEqual(source.tidy("{\n\n    a;\n\n}\n"), "{\n    a;\n}\n")

    def test_continuations_are_preserved(self):
        self.assertEqual(source.tidy("#define A \\\n\n\nint x;\n"), "#define A \\\n\nint x;\n")
        self.assertEqual(source.tidy("a; \\ \n"), "a; \\ \n")

    def test_input_with_sentinel_fails(self):
        with self.assertRaises(CleanError):
            clean("int a;\x01\n")


class SelfCheckTest(unittest.TestCase):
    def test_residue_finds_scaffolding(self):
        text = ('// DC 0x1234\n#include "codewarrior_prefix.h"\nVA(0x1, 0x2)\n'
                '#if defined(HOMM3_TARGET_MAC)\n'
                "#endif\n#pragma inline_depth(0)\n#if 0\n#endif\nH3EnumIndex(x);\n"
                "int y OVERRIDE;\n")
        found = source.residue_in_text(text)
        for name in ("comment the classifier would change", '#include codewarrior_prefix.h',
                     "VA",
                     "HOMM3_TARGET_MAC",
                     "#pragma inline_depth", "#if 0", "H3EnumIndex", "OVERRIDE"):
            with self.subTest(name=name):
                self.assertIn(name, found)

    def test_residue_ignores_literals_and_ordinary_names(self):
        self.assertEqual(source.residue_in_text('const char* s = "VA(1) // x";\nSIZE size;\n'), {})

    def test_stranded_is_a_delta(self):
        self.assertEqual(source.stranded("if (easy)\n    ;\n", "if (easy)\n    ;\n"), [])
        self.assertEqual(source.stranded("f();\nX(1);\n", "f();\n;\n"), [(2, ";")])

    def test_patch_counts(self):
        patches = {"a.cpp": [(1, "old", "new")]}
        self.assertEqual(source.apply_patches("a.cpp", "x old y", patches), "x new y")
        with self.assertRaisesRegex(CleanError, "a.cpp, expected 1"):
            source.apply_patches("a.cpp", "old old", patches)


class SourceGuideTest(unittest.TestCase):
    def test_only_guide_markdown_is_exported_at_its_original_depth(self):
        with tempfile.TemporaryDirectory() as tmp:
            repo = Path(tmp)
            guide = "scripts/homm3/clean/project/docs"
            for name in ("docs/research.md", f"{guide}/README.md",
                         f"{guide}/formats/maps.md", f"{guide}/formats/sample.bin"):
                page = repo / name
                page.parent.mkdir(parents=True, exist_ok=True)
                page.write_text(name)
            out = repo / "build/clean"
            source.write_guide(repo, out, {})
            pages = {p.relative_to(out).as_posix(): p.read_text()
                     for p in out.rglob("*") if p.is_file()}
            self.assertEqual(pages, {
                "docs/README.md": f"{guide}/README.md",
                "docs/formats/maps.md": f"{guide}/formats/maps.md",
            })

    def test_sites_in_the_same_function_link_to_separate_clean_lines(self):
        page = ("# Topic\n\n## [src/a.cpp](../../src/a.cpp)\n\n"
                "| `f` | Never read | Complete | Saves the cost. |\n"
                "| `f` | Never read | Complete | Saves it again. |\n")
        files = {"src/a.cpp": "void f() {\n  // Never read.\n  int x = 1;\n"
                              "  // Never read. The second value.\n  int y = 2;\n}\n"}
        self.assertEqual(source.link_dead_code(page, files),
                         "# Topic\n\n## [src/a.cpp](../../src/a.cpp)\n\n"
                         "| [`f`](../../src/a.cpp#L2) | Never read | Complete | Saves the cost. |\n"
                         "| [`f`](../../src/a.cpp#L4) | Never read | Complete | Saves it again. |\n")

    def test_a_stale_table_leaves_just_the_file_link(self):
        page = ("## [src/a.cpp](../../src/a.cpp)\n\n"
                "| `f` | Unused | Complete | Reserves a slot. |\n")
        for body in ("", "// Never read.\n", "// Unused.\n// Unused.\n"):
            with self.subTest(body=body):
                self.assertEqual(source.link_dead_code(page, {"src/a.cpp": body}), page)


class OutputGuardTest(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.repo = Path(self.tmp.name) / "repo"
        (self.repo / "build").mkdir(parents=True)

    def tearDown(self):
        self.tmp.cleanup()

    def test_repository_output_must_be_below_build(self):
        with self.assertRaisesRegex(CleanError, "below build"):
            source.validate_out_root(self.repo / "src", self.repo)
        with self.assertRaisesRegex(CleanError, "below build"):
            source.validate_out_root(self.repo / "build", self.repo)
        self.assertEqual(source.validate_out_root(self.repo / "build/clean", self.repo),
                         (self.repo / "build/clean").resolve())

    def test_broad_roots_are_refused(self):
        for target in (self.repo, self.repo.parent, Path("/")):
            with self.subTest(target=target), self.assertRaisesRegex(CleanError, "broad"):
                source.validate_out_root(target, self.repo)

    def test_existing_output_needs_the_marker(self):
        out = self.repo / "build/clean"
        out.mkdir()
        with self.assertRaisesRegex(CleanError, "unmarked"):
            source.validate_out_root(out, self.repo)
        (out / source.GENERATED_MARKER).write_text("something else\n")
        with self.assertRaisesRegex(CleanError, "unmarked"):
            source.validate_out_root(out, self.repo)
        (out / source.GENERATED_MARKER).write_text(source.GENERATED_MARKER_CONTENT)
        source.validate_out_root(out, self.repo)

    def test_git_worktree_and_symlink_are_refused(self):
        out = Path(self.tmp.name) / "elsewhere"
        out.mkdir()
        (out / source.GENERATED_MARKER).write_text(source.GENERATED_MARKER_CONTENT)
        (out / ".git").write_text("gitdir: /x\n")
        with self.assertRaisesRegex(CleanError, "Git worktree"):
            source.validate_out_root(out, self.repo)
        link = self.repo / "build/link"
        link.symlink_to(out)
        with self.assertRaisesRegex(CleanError, "symlink"):
            source.validate_out_root(link, self.repo)

    def test_existing_file_is_refused(self):
        target = self.repo / "build/file"
        target.write_text("x")
        with self.assertRaisesRegex(CleanError, "not a directory"):
            source.validate_out_root(target, self.repo)


class DeadCodeGateTest(unittest.TestCase):
    def findings(self, text):
        return source.dead_code_findings(text, "a.cpp")

    def test_headed_dead_code_passes(self):
        text = ("// Dead in retail (never called; SoD 3.1 /Od 0x5be2c0, unconfirmed in\n"
                "// Complete): nothing calls it.\n"
                "DC_ADDRESS(0x1, 0x2)\nOD_ADDRESS(0x5be2c0, 0x32)\nvoid f() {}\n"
                "// Dead in retail (debug build only; SoD 3.1, unconfirmed in Complete): a\n"
                "// trace.\n#ifdef _DEBUG\n#endif\n"
                "VA(0x401000, 0x10)\nOD_ADDRESS(0x6cb170, 0x7e)\nvoid g() {}\n")
        self.assertEqual(self.findings(text), [])

    def test_a_definition_heading_covers_its_debug_blocks(self):
        text = ("// Dead in retail (debug build only; SoD 3.1 /Od 0x72ecf0, unconfirmed in\n"
                "// Complete): a trace.\nVA(0x601820, 0x70)\nint f()\n{\n#ifdef _DEBUG\n"
                "#endif\n    return 1;\n}\n\nint g()\n{\n#ifdef _DEBUG\n#endif\n}\n")
        found = self.findings(text)
        self.assertEqual(len(found), 1, found)
        self.assertIn("a.cpp:13:", found[0])

    def test_unheaded_dead_code_and_stray_headings_fail(self):
        text = ("// Unreferenced.\nOD_ADDRESS(0x5be2c0, 0x32)\nvoid f() {}\n"
                "#ifdef _DEBUG\n#endif\n"
                "// Dead in retail (SoD 3.1 /Od 0x6512f0): a flag.\nint x;\n")
        found = self.findings(text)
        self.assertEqual(len(found), 3, found)
        self.assertIn("OD_ADDRESS-only", found[1] + found[2])


if __name__ == "__main__":
    unittest.main()

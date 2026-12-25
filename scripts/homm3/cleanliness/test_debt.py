import tempfile
import unittest
from pathlib import Path

from homm3.cleanliness import debt


class Tree(unittest.TestCase):
    """Each row against a scratch tree: positives count, look-alikes do not."""

    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.root = Path(temporary.name)
        (self.root / "src").mkdir()
        (self.root / "include").mkdir()
        (self.root / "config").mkdir()

    def write(self, rel, text):
        path = self.root / rel
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text)

    def sites(self, key):
        row, = debt.measure(self.root, keys={key}, literals=False)
        return row

    def test_if0_bodies_are_blanked_and_counted(self):
        code = "a;\n#if 0\ngoto x;\n#if 1\nb;\n#endif\n#else\ngoto y;\n#endif\n"
        blanked = debt.blank_if0(code)
        self.assertNotIn("goto x", blanked)
        self.assertIn("goto y", blanked)
        self.assertEqual(blanked.count("\n"), code.count("\n"))
        self.write("src/a.cpp", "void f() {\n" + code + "}\n#if 0  // @carcass\n#endif\n")
        self.assertEqual(self.sites("gotos").open, 1)
        row = self.sites("if0")
        self.assertEqual(row.open, 2)
        self.assertEqual(sorted(s.kind for s in row.sites), ["carcass", "disabled"])

    def test_comments_and_strings_never_count(self):
        self.write("src/a.cpp", '// goto x; static_cast<int>(y)\n'
                                'const char* s = "goto x; union {";\n')
        for key in ("gotos", "casts", "unions"):
            self.assertEqual(self.sites(key).open, 0, key)

    def test_casts_and_unions(self):
        self.write("include/a.h", "union U { int a; };\nstruct S { union { int b; }; };\n"
                                  "enum EKind { A };\n"
                                  "inline int f(long x) { return static_cast<int>(x); }\n"
                                  "inline void g(long x) {\n  static_cast<unsigned char>(x);\n"
                                  "  static_cast<EKind>(x);\n  static_cast<const S*>(p);\n"
                                  "  static_cast<std::vector<int> >(v);\n  const_cast<S*>(q);\n"
                                  "  static_cast<DWORD>(x);\n}\n")
        self.assertEqual([s.kind for s in self.sites("unions").sites], ["a", "b"])
        self.assertEqual([s.kind for s in self.sites("casts").sites],
                         ["static int/long", "static narrowing", "static enum", "static pointer",
                          "static class/typedef", "const", "static unsigned"])

    def test_family_verdicts_match_a_kind(self):
        self.write("src/a.cpp", "void f() {\n  a = static_cast<char>(b);\n"
                                "  c = static_cast<int>(d);\n}\n")
        self.write("config/reviews/debt.tsv",
                   "category\tfile\tdetail\treason\n"
                   "casts:static narrowing\t*\t*\tbyte stores the retail field width\n")
        row = self.sites("casts")
        self.assertEqual((row.open, row.total), (1, 2))
        self.assertEqual(row.sites[0].kind, "static int/long")

    def test_globals_split_by_census_status(self):
        self.write("src/a.cpp", "int g_alpha;\nint g_beta;\nvoid f() { g_alpha = g_beta; }\n")
        self.write("config/reviews/global-names.tsv", "name\tstatus\tdc_name\n"
                                                      "g_alpha\tambiguous\t\n")
        self.assertEqual(sorted(s.kind for s in self.sites("globals").sites),
                         ["ambiguous", "not in census"])

    def test_global_verdict_keeps_only_the_exact_spelling(self):
        self.write("src/a.cpp", "int g_sound, g_soundExtra;\n")
        self.write("config/reviews/global-names.tsv",
                   "name\tstatus\tdc_name\tevidence\n"
                   "g_sound\tproven\tg_sound\tCodeView global g_sound at 0x1234.\n"
                   "g_soundExtra\tno-compatible-dc-ref\t\t\n")
        row = self.sites("globals")
        self.assertEqual((row.open, row.total), (1, 2))
        self.assertEqual(row.sites[0].kind, "no-compatible-dc-ref")
        self.assertEqual(row.kept[0][1].reason, "CodeView global g_sound at 0x1234.")

    def test_placeholder_members_skip_uses_and_find_reserved_locals(self):
        self.write("include/a.h", "struct S {\n  int m_unknown14;\n  char m_padding0[3];\n"
                                  "  char reserved[80];\n  long reserved_funds[7];\n"
                                  "  int m_field60;\n};\n")
        self.write("src/a.cpp", "void S::f() {\n  m_unknown14 = 0;\n  char aReserved[4];\n"
                                "  s >> aReserved;\n  w(&aReserved, 4);\n}\n")
        kinds = sorted(s.kind for s in self.sites("members").sites)
        self.assertEqual(kinds, ["field", "pad", "reserved", "reserved local", "unknown"])

    def test_bare_blocks_need_a_statement_inside_a_body(self):
        self.write("src/a.cpp", "int t[2][2] = { {1, 2}, {3, 4} };\n"
                                "void f() {\n  a();\n  {\n    int b = 1;\n  }\n"
                                "  if (x) {\n    c();\n  }\n}\n")
        row = self.sites("bare-blocks")
        self.assertEqual([s.line for s in row.sites], [4])
        self.assertEqual([s.text for s in row.sites], ["{ int b = 1;"])

    def test_bool_returns(self):
        self.write("src/a.cpp",
                   "int yes(int a) {\n  if (a) return 1;\n  return 0;\n}\n"
                   "int cmp(int a, int b) {\n  return a < b;\n}\n"
                   "int written(int a) { return writeValue<unsigned char>(out, a); }\n"
                   "int ok(int a) { return writeValue<unsigned char>(out, a) == 1; }\n"
                   "int count(int a) {\n  if (a) return 2;\n  return 0;\n}\n"
                   "void v() {\n  return;\n}\n"
                   "unsigned char flag(int a) {\n  return a ? 1 : 0;\n}\n")
        self.assertEqual(sorted(s.text for s in self.sites("bool-returns").sites),
                         ["int cmp(int a, int b) {",
                          "int ok(int a) { return writeValue<unsigned char>(out, a) == 1; }",
                          "int yes(int a) {"])

    def test_sdk_by_hand(self):
        self.write("src/a.cpp",
                   "void f(long lParam, unsigned wParam, long hr) {\n"
                   "  x = lParam & 0xFFFF;\n  y = lParam >> 16;\n"
                   "  e = hr & 0xffff;\n  if (r == 0x88760096) g();\n"
                   "  ::SendMessage(h, 0x0111, MAKEWPARAM(1, 0), 0);\n"
                   "  ::MessageBox(h, t, c, 0x30);\n"
                   "  mask = (red << 16) | red;\n"
                   "  ::PostMessage(h, WM_SIZE, 0, (cy << 16) | cx);\n"
                   "  MessageBox(TFormattedString(fmt, 8));\n"
                   "  CheckMenuItem(m, 0xb798, 0);\n  CheckMenuItem(m, ID_X, MF_CHECKED);\n}\n")
        kinds = sorted(s.kind for s in self.sites("sdk").sites)
        self.assertEqual(kinds, ["HIWORD", "HRESULT number", "HRESULT_CODE", "LOWORD", "MAKELONG",
                                 "MessageBox flags", "menu number", "message number"])

    def test_mfc_bodies_count_only_in_editor_trees(self):
        self.write("config/project.toml",
                   '[inputs.retail]\npath = "x"\n[inputs.ed]\nimage = true\nsources = "ed"\n')
        self.assertIsNone(self.sites("mfc").open)            # no MFC headers staged
        self.write("build/mfc-sp3/include/afxwin1.inl",
                   "_AFXWIN_INLINE int CRect::Width() const\n\t{ return right - left; }\n"
                   "_AFXWIN_INLINE BOOL CRect::IsRectEmpty() const\n\t{ return ::IsRectEmpty(this); }\n"
                   "_AFXWIN_INLINE BOOL CWnd::EnableWindow(BOOL b)\n"
                   "\t{ ASSERT(::IsWindow(m_hWnd)); return ::EnableWindow(m_hWnd, b); }\n"
                   "_AFXWIN_INLINE int CButton::GetCheck() const\n"
                   "\t{ ASSERT(::IsWindow(m_hWnd)); return (int)::SendMessage(m_hWnd, BM_GETCHECK, 0, 0); }\n")
        from homm3.cleanliness import mfc_inline
        mfc_inline.inventory.cache_clear()
        line = ("void f() { ::EnableWindow(p->m_hWnd, TRUE); n = rc.right - rc.left;\n"
                "  m = rc.right - left; ::IsRectEmpty(&rc); ::EnableWindow(hwnd, 0);\n"
                "  c = ::SendMessage(h, BM_GETCHECK, 0, 0); }\n")
        self.write("src/ed/a.cpp", line)
        self.write("src/a.cpp", line)
        row = self.sites("mfc")
        self.assertEqual(sorted(s.kind for s in row.sites),
                         ["CButton::GetCheck", "CRect::IsRectEmpty", "CRect::Width",
                          "CWnd::EnableWindow"])
        self.assertEqual({s.rel for s in row.sites}, {"src/ed/a.cpp"})
        mfc_inline.inventory.cache_clear()

    def test_offsets_this_varargs(self):
        self.write("src/a.cpp",
                   "void f(const char* fmt, ...) {\n  va_list v;\n  va_start(v, fmt);\n"
                   "  a = p[-2];\n  b = reinterpret_cast<char*>(q) - 4;\n"
                   "  c = reinterpret_cast<char*>(this) + 8;\n  d = p[i - 1];\n}\n")
        self.assertEqual(self.sites("negative-offsets").open, 2)
        self.assertEqual(self.sites("this-arithmetic").open, 1)
        self.assertEqual(self.sites("varargs").open, 1)

    def test_dead_declarations(self):
        self.write("include/a.h", "struct S {\n  void used();\n  void dead();\n"
                                  "  virtual int pure() = 0;\n};\n")
        self.write("src/a.cpp", "void S::used() { pure(); }\n")
        self.assertEqual([s.kind for s in self.sites("dead-declarations").sites], ["dead"])

    def test_flagged_levers_skip_pointers_to_a_note(self):
        self.write("src/a.cpp", "// FLAGGED FOR CLEANUP (lever, 2026-11-28): x\n"
                                "// see the FLAGGED FOR CLEANUP note there\n"
                                "// keeps it. FLAGGED FOR CLEANUP\n")
        self.assertEqual(self.sites("flagged").open, 2)

    def test_profile_variants(self):
        self.write("config/units.toml",
                   'game_base = ["/O2", "/Ob2"]\ngame_base_yx = ["/O2", "/Ob2", "/YX"]\n'
                   'game_base_pch = ["/O2", "/Ob2", "/Yuh.h"]\n'
                   + "".join(f'[[unit]]\nunit = "u{i}"\nflags = "game_base"\n' for i in range(3))
                   + '[[unit]]\nunit = "v"\nflags = "game_base_yx"\n'
                   + '[[unit]]\nunit = "w"\nflags = "game_base_pch"\n')
        row = self.sites("profiles")
        self.assertEqual([s.text for s in row.sites], ["v: game_base_yx (/YX)"])

    def test_reviews_keep_sites_and_report_stale_rows(self):
        self.write("src/a.cpp", "void f() {\n  goto done;\n  goto out;\n}\n")
        self.write("config/reviews/debt.tsv",
                   "category\tfile\tdetail\treason\n"
                   "gotos\tsrc/a.cpp\tgoto done;\tretail CFG shares the exit\n"
                   "gotos\tsrc/b.cpp\t*\tnothing\n")
        row = self.sites("gotos")
        self.assertEqual((row.open, row.total), (1, 2))
        self.assertEqual([r.file for r in debt.stale_reviews(self.root)], ["src/b.cpp"])
        with open(self.root / "config/reviews/debt.tsv", "a") as f:
            f.write("gotos\tsrc/a.cpp\tgoto out;\tleft to the matching lane: f is at 99%\n")
        row = self.sites("gotos")
        self.assertEqual((row.open, row.total), (1, 2))
        self.assertEqual(len(row.deferred), 1)
        self.assertIn("1 left to the matching lanes", row.detail)
        self.write("config/reviews/debt.tsv", "category\tfile\tdetail\treason\n"
                                              "gotos\tsrc/a.cpp\t*\t\n")
        _rows, errors = debt.load_reviews(self.root)
        self.assertEqual(len(errors), 1)

    def test_enum_ledger_and_warnings_rows(self):
        self.write("config/reviews/enum-reuse.tsv",
                   "#pending-ceiling 1\nsource_enum\tmembers\tdecision\n"
                   "a\tx\tpending\nb\ty\tretain\n")
        self.assertEqual(self.sites("enums").open, 1)
        self.assertIsNone(self.sites("warnings").open)
        self.write("config/reviews/compiler-warnings.tsv",
                   "class\tcode\tpath\tline\tmessage\tverdict\n"
                   "uninitialized\t-Wsometimes-uninitialized\tsrc/a.cpp\t3\tm\t\n"
                   "sign\t-Wsign-compare\tsrc/a.cpp\t4\tm\tintended: retail compares unsigned\n")
        row = self.sites("warnings")
        self.assertEqual((row.open, row.total), (1, 2))

    def test_refresh_warnings_keeps_verdicts(self):
        import json
        self.write("src/a.cpp", "void f() {\n  int x;\n  if (a < b) g(x);\n}\n")
        report = self.root / "report"
        report.mkdir()
        diagnostics = [
            {"compiler": "clang", "origin": "project-source", "path": str(self.root / "src/a.cpp"),
             "line": 3, "code": "-Wsign-compare", "message": "comparison of integers"},
            {"compiler": "clang", "origin": "project-source", "path": "src/a.cpp",
             "line": 3, "code": "-Wsometimes-uninitialized", "message": "x may be uninitialized"},
            {"compiler": "clang", "origin": "sdk", "path": "/sdk/w.h",
             "line": 1, "code": "-Wsign-compare", "message": "sdk"},
            {"compiler": "clang", "origin": "project-source", "path": "src/a.cpp",
             "line": 2, "code": "-Wunsafe-buffer-usage", "message": "noise"}]
        (report / "diagnostics.json").write_text(json.dumps(diagnostics))
        jobs = [{"compiler": "clang", "unit": "a", "status": "complete"},
                {"compiler": "clang", "unit": "b", "status": "compile-error"}]
        (report / "jobs.json").write_text(json.dumps(jobs))
        self.assertEqual(debt.refresh_warnings(self.root, [report]), (2, 0))
        path = self.root / debt.WARNINGS
        path.write_text(path.read_text().replace("if (a < b) g(x);\t\n",
                                                 "if (a < b) g(x);\tintended\n", 1))
        row = self.sites("warnings")
        self.assertEqual((row.open, row.total), (1, 2))
        self.assertIn("1 unit(s) read only up to an error", row.detail)
        self.assertEqual(debt.refresh_warnings(self.root, [report]), (2, 1))
        self.assertEqual(debt.partly_read_units(self.root), ["b"])
        jobs[1]["status"] = "complete"
        (report / "jobs.json").write_text(json.dumps(jobs))
        self.assertEqual(debt.refresh_warnings(self.root, [report]), (2, 1))
        self.assertEqual(debt.partly_read_units(self.root), [])


class Readme(unittest.TestCase):
    def rows(self):
        cats = {c.key: c for c in debt.CATEGORIES}
        return [debt.Row(cats["gotos"], 3, 5, ""), debt.Row(cats["enums"], 0, None, ""),
                debt.Row(cats["warnings"], None, None, "")]

    def test_section_lines(self):
        block = debt.readme_section(self.rows())
        self.assertEqual(block[0], debt.README_START)
        self.assertEqual(block[-1], debt.README_END)
        text = "\n".join(block)
        self.assertIn("| [ ] | gotos | 3 / 5 | C2 |", text)
        self.assertIn("| [x] | Equal-valued enums | 0 | — |", text)
        self.assertIn("| [ ] | Compiler warnings | — | D |", text)
        self.assertIn("(docs/reconstruction/goto-audit.md)", text)

    def test_splice_inserts_then_replaces(self):
        text = "# t\n\n<!-- match-score:end -->\n\nScores.\n\n## Branches\n\nx\n"
        once = debt.splice_readme(text, ["A", "B"])
        self.assertIn("## Reconstruction debt\n\nA\nB\n\n## Branches", once)
        twice = debt.splice_readme(once.replace("A\nB", debt.README_START + "\nold\n"
                                                + debt.README_END), [debt.README_START,
                                                                     "new", debt.README_END])
        self.assertEqual(twice.count("## Reconstruction debt"), 1)
        self.assertIn("new", twice)
        self.assertNotIn("old", twice)

    def test_compgen_flag_covers_the_comment_block_and_body(self):
        lines = ["int a;", "", "// FLAGGED FOR CLEANUP (accepted for 100%): x",
                 "VA(0x1, 0x2)", "void f()", "{", "}", "", "void g()", "{",
                 "    // FLAGGED FOR CLEANUP (accepted for 100%): y", "}", "void h()", "{", "}"]
        self.assertTrue(debt._function_flagged(lines, 5, 7))
        self.assertTrue(debt._function_flagged(lines, 9, 12))
        self.assertFalse(debt._function_flagged(lines, 13, 15))

    def test_every_category_links_a_record(self):
        keys = [c.key for c in debt.CATEGORIES]
        self.assertEqual(len(keys), len(set(keys)))
        for cat in debt.CATEGORIES:
            self.assertTrue(cat.record.startswith("docs/"), cat.key)


if __name__ == "__main__":
    unittest.main()

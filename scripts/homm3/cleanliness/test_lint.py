"""Readability warnings describe authored expressions, including unmatched numbers."""
import contextlib
import io
import json
import os
from pathlib import Path
import subprocess
import tempfile
import unittest
from unittest.mock import patch

from homm3.cleanliness.lint import Limits, main, scan


def warnings(source, **options):
    return scan(source, "src/test.cpp", Limits(**options))[0]


class ConditionTests(unittest.TestCase):
    def test_exact_limits_and_positions(self):
        source = "if (a && b) {}\n  while (a /* || */ &&\n b || c) {}\n"
        rows, checked, skipped = scan(source, "test.cpp", Limits(tokens=3, terms=2))
        self.assertEqual((checked, skipped), (2, 0))
        self.assertEqual(len(rows), 1)
        self.assertEqual((rows[0].line, rows[0].column, rows[0].rule), (2, 3, "long-condition"))
        self.assertIn("5 tokens and 3 logical terms", rows[0].message)
        self.assertIn("limits 3 and 2", rows[0].message)

    def test_independent_limits_and_for_middle_expression(self):
        self.assertEqual(len(warnings("if (a && b && c) {}", terms=2)), 1)
        self.assertEqual(len(warnings("if (v[i].valid()) {}", tokens=5)), 1)
        loop = "for (int i = first(a, b); i < n; advance(i, j)) {} for (;;) {}"
        self.assertFalse(warnings(loop, tokens=3))
        self.assertEqual(len(warnings(loop, tokens=2)), 1)

    def test_literals_and_directives(self):
        source = ('#define CHECK(a) \\\n if ((a) && x && y) z()\n'
                  '// if (a && b && c)\nif (f("a && b || c", \')\')) {}')
        self.assertFalse(warnings(source, terms=1))
        self.assertEqual(len(warnings(source, tokens=5)), 1)

    def test_alternate_prefixes_cannot_eat_the_next_function(self):
        source = ("#if HOTFIX\nif (x >= width\n#else\nif (x > width\n#endif\n"
                  "    || y >= height) stop();\nif (a || b) run();")
        rows, checked, skipped = scan(source, "a.cpp", Limits(terms=1))
        self.assertEqual((checked, skipped), (1, 2))
        self.assertEqual([row.line for row in rows], [7])

    def test_only_braced_control_flow_contributes_to_depth(self):
        source = """void f() {
    int a[] = {1, 2};
    if (one) {
        { action(); }
        for (;;) {
            if (two) { while (three) { action(); } }
        }
    } else if (other) { do { action(); } while (ok); }
}"""
        rows = warnings(source, depth=2)
        self.assertEqual([(r.rule, r.line) for r in rows], [("deep-nesting", 6)])

    def test_nested_choice_in_either_arm_and_sibling_arguments(self):
        self.assertFalse(warnings('call(a ? b : c, d ? e : f); if (a ? b : c) x = f ? g : h;'))
        for source in ("x ? y ? a : b : c", "x ? y : (a ? b : c)",
                       "x ? f(a, b ? c : d) : e", "a ? b : c ? d : e ? f : g"):
            with self.subTest(source):
                self.assertEqual([r.rule for r in warnings(source)], ["nested-ternary"])


class ClampTests(unittest.TestCase):
    def test_count_and_duration_need_no_existing_candidate(self):
        source = """if (times_castable >= 14)
    times_castable = 13;
if (totalDuration > 7) {
    totalDuration = 7;
}"""
        rows = warnings(source)
        self.assertEqual([r.rule for r in rows], ["literal-clamp", "literal-clamp"])
        self.assertIn("times_castable >= 14 sets times_castable to 13", rows[0].message)

    def test_reversed_negative_indexed_and_floating(self):
        for source in ("if (8 < a[i]) a[i] = 8U;", "if (-4 >= obj.x) obj.x = -3;",
                       "if (n < -5) n = -5;", "if (p->x > 0.9f) p->x = .90;",
                       "if (n >= 0x10) n = 15;"):
            with self.subTest(source):
                self.assertEqual([r.rule for r in warnings(source)], ["literal-clamp"])

    def test_different_lvalue_consequent_or_named_rule(self):
        for source in ("if (a[i] > 4) a[j] = 4;", "if (x > 5) x = 4;",
                       "if (x > 5) x = 5 * n;", "if (x > 6) { work(); x = 6; }",
                       "if (a > 1) a = 1;", "if (n > slots) n = slots;",
                       "if (x < 0) x = 0;", "if (x > 7) return 7;"):
            with self.subTest(source):
                self.assertFalse(warnings(source))


class CommandTests(unittest.TestCase):
    def setUp(self):
        env = patch.dict(os.environ)
        env.start()
        self.addCleanup(env.stop)
        os.environ.pop("HOMM3_IMAGE", None)

    def test_image_selection_follows_includes_across_directories(self):
        with tempfile.TemporaryDirectory() as work:
            root = Path(work)
            for name in ("config", "include", "src/Editor"):
                (root / name).mkdir(parents=True)
            (root / "config/units.toml").write_text(
                '[[unit]]\nsource = "src/Editor/rmg.cpp"\n')
            (root / "config/units.h3maped.toml").write_text(
                '[[unit]]\nsource = "src/Editor/window.cpp"\n')
            (root / "include/shared.h").write_text("if (x > 8) x = 8;")
            for name in ("rmg", "window"):
                (root / f"src/Editor/{name}.cpp").write_text('#include "shared.h"\n')
            with patch("homm3.core.common.HOMM3_DIR", root):
                for image, count in (("", 3), ("game", 2), ("h3maped", 2)):
                    os.environ["HOMM3_IMAGE"] = image
                    output = io.StringIO()
                    with contextlib.redirect_stdout(output):
                        self.assertEqual(main(["--json"]), 0)
                    result = json.loads(output.getvalue())
                    self.assertEqual(result["files"], count)
                    self.assertEqual(result["warnings"][0]["path"], "include/shared.h")
                os.environ["HOMM3_IMAGE"] = "game"
                with contextlib.redirect_stderr(io.StringIO()), self.assertRaises(SystemExit) as exc:
                    main(["src/Editor/window.cpp"])
                self.assertEqual(exc.exception.code, 2)

    def test_changed_lines_include_the_whole_test_and_clamp_assignment(self):
        with tempfile.TemporaryDirectory() as work:
            root = Path(work)
            (root / "src").mkdir()

            def git(*args):
                subprocess.run(["git", *args], cwd=root, check=True, capture_output=True)

            git("init", "--quiet")
            source = root / "src/a [1].cpp"
            source.write_text("if (a &&\n    b) {}\nif (y > 5) y = 5;\nif (n >= 8)\n    n = 6;\n")
            git("add", "src")
            git("-c", "user.name=Test", "-c", "user.email=test@example.com",
                "-c", "commit.gpgsign=false", "commit", "-m", "baseline")
            args = ["--changed-lines", "HEAD", "--max-terms", "1", "--check", "--json"]
            with patch("homm3.core.common.HOMM3_DIR", root):
                with contextlib.redirect_stdout(io.StringIO()):
                    self.assertEqual(main(args), 0)
                source.write_text(source.read_text().replace("b)", "b && c)"))
                git("add", "src")
                source.write_text(source.read_text().replace("n = 6", "n = 7"))
                (root / "src/new.cpp").write_text("if (p > 3) p = 3;")
                output = io.StringIO()
                with contextlib.redirect_stdout(output):
                    self.assertEqual(main(args), 1)
                data = json.loads(output.getvalue())
                self.assertEqual((data["files"], data["conditions"]), (2, 4))
                self.assertEqual([(w["rule"], w["line"], w["end_line"]) for w in data["warnings"]],
                                 [("long-condition", 1, 2), ("literal-clamp", 4, 5),
                                  ("literal-clamp", 1, 1)])
                self.assertIn("b && c", data["warnings"][0]["source"])
                with contextlib.redirect_stderr(io.StringIO()), self.assertRaises(SystemExit) as exc:
                    main(["--changed-lines", "no-such-revision"])
                self.assertEqual(exc.exception.code, 2)

    def test_filter_check_and_json_counts_before_limit(self):
        with tempfile.TemporaryDirectory() as work:
            root = Path(work)
            (root / "src").mkdir()
            (root / "src/a.cpp").write_text("if (x > 5) x = 5; if (y > 5) y = 5;")
            (root / "src/b.cpp").write_text("if (a || b) {}")
            with patch("homm3.core.common.HOMM3_DIR", root):
                output = io.StringIO()
                with contextlib.redirect_stdout(output):
                    result = main(["src", "src/a.cpp", "--json", "--only", "literal-clamp",
                                   "--max-terms", "1", "--check", "--limit", "1"])
                self.assertEqual(result, 1)
                data = json.loads(output.getvalue())
                self.assertEqual((data["files"], data["conditions"]), (2, 3))
                self.assertEqual(data["counts"], {"literal-clamp": 2})
                self.assertEqual(len(data["warnings"]), 1)
                with contextlib.redirect_stdout(io.StringIO()):
                    self.assertEqual(main(["src/a.cpp"]), 0)
                    self.assertEqual(main(["src/b.cpp", "--check"]), 0)
                with contextlib.redirect_stderr(io.StringIO()), self.assertRaises(SystemExit) as exc:
                    main(["src/missing.cpp"])
                self.assertEqual(exc.exception.code, 2)


if __name__ == "__main__":
    unittest.main()

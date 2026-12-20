"""The reproducible build's line numbers (homm3.clean.lines)."""
import contextlib
import importlib.util
import io
import os
import shutil
import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

from homm3.clean import lines

DRIVER = Path(__file__).resolve().parent / "project/cmake/vc6-wine.py"


def driver():
    spec = importlib.util.spec_from_file_location("vc6_wine", DRIVER)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def matching_and_cleaned(annotations: int, body: int = 40):
    """A matching file whose `annotations` claim lines push its functions
    down, and the same file without them."""
    functions = [f"int f{i}()\n{{\n    return {i};\n}}\n" for i in range(body)]
    matching = "#include \"va.h\"\n" + "".join(
        ("VA(0x1, 0x2)\n" if i < annotations else "") + text
        for i, text in enumerate(functions))
    cleaned = "#include \"va.h\"\n" + "".join(functions)
    return matching, cleaned


def sides(text: str) -> dict[int, bool]:
    """{line: below 128} of every `return` line, after the file's #line."""
    split = text.split("\n")
    numbers = lines.numbering(split)
    return {i: numbers[i] < lines.LIMIT for i, t in enumerate(split) if "return" in t}


class Rows(unittest.TestCase):
    def test_one_row_where_the_side_flips(self):
        matching, cleaned = matching_and_cleaned(annotations=20)
        placed = lines.rows(matching, cleaned, "a.cpp")
        self.assertEqual(len(placed), 1)
        line, want = placed[0]
        self.assertLess(line, lines.LIMIT)
        self.assertGreaterEqual(want, lines.LIMIT)
        renumbered = lines.apply(cleaned.encode(), placed).decode()
        self.assertEqual(list(sides(matching).values()), list(sides(renumbered).values()))
        self.assertNotIn("#line", renumbered)
        self.assertEqual(renumbered.splitlines()[want - 1], cleaned.splitlines()[line - 1])

    def test_restore_only_the_missing_lines_beside_an_existing_directive(self):
        data = b"a\nb\nc\n# line 10\nd\ne"
        # Rows use positions in the untouched file, even after an earlier gap.
        self.assertEqual(lines.apply(data, [(6, 14), (3, 5), (2, 4)]),
                         b"a\n\n\nb\nc\n# line 10\nd\n\n\n\ne")

    def test_a_large_line_directive_does_not_expand_into_a_large_file(self):
        self.assertEqual(lines.apply(b"a\nb", [(2, 1000000)]), b"a\n#line 1000000\nb")

    def test_no_row_when_every_side_agrees(self):
        matching, cleaned = matching_and_cleaned(annotations=0)
        self.assertEqual(lines.rows(matching, cleaned), [])

    def test_lines_after_the_files_own_line_directive(self):
        # Both trees carry `#line 300` (an original __LINE__); what follows it
        # is numbered alike however many lines stand ahead of it.
        matching, cleaned = matching_and_cleaned(annotations=0, body=5)
        matching = "// a\n" * 200 + "#line 300\n" + matching
        cleaned = "#line 300\n" + cleaned
        self.assertEqual(lines.rows(matching, cleaned), [])

    def test_the_directive_stands_ahead_of_its_line(self):
        renumbered = lines.apply(b"a\nb\nc\n", [(3, 1)])
        self.assertEqual(renumbered, b"a\nb\n#line 1\nc\n")

    def test_no_directive_inside_a_macros_arguments(self):
        matching, cleaned = matching_and_cleaned(annotations=20)
        split = cleaned.split("\n")
        line, _want = lines.rows(matching, cleaned)[0]
        split[line - 2] += " ASSERT(1,"
        split[line - 1] += " 2);"
        with self.assertRaises(lines.LinesError):
            lines.rows(matching, "\n".join(split))


class Table(unittest.TestCase):
    def test_round_trip_and_digest(self):
        matching, cleaned = matching_and_cleaned(annotations=20)
        placed = lines.rows(matching, cleaned)
        with tempfile.TemporaryDirectory() as scratch:
            tree = Path(scratch)
            (tree / "src").mkdir()
            (tree / "src/a.cpp").write_text(cleaned)
            digest = lines.digest((tree / "src/a.cpp").read_bytes())
            (tree / "table.tsv").write_text(lines.table({"src/a.cpp": placed},
                                                        {"src/a.cpp": digest}))
            table = lines.read_table(tree / "table.tsv")
            self.assertEqual(table, {"src/a.cpp": (digest, placed)})
            self.assertEqual(lines.apply_tree(tree, table), 1)
            # The file now differs from the one the rows were computed for.
            with self.assertRaises(lines.LinesError):
                lines.apply_tree(tree, table)

    def test_driver_rebuilds_the_mirror_and_leaves_local_edits_alone(self):
        matching, cleaned = matching_and_cleaned(annotations=30)
        data = cleaned.encode()
        rows = lines.rows(matching, cleaned)
        with tempfile.TemporaryDirectory() as scratch:
            root = Path(scratch)
            (root / "src").mkdir()
            (root / "cmake").mkdir()
            src = root / "src/a.cpp"
            src.write_bytes(data)
            (root / lines.TABLE).write_text(lines.table({"src/a.cpp": rows},
                                                       {"src/a.cpp": lines.digest(data)}))
            for name in ("vc6-wine.py", "vc6_lines.py"):
                shutil.copy(DRIVER.parent / name, root / "cmake" / name)
            with patch.dict(os.environ, WINEPREFIX=str(root / "wine/prefix")), \
                    patch.object(sys, "path", [str(root / "cmake"), *sys.path]), \
                    patch.dict(sys.modules):
                build = driver().renumbered_tree
                mirror, used = build(root)
                self.assertEqual(used, {"src/a.cpp"})
                staged = mirror / "src/a.cpp"
                self.assertEqual(staged.read_bytes(), lines.apply(data, rows))
                self.assertEqual(src.read_bytes(), data)
                staged.write_bytes(b"stale mirror")
                with (root / "cmake/vc6_lines.py").open("a") as out:
                    out.write("\n")
                build(root)
                self.assertEqual(staged.read_bytes(), lines.apply(data, rows))
                src.write_bytes(data + b"// local edit\n")
                with contextlib.redirect_stderr(io.StringIO()) as errors:
                    self.assertEqual(build(root)[1], set())
                self.assertIn("src/a.cpp changed", errors.getvalue())
                self.assertFalse(staged.exists())


if __name__ == "__main__":
    unittest.main()

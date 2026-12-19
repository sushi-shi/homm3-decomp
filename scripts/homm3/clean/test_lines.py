"""The reproducible build's line numbers (homm3.clean.lines)."""
import importlib.util
import tempfile
import unittest
from pathlib import Path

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
        self.assertEqual(renumbered.count("#line"), 1)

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

    def test_driver_renumbers_as_the_generator(self):
        matching, cleaned = matching_and_cleaned(annotations=30)
        placed = lines.rows(matching, cleaned)
        data = ("#line 5\n" + cleaned).encode()
        shifted = [(line + 1, want) for line, want in placed]
        self.assertEqual(driver().renumber(data, shifted), lines.apply(data, shifted))
        self.assertEqual(driver().renumber(b"a\nb\nc", [(3, 1)]), lines.apply(b"a\nb\nc", [(3, 1)]))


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
            self.assertEqual(driver().read_line_table(tree / "table.tsv"), table)
            self.assertEqual(lines.apply_tree(tree, table), 1)
            # The file now differs from the one the rows were computed for.
            with self.assertRaises(lines.LinesError):
                lines.apply_tree(tree, table)


if __name__ == "__main__":
    unittest.main()

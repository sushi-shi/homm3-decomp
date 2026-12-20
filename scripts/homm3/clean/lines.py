"""homm3.clean.lines - the line numbers the reproducible build compiles with.

Visual C++ 6.0's front end writes a line record for each statement into its
intermediate code, the line in one byte below 128 and in three from 128 on.
Where a unit has a precompiled header (`/YX`, `/Yu`), the back end takes the
precompiled bodies and the unit's own functions in the order of their
offsets in two such streams, so the order of an object's functions follows
how many statements of each file stand below line 128. The cleaner deletes
annotation lines and evidence comments, so a generated file can have more
code below line 128 than the matching tree's copy: the same tokens then
compile to an object with another section order (docs/vc6/line-records.md).

`rows` compares a matching file with its cleaned text and returns the
places where the cleaned file has to be renumbered to give every code line
the same side of line 128 as in the matching file: one row where that side
flips, each `(cleaned line, number)`, meaning "`#line <number>` before this
line". The generated tree carries the rows in `cmake/line-numbers.tsv`;
only the reproducible build applies them (`apply`, again in
cmake/vc6-wine.py), to staged copies of the files it compiles, and `homm3
clean --verify` applies them to the copy of the generated tree it compiles.
"""
from __future__ import annotations

import bisect
import difflib
import hashlib
import re
from pathlib import Path

from homm3.core.cpp_tokens import tokens

#: The first line number the front end writes in three bytes.
LIMIT = 128
#: The table's path in the generated tree, and its header.
TABLE = "cmake/line-numbers.tsv"
TABLE_HEADER = "# file\tsha256/16 of the file\tline\tline in the matching tree\n"
SUFFIXES = (".h", ".cpp", ".c")


class LinesError(ValueError):
    pass


def _code(text: str) -> list[tuple[str, int, bool, int]]:
    """(token, line, in a directive, open macro-like parentheses) of every
    token that is not a comment or white space. A parenthesis that follows
    an upper-case name (`ASSERT(`, `RGB(`) is taken for a macro's."""
    starts = [0] + [match.end() for match in re.finditer("\n", text)]
    found = []
    line_start, directive = True, False
    stack: list[bool] = []                  # per open parenthesis: a macro's?
    previous = ""
    for token in tokens(text):
        if token.kind == "space":
            if "\n" in token.text:
                if not (directive and text[token.start - 1:token.start] == "\\"):
                    directive = False
                line_start = True
            continue
        if token.kind == "comment":
            continue
        if line_start and token.text == "#":
            directive = True
        line_start = False
        if not directive:
            if token.text == "(":
                stack.append(bool(re.fullmatch(r"[A-Z][A-Z0-9_]*", previous)))
            elif token.text == ")" and stack:
                stack.pop()
            previous = token.text
        found.append((token.text, bisect.bisect_right(starts, token.start), directive,
                      sum(stack)))
    return found


def _by_line(code: list) -> tuple[list[int], list[str]]:
    """The lines holding code and each one's tokens joined, for a first
    alignment line by line."""
    lines: list[int] = []
    texts: list[str] = []
    for text, line, _directive, _depth in code:
        if not lines or lines[-1] != line:
            lines.append(line)
            texts.append(text)
        else:
            texts[-1] += "\x00" + text
    return lines, texts


def origins(matching: str, cleaned: str) -> dict[int, int]:
    """{cleaned line: matching line} for every cleaned line holding code
    outside a directive: the line of its first token aligned with a matching
    token, or of the last aligned token ahead of it."""
    left, right = _code(matching), _code(cleaned)
    left_lines, left_texts = _by_line(left)
    right_lines, right_texts = _by_line(right)
    # Align whole lines first (a file is thousands of tokens), then the
    # tokens of each run of lines that differ.
    left_first = {line: i for i, (_t, line, _d, _p) in reversed(list(enumerate(left)))}
    right_first = {line: i for i, (_t, line, _d, _p) in reversed(list(enumerate(right)))}

    def token_span(code, first, lines, start, end):
        if start >= end:
            return len(code), len(code)
        begin = first[lines[start]]
        stop = first[lines[end]] if end < len(lines) else len(code)
        return begin, stop

    aligned: dict[int, int] = {}            # right token index -> left token index
    outer = difflib.SequenceMatcher(a=left_texts, b=right_texts, autojunk=False)
    for tag, i1, i2, j1, j2 in outer.get_opcodes():
        a1, a2 = token_span(left, left_first, left_lines, i1, i2)
        b1, b2 = token_span(right, right_first, right_lines, j1, j2)
        if tag == "equal":
            for k in range(b2 - b1):
                aligned[b1 + k] = a1 + k
        elif tag == "replace":
            inner = difflib.SequenceMatcher(a=[t[0] for t in left[a1:a2]],
                                            b=[t[0] for t in right[b1:b2]], autojunk=False)
            for i, j, n in inner.get_matching_blocks():
                for k in range(n):
                    aligned[b1 + j + k] = a1 + i + k
    result: dict[int, int] = {}
    last = 1
    for index, (_text, line, directive, _depth) in enumerate(right):
        if index in aligned:
            last = left[aligned[index]][1]
        if not directive and line not in result:
            result[line] = left[aligned[index]][1] if index in aligned else last
    return result


def numbering(text_lines: list) -> list[int]:
    """The number the compiler gives each line (index 0 is line 1) under
    the file's own `#line` directives: a directive numbers the line after
    it. `text_lines` are str or bytes."""
    numbers, current = [], 1
    for text in text_lines:
        numbers.append(current)
        match = (_LINE_BYTES if isinstance(text, bytes) else _LINE).match(text)
        current = int(match.group(1)) if match else current + 1
    return numbers


_LINE = re.compile(r"^\s*#\s*line\s+(\d+)\s*$")
_LINE_BYTES = re.compile(rb"^\s*#\s*line\s+(\d+)\s*$")


def rows(matching: str, cleaned: str, relative: str = "") -> list[tuple[int, int]]:
    """Where `cleaned` has to be renumbered: each `(line, number)` makes
    that line of `cleaned` the number its matching line has. A row stands at
    the first code line whose side of LIMIT differs from its matching line's,
    and again wherever that happens after the rows placed so far. Numbers
    are the compiler's, after the files' own `#line` directives (wingraph's
    and remote's original `__LINE__` values), which both trees carry."""
    lines = origins(matching, cleaned)
    left_lines, right_lines = matching.split("\n"), cleaned.split("\n")
    left, right = numbering(left_lines), numbering(right_lines)
    directives = [number for number, text in enumerate(right_lines, 1) if _LINE.match(text)]
    code = _code(cleaned)
    continued = {number + 1 for number, text in enumerate(right_lines, 1) if text.endswith("\\")}
    placed: list[tuple[int, int]] = []
    offset, passed = 0, 0
    for line in sorted(lines):
        while passed < len(directives) and directives[passed] < line:
            offset, passed = 0, passed + 1          # a directive renumbers from here
        have, want = right[line - 1] + offset, left[lines[line] - 1]
        if (have < LIMIT) == (want < LIMIT):
            continue
        # The `#line` cannot follow a continued line nor stand between a
        # macro's arguments (between a function's arguments or parameters
        # it is ordinary), and one in a conditional arm the compiler skips
        # would not count.
        if line in continued or _inside_macro(code, line) \
                or _conditional_depth(right_lines, line) > _guard_depth(right_lines):
            raise LinesError(f"{relative}:{line}: the line-{LIMIT} boundary falls after a "
                             "continued line, inside a macro's arguments or inside a "
                             "conditional; a #line cannot go there")
        placed.append((line, want))
        offset += want - have
    return placed


def _inside_macro(code: list, line: int) -> bool:
    """Whether the code before `line` leaves a macro's parenthesis open."""
    depth = 0
    for _text, at, directive, macros in code:
        if at >= line:
            break
        if not directive:
            depth = macros
    return depth > 0


_IF = re.compile(r"^\s*#\s*(if|ifdef|ifndef|endif)\b")


def _conditional_depth(text_lines: list[str], line: int) -> int:
    depth = 0
    for text in text_lines[:line - 1]:
        match = _IF.match(text)
        if match:
            depth += -1 if match.group(1) == "endif" else 1
    return depth


def _guard_depth(text_lines: list[str]) -> int:
    """1 when the file is wrapped in an include guard, else 0."""
    directives = [text for text in text_lines if _IF.match(text)]
    first = next((t for t in text_lines if t.strip() and not t.lstrip().startswith("//")), "")
    return int(bool(directives) and re.match(r"^\s*#\s*(ifndef|if\s+!\s*defined)\b", first)
               is not None and _IF.match(directives[-1]).group(1) == "endif")


def apply(data: bytes, placed: list[tuple[int, int]]) -> bytes:
    """The file's bytes with `#line <number>` ahead of each placed line.
    cmake/vc6-wine.py carries the same function."""
    lines = data.split(b"\n")
    for line, want in sorted(placed, reverse=True):
        lines.insert(line - 1, b"#line %d" % want)
    return b"\n".join(lines)


def digest(data: bytes) -> str:
    """The generated file a row was computed for: a file changed since then
    compiles as it is."""
    return hashlib.sha256(data).hexdigest()[:16]


def table(placed: dict[str, list[tuple[int, int]]], digests: dict[str, str]) -> str:
    """Every file's rows, sorted, as the generated tree carries them."""
    out = [TABLE_HEADER]
    for relative in sorted(placed):
        for line, want in placed[relative]:
            out.append(f"{relative}\t{digests[relative]}\t{line}\t{want}\n")
    return "".join(out)


def read_table(path: Path) -> dict[str, tuple[str, list[tuple[int, int]]]]:
    """{file: (digest, rows)} of a generated tree's table."""
    files: dict[str, tuple[str, list[tuple[int, int]]]] = {}
    for raw in path.read_text().splitlines():
        if not raw or raw.startswith("#"):
            continue
        relative, sha, line, want = raw.split("\t")
        files.setdefault(relative, (sha, []))[1].append((int(line), int(want)))
    return files


def apply_tree(tree: Path, files: dict[str, tuple[str, list[tuple[int, int]]]]) -> int:
    """Insert every table row into the files of `tree` (a staged copy of a
    generated tree); the number of files changed. A file that is not the one
    its rows were computed for is an error here."""
    for relative, (sha, placed) in files.items():
        path = tree / relative
        data = path.read_bytes()
        if digest(data) != sha:
            raise LinesError(f"{relative}: not the generated file its line rows were computed for")
        path.write_bytes(apply(data, placed))
    return len(files)

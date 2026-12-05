"""homm3.clean.fallthrough - mark the break-less `case`s of the clean tree.

A non-empty `case` (or `default`) whose statements can complete normally
falls into the next label. The clean tree marks every such label with a
`// fall through` line unless a fall-through comment is already there.

The analysis is the "can complete normally" rule over statements, done on
the project lexer's tokens: `break`, `continue`, `return`, `goto` and
`throw` end a path; `if` completes when either branch does (or has no
`else`); loops, nested switches and expression statements complete. A
construct it cannot judge (an infinite loop, `try`, inline assembly, a
preprocessor directive inside the switch, a label sharing a line with the
code before it) leaves that switch unmarked rather than guessing.
"""
from __future__ import annotations

import re

from homm3.core.cpp_tokens import tokens

MARKER = "// fall through"
_FALL_THROUGH = re.compile(r"^\s*(?://|/\*)\s*(?:intentional(?:ly)?\s+|deliberate(?:ly)?\s+)?"
                           r"(?:fall(?:s|ing)?[- ]?thr(?:ough|u)|no break|FALLTHROUGH)\b", re.I)
# An arm's own comment that already says it falls through.
_MENTIONS = re.compile(r"\bfall(?:s|ing)?[- ]?thr(?:ough|u)\b", re.I)
_JUMPS = frozenset(("break", "continue", "return", "goto", "throw"))
_UNKNOWN = frozenset(("try", "__asm", "_asm", "asm", "__try", "__except", "__finally"))


def _then(reachable: bool | None, completes: bool | None) -> bool | None:
    """Whether the point after a statement is reachable (three-valued)."""
    if reachable is False or completes is False:
        return False
    if reachable is None or completes is None:
        return None
    return True


class _Unknown(Exception):
    """A construct the analysis does not judge."""


class _Parser:
    def __init__(self, items):
        self.items = items          # code tokens: (text, start, end)
        self.labels: list[tuple[int, int]] = []   # (label, last statement before it)
        self.breaks: list[bool] = []    # per enclosing loop/switch: a break leaves it

    def text(self, i: int) -> str:
        return self.items[i][0] if i < len(self.items) else ""

    def skip_parens(self, i: int) -> int:
        """Index just past the balanced group opening at i."""
        if self.text(i) not in ("(", "[", "{"):
            raise _Unknown("expected a group")
        depth = 0
        while i < len(self.items):
            t = self.text(i)
            if t in ("(", "[", "{"):
                depth += 1
            elif t in (")", "]", "}"):
                depth -= 1
                if depth == 0:
                    return i + 1
            i += 1
        raise _Unknown("unbalanced")

    def is_label(self, i: int) -> int | None:
        """The index past a `case x:`/`default:`/`name:` label at i, if any."""
        t = self.text(i)
        if t == "default" and self.text(i + 1) == ":":
            return i + 2
        if t == "case":
            j, depth = i + 1, 0
            while j < len(self.items):
                u = self.text(j)
                if u in ("(", "["):
                    depth += 1
                elif u in (")", "]"):
                    depth -= 1
                elif u == ":" and depth == 0:
                    return j + 1
                elif u in (";", "{", "}"):
                    raise _Unknown("malformed case")
                j += 1
            raise _Unknown("unterminated case")
        if re.fullmatch(r"[A-Za-z_]\w*", t) and self.text(i + 1) == ":" and t not in (
                "public", "private", "protected"):
            return i + 2
        return None

    def statement(self, i: int) -> tuple[int, bool | None]:
        """(index past the statement at i, whether it can complete normally:
        None when it cannot be judged)."""
        t = self.text(i)
        if t in _UNKNOWN:
            return self.skip_unknown(i), None
        if t == "{":
            return self.block(i)
        if t == ";":
            return i + 1, True
        label = self.is_label(i)
        if label is not None:
            return self.statement(label)
        if t in _JUMPS:
            if t == "break" and self.breaks:
                self.breaks[-1] = True
            return self.to_semicolon(i), False
        if t == "if":
            j = self.skip_parens(i + 1)
            j, first = self.statement(j)
            if self.text(j) == "else":
                j, second = self.statement(j + 1)
                if first or second:
                    return j, True
                return j, None if first is None or second is None else False
            return j, True
        if t in ("while", "for"):
            close = self.skip_parens(i + 1)
            condition = [self.text(k) for k in range(i + 2, close - 1)]
            self.breaks.append(False)
            j, _ = self.statement(close)
            self.breaks.pop()
            return j, None if self.infinite(t, condition) else True
        if t == "do":
            self.breaks.append(False)
            j, _ = self.statement(i + 1)
            self.breaks.pop()
            if self.text(j) != "while":
                raise _Unknown("do without while")
            close = self.skip_parens(j + 1)
            condition = [self.text(k) for k in range(j + 2, close - 1)]
            return self.to_semicolon(close), None if self.infinite("while", condition) else True
        if t == "switch":
            j = self.skip_parens(i + 1)
            if self.text(j) != "{":
                raise _Unknown("switch without a block")
            self.breaks.append(False)
            end, has_default, reachable = self.switch_body(j)
            broken = self.breaks.pop()
            if broken or not has_default or reachable is True:
                return end, True
            return end, None if reachable is None else False
        return self.to_semicolon(i), True

    @staticmethod
    def infinite(keyword: str, condition: list[str]) -> bool:
        if keyword == "for":
            parts = " ".join(condition).split(";")
            return len(parts) == 3 and parts[1].strip() in ("", "1", "true", "TRUE")
        return condition in (["1"], ["true"], ["TRUE"])

    def skip_unknown(self, i: int) -> int:
        """Past an unjudged construct: `try {...} catch (...) {...}` or an
        `__asm` block or line."""
        j = i + 1
        while j < len(self.items):
            if self.text(j) == "{":
                j = self.skip_parens(j)
                if self.text(j) in ("catch", "__except", "__finally"):
                    j += 1
                    if self.text(j) == "(":
                        j = self.skip_parens(j)
                    continue
                return j
            if self.text(j) == ";":
                return j + 1
            j += 1
        raise _Unknown("unterminated construct")

    def to_semicolon(self, i: int) -> int:
        while i < len(self.items):
            t = self.text(i)
            if t in ("(", "[", "{"):
                i = self.skip_parens(i)
                continue
            if t == ";":
                return i + 1
            if t == "}":
                raise _Unknown("statement without a semicolon")
            i += 1
        raise _Unknown("unterminated statement")

    def block(self, i: int) -> tuple[int, bool]:
        """A compound statement: it completes when its end is reachable."""
        j = i + 1
        reachable = True
        while self.text(j) != "}":
            if j >= len(self.items):
                raise _Unknown("unterminated block")
            if self.is_label(j) is not None:
                reachable = True
            j, completes = self.statement(j)
            reachable = _then(reachable, completes)
        return j + 1, reachable

    def switch_body(self, i: int) -> tuple[int, bool, bool | None]:
        """Record each label of the switch body at i that the statements
        before it fall into; return the index past the body, whether it has
        a `default` and whether its end is reachable."""
        j = i + 1
        has_default = False
        last = i
        reachable = False           # nothing runs before the first label
        statements = False          # statements since the last label
        while self.text(j) != "}":
            if j >= len(self.items):
                raise _Unknown("unterminated switch")
            if self.text(j) in ("case", "default"):
                past = self.is_label(j)
                if past is not None:
                    has_default = has_default or self.text(j) == "default"
                    if statements and reachable is True:
                        self.labels.append((j, last))
                    reachable, statements = True, False
                    j = past
                    continue
            last = j
            j, completes = self.statement(j)
            statements = True
            reachable = _then(reachable, completes)
        return j + 1, has_default, reachable


def _directive_ranges(text: str) -> list[tuple[int, int]]:
    ranges, at = [], 0
    for line in text.split("\n"):
        if line.lstrip().startswith("#"):
            ranges.append((at, at + len(line)))
        at += len(line) + 1
    return ranges


def falling_labels(text: str) -> list[tuple[int, int, int]]:
    """(label offset, end of the code before it, start of the arm's last
    statement) for each `case`/`default` label a non-empty arm falls into."""
    every = list(tokens(text))
    directives = _directive_ranges(text)
    items = [(t.text, t.start, t.end) for t in every if t.kind not in ("space", "comment")]
    found: list[int] = []
    for index, (word, start, _end) in enumerate(items):
        if word != "switch":
            continue
        parser = _Parser(items)
        try:
            open_brace = parser.skip_parens(index + 1)
            if parser.text(open_brace) != "{":
                continue
            close = parser.skip_parens(open_brace)
            body = (items[open_brace][1], items[close - 1][2])
            if any(body[0] <= d < body[1] for d, _ in directives):
                continue
            # Only this switch's own labels: nested switches are visited
            # on their own, so keep the labels at this depth.
            parser.breaks.append(False)
            parser.switch_body(open_brace)
        except _Unknown:
            continue
        own = _own_labels(items, open_brace, close)
        found.extend((items[j][1], items[j - 1][2], items[last][1])
                     for j, last in parser.labels if j in own)
    return sorted(set(found))


def _own_labels(items, open_brace: int, close: int) -> set[int]:
    """Indices of the labels at the switch body's own level (not inside a
    nested switch)."""
    own: set[int] = set()
    depth_stack: list[int] = []
    i = open_brace + 1
    nested_until = -1
    while i < close - 1:
        if i < nested_until:
            i += 1
            continue
        word = items[i][0]
        if word == "switch":
            parser = _Parser(items)
            try:
                brace = parser.skip_parens(i + 1)
                nested_until = parser.skip_parens(brace) if items[brace][0] == "{" else -1
            except _Unknown:
                nested_until = -1
        elif word in ("case", "default"):
            own.add(i)
        i += 1
    del depth_stack
    return own


def mark(text: str) -> tuple[str, int]:
    """Insert a `// fall through` line after the last statement of each arm
    that falls into the next label, unless a fall-through comment is already
    between them; returns the text and the number inserted."""
    sites = falling_labels(text)
    out: list[str] = []
    at = 0
    added = 0
    for label, previous_end, statement in sites:
        line_start = text.rfind("\n", 0, label) + 1
        if text[line_start:label].strip():
            continue                     # the label shares its line: leave it
        between = text[previous_end:label]
        if any(t.kind == "comment" and (_FALL_THROUGH.match(t.text) or _MENTIONS.search(t.text))
               for t in tokens(between)):
            continue
        insert = text.find("\n", previous_end) + 1
        if insert <= 0 or insert > line_start:
            continue
        code_line = text[text.rfind("\n", 0, statement) + 1:statement]
        indent = re.match(r"[ \t]*", code_line).group()
        out.append(text[at:insert])
        out.append(f"{indent}{MARKER}\n")
        at = insert
        added += 1
    out.append(text[at:])
    return "".join(out), added

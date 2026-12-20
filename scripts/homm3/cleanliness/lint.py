"""Readability warnings for the reconstructed C and C++ sources.

Run on the source as written, without a build or an index of known names.
A warning is a place to read. Reordering short-circuit conditions, moving
loads or evaluating an argument twice can change both behaviour and codegen.
"""
from __future__ import annotations

import argparse
from collections import Counter
from dataclasses import asdict, dataclass
from decimal import Decimal, InvalidOperation
import json
from pathlib import Path

from homm3.analysis.constants import parse_int, tree_files
from homm3.core.cpp_tokens import Token, tokens

RULES = ("long-condition", "deep-nesting", "nested-ternary", "literal-clamp")


@dataclass(frozen=True)
class Limits:
    tokens: int = 40
    terms: int = 4
    depth: int = 6


@dataclass(frozen=True)
class Warning:
    path: str
    line: int
    column: int
    rule: str
    message: str
    source: str


def _code(source: str):
    """Keep offsets and one boundary per directive, including multiline macros."""
    skip_to = 0
    for tok in tokens(source):
        if tok.start < skip_to or tok.kind in ("space", "comment"):
            continue
        if tok.text == "#":
            end = source.find("\n", tok.end)
            while end >= 0 and source[end - 1] == "\\":
                end = source.find("\n", end + 1)
            skip_to = len(source) if end < 0 else end + 1
        yield tok


def _condition(code: list[Token], start: int):
    """Return the test and the closing paren. Never join two #if arms."""
    if start + 1 >= len(code) or code[start + 1].text != "(":
        return None
    depth = 1
    fields = [start + 2]
    for i in range(start + 2, len(code)):
        word = code[i].text
        if word in ("#", "{", "}"):
            break
        if word == "(":
            depth += 1
        elif word == ")":
            depth -= 1
            if depth == 0:
                if len(fields) == 1:
                    return code[fields[0]:i], i
                if len(fields) == 3 and code[start].text == "for":
                    return code[fields[1]:fields[2] - 1], i
                break
        elif word == ";" and depth == 1:
            fields.append(i + 1)
    return None


def _number(words: list[str]) -> int | Decimal | None:
    sign = 1
    if words and words[0] in ("-", "+"):
        sign = -1 if words[0] == "-" else 1
        words = words[1:]
    if len(words) != 1 or words[0][0] not in "0123456789.":
        return None
    value = parse_int(words[0])
    if value is not None:
        return sign * value
    try:
        fraction = Decimal(words[0].rstrip("fFlL"))
    except InvalidOperation:
        return None
    return fraction.copy_negate() if sign < 0 else fraction


def _clamp(test: list[Token], code: list[Token], body: int) -> str | None:
    """Recognize x > n / x = n and x >= count / x = count - 1, either way round."""
    words = [t.text for t in test]
    reverse = {">": "<", "<": ">", ">=": "<=", "<=": ">="}
    for i, op in enumerate(words):
        if op in reverse:
            break
    else:
        return None
    target, limit = words[:i], words[i + 1:]
    if _number(target) is not None:
        target, limit, op = limit, target, reverse[op]
    bound = _number(limit)
    if bound is None or bound in (-1, 0, 1) or not target:
        return None
    if body < len(code) and code[body].text == "{":
        body += 1
    after = body + len(target)
    if [t.text for t in code[body:after + 1]] != target + ["="]:
        return None
    rhs = [t.text for t in code[after + 1:after + 4]]
    if ";" not in rhs:
        return None
    rhs = rhs[:rhs.index(";")]
    value = _number(rhs)
    if value != bound:
        if not isinstance(bound, int) or not isinstance(value, int):
            return None
        if (op, value - bound) not in ((">=", -1), ("<=", 1)):
            return None
    name = "".join(target)
    return (f"{name} {op} {''.join(limit)} sets {name} to {''.join(rhs)}"
            " (consider a named bound)")


def scan(source: str, path: str, limits: Limits = Limits()):
    code = list(_code(source))
    warnings = []
    tests = skipped = 0

    def warn(token, rule, message):
        line = source.count("\n", 0, token.start) + 1
        column = token.start - source.rfind("\n", 0, token.start)
        end = source.find("\n", token.start)
        excerpt = source[token.start:end if end >= 0 else None].strip()
        warnings.append(Warning(path, line, column, rule, message, excerpt))

    # Only count blocks introduced by control flow. Function bodies, local
    # scopes and initializer lists do not add a level.
    blocks = []
    bodies = {}
    depth = 0
    # A comma ends this argument's conditional but leaves an enclosing
    # conditional active, e.g. a ? f(b, c ? d : e) : g.
    questions = [None]
    reported = set()
    for i, tok in enumerate(code):
        word = tok.text
        if word in ("if", "while", "for", "switch"):
            result = _condition(code, i)
            if result is None:
                skipped += 1
                continue
            test, end = result
            bodies[end + 1] = tok
            if not test:
                continue
            tests += 1
            terms = 1 + sum(t.text in ("&&", "||", "and", "or") for t in test)
            if len(test) > limits.tokens or terms > limits.terms:
                warn(tok, "long-condition",
                     f"{word} has {len(test)} tokens and {terms} logical terms"
                     f" (limits {limits.tokens} and {limits.terms})")
            if word == "if":
                message = _clamp(test, code, end + 1)
                if message:
                    warn(tok, "literal-clamp", message)
        elif word in ("else", "do"):
            bodies[i + 1] = tok
        elif word == "{":
            blocks.append(i in bodies)
            if blocks[-1]:
                depth += 1
                if depth == limits.depth + 1:
                    warn(bodies[i], "deep-nesting",
                         f"{depth} braced control levels (limit {limits.depth})")
        elif word == "}" and blocks:
            depth -= blocks.pop()

        if word in ("(", "["):
            questions.append(None)
        elif word in (")", "]") and len(questions) > 1:
            questions.pop()
        elif word in (";", "{", "}", "#"):
            questions = [None]
        elif word == ",":
            questions[-1] = None
        elif word == "?":
            outer = next((q for q in questions if q), None)
            if outer is None:
                questions[-1] = tok
            elif outer not in reported:
                warn(outer, "nested-ternary", "conditional expression contains another ?:")
                reported.add(outer)
    return warnings, tests, skipped


def _positive(text):
    value = int(text)
    if value < 1:
        raise argparse.ArgumentTypeError("expected a positive integer")
    return value


def main(argv=None):
    from homm3.core import common

    parser = argparse.ArgumentParser(prog="homm3 lint", description=__doc__,
                                     formatter_class=argparse.ArgumentDefaultsHelpFormatter)
    parser.add_argument("paths", nargs="*", help="source files or directories relative to the checkout")
    parser.add_argument("--only", action="append", choices=RULES, help="restrict warnings (repeatable)")
    parser.add_argument("--max-tokens", type=_positive, default=Limits.tokens, help="tokens per test")
    parser.add_argument("--max-terms", type=_positive, default=Limits.terms, help="logical terms per test")
    parser.add_argument("--max-depth", type=_positive, default=Limits.depth, help="braced control levels")
    parser.add_argument("--limit", type=_positive, help="display at most this many warnings")
    parser.add_argument("--check", action="store_true", help="exit 1 when the selected rules warn")
    parser.add_argument("--json", action="store_true", help="emit counts and diagnostics as JSON")
    args = parser.parse_args(argv)
    limits = Limits(args.max_tokens, args.max_terms, args.max_depth)
    root = common.HOMM3_DIR
    files = tree_files(root)
    if args.paths:
        selected = set()
        for arg in args.paths:
            path = (root / arg).resolve()
            found = [p for p in files if p == path or path in p.parents]
            if not found:
                parser.error(f"{arg} matches no reconstructed sources")
            selected.update(found)
        files = sorted(selected)

    rows = []
    tests = skipped = 0
    for path in files:
        found, checked, incomplete = scan(path.read_text(encoding="latin-1"),
                                          path.relative_to(root).as_posix(), limits)
        tests += checked
        skipped += incomplete
        rows.extend(row for row in found if not args.only or row.rule in args.only)
    counts = Counter(row.rule for row in rows)
    shown = rows[:args.limit]
    if args.json:
        print(json.dumps({"files": len(files), "conditions": tests, "skipped": skipped,
                          "counts": counts, "limits": asdict(limits),
                          "warnings": [asdict(row) for row in shown]}, indent=2))
    else:
        for row in shown:
            print(f"{row.path}:{row.line}:{row.column}: warning: {row.message} [{row.rule}]")
            print(f"    {row.source[:110]}")
        noun = "file" if len(files) == 1 else "files"
        print(f"{len(files)} {noun}, {tests} conditions, {skipped} skipped,"
              f" {len(shown)} of {len(rows)} warnings shown")
        for rule, count in sorted(counts.items()):
            print(f"  {rule}  {count}")
    return int(args.check and bool(rows))


if __name__ == "__main__":
    raise SystemExit(main())

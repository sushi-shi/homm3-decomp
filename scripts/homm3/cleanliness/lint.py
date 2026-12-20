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
import os
from pathlib import Path
import re
import subprocess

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
    end_line: int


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


def _clamp(test: list[Token], code: list[Token], body: int) -> tuple[str, Token] | None:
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
    message = (f"{name} {op} {''.join(limit)} sets {name} to {''.join(rhs)}"
               " (would a name or short comment clarify the limit?)")
    return message, code[after + 1 + len(rhs)]


def scan(source: str, path: str, limits: Limits = Limits()):
    code = list(_code(source))
    warnings = []
    tests = skipped = 0

    def warn(token, last, rule, message):
        line = source.count("\n", 0, token.start) + 1
        column = token.start - source.rfind("\n", 0, token.start)
        end_line = line + source.count("\n", token.start, last.end)
        end = source.find("\n", last.end)
        excerpt = source[token.start:end if end >= 0 else None]
        warnings.append(Warning(path, line, column, rule, message, excerpt.rstrip(), end_line))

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
                warn(tok, code[end], "long-condition",
                     f"{word} has {len(test)} tokens and {terms} logical terms"
                     f" (limits {limits.tokens} and {limits.terms})")
            if word == "if":
                clamp = _clamp(test, code, end + 1)
                if clamp:
                    message, last = clamp
                    warn(tok, last, "literal-clamp", message)
        elif word in ("else", "do"):
            bodies[i + 1] = tok
        elif word == "{":
            blocks.append(i in bodies)
            if blocks[-1]:
                depth += 1
                if depth == limits.depth + 1:
                    warn(bodies[i], tok, "deep-nesting",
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
                warn(outer, tok, "nested-ternary", "conditional expression contains another ?:")
                reported.add(outer)
    return warnings, tests, skipped


def _positive(text):
    value = int(text)
    if value < 1:
        raise argparse.ArgumentTypeError("expected a positive integer")
    return value


def _git(root, *args):
    return subprocess.run(["git", "--literal-pathspecs", *args], cwd=root,
                          capture_output=True, check=True).stdout


def _changed(root, ref, files):
    """Keep new files in full and limit other files to added or edited lines."""
    commit = _git(root, "rev-parse", "--verify", "--end-of-options", ref + "^{commit}").strip()
    diff = ("diff", "--no-ext-diff", "--no-textconv", "--no-renames", "--no-color",
            "--inter-hunk-context=0")
    tracked = _git(root, *diff, "--name-only", "-z", commit, "--")
    new = _git(root, "ls-files", "--others", "--exclude-standard", "-z")
    edited = {root / os.fsdecode(name) for name in tracked.split(b"\0") if name}
    untracked = {root / os.fsdecode(name) for name in new.split(b"\0") if name}
    changes = {}
    for path in files:
        if path in untracked:
            changes[path] = None
        elif path in edited:
            patch = _git(root, *diff, "--unified=0", commit, "--", path.relative_to(root))
            ranges = []
            for match in re.finditer(rb"^@@ -\d+(?:,\d+)? \+(\d+)(?:,(\d+))? @@", patch, re.M):
                start = int(match[1])
                count = int(match[2] or 1)
                if count:
                    ranges.append((start, start + count - 1))
            if ranges:
                changes[path] = ranges
    return changes


def main(argv=None):
    from homm3.core import common, images

    parser = argparse.ArgumentParser(prog="homm3 lint", description=__doc__,
                                     epilog="Use homm3 --image game lint to follow just the game's sources and headers.",
                                     formatter_class=argparse.ArgumentDefaultsHelpFormatter)
    parser.add_argument("paths", nargs="*", help="source files or directories relative to the checkout")
    parser.add_argument("--only", action="append", choices=RULES, help="restrict warnings (repeatable)")
    parser.add_argument("--max-tokens", type=_positive, default=Limits.tokens, help="tokens per test")
    parser.add_argument("--max-terms", type=_positive, default=Limits.terms, help="logical terms per test")
    parser.add_argument("--max-depth", type=_positive, default=Limits.depth, help="braced control levels")
    parser.add_argument("--limit", type=_positive, help="display at most this many warnings")
    parser.add_argument("--changed-lines", metavar="REF",
                        help="report only warnings touching lines changed since a Git revision")
    parser.add_argument("--check", action="store_true", help="exit 1 when the selected rules warn")
    parser.add_argument("--json", action="store_true", help="emit counts and diagnostics as JSON")
    args = parser.parse_args(argv)
    limits = Limits(args.max_tokens, args.max_terms, args.max_depth)
    root = common.HOMM3_DIR
    files = tree_files(root)
    if image := os.environ.get(images.IMAGE_ENV):
        from homm3.analysis.enum_census import file_images

        owners = file_images(root)
        files = [p for p in files if image in owners.get(p.relative_to(root).as_posix(), ())]
        if not files:
            parser.error(f"no reconstructed sources found for image {image!r}")
    if args.paths:
        selected = set()
        for arg in args.paths:
            path = (root / arg).resolve()
            found = [p for p in files if p == path or path in p.parents]
            if not found:
                parser.error(f"{arg} matches no reconstructed sources")
            selected.update(found)
        files = sorted(selected)

    try:
        changes = (_changed(root, args.changed_lines, files)
                   if args.changed_lines is not None else dict.fromkeys(files))
    except subprocess.CalledProcessError as exc:
        parser.error(exc.stderr.decode(errors="replace").strip() or "could not read Git changes")
    except OSError as exc:
        parser.error(str(exc))

    rows = []
    tests = skipped = 0
    for path, ranges in changes.items():
        found, checked, incomplete = scan(path.read_text(encoding="latin-1"),
                                          path.relative_to(root).as_posix(), limits)
        tests += checked
        skipped += incomplete
        for row in found:
            if args.only and row.rule not in args.only:
                continue
            if ranges is None or any(row.line <= end and start <= row.end_line
                                     for start, end in ranges):
                rows.append(row)
    counts = Counter(row.rule for row in rows)
    shown = rows[:args.limit]
    if args.json:
        print(json.dumps({"files": len(changes), "conditions": tests, "skipped": skipped,
                          "counts": counts, "limits": asdict(limits),
                          "warnings": [asdict(row) for row in shown]}, indent=2))
    else:
        for row in shown:
            print(f"{row.path}:{row.line}:{row.column}: warning: {row.message} [{row.rule}]")
            excerpt = " ".join(line.strip() for line in row.source.splitlines())
            print(f"    {excerpt[:110]}")
        noun = "file" if len(changes) == 1 else "files"
        print(f"{len(changes)} {noun}, {tests} conditions, {skipped} skipped,"
              f" {len(shown)} of {len(rows)} warnings shown")
        for rule, count in sorted(counts.items()):
            print(f"  {rule}  {count}")
    return int(args.check and bool(rows))


if __name__ == "__main__":
    raise SystemExit(main())

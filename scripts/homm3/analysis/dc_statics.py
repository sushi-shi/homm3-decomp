"""Dreamcast function-local and file statics against the authored source.

`homm3 dreamcast statics` reads every `S_LDATA32` record: those nested in a
procedure are function-local statics, the others file statics of their
compiland. For a function-local static the claimed source body of the owning
procedure (`DC_ADDRESS`) is searched for a `static` local of the correlated
name; for a file static, the unit's own source file for a file-scope static.
Names correlate exactly, through the project's case/underscore and
scope/Hungarian folding, or through docs/reference/original-names.tsv.

Statuses: `agree` (same owner, static, the Dreamcast spelling); `respelled`
(same owner, static, correlated only through folding or the rename table: the
original spelling wins); `compiler` (`$S` guards and
temporaries); `header` (a file static of a header the unit includes); `renamed` (the owner's only static
local differs in name); `file-scope` (the function-local static is a file
static or global in the owning file); `other-function` (a static local of
another function in the same file); `elsewhere` (declared in another file);
`non-static` (a file static declared without internal linkage); `missing`
(no declaration found); `unclaimed` (the owning procedure has no source
claim); `library` (a module built from vendor/ library source);
`recorded` (otherwise unmatched, with a reviewed `data` row in
docs/reference/dreamcast-unused.tsv keyed `dreamcast:Procedure::name` or
`dreamcast:name`). This is a lexical report over masked source text: it is
evidence for review, and retail data layout decides where Complete keeps the
object.
"""
from __future__ import annotations

from collections import Counter, defaultdict
import csv
import json
from pathlib import Path
import re
import sys

from homm3.analysis.source_facts import name_key, semantic_name_key

SCHEMA = "homm3.dreamcast-statics.v1"
STATIC_LOCAL = re.compile(r"\bstatic\b[^;{}]*?(?:\(\s*\*\s*([A-Za-z_]\w*)"
                          r"|\b([A-Za-z_]\w*)\s*(?:\[[^\]]*\]\s*)*(?:=|;|\{|\())")
IDENTIFIER = re.compile(r"\b[A-Za-z_]\w*\b")


def data_aliases(root: Path) -> dict[str, set[str]]:
    """Dreamcast data name key -> current spellings (reviewed rename table)."""
    path = root / "docs/reference/original-names.tsv"
    out: dict[str, set[str]] = defaultdict(set)
    if not path.exists():
        return out
    rows = (line for line in path.read_text().splitlines() if line and not line.startswith("#"))
    for row in csv.DictReader(rows, delimiter="\t"):
        out[name_key(row["dreamcast_name"])].add(row["current_name"])
    return out


def recorded_statics(root: Path) -> set[str]:
    """Reviewed Dreamcast data rows Complete does not take (`Procedure::name` or `name`)."""
    path = root / "docs/reference/dreamcast-unused.tsv"
    if not path.exists():
        return set()
    rows = (line for line in path.read_text().splitlines() if line and not line.startswith("#"))
    return {row["qualified"].removeprefix("dreamcast:")
            for row in csv.DictReader(rows, delimiter="\t") if row.get("kind") == "data"}


def data_key(name: str) -> str:
    """Also fold the global `g` ahead of a Hungarian prefix (`gbDone`, `gpGame`)."""
    return semantic_name_key(re.sub(
        r"^g(?=(?:psz|sz|dw|lp|b|c|d|f|i|n|p|s|u|w)?[A-Z])", "", name))


def correlates(dc_name: str, ours: str, aliases: dict[str, set[str]]) -> bool:
    return (name_key(dc_name) == name_key(ours)
            or data_key(dc_name) == data_key(ours)
            or ours in aliases.get(name_key(dc_name), ()))


def body_span(masked: str, start: int) -> tuple[int, int] | None:
    """The braces of the function definition that follows a claim."""
    open_at = masked.find("{", start)
    semicolon = masked.find(";", start)
    if open_at < 0 or (0 <= semicolon < open_at and "(" not in masked[start:semicolon]):
        return None
    depth = 0
    for index in range(open_at, len(masked)):
        char = masked[index]
        if char == "{":
            depth += 1
        elif char == "}":
            depth -= 1
            if depth == 0:
                return open_at, index + 1
    return None


def static_locals(masked: str, span: tuple[int, int]) -> list[str]:
    return [m[1] or m[2] for m in STATIC_LOCAL.finditer(masked, span[0], span[1])]


def function_statics(masked: str) -> list[tuple[int, str]]:
    """(offset, name) of every static declared inside some function body."""
    depth = function_depth(masked)
    return [(m.start(), m[1] or m[2]) for m in STATIC_LOCAL.finditer(masked) if depth[m.start()]]


def function_depth(masked: str) -> list[int]:
    """Per character: how many function bodies are open around it.

    A brace opens a function body when the code before it ends in `)` or
    `) const` (constructor initializer lists end in `)` too); class,
    namespace, enum and initializer braces do not.
    """
    stack, out, depth = [], [], 0
    for index, char in enumerate(masked):
        if char == "{":
            before = masked[max(0, index - 200):index].rstrip()
            body = before.endswith(")") or re.search(r"\)\s*const$", before) is not None
            stack.append(body)
            depth += body
        elif char == "}" and stack:
            depth -= stack.pop()
        out.append(depth)
    return out


def file_declarations(masked: str) -> dict[str, bool]:
    """Identifier -> has `static` on its line, for lines outside function bodies."""
    out: dict[str, bool] = {}
    depth = function_depth(masked)
    for line_match in re.finditer(r"[^\n]+", masked):
        line = line_match.group(0)
        start = line_match.start()
        if depth[start] or depth[line_match.end() - 1]:
            continue
        is_static = bool(re.search(r"\bstatic\b", line))
        for ident in IDENTIFIER.finditer(line):
            out.setdefault(ident.group(0), False)
            if is_static:
                out[ident.group(0)] = True
    return out


class Sources:
    def __init__(self, root: Path):
        from homm3.retail_labels.source import mask_lexical_noise
        self.root = root
        self.mask = mask_lexical_noise
        self.cache: dict[str, tuple[str, str]] = {}

    def get(self, path: str) -> tuple[str, str]:
        if path not in self.cache:
            text = (self.root / path).read_text(errors="replace")
            self.cache[path] = (text, self.mask(text))
        return self.cache[path]


def analyse(symbols, corpus, root: Path, units: dict[str, str]) -> list[dict]:
    procedures = {(p.module, p.record_offset): (offset, p)
                  for offset, p in symbols.procedures.items()}
    aliases = data_aliases(root)
    recorded = recorded_statics(root)
    sources = Sources(root)
    dc_statics: dict[tuple[str, int], list[str]] = defaultdict(list)
    for module, records in symbols.module_info.items():
        for record in records:
            if record["kind"] == "static" and record.get("procedure") is not None:
                dc_statics[(module, record["procedure"])].append(record["name"])
    every_file = sorted(str(p.relative_to(root)) for top in ("src/Game", "include/Game",
                                                            "include/ResourceManager")
                        for p in (root / top).rglob("*") if p.suffix in (".cpp", ".h", ".c"))
    names_by_file: dict[str, dict[str, bool]] = {}

    def declared(path: str) -> dict[str, bool]:
        if path not in names_by_file:
            names_by_file[path] = file_declarations(sources.get(path)[1])
        return names_by_file[path]

    def find_elsewhere(name: str, skip: str) -> list[str]:
        return [path for path in every_file if path != skip
                and any(correlates(name, ident, aliases) for ident in declared(path)
                        if data_key(ident)[:3] == data_key(name)[:3]
                        or name_key(ident)[:3] == name_key(name)[:3])]

    rows = []

    def finish(row: dict) -> None:
        if row["status"] not in ("agree", "respelled", "header", "library", "compiler"):
            key = (f"{row['procedure']}::{row['name']}" if row["scope"] == "function"
                   else row["name"])
            if key in recorded:
                row["status"] = "recorded"
        rows.append(row)

    for module, records in sorted(symbols.module_info.items()):
        for record in records:
            if record["kind"] != "static":
                continue
            name = record["name"]
            row = {"module": module, "name": name, "type_index": record["type_index"]}
            owner = record.get("procedure")
            if name.startswith("$"):
                row.update(scope="function" if owner is not None else "file", status="compiler")
                rows.append(row)
                continue
            if owner is not None:
                offset, procedure = procedures.get((module, owner), (None, None))
                row.update(scope="function", procedure=procedure.name if procedure else None,
                           dc_offset=offset)
                claims = (corpus.claims_by_key.get((module, offset)) or
                          corpus.dc_only_by_key.get((module, offset)) or [])
                if not claims:
                    library = units.get(module.lower().removesuffix(".obj"), "")
                    row["status"] = "library" if library.startswith("vendor/") else "unclaimed"
                    finish(row)
                    continue
                claim = claims[0]
                text, masked = sources.get(claim.path)
                at = sum(len(line) + 1 for line in text.split("\n")[:claim.line - 1])
                span = body_span(masked, at)
                row["path"] = claim.path
                found = static_locals(masked, span) if span else []
                row["authored"] = found
                others = [(at, ours) for at, ours in function_statics(masked)
                          if correlates(name, ours, aliases)
                          and not (span and span[0] <= at < span[1])]
                if name in found:
                    row["status"] = "agree"
                elif any(correlates(name, ours, aliases) for ours in found):
                    row["status"] = "respelled"
                elif others:
                    row["status"] = "other-function"
                    row["line"] = masked.count("\n", 0, others[0][0]) + 1
                elif any(correlates(name, ident, aliases) for ident in declared(claim.path)):
                    row["status"] = "file-scope"
                elif len(found) == 1 and not any(
                        correlates(other, found[0], aliases)
                        for other in dc_statics[(module, owner)] if other != name):
                    row["status"] = "renamed"
                else:
                    elsewhere = find_elsewhere(name, claim.path)
                    row["status"] = "elsewhere" if elsewhere else "missing"
                    row["elsewhere"] = elsewhere[:5]
            else:
                stem = module.lower().removesuffix(".obj")
                path = units.get(stem)
                row["scope"] = "file"
                if path is None or path.startswith("vendor/"):
                    row["status"] = "unclaimed" if path is None else "library"
                    finish(row)
                    continue
                row["path"] = path
                hits = {ident: is_static for ident, is_static in declared(path).items()
                        if correlates(name, ident, aliases)}
                row["authored"] = sorted(hits)
                if hits.get(name):
                    row["status"] = "agree"
                elif any(hits.values()):
                    row["status"] = "respelled"
                elif hits:
                    row["status"] = "non-static"
                else:
                    elsewhere = find_elsewhere(name, path)
                    row["status"] = ("header" if elsewhere and all(p.endswith(".h") for p in elsewhere)
                                     else "elsewhere" if elsewhere else "missing")
                    row["elsewhere"] = elsewhere[:5]
            finish(row)
    return rows


def run(corpus, args) -> int:
    from homm3.analysis.dc_diff_locals import unit_sources
    from homm3.core import common, inputs
    root = common.HOMM3_DIR
    units = {unit.lower(): source for unit, source in unit_sources().items()
             if source.startswith(("src/", "vendor/"))}
    rows = analyse(inputs.dreamcast_symbols(), corpus, root, units)
    if args.status:
        rows = [row for row in rows if row["status"] in args.status]
    counts = Counter((row["scope"], row["status"]) for row in rows)
    payload = {"schema": SCHEMA,
               "summary": {f"{scope}:{status}": count
                           for (scope, status), count in sorted(counts.items())},
               "statics": rows}
    if args.json:
        json.dump(payload, sys.stdout, indent=2, sort_keys=True, default=str)
        print()
        return 0
    print("Dreamcast S_LDATA32 statics against authored declarations (lexical)")
    for key, count in payload["summary"].items():
        print(f"  {key:<24} {count}")
    for row in rows:
        if row["status"] == "agree" and not args.verbose:
            continue
        owner = row.get("procedure") or row["module"]
        extra = row.get("authored") or row.get("elsewhere") or ""
        print(f"  {row['status']:<11} {row['scope']:<8} {owner} :: {row['name']}"
              f"  {row.get('path', '')} {extra}")
    return 0


def add_parser(sub) -> None:
    parser = sub.add_parser("statics", help="function-local and file statics against the source")
    parser.add_argument("--status", action="append",
                        help="only rows with this status; repeatable")
    parser.add_argument("--verbose", action="store_true", help="also list agreeing rows")
    parser.add_argument("--json", action="store_true", help="machine-readable output")

#!/usr/bin/env python3
"""Class-key audit: `class`, `struct` or `union`, source against native evidence.

g++ 2.95 mangled names do not encode the class-key, but VC6 decorated names
do (`V` class, `U` struct, `T` union), so the key reaches symbol names, RTTI
and the order of `.bss`. This lists every class-key the source writes
(definitions, forward declarations, friend declarations and elaborated uses
in include/ and src/) beside each native source's verdict:

  rtti   retail RTTI type descriptors `.?AV<name>@@` / `.?AU<name>@@` in
         HEROES3.EXE, h3maped.exe and h3ccmped.exe (the polymorphic types
         of objects compiled with /GR: few in the game, most editor
         classes; authoritative for Complete)
  dc     Dreamcast NB11 CodeView LF_CLASS / LF_STRUCTURE / LF_UNION records
         (an older build; may legitimately differ from Complete)
  dc-names  the V/U/T its decorated publics give each type (same build;
         a disagreement with `dc` would show an original forward
         declaration with the other key)
  loki   `class X` / `struct X` in g++ 2.95 `__PRETTY_FUNCTION__` strings of
         the Loki map editor and game (GTK port; parameter and return types)
  hdwin  the Windows HD Edition's Visual C++ 2012 RTTI (`homm3 hdwin`): the
         game (`HOMM3 2.0.exe`, 262 types) and the rebuilt map editor
         (`mapEditor.exe`, 861 types). Same compiler-recorded key as retail
         RTTI, from a later export of the source: retail wins where both
         speak, then this, then Dreamcast, then Loki.

The Mac PEF's RTTI names (`*advManager`) carry no class-key.

Findings:
  mismatch   our definition's key differs from the strongest native verdict
             (RTTI, else Dreamcast, else Loki)
  undefined  a key we write for a type we do not define (SDK, MFC) differs
             from the native verdict
  forward    a forward, friend or elaborated key differs from our definition
             (VC6 warns C4099 and decorates with the key it saw first)
  conflict   native sources disagree (RTTI wins for Complete)
  weak       only Dreamcast evidence for a type our editors define (the
             Dreamcast build has no editor: a same-named class is a lead)

Usage:
  python3 -m homm3.analysis.class_keys [--out build/class-keys] [--all]
      [--loki PATH]... [--no-dc]

Writes OUT/class-keys.tsv (one row per declared type) and prints the
findings. Loki binaries are looked up in `orig/` beside the checkout (as for
`inputs.loki_dynsym`) or named with --loki / HOMM3_LOKI_BINARIES (colon
separated).
"""
from __future__ import annotations

import argparse
from collections import defaultdict
import csv
from dataclasses import dataclass, field
import os
from pathlib import Path
import re
import sys

from homm3.core import common

ROOT = common.HOMM3_DIR
OUT = ROOT / "build/class-keys"
SOURCE_DIRS = ("include", "src")
SOURCE_SUFFIXES = {".cpp", ".c", ".h", ".hpp", ".inl"}
RETAIL = {"HEROES3.EXE": "game", "h3maped.exe": "h3maped", "h3ccmped.exe": "h3ccmped"}
LOKI_BINARIES = ("orig/editors/loki-1.0/h3maped", "orig/loki-game/1.3.1a/heroes3")
ANONYMOUS = "{anonymous}"
KEYS = ("class", "struct", "union")
RTTI_KEYS = {"V": "class", "U": "struct", "T": "union"}
EDITOR_PATH = re.compile(r"(?:^|/)(?:Editor|CampaignEditor)/")

# --------------------------------------------------------------------------
# Source scanning


@dataclass
class Decl:
    path: str
    line: int
    key: str
    name: str          # qualified as far as the scanner knows
    role: str          # definition | forward | friend | elaborated
    local: bool = False


_TOKEN = re.compile(r"[A-Za-z_][A-Za-z0-9_]*|::|[{}();:<>,=*&\[\]]|\S")


def mask(text: str) -> str:
    """Blank comments, string/char literals and preprocessor lines, keeping offsets."""
    out = []
    i, n = 0, len(text)
    line_start = True
    while i < n:
        c = text[i]
        if line_start and c == "#":
            j = i
            while j < n:
                if text[j] == "\n" and text[j - 1] != "\\":
                    break
                j += 1
            out.append(re.sub(r"[^\n]", " ", text[i:j]))
            i = j
            continue
        if c in " \t":
            out.append(c)
            i += 1
            continue
        line_start = c == "\n"
        if text.startswith("//", i):
            j = text.find("\n", i)
            j = n if j < 0 else j
            out.append(" " * (j - i))
            i = j
        elif text.startswith("/*", i):
            j = text.find("*/", i + 2)
            j = n if j < 0 else j + 2
            out.append(re.sub(r"[^\n]", " ", text[i:j]))
            i = j
        elif c in "\"'":
            j = i + 1
            while j < n and text[j] != c and text[j] != "\n":
                j += 2 if text[j] == "\\" else 1
            j = min(j + 1, n)
            out.append(re.sub(r"[^\n]", " ", text[i:j]))
            i = j
        else:
            out.append(c)
            i += 1
    return "".join(out)


def scan(path: str, text: str) -> list[Decl]:
    masked = mask(text)
    tokens = [(m.group(), m.start()) for m in _TOKEN.finditer(masked)]
    starts = [0] + [m.end() for m in re.finditer("\n", masked)]

    def line_of(offset: int) -> int:
        lo, hi = 0, len(starts)
        while lo + 1 < hi:
            mid = (lo + hi) // 2
            if starts[mid] <= offset:
                lo = mid
            else:
                hi = mid
        return lo + 1

    decls: list[Decl] = []
    # Brace stack entries: (kind, name) with kind namespace/class/block.
    stack: list[tuple[str, str]] = []
    pending: tuple[str, str] | None = None   # scope the next '{' opens
    template_depth = 0                       # inside template <...> parameters
    i, n = 0, len(tokens)

    def scope_names(namespaces_only: bool = False) -> list[str]:
        return [name for kind, name in stack
                if kind == "namespace" or (kind == "class" and not namespaces_only)]

    def local() -> bool:
        return any(kind == "block" for kind, _ in stack)

    while i < n:
        tok, at = tokens[i]
        prev = tokens[i - 1][0] if i else ""
        if tok == "template" and i + 1 < n and tokens[i + 1][0] == "<":
            template_depth, i = 1, i + 2
            while i < n and template_depth:
                if tokens[i][0] == "<":
                    template_depth += 1
                elif tokens[i][0] == ">":
                    template_depth -= 1
                i += 1
            continue
        if tok == "namespace":
            j = i + 1
            name = ANONYMOUS
            if j < n and re.match(r"[A-Za-z_]", tokens[j][0]):
                name, j = tokens[j][0], j + 1
            if j < n and tokens[j][0] == "{":
                pending = ("namespace", name)
            i = j
            continue
        if tok == "{":
            if pending is None and prev == "extern":
                pending = ("linkage", "")  # extern "C" { ... }
            stack.append(pending or ("block", ""))
            pending = None
            i += 1
            continue
        if tok == "}":
            if stack:
                stack.pop()
            i += 1
            continue
        if tok == ";":
            pending = None
        if tok in KEYS and prev != "enum":
            j = i + 1
            while j < n and tokens[j][0] == "__declspec":
                depth, j = 0, j + 1
                while j < n:
                    depth += {"(": 1, ")": -1}.get(tokens[j][0], 0)
                    j += 1
                    if depth == 0:
                        break
            parts: list[str] = []
            while j < n and re.match(r"[A-Za-z_]", tokens[j][0]) and tokens[j][0] not in KEYS:
                parts.append(tokens[j][0])
                if j + 1 < n and tokens[j + 1][0] == "::":
                    j += 2
                    continue
                j += 1
                break
            nxt = tokens[j][0] if j < n else ""
            specialised = nxt == "<"
            if specialised:  # explicit specialisation or template-id: not audited
                parts = []
            if not parts:
                if nxt == "{":
                    pending = ("class", "<unnamed>")
                i = j
                continue
            name = "::".join(parts)
            if nxt == ";" and prev == "friend":
                role = "friend"
                qualified = "::".join(scope_names(namespaces_only=True) + [name])
            elif nxt == ";" and prev not in ("typedef", ",", "(", "<") \
                    and not (i >= 2 and tokens[i - 2][0] == "typedef"):
                role = "forward"
                qualified = "::".join(scope_names() + [name])
            elif nxt in ("{", ":") or nxt in ("final",):
                role = "definition"
                qualified = "::".join(scope_names() + [name])
                if nxt == ":":
                    # Base clause: definition only when a '{' follows before ';'.
                    k = j
                    while k < n and tokens[k][0] not in ("{", ";", ")"):
                        k += 1
                    if k >= n or tokens[k][0] != "{":
                        role = "elaborated"
                        qualified = name
                    else:
                        j = k
                if role == "definition":
                    pending = ("class", name)
            else:
                role = "elaborated"
                qualified = name
            decls.append(Decl(path, line_of(at), tok, qualified, role, local()))
            i = j
            continue
        i += 1
    return decls


def scan_tree(root: Path = ROOT) -> list[Decl]:
    decls: list[Decl] = []
    for top in SOURCE_DIRS:
        for path in sorted((root / top).rglob("*")):
            if path.suffix.lower() in SOURCE_SUFFIXES and path.is_file():
                rel = path.relative_to(root).as_posix()
                decls.extend(scan(rel, path.read_text(errors="replace")))
    return decls


# --------------------------------------------------------------------------
# Native evidence

_RTTI = re.compile(rb"\.\?A([VUT])([A-Za-z0-9_@?$]+?)@@\x00")


def demangle_rtti(body: str) -> str | None:
    """`TCell@TLayer@TGameMap` -> `TGameMap::TLayer::TCell`; None for templates."""
    if "?$" in body:
        return None
    names: list[str] = []
    for part in body.split("@"):
        if part.isdigit() and len(part) == 1 and int(part) < len(names):
            part = names[int(part)]
        elif part.startswith("?A"):
            part = ANONYMOUS
        elif not re.fullmatch(r"[A-Za-z_][A-Za-z0-9_]*", part):
            return None
        names.append(part)
    return "::".join(reversed(names))


def rtti_keys(data: bytes) -> dict[str, str]:
    keys: dict[str, str] = {}
    for m in _RTTI.finditer(data):
        name = demangle_rtti(m.group(2).decode("latin1"))
        if name:
            keys[name] = RTTI_KEYS[m.group(1).decode()]
    return keys


_LOKI = re.compile(r"\b(class|struct|union) ((?:\{anonymous\}::|[A-Za-z_][A-Za-z0-9_]*::)*"
                   r"[A-Za-z_][A-Za-z0-9_]*)(?![A-Za-z0-9_<:])")
_PRINTABLE = re.compile(rb"[\x20-\x7e]{8,}")


def loki_keys(data: bytes) -> dict[str, set[str]]:
    """Keys g++ 2.95 prints in `__PRETTY_FUNCTION__` signatures (`... X::f(...)`)."""
    keys: dict[str, set[str]] = defaultdict(set)
    for m in _PRINTABLE.finditer(data):
        text = m.group().decode("latin1")
        if "::" not in text or "(" not in text or not text.rstrip().endswith((")", "const")):
            continue
        for key, name in _LOKI.findall(text):
            keys[name].add(key)
    return keys


_DECORATED_TYPE = re.compile(r"(?<![a-z_])([VUT])((?:[A-Za-z_][A-Za-z0-9_]*@)+)@")


def decorated_keys(names, known: set[str] | None = None) -> dict[str, set[str]]:
    """Class keys of the types named in VC-style decorated symbols.

    Only the encoding after the symbol's own `?name@scope@@` is read; a
    match is kept when `known` (if given) holds its qualified name, which
    discards a `V`/`U` that merely starts a later identifier fragment.
    """
    keys: dict[str, set[str]] = defaultdict(set)
    for symbol in names:
        if not symbol.startswith("?") or "@@" not in symbol:
            continue
        for m in _DECORATED_TYPE.finditer(symbol.split("@@", 1)[1]):
            name = "::".join(reversed(m.group(2).rstrip("@").split("@")))
            if known is None or name in known:
                keys[name].add(RTTI_KEYS[m.group(1)])
    return keys


def dc_keys() -> tuple[dict[str, set[str]], dict[str, set[str]]]:
    """Dreamcast CodeView record keys, and the keys its decorated publics use."""
    from homm3.core import inputs
    from homm3.core.nb11_types import Types
    symbols = inputs.dreamcast_symbols()
    types = Types.from_symbols(symbols)
    keys: dict[str, set[str]] = defaultdict(set)
    for index in sorted(symbols.type_records):
        item = types.get(index)
        name = item.get("name")
        if item.get("kind") in KEYS and name and not name.startswith(("<", "cv_type_")) \
                and "__unnamed" not in name:
            keys[name.replace("`anonymous-namespace'", ANONYMOUS)].add(item["kind"])
    return dict(keys), decorated_keys(symbols.names.values(), set(keys))


def loki_paths(explicit: list[Path] | None = None) -> list[Path]:
    if explicit:
        return [p for p in explicit if p.is_file()]
    env = os.environ.get("HOMM3_LOKI_BINARIES")
    if env:
        return [Path(p) for p in env.split(":") if Path(p).is_file()]
    from homm3.core import inputs
    found = []
    dynsym = inputs.loki_dynsym()
    bases = [ROOT.parent] + ([dynsym.parents[3]] if dynsym else [])
    for rel in LOKI_BINARIES:
        # The originals folder is `orig/` or `homm3-orig/`, as for the dynsym.
        candidates = (base / folder / rel.removeprefix("orig/")
                      for base in bases for folder in ("orig", "homm3-orig"))
        path = next((p for p in candidates if p.is_file()), None)
        if path:
            found.append(path)
    return found


# --------------------------------------------------------------------------
# Audit


def strip_anonymous(name: str) -> str:
    return "::".join(p for p in name.split("::") if p != ANONYMOUS)


@dataclass
class Row:
    name: str
    defined: set[str] = field(default_factory=set)
    decls: list[Decl] = field(default_factory=list)
    native: dict[str, set[str]] = field(default_factory=dict)   # source -> keys
    findings: list[str] = field(default_factory=list)

    def verdict(self) -> tuple[str, str] | None:
        """(source, key) of the strongest unambiguous native evidence."""
        rtti = set().union(*(v for s, v in self.native.items() if s.startswith("rtti:")))
        hdwin = set().union(*(v for s, v in self.native.items() if s.startswith("hdwin:")))
        dc = self.native.get("dc", set()) | self.native.get("dc-names", set())
        for source, keys in (("rtti", rtti), ("hdwin", hdwin), ("dc", dc),
                             ("loki", self.native.get("loki", set()))):
            if len(keys) == 1:
                return source, next(iter(keys))
            if keys:
                return None
        return None


def lookup(table: dict[str, set[str]], name: str, short: dict[str, list[str]]) -> set[str]:
    if name in table:
        return set(table[name])
    stripped = strip_anonymous(name)
    for candidate in short.get(stripped.rsplit("::", 1)[-1], ()):
        if strip_anonymous(candidate) == stripped:
            return set(table[candidate])
    return set()


def audit(decls: list[Decl], natives: dict[str, dict[str, set[str]]]) -> list[Row]:
    rows: dict[str, Row] = {}
    for d in decls:
        if d.role in ("definition", "forward") and not d.local:
            row = rows.setdefault(d.name, Row(d.name))
            row.decls.append(d)
            if d.role == "definition":
                row.defined.add(d.key)
    by_short: dict[str, list[str]] = defaultdict(list)
    for name in rows:
        by_short[name.rsplit("::", 1)[-1]].append(name)
    # Friend and elaborated uses attach to the unique type with that name.
    for d in decls:
        if d.role in ("friend", "elaborated") or d.local:
            target = d.name if d.name in rows else None
            if target is None:
                candidates = by_short.get(d.name.rsplit("::", 1)[-1], [])
                if len(candidates) == 1:
                    target = candidates[0]
            if target is None:
                target = d.name
                rows.setdefault(target, Row(target))
                by_short[target.rsplit("::", 1)[-1]].append(target)
            rows[target].decls.append(d)
    shorts = {source: defaultdict(list) for source in natives}
    for source, table in natives.items():
        for name in table:
            shorts[source][strip_anonymous(name).rsplit("::", 1)[-1]].append(name)
    for row in rows.values():
        for source, table in natives.items():
            keys = lookup(table, row.name, shorts[source])
            if keys:
                row.native[source] = keys
        evidence = {k for keys in row.native.values() for k in keys}
        if len(evidence) > 1:
            row.findings.append("conflict")
        verdict = row.verdict()
        if verdict and row.defined and verdict[1] not in row.defined:
            # The Dreamcast build has no editor: a same-named editor type is
            # another class, so its key is only a lead.
            editor_only = all(EDITOR_PATH.search(d.path) for d in row.decls
                              if d.role == "definition")
            row.findings.append("weak" if verdict[0] == "dc" and editor_only else "mismatch")
        if len(row.defined) > 1:
            row.findings.append("conflict")
        if verdict and not row.defined and any(d.key != verdict[1] for d in row.decls):
            row.findings.append("undefined")
        if row.defined and any(d.key not in row.defined for d in row.decls):
            row.findings.append("forward")
    return sorted(rows.values(), key=lambda r: r.name)


def collect_natives(root: Path, *, use_dc: bool, loki: list[Path]) -> dict[str, dict[str, set[str]]]:
    natives: dict[str, dict[str, set[str]]] = {}
    for exe, image in RETAIL.items():
        path = root / "build/orig" / exe
        if path.is_file():
            natives[f"rtti:{image}"] = {k: {v} for k, v in rtti_keys(path.read_bytes()).items()}
    from homm3.analysis import hd_windows
    if hd_windows.locate(root) is not None:
        for image in ("game", "editor"):
            table = {}
            for row in hd_windows.rows(image, root):
                name = row["name"].replace("`anonymous namespace'", ANONYMOUS)
                if "<" not in name:
                    table[name] = {row["key"]}
            natives[f"hdwin:{image}"] = table
    if use_dc:
        natives["dc"], natives["dc-names"] = dc_keys()
    merged: dict[str, set[str]] = defaultdict(set)
    for path in loki:
        for name, keys in loki_keys(path.read_bytes()).items():
            merged[name] |= keys
    if loki:
        natives["loki"] = dict(merged)
    return natives


def _fmt(keys: set[str] | None) -> str:
    return "/".join(sorted(keys)) if keys else ""


def write(out: Path, rows: list[Row], sources: list[str]) -> None:
    out.mkdir(parents=True, exist_ok=True)
    with (out / "class-keys.tsv").open("w", newline="") as stream:
        writer = csv.writer(stream, delimiter="\t", lineterminator="\n")
        writer.writerow(["name", "defined", "declared", *sources, "findings", "locations"])
        for row in rows:
            declared = _fmt({d.key for d in row.decls if d.role != "definition"})
            where = ";".join(f"{d.path}:{d.line}:{d.role}:{d.key}" for d in row.decls)
            writer.writerow([row.name, _fmt(row.defined), declared,
                             *(_fmt(row.native.get(s)) for s in sources),
                             ",".join(row.findings), where])


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--out", type=Path, default=OUT)
    parser.add_argument("--loki", type=Path, action="append")
    parser.add_argument("--no-dc", action="store_true")
    parser.add_argument("--all", action="store_true", help="print every row with evidence")
    args = parser.parse_args(argv)
    loki = loki_paths(args.loki)
    natives = collect_natives(ROOT, use_dc=not args.no_dc, loki=loki)
    rows = audit(scan_tree(ROOT), natives)
    sources = sorted(natives)
    write(args.out, rows, sources)
    for source in sources:
        matched = sum(1 for r in rows if source in r.native)
        print(f"{source}: {len(natives[source])} native types, {matched} matched in source")
    counts: dict[str, int] = defaultdict(int)
    for row in rows:
        for finding in row.findings:
            counts[finding] += 1
        if row.findings or (args.all and row.native):
            native = " ".join(f"{s}={_fmt(row.native[s])}" for s in sources if s in row.native)
            decls = sorted({f"{d.key}:{d.role}" for d in row.decls})
            print(f"{','.join(row.findings) or 'ok':<20} {row.name:<44} "
                  f"defined={_fmt(row.defined) or '-'} {native} [{' '.join(decls)}]")
    print(f"{len(rows)} source types; " + ", ".join(f"{k} {v}" for k, v in sorted(counts.items())))
    return 0


if __name__ == "__main__":
    sys.exit(main())

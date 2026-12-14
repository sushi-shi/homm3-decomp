"""homm3 order - definition order against VC6's emission model and the native evidence.

VC6 (C2 12.00.8447, the `/Od /ZI` SoD 3.1 build and the `/O2` Complete
build alike) compiles a unit's functions in ascending order of their place
in the front end's IL stream, each time taking the lowest-offset function
that is needed and not yet compiled (docs/vc6/emission-order.md, "Function
order"). An ordinary external function is needed from the start, so the
ordinary functions of a unit come out in source order. A file-static
function, an inline function (a header body, an in-class member, an
explicit `inline`) and a compiler-generated member are needed only once a
compiled function refers to them out of line (a call that was not expanded,
an address, a vtable): such a body comes out right behind the first function
that needs it when it is defined ahead of the next function still to come,
and at its own definition otherwise. So a retail address gives the source
position of an ordinary function, and only a bound on the position of the
others.

This module models that per object:

- `read_object` reads a COFF object's function bodies in section order with
  their linkage (external, static, inline COMDAT), the source file and
  line VC6 recorded for each (`.file` / `.bf`; /Od /ZI objects only) and the
  functions each one refers to (relocations, followed through vtables and
  other COMDAT data and through its own EH tables and funclets).
- `stream_positions` orders a unit's files the way the front end reads them
  (each `#include` expanded at its first inclusion).
- `simulate` replays the rule over source positions and references.

`homm3 order check [UNIT...]` then compares, for each unit, the source
order against Dreamcast's lines (DC_LOC), the model's prediction against
our own objects (does the model reproduce what VC6 did with our source?),
our objects against SoD 3.1's addresses (build/od-build/layout.tsv) and
Complete's (build/gen/symbol_names.csv), and Mac's code offsets
(MAC_ADDRESS) where paired. For each definition that stands against
Dreamcast's line order it tries the Dreamcast position in both builds'
models: when the Dreamcast place loses nothing in SoD and Complete
(`agree`) the definition can be moved; when it costs either
(`disagree`) it is a question for the user, not a move.

  homm3 order check [UNIT ...] [--json OUT] [--tsv OUT] [--verbose]
  homm3 order model [UNIT ...]       model accuracy per unit and build
  homm3 order explain UNIT           the unit's bodies with every view
"""
from __future__ import annotations

import argparse
import bisect
import csv
import heapq
import json
import re
import struct
import sys
from dataclasses import dataclass, field, replace
from pathlib import Path

from homm3.core import common

ROOT = common.HOMM3_DIR
OD_OBJECTS = ROOT / "build/od-build/obj"
RETAIL_OBJECTS = ROOT / "build/objdiff/base"
LAYOUT = ROOT / "build/od-build/layout.tsv"
SYMBOLS = ROOT / "build/gen/symbol_names.csv"

EXTERNAL, STATIC = 2, 3
NODUPLICATES, ANY, ASSOCIATIVE = 1, 2, 5
CODE = 0x20
COMDAT = 0x1000


# --- objects ----------------------------------------------------------------------

@dataclass(frozen=True)
class Body:
    """One function of an object, in the object's section order."""
    name: str
    index: int
    linkage: str                 # 'external' | 'static' | 'inline'
    file: str = ""               # normalized source file (see `file_key`)
    line: int = 0                # line of the opening brace (`.bf`), 0 unknown
    refs: tuple[str, ...] = ()   # functions it needs, first reference first
    data_needed: bool = False    # referenced from ordinary (non-COMDAT) data

    qualified: str = ""          # demangled qualified name

    @property
    def template(self) -> bool:
        return is_template(self.qualified or self.name)

    @property
    def generated(self) -> bool:
        return is_generated(self.name)


def is_template(qualified: str) -> bool:
    """A member of a class template instance, from its demangled qualified
    name (`std::vector<int>::insert`); VC6 mangles a function template's
    instance like a plain function, so that needs its declarator
    (`Reading.function_template`)."""
    if qualified.startswith("?"):
        return qualified.startswith("??$")
    return "<" in re.sub(r"operator\s*[^\w\s]+", "operator", qualified)


def is_generated(name: str) -> bool:
    """A compiler-written member: deleting destructors, vector helpers,
    vtables' thunks, dynamic initializers and exit functions."""
    return name.startswith(("??_G", "??_E", "??_D", "??_F", "??_H", "??_I",
                            "??_L", "??_M", "_$E", "__ehhandler", "__unwind"))


def file_key(path: str) -> str:
    """A path as `parent/name`, lower case, either slash: the object's
    `c:\\dev\\heroes 3 exp 2\\include\\game\\hero.h` and the tree's
    include/Game/hero.h both read `game/hero.h`."""
    parts = [p for p in re.split(r"[\\/]+", path.lower()) if p]
    return "/".join(parts[-2:])


def _u16(d, at):
    return struct.unpack_from("<H", d, at)[0]


def read_object(path: Path) -> list[Body]:
    """The function bodies of a COFF object in section order."""
    d = Path(path).read_bytes()
    _m, nsec, _t, symptr, nsym, optsz, _c = struct.unpack_from("<HHIIIHH", d, 0)
    strtab = symptr + nsym * 18
    sections = []
    for i in range(nsec):
        at = 20 + optsz + 40 * i
        name = d[at:at + 8].rstrip(b"\0").decode("latin1")
        size, raw, relocs = struct.unpack_from("<III", d, at + 16)
        nrel = _u16(d, at + 32)
        flags = struct.unpack_from("<I", d, at + 36)[0]
        sections.append(dict(name=name, relocs=relocs, nrel=nrel, flags=flags,
                             selection=0, associated=0))
    symbols = {}                  # index -> (name, section, type, storage)
    weak = {}                     # weak external (??_E) -> its default (??_G)
    functions = []                # (section, value, name, storage, file, symbol index)
    lines = {}                    # symbol index of a function -> .bf line
    current_file = ""
    last_function = None
    i = 0
    while i < nsym:
        at = symptr + 18 * i
        raw = d[at:at + 8]
        if raw[:4] == b"\0\0\0\0":
            off = strtab + struct.unpack_from("<I", raw, 4)[0]
            name = d[off:d.find(b"\0", off)].decode("latin1")
        else:
            name = raw.rstrip(b"\0").decode("latin1")
        value, section, typ, storage, naux = struct.unpack_from("<IhHBB", d, at + 8)
        aux = d[at + 18:at + 18 + 18 * naux]
        symbols[i] = (name, section, typ, storage)
        if storage == 105 and naux:                         # weak external
            weak[i] = struct.unpack_from("<I", aux, 0)[0]
        if storage == 103:                                  # .file
            current_file = aux.rstrip(b"\0").decode("latin1")
        elif storage == 3 and naux and value == 0 and section > 0 and typ == 0 \
                and name.startswith("."):                   # section definition
            s = sections[section - 1]
            if s["flags"] & COMDAT and not s["selection"]:
                s["selection"] = aux[14]
                s["associated"] = _u16(aux, 12)
        elif storage == 101 and name == ".bf" and last_function is not None:
            lines.setdefault(last_function, _u16(aux, 4))
        elif section > 0 and (typ >> 4) == 2 and storage in (EXTERNAL, STATIC) \
                and sections[section - 1]["flags"] & CODE:
            functions.append((section, value, name, storage, current_file, i))
            last_function = i
        i += 1 + naux

    def relocations(section):
        s = sections[section - 1]
        for k in range(s["nrel"]):
            _va, index, _typ = struct.unpack_from("<IIH", d, s["relocs"] + 10 * k)
            yield index

    defined = {name for _s, _v, name, _st, _f, _index in functions}
    # a body can be named through an earlier undefined record of the same
    # symbol (VC6 writes `??_G` as an external reference ahead of its COMDAT)
    function_names = {index: entry[0] for index, entry in symbols.items()
                      if entry[0] in defined and (entry[3] in (EXTERNAL, STATIC))}
    associates = {}
    for number, s in enumerate(sections, 1):
        if s["selection"] == ASSOCIATIVE and not s["name"].startswith(".debug"):
            associates.setdefault(s["associated"], []).append(number)

    def comdat_data(section):
        s = sections[section - 1]
        return bool(s["flags"] & COMDAT) and not s["flags"] & CODE \
            and not s["name"].startswith(".debug")

    def reached(section, seen):
        """Functions referred to from `section`, through COMDAT data (vtables,
        RTTI) and the section's own associated EH tables and funclets."""
        out = []
        todo = [section] + associates.get(section, [])
        while todo:
            current = todo.pop(0)
            if current in seen:
                continue
            seen.add(current)
            for index in relocations(current):
                index = weak.get(index, index)
                if index in function_names:
                    out.append(function_names[index])
                    continue
                _n, target, _t, _st = symbols.get(index, ("", 0, 0, 0))
                if target > 0 and target not in seen and comdat_data(target):
                    todo.append(target)
                    todo.extend(associates.get(target, []))
        return out

    # functions an ordinary data section (a handler table, .CRT$XCU) refers to
    data_needed = set()
    for number, s in enumerate(sections, 1):
        if s["flags"] & CODE or s["flags"] & COMDAT or s["name"].startswith(".debug"):
            continue
        for index in relocations(number):
            index = weak.get(index, index)
            if index in function_names:
                data_needed.add(function_names[index])
    functions.sort()
    from homm3.core import undname
    qualified = undname.qualified_names(name for _s, _v, name, _st, _f, _i in functions)
    out = []
    for section, _value, name, storage, file, index in functions:
        selection = sections[section - 1]["selection"]
        linkage = ("static" if storage == STATIC else
                   "inline" if selection in (ANY, 3, 4, 6) else "external")
        refs = []
        for target in reached(section, set()):
            if target != name and target not in refs:
                refs.append(target)
        out.append(Body(name, len(out), linkage, file_key(file) if file else "",
                        lines.get(index, 0), tuple(refs), name in data_needed,
                        qualified.get(name, "")))
    return out


def primary_file(path: Path) -> str:
    """The source file an object was compiled from (its first `.file`
    record), as `file_key` spells it: the game compiles some sources under
    another directory than the tree's (src/Editor/rmg.cpp as Game\\rmg.cpp)."""
    d = Path(path).read_bytes()
    _m, _nsec, _t, symptr, nsym, _optsz, _c = struct.unpack_from("<HHIIIHH", d, 0)
    i = 0
    while i < nsym:
        at = symptr + 18 * i
        _value, _section, _typ, storage, naux = struct.unpack_from("<IhHBB", d, at + 8)
        if storage == 103:
            return file_key(d[at + 18:at + 18 + 18 * naux].rstrip(b"\0").decode("latin1"))
        i += 1 + naux
    return ""


# --- the reading order of a unit ------------------------------------------------------

_INCLUDE = re.compile(r'^[ \t]*#[ \t]*include[ \t]*([<"])([^>"]+)[>"]', re.M)


def include_dirs(root: Path = ROOT) -> list[Path]:
    from homm3 import manifest
    data = manifest.load(root / "config/units.toml")
    dirs = [root / d for d in data.get("build", {}).get("includes", [])]
    msvc = root / "build/homm3-toolchain-vc6-sp3/msvc/include"
    if msvc.is_dir():
        dirs.append(msvc)
    return dirs


_LISTINGS: dict[Path, dict[str, Path]] = {}


def _listing(directory: Path) -> dict[str, Path]:
    if directory not in _LISTINGS:
        try:
            _LISTINGS[directory] = {e.name.lower(): e for e in directory.iterdir()}
        except OSError:
            _LISTINGS[directory] = {}
    return _LISTINGS[directory]


def _resolve(name: str, quoted: bool, here: Path, dirs: list[Path]) -> Path | None:
    """An include's file, the way cl finds it: a quoted name beside the
    including file first, then the INCLUDE directories; case-insensitive (the
    VC6 headers are upper case, the tree's mixed)."""
    candidates = ([here.parent] if quoted else []) + dirs
    for base in candidates:
        path = base / name
        entry = _listing(path.parent).get(path.name.lower())
        if entry is not None and entry.is_file():
            return entry
    return None


class Reading:
    """The order the front end reads one unit's files in: each `#include`
    expanded at its first inclusion (conditional sections are not
    evaluated), so a body of a file at a line has a reading position."""

    def __init__(self, source: Path, dirs: list[Path]):
        self.segments: dict[str, list[tuple[int, int, int]]] = {}
        self.paths: dict[str, Path] = {}
        self._lines: dict[str, list[str]] = {}
        rank = [0]

        def read(path: Path, depth: int):
            key = file_key(str(path))
            if key in self.paths or depth > 40:
                return
            self.paths[key] = path
            try:
                text = path.read_text(errors="ignore")
            except OSError:
                return
            start = 1
            for m in _INCLUDE.finditer(text):
                target = _resolve(m.group(2), m.group(1) == '"', path, dirs)
                if target is None or file_key(str(target)) in self.paths:
                    continue
                line = text.count("\n", 0, m.start()) + 1
                self.segments.setdefault(key, []).append((start, line, rank[0]))
                rank[0] += 1
                read(target, depth + 1)
                start = line + 1
            self.segments.setdefault(key, []).append((start, 1 << 30, rank[0]))
            rank[0] += 1

        read(source, 0)

    def position(self, file: str, line: int):
        """(rank, line), None for a file the scan did not reach."""
        rows = self.segments.get(file)
        if not rows or not line:
            return None
        for first, last, rank in rows:
            if first <= line <= last:
                return (rank, line)
        return (rows[-1][2], line)

    def lines(self, file: str) -> list[str]:
        if file not in self._lines:
            path = self.paths.get(file)
            try:
                self._lines[file] = path.read_text(errors="ignore").splitlines() if path else []
            except OSError:
                self._lines[file] = []
        return self._lines[file]

    def class_end(self, file: str, line: int, cls: str) -> int:
        """The closing line of class `cls` when the body at `line` stands
        inside its definition, else 0."""
        text = self.lines(file)
        opening = re.compile(r"^\s*(?:class|struct)\s+%s\b(?![^;{]*;)" % re.escape(cls))
        for k in range(min(line, len(text)) - 1, -1, -1):
            if not opening.match(text[k]):
                continue
            depth, seen = 0, False
            for j in range(k, len(text)):
                code = text[j].split("//", 1)[0]
                depth += code.count("{") - code.count("}")
                seen = seen or "{" in code
                if seen and depth <= 0:
                    return j + 1 if j + 1 >= line else 0
            return 0
        return 0

    def function_template(self, file: str, line: int) -> bool:
        """Whether the definition whose body opens at `line` is a function
        template: `template` in its declarator, which runs back to the end
        of the previous declaration. VC6 mangles a function template's
        instance as a plain function (`?_cpp_max@std@@YAABHABH0@Z`)."""
        text = self.lines(file)
        if not line or line > len(text):
            return False
        parts = []
        for k in range(line - 1, max(line - 12, 0) - 1, -1):
            row = text[k].split("//", 1)[0]
            if k < line - 1:
                stripped = row.strip()
                if stripped.startswith("#") or stripped.endswith((";", "}")) \
                        or stripped.endswith("{") and k != line - 1:
                    break
            parts.append(row if k < line - 1 else row.split("{", 1)[0])
        return re.search(r"\btemplate\b", " ".join(parts)) is not None


# --- the model ------------------------------------------------------------------------

TEMPLATE_BATCH = 1 << 40


def class_of_generated(name: str) -> str | None:
    """`??_GTTown@@UAEPAXI@Z` -> `TTown@@`: the class a deleting destructor
    (or another compiler-written member) belongs to."""
    m = re.match(r"\?\?_[GEDFHIM](.+?@@)", name)
    return m.group(1) if m else None


def keys_for(bodies: list[Body], reading: Reading) -> dict[str, tuple]:
    """Each body's place in the IL stream, from an /Od object (whose
    references show every call the front end wrote; the same keys hold for
    the /O2 object of the same source).

    - A body with a source line: its reading position.
    - A template instance (a class template member or a function template
      instance): the closing batch, kept in its object order, which this
      model does not predict.
    - A deleting destructor: written where the front end reads its class's
      first constructor or destructor body. An in-class body is read when
      the class is complete, after the class's other in-class bodies, so a
      class whose first constructor or destructor is in the class has it
      at the class's closing brace; an out-of-class one right behind it.
    - Any other compiler-written body (an implicit member): right behind
      the first body, in reading order, that refers to it.
    """
    keys = {}
    templates = set()
    for b in bodies:
        if b.template or (b.line and reading.function_template(b.file, b.line)):
            templates.add(b.name)
            keys[b.name] = (TEMPLATE_BATCH, b.index, 0)
            continue
        p = reading.position(b.file, b.line)
        if p is not None and (not b.generated or b.name.startswith("_$E")):
            keys[b.name] = (p[0], p[1], 0)
    structors = {}
    for b in bodies:
        m = re.match(r"\?\?[01](.+?@@)", b.name)
        if not m or b.name not in keys or b.name in templates:
            continue
        cls = m.group(1)
        key = keys[b.name]
        closing = reading.class_end(b.file, b.line, cls.rstrip("@").split("@")[0])
        if closing:
            key = (key[0], closing, 0)
        if cls not in structors or key < structors[cls]:
            structors[cls] = key
    for b in bodies:
        cls = class_of_generated(b.name)
        if b.name not in keys and cls in structors:
            rank, line, _ = structors[cls]
            keys[b.name] = (rank, line, 1 + b.index)
    pending = [b for b in bodies if b.name not in keys]
    while pending:
        referrers = {}
        for b in sorted(bodies, key=lambda b: keys.get(b.name, (TEMPLATE_BATCH + 2, 0, 0))):
            if b.name in keys:
                for r in b.refs:
                    referrers.setdefault(r, b.name)
        placed = False
        for b in pending:
            first = referrers.get(b.name)
            if first in keys and first not in templates:
                rank, line, _ = keys[first]
                keys[b.name] = (rank, line, 1 + b.index)
                placed = True
        pending = [b for b in pending if b.name not in keys]
        if not placed:
            break
    for b in pending:
        keys[b.name] = (TEMPLATE_BATCH, b.index, 0)
    return keys


def needed_from_start(b: Body) -> bool:
    return (b.linkage == "external" and not b.template) or b.data_needed \
        or b.name.startswith("_$E")


def simulate(bodies: list[Body], keys: dict[str, tuple]) -> list[str]:
    """The order VC6 compiles `bodies` in: each time the lowest-key needed body."""
    by_name = {b.name: b for b in bodies}
    heap = [(keys[b.name], b.name) for b in bodies if needed_from_start(b)]
    heapq.heapify(heap)
    queued = {name for _k, name in heap}
    done, order = set(), []

    def push(name):
        if name in by_name and name not in queued:
            queued.add(name)
            heapq.heappush(heap, (keys[name], name))

    while True:
        while heap:
            _key, name = heapq.heappop(heap)
            if name in done:
                continue
            done.add(name)
            order.append(name)
            for r in by_name[name].refs:
                push(r)
        # bodies nothing reached (a reference the relocations do not show):
        # keep them where the object has them so the rest stays comparable
        rest = [b for b in bodies if b.name not in done]
        if not rest:
            return order
        push(rest[0].name)


# --- comparisons ----------------------------------------------------------------------

def rising(values: list) -> set[int]:
    """Indices of one longest strictly increasing subsequence of `values`."""
    tails, tail_index, previous = [], [], [-1] * len(values)
    for i, v in enumerate(values):
        k = bisect.bisect_left(tails, v)
        if k == len(tails):
            tails.append(v)
            tail_index.append(i)
        else:
            tails[k] = v
            tail_index[k] = i
        previous[i] = tail_index[k - 1] if k else -1
    out, i = set(), tail_index[-1] if tail_index else -1
    while i >= 0:
        out.add(i)
        i = previous[i]
    return out


def successors(order: list[str], native: dict[str, int]) -> tuple[int, int]:
    """(agreeing, compared) successor pairs of `order` against `native`'s
    address order, over the names both know."""
    ours = [n for n in order if n in native]
    theirs = sorted(ours, key=native.get)
    following = {a: b for a, b in zip(theirs, theirs[1:])}
    agree = sum(following.get(a) == b for a, b in zip(ours, ours[1:]))
    return agree, max(len(ours) - 1, 0)


def inversions(order: list[str], native: dict[str, int]) -> int:
    values = [native[n] for n in order if n in native]
    count = 0
    for i, v in enumerate(values):
        count += sum(1 for w in values[i + 1:] if w < v)
    return count


# --- claims -----------------------------------------------------------------------------

_CLAIM_ARGS = re.compile(r"^\s*(VA|DC_ADDRESS|DC_LOC|MAC_ADDRESS|OD_ADDRESS)\s*\(\s*"
                         r"(0[xX][0-9a-fA-F]+|\d+)\s*,\s*(0[xX][0-9a-fA-F]+|\d+)\s*\)\s*(?://\s*(.*))?$")


@dataclass
class Claims:
    """The claim block above one definition, keyed by its opening-brace line."""
    line: int                       # first line of the block
    va: int | None = None
    dc_line: int | None = None
    dc_file: str = ""               # the owning Dreamcast file when not this one
    mac: int | None = None
    od: int | None = None


def claim_blocks(text: str) -> dict[int, Claims]:
    """{opening-brace line: Claims} for each claimed definition of a file."""
    from homm3.core.claim_macros import CLAIM_LINE_RE
    lines = text.splitlines()
    out = {}
    k = 0
    while k < len(lines):
        if not CLAIM_LINE_RE.match(lines[k]):
            k += 1
            continue
        block = Claims(k + 1)
        while k < len(lines) and (CLAIM_LINE_RE.match(lines[k])
                                  or lines[k].strip().startswith("//")):
            m = _CLAIM_ARGS.match(lines[k])
            if m:
                macro, first, comment = m.group(1), int(m.group(2), 0), (m.group(4) or "")
                if macro == "VA" and block.va is None:
                    block.va = first
                elif macro == "DC_LOC" and block.dc_line is None:
                    block.dc_line = first
                    named = re.search(r"([\w.]+\.(?:cpp|h))\b", comment)
                    block.dc_file = named.group(1).lower() if named else ""
                elif macro == "MAC_ADDRESS" and block.mac is None:
                    block.mac = first
                elif macro == "OD_ADDRESS" and block.od is None:
                    block.od = first
            k += 1
        # the definition's opening brace: the first `{` at or after the declarator
        j = k
        while j < len(lines) and j < k + 25:
            code = lines[j].split("//", 1)[0]
            if "{" in code:
                out[j + 1] = block
                break
            if code.rstrip().endswith(";"):
                break
            j += 1
    return out


# --- native addresses -------------------------------------------------------------------

def name_key(name: str) -> str:
    """A symbol without its calling convention (the SoD build is __cdecl,
    Complete /Gr) or the `@unit` suffix layout.tsv gives file-local names."""
    from homm3.analysis.od_build import convention_key
    if "@" in name and not name.endswith("@") and name.startswith("?"):
        head, _, tail = name.rpartition("@")
        if tail and "?" not in tail and "$" not in tail and head.endswith("Z"):
            name = head
    return convention_key(name)


def sod_addresses(path: Path = LAYOUT) -> dict[str, dict[str, int]]:
    """{unit: {name key: SoD 3.1 address}} of our /Od bodies paired with the
    original (build/od-build/layout.tsv)."""
    out: dict[str, dict[str, int]] = {}
    if not path.exists():
        return out
    with path.open() as fh:
        for row in csv.DictReader(fh, delimiter="\t"):
            if row["method"] in ("-", "") or row["native"] in ("-", ""):
                continue
            out.setdefault(row["unit"], {})[name_key(row["name"])] = int(row["native"], 16)
    return out


def folded_addresses(path: Path) -> set[int]:
    """Complete RVAs that hold the bodies of several functions (/OPT:ICF): the
    survivor's place says nothing about where the others were written."""
    out = set()
    if path.exists():
        for line in path.read_text().splitlines():
            parts = line.split("\t")
            if len(parts) > 2 and parts[2] == "fold":
                out.add(int(parts[0], 16))
    return out


def complete_addresses(path: Path = SYMBOLS) -> dict[str, dict[str, int]]:
    """{unit: {name key: Complete 4.0 VA}} from the synthetic PDB inventory,
    without the addresses identical bodies share."""
    out: dict[str, dict[str, int]] = {}
    if not path.exists():
        return out
    folded = folded_addresses(path.parent / "address_identities.tsv")
    with path.open() as fh:
        rows = (line for line in fh if not line.startswith("#"))
        for row in csv.DictReader(rows):
            if row.get("kind") != "func" or row["name"].startswith("fn_"):
                continue
            rva = int(row["rva"], 16)
            if rva in folded:
                continue
            out.setdefault(row["unit"], {})[name_key(row["name"])] = rva + common.IMAGE_BASE
    return out


# --- one unit ---------------------------------------------------------------------------

@dataclass
class Placement:
    """One definition of a unit's own source file and the evidence on its place."""
    name: str
    qualified: str
    kind: str                    # external | static | inline | template | generated
    line: int                    # opening brace in our source
    dc_line: int | None = None
    mac: int | None = None
    sod: int | None = None       # SoD 3.1 address
    complete: int | None = None  # Complete 4.0 VA
    sod_user: str = ""           # first caller in the /Od object
    complete_user: str = ""      # first caller in the /O2 object (after inlining)
    sod_fit: str = ""            # 'fits' | 'differs' | '' (no address)
    complete_fit: str = ""
    dc_fit: str = ""             # 'in order' | 'out of order' | ''
    mac_fit: str = ""
    hypothesis: str = ""         # the Dreamcast place tried, and its outcome
    verdict: str = ""
    note: str = ""


KINDS = ("external", "static", "inline")


class UnitOrder:
    """A unit's /Od and /O2 objects, its reading order and the native evidence."""

    def __init__(self, unit: str, source: Path, *, root: Path = ROOT, dirs=None,
                 sod=None, complete=None):
        self.unit, self.source, self.root = unit, source, root
        self.reading = Reading(source, dirs if dirs is not None else include_dirs(root))
        od_path = root / "build/od-build/obj" / f"{unit}.obj"
        self.own = primary_file(od_path) or file_key(str(source))
        tree = file_key(str(source))
        if self.own != tree and tree in self.reading.segments:
            self.reading.segments[self.own] = self.reading.segments[tree]
            self.reading.paths[self.own] = self.reading.paths[tree]
        self.od = read_object(od_path)
        rt = root / "build/objdiff/base" / f"{unit}.obj"
        self.rt = read_object(rt) if rt.exists() else []
        self.keys = keys_for(self.od, self.reading)
        by_od = {name_key(b.name): b for b in self.od}
        # the /O2 bodies take their source positions from the /Od object
        self.rt = [replace(b, file=by_od[name_key(b.name)].file, line=by_od[name_key(b.name)].line)
                   if name_key(b.name) in by_od else b for b in self.rt]
        rkeys = keys_for(self.rt, self.reading)
        for b in self.rt:
            od = by_od.get(name_key(b.name))
            if od is not None:
                rkeys[b.name] = self.keys[od.name]
        self.rkeys = rkeys
        self.sod = sod.get(unit, {}) if sod is not None else {}
        self.complete = complete.get(unit, {}) if complete is not None else {}
        self.claims = claim_blocks(source.read_text(errors="ignore"))
        self._misplaced_cache: dict = {}

    # which bodies are written in the unit's own file
    def written(self, b: Body, keys) -> bool:
        return b.file == self.own and b.line > 0 and keys[b.name][0] < TEMPLATE_BATCH \
            and not b.generated

    def kind(self, b: Body, keys) -> str:
        if keys[b.name][0] >= TEMPLATE_BATCH:
            return "template"
        if b.generated or not b.line:
            return "generated"
        return b.linkage

    def predicted(self, build: str, overrides: dict | None = None) -> list[str]:
        bodies, keys = (self.od, self.keys) if build == "sod" else (self.rt, self.rkeys)
        if overrides:
            keys = dict(keys)
            for name, key in overrides.items():
                for b in bodies:
                    if name_key(b.name) == name:
                        keys[b.name] = key
        return [name_key(n) for n in simulate(bodies, keys)]

    def native(self, build: str) -> dict[str, int]:
        bodies, keys, native = ((self.od, self.keys, self.sod) if build == "sod"
                                else (self.rt, self.rkeys, self.complete))
        own = {name_key(b.name) for b in bodies if b.file == self.own
               and keys[b.name][0] < TEMPLATE_BATCH}
        return {k: v for k, v in native.items() if k in own}

    def agreement(self, build: str, order: list[str]) -> tuple[int, int]:
        return successors(order, self.native(build))

    @staticmethod
    def neighbours(order: list[str], native: dict[str, int], name: str):
        ours = [n for n in order if n in native]
        theirs = sorted(ours, key=native.get)
        if name not in native:
            return None
        i, j = ours.index(name), theirs.index(name)
        return ((ours[i - 1] if i else None, ours[i + 1] if i + 1 < len(ours) else None),
                (theirs[j - 1] if j else None, theirs[j + 1] if j + 1 < len(theirs) else None))

    def misplaced(self, build: str, order: list[str]) -> set[str]:
        """The bodies outside one longest run of `order` that native
        addresses confirm: the fewest whose place the prediction gets wrong."""
        native = self.native(build)
        ours = [n for n in order if n in native]
        keep = rising([native[n] for n in ours])
        return {n for i, n in enumerate(ours) if i not in keep}

    def fit(self, build: str, order: list[str], name: str) -> str:
        if name not in self.native(build):
            return ""
        cache = self._misplaced_cache.setdefault(build, {})
        token = tuple(order)
        if token not in cache:
            cache.clear()
            cache[token] = self.misplaced(build, order)
        return "differs" if name in cache[token] else "fits"

    def expanded_everywhere(self) -> dict[str, tuple]:
        """{name key: key of its first /Od caller} for the file-static and
        inline bodies written here that the /O2 object no longer holds:
        Complete expanded every call."""
        if not self.rt:
            return {}
        kept = {name_key(b.name) for b in self.rt}
        callers: dict[str, tuple] = {}
        for b in self.od:
            for r in b.refs:
                k = name_key(r)
                callers[k] = min(callers.get(k, self.keys[b.name]), self.keys[b.name])
        return {name_key(b.name): callers[name_key(b.name)] for b in self.od
                if b.linkage in ("static", "inline") and self.written(b, self.keys)
                and name_key(b.name) not in kept and name_key(b.name) in callers}

    @staticmethod
    def first_users(bodies: list[Body], order: list[str]) -> dict[str, str]:
        by_name = {name_key(b.name): b for b in bodies}
        out = {}
        for n in order:
            for r in by_name[n].refs:
                out.setdefault(name_key(r), n)
        return out

    def placements(self) -> list[Placement]:
        sod_order = [name_key(b.name) for b in self.od]
        rt_order = [name_key(b.name) for b in self.rt]
        sod_users = self.first_users(self.od, sod_order)
        rt_users = self.first_users(self.rt, rt_order)
        pred_sod = self.predicted("sod")
        pred_rt = self.predicted("complete") if self.rt else []
        qualified = {name_key(b.name): b.qualified for b in self.od}
        rows = []
        for b in self.od:
            if not self.written(b, self.keys):
                continue
            k = name_key(b.name)
            c = self.claims.get(b.line)
            dc_line = c.dc_line if c and (not c.dc_file or c.dc_file == self.source.name.lower()) else None
            rows.append(Placement(
                k, b.qualified, self.kind(b, self.keys), b.line,
                dc_line=dc_line, mac=c.mac if c else None,
                sod=self.sod.get(k), complete=self.complete.get(k),
                sod_user=qualified.get(sod_users.get(k, ""), sod_users.get(k, "")),
                complete_user=qualified.get(rt_users.get(k, ""), rt_users.get(k, "")),
                sod_fit=self.fit("sod", pred_sod, k),
                complete_fit=self.fit("complete", pred_rt, k) if self.rt else ""))
        rows.sort(key=lambda r: r.line)
        mark_out_of_order(rows, "dc_line", "dc_fit")
        mark_out_of_order(rows, "mac", "mac_fit")
        return rows

    def try_place(self, row: Placement, before: Placement | None, after: Placement | None):
        """Agreement of both builds before and after moving `row` next to
        `before` (ahead of it) or `after` (behind it)."""
        anchor = before or after
        rank, line, _ = self.keys[[b.name for b in self.od if name_key(b.name) == anchor.name][0]]
        key = (rank, line - 0.5, 0) if before else (rank, line + 0.5, 0)
        out = {}
        for build in ("sod", "complete"):
            if build == "complete" and not self.rt:
                continue
            now = self.agreement(build, self.predicted(build))
            moved = self.agreement(build, self.predicted(build, {row.name: key}))
            out[build] = (now, moved)
        return out


def mark_out_of_order(rows: list[Placement], attribute: str, verdict: str) -> None:
    """Mark rows whose `attribute` (a Dreamcast line or a Mac offset) stands
    outside one longest increasing run over the source order."""
    claimed = [r for r in rows if getattr(r, attribute) is not None]
    keep = rising([getattr(r, attribute) for r in claimed])
    for i, r in enumerate(claimed):
        setattr(r, verdict, "in order" if i in keep else "out of order")


def dc_slot(rows: list[Placement], row: Placement):
    """The definitions a Dreamcast-ordered file puts `row` between: the
    in-order neighbours with the nearest lower and higher Dreamcast line."""
    ordered = [r for r in rows if r.dc_fit == "in order" and r is not row]
    lower = [r for r in ordered if r.dc_line < row.dc_line]
    higher = [r for r in ordered if r.dc_line > row.dc_line]
    return (lower[-1] if lower else None), (higher[0] if higher else None)


def dreamcast_keys(order: UnitOrder, rows: list[Placement]) -> dict[str, tuple]:
    """Keys that put each out-of-order definition at its Dreamcast place:
    ahead of the in-order definition with the next higher Dreamcast line
    (behind the last one when none is higher), several in one gap in
    Dreamcast order."""
    by_name = {name_key(b.name): b.name for b in order.od}
    out = {}
    for r in rows:
        if r.dc_fit != "out of order":
            continue
        lower, higher = dc_slot(rows, r)
        anchor = higher or lower
        if anchor is None:
            continue
        rank, line, _ = order.keys[by_name[anchor.name]]
        offset = r.dc_line * 1e-6
        out[r.name] = (rank, line - 0.5 + offset, 0) if higher else (rank, line + 0.5 + offset, 0)
    return out


def misplaced_count(order: UnitOrder, overrides: dict) -> dict[str, int]:
    return {build: len(order.misplaced(build, order.predicted(build, overrides)))
            for build in ("sod", "complete") if build == "sod" or order.rt}


def check(order: UnitOrder) -> tuple[list[Placement], dict]:
    """Every written definition of the unit with its evidence, the
    Dreamcast place of each definition that stands against Dreamcast's line
    order tried in both builds, and a verdict.

    The Dreamcast places are accepted together when neither build places
    more bodies wrongly than with the current source; otherwise one by one,
    in Dreamcast line order, each when it costs neither build (twice, so
    that a group can follow its first member)."""
    rows = order.placements()
    moves = dreamcast_keys(order, rows)
    base = misplaced_count(order, {})
    accepted: dict = {}
    if moves:
        together = misplaced_count(order, moves)
        if all(together[b] <= base[b] for b in base):
            accepted = dict(moves)
        else:
            # the definitions Dreamcast puts into one gap move as a group
            groups: dict = {}
            for r in rows:
                if r.name in moves:
                    lower, higher = dc_slot(rows, r)
                    groups.setdefault((id(lower), id(higher)), []).append(r.name)
            candidates = sorted(groups.values(), key=lambda g: len(g), reverse=True) \
                + [[n] for g in groups.values() if len(g) > 1 for n in g]
            current = dict(base)
            for _round in range(2):
                for group in candidates:
                    if all(n in accepted for n in group):
                        continue
                    trial = dict(accepted, **{n: moves[n] for n in group})
                    counts = misplaced_count(order, trial)
                    if all(counts[b] <= current[b] for b in current):
                        accepted, current = trial, counts
    after = misplaced_count(order, accepted)
    summary = {b: (base[b], after[b]) for b in base}
    alone = {}
    predicted = {build: order.predicted(build, accepted) for build in base}
    for r in rows:
        if r.name in moves and r.name not in accepted:
            alone[r.name] = {build: order.predicted(build, dict(accepted, **{r.name: moves[r.name]}))
                             for build in base}
    expanded = order.expanded_everywhere()
    for r in rows:
        views = alone.get(r.name, predicted)
        outcome = []
        for build, order_ in views.items():
            fit = order.fit(build, order_, r.name)
            if fit:
                outcome.append(f"{'SoD' if build == 'sod' else 'Complete'} {fit}")
        if r.name in moves and r.name in expanded and moves[r.name] > expanded[r.name]:
            # /O2 expands only a body it has read: one Complete expands at
            # every call must stay ahead of its first caller
            outcome.append("Complete differs (expanded at every call, so defined ahead of them)")
            accepted.pop(r.name, None)
        r.hypothesis = ", ".join(outcome)
        r.verdict = verdict(r, r.name in accepted)
    return rows, summary


def verdict(r: Placement, accepted: bool) -> str:
    """proven: the evidence that pins the place (Dreamcast's line, else
    Mac's offset, else an ordinary function's own retail order) agrees with
    both builds; restore: the Dreamcast place fits both builds and the
    source has it elsewhere; disagreement: a build contradicts the pinned
    place; unknown: nothing pins it (a helper whose builds only bound it)."""
    fits = "differs" not in r.hypothesis
    if r.dc_fit == "out of order":
        return "restore" if accepted and fits else "disagreement"
    # CodeWarrior keeps ordinary and file-static bodies in definition order
    # (Mac offsets rise with our order for 3,727 of 3,748 ordinary and 270
    # of 285 file-static definitions) but not inline ones (42 of 93)
    mac_pins = r.mac_fit == "in order" and r.kind != "inline"
    if r.dc_fit == "in order" or mac_pins or r.kind == "external":
        return "proven" if fits else "disagreement"
    return "unknown"


# --- the whole tree ---------------------------------------------------------------------

def game_units(root: Path = ROOT) -> list[tuple[str, Path]]:
    from homm3 import manifest
    out = []
    for u in manifest.units(root / "config/units.toml"):
        source = root / u["source"]
        if source.suffix.lower() == ".cpp" and source.is_relative_to(root / "src") \
                and (root / "build/od-build/obj" / f"{u['unit']}.obj").exists():
            out.append((u["unit"], source))
    return out


def run_checks(units: list[str] | None = None, root: Path = ROOT):
    """[(unit, source, rows, summary)] over the selected game units."""
    sod, complete = sod_addresses(root / "build/od-build/layout.tsv"), \
        complete_addresses(root / "build/gen/symbol_names.csv")
    dirs = include_dirs(root)
    out = []
    for unit, source in game_units(root):
        if units and unit not in units:
            continue
        order = UnitOrder(unit, source, root=root, dirs=dirs, sod=sod, complete=complete)
        rows, summary = check(order)
        out.append((unit, source, rows, summary, order))
    return out


def model_accuracy(order: UnitOrder) -> dict[str, tuple[int, int]]:
    """Successor agreement of the model's prediction with our own objects,
    over the bodies written in the unit's source file."""
    out = {}
    for build, bodies, keys in (("sod", order.od, order.keys), ("complete", order.rt, order.rkeys)):
        if not bodies:
            continue
        actual = [name_key(b.name) for b in bodies]
        local = {name_key(b.name) for b in bodies if order.written(b, keys)
                 or (b.file == order.own and keys[b.name][0] < TEMPLATE_BATCH)}
        position = {n: i for i, n in enumerate(actual) if n in local}
        out[build] = successors([n for n in order.predicted(build) if n in local], position)
    return out


# --- the evidence document --------------------------------------------------------------

DOC = ROOT / "docs/reference/placement-evidence.md"
NOTES = ROOT / "config/source/placement-notes.tsv"
MARKER = "<!-- Generated by `homm3 order doc` below this line; edit the notes in config/source/placement-notes.tsv. -->"
KIND_NAMES = {"external": "ordinary", "static": "file-static", "inline": "inline"}
#: header and inline bodies `homm3 source-ownership` finds against Dreamcast's
#: line order (written by the build's ownership gate; leads, not failures)
LEADS = ROOT / "build/reconciliation/dc-order-leads.tsv"


def read_order_leads(path: Path = LEADS) -> list[dict]:
    if not path.exists():
        return []
    with path.open() as fh:
        return list(csv.DictReader(fh, delimiter="\t"))


def read_notes(path: Path = NOTES) -> dict[tuple[str, str], tuple[str, str]]:
    """{(file, qualified name): (verdict, note)}: reviewed decisions the
    checker cannot see (a restoring commit, an ICF fold, a version change)."""
    out = {}
    if path.exists():
        with path.open() as fh:
            rows = (line for line in fh if not line.startswith("#"))
            for row in csv.DictReader(rows, delimiter="\t"):
                out[(row["file"], row["function"])] = (row["verdict"], row["note"])
    return out


def _address(value: int | None, user: str) -> str:
    if value is None:
        return "-"
    return f"`{value:#x}`" + (f" after {_cell(user)}" if user else "")


def _cell(text: str) -> str:
    return text.replace("|", "\\|").replace("`", "'")


def _row(file: str, r: Placement) -> str:
    dc = f"{r.dc_line}" + ("" if r.dc_fit != "out of order" else " (out of order)") \
        if r.dc_line is not None else "-"
    mac = f"`{r.mac:#x}`" + (" (out of order)" if r.mac_fit == "out of order" else "") \
        if r.mac is not None else "-"
    fits = r.hypothesis or "no Windows address"
    return (f"| {_cell(r.qualified or r.name)} | {KIND_NAMES.get(r.kind, r.kind)} | {r.line} | {dc} | {mac} "
            f"| {_address(r.sod, r.sod_user)} | {_address(r.complete, r.complete_user)} "
            f"| {fits} | **{r.verdict}**{(': ' + _cell(r.note)) if r.note else ''} |")


HEADER = ("| function | kind | line | Dreamcast line | Mac offset | SoD 3.1 (first user) "
          "| Complete VA (first user) | model at the pinned place | verdict |\n"
          "|---|---|---:|---:|---:|---|---|---|---|")


LEADS_HEADER = ("| file | function | line | Dreamcast line | follows (Dreamcast line) | verdict |\n"
                "|---|---|---:|---:|---|---|")


def render_leads(leads, notes) -> list[str]:
    """The ownership gate's Dreamcast-order leads for header and inline
    bodies, which the per-unit tables above do not cover."""
    out = ["", "## Header and inline bodies against Dreamcast's line order", "",
           "`homm3 source-ownership` (the build's ownership gate) lists each header or "
           "inline body that stands behind a body Dreamcast's lines put after it, unless "
           "config/source/order_placements.tsv reviews the pair. A lead, not a failure: "
           "Dreamcast is an older build, and a move needs SoD 3.1 and Complete to agree. "
           "The verdict comes from config/source/placement-notes.tsv; `open` has none yet.", ""]
    if not leads:
        return out + ["None in the last build (build/reconciliation/dc-order-leads.tsv)."]
    out.append(LEADS_HEADER)
    for lead in leads:
        verdict, note = notes.get((lead["file"], lead["function"]), ("open", ""))
        out.append(f"| {lead['file']} | {_cell(lead['function'])} | {lead['line']} "
                   f"| {lead['dc_line']} | {_cell(lead['preceding'])} ({lead['preceding_dc_line']}) "
                   f"| **{verdict}**{(': ' + _cell(note)) if note else ''} |")
    return out


def render(results, notes, leads=()) -> str:
    """The generated part of placement-evidence.md."""
    files = []
    summary = []
    counts: dict[str, int] = {}
    for unit, source, rows, _summary in results:
        relative = Path(source).relative_to(ROOT).as_posix() if Path(source).is_absolute() else str(source)
        shown = []
        for r in rows:
            note = notes.get((relative, r.qualified))
            if note:
                r.verdict, r.note = note
            if r.kind in ("static", "inline") or r.verdict != "proven" or note:
                shown.append(r)
                counts[r.verdict] = counts.get(r.verdict, 0) + 1
            if r.verdict in ("disagreement", "unknown"):
                summary.append((relative, r))
        if shown:
            files.append((relative, shown))
    out = [MARKER, "", "## Summary", ""]
    out.append(", ".join(f"{n} {v}" for v, n in sorted(counts.items())) + " rows.")
    out += ["", "### Disagreements", "", HEADER.replace("| function |", "| file | function |", 1)
            .replace("|---|", "|---|---|", 1)]
    out += [f"| {f} " + _row(f, r) for f, r in summary if r.verdict == "disagreement"]
    out += ["", "### Unknown", "", HEADER.replace("| function |", "| file | function |", 1)
            .replace("|---|", "|---|---|", 1)]
    out += [f"| {f} " + _row(f, r) for f, r in summary if r.verdict == "unknown"]
    out += render_leads(leads, notes)
    out += ["", "## By file", ""]
    for relative, shown in files:
        out += [f"### {relative}", "", HEADER]
        out += [_row(relative, r) for r in shown]
        out.append("")
    return "\n".join(out) + "\n"


def write_doc(results, path: Path = DOC) -> None:
    head = path.read_text().split(MARKER)[0] if path.exists() else "# Placement evidence\n\n"
    path.write_text(head + render(results, read_notes(), read_order_leads()))


# --- command line -----------------------------------------------------------------------

def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(prog="homm3 order", description=__doc__.split("\n")[0])
    sub = ap.add_subparsers(dest="command", required=True)
    for name in ("check", "model", "doc"):
        p = sub.add_parser(name)
        p.add_argument("units", nargs="*")
        if name == "check":
            p.add_argument("--all", action="store_true", help="every row, not only the unsettled")
            p.add_argument("--tsv", type=Path)
    args = ap.parse_args(argv)
    results = run_checks(args.units or None)
    if args.command == "model":
        total = {"sod": [0, 0], "complete": [0, 0]}
        for unit, _source, _rows, _summary, order in results:
            accuracy = model_accuracy(order)
            for build, (agree, compared) in accuracy.items():
                total[build][0] += agree
                total[build][1] += compared
            line = "  ".join(f"{b} {a}/{c}" for b, (a, c) in accuracy.items())
            if any(a != c for a, c in accuracy.values()):
                print(f"{unit:28} {line}")
        print("total: " + "  ".join(f"{b} {a}/{c}" for b, (a, c) in total.items())
              + " successor pairs of each unit's own definitions reproduced")
        return 0
    if args.command == "doc":
        write_doc([(u, s, rows, summary) for u, s, rows, summary, _o in results])
        print(f"wrote {DOC.relative_to(ROOT)}")
        return 0
    writer = csv.writer(args.tsv.open("w"), delimiter="\t") if args.tsv else None
    if writer:
        writer.writerow(["unit", "function", "kind", "line", "dc_line", "dc_fit", "mac", "mac_fit",
                         "sod", "sod_user", "complete", "complete_user", "model", "verdict"])
    for unit, source, rows, summary, _order in results:
        shown = [r for r in rows if args.all or r.verdict not in ("proven",)]
        if shown:
            print(f"== {unit} (misplaced bodies now -> at the Dreamcast places: "
                  + ", ".join(f"{b} {a}->{c}" for b, (a, c) in summary.items()) + ")")
        for r in shown:
            print(f"  {r.verdict:12} {r.kind:8} line {r.line:5} DC {r.dc_line or '-'!s:>5} "
                  f"{r.qualified or r.name}  [{r.hypothesis or 'no Windows address'}]")
            if writer:
                writer.writerow([unit, r.qualified or r.name, r.kind, r.line, r.dc_line or "", r.dc_fit,
                                 f"{r.mac:#x}" if r.mac is not None else "", r.mac_fit,
                                 f"{r.sod:#x}" if r.sod else "", r.sod_user,
                                 f"{r.complete:#x}" if r.complete else "", r.complete_user,
                                 r.hypothesis, r.verdict])
    return 0


if __name__ == "__main__":
    sys.exit(main())

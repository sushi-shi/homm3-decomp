"""homm3.verify.link_diff - how far the candidate link is from retail.

    homm3 verify link-diff            # compare build/exe/HEROES3.candidate.EXE
    homm3 --image h3maped verify link-diff   # an editor's candidate (build/<image>/exe)
    homm3 verify link-diff --update   # bank the current counts as the ceiling
    homm3 verify link-diff --detail code-exact   # list one region's findings

Every image with a retail link line (homm3.build.link.retail_line) is
compared with its own retail executable; the tables below are the selected
image's (config/retail/<image>/, config/link_*.<image>.tsv).

The comparison target is retail with the post-link edits of
config/retail/post-link-edits.tsv reverted to the bytes LINK wrote (the
same-timestamp Collector's Edition link). Each edit row is checked against
the retail bytes first; a row that no longer describes retail fails. An
image without that table has no post-link edits.

While non-exact functions still change size, every later address of the
candidate differs from retail, so a byte-for-byte file comparison says
nothing about the link itself. The gated regions therefore compare
contribution by contribution:

  headers     header bytes before the first section (raw; layout fields
              such as section sizes differ until the code sizes agree)
  rich        |count difference| summed over the Rich header @comp.ids
  imports     the import table read semantically: DLL order and spelling,
              each DLL's thunk names in IAT order, hints and descriptor
              timestamps, after the import-* edit rules
  code-exact  differing bytes of every placed code contribution that the
              ledger scores 100 (or a library member), each compared at
              its own retail address; a relocated field compares the
              retail address of the candidate's target contribution
  code-order  places where the candidate's code order steps backwards in
              retail order (each is one run break)
  code-unplaced  candidate code bytes with no retail identity (an ICF
                 fold is placed through any folded name)
  code-absent    retail game/library code bytes no candidate contribution
                 covers
  data        the same contribution compare over initialized data
  data-unplaced  candidate initialized data with no retail identity
  bss-conflicts  references to one uninitialized symbol (`.bss`, COMMON)
                 that reach different retail addresses: uninitialized data
                 has no bytes, so it counts here and nowhere else
  bss-misplaced  placed `.bss` symbols whose retail address is not their
                 section's retail base plus their offset: VC6 laid that
                 object's statics out in another order or size, or the
                 symbol is another object's (homm3 verify bss-order says
                 how VC6 orders them and lists one object)
  untranslated   relocated fields of placed contributions whose target is
                 linked but has no retail identity (it is unplaced code or
                 data): four bytes each that are neither equal nor different
                 until the target is placed
  rsrc        resource bytes (raw, relative to the section)
  data-absent    nonzero retail .rdata/.data bytes that no placed
                 contribution covers and the candidate holds nowhere
                 outside its own contributions (address fields left open;
                 the import and CRT initializer tables excluded): data
                 retail has and the link does not emit
  padding     fill between two contributions that are neighbours in both
              images, retail's (when it is fill) against the candidate's
  size, section-sizes, bss-size  the file size difference, the summed
              VirtualSize and SizeOfRawData differences, and the difference
              of `.data`'s uninitialized tail (`layout_sizes`): gated for
              the images in IMAGE_GATED, informational for the others

Informational only: three figures about the functions the ledger scores
below 100 (and their exception funclets). `code-nonexact-size` is the retail
bytes that sit in them. `code-nonexact` compares each one position by
position at its retail address, byte i against byte i over the candidate
section's size, a relocated field by its target: one instruction more or
fewer makes every byte behind it differ, and a candidate function longer than
retail's is read against what follows retail's. `code-nonexact-aligned` is
what differs once the two functions are aligned instruction by instruction
(`aligned_difference`): the bytes of instructions without a counterpart and
the differing bytes of the aligned ones. The function scores are the same
kind of alignment computed on the objects, in instructions and with partial
credit; this one is computed on the linked candidate at retail's addresses,
in bytes, so a relocated field is checked against retail's layout as well.
Also informational: `data-order` and `data-spacing` (`data_layout`: the
placed initialized data in the candidate's order, where `data` compares each
contribution at its retail address and so cannot see two contributions
emitted in the other order or the padding between them), `imports-pull` of
`imports-pull-of` (the named imports
that stand in retail's load order, read from the hint/name records: the IAT
slots `imports` compares are LINK's unstable sort of the whole load
sequence, so they only agree once all of it does), `raw-<section>`/`size` (the plain file
comparison, which becomes meaningful once the layout agrees),
`initializers` (entries of the CRT's C++ initializer table that have no
counterpart in the other image; `--detail initializers` lists them per
unit and `--detail initializer-list` one by one).

How a contribution gets its retail address, in this order:

  1. a name: a source claim, an image's placement, a reviewed runtime or
     zlib row, the fold-mates of an ICF-folded copy (`contributions`); an
     import thunk is a contribution too, named by its `thunk` row
     (`import_thunks`);
  2. the initializer tables, for an image object's `_$E<n>`
     (`pair_initializers`);
  3. the layout of retail's own object, for a toolchain library member's
     sections beside a placed one (`place_siblings`), and the exception
     structure (prologue, handler stub, FuncInfo) for the funclets and
     tables of a function whose own bytes differ (`place_handlers`), and
     its `atexit` registrations for the cleanup stubs of its local statics
     (`place_cleanups`);
  4. a reference: a relocated field of a placed contribution whose bytes
     agree with retail names a symbol, and the retail field says where
     that symbol is. Same object: `propagate`; another object:
     `place_referenced`; uninitialized data, symbol by symbol:
     `place_uninitialized`;
  5. the layout, for initialized data that nothing placed names: the
     candidate's chain of contributions between two placed ones, replayed
     from the first one's retail address, must arrive at the second one's
     (`place_between`);
  6. the bytes, for a string literal nothing placed names: bytes held at
     one candidate address and exactly once in retail's output section
     (`place_literals`, before passes 3 to 5 repeat).

Passes 3 to 5 repeat until nothing moves. A field is always read through
the symbol it names and its addend, never through the address the sum
reaches: `table + size` reaches whatever follows the table and `table - 4`
whatever precedes it, in each image's own layout.

A unit's dynamic initializers (`_$E<n>`) carry no claim: VC6 numbers them
per compiland, and a header's statics give every including unit its own.
They are placed through the initializer tables of the two images
(`pair_initializers`), so a unit that runs more or fewer of them than its
retail object shows up by name. Retail runs ten `terrain.h` mask
initializers at the start of each including object and one
`std::ctype<wchar_t>::id` guard at the end of each object that reaches
`<string>` (docs/vc6/runtime-link.md).

config/link_diff.tsv holds the highest count each gated region may have;
a rise, or a gated region without a banked ceiling, fails.

code-unplaced is also gated row by row: config/link_unplaced.tsv names
every unplaced contribution (initializers per unit, ICF groups by their
lowest name) with its bytes and the reason it has no retail identity, so
the region cannot grow without an explained ledger entry. An ICF-folded
copy takes the retail identity of its fold-mates, since which copy LINK
keeps moves with unrelated inputs.
"""
from __future__ import annotations

import argparse
import bisect
import re
import struct
import sys
from collections import Counter, defaultdict
from dataclasses import dataclass, field
from pathlib import Path

from homm3.build.link import candidate as _candidate
from homm3.core import common
from homm3.core.images import path as _image_path
from homm3.core.post_link import (EDITS, Edits, link_view, linked_view,  # noqa: F401
                                  read_edits)

ROOT = common.HOMM3_DIR
CEILING = ROOT / _image_path("config/link_diff.tsv")
UNPLACED = ROOT / _image_path("config/link_unplaced.tsv")
CANDIDATE = ROOT / _candidate()
#: Regions that fail `homm3 build` when they rise: they measure the link's
#: own inputs (flags, libraries, objects read, resources) and do not move
#: with matching work elsewhere.
GATED = ("headers", "rich", "imports", "rsrc")
#: Regions banked beside them and reported, but not yet gated: they compare
#: code and data contributions, which still move when non-exact functions
#: or header COMDAT emission change. Each joins GATED once it reaches 0.
TRACKED = ("code-exact", "code-order", "code-unplaced", "code-absent", "data",
           "data-unplaced", "bss-conflicts", "bss-misplaced", "untranslated",
           "data-absent", "padding")
#: The file's own layout figures (`layout_sizes`), gated for an image once
#: they are meaningful there (its candidate has retail's file size);
#: informational for the others.
LAYOUT = ("size", "section-sizes", "bss-size")
IMAGE_GATED = {"h3ccmped": LAYOUT}


def gated(image: str | None = None) -> tuple[str, ...]:
    """The regions `homm3 build` fails on for `image` (the selected one)."""
    import os
    from homm3.core.images import DEFAULT_IMAGE, IMAGE_ENV
    key = image or os.environ.get(IMAGE_ENV, DEFAULT_IMAGE)
    return GATED + IMAGE_GATED.get(key, ())

_EXECUTE = 0x20000000
_CODE = 0x20
_INITIALIZED = 0x40
_UNINITIALIZED = 0x80
_REL_DIR32, _REL_REL32 = 6, 0x14


# ------------------------------------------------------------------- PE ---

@dataclass
class Pe:
    data: bytes
    base: int
    sections: list[tuple[str, int, int, int, int]]   # name, rva, vsize, raw, rawsize

    @classmethod
    def read(cls, data: bytes) -> "Pe":
        pe = struct.unpack_from("<I", data, 0x3C)[0]
        count = struct.unpack_from("<H", data, pe + 6)[0]
        optional = struct.unpack_from("<H", data, pe + 20)[0]
        base = struct.unpack_from("<I", data, pe + 24 + 28)[0]
        rows = []
        for i in range(count):
            at = pe + 24 + optional + 40 * i
            name = data[at:at + 8].rstrip(b"\0").decode("latin-1")
            vsize, rva, rawsize, raw = struct.unpack_from("<IIII", data, at + 8)
            rows.append((name, rva, vsize, raw, rawsize))
        return cls(data, base, rows)

    @property
    def header(self) -> int:
        return struct.unpack_from("<I", self.data, 0x3C)[0]

    def directory(self, index: int) -> tuple[int, int]:
        return struct.unpack_from("<II", self.data, self.header + 24 + 96 + 8 * index)

    def offset(self, rva: int) -> int | None:
        for _name, start, vsize, raw, rawsize in self.sections:
            if start <= rva < start + max(vsize, rawsize):
                return raw + rva - start if rva - start < rawsize else None
        return rva if rva < self.sections[0][3] else None

    def read_at(self, rva: int, size: int) -> bytes | None:
        at = self.offset(rva)
        return None if at is None else self.data[at:at + size]

    def inside(self, rva: int) -> bool:
        """Whether `rva` lies in the image (headers and sections, with their
        uninitialized tails), i.e. may be the address of something linked."""
        return 0 <= rva < max(start + max(vsize, rawsize)
                              for _name, start, vsize, _raw, rawsize in self.sections)

    def section(self, name: str):
        return next((s for s in self.sections if s[0] == name), None)

    def code_bytes(self, rva: int, size: int) -> bytes:
        return self.read_at(rva, size) or b""


# ---------------------------------------------------------------- edits ---

# The table (EDITS), its reader and LINK's view live in homm3.core.post_link,
# beside the code view the delinker carves from and the step that makes the
# shipped image out of LINK's.


# --------------------------------------------------------------- regions ---

def _differing(a: bytes, b: bytes) -> int:
    n = min(len(a), len(b))
    return sum(1 for i in range(n) if a[i] != b[i]) + abs(len(a) - len(b))


def _layout_fields(pe: Pe) -> set[int]:
    """Offsets from the PE signature of the header fields whose values follow
    the section layout: the optional header's sizes, entry point, bases and
    image size, the data directories of linker-built tables, and each
    section header's sizes and positions."""
    at = 24
    fields = [(at + 4, 12), (at + 16, 12), (at + 56, 4)]
    for index in (1, 2, 12):                                    # imports, resources, IAT
        fields.append((at + 96 + 8 * index, 8))
    optional = struct.unpack_from("<H", pe.data, pe.header + 20)[0]
    for index in range(len(pe.sections)):
        fields.append((24 + optional + 40 * index + 8, 16))
    return {offset + i for offset, size in fields for i in range(size)}


def header_difference(expected: Pe, candidate: Pe) -> tuple[int, int]:
    """(differing header bytes, of which follow the layout). The DOS header
    and stub compare in place; the PE headers compare from each image's own
    PE signature, since `e_lfanew` follows the Rich header's length, which
    `rich` compares on its own."""
    first = min(raw for _n, _r, _v, raw, size in expected.sections if size)
    differing = sum(1 for i in range(0x40) if i not in range(0x3C, 0x40)
                    and expected.data[i] != candidate.data[i])
    stub = range(0x40, 0x80)
    differing += sum(1 for i in stub if expected.data[i] != candidate.data[i])
    layout = _layout_fields(expected)
    layout_differing = 0
    a, b = expected.header, candidate.header
    for k in range(first - max(a, b)):
        if expected.data[a + k] == candidate.data[b + k]:
            continue
        if k in layout:
            layout_differing += 1
        else:
            differing += 1
    return differing, layout_differing


def raw_regions(expected: Pe, candidate: Pe) -> dict[str, int]:
    """Plain file comparison over the retail section layout."""
    first = min(raw for _n, _r, _v, raw, size in expected.sections if size)
    headers, layout = header_difference(expected, candidate)
    counts = {"size": abs(len(expected.data) - len(candidate.data)),
              "headers": headers, "header-layout": layout}
    end = first
    for name, _rva, _vsize, raw, size in expected.sections:
        counts[f"raw-{name}"] = _differing(expected.data[raw:raw + size],
                                           candidate.data[raw:raw + size])
        end = max(end, raw + size)
    counts["raw-overlay"] = _differing(expected.data[end:], candidate.data[end:])
    return counts


#: State rows of the file comparison (`file_segments`) start with this.
FILE_PREFIX = "file:"


def _file_ranges(pe: Pe, ranges: list[tuple[int, int]]) -> list[tuple[int, int]]:
    """RVA ranges as [start, end) file offsets (the file-backed part only)."""
    out = []
    for lo, hi in ranges:
        for _name, rva, _vsize, raw, rawsize in pe.sections:
            a, b = max(lo, rva), min(hi, rva + rawsize)
            if a < b:
                out.append((raw + a - rva, raw + b - rva))
    return out


def _import_ranges(pe: Pe) -> list[tuple[int, int]]:
    """RVA ranges of the import tables LINK builds: the IAT (directory 12)
    and the import directory with its lookup tables and names."""
    from homm3.verify.exe_diff import Image, import_area
    out = []
    iat = pe.directory(12)
    if iat[0]:
        out.append((iat[0], iat[0] + iat[1]))
    area = import_area(Image.read(pe.data))
    if area:
        out.append((area[0] - pe.base, area[1] - pe.base))
    return out


def file_segments(expected: Pe, candidate: Pe, measured: int = 0) -> dict[str, int]:
    """The linked file against retail's, byte for byte at the same file
    offset, per PE segment, as state rows `file:<segment>:<figure>`:
    `same` (identical bytes), `bytes` (retail bytes compared), `size` and
    `candidate` (the segment's raw size in each file), and for a section
    `vsize` and `candidate-vsize` (VirtualSize: `.data`'s includes `.bss`).
    Segments: the headers, every retail section in file order (the import
    tables LINK merges into another section counted apart as `.idata`), any
    overlay, and `file`, the whole file. `measured`: the candidate's date
    (YYYYMMDD)."""
    a, b = expected.data, candidate.data
    out: dict[str, int] = {f"{FILE_PREFIX}measured": measured}

    def same(ranges) -> int:
        return sum(1 for lo, hi in ranges for i in range(lo, hi) if i < len(b) and a[i] == b[i])

    def add(name, ranges, size, candidate_size, vsizes=None):
        out[f"{FILE_PREFIX}{name}:same"] = same(ranges)
        out[f"{FILE_PREFIX}{name}:bytes"] = sum(hi - lo for lo, hi in ranges)
        out[f"{FILE_PREFIX}{name}:size"] = size
        out[f"{FILE_PREFIX}{name}:candidate"] = candidate_size
        if vsizes:
            out[f"{FILE_PREFIX}{name}:vsize"], out[f"{FILE_PREFIX}{name}:candidate-vsize"] = vsizes

    first = min(raw for _n, _r, _v, raw, size in expected.sections if size)
    cfirst = min((raw for _n, _r, _v, raw, size in candidate.sections if size), default=0)
    add("headers", [(0, first)], first, cfirst)
    imports = sorted(_file_ranges(expected, _import_ranges(expected)))
    cimports = _file_ranges(candidate, _import_ranges(candidate))
    end = first
    for name, _rva, vsize, raw, rawsize in expected.sections:
        twin = candidate.section(name)
        ranges, at = [], raw
        if name != ".idata":
            for lo, hi in imports:
                if raw <= lo < raw + rawsize:
                    ranges.append((at, lo))
                    at = hi
        ranges.append((at, raw + rawsize))
        add(name, [r for r in ranges if r[0] < r[1]], rawsize, twin[4] if twin else 0,
            (vsize, twin[2] if twin else 0))
        end = max(end, raw + rawsize)
    if imports and expected.section(".idata") is None:
        add(".idata", imports, sum(hi - lo for lo, hi in imports),
            sum(hi - lo for lo, hi in cimports))
    cend = max((raw + size for _n, _r, _v, raw, size in candidate.sections), default=0)
    if len(a) > end or len(b) > cend:
        add("overlay", [(end, len(a))], len(a) - end, len(b) - cend)
    add("file", [(0, len(a))], len(a), len(b))
    return out


def file_figures(state: dict[str, int]) -> list[dict]:
    """The `file_segments` rows of a state, one dict per segment in order:
    name, same, bytes, size, candidate, and vsize/candidate-vsize if any."""
    rows: dict[str, dict] = {}
    for key, value in state.items():
        if not key.startswith(FILE_PREFIX) or key.count(":") < 2:
            continue
        name, figure = key[len(FILE_PREFIX):].rsplit(":", 1)
        rows.setdefault(name, {"name": name})[figure] = value
    return list(rows.values())


def rich_entries(data: bytes) -> Counter:
    end = data.find(b"Rich", 0, 0x400)
    if end < 0:
        return Counter()
    key = struct.unpack_from("<I", data, end + 4)[0]
    start = data.find(struct.pack("<I", 0x536E6144 ^ key), 0, end)
    out = Counter()
    for at in range(start + 16, end, 8):
        comp, count = struct.unpack_from("<II", data, at)
        out[comp ^ key] = count ^ key
    return out


def rich_difference(expected: bytes, candidate: bytes) -> tuple[int, list[str]]:
    a, b = rich_entries(expected), rich_entries(candidate)
    rows = []
    for comp in sorted(set(a) | set(b)):
        if a[comp] != b[comp]:
            rows.append(f"@comp.id {comp >> 16}/{comp & 0xffff}: retail {a[comp]}, "
                        f"candidate {b[comp]}")
    return sum(abs(a[c] - b[c]) for c in set(a) | set(b)), rows


@dataclass
class Import:
    dll: str
    timestamp: int
    thunks: list[tuple[object, int, int]]   # (name or ordinal, hint, IAT rva)
    #: each thunk's hint/name record RVA (None for an ordinal), in IAT order
    records: list[int | None] = field(default_factory=list)


def import_table(pe: Pe) -> list[Import]:
    rva, _size = pe.directory(1)
    out = []
    while True:
        lookup, stamp, _chain, name, iat = struct.unpack("<5I", pe.read_at(rva, 20))
        if not name:
            return out
        raw = pe.read_at(name, 64)
        dll = raw[:raw.index(b"\0")].decode("latin-1")
        thunks, records = [], []
        table = lookup or iat
        slot = iat
        while True:
            entry = struct.unpack("<I", pe.read_at(table, 4))[0]
            if not entry:
                break
            if entry & 0x80000000:
                thunks.append((entry & 0xFFFF, -1, slot))
                records.append(None)
            else:
                record = pe.read_at(entry, 256)
                hint = struct.unpack_from("<H", record)[0]
                thunks.append((record[2:record.index(b"\0", 2)].decode("latin-1"), hint, slot))
                records.append(entry)
            table += 4
            slot += 4
        out.append(Import(dll, stamp, thunks, records))
        rva += 20


def import_difference(expected: Pe, candidate: Pe, edits: Edits) -> tuple[int, list[str]]:
    """Mismatches between the import tables: one per differing DLL position,
    thunk position, hint or descriptor timestamp, after the edit rules."""
    want, got = import_table(expected), import_table(candidate)
    rows = []
    for index in range(max(len(want), len(got))):
        a = want[index] if index < len(want) else None
        b = got[index] if index < len(got) else None
        if a is None or b is None:
            rows.append(f"descriptor {index}: retail {a and a.dll}, candidate {b and b.dll}")
            continue
        spelled = edits.dll_names.get(b.dll.lower(), b.dll)
        if a.dll != spelled:
            rows.append(f"descriptor {index}: retail {a.dll}, candidate {b.dll}")
        stamp = edits.timestamp if edits.timestamp is not None else 0
        if a.timestamp != stamp or b.timestamp != 0:
            rows.append(f"{a.dll}: descriptor timestamp {b.timestamp:#x}")
        zero = a.dll.lower() in edits.zero_hints or spelled.lower() in edits.zero_hints
        for slot in range(max(len(a.thunks), len(b.thunks))):
            x = a.thunks[slot] if slot < len(a.thunks) else None
            y = b.thunks[slot] if slot < len(b.thunks) else None
            if x is None or y is None or x[0] != y[0]:
                rows.append(f"{a.dll}[{slot}]: retail {x and x[0]}, candidate {y and y[0]}")
            elif not zero and x[1] != y[1]:
                rows.append(f"{a.dll}[{slot}] {x[0]}: hint {y[1]}, retail {x[1]}")
    return len(rows), rows


def _matching_pairs(same: list[list[bool]]) -> list[tuple[int, int]]:
    """Pair as many compatible positions as possible, in order on both sides."""
    n, m = len(same), len(same[0]) if same else 0
    best = [[0] * (m + 1) for _ in range(n + 1)]
    for a in range(n - 1, -1, -1):
        for b in range(m - 1, -1, -1):
            best[a][b] = (best[a + 1][b + 1] + 1 if same[a][b]
                          else max(best[a + 1][b], best[a][b + 1]))
    matches = []
    a = b = 0
    while a < n and b < m:
        if same[a][b] and best[a][b] == best[a + 1][b + 1] + 1:
            matches.append((a, b))
            a += 1
            b += 1
        elif best[a + 1][b] >= best[a][b + 1]:
            a += 1
        else:
            b += 1
    return matches


def pull_order(imports: list[Import], edits: Edits | None = None) -> list[tuple[str, str]]:
    """The imports by name in the order LINK loaded them: the order of their
    hint/name records (`.idata$6` is laid out in load order), each as
    (DLL as retail spells it, lower case; name)."""
    spell = (lambda dll: edits.dll_names.get(dll.lower(), dll)) if edits else (lambda dll: dll)
    named = [(record, spell(entry.dll).lower(), thunk[0])
             for entry in imports for thunk, record in zip(entry.thunks, entry.records)
             if record is not None]
    return [(dll, name) for _record, dll, name in sorted(named)]


def pull_order_difference(expected: Pe, candidate: Pe,
                          edits: Edits) -> tuple[int, int, list[str]]:
    """(imports in retail's pull order, retail's named imports, rows).

    The IAT slot order the `imports` region compares is LINK's unstable
    qsort over the whole load sequence (dropped imports included,
    docs/reference/link-layout.md), so one import loaded elsewhere moves
    slots in every DLL. The load order itself is what the objects and the
    link line decide: this counts the imports that stand in retail's order
    (the longest common subsequence) and lists the stretches that do not."""
    want = pull_order(import_table(expected), edits)
    got = pull_order(import_table(candidate), edits)
    matches = _matching_pairs([[left == right for right in got] for left in want])
    rows = []
    left = right = 0
    for i, j in [*matches, (len(want), len(got))]:
        if i != left or j != right:
            rows.append(f"retail #{left} {want[left:i]}, candidate #{right} {got[right:j]}")
        left, right = i + 1, j + 1
    return len(matches), len(want), rows


# ------------------------------------------------------------ identities ---

@dataclass
class MapSymbol:
    va: int
    name: str
    tag: str          # object or lib:member as the map prints it
    static: bool


def read_map(path: Path) -> list[MapSymbol]:
    rows, mode = [], None
    pattern = re.compile(r"\s*[0-9a-f]{4}:[0-9a-f]{8}\s+(\S.*?)\s+([0-9a-f]{8})\s+(?:f\s+)?(?:i\s+)?(\S+)$")
    for line in path.read_text(encoding="latin-1").splitlines():
        if "Publics by Value" in line:
            mode = "public"
            continue
        if "Static symbols" in line:
            mode = "static"
            continue
        if mode is None or line.startswith(" entry point"):
            continue
        match = pattern.match(line)
        if match:
            rows.append(MapSymbol(int(match[2], 16), match[1], match[3], mode == "static"))
    return rows


def unit_of(tag: str) -> str:
    return tag.rsplit(":", 1)[-1].removesuffix(".obj").removesuffix(".OBJ")


class Identities:
    """Retail RVAs by (unit, name) and by name, from the source claims (and
    an editor image's placements of its shared units), the proven extra
    names of folded addresses, the reviewed runtime and zlib placements and
    the synth-PDB inventory's data names."""

    def __init__(self, lib_dirs: list[Path] = ()) -> None:
        from homm3.core.tsv import read as read_tsv
        from homm3.retail_labels.fragments import all_claims
        from homm3.retail_labels.providers import placements
        self.by_unit: dict[tuple[str, str], set[int]] = defaultdict(set)
        self.by_name: dict[str, set[int]] = defaultdict(set)
        #: by (unit, name with its anonymous namespace's build path dropped)
        self.by_anonymous: dict[tuple[str, str], set[int]] = defaultdict(set)

        #: the names each retail RVA is known by (two: an ICF fold, or an alias)
        self.names_at: dict[int, set[str]] = defaultdict(set)

        def add(unit: str, name: str, rva: int) -> None:
            self.by_unit[(unit, name)].add(rva)
            self.by_name[name].add(rva)
            self.names_at[rva].add(name)
            if "?%" in name:
                self.by_anonymous[(unit, anonymous_key(name))].add(rva)

        for claim in [*all_claims(), *placements()]:
            add(claim.unit, claim.name, claim.rva)
        identities = ROOT / _image_path("build/gen/address_identities.tsv")
        if identities.is_file():
            for row in read_tsv(identities)[2]:
                add(row.get("unit", ""), row["name"], int(row["rva"], 16))
        members = _archive_members(lib_dirs)
        #: the toolchain's libraries (lowercase stem): their members are
        #: retail's own objects, byte for byte
        self.runtime_libraries: set[str] = set()
        for row in read_tsv(ROOT / _image_path("config/retail/runtime-contributions.tsv"))[2]:
            if row["library"].lower().endswith(".lib"):
                self.runtime_libraries.add(row["library"].lower().removesuffix(".lib"))
            if row["symbol"] not in ("", "-"):
                member = row["member"].removesuffix(".obj")
                add(member, row["symbol"], runtime_symbol_rva(row, members))
        for row in read_tsv(ROOT / _image_path("config/retail/zlib-map.tsv"))[2]:
            add(row["unit"], row["name"], int(row["rva"], 16))
        inventory = ROOT / _image_path("build/gen/symbol_names.csv")
        if inventory.is_file():
            import csv
            lines = [l for l in inventory.read_text().splitlines() if not l.startswith("#")]
            for row in csv.DictReader(lines):
                if row["provenance"] != "working-label":
                    self.by_name[row["name"]].add(int(row["rva"], 16))

    def lookup(self, unit: str, name: str, static: bool = False) -> set[int]:
        """A static symbol is known only by its own unit's claims. A name in
        an anonymous namespace is also known by its unit's claims under any
        build path: VC6 spells the compiland's path into `?%...@@`, so an
        editor's placements say `?%C:\\Dev\\Heroes 3 Exp 2\\Editor\\...` where
        the candidate says this checkout's path."""
        found = self.by_unit.get((unit, name))
        if not found and "?%" in name:
            found = self.by_anonymous.get((unit, anonymous_key(name)))
        if found or static:
            return found or set()
        return self.by_name.get(name, set())


def anonymous_key(name: str) -> str:
    """`name` with every anonymous namespace's build path and hash dropped."""
    return _ANONYMOUS.sub("?%anon", name)


def runtime_symbol_rva(row: dict, members: dict[tuple[str, str], object]) -> int:
    """The retail RVA of a runtime-contributions row's symbol.

    A row places one archive member's COFF section by its START, and names
    the symbol retail references there. Most symbols open their section, but
    a library vtable (`??_7...`) sits 4 bytes in, behind its RTTI
    complete-object-locator pointer: `??_7logic_error@std@@6B@`'s section
    starts at 0x6455b8 and the vtable is 0x6455bc. The symbol's own offset in
    the member section (its COFF value) gives the symbol's address; a member
    the archives do not supply keeps the section start."""
    start = int(row["rva"], 16)
    obj = members.get((row["library"].lower(), row["member"].lower()))
    if obj is None or not str(row.get("section", "")).isdigit():
        return start
    number = int(row["section"])
    for symbol in obj.symbols.values():
        if symbol.name == row["symbol"] and symbol.section == number:
            return start + symbol.value
    return start


def _archive_members(lib_dirs: list[Path]) -> dict[tuple[str, str], object]:
    """{(library file name, member file name), lowercase: object} of the
    first archive of each name in `lib_dirs`."""
    from homm3.verify.library_code import archive
    out: dict[tuple[str, str], object] = {}
    seen: set[str] = set()
    for directory in lib_dirs:
        if not Path(directory).is_dir():
            continue
        for path in sorted(Path(directory).iterdir()):
            if path.suffix.lower() != ".lib" or path.name.lower() in seen:
                continue
            seen.add(path.name.lower())
            try:
                objects, _imports = archive(path)
            except (OSError, ValueError):
                continue
            for name, obj in objects.items():
                if name:
                    out[(path.name.lower(), name.lower())] = obj
    return out


# ---------------------------------------------------------- contributions ---

@dataclass
class Contribution:
    tag: str
    obj: object
    section: object
    candidate: int | None = None     # VA in the candidate
    retail: int | None = None        # RVA in retail
    name: str = ""
    mates: tuple[str, ...] = ()      # other names ICF folded onto this copy
    #: part of a function whose bytes differ from retail's (its exception
    #: funclets): what differs in it is `code-nonexact`
    nonexact: bool = False
    #: `_same_bytes` at one placement: (candidate, retail, result)
    same: tuple | None = field(default=None, repr=False, compare=False)

    @property
    def size(self) -> int:
        return self.section.raw_size

    @property
    def code(self) -> bool:
        return bool(self.section.characteristics & (_EXECUTE | _CODE))

    @property
    def uninitialized(self) -> bool:
        """A `.bss` section or a COMMON symbol: an address range, no bytes."""
        return bool(self.section.characteristics & _UNINITIALIZED)


def _objects(tags: set[str], objs_dir: Path, lib_dirs: list[Path]) -> dict[str, object]:
    from homm3.compare.canonicalize import CoffObject
    from homm3.verify.library_code import archive
    out = {}
    archives = {}
    for directory in lib_dirs:
        if directory.is_dir():
            for path in directory.iterdir():
                if path.suffix.lower() == ".lib":
                    archives.setdefault(path.stem.lower(), path)
    for tag in sorted(tags):
        if ":" in tag:
            library, member = tag.split(":", 1)
            path = archives.get(library.lower())
            if path is None:
                continue
            objects, _imports = archive(path)
            obj = objects.get(member) or next(
                (o for n, o in objects.items() if n and n.lower() == member.lower()), None)
            if obj is not None:
                out[tag] = obj
        else:
            path = objs_dir / tag
            if path.is_file():
                out[tag] = CoffObject(path.read_bytes())
    return out


def _linked(section) -> bool:
    flags = section.characteristics
    return not (flags & _UNINITIALIZED or not section.raw_size or flags & 0x800
                or section.name.startswith((".debug", ".drectve")))


def _uninitialized(section) -> bool:
    return bool(section.characteristics & _UNINITIALIZED and section.raw_size
                and not section.characteristics & 0x800)


@dataclass
class _CommonSection:
    """A COMMON symbol's linker-allocated storage, as a contribution's section."""
    raw_size: int
    index: int = 0
    name: str = ".bss"
    characteristics: int = _UNINITIALIZED


#: The map's tag for linker-allocated COMMON storage.
COMMON_TAG = "<common>"


def contributions(symbols: list[MapSymbol], identities: Identities, objs_dir: Path,
                  lib_dirs: list[Path]) -> dict[tuple[str, int], Contribution]:
    """{(tag, section number): contribution} of every linked object section,
    placed in the candidate by a map symbol it defines and in retail by that
    symbol's retail identity. `propagate` places the rest.

    A `.bss` section is a contribution too, and so is each COMMON symbol
    (keyed `(COMMON_TAG, name)`, sized by its largest declaration): they hold
    no bytes, but their addresses are what references into uninitialized
    data are compared through. `place_uninitialized` places them."""
    by_tag: dict[str, dict[str, int]] = defaultdict(dict)
    at: dict[tuple[str, int], list[MapSymbol]] = defaultdict(list)
    for sym in symbols:
        by_tag[sym.tag].setdefault(sym.name, sym.va)
        at[(sym.tag, sym.va)].append(sym)
    objects = _objects({tag for tag in by_tag if tag != COMMON_TAG}, objs_dir, lib_dirs)
    out = {}
    commons: dict[str, int] = {}
    for tag, obj in objects.items():
        placed = by_tag[tag]
        unit = unit_of(tag)
        named: dict[int, list] = defaultdict(list)
        for symbol in obj.symbols.values():
            if symbol.section > 0 and symbol.storage_class in (2, 3) \
                    and not symbol.name.startswith("."):
                named[symbol.section].append(symbol)
            elif symbol.section == 0 and symbol.storage_class == 2 and symbol.value > 0:
                commons[symbol.name] = max(commons.get(symbol.name, 0), symbol.value)
        for section in obj.sections:
            if not (_linked(section) or _uninitialized(section)):
                continue
            c = Contribution(tag, obj, section)
            for symbol in sorted(named[section.index], key=lambda s: s.value):
                if c.candidate is None and symbol.name in placed:
                    c.candidate = placed[symbol.name] - symbol.value
                    c.name = c.name or symbol.name
                if c.retail is None:
                    rvas = identities.lookup(unit, symbol.name, symbol.storage_class == 3)
                    if len(rvas) == 1:
                        c.retail = next(iter(rvas)) - symbol.value
                        c.name = symbol.name
            if c.candidate is not None and not c.uninitialized:
                # The mates are noted for a body that has its own name too:
                # it may be the copy the candidate kept of a fold retail
                # keeps inside another object (`_homes`).
                folded = _folded_identity(c, named[section.index], at, identities)
                if c.retail is None:
                    c.retail = folded
            if not c.name and named[section.index]:
                c.name = min(named[section.index], key=lambda s: s.value).name
            out[(tag, section.index)] = c
    common_at = by_tag.get(COMMON_TAG, {})
    for name, size in sorted(commons.items()):
        if name not in common_at:
            continue                      # a library object's COMMON nobody kept
        c = Contribution(COMMON_TAG, None, _CommonSection(size), name=name,
                         candidate=common_at[name])
        rvas = identities.lookup(COMMON_TAG, name)
        if len(rvas) == 1:
            c.retail = next(iter(rvas))
        out[(COMMON_TAG, name)] = c
    return out


class _ImportThunk:
    """An import thunk, `jmp dword ptr [__imp_X]`, as a one-section object.

    LINK builds the six bytes from an import library's short member, which
    is no COFF section, so no loaded object accounts for them."""

    BODY = b"\xff\x25" + bytes(4)

    def __init__(self, name: str, index: int):
        make = lambda kind, **fields: type(kind, (), fields)()
        #: code, readable, executable, 2-byte aligned
        self.section = make("Section", index=index, name=".text", raw_size=len(self.BODY),
                            characteristics=0x60200020)
        self.sections = [self.section]
        self.symbols = {
            0: make("Symbol", name=name, section=index, value=0, storage_class=2),
            1: make("Symbol", name="__imp_" + name, section=0, value=0, storage_class=2)}
        self.relocations = [make("Reloc", section=index, site=2, symbol_index=1,
                                 typ=_REL_DIR32)]

    def section_bytes(self, _section) -> bytes:
        return self.BODY


def import_thunks(contribs: dict, symbols: list[MapSymbol], identities: Identities,
                  candidate: Pe) -> int:
    """Add the candidate's import thunks as contributions.

    A map symbol of a library member that no contribution defines, where the
    candidate holds `ff 25` and the address of a slot of its import address
    table, is the thunk LINK built for an import (thirteen in each editor:
    VERSION's three in front of zlib, ten behind the C runtime). Its retail
    identity is the reviewed `thunk` row of that name; the slot it reads is
    compared through the import tables (`Translator`). Returns the number
    added."""
    start, size = candidate.directory(12)
    defined = {(c.tag, symbol.name) for c in contribs.values() if c.obj is not None
               for symbol in c.obj.symbols.values() if symbol.section > 0}
    added = 0
    for sym in sorted(symbols, key=lambda sym: sym.va):
        if ":" not in sym.tag or (sym.tag, sym.name) in defined:
            continue
        body = candidate.read_at(sym.va - candidate.base, 6)
        if not body or len(body) < 6 or body[:2] != _ImportThunk.BODY[:2]:
            continue
        slot = struct.unpack_from("<I", body, 2)[0] - candidate.base
        if not start <= slot < start + size:
            continue
        added += 1
        thunk = _ImportThunk(sym.name, 0x10000 + added)
        c = Contribution(sym.tag, thunk, thunk.section, candidate=sym.va, name=sym.name)
        rvas = identities.lookup(unit_of(sym.tag), sym.name)
        if len(rvas) == 1:
            c.retail = next(iter(rvas))
        contribs[(sym.tag, thunk.section.index)] = c
        defined.add((sym.tag, sym.name))
    return added


def _folded_identity(c: Contribution, own: list, at: dict, identities: Identities) -> int | None:
    """The retail RVA of an ICF-folded contribution through its fold-mates.

    /OPT:ICF keeps one copy of identical COMDATs and the map lists every
    folded name at that copy's address under the kept copy's object. Which
    copy LINK keeps moves with unrelated inputs, so a group whose kept copy
    has no retail name of its own is still the retail body its mates name.
    When the mates name several retail bodies the lowest stands for the
    group, so the choice does not follow the kept copy either."""
    unit = unit_of(c.tag)
    rvas, mates = set(), set()
    for symbol in own:
        for mate in at.get((c.tag, c.candidate + symbol.value), ()):
            if mate.name != symbol.name:
                mates.add(mate.name)
                rvas |= {rva - symbol.value
                         for rva in identities.lookup(unit, mate.name, mate.static)}
    c.mates = tuple(sorted(mates - {symbol.name for symbol in own}))
    return min(rvas, default=None)


def _fields(c: Contribution):
    for reloc in c.obj.relocations:
        if reloc.section == c.section.index and reloc.typ in (_REL_DIR32, _REL_REL32) \
                and reloc.site + 4 <= c.size:
            yield reloc


def _target(c: Contribution, reloc, image: Pe, at: int) -> int:
    """The address a relocated field of `c` (placed at RVA `at`) reaches."""
    value = struct.unpack("<I", image.read_at(at + reloc.site, 4))[0]
    if reloc.typ == _REL_DIR32:
        return (value - image.base) & 0xFFFFFFFF
    return (at + reloc.site + 4 + value) & 0xFFFFFFFF


def _addend(c: Contribution, reloc) -> int:
    raw = c.obj.section_bytes(c.section)
    return struct.unpack_from("<i", raw, reloc.site)[0]


def _same_bytes(c: Contribution, expected: Pe, candidate: Pe) -> bool:
    """Whether `c` holds the same bytes at its two addresses outside its
    relocated fields (remembered per placement: the placing passes ask again)."""
    if c.same is not None and c.same[:2] == (c.candidate, c.retail):
        return c.same[2]
    got = candidate.read_at(c.candidate - candidate.base, c.size)
    want = expected.read_at(c.retail, c.size)
    if not got or not want or len(got) < c.size or len(want) < c.size:
        result = False
    else:
        skip = {i for r in _fields(c) if c.obj.symbols[r.symbol_index].section >= 0
                for i in range(r.site, r.site + 4)}
        result = all(got[i] == want[i] for i in range(c.size) if i not in skip)
    c.same = (c.candidate, c.retail, result)
    return result


_COMDAT = 0x1000


def _holds(c: Contribution, candidate: Pe, va: int) -> bool:
    """Whether the candidate holds `c`'s own bytes at `va` (outside its
    relocated fields). A symbol of a discarded COMDAT resolves to the copy
    LINK kept, and that copy may be another compilation of the same function
    (libcpmt's `istreambuf_iterator::equal` beside a game object's, which
    inlines `_Peek`): the discarded section is not at that address, and its
    relocation sites would read arbitrary bytes there as addresses."""
    if c.uninitialized:
        return True
    got = candidate.read_at(va - candidate.base, c.size)
    raw = c.obj.section_bytes(c.section)
    if not got or len(got) < c.size or len(raw) < c.size:
        return False
    skip = {i for r in _fields(c) for i in range(r.site, r.site + 4)}
    return all(got[i] == raw[i] for i in range(c.size) if i not in skip)


def _fits(c: Contribution, expected: Pe, base: int) -> bool:
    """Whether `c` at retail RVA `base` lies inside one retail section of its
    own kind (code in `.text`, data elsewhere). A contribution of nothing but
    fields agrees with any retail bytes, so a wrongly placed one names
    arbitrary values as the addresses of what it references."""
    home = next((name for name, rva, vsize, _raw, rawsize in expected.sections
                 if rva <= base and base + c.size <= rva + max(vsize, rawsize)), None)
    return home is not None and (home == ".text") == c.code


def place_candidate(contribs: dict[tuple[str, int], Contribution], candidate: Pe) -> int:
    """Give the sections no map symbol names their candidate address.

    The map lists no static data, so a section that holds only statics (a C
    library object's `.bss` of function-local statics, LIBCMT initnum.obj's
    `dec_pnt`, `thous_sep`, `grping`) has no address from `contributions`,
    and neither its bytes nor the references into it would be compared. A
    relocated field of any linked contribution of the same object that names
    one of its symbols holds that symbol's address plus the object's addend:
    plain linker arithmetic on the candidate alone. Only non-COMDAT sections
    are placed this way: LINK keeps every one of them, while a COMDAT may be
    a discarded duplicate whose symbol resolves to another object's copy.
    Returns the number of sections placed."""
    placed = 0
    queue = [c for c in contribs.values() if c.candidate is not None and not c.uninitialized]
    while queue:
        c = queue.pop()
        for reloc in _fields(c):
            symbol = c.obj.symbols[reloc.symbol_index]
            if symbol.section <= 0:
                continue
            other = contribs.get((c.tag, symbol.section))
            if other is None or other.candidate is not None \
                    or other.section.characteristics & _COMDAT:
                continue
            try:
                got = _target(c, reloc, candidate, c.candidate - candidate.base)
            except TypeError:                 # a field outside the image
                continue
            va = got - _addend(c, reloc) - symbol.value + candidate.base
            if not _holds(other, candidate, va):
                continue
            other.candidate = va
            placed += 1
            if not other.uninitialized:
                queue.append(other)
    return placed


def propagate(contribs: dict[tuple[str, int], Contribution], expected: Pe,
              candidate: Pe) -> int:
    """Place sections through the relocations of placed, byte-identical
    contributions: a field naming a symbol of an unplaced section of the
    same object gives that section's address on each side. Returns the
    number of conflicting placements."""
    conflicts = 0
    queue = [c for c in contribs.values() if c.candidate is not None and c.retail is not None]
    queue.reverse()                       # pop() visits them in object order
    done = set()
    while queue:
        c = queue.pop()
        key = (c.tag, c.section.index)
        if key in done or c.uninitialized or not _same_bytes(c, expected, candidate):
            continue
        done.add(key)
        for reloc in _fields(c):
            symbol = c.obj.symbols[reloc.symbol_index]
            if symbol.section <= 0:
                continue
            other = contribs.get((c.tag, symbol.section))
            if other is None or other.uninitialized:
                continue                  # `.bss` is placed symbol by symbol
            addend = _addend(c, reloc) if reloc.typ == _REL_DIR32 else _addend(c, reloc)
            got = _target(c, reloc, candidate, c.candidate - candidate.base) - addend
            want = _target(c, reloc, expected, c.retail) - addend
            got_base = got - symbol.value + candidate.base
            want_base = want - symbol.value
            changed = False
            if other.candidate is None:
                if not _holds(other, candidate, got_base):
                    continue              # a discarded copy of another body
                other.candidate, changed = got_base, True
            if other.retail is None:
                if _fits(other, expected, want_base):
                    other.retail, changed = want_base, True
            elif other.retail != want_base:
                conflicts += 1
            if changed and other.candidate is not None and other.retail is not None:
                queue.append(other)
    return conflicts


def _alignment(section) -> int:
    bits = (section.characteristics >> 20) & 0xF
    return 1 << (bits - 1) if bits else 1


def _runtime_member(tag: str, libraries) -> bool:
    """Whether `tag` is a member of one of the toolchain's `libraries`."""
    return ":" in tag and tag.split(":", 1)[0].lower() in libraries


def place_siblings(contribs: dict, expected: Pe, candidate: Pe, libraries) -> int:
    """Place the sections of a toolchain library member next to its placed ones.

    A member of LIBCMT, LIBCPMT or NAFXCW is retail's own object, so LINK laid
    its sections out the same way in both images: those of one section name
    in the object's order, each on its own alignment, behind one another. A
    section directly behind (or before) a placed one in the candidate
    therefore has a computed retail address: the neighbour's end rounded up
    to its alignment (or, backwards, the same distance before it). It is
    taken only when the bytes there agree with the section's outside its
    relocated fields and at least one byte is no field, which fails where
    retail kept another object's copy of a COMDAT. This is how a library's
    initializers and their `atexit` bodies are placed (libcpmt iostream.obj's
    `_$E18`..`_$E60` behind `?_Ungetc@std@@...`): ten-byte thunks that agree
    with one another in every byte cannot be told apart by bytes and table
    order alone. Returns the number of sections placed."""
    groups: dict[tuple[str, str], list[Contribution]] = defaultdict(list)
    for (tag, _index), c in contribs.items():
        if c.candidate is not None and c.size and not c.uninitialized \
                and c.obj is not None and _runtime_member(tag, libraries):
            groups[(tag, c.section.name)].append(c)

    def agrees(c: Contribution, rva: int) -> bool:
        got = candidate.read_at(c.candidate - candidate.base, c.size)
        want = expected.read_at(rva, c.size) if rva >= 0 else None
        if not got or not want or len(got) < c.size or len(want) < c.size:
            return False
        skip = {i for r in _fields(c) if c.obj.symbols[r.symbol_index].section >= 0
                for i in range(r.site, r.site + 4)}
        return len(skip) < c.size and _fits(c, expected, rva) and all(
            got[i] == want[i] for i in range(c.size) if i not in skip)

    placed = 0
    for sections in groups.values():
        sections.sort(key=lambda c: c.candidate)
        moved = True
        while moved:
            moved = False
            for a, b in zip(sections, sections[1:]):
                align = _alignment(b.section)
                if b.candidate != -(-(a.candidate + a.size) // align) * align:
                    continue              # not neighbours in the candidate
                if a.retail is not None and b.retail is None:
                    rva = -(-(a.retail + a.size) // align) * align
                    if agrees(b, rva):
                        b.retail, moved = rva, True
                        placed += 1
                elif b.retail is not None and a.retail is None:
                    rva = b.retail - (b.candidate - a.candidate)
                    if rva % _alignment(a.section) == 0 and agrees(a, rva):
                        a.retail, moved = rva, True
                        placed += 1
    return placed


_EH_PROLOGUE = re.compile(rb"\x6a\xff\x68(....)\x64\xa1\x00\x00\x00\x00", re.S)
# With a stack probe, VC6 loads the previous handler before pushing the state.
_EH_PROLOGUE_FS_FIRST = re.compile(rb"\x64\xa1\x00\x00\x00\x00\x6a\xff\x68(....)\x50", re.S)


def place_handlers(contribs: dict, expected: Pe, candidate: Pe) -> int:
    """Place the exception sections of functions whose bytes differ.

    `propagate` follows the fields of byte-identical contributions only, so
    the `.text$x` section (unwind funclets, then the handler stub) and the
    `.xdata$x` section (FuncInfo, unwind map) of a non-exact function had no
    address in either image: the candidate's bytes were not compared and
    retail's funclets counted as code no candidate covers. Their structure
    places them without the function's bytes: the prologue names the
    handler (`push -1; push handler; mov eax, fs:0`, or under `/O1`
    `mov eax, handler; call __EH_prolog` as its first bytes), the handler loads its
    FuncInfo (`mov eax, FuncInfo; jmp __CxxFrameHandler`), and the object
    says at which offsets of the two sections the handler and the FuncInfo
    lie. Taken only when both images agree on the shape: the handler stub,
    the FuncInfo's state and try-block counts, and the first funclet's
    address in retail's unwind map (a function that differs in its states
    has another funclet block, and its sections stay unplaced). What then
    differs inside the funclets is the function's own difference
    (`nonexact`). Returns the number of functions whose sections were placed."""
    placed = 0
    for c in list(contribs.values()):
        if not c.code or c.uninitialized or c.candidate is None or c.retail is None \
                or c.obj is None or _same_bytes(c, expected, candidate):
            continue
        raw = c.obj.section_bytes(c.section)
        for reloc in _fields(c):
            symbol = c.obj.symbols[reloc.symbol_index]
            funclets = contribs.get((c.tag, symbol.section)) if symbol.section > 0 else None
            if funclets is None or funclets.section.name != ".text$x":
                continue
            want = expected.read_at(c.retail, min(c.size, 64)) or b""
            handler = None
            if raw[max(reloc.site - 3, 0):reloc.site] == b"\x6a\xff\x68":
                found = _EH_PROLOGUE.search(want) or _EH_PROLOGUE_FS_FIRST.search(want)
                handler = found[1] if found else None
            elif reloc.site == 1 and raw[0] == 0xB8 and raw[5:6] == b"\xe8" \
                    and want[:1] == b"\xb8" and want[5:6] == b"\xe8":
                handler = want[1:5]       # /O1: mov eax, handler; call __EH_prolog
            else:
                continue
            if handler and _place_handler(c, reloc, funclets, contribs, expected, candidate,
                                          struct.unpack("<I", handler)[0] - expected.base):
                placed += 1
            break
    return placed


_PUSH = re.compile(rb"\x68(?=(....))", re.S)


def place_cleanups(contribs: dict, expected: Pe, candidate: Pe) -> int:
    """Place the cleanup stubs a function with differing bytes registers.

    A function-local static with a destructor leaves `push offset _$E<n>`
    and a call of `_atexit` in its function and the stub `_$E<n>` behind it
    in the object. No claim names the stub, and `propagate` reads the fields
    of byte-identical contributions only, so the stubs of a non-exact
    function (FindDlg's `TPatterns` constructor registers thirteen) had no
    address in either image: unplaced in the candidate, absent in retail.
    Both images push in source order. The candidate's pushes of code
    addresses are the function's `push` fields that reach its `.text`;
    retail's are the `push imm32` whose operand is the start of a function
    of its inventory. Where the two lists are equally long, the k-th retail
    operand is the address of the k-th candidate target, and an unplaced
    stub of the same object takes it when retail holds the stub's bytes
    there outside its relocated fields. Returns the number of stubs placed."""
    sizes = dict(retail_code())
    text = candidate.section(".text")
    if text is None:
        return 0
    placed = 0
    for c in list(contribs.values()):
        if not c.code or c.uninitialized or c.candidate is None or c.retail is None \
                or c.obj is None or _same_bytes(c, expected, candidate):
            continue
        raw = c.obj.section_bytes(c.section)
        mine = []
        for reloc in sorted(_fields(c), key=lambda reloc: reloc.site):
            if not reloc.site or raw[reloc.site - 1] != 0x68 or reloc.typ != _REL_DIR32:
                continue
            reached = _target(c, reloc, candidate, c.candidate - candidate.base)
            symbol = c.obj.symbols[reloc.symbol_index]
            other = contribs.get((c.tag, symbol.section)) if symbol.section > 0 else None
            if text[1] <= reached < text[1] + text[2] \
                    and (other is None or other.section.name == ".text"):
                mine.append(other)            # not the handler of its own frame
        if not any(stub is not None and stub.retail is None for stub in mine):
            continue
        body = expected.read_at(c.retail, sizes.get(c.retail, c.size)) or b""
        theirs = [rva for rva in (struct.unpack("<I", found[1])[0] - expected.base
                                  for found in _PUSH.finditer(body)) if rva in sizes]
        if len(theirs) != len(mine):
            continue
        for stub, rva in zip(mine, theirs):
            if stub is None or stub.retail is not None or not stub.code \
                    or not _INITIALIZER.fullmatch(stub.name) or not _fits(stub, expected, rva):
                continue
            own = stub.obj.section_bytes(stub.section)
            want = expected.read_at(rva, stub.size)
            skip = {i for r in _fields(stub) for i in range(r.site, r.site + 4)}
            if want is None or len(want) < stub.size or any(
                    own[i] != want[i] for i in range(stub.size) if i not in skip):
                continue
            stub.retail = rva
            placed += 1
    return placed


def _place_handler(c: Contribution, reloc, funclets: Contribution, contribs: dict,
                   expected: Pe, candidate: Pe, handler: int) -> bool:
    """`place_handlers` for one function: `handler` is the retail RVA its
    prologue pushes, `reloc` the candidate's field that pushes its own."""
    symbol = c.obj.symbols[reloc.symbol_index]
    offset = symbol.value + _addend(c, reloc)         # of the stub in `.text$x`
    body = c.obj.section_bytes(funclets.section)
    stub = expected.read_at(handler, 10) or b""
    load = next((r for r in _fields(funclets) if r.site == offset + 1), None)
    if len(stub) < 10 or stub[0] != 0xB8 or stub[5] != 0xE9 or load is None \
            or body[offset:offset + 1] != b"\xb8" or body[offset + 5:offset + 6] != b"\xe9":
        return False
    info_symbol = c.obj.symbols[load.symbol_index]
    tables = contribs.get((c.tag, info_symbol.section)) if info_symbol.section > 0 else None
    if tables is None or tables.uninitialized:
        return False
    at = info_symbol.value + _addend(funclets, load)   # of the FuncInfo in `.xdata$x`
    info = struct.unpack("<I", stub[1:5])[0] - expected.base
    want = expected.read_at(info, 16) or b""
    got = c.obj.section_bytes(tables.section)[at:at + 16]
    if len(want) < 16 or len(got) < 16 or want[4:8] != got[4:8] or want[12:16] != got[12:16]:
        return False                      # other state or try-block counts
    states, unwind = struct.unpack("<II", want[4:12])
    entries = expected.read_at(unwind - expected.base, 8 * states) if states else b""
    actions = [value for value in struct.unpack(f"<{len(entries or b'') // 4}I", entries or b"")[1::2]
               if value]
    base = handler - offset
    if actions and min(actions) - expected.base != base:
        return False
    try:
        mine = _target(c, reloc, candidate, c.candidate - candidate.base) - offset
        theirs = struct.unpack("<I", candidate.read_at(mine + offset + 1, 4))[0] - candidate.base - at
    except (TypeError, struct.error):
        return False
    for section, got_rva, want_rva in ((funclets, mine, base), (tables, theirs, info - at)):
        if section.candidate not in (None, got_rva + candidate.base) \
                or section.retail not in (None, want_rva) \
                or not _holds(section, candidate, got_rva + candidate.base) \
                or not _fits(section, expected, want_rva):
            return False
    for section, got_rva, want_rva in ((funclets, mine, base), (tables, theirs, info - at)):
        section.candidate, section.retail = got_rva + candidate.base, want_rva
    funclets.nonexact = True
    return True


def place_referenced(contribs: dict, expected: Pe, candidate: Pe) -> int:
    """Place contributions through the references OTHER objects make to them.

    `propagate` follows a field to a section of the same object. A field that
    names an external symbol says as much about the object that defines it:
    in a placed contribution whose bytes agree with retail outside its
    fields, the candidate field holds the symbol's address plus an addend and
    the retail field the retail address of the same symbol plus the same
    addend. The symbol lies at a known offset inside one linked contribution,
    so the retail field places that contribution. This is how library data
    with no reviewed row gets its place (LIBCMT's `__pctype` through every
    identical `isdigit` caller) and a header COMDAT no placement names through
    its identical callers.

    Every reference votes; an unplaced contribution takes the retail address
    most of them agree on, provided it lies inside one retail section of its
    own kind (code in `.text`, data elsewhere): a contribution of nothing but
    fields agrees with any retail bytes, so a wrongly placed one may vote
    anything. ICF-folded twins share a candidate address and take the same
    place. Contributions that already have an identity keep it, and `.bss` is
    `place_uninitialized`'s. Returns the number of contributions placed; the
    caller repeats `propagate` and this until nothing moves."""
    spans = sorted({(c.candidate - candidate.base, c.size) for c in contribs.values()
                    if c.candidate is not None and c.size and not c.uninitialized})
    starts = [start for start, _size in spans]
    votes: dict[tuple[int, int], Counter] = defaultdict(Counter)
    for c in contribs.values():
        if c.uninitialized or c.candidate is None or c.retail is None \
                or not _same_bytes(c, expected, candidate):
            continue
        for reloc in _fields(c):
            if c.obj.symbols[reloc.symbol_index].section != 0:
                continue                  # its own object's (propagate) or absolute
            try:
                got = _target(c, reloc, candidate, c.candidate - candidate.base)
                want = _target(c, reloc, expected, c.retail)
            except TypeError:                 # a field outside either image
                continue
            addend = _addend(c, reloc)
            index = bisect.bisect_right(starts, got - addend) - 1
            if index < 0 or got - addend >= starts[index] + spans[index][1]:
                continue
            votes[spans[index]][want - got + starts[index]] += 1
    placed = 0
    for c in contribs.values():
        if c.retail is not None or c.candidate is None or c.uninitialized:
            continue
        tally = votes.get((c.candidate - candidate.base, c.size))
        if not tally:
            continue
        base = max(tally, key=lambda rva: (tally[rva], -rva))
        if not _fits(c, expected, base):
            continue
        c.retail = base
        placed += 1
    return placed


@dataclass
class Slot:
    """One uninitialized symbol: a `.bss` symbol (sized to the next one in its
    section) or a COMMON symbol, at its address in each image."""
    owner: Contribution
    name: str
    offset: int                           # within the owner
    size: int
    retail: int | None = None


def uninitialized_slots(contribs: dict, identities: Identities | None = None) -> list[Slot]:
    """The symbols of every placed-in-the-candidate uninitialized contribution,
    each with its own retail identity (a DATA claim, a reviewed COMMON) when
    it has exactly one: never its section's base plus its offset, since VC6
    reorders a section's statics."""
    slots = []
    for c in contribs.values():
        if not c.uninitialized or c.candidate is None:
            continue
        if c.obj is None:                 # COMMON: one symbol, the whole range
            slots.append(Slot(c, c.name, 0, c.size, c.retail))
            continue
        own = sorted({(s.value, s.name, s.storage_class == 3) for s in c.obj.symbols.values()
                      if s.section == c.section.index and s.storage_class in (2, 3)
                      and not s.name.startswith(".")})
        if not own or own[0][0] != 0:
            own.insert(0, (0, "", False))
        for (value, name, static), (end, _n, _s) in zip(own, own[1:] + [(c.size, "", False)]):
            if end <= value:
                continue
            rvas = identities.lookup(unit_of(c.tag), name, static) \
                if identities is not None and name else set()
            slots.append(Slot(c, name or c.name, value, end - value,
                              next(iter(rvas)) if len(rvas) == 1 else None))
    return slots


def place_uninitialized(contribs: dict, expected: Pe, candidate: Pe,
                        identities: Identities | None = None
                        ) -> tuple[int, list[str], list[Slot]]:
    """Place `.bss` and COMMON symbols through the references to them.

    Every relocated field of a placed contribution whose bytes agree with
    retail outside its fields names a symbol and holds its address plus an
    addend on each side. When the candidate's symbol is an uninitialized one,
    the retail field minus the same addend says where that symbol is in
    retail. The symbol decides, not the address the field reaches: a loop's
    end pointer (`table + size`) reaches the first byte of whatever follows
    the table and a biased base (`table - 4`) the last bytes of what precedes
    it, in each image's own layout. Only a field whose symbol opens no slot
    (a library object addressing its section) is read through the address it
    reaches.

    VC6 does not keep declaration order inside `.bss` (retail lays terrain.h's
    ten masks out Lava, Rock, Dirt, ...), so each symbol is placed on its own:
    an unplaced one takes the address most of its references agree on, a
    placed one (a DATA claim, a reviewed COMMON) keeps its identity. A vote
    counts only when it names an address inside retail's `.data`, which holds
    its uninitialized data too: a contribution of nothing but fields agrees
    with any retail bytes, so a wrongly placed one would vote anything.

    Returns (references that disagree with their symbol's address, one line
    per symbol with any, the slots). That count is the `bss-conflicts`
    region: a reference that reaches another retail symbol than its fellows,
    i.e. a different static or a different layout in that object."""
    data = expected.section(".data")
    low, high = (data[1], data[1] + max(data[2], data[4])) if data else (0, 1 << 32)
    slots = sorted(uninitialized_slots(contribs, identities),
                   key=lambda s: s.owner.candidate + s.offset)
    starts = [s.owner.candidate - candidate.base + s.offset for s in slots]
    opens = {start: index for index, start in reversed(list(enumerate(starts)))}
    votes: dict[int, Counter] = defaultdict(Counter)
    for c in contribs.values():
        if c.uninitialized or c.candidate is None or c.retail is None \
                or not _same_bytes(c, expected, candidate):
            continue
        for reloc in _fields(c):
            symbol = c.obj.symbols[reloc.symbol_index]
            if symbol.section < 0:
                continue
            try:
                got = _target(c, reloc, candidate, c.candidate - candidate.base)
                want = _target(c, reloc, expected, c.retail)
            except TypeError:                 # a field outside either image
                continue
            addend = _addend(c, reloc)
            index = None if symbol.name.startswith(".") else opens.get(got - addend)
            if index is not None:
                base = want - addend
            else:
                index = bisect.bisect_right(starts, got) - 1
                if index < 0 or got >= starts[index] + slots[index].size:
                    continue
                base = want - (got - starts[index])
            if low <= base < high:
                votes[index][base] += 1
    conflicts, details = 0, []
    for index, slot in enumerate(slots):
        tally = votes.get(index)
        if not tally:
            continue
        if slot.retail is None:
            slot.retail = max(tally, key=lambda base: (tally[base], -base))
        against = sum(n for base, n in tally.items() if base != slot.retail)
        if against:
            conflicts += against
            others = ", ".join(f"{base + expected.base:#x} x{n}" for base, n
                               in tally.most_common() if base != slot.retail)
            details.append(f"{slot.retail + expected.base:#x} {slot.owner.tag} {slot.name} "
                           f"({slot.size} B): {against} of {sum(tally.values())} "
                           f"reference(s) reach another address ({others})")
    for c in {id(s.owner): s.owner for s in slots}.values():
        if c.retail is None:              # reported only: its lowest placed symbol
            c.retail = min((s.retail for s in slots if s.owner is c and s.retail is not None),
                           default=None)
    return conflicts, details, slots


def bss_layout(slots: list[Slot], expected: Pe) -> tuple[int, list[str]]:
    """(placed symbols away from their offset, one line per section with any):
    a section's symbols agree with retail when each retail address minus the
    symbol's offset gives one base; the base most agree on is the section's
    (homm3.verify.bss_order.misplaced, which also says how VC6 orders them)."""
    from homm3.verify.bss_order import misplaced
    _placed, wrong, lines = misplaced(slots)
    return wrong, lines


class Translator:
    """Candidate RVA -> the retail RVAs it may stand for: those of every
    contribution placed there (ICF-folded twins share one address) or of
    the uninitialized symbol there (`place_uninitialized`); nothing inside a
    linked contribution or symbol that has no retail identity; elsewhere
    (what no loaded object covers: an import library's thunks) the nearest
    preceding map symbol with a retail identity; and for import slots the
    import tables."""

    def __init__(self, contribs: list[Contribution], symbols: list[MapSymbol],
                 identities: Identities, expected: Pe, candidate: Pe,
                 slots: list[Slot] = ()):
        self.base = candidate.base
        at: dict[tuple[int, int], set[int]] = defaultdict(set)
        for c in contribs:
            if c.candidate is not None and c.retail is not None and not c.uninitialized:
                at[(c.candidate - candidate.base, c.size)].add(c.retail)
        # Uninitialized data maps symbol by symbol: VC6 reorders `.bss`.
        for slot in slots:
            if slot.retail is not None:
                at[(slot.owner.candidate - candidate.base + slot.offset, slot.size)].add(
                    slot.retail)
        self.spans = sorted((start, size, retails) for (start, size), retails in at.items())
        self.starts = [s for s, _n, _r in self.spans]
        # What is linked but has no retail identity: an address inside it
        # stands for nothing, whatever named symbol precedes it.
        unknown = {(c.candidate - candidate.base, c.size) for c in contribs
                   if c.candidate is not None and c.retail is None
                   and not c.uninitialized and c.size}
        unknown |= {(slot.owner.candidate - candidate.base + slot.offset, slot.size)
                    for slot in slots if slot.retail is None and slot.size}
        self.unknown = sorted(unknown - set(at))
        self.unknown_starts = [start for start, _size in self.unknown]
        anchors: dict[int, set[int]] = defaultdict(set)
        for sym in symbols:
            for retail in identities.lookup(unit_of(sym.tag), sym.name, sym.static):
                anchors[sym.va - candidate.base].add(retail)
        self.anchors = sorted(anchors.items())
        self.anchor_starts = [a for a, _r in self.anchors]
        retail_slots = {}
        for entry in import_table(expected):
            for name, _hint, slot in entry.thunks:
                retail_slots[(entry.dll.lower(), name)] = slot
        self.slots = {}
        for entry in import_table(candidate):
            for name, _hint, slot in entry.thunks:
                key = (entry.dll.lower(), name)
                if key in retail_slots:
                    self.slots[slot] = retail_slots[key]
        start, size = candidate.directory(12)
        self.iat = (start, start + size)

    def __call__(self, rva: int, end: bool = True) -> set[int]:
        """`end`: the end of a contribution is a valid target too (a one-past
        pointer, when all that is known is the address a field reaches). The
        address of a SYMBOL is never the end of what precedes it."""
        if self.iat[0] <= rva < self.iat[1]:
            slot = self.slots.get(rva - rva % 4)
            return set() if slot is None else {slot + rva % 4}
        out: set[int] = set()
        index = bisect.bisect_right(self.starts, rva) - 1
        while index >= 0 and self.starts[index] + 0x10000 > rva:
            start, size, retails = self.spans[index]
            if start <= rva < start + size or rva == start or (end and rva == start + size):
                out |= {retail + rva - start for retail in retails}
            index -= 1
        if out:
            return out
        index = bisect.bisect_right(self.unknown_starts, rva) - 1
        if index >= 0 and rva < self.unknown[index][0] + self.unknown[index][1]:
            return set()
        index = bisect.bisect_right(self.anchor_starts, rva) - 1
        if index >= 0 and rva - self.anchors[index][0] < 0x10000:
            start, retails = self.anchors[index]
            return {retail + rva - start for retail in retails}
        return set()


def compare(c: Contribution, expected: Pe, candidate: Pe, translate: Translator,
            identities: Identities) -> tuple[int, int, int]:
    """(differing bytes, untranslatable relocated fields, fields whose target
    is placed elsewhere) of one contribution at its retail address.

    A relocated field matches when the candidate's target stands for the
    retail target. A field whose symbol's own retail identity is the retail
    target, but whose linked target is placed elsewhere, is a placement
    finding of the target (counted by the target's own contribution), not a
    difference of this one."""
    size = c.size
    got = candidate.read_at(c.candidate - candidate.base, size)
    want = expected.read_at(c.retail, size)
    if got is None or want is None or len(want) < size or len(got) < size:
        return size, 0, 0
    unit = unit_of(c.tag)
    differing = unknown = elsewhere = 0
    skip = set()
    for reloc in _fields(c):
        if c.obj.symbols[reloc.symbol_index].section < 0:
            continue                      # an absolute symbol: compare the bytes
        got_target = _target(c, reloc, candidate, c.candidate - candidate.base)
        if not candidate.inside(got_target):
            continue                      # an absolute (`__except_list`): bytes
        skip.update(range(reloc.site, reloc.site + 4))
        # The field holds its symbol's address plus an addend: the symbol's
        # address is what stands for a retail one, whatever the sum reaches.
        addend = _addend(c, reloc)
        symbol = c.obj.symbols[reloc.symbol_index]
        if symbol.name.startswith("."):   # a section, not a symbol: by address
            targets = translate(got_target)
        else:
            targets = {retail + addend
                       for retail in translate(got_target - addend, end=False)}
        retail_target = _target(c, reloc, expected, c.retail)
        if retail_target in targets:
            continue
        named = identities.lookup(unit, symbol.name, symbol.storage_class == 3)
        if named and retail_target - addend in named:
            elsewhere += 1
        elif not targets:
            unknown += 1
        else:
            differing += 4
    differing += sum(1 for i in range(size) if i not in skip and got[i] != want[i])
    return differing, unknown, elsewhere


# ------------------------------------------------- aligned comparison ---

@dataclass
class _Insn:
    """One decoded instruction or table entry of a function: its offset and
    size, what it is (the alignment key: the instruction's mnemonic, a
    table entry, a table byte), its bytes with the fields that move with
    the layout masked, and those fields as (position, width, kind, value):
    `branch` a relative target, `address` an absolute one."""
    offset: int
    size: int
    key: object
    masked: bytes = b""
    fields: tuple = ()

    @property
    def layout(self) -> tuple:
        return tuple((p, w, k) for p, w, k, _v in self.fields)


def _decode_function(code: bytes, start: int, image: Pe) -> list[_Insn]:
    """`code` (a function at RVA `start` of `image`) as instructions. A
    relative branch's displacement and a 32-bit operand that holds an
    address of the image are masked: both follow the layout. The switch
    tables VC6 puts behind a function's code (from the lowest address of
    the function that an instruction's displacement names to its end) are
    entries of their own: a dword that points into the function, else a
    byte."""
    import capstone
    from capstone import x86 as cx
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    md.detail = True
    end = len(code)
    inside = lambda value: start <= value - image.base < start + end
    address = lambda value: value >= image.base and image.inside(value - image.base)
    out: list[_Insn] = []
    tables = end
    off = 0
    while off < end:
        if off >= tables:
            value = struct.unpack_from("<I", code, off)[0] if off + 4 <= end else 0
            if inside(value):
                out.append(_Insn(off, 4, "table", bytes(4), ((0, 4, "address", value),)))
                off += 4
            else:
                out.append(_Insn(off, 1, "byte", code[off:off + 1]))
                off += 1
            continue
        insn = next(md.disasm(code[off:off + 15], image.base + start + off, 1), None)
        if insn is None or off + insn.size > min(end, tables):
            out.append(_Insn(off, 1, "byte", code[off:off + 1]))
            off += 1
            continue
        raw = bytearray(insn.bytes)
        fields = []
        enc = insn.encoding
        relative = (insn.group(capstone.CS_GRP_JUMP) or insn.group(capstone.CS_GRP_CALL)
                    or insn.id in (cx.X86_INS_LOOP, cx.X86_INS_LOOPE, cx.X86_INS_LOOPNE)) \
            and len(insn.operands) == 1 and insn.operands[0].type == cx.X86_OP_IMM
        if relative and enc.imm_size in (1, 4):
            fields.append((enc.imm_offset, enc.imm_size, "branch",
                           insn.operands[0].imm & 0xFFFFFFFF))
        elif enc.imm_size == 4:
            value = struct.unpack_from("<I", raw, enc.imm_offset)[0]
            if address(value):
                fields.append((enc.imm_offset, 4, "address", value))
        if enc.disp_size == 4:
            value = struct.unpack_from("<I", raw, enc.disp_offset)[0]
            if address(value):
                fields.append((enc.disp_offset, 4, "address", value))
                if inside(value):
                    tables = min(tables, value - image.base - start)
        for position, width, _kind, _value in fields:
            raw[position:position + width] = bytes(width)
        out.append(_Insn(off, insn.size, insn.id, bytes(raw), tuple(sorted(fields))))
        off += insn.size
    return out


def aligned_difference(c: Contribution, retail_size: int, expected: Pe, candidate: Pe,
                       translate: Translator, identities: Identities) -> int:
    """The bytes of one code contribution that differ from retail's function
    when the two are aligned instruction by instruction, the way the
    function scores align them, instead of position by position.

    `compare` reads byte i of the candidate against byte i of retail, so one
    instruction more or fewer makes everything behind it differ. Here both
    functions are decoded (`_decode_function`) and their instruction
    sequences aligned: the equal instructions first, then those between
    them by mnemonic. An instruction without a counterpart
    counts whole (a replaced stretch counts the longer side), so a function
    that grew or shrank counts what was added or removed and nothing for
    the shift behind it. An aligned pair counts the bytes in which the two
    encodings differ (a different register is one byte); a branch or table
    entry inside the function differs when the two targets are not aligned
    with each other, and a relocated field differs as in `compare` (its
    target must stand for retail's), each by its own width. `retail_size`
    is retail's extent of the function (the census's), which may differ
    from the candidate's."""
    import difflib
    got = candidate.read_at(c.candidate - candidate.base, c.size)
    want = expected.read_at(c.retail, retail_size)
    if got is None or want is None or len(got) < c.size or len(want) < retail_size:
        return max(c.size, retail_size)
    # A section's raw size includes the fill behind its last instruction
    # and the census's extent does not: neither side's fill is compared.
    got, want = got.rstrip(b"\x90\xcc"), want.rstrip(b"\x90\xcc")
    size, retail_size = len(got), len(want)
    ours = _decode_function(got, c.candidate - candidate.base, candidate)
    theirs = _decode_function(want, c.retail, expected)
    relocs = {reloc.site: reloc for reloc in _fields(c)}
    unit = unit_of(c.tag)
    own_theirs = lambda value: 0 <= value - expected.base - c.retail < retail_size
    own_ours = lambda value: 0 <= value - c.candidate < size

    def count(exact_first: bool) -> int:
        # Where an offset of either function stands in the alignment: the index
        # of its aligned pair, or the gap between two pairs it lies in.
        place_theirs: dict[int, tuple] = {}
        place_ours: dict[int, tuple] = {}
        pairs = []
        differing = 0

        def align(a0: int, a1: int, b0: int, b1: int, key) -> list[tuple[int, int, int, int]]:
            """Pair the instructions whose `key` agrees; return the stretches between."""
            matcher = difflib.SequenceMatcher(None, [key(i) for i in theirs[a0:a1]],
                                              [key(i) for i in ours[b0:b1]], autojunk=False)
            rest = []
            for tag, i0, i1, j0, j1 in matcher.get_opcodes():
                if tag != "equal":
                    rest.append((a0 + i0, a0 + i1, b0 + j0, b0 + j1))
                    continue
                for a, b in zip(range(a0 + i0, a0 + i1), range(b0 + j0, b0 + j1)):
                    place_theirs[theirs[a].offset] = ("pair", len(pairs))
                    place_ours[ours[b].offset] = ("pair", len(pairs))
                    pairs.append((theirs[a], ours[b]))
            return rest

        stretches = [(0, len(theirs), 0, len(ours))]
        if exact_first:
            stretches = align(*stretches[0], lambda i: (i.key, i.masked, i.layout))
        for a0, a1, b0, b1 in stretches:
            for a0, a1, b0, b1 in align(a0, a1, b0, b1, lambda i: i.key):
                for a in range(a0, a1):
                    place_theirs[theirs[a].offset] = ("gap", len(pairs))
                for b in range(b0, b1):
                    place_ours[ours[b].offset] = ("gap", len(pairs))
                differing += max(sum(i.size for i in theirs[a0:a1]),
                                 sum(i.size for i in ours[b0:b1]))
        for theirs_insn, ours_insn in pairs:
            if theirs_insn.layout != ours_insn.layout or theirs_insn.size != ours_insn.size:
                # two encodings of one mnemonic: the bytes they do not share
                shared = sum(block.size for block in difflib.SequenceMatcher(
                    None, theirs_insn.masked, ours_insn.masked,
                    autojunk=False).get_matching_blocks())
                differing += max(theirs_insn.size, ours_insn.size) - shared
                continue
            differing += sum(1 for x, y in zip(theirs_insn.masked, ours_insn.masked) if x != y)
            for (position, width, kind, want_value), (_p, _w, _k, got_value) in zip(
                    theirs_insn.fields, ours_insn.fields):
                if own_theirs(want_value) or own_ours(got_value):
                    # inside the function: the two targets must be aligned
                    # (an offset that is no instruction of the alignment, such as
                    # a table in the middle of hand-written code, stands for itself)
                    a = want_value - expected.base - c.retail
                    b = got_value - c.candidate
                    if place_theirs.get(a, a) != place_ours.get(b, b):
                        differing += width
                    continue
                reloc = relocs.get(ours_insn.offset + position)
                if reloc is None or width != 4 \
                        or c.obj.symbols[reloc.symbol_index].section < 0:
                    # not a relocated field: the same distance or the same value
                    same = (want_value - expected.base - c.retail - theirs_insn.offset
                            == got_value - c.candidate - ours_insn.offset) \
                        if kind == "branch" else want_value == got_value
                    differing += 0 if same else width
                    continue
                got_target = (got_value - candidate.base) & 0xFFFFFFFF
                retail_target = (want_value - expected.base) & 0xFFFFFFFF
                addend = _addend(c, reloc)
                symbol = c.obj.symbols[reloc.symbol_index]
                if symbol.name.startswith("."):
                    targets = translate(got_target)
                else:
                    targets = {retail + addend
                               for retail in translate(got_target - addend, end=False)}
                if retail_target in targets or not targets:
                    continue                  # equal, or not comparable yet (`untranslated`)
                named = identities.lookup(unit, symbol.name, symbol.storage_class == 3)
                if named and retail_target - addend in named:
                    continue                  # the target's own placement finding
                differing += 4
        return differing

    # Two alignments, the better one counts: the equal instructions first and
    # what lies between them by mnemonic (an added `push` beside an equal
    # one), or everything by mnemonic (a function whose registers differ
    # throughout has few equal instructions, and those mislead).
    return min(count(True), count(False))


# ----------------------------------------------------------------- driver ---

# --------------------------------------------------- dynamic initializers ---

def _initializer_table(pe: Pe, start: int, end: int) -> list[int]:
    """RVAs of the functions the CRT's C++ initializer table runs, in order
    (`__xc_a`..`__xc_z`, every object's `.CRT$XCU` pointers in link order)."""
    raw = pe.read_at(start, end - start) or b""
    count = len(raw) // 4
    return [value - pe.base for value in struct.unpack(f"<{count}I", raw[:count * 4])
            if value]


def retail_initializer_bounds(identities: Identities, expected: Pe) -> tuple[int, int] | None:
    """The retail RVAs of `__xc_a` and `__xc_z`: their reviewed identities,
    else the operands of the C++ `_initterm(__xc_a, __xc_z)` call in the
    retail `__cinit` (LIBCMT's crt0dat.obj pushes `__xi_z, __xi_a` and then
    `__xc_z, __xc_a`, each pair right before its call)."""
    want_a, want_z = identities.by_name.get("___xc_a"), identities.by_name.get("___xc_z")
    if want_a and want_z:
        return min(want_a), min(want_z)
    cinit = identities.by_name.get("__cinit")
    if not cinit or len(cinit) != 1:
        return None
    body = expected.read_at(next(iter(cinit)), 0x40) or b""
    pairs = [(struct.unpack_from("<I", body, i + 6)[0] - expected.base,
              struct.unpack_from("<I", body, i + 1)[0] - expected.base)
             for i in range(len(body) - 10)
             if body[i] == 0x68 and body[i + 5] == 0x68 and body[i + 10] == 0xE8]
    return pairs[1] if len(pairs) >= 2 else None


def _initializer_span(identities: Identities, expected: Pe) -> tuple[int, int] | None:
    """[start, end) RVAs of the CRT's initializer and terminator tables
    (`.CRT$X*`, merged into `.data` in name order): from `__xc_a` to past
    `__xi_z`, the last pointer `__cinit` names, and the null-terminated
    `.CRT$XP*`/`.CRT$XT*` tables LINK sorts behind it."""
    cinit = identities.by_name.get("__cinit")
    bounds = retail_initializer_bounds(identities, expected)
    if not bounds:
        return None
    ends = [bounds[1]]
    if cinit and len(cinit) == 1:
        body = expected.read_at(next(iter(cinit)), 0x40) or b""
        ends += [struct.unpack_from("<I", body, i + 1)[0] - expected.base
                 for i in range(len(body) - 10)
                 if body[i] == 0x68 and body[i + 5] == 0x68 and body[i + 10] == 0xE8]
    end = max(ends) + 4
    # .CRT$XP* and .CRT$XT*: pointer runs, each closed by a null entry
    for _table in range(2):
        while (word := expected.read_at(end, 4)) and struct.unpack("<I", word)[0]:
            end += 4
        end += 4
    return bounds[0], end


def _same_initializer(c: Contribution, expected: Pe, rva: int, size: int) -> bool:
    """`c`'s section and the retail function at `rva` agree outside `c`'s
    relocated fields; the section may carry alignment padding after it.

    The retail function may also be LONGER than the section when the section
    ends in a jump: an image's function inventory that was read from the code
    (an editor's census) follows a tail jump into the body right behind it
    and counts both as one function. Under `/O1` the `<string>` guard is such
    a pair: 25 bytes ending `jmp $E<n>`, padding, then the 12-byte `atexit`
    registration the jump reaches (44 bytes in the inventory, two sections of
    32 and 16 in the object). The whole section, padding included, must then
    agree with retail."""
    raw = c.obj.section_bytes(c.section)
    if not size:
        return False
    if size > len(raw):
        body = len(raw.rstrip(b"\x90\xcc"))
        jump = body >= 5 and raw[body - 5] == 0xE9 and any(
            r.site == body - 4 and r.typ == _REL_REL32 for r in _fields(c))
        if not jump:
            return False
        size = len(raw)
    elif any(b not in (0x90, 0xCC) for b in raw[size:]):
        return False
    want = expected.read_at(rva, size)
    if not want or len(want) < size:
        return False
    skip = {i for r in _fields(c) for i in range(r.site, r.site + 4)}
    return all(raw[i] == want[i] for i in range(size) if i not in skip)


def _home(rvas: list[int], gap: int = 0x2000,
          sizes: dict[int, int] | None = None) -> tuple[int, int]:
    """The retail range an object's own code occupies: the longest run of its
    placed sections' sorted addresses with no step above `gap`. A step is
    measured from the END of the previous section when `sizes` gives it, so
    one function longer than `gap` (rmg's 8.7 KiB initializeObjectGenerators)
    does not cut its object's range in two."""
    sizes = sizes or {}
    best = run = (rvas[0], rvas[0], 1)
    for rva in rvas[1:]:
        near = rva - run[1] - sizes.get(run[1], 0) < gap
        run = (run[0], rva, run[2] + 1) if near else (rva, rva, 1)
        if run[2] > best[2]:
            best = run
    return best[0], best[1]


def _ordered_text(c: Contribution, names_at: dict[int, set[str]]) -> bool:
    """Whether the placed body is evidence of this object's section order."""
    return (c.retail is not None and c.section.name == ".text"
            and not c.mates and len(names_at.get(c.retail, ())) < 2)


def _homes(objects: dict[str, list[Contribution]],
           names_at: dict[int, set[str]] | None = None) -> dict[str, tuple[int, int]]:
    """{tag: the retail range of its `.text` code} for every object that has
    a function of its own source placed.

    The range is the `_home` of those functions. Header-inline and template
    bodies (`_select_any`) do not say where an object's code is: LINK keeps
    the first object's copy, so a small archive member (the Libraries' font)
    has more of them placed among the leading objects than it has code of its
    own, and in a small image every one of them is "near" the next. They
    only extend the range towards its neighbours: an object's tail of
    template members and deferred initializers is its own, up to the first
    function of the next object's source, and its lead begins behind the
    previous object's tail.

    Left out altogether: a section the candidate folded with another name
    (`mates`) or at a retail address known by two names (`names_at`), since
    a fold has one address for both bodies, inside one of the two objects
    (rmg_river's and rmg_road's identical `TRiverOp` and `TRoadOp` members,
    of which retail kept road's and river's by turns: an image's placements
    name such an address once, by the first unit's spelling, so river's
    `isBlocked` is "placed" at road's copy, behind RiverToolkit's code); and
    exception funclets, which LINK sorts into `.text$x` behind every `.text`.

    An object with no function of its own placed (the Libraries'
    gamecontext: initializers and two `bitset` members) takes the `_home` of
    its header bodies when that lies between the other objects' ranges, and
    has no range when it lies inside one (those bodies are another object's
    copies): the caller then reads its place from the candidate's link
    order."""
    names_at = names_at or {}
    core: dict[str, tuple[int, int]] = {}
    inline: dict[str, list[int]] = {}
    for tag, sections in objects.items():
        text = [c for c in sections if _ordered_text(c, names_at)]
        own = [c for c in text if not _select_any(c)]
        inline[tag] = [c.retail for c in text if _select_any(c)]
        if own:
            core[tag] = _home(sorted(c.retail for c in own),
                              sizes={c.retail: c.size for c in own})
    order = sorted(core, key=lambda tag: core[tag])
    out = {}
    before = -1                           # where the object before this one ends
    for i, tag in enumerate(order):
        low, high = core[tag]
        after = core[order[i + 1]][0] if i + 1 < len(order) else 1 << 32
        out[tag] = (min((rva for rva in inline[tag] if before < rva < low), default=low),
                    max((rva for rva in inline[tag] if high < rva < after), default=high))
        before = out[tag][1]
    taken = sorted(out.values())
    for tag, rvas in inline.items():
        if tag in core or not rvas:
            continue
        low, high = _home(sorted(rvas))
        if not any(a <= high and low <= b for a, b in taken):
            out[tag] = (low, high)
    return out


#: IMAGE_COMDAT_SELECT_ANY: an inline or template body any object may supply.
_SELECT_ANY = 2


def _select_any(c: Contribution) -> bool:
    """Whether `c` is a header-inline or template body (a select-any COMDAT),
    not a function of the object's own source.

    Its place in the object is not source order: `/YX` defers header-inline
    bodies to the end of the object (rmg.h's `~TRiverOp` lands between
    rmg_river's guard and its terrain masks), and the copy retail kept may be
    another object's. An ordinary function under `/Gy` is a no-duplicates
    COMDAT and keeps its order."""
    obj, section = c.obj, c.section
    if obj is None or not hasattr(obj, "data"):
        return False
    for symbol in obj.symbols.values():
        if symbol.section == section.index and symbol.storage_class == 3 \
                and symbol.value == 0 and symbol.aux_count and symbol.name == section.name:
            aux = symbol.offset + 18
            return len(obj.data) >= aux + 15 and obj.data[aux + 14] == _SELECT_ANY
    return False


def _initializer_targets(c: Contribution, rva: int, contribs: dict,
                         identities: Identities, expected: Pe, candidate: Pe) -> bool:
    """Check a reordered initializer against its linked bytes and already
    known targets. Never infer a placement from the fields being checked."""
    fields = list(_fields(c))
    start = c.candidate - candidate.base
    if (c.mates or not fields or not _holds(c, candidate, c.candidate)
            or len(expected.read_at(rva, c.size) or b"") != c.size
            or len(fields) != sum(r.section == c.section.index for r in c.obj.relocations)):
        return False
    for reloc in fields:
        symbol = c.obj.symbols[reloc.symbol_index]
        known = identities.lookup(unit_of(c.tag), symbol.name, symbol.storage_class == 3)
        if not known and symbol.storage_class == 3:
            # A local static can be unnamed in the retail inventory. Require
            # its original offset in an independently placed section.
            other = contribs.get((c.tag, symbol.section))
            if (other is None or other.retail is None or symbol.value >= other.size
                    or other.candidate != candidate.base + other.retail):
                return False
            known = {other.retail + symbol.value}
        target = _target(c, reloc, expected, rva)
        if known != {target - _addend(c, reloc)} or _target(c, reloc, candidate, start) != target:
            return False
    return True


def pair_initializers(contribs: dict[tuple[str, int], Contribution],
                      symbols: list[MapSymbol], identities: Identities,
                      expected: Pe, candidate: Pe) -> tuple[int, list[str]]:
    """Give a unit's unclaimed dynamic initializers (`_$E<n>`) their retail
    identity through the CRT initializer tables of the two images.

    VC6 numbers these functions per compiland and a header's statics yield
    one in every including unit, so no claim names them. Both links list them
    in `__xc_a`..`__xc_z` in object order, each object's own in source order,
    and an object's code normally keeps its section order in the image.
    An unplaced initializer is sought at the retail table entry that lies
    between the retail addresses of its nearest placed neighbours in its own
    object (the previous object's code when it leads its object, the next
    one's when it trails), and whose bytes agree outside the relocated
    fields. Within those limits a unit's initializers are aligned in order.
    What stays unpaired is tried again with the header-inline and template
    bodies (`_select_any`) left out of the neighbours: `/YX` moves them, and
    the copy retail kept may be another object's.
    LINK /ORDER can move an ordinary function across initializers, e.g.
    tryAddObject between the snow and swamp masks in rmg.obj. Retry in
    linked order only at the same unique CRT ordinal, checking every
    relocation against an already known target as well as both bodies.
    A folded body never bounds a window: rmg.obj emits _$E60 directly
    after completePlacement, but retail kept that body with its ICF mates
    at 0x49baf5, beyond the initializer at 0x499dae.
    The members of the toolchain's libraries are not paired here: their
    initializers are ten-byte thunks that agree with one another in every
    byte, and `place_siblings` computes their addresses instead.
    Returns the number of table entries left unpaired on either side and
    their description (`unpaired_initializers`, which `measure` asks again
    once every placing pass has run)."""
    tables = _initializer_tables(symbols, identities, expected, candidate)
    if tables is None:
        return 0, []
    got, want = tables
    sizes = dict(retail_code())
    placed = {c.retail for c in contribs.values() if c.retail is not None}
    free = [rva for rva in want if rva not in placed]
    run = {rva: position for position, rva in enumerate(got)}
    unique = len(got) == len(want) == len(run) == len(set(want))

    # Each object's code sections in emission order, and the retail range its
    # own code mostly occupies: a header COMDAT kept by an earlier object has
    # a retail address far outside it and is no neighbour.
    objects: dict[str, list[Contribution]] = defaultdict(list)
    for (tag, _index), c in sorted(contribs.items(), key=lambda item: item[0]):
        if c.code and c.candidate is not None:
            objects[tag].append(c)
    names_at = getattr(identities, "names_at", {})
    main = _homes(objects, names_at)
    order = sorted(main, key=lambda tag: main[tag])

    def pending(c: Contribution) -> bool:
        return (c.retail is None and _INITIALIZER.fullmatch(c.name) is not None
                and c.candidate - candidate.base in run)

    # Locate objects without placed code by their initializers, between the
    # linked starts of their neighbours' own ranges. A folded copy can lie
    # in another object's code: spellbookwindow's first map entry is in rmg,
    # just before random_object_placer, but its own code follows recruit.
    linked = sorted((min(c.candidate for c in objects[tag]
                         if _ordered_text(c, names_at) and low <= c.retail <= high), tag)
                    for tag, (low, high) in main.items())
    taken: set[int] = set()
    libraries = getattr(identities, "runtime_libraries", ())
    # Visit objects in CRT order, including ones whose only live code is
    # their initializers. Otherwise the next object's identical leading
    # masks can claim the first run in the gap. /YX can also put a later
    # table entry at an earlier code address, so keep both tables in order.
    by_run = {c.candidate - candidate.base: tag for tag, sections in objects.items()
              for c in sections if pending(c)}
    for tag in dict.fromkeys(by_run[rva] for rva in got if rva in by_run):
        sections = objects[tag]
        mine = [c for c in sections if pending(c)]
        if not mine:
            continue
        if _runtime_member(tag, libraries):
            continue                      # retail's own object: `place_siblings`
        if tag in main:
            i = order.index(tag)
            before = main[order[i - 1]][1] if i else 0
            after = main[order[i + 1]][0] if i + 1 < len(order) else 1 << 32
        else:
            at = bisect.bisect_left(linked, (min(c.candidate for c in mine),))
            before = main[linked[at - 1][1]][1] if at else 0
            after = main[linked[at][1]][0] if at < len(linked) else 1 << 32
        # Try all neighbours, then omit header-inline bodies, then use
        # LINK's section order with the stronger CRT and relocation checks.
        for bounds in ("object", "own", "linked"):
            mine = [c for c in mine if c.retail is None]
            if not mine:
                break
            if bounds == "linked":
                if not unique or tag not in main:
                    break
                sections = sorted(sections, key=lambda c: c.candidate)
            anchored = [None] * len(sections)
            if tag in main:
                low, high = main[tag]
                anchored = [c.retail if _ordered_text(c, names_at) and low <= c.retail <= high
                            and (bounds != "own" or not _select_any(c)) else None
                            for c in sections]
            windows = []
            for c in mine:
                at = sections.index(c)
                lower = next((r for r in reversed(anchored[:at]) if r is not None), before)
                upper = next((r for r in anchored[at + 1:] if r is not None), after)
                windows.append((lower, upper))
            paired = sorted(zip(mine, windows),
                            key=lambda item: run[item[0].candidate - candidate.base])
            mine = [c for c, _w in paired]
            windows = [w for _c, w in paired]
            pool = [rva for rva in free if before < rva < after and rva not in taken]
            same = [[windows[a][0] < rva < windows[a][1]
                     and _same_initializer(c, expected, rva, sizes.get(rva, 0))
                     and (bounds != "linked" or
                          (want[run[c.candidate - candidate.base]] == rva
                           and _initializer_targets(c, rva, contribs, identities,
                                                    expected, candidate)))
                     for rva in pool] for a, c in enumerate(mine)]
            _align(mine, pool, same, taken)
    place_siblings(contribs, expected, candidate, libraries)
    count, findings, _listing = unpaired_initializers(contribs, symbols, identities,
                                                      expected, candidate)
    return count, findings


def _initializer_tables(symbols: list[MapSymbol], identities: Identities, expected: Pe,
                        candidate: Pe) -> tuple[list[int], list[int]] | None:
    """(the candidate's, retail's) initializer table as RVAs, or None when
    either image's `__xc_a`..`__xc_z` is unknown."""
    by_name = {s.name: s.va for s in symbols}
    got_a, got_z = by_name.get("___xc_a"), by_name.get("___xc_z")
    bounds = retail_initializer_bounds(identities, expected)
    if not got_a or not got_z or bounds is None:
        return None
    return (_initializer_table(candidate, got_a - candidate.base, got_z - candidate.base),
            _initializer_table(expected, *bounds))


def unpaired_initializers(contribs: dict, symbols: list[MapSymbol], identities: Identities,
                          expected: Pe, candidate: Pe) -> tuple[int, list[str], list[str]]:
    """The initializer table entries with no counterpart in the other image:
    (their number, one line per unit, one line per entry).

    A candidate entry is unpaired while its function has no retail address;
    a retail entry while no candidate contribution is placed on it. A retail
    entry is located by the functions of the objects' own sources placed
    around it: `in X` between two functions of one unit, `between X and Y`
    where X's last function precedes it and Y's first follows (X's trailing
    guard, Y's leading `terrain.h` masks, or a functionless object linked
    between the two). The per-entry lines name what a candidate initializer
    references and show a retail one's size and first bytes, which is enough
    to tell a `terrain.h` mask, a `<string>` guard and a thunk apart."""
    tables = _initializer_tables(symbols, identities, expected, candidate)
    if tables is None:
        return 0, [], []
    got, want = tables
    sizes = dict(retail_code())
    code: dict[int, Contribution] = {}
    objects: dict[str, list[Contribution]] = defaultdict(list)
    covered = set()
    for (tag, _index), c in sorted(contribs.items(), key=lambda item: str(item[0])):
        if not c.code or c.candidate is None:
            continue
        code.setdefault(c.candidate - candidate.base, c)
        objects[tag].append(c)
        if c.retail is not None:
            covered.add(c.retail)
    own = sorted((c.retail, tag) for tag, sections in objects.items() for c in sections
                 if c.retail is not None and c.section.name == ".text"
                 and not _select_any(c) and not _INITIALIZER.fullmatch(c.name))
    starts = [rva for rva, _tag in own]
    totals: Counter = Counter()
    left: Counter = Counter()
    listing = []
    for rva in got:
        c = code.get(rva)
        unit = unit_of(c.tag) if c is not None else "?"
        totals[unit] += 1
        if c is not None and c.retail is not None:
            continue
        left[unit] += 1
        names = []
        for reloc in (_fields(c) if c is not None else ()):
            name = c.obj.symbols[reloc.symbol_index].name
            if name not in names:
                names.append(name)
        listing.append(f"candidate {unit} {c.name if c is not None else '?'} "
                       f"{rva + candidate.base:#x} ({c.size if c is not None else 0} B): "
                       + (", ".join(names[:4]) or "no relocated field"))
    findings = [f"candidate {unit}: {count} of {totals[unit]} initializer(s) without a "
                f"retail counterpart" for unit, count in sorted(left.items())]
    lost: Counter = Counter()
    for rva in want:
        if rva in covered:
            continue
        k = bisect.bisect_right(starts, rva)
        before = unit_of(own[k - 1][1]) if k else None
        after = unit_of(own[k][1]) if k < len(own) else None
        where = ("?" if before is None and after is None else
                 f"in {before}" if before == after else
                 f"before {after}" if before is None else
                 f"after {before}" if after is None else
                 f"between {before} and {after}")
        lost[where] += 1
        size = sizes.get(rva, 0)
        body = expected.read_at(rva, min(size, 24) or 16) or b""
        listing.append(f"retail {where} {rva + expected.base:#x} ({size} B): {body.hex()}")
    findings += [f"retail {where}: {count} initializer(s) no candidate runs"
                 for where, count in sorted(lost.items())]
    return sum(left.values()) + sum(lost.values()), findings, listing


def _align(mine: list[Contribution], pool: list[int], same: list[list[bool]],
           taken: set[int]) -> None:
    """Give `mine`, in order, the retail addresses of `pool` (in order) that
    `same` allows, as many as possible (a longest common subsequence)."""
    for a, b in _matching_pairs(same):
        mine[a].retail = pool[b]
        taken.add(pool[b])


def _import_table(c: Contribution) -> bool:
    """Whether `c` is a piece of the import tables LINK builds (an import
    library's `.idata$2` descriptor, its null thunks): every field in it is
    an image-relative address the layout moves, and the `imports` region
    compares the tables by what they say."""
    return c.section.name.startswith(".idata")


def stale_objects(objs_dir: Path, identities: Path, delinked: Path | None = None) -> list[str]:
    """Objects compiled after the last delink run.

    `build/gen/address_identities.tsv` (homm3.delink.reloc_pairing) names
    unit-local bodies by their symbols of the compile it saw: `_$E22` as the
    body of rmg_river's pattern-table initializer, an anonymous namespace's
    fold-mates. A recompile renumbers or respells them, and until `homm3
    delink --unit` has run the old row gives the new symbol of that name a
    wrong retail address. Every delink run rebuilds the table from every
    unit's current object, but leaves the file alone when its content did
    not change, so the table's own time is not the run's: the run rewrites
    each object of `delinked` (build/delink), and the newest time of either
    is when the table last agreed with the objects. Returns the units
    compiled since."""
    if not identities.is_file() or not objs_dir.is_dir():
        return []
    written = identities.stat().st_mtime
    if delinked is not None and delinked.is_dir():
        written = max([written, *(path.stat().st_mtime for path in delinked.iterdir()
                                  if path.suffix.lower() == ".obj")])
    return sorted(path.stem for path in objs_dir.iterdir()
                  if path.suffix.lower() == ".obj" and path.stat().st_mtime > written)


def layout_sizes(expected: Pe, candidate: Pe, slots: list,
                 uninitialized: list) -> dict[str, int]:
    """The file's layout figures: `section-sizes`, the summed |difference| of
    each section's VirtualSize and SizeOfRawData (a section only one image
    has counts whole), and `bss-size`, the |difference| of the uninitialized
    tail of `.data`, from the lowest placed `.bss` symbol (retail: its
    retail address; candidate: the lowest uninitialized contribution) to the
    section's end. (`size`, the file size difference, is `raw_regions`'.)"""
    want = {name: (vsize, rawsize) for name, _rva, vsize, _raw, rawsize in expected.sections}
    got = {name: (vsize, rawsize) for name, _rva, vsize, _raw, rawsize in candidate.sections}
    sizes = sum(abs(want.get(n, (0, 0))[i] - got.get(n, (0, 0))[i])
                for n in set(want) | set(got) for i in (0, 1))

    def tail(image: Pe, starts: list[int]) -> int:
        data = image.section(".data")
        if data is None:
            return 0
        _name, rva, vsize, _raw, _rawsize = data
        inside = [a for a in starts if rva <= a < rva + vsize]
        return rva + vsize - min(inside) if inside else 0
    retail_tail = tail(expected, [s.retail for s in slots if s.retail is not None])
    candidate_tail = tail(candidate, [c.candidate - candidate.base for c in uninitialized])
    return {"section-sizes": sizes, "bss-size": abs(retail_tail - candidate_tail)}


_FILL = (0x00, 0xCC, 0x90)


def padding_difference(placed: list[tuple[int, int, int]], expected: Pe, candidate: Pe,
                       widest: int = 64) -> tuple[int, list[str]]:
    """(differing bytes, findings) of the fill between neighbours: for two
    contributions adjacent in both images, retail's gap (when it is fill,
    and narrower than `widest`) against the candidate's, byte by byte; a
    length difference counts. `placed`: (retail RVA, candidate VA, size)."""
    by_retail = sorted(set(placed))
    by_candidate = sorted(by_retail, key=lambda p: (p[1], p[0]))
    next_candidate = {a: b for a, b in zip(by_candidate, by_candidate[1:])}
    total, rows = 0, []
    for a, b in zip(by_retail, by_retail[1:]):
        if next_candidate.get(a) != b:
            continue
        start, end = a[0] + a[2], b[0]
        cstart, cend = a[1] + a[2], b[1]
        if not 0 < end - start < widest or cend < cstart or \
                _output_section(expected, a[0]) != _output_section(expected, b[0]):
            continue
        want = expected.read_at(start, end - start) or b""
        if not want or any(byte not in _FILL for byte in want):
            continue                    # retail holds data there, not fill
        got = candidate.read_at(cstart - candidate.base, cend - cstart) or b""
        diff = _differing(want, got)
        if diff:
            total += diff
            rows.append(f"{start + expected.base:#x}..{end + expected.base:#x} fill "
                        f"{want.hex()} vs {got.hex() or '-'}")
    return total, rows


def _masked(blob: bytes, address: int, image: Pe) -> bytes:
    """A regular expression for `blob` (at VA `address`) with every aligned
    4-byte field that holds an address of `image` left open."""
    out, i = [], 0
    low, high = image.base, image.base + max(r + max(v, s) for _n, r, v, _w, s in image.sections)
    while i < len(blob):
        if (address + i) % 4 == 0 and i + 4 <= len(blob) and \
                low <= struct.unpack_from("<I", blob, i)[0] < high:
            out.append(b"(?s:....)")
            i += 4
        else:
            out.append(re.escape(blob[i:i + 1]))
            i += 1
    return b"".join(out)


def data_absent(expected: Pe, candidate: Pe, retail_cover: list[tuple[int, int]],
                candidate_cover: list[tuple[int, int]],
                excluded: list[tuple[int, int]]) -> tuple[int, list[str]]:
    """(nonzero bytes, findings) of retail's initialized data that no placed
    contribution covers and that the candidate does not hold either: a run
    of retail `.rdata`/`.data` file bytes outside `retail_cover` (RVA
    ranges) and `excluded` (the import and initializer tables) counts unless
    its bytes, address fields left open, occur in the candidate's bytes of
    the same section outside `candidate_cover` (VA ranges; data the map
    names nowhere, such as a library's static strings, is paired by
    content that way)."""
    total, rows = 0, []
    for name, rva, vsize, raw, rawsize in expected.sections:
        if name not in (".rdata", ".data"):
            continue
        filed = min(vsize, rawsize)
        mark = bytearray(filed)
        for lo, hi in [*retail_cover, *excluded]:
            for k in range(max(lo, rva) - rva, min(hi, rva + filed) - rva):
                mark[k] = 1
        twin = candidate.section(name)
        pool = b""
        if twin is not None:
            cmark = bytearray(min(twin[2], twin[4]))
            for lo, hi in candidate_cover:
                lo, hi = lo - candidate.base - twin[1], hi - candidate.base - twin[1]
                for k in range(max(lo, 0), min(hi, len(cmark))):
                    cmark[k] = 1
            data = candidate.data[twin[3]:twin[3] + len(cmark)]
            pool = bytes(b if not m else 0 for b, m in zip(data, cmark))
        k = 0
        body = expected.data[raw:raw + filed]
        while k < filed:
            if mark[k] or not body[k]:
                k += 1
                continue
            j = k
            while j < filed and not mark[j] and (body[j] or any(body[j:j + 4])):
                j += 1
            # a run that ends inside an aligned word ends in that word's
            # zero bytes: take them, so that an address whose high byte is
            # zero (0x0045480b) is a whole field and left open like any other
            while (rva + j) % 4 and j < filed and not mark[j]:
                j += 1
            run = body[k:j]
            nonzero = sum(1 for b in run if b)
            if not (pool and re.search(_masked(run, rva + k + expected.base, expected), pool)):
                total += nonzero
                rows.append(f"{rva + k + expected.base:#x} {name} {j - k} B "
                            f"({nonzero} nonzero)")
            k = j
    return total, rows


def ledger_scores() -> dict[int, float]:
    out = {}
    for line in (ROOT / _image_path("config/match_baseline.tsv")).read_text().splitlines():
        cells = line.split("\t")
        if len(cells) > 5 and cells[5].startswith("0x"):
            # CUR is `-` for a banked body the current compile lacks: its MAX
            # stands for it
            out[int(cells[5], 16)] = float(cells[2] if cells[2] != "-" else cells[3])
    return out


def retail_code(path: Path = ROOT / _image_path("config/retail/functions.tsv")
                ) -> list[tuple[int, int]]:
    from homm3.core.tsv import read as read_tsv
    return [(int(r["rva"], 16), int(r["size"])) for r in read_tsv(path)[2]]


@dataclass
class Report:
    counts: dict[str, int]
    details: dict[str, list[str]]
    #: code-unplaced bytes by `unplaced_key`, gated against config/link_unplaced.tsv
    unplaced: dict[tuple[str, str], int] = field(default_factory=dict)
    #: (retail RVA, candidate VA, bytes, part of a non-exact function) of
    #: every placed contribution with bytes, which `homm3 verify exe-diff`
    #: pairs addresses through
    placed: list[tuple[int, int, int, bool]] = field(default_factory=list)


_INITIALIZER = re.compile(r"_\$E\d+")
_ANONYMOUS = re.compile(r"\?%[^@]*")


def unplaced_key(c: Contribution) -> tuple[str, str]:
    """A stable ledger key for an unplaced code contribution: VC6 numbers a
    unit's dynamic initializers (`_$E<n>`) in source order, so they share one
    row per unit; an anonymous namespace spells the build path, which is
    dropped; an ICF-folded group is named by its lowest name, whichever copy
    LINK kept, and only unit-local names keep their unit."""
    unit = unit_of(c.tag)
    if _INITIALIZER.fullmatch(c.name):
        return unit, "_$E*"
    name = _ANONYMOUS.sub("?%anon", min((c.name, *c.mates)))
    return (unit if "?%anon" in name or name.startswith("_$") else "*"), name


def _output_section(image, rva: int) -> str | None:
    """The name of the image section that holds `rva`."""
    return next((name for name, start, vsize, _raw, rawsize in image.sections
                 if start <= rva < start + max(vsize, rawsize)), None)


#: How many placed contributions `place_between` tries as a chain's end on
#: each side of an unplaced one.
_BETWEEN_ANCHORS = 6


def place_between(contribs: dict, expected: Pe, candidate: Pe) -> int:
    """Place initialized data that nothing placed names by the layout around it.

    Some data has no identity from a name or from a reference: a GUID of
    uuid.lib whose only reader LINK dropped as an unreferenced COMDAT (the
    member stays, its `.rdata` is no COMDAT), LIBCMT fpexcept.obj's function
    name strings (their table is a function-local static no kept code
    reads), a table that only a function with differing bytes reads.

    LINK lays the contributions of an output section out one behind another,
    each on its own alignment. The candidate's layout between two placed
    contributions is therefore a chain that can be replayed from the first
    one's retail address: each link on its alignment behind its predecessor
    (a stretch no contribution accounts for, a section of statics the map
    does not list, keeps its length), the replay arriving exactly at the
    second one's retail address. Then nothing between the two changed size
    and every link has a computed retail address. An unplaced link takes it
    when retail holds its bytes there outside the relocated fields, which
    fails wherever retail's object lays its data out differently (the Victor
    tables).

    A placed COMDAT inside the chain need not agree with the replay: its
    identity is the copy retail kept, which may be another object's, so it
    counts as a link of its size and the next placed contributions are
    tried as the chain's end, `_BETWEEN_ANCHORS` on each side, nearest
    first. A placed non-COMDAT section that disagrees ends the search on its
    side: the layouts differ there. Contributions that share a candidate
    address (identical copies of one COMDAT, of which LINK kept one) are one
    link and take one place: the placed copy's, where one of them has an
    identity. Code is not placed this way: every code identity comes from a
    name, a table or a reference. Returns the number of contributions placed."""
    links: dict[int, list[Contribution]] = defaultdict(list)
    for c in contribs.values():
        if c.candidate is not None and c.size and c.obj is not None and not c.code \
                and not c.uninitialized and not _import_table(c):
            links[c.candidate].append(c)
    order = sorted(links)

    def up(address: int, c: Contribution) -> int:
        align = _alignment(c.section)
        return -(-address // align) * align

    def anchors(indices) -> list[tuple[int, int]]:
        """(index, retail RVA) of the placed links met along `indices`, up to
        the first non-COMDAT one."""
        out: list[tuple[int, int]] = []
        for index in indices:
            group = links[order[index]]
            rvas = sorted({c.retail for c in group if c.retail is not None})
            out += [(index, rva) for rva in rvas]
            if len(out) >= _BETWEEN_ANCHORS or any(
                    c.retail is not None and not c.section.characteristics & _COMDAT
                    for c in group):
                break
        return out

    def replay(start: int, rva: int, stop: int) -> dict[int, int] | None:
        """{index: retail RVA} of the links behind `start` up to `stop`."""
        head = links[order[start]][0]
        end, at = order[start] + head.size, rva + head.size
        out = {}
        for index in range(start + 1, stop + 1):
            head = links[order[index]][0]
            gap = order[index] - up(end, head)
            here = up(at, head) + gap
            if gap < 0 or here % _alignment(head.section):
                return None
            out[index] = here
            end, at = order[index] + head.size, here + head.size
        return out

    def agrees(c: Contribution, rva: int) -> bool:
        if not _fits(c, expected, rva):
            return False
        got = candidate.read_at(c.candidate - candidate.base, c.size)
        want = expected.read_at(rva, c.size)
        if not got or not want or len(got) < c.size or len(want) < c.size:
            return False
        skip = {i for r in _fields(c) for i in range(r.site, r.site + 4)}
        return all(got[i] == want[i] for i in range(c.size) if i not in skip)

    def place(index: int) -> int | None:
        ends = anchors(range(index + 1, len(order)))
        for start, rva in anchors(range(index - 1, -1, -1)):
            for stop, want in ends:
                found = replay(start, rva, stop)
                if found is not None and found[stop] == want:
                    return found[index]
        return None

    placed = 0
    for index, address in enumerate(order):
        group = links[address]
        rvas = {c.retail for c in group if c.retail is not None}
        if len(rvas) > 1:
            continue
        rva = next(iter(rvas)) if rvas else place(index)
        if rva is None:
            continue
        for c in group:
            if c.retail is None and agrees(c, rva):
                c.retail = rva
                placed += 1
    return placed


#: VC6's name for a string literal's COMDAT (`??_C@_0` narrow, `??_C@_1` wide).
_LITERAL = "??_C@"


def place_literals(contribs: dict, expected: Pe, candidate: Pe) -> int:
    """Place string literals by their bytes.

    A string literal is a COMDAT of its own (`??_C@...`) with no relocated
    field, so nothing but a reference names it, and the only references to
    some literals are in functions whose bytes differ (rmg's
    `writeMapHeader` and `loadTemplates`). Its bytes say where it is when
    they are unique on both sides: the candidate holds them at one address
    only (identical copies of one literal share it), and retail's output
    section of the same name holds them exactly once, on the literal's
    alignment and outside every placed contribution. Returns the number of
    contributions placed."""
    groups: dict[int, list[Contribution]] = defaultdict(list)
    for c in contribs.values():
        if c.candidate is not None and c.obj is not None and c.size and not c.code \
                and not c.uninitialized and c.name.startswith(_LITERAL) \
                and not any(True for _ in _fields(c)):
            groups[c.candidate].append(c)
    holders: dict[bytes, list[int]] = defaultdict(list)
    for address, group in groups.items():
        raw = candidate.read_at(address - candidate.base, group[0].size)
        if raw and len(raw) == group[0].size:
            holders[raw].append(address)
    spans = sorted((c.retail, c.retail + c.size) for c in contribs.values()
                   if c.retail is not None and c.size and not c.uninitialized)
    starts = [start for start, _end in spans]

    def occupied(rva: int, size: int) -> bool:
        index = bisect.bisect_right(starts, rva + size - 1) - 1
        while index >= 0 and spans[index][1] > rva:
            if spans[index][1] > spans[index][0]:
                return True
            index -= 1
        return False

    images: dict[str, tuple[int, bytes]] = {}
    placed = 0
    for raw, addresses in holders.items():
        if len(addresses) != 1:
            continue
        group = groups[addresses[0]]
        if any(c.retail is not None for c in group):
            continue
        home = _output_section(candidate, addresses[0] - candidate.base)
        if home not in images:
            section = expected.section(home) if home else None
            if section is None:
                images[home] = (0, b"")
            else:
                _name, start, vsize, _raw, rawsize = section
                images[home] = (start, expected.read_at(start, min(vsize, rawsize)) or b"")
        start, data = images[home]
        at = data.find(raw)
        if at < 0 or data.find(raw, at + 1) >= 0:
            continue
        rva = start + at
        if rva % _alignment(group[0].section) or occupied(rva, len(raw)) \
                or not _fits(group[0], expected, rva):
            continue
        for c in group:
            c.retail = rva
            placed += 1
        spans.insert(bisect.bisect_left(spans, (rva, rva + len(raw))), (rva, rva + len(raw)))
        starts = [s for s, _e in spans]
    return placed


def data_layout(linked: list, expected: Pe, candidate: Pe
                ) -> tuple[int, int, list[str], list[str]]:
    """(order breaks, spacing differences, their detail lines) of the
    initialized data contributions `linked` (in the candidate's address
    order), read within each output section.

    `data` compares every contribution at its own retail address, so it
    cannot see two contributions of one object that the candidate emits in
    the other order, or padding and unplaced bytes between them: the raw
    sections differ although `data` is 0. A break is a contribution whose
    retail address lies below its candidate predecessor's (the data
    counterpart of `code-order`); a spacing difference is a pair, in
    order, whose gap differs between the images (padding, alignment, or a
    contribution only one image has between them); the pair behind a break
    is not compared. An unplaced contribution ends the pair it sits in
    (`data-unplaced` counts it)."""
    breaks: list[str] = []
    spacing: list[str] = []
    previous = None
    broken = False
    for c in linked:
        if c.retail is None:
            previous = None
            continue
        after_break, broken = broken, False
        if previous is not None:
            same = (_output_section(candidate, previous.candidate - candidate.base)
                    == _output_section(candidate, c.candidate - candidate.base))
            if same and c.retail < previous.retail:
                broken = True
                breaks.append(f"{c.retail + expected.base:#x} {c.tag} {c.name} "
                              f"follows {previous.retail + expected.base:#x} "
                              f"{previous.tag} {previous.name}")
            elif same and not after_break:
                got = c.candidate - (previous.candidate + previous.size)
                want = c.retail - (previous.retail + previous.size)
                if got != want:
                    spacing.append(f"{c.retail + expected.base:#x} {c.tag} {c.name}: "
                                   f"gap {got} B after {previous.tag} {previous.name}, "
                                   f"retail {want} B")
        previous = c
    return len(breaks), len(spacing), breaks, spacing


def measure(candidate_path: Path = CANDIDATE) -> Report:
    retail = common.load_image()[0].data
    edits = read_edits()
    view, findings = link_view(bytes(retail), edits)
    expected = Pe.read(view)
    candidate = Pe.read(candidate_path.read_bytes())
    details: dict[str, list[str]] = defaultdict(list)
    details["edits"] = findings
    counts = raw_regions(expected, candidate)
    # the file comparison reads retail as LINK wrote it, import rules included
    linked, more = linked_view(bytes(retail), edits)
    details["edits"] = more
    counts.update(file_segments(Pe.read(linked), candidate, candidate_date(candidate_path)))
    counts["rich"], details["rich"] = rich_difference(expected.data, candidate.data)
    counts["imports"], details["imports"] = import_difference(expected, candidate, edits)
    counts["imports-pull"], counts["imports-pull-of"], details["imports-pull"] = \
        pull_order_difference(expected, candidate, edits)

    symbols = read_map(candidate_path.with_suffix(".map"))
    from homm3.build.link import retail_line
    from homm3.core.cc_wrap import msvc_dir
    line = retail_line()
    searched = [ROOT / folder for folder in (line.libpaths if line else ())]
    lib_dirs = [candidate_path.parent, *searched, msvc_dir() / "lib"]
    identities = Identities(lib_dirs)
    details["stale"] = stale_objects(ROOT / _image_path("build/objdiff/base"),
                                     ROOT / _image_path("build/gen/address_identities.tsv"),
                                     ROOT / _image_path("build/delink"))
    contribs = contributions(symbols, identities, ROOT / _image_path("build/objdiff/base"),
                             lib_dirs)
    import_thunks(contribs, symbols, identities, candidate)
    place_candidate(contribs, candidate)
    counts["initializers"], details["initializers"] = pair_initializers(
        contribs, symbols, identities, expected, candidate)
    place_handlers(contribs, expected, candidate)
    place_cleanups(contribs, expected, candidate)
    counts["placement-conflicts"] = propagate(contribs, expected, candidate)
    place_literals(contribs, expected, candidate)
    while place_referenced(contribs, expected, candidate) \
            + place_siblings(contribs, expected, candidate, identities.runtime_libraries) \
            + place_between(contribs, expected, candidate):
        counts["placement-conflicts"] = propagate(contribs, expected, candidate)
    counts["initializers"], details["initializers"], details["initializer-list"] = \
        unpaired_initializers(contribs, symbols, identities, expected, candidate)
    counts["bss-conflicts"], details["bss-conflicts"], slots = place_uninitialized(
        contribs, expected, candidate, identities)
    counts["bss-misplaced"], details["bss-misplaced"] = bss_layout(slots, expected)
    linked = [c for c in contribs.values() if c.candidate is not None]
    translate = Translator(linked, symbols, identities, expected, candidate, slots)
    scores = ledger_scores()
    for region in ("code-exact", "code-nonexact", "code-nonexact-size",
                   "code-nonexact-aligned", "code-unplaced", "data",
                   "data-unplaced", "untranslated", "target-elsewhere"):
        counts[region] = 0
    census = dict(retail_code())
    seen: set[tuple[int, int | None]] = set()
    unplaced: dict[tuple[str, str], int] = {}
    covered: list[tuple[int, int]] = []
    order = []
    data_order: list[Contribution] = []
    for c in sorted(linked, key=lambda c: (c.candidate, c.tag, c.section.index)):
        if c.uninitialized:
            continue                    # no bytes: placed for its references only
        if _import_table(c):
            continue                    # compared by the `imports` region
        if (c.candidate, c.retail) in seen:
            continue                                  # an ICF-folded twin
        seen.add((c.candidate, c.retail))
        if c.retail is None:
            if not c.code:
                data_order.append(c)
            region = "code-unplaced" if c.code else "data-unplaced"
            counts[region] += c.size
            details[region].append(f"{c.candidate:#x} {c.tag} {c.section.name} "
                                   f"{c.name} ({c.size} B)")
            if c.code:
                key = unplaced_key(c)
                unplaced[key] = unplaced.get(key, 0) + c.size
            continue
        if c.code:
            order.append((c.candidate, c.retail, c))
            covered.append((c.retail, c.retail + c.size))
        else:
            data_order.append(c)
        diff, unknown, elsewhere = compare(c, expected, candidate, translate, identities)
        counts["untranslated"] += unknown
        counts["target-elsewhere"] += elsewhere
        if unknown:
            details["untranslated"].append(f"{c.retail + expected.base:#x} {c.tag} {c.name}: "
                                           f"{unknown} field(s)")
        nonexact = c.code and (scores.get(c.retail, 100.0) < 100.0 or c.nonexact)
        if nonexact:
            # the function's retail extent, and what differs once the two
            # are aligned (`diff` compares position by position)
            extent = census.get(c.retail, c.size) if c.retail in scores else c.size
            aligned = aligned_difference(c, extent, expected, candidate, translate,
                                         identities) if diff or extent != c.size else 0
            counts["code-nonexact-size"] += extent
            counts["code-nonexact-aligned"] += aligned
            if diff or aligned:
                details["code-nonexact"].append(
                    f"{c.retail + expected.base:#x} {c.tag} {c.name}: {diff} B position by "
                    f"position, {aligned} B aligned, of {extent} B"
                    + (f" (candidate {c.size} B)" if extent != c.size else ""))
            counts["code-nonexact"] += diff
            continue
        if not diff:
            continue
        line = f"{c.retail + expected.base:#x} {c.tag} {c.name}: {diff} B"
        if not c.code:
            counts["data"] += diff
            details["data"].append(line)
        else:
            counts["code-exact"] += diff
            details["code-exact"].append(line)
    breaks = 0
    for (_a, ra, ca), (_b, rb, cb) in zip(order, order[1:]):
        if rb < ra:
            breaks += 1
            details["code-order"].append(
                f"{cb.retail + expected.base:#x} {cb.tag} {cb.name} follows "
                f"{ca.retail + expected.base:#x} {ca.tag} {ca.name}")
    counts["code-order"] = breaks
    counts["data-order"], counts["data-spacing"], details["data-order"], \
        details["data-spacing"] = data_layout(data_order, expected, candidate)
    covered.sort()
    starts = [a for a, _b in covered]
    absent = 0
    text = expected.section(".text")
    for rva, size in retail_code():
        if not text[1] <= rva < text[1] + text[2]:
            continue
        index = bisect.bisect_right(starts, rva) - 1
        if index >= 0 and covered[index][0] <= rva < covered[index][1]:
            continue
        absent += size
        details["code-absent"].append(f"{rva + expected.base:#x} ({size} B)")
    counts["code-absent"] = absent
    rsrc_want, rsrc_got = expected.section(".rsrc"), candidate.section(".rsrc")
    if rsrc_got is None:
        counts["rsrc"] = rsrc_want[2]
    else:
        a = expected.data[rsrc_want[3]:rsrc_want[3] + rsrc_want[2]]
        b = candidate.data[rsrc_got[3]:rsrc_got[3] + rsrc_got[2]]
        counts["rsrc"] = _rsrc_difference(a, rsrc_want[1], b, rsrc_got[1])
    # Denominators for the README's progress line (not regions: nothing
    # gates on them). Retail's code is .text's virtual size; its
    # initialized data is the file-backed part of .rdata and .data.
    counts["retail-code"] = text[2]
    counts["retail-data"] = sum(min(vsize, rawsize) for name, _rva, vsize, _raw, rawsize
                                in expected.sections if name in (".rdata", ".data"))
    counts["retail-rsrc"] = rsrc_want[2]
    bytes_placed = [c for c in linked if c.retail is not None and not c.uninitialized]
    counts.update(layout_sizes(expected, candidate, slots,
                               [c for c in linked if c.uninitialized]))
    counts["padding"], details["padding"] = padding_difference(
        [(c.retail, c.candidate, c.size) for c in bytes_placed], expected, candidate)
    excluded = []
    from homm3.verify.exe_diff import Image, import_area
    area = import_area(Image.read(expected.data))
    if area:
        excluded.append((area[0] - expected.base, area[1] - expected.base))
    iat = expected.directory(12)
    if iat[0]:
        excluded.append((iat[0], iat[0] + iat[1]))
    bounds = _initializer_span(identities, expected)
    if bounds:
        excluded.append(bounds)
    counts["data-absent"], details["data-absent"] = data_absent(
        expected, candidate, [(c.retail, c.retail + c.size) for c in bytes_placed],
        [(c.candidate, c.candidate + c.size) for c in linked if not c.uninitialized],
        excluded)
    placed = sorted({(c.retail, c.candidate, c.size,
                      bool(c.code and (c.nonexact or scores.get(c.retail, 100.0) < 100.0)))
                     for c in linked if c.retail is not None and not c.uninitialized})
    return Report(counts, details, unplaced, placed)


def _rsrc_difference(want: bytes, want_rva: int, got: bytes, got_rva: int) -> int:
    """Resource bytes compared after rebasing the data-entry RVAs."""
    def rebased(blob: bytes, rva: int) -> bytes:
        out = bytearray(blob)

        def walk(at: int) -> None:
            named, ids = struct.unpack_from("<HH", blob, at + 12)
            for i in range(named + ids):
                _name, child = struct.unpack_from("<II", blob, at + 16 + 8 * i)
                if child & 0x80000000:
                    walk(child & 0x7FFFFFFF)
                else:
                    data = struct.unpack_from("<I", blob, child)[0]
                    struct.pack_into("<I", out, child, data - rva)
        try:
            walk(0)
        except struct.error:
            pass
        return bytes(out)
    return _differing(rebased(want, want_rva), rebased(got, got_rva))


# --------------------------------------------------------------- ceiling ---

HEADER = ("# Highest count each gated region of `homm3 verify link-diff` may reach.\n"
          "# Written by `homm3 verify link-diff --update`; lower it when the link\n"
          "# moves closer to retail, never raise it to admit a regression.\n"
          "region\tcount\n")


def read_ceiling(path: Path = CEILING) -> dict[str, int]:
    if not path.is_file():
        return {}
    from homm3.core.tsv import read as read_tsv
    return {row["region"]: int(row["count"]) for row in read_tsv(path)[2]}


def write_ceiling(counts: dict[str, int], path: Path = CEILING) -> None:
    path.write_text(HEADER + "".join(f"{name}\t{counts[name]}\n"
                                     for name in gated() + TRACKED))


def tracked_rises(report: Report, ceiling: dict[str, int]) -> list[str]:
    """TRACKED regions above their banked count (reported, not fatal)."""
    return [f"{name}: {report.counts[name]} > banked {ceiling[name]}"
            for name in TRACKED if name in ceiling and report.counts[name] > ceiling[name]]


def gate_findings(report: Report, ceiling: dict[str, int],
                  unplaced: dict[tuple[str, str], tuple[int, str]] | None = None) -> list[str]:
    out = list(report.details.get("edits", []))
    for name in gated():
        count = report.counts[name]
        limit = ceiling.get(name)
        if limit is None:
            out.append(f"{name}: {count}, no banked ceiling")
        elif count > limit:
            out.append(f"{name}: {count} > ceiling {limit}")
    if unplaced is not None:
        out += unplaced_findings(report, unplaced)
    return out


# ------------------------------------------------------------ link state ---

STATE = ROOT / _image_path("config/link_state.tsv")
#: Regions recorded for the README, in order: the gated and tracked
#: regions, the informational ones the progress line uses, and its
#: denominators.
STATE_REGIONS = GATED + LAYOUT + TRACKED + ("code-nonexact", "code-nonexact-size",
                                   "code-nonexact-aligned", "initializers",
                                   "retail-code", "retail-data", "retail-rsrc")
STATE_HEADER = ("# The last full build's `homm3 verify link-diff` counts for this image. The\n"
                "# `file:` rows (the linked file against retail per PE segment, same-offset\n"
                "# bytes and sizes, `file:measured` the candidate's date) are what the\n"
                "# README's linked-executable line renders; `homm3 verify exe-diff\n"
                "# --write-state [--candidate PATH]` rewrites them alone. Not a gate.\n"
                "region\tcount\n")


def candidate_date(path: Path) -> int:
    """The candidate file's date (UTC) as YYYYMMDD."""
    import time
    return int(time.strftime("%Y%m%d", time.gmtime(path.stat().st_mtime)))


def write_state(report: Report, path: Path = STATE) -> None:
    path.write_text(STATE_HEADER + "".join(
        f"{name}\t{report.counts[name]}\n"
        for name in (*STATE_REGIONS, *(k for k in report.counts if k.startswith(FILE_PREFIX)))
        if name in report.counts))


def write_file_state(figures: dict[str, int], path: Path = STATE) -> None:
    """Replace a state's `file:` rows with `figures`, keeping the others (an
    image whose full build is held keeps its last link-diff counts)."""
    kept = {k: v for k, v in (read_state(path) if path.is_file() else {}).items()
            if not k.startswith(FILE_PREFIX)}
    write_state(Report({**kept, **figures}, {}), path)


def read_state(path: Path = STATE) -> dict[str, int]:
    return read_ceiling(path)


def file_summary(state: dict[str, int]) -> str | None:
    """One line: the whole file and each section, identical bytes at the
    same file offset, and whether the sizes agree (None without figures)."""
    rows = {row["name"]: row for row in file_figures(state)}
    whole = rows.get("file")
    if not whole or not whole.get("bytes"):
        return None
    pct = lambda row: 100.0 * row["same"] / row["bytes"] if row["bytes"] else 100.0
    sized = [row for row in rows.values() if row["name"] != "file"]
    off = [row["name"] for row in sized
           if row["size"] != row["candidate"]
           or row.get("vsize", 0) != row.get("candidate-vsize", 0)]
    sizes = ("file size equal" if whole["size"] == whole["candidate"]
             else f"file size {whole['candidate']:,} (retail {whole['size']:,})")
    sizes += ", every segment's size equal" if not off else f", sizes differ: {', '.join(off)}"
    return (f"{_pct_text(pct(whole))} of the file identical to retail at the same offsets "
            f"({whole['same']:,} / {whole['bytes']:,} bytes; {sizes})")


REMAINING = (
    ("code-order", "{:,} breaks in code order"),
    ("code-absent", "{:,} bytes of retail code not emitted"),
    ("code-unplaced", "{:,} bytes of code with no retail counterpart"),
    ("code-exact", "{:,} differing bytes in placed code"),
    ("data", "{:,} differing bytes in placed data"),
    ("data-absent", "{:,} bytes of retail data not emitted"),
    ("data-unplaced", "{:,} bytes of data with no retail counterpart"),
    ("bss-misplaced", "{:,} uninitialized statics at the wrong address"),
    ("bss-conflicts", "{:,} uninitialized symbols reaching different addresses"),
    ("untranslated", "{:,} address fields pointing at unplaced targets"),
    ("padding", "{:,} differing padding bytes"),
    ("headers", "{:,} differing header bytes"),
    ("imports", "{:,} import table differences"),
    ("rsrc", "{:,} differing resource bytes"),
    ("section-sizes", "section sizes {:,} bytes off in total"),
    ("bss-size", "`.bss` {:,} bytes off"),
)


def remaining_summary(state: dict[str, int]) -> str | None:
    """One line for the README: what the last full link still has to fix,
    from `homm3 verify link-diff`'s counts (None without them). Same-offset
    byte shares stay in the per-segment table: one misplaced function moves
    every byte behind it, so they say little about the work left."""
    if not any(key in state for key, _ in REMAINING):
        return None
    left = [text.format(state[key]) for key, text in REMAINING if state.get(key, 0)]
    if not left:
        return "identical to retail."
    return "not identical to retail yet. Left to fix: " + "; ".join(left) + "."


def _pct_text(value: float) -> str:
    """A share that never rounds up to 100% before it is exact."""
    if value >= 100.0:
        return "100%"
    return f"{min(value, 99.99):.2f}%"


# -------------------------------------------------------- unplaced ledger ---

UNPLACED_HEADER = (
    "# Every code-unplaced contribution of `homm3 verify link-diff` (candidate\n"
    "# code with no retail identity), keyed by `unplaced_key`, with the most\n"
    "# bytes it may take and why it has no retail identity. `homm3 build` fails\n"
    "# on a key without a row, above its bytes or without a reason.\n"
    "# `homm3 verify link-diff --update` rewrites the bytes; a new or grown row\n"
    "# gets an empty reason that must be written by hand before the gate passes.\n"
    "unit\tname\tbytes\treason\n")


def read_unplaced(path: Path = UNPLACED) -> dict[tuple[str, str], tuple[int, str]]:
    if not path.is_file():
        return {}
    from homm3.core.tsv import read as read_tsv
    return {(row["unit"], row["name"]): (int(row["bytes"]), row["reason"])
            for row in read_tsv(path)[2]}


def unplaced_findings(report: Report,
                      ledger: dict[tuple[str, str], tuple[int, str]]) -> list[str]:
    out = []
    for key, size in sorted(report.unplaced.items()):
        row = ledger.get(key)
        where = f"code-unplaced {key[0]} {key[1]} ({size} B)"
        if row is None:
            out.append(f"{where}: no row in {UNPLACED.relative_to(ROOT)}")
        elif size > row[0]:
            out.append(f"{where}: above its ledger bytes {row[0]}")
        elif not row[1].strip():
            out.append(f"{where}: ledger row has no reason")
    return out


def write_unplaced(report: Report, ledger: dict[tuple[str, str], tuple[int, str]],
                   path: Path = UNPLACED) -> list[tuple[str, str]]:
    """Rewrite the ledger from the report; returns the keys left unexplained
    (new, grown, or never given a reason)."""
    rows, unexplained = [], []
    for key, size in sorted(report.unplaced.items()):
        old = ledger.get(key)
        reason = old[1] if old is not None and size <= old[0] else ""
        if not reason.strip():
            unexplained.append(key)
        rows.append(f"{key[0]}\t{key[1]}\t{size}\t{reason}\n")
    path.write_text(UNPLACED_HEADER + "".join(rows))
    return unexplained


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(prog="homm3 verify link-diff",
                                     description=__doc__.splitlines()[0])
    parser.add_argument("--candidate", type=Path, default=CANDIDATE)
    parser.add_argument("--update", action="store_true",
                        help="bank the current gated counts as the ceiling")
    parser.add_argument("--detail", action="append", default=[],
                        help="print one region's findings (repeatable)")
    parser.add_argument("--write-state", action="store_true",
                        help="record the counts for the README's linked-executable line "
                             "(config/link_state[.<image>].tsv), as a full build does")
    args = parser.parse_args(argv)
    if not args.candidate.is_file():
        print(f"[link-diff] no candidate at {args.candidate}; run `homm3 link`",
              file=sys.stderr)
        return 1
    report = measure(args.candidate)
    stale = report.details.get("stale", [])
    if stale:
        print(f"[link-diff] WARNING {len(stale)} object(s) are newer than "
              "build/gen/address_identities.tsv: their unit-local names (`_$E<n>`, "
              "anonymous-namespace fold-mates) may carry another body's retail address. Run "
              "`homm3 delink " + " ".join(f"--unit {unit}" for unit in stale[:8])
              + (" ..." if len(stale) > 8 else "") + "` first.", file=sys.stderr)
    ceiling = read_ceiling()
    for name, count in report.counts.items():
        banked = name in gated() + TRACKED
        limit = ceiling.get(name) if banked else None
        mark = ("" if not banked else
                " (no ceiling)" if limit is None else
                " (above ceiling)" if count > limit else
                " (bankable)" if count < limit else "")
        shown = "" if limit is None else f"  ceiling {limit}"
        tag = ("" if name in gated() else "  [tracked]" if name in TRACKED
               else "  [informational]")
        print(f"[link-diff] {name:14} {count:9d}{shown}{mark}{tag}")
    for name in args.detail:
        for line in report.details.get(name, []):
            print(f"  {name}: {line}")
    if args.write_state:
        write_state(report, STATE)
        print(f"[link-diff] state written to {STATE.relative_to(ROOT)}")
    if args.update:
        if report.details.get("edits"):
            for line in report.details["edits"]:
                print(f"[link-diff] {line}", file=sys.stderr)
            return 1
        write_ceiling(report.counts)
        print(f"[link-diff] ceiling written to {CEILING.relative_to(ROOT)}")
        unexplained = write_unplaced(report, read_unplaced())
        print(f"[link-diff] unplaced ledger written to {UNPLACED.relative_to(ROOT)}")
        for unit, name in unexplained:
            print(f"[link-diff] explain code-unplaced {unit} {name} "
                  f"({report.unplaced[(unit, name)]} B) in its ledger row", file=sys.stderr)
        return 1 if unexplained else 0
    findings = gate_findings(report, ceiling, read_unplaced())
    for line in findings:
        print(f"[link-diff] REGRESSION {line}", file=sys.stderr)
    return 1 if findings else 0


if __name__ == "__main__":
    sys.exit(main())

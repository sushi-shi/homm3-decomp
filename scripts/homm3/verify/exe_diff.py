"""homm3.verify.exe_diff - the whole linked executable against retail, byte by byte.

    homm3 --image h3ccmped verify exe-diff            # summary + top ranges
    homm3 --image h3ccmped verify exe-diff --limit 0  # every differing range
    homm3 verify exe-diff --json                      # the game, machine-readable

`homm3 verify link-diff` compares the link contribution by contribution,
and only the contributions the candidate's map names. This compares the
files: the header fields by name, the section table, and then every
file-backed byte of retail's sections against the candidate, so nothing
in the file escapes it (unnamed library data, padding, fill, the import
area, an item that is in only one of the two images).

Retail and candidate addresses are paired through anchors: every
contribution `homm3 verify link-diff` places (its `Report.placed`; skip
with --names-only), and every symbol the candidate map names
(homm3.verify.link_diff.read_map) that the image's resolved claim set
(build/gen/bindings.tsv) gives a retail address. A retail byte is compared
with the candidate byte at the same distance from the nearest preceding
anchor of the same section (the section's start when there is none), so a
size or order difference costs only the bytes up to the next anchor. A
4-byte field that differs is read as an address too: an absolute address
or a rel32 displacement (in the import area and `.rsrc` also an
image-relative one) whose candidate target maps to retail's target through
the nearest preceding candidate anchor is equal.

That comparison pairs a moved item with itself; the file-offset shifts say
where it is not where retail has it: each stretch of retail bytes whose
paired candidate bytes sit at another file offset, from the anchor where
the distance changes (whatever precedes it moved, grew or shrank), and the
plain same-offset byte counts per section, as `cmp` sees the files.

Every differing run (runs closer than 8 bytes merge) is attributed to the
retail item that holds it (bindings.tsv, config/retail/functions.tsv) and
classed by owner:

  nonexact     inside a function the ledger scores below 100: function bytes
  exact-code   inside a function at 100: a relocated target, a fold or an
               order difference (code layout)
  absent       a retail item whose name the candidate does not link
  bss-ref      fields that reach retail `.bss` at another address (.bss layout)
  data         initialized data (named or unnamed) that differs
  imports      the import directory, lookup tables, names and IAT
  padding      fill between items (0xCC in code, 0 in data)
  resources    `.rsrc`
  extra        candidate bytes no retail byte was compared with

The header fields (section table and file size included) and the Rich
header are listed first. Nothing here is gated: it is the whole-file view
behind link-diff's regions.
"""
from __future__ import annotations

import argparse
import bisect
import json
import struct
import sys
from collections import defaultdict
from dataclasses import asdict, dataclass, field
from pathlib import Path

#: Runs of differing bytes closer than this merge into one range.
MERGE_GAP = 8
#: The model's names of compiler-generated functions, which the candidate
#: map spells as the compiler does (`_$E<n>`, ...): never "absent" by name.
COMPGEN = "__h3cg$"

OWNERS = {
    "nonexact": "function bytes (matching lanes)",
    "exact-code": "code layout",
    "absent": "code/data layout (item not linked)",
    "bss-ref": ".bss layout",
    "data": "initialized data",
    "imports": "import table",
    "padding": "exe level (padding/fill)",
    "resources": "resources",
    "extra": "candidate-only bytes",
    "header": "exe level (headers)",
}


# ------------------------------------------------------------------ PE ---

@dataclass
class Section:
    name: str
    rva: int
    vsize: int
    raw: int
    rawsize: int
    characteristics: int

    @property
    def filed(self) -> int:
        """Bytes of the section the file holds."""
        return min(self.vsize, self.rawsize) if self.vsize else self.rawsize


@dataclass
class Image:
    data: bytes
    base: int
    sections: list[Section]

    @classmethod
    def read(cls, data: bytes) -> "Image":
        pe = struct.unpack_from("<I", data, 0x3C)[0]
        count = struct.unpack_from("<H", data, pe + 6)[0]
        optional = struct.unpack_from("<H", data, pe + 20)[0]
        base = struct.unpack_from("<I", data, pe + 24 + 28)[0]
        rows = []
        for i in range(count):
            at = pe + 24 + optional + 40 * i
            name = data[at:at + 8].rstrip(b"\0").decode("latin-1")
            vsize, rva, rawsize, raw = struct.unpack_from("<IIII", data, at + 8)
            chars = struct.unpack_from("<I", data, at + 36)[0]
            rows.append(Section(name, rva, vsize, raw, rawsize, chars))
        return cls(data, base, rows)

    def section_of(self, va: int) -> Section | None:
        rva = va - self.base
        return next((s for s in self.sections
                     if s.rva <= rva < s.rva + max(s.vsize, s.rawsize)), None)

    def byte(self, va: int) -> int | None:
        s = self.section_of(va)
        if s is None:
            return None
        off = va - self.base - s.rva
        return self.data[s.raw + off] if off < s.rawsize else 0

    def dword(self, va: int) -> int | None:
        s = self.section_of(va)
        if s is None or va + 4 > self.base + s.rva + s.rawsize:
            return None
        return struct.unpack_from("<I", self.data, s.raw + va - self.base - s.rva)[0]

    @property
    def end(self) -> int:
        return self.base + max(s.rva + max(s.vsize, s.rawsize) for s in self.sections)

    def directory(self, index: int) -> tuple[int, int]:
        pe = struct.unpack_from("<I", self.data, 0x3C)[0]
        return struct.unpack_from("<II", self.data, pe + 24 + 96 + 8 * index)


_COFF = (("Machine", "H"), ("NumberOfSections", "H"), ("TimeDateStamp", "I"),
         ("PointerToSymbolTable", "I"), ("NumberOfSymbols", "I"),
         ("SizeOfOptionalHeader", "H"), ("Characteristics", "H"))
_OPTIONAL = (("Magic", "H"), ("MajorLinkerVersion", "B"), ("MinorLinkerVersion", "B"),
             ("SizeOfCode", "I"), ("SizeOfInitializedData", "I"),
             ("SizeOfUninitializedData", "I"), ("AddressOfEntryPoint", "I"),
             ("BaseOfCode", "I"), ("BaseOfData", "I"), ("ImageBase", "I"),
             ("SectionAlignment", "I"), ("FileAlignment", "I"),
             ("MajorOperatingSystemVersion", "H"), ("MinorOperatingSystemVersion", "H"),
             ("MajorImageVersion", "H"), ("MinorImageVersion", "H"),
             ("MajorSubsystemVersion", "H"), ("MinorSubsystemVersion", "H"),
             ("Win32VersionValue", "I"), ("SizeOfImage", "I"), ("SizeOfHeaders", "I"),
             ("CheckSum", "I"), ("Subsystem", "H"), ("DllCharacteristics", "H"),
             ("SizeOfStackReserve", "I"), ("SizeOfStackCommit", "I"),
             ("SizeOfHeapReserve", "I"), ("SizeOfHeapCommit", "I"),
             ("LoaderFlags", "I"), ("NumberOfRvaAndSizes", "I"))
_DIRECTORIES = ("Export", "Import", "Resource", "Exception", "Security", "BaseReloc",
                "Debug", "Architecture", "GlobalPtr", "TLS", "LoadConfig", "BoundImport",
                "IAT", "DelayImport", "CLR", "Reserved")


def header_fields(data: bytes) -> dict[str, int | str]:
    """Every named header field of a PE32 image, in file order."""
    out: dict[str, int | str] = {}
    for name, offset in (("e_magic", 0), ("e_cblp", 2), ("e_cp", 4), ("e_crlc", 6),
                         ("e_cparhdr", 8), ("e_minalloc", 10), ("e_maxalloc", 12),
                         ("e_ss", 14), ("e_sp", 16), ("e_csum", 18), ("e_ip", 20),
                         ("e_cs", 22), ("e_lfarlc", 24), ("e_ovno", 26), ("e_oemid", 36),
                         ("e_oeminfo", 38)):
        out[name] = struct.unpack_from("<H", data, offset)[0]
    pe = struct.unpack_from("<I", data, 0x3C)[0]
    out["e_lfanew"] = pe
    out["DOS stub"] = data[0x40:0x80].hex()
    at = pe + 4
    for name, fmt in _COFF:
        out[name] = struct.unpack_from("<" + fmt, data, at)[0]
        at += struct.calcsize(fmt)
    optional = out["SizeOfOptionalHeader"]
    at = pe + 24
    for name, fmt in _OPTIONAL:
        out[name] = struct.unpack_from("<" + fmt, data, at)[0]
        at += struct.calcsize(fmt)
    for index, name in enumerate(_DIRECTORIES[:int(out["NumberOfRvaAndSizes"])]):
        rva, size = struct.unpack_from("<II", data, pe + 24 + 96 + 8 * index)
        out[f"Directory {name}"] = f"{rva:#x}+{size:#x}"
    for i in range(int(out["NumberOfSections"])):
        sat = pe + 24 + optional + 40 * i
        sname = data[sat:sat + 8].rstrip(b"\0").decode("latin-1")
        vsize, rva, rawsize, raw, _rel, _lines, _nrel, _nlines, chars = struct.unpack_from(
            "<IIIIIIHHI", data, sat + 8)
        out[f"{sname} VirtualSize"] = vsize
        out[f"{sname} VirtualAddress"] = rva
        out[f"{sname} SizeOfRawData"] = rawsize
        out[f"{sname} PointerToRawData"] = raw
        out[f"{sname} Characteristics"] = chars
    first = min((struct.unpack_from("<I", data, pe + 24 + optional + 40 * i + 20)[0]
                 for i in range(int(out["NumberOfSections"]))), default=len(data))
    end = pe + 24 + optional + 40 * int(out["NumberOfSections"])
    out["header fill nonzero bytes"] = sum(1 for b in data[end:first] if b)
    out["file size"] = len(data)
    return out


def header_diff(retail: bytes, candidate: bytes) -> list[tuple[str, object, object]]:
    a, b = header_fields(retail), header_fields(candidate)
    return [(name, a.get(name), b.get(name)) for name in dict.fromkeys([*a, *b])
            if a.get(name) != b.get(name)]


def rich_diff(retail: bytes, candidate: bytes) -> list[str]:
    from homm3.verify.link_diff import rich_difference
    return rich_difference(retail, candidate)[1]


# --------------------------------------------------------------- anchors ---

@dataclass
class Item:
    """A retail item: a function or a data symbol with its extent."""
    va: int
    size: int
    name: str
    unit: str
    code: bool
    score: float | None = None


class Mapping:
    """Piecewise address pairing from anchors (retail VA, candidate VA)."""

    def __init__(self, anchors: list[tuple[int, int]], retail: Image, candidate: Image):
        pairs = sorted(set(anchors))
        self.by_retail = pairs
        self.retail_keys = [r for r, _c in pairs]
        self.by_candidate = sorted((c, r) for r, c in pairs)
        self.candidate_keys = [c for c, _r in self.by_candidate]
        self.retail, self.candidate = retail, candidate

    def _section_pair(self, image: Image, other: Image, va: int) -> int | None:
        s = image.section_of(va)
        if s is None:
            return None
        twin = next((t for t in other.sections if t.name == s.name), None)
        return None if twin is None else va - image.base - s.rva + other.base + twin.rva

    def to_candidate(self, va: int) -> int | None:
        """The candidate address paired with retail `va`."""
        s = self.retail.section_of(va)
        i = bisect.bisect_right(self.retail_keys, va) - 1
        if i >= 0 and s is not None and self.retail.section_of(self.retail_keys[i]) is s:
            r, c = self.by_retail[i]
            return c + va - r
        return self._section_pair(self.retail, self.candidate, va)

    def anchor_of(self, va: int) -> int | None:
        """The retail anchor `to_candidate` pairs `va` through."""
        s = self.retail.section_of(va)
        i = bisect.bisect_right(self.retail_keys, va) - 1
        if i >= 0 and s is not None and self.retail.section_of(self.retail_keys[i]) is s:
            return self.retail_keys[i]
        return None

    def to_retail(self, va: int) -> int | None:
        """The retail address paired with candidate `va`."""
        s = self.candidate.section_of(va)
        i = bisect.bisect_right(self.candidate_keys, va) - 1
        if i >= 0 and s is not None and self.candidate.section_of(self.candidate_keys[i]) is s:
            c, r = self.by_candidate[i]
            return r + va - c
        return self._section_pair(self.candidate, self.retail, va)


def join_anchors(retail_names: list[tuple[int, str, str]],
                 candidate_names: list[tuple[int, str, str]]) -> list[tuple[int, int]]:
    """Pairs (retail VA, candidate VA) of names both sides spell: a name at
    one address on each side, else (name, unit) at one address on each."""
    def index(rows):
        by_name, by_unit = defaultdict(set), defaultdict(set)
        for va, name, unit in rows:
            by_name[name].add(va)
            by_unit[(name, unit.lower())].add(va)
        return by_name, by_unit
    rn, ru = index(retail_names)
    cn, cu = index(candidate_names)
    out = set()
    for name, vas in rn.items():
        if len(vas) == 1 and len(cn.get(name, ())) == 1:
            out.add((next(iter(vas)), next(iter(cn[name]))))
    for key, vas in ru.items():
        if len(vas) == 1 and len(cu.get(key, ())) == 1 and len(rn[key[0]]) > 1:
            out.add((next(iter(vas)), next(iter(cu[key]))))
    return sorted(out)


# ------------------------------------------------------------ comparison ---

def _translates(mapping: Mapping, retail: Image, candidate: Image,
                r_at: int, c_at: int, rva: bool = False) -> bool:
    """Whether the 4-byte fields at retail `r_at` and candidate `c_at` name
    the same place: as absolute addresses, as rel32 displacements, or (in
    `.rsrc`, `rva`) as image-relative addresses."""
    rv, cv = retail.dword(r_at), candidate.dword(c_at)
    if rv is None or cv is None:
        return False
    if candidate.base <= cv < candidate.end and mapping.to_retail(cv) == rv:
        return True
    if rva and cv < candidate.end - candidate.base:
        return mapping.to_retail(cv + candidate.base) == rv + retail.base
    target = (c_at + 4 + cv) & 0xFFFFFFFF
    if candidate.base <= target < candidate.end:
        return mapping.to_retail(target) == (r_at + 4 + rv) & 0xFFFFFFFF
    return False


def _bss_field(retail: Image, r_at: int) -> bool:
    """Whether a 4-byte field of retail around `r_at` is an address in the
    uninitialized tail of a section."""
    for at in range(r_at - 3, r_at + 1):
        rv = retail.dword(at)
        s = None if rv is None else retail.section_of(rv)
        if s is not None and rv - retail.base - s.rva >= s.rawsize:
            return True
    return False


@dataclass
class Run:
    start: int                 # retail VA (candidate VA for `extra`)
    end: int
    candidate: int | None      # candidate VA of `start`
    differing: int = 0
    bss_fields: int = 0
    kind: str = ""
    item: str = ""
    unit: str = ""
    offset: int = 0

    @property
    def size(self) -> int:
        return self.end - self.start


def compare_sections(retail: Image, candidate: Image, mapping: Mapping,
                     relative: list[tuple[int, int]] = ()
                     ) -> tuple[list[Run], dict[str, bytearray]]:
    """Every differing run of retail's file-backed section bytes, and the
    candidate positions compared ({section name: bytearray}). Fields in
    the retail VA ranges `relative` (and in `.rsrc`) may hold image-relative
    addresses. A candidate position past its section's raw data reads 0,
    as the loader fills it (SizeOfRawData itself is a header field)."""
    runs: list[Run] = []
    seen = {s.name: bytearray(s.rawsize) for s in candidate.sections}
    for s in retail.sections:
        twin = next((t for t in candidate.sections if t.name == s.name), None)
        start = retail.base + s.rva
        stop = start + s.rawsize
        bounds = [start] + [r for r in mapping.retail_keys if start < r < stop] + [stop]
        rdata = retail.data[s.raw:s.raw + s.rawsize]
        current: Run | None = None
        last = -MERGE_GAP - 1
        for lo, hi in zip(bounds, bounds[1:]):
            c0 = mapping.to_candidate(lo)
            if twin is not None and c0 is not None:
                coff = c0 - candidate.base - twin.rva
            else:
                coff = None
            mark = seen.get(s.name)
            va = lo
            while va < hi:
                i = va - start
                k = None if coff is None else coff + va - lo
                got = None
                if k is not None and 0 <= k < twin.rawsize:
                    got = candidate.data[twin.raw + k]
                    mark[k] = 1
                elif k is not None and k >= 0:
                    got = 0         # past the candidate's raw data: loader zeros
                                    # (a raw size difference is a header field)
                if got == rdata[i]:
                    va += 1
                    continue
                if got is not None:
                    width = 0
                    for back in range(4):
                        w = va - back
                        if w >= lo and k - back >= 0 and _translates(
                                mapping, retail, candidate, w, c0 + w - lo,
                                s.name == ".rsrc" or any(a <= w < b for a, b in relative)):
                            width = 4 - back
                            break
                    if width:
                        for j in range(max(k, 0), min(k + width, twin.rawsize)):
                            mark[j] = 1
                        va += width
                        continue
                if current is None or va - last > MERGE_GAP or current.start < lo:
                    current = Run(va, va + 1, None if k is None else c0 + va - lo)
                    runs.append(current)
                current.end = va + 1
                current.differing += 1
                current.bss_fields += _bss_field(retail, va)
                last = va
                va += 1
    return runs, seen


def extra_runs(candidate: Image, seen: dict[str, bytearray], fill: dict[str, int]) -> list[Run]:
    """Candidate bytes that no retail byte was compared with and that are not
    fill, as ranges of candidate VAs."""
    out = []
    for s in candidate.sections:
        mark = seen.get(s.name)
        if mark is None:
            continue
        pad = {0, fill.get(s.name, 0)}
        i = 0
        while i < s.rawsize:
            if mark[i] or candidate.data[s.raw + i] in pad:
                i += 1
                continue
            j = i
            while j < s.rawsize and not mark[j]:
                j += 1
            va = candidate.base + s.rva + i
            run = Run(va, candidate.base + s.rva + j, va, kind="extra")
            run.differing = sum(1 for b in candidate.data[s.raw + i:s.raw + j] if b not in pad)
            out.append(run)
            i = j
    return out


def import_area(image: Image) -> tuple[int, int] | None:
    """[start, end) VAs of the import directory, its lookup tables, its
    hint/name records and its DLL names (the IAT is directory 12)."""
    rva, size = image.directory(1)
    if not rva:
        return None
    base = image.base
    ends = [rva + size]

    def string_end(at: int) -> int:
        while image.byte(base + at):
            at += 1
        return at + 1

    at = rva
    while True:
        lookup, name = image.dword(base + at), image.dword(base + at + 12)
        if not name:
            break
        ends.append(string_end(name))
        slot = lookup or image.dword(base + at + 16)
        while (entry := image.dword(base + slot)):
            if not entry & 0x80000000:
                ends.append(string_end(entry + 2))
            slot += 4
        ends.append(slot + 4)
        at += 20
    return base + rva, base + max(ends)


def classify(runs: list[Run], retail: Image, items: list[Item], linked: set[str],
             fill: dict[str, int], nonexact: list[tuple[int, int]] = ()) -> None:
    """Attribute each run to the retail item that holds it and give it a kind.
    `nonexact`: retail VA ranges of contributions that belong to a function
    the ledger scores below 100 (its exception funclets included)."""
    nonexact = sorted(nonexact)
    ne_starts = [a for a, _b in nonexact]
    items = sorted(items, key=lambda i: (i.va, -i.size))
    starts = [i.va for i in items]
    imports = import_area(retail)
    iat = retail.directory(12)
    for run in runs:
        s = retail.section_of(run.start)
        k = bisect.bisect_right(starts, run.start) - 1
        holder = next((items[j] for j in range(k, max(k - 16, -1), -1)
                       if items[j].va <= run.start < items[j].va + max(items[j].size, 1)),
                      None)
        if holder is not None:
            run.item, run.unit, run.offset = holder.name, holder.unit, run.start - holder.va
        elif k >= 0:
            run.item, run.unit = f"after {items[k].name or 'unnamed'}", items[k].unit
            run.offset = run.start - items[k].va
        rva = run.start - retail.base
        span = retail.data[s.raw + rva - s.rva:s.raw + run.end - retail.base - s.rva] \
            if s is not None else b""
        n = bisect.bisect_right(ne_starts, run.start) - 1
        if s is not None and s.name == ".rsrc":
            run.kind = "resources"
        elif n >= 0 and nonexact[n][0] <= run.start < nonexact[n][1]:
            run.kind = "nonexact"
        elif (imports and imports[0] <= run.start < imports[1]) or \
                (iat[0] and iat[0] <= rva < iat[0] + iat[1]):
            run.kind = "imports"
        elif holder is not None and holder.name and holder.name not in linked \
                and not holder.name.startswith(COMPGEN):
            run.kind = "absent"
        elif run.bss_fields >= run.differing:
            run.kind = "bss-ref"
        elif holder is not None and holder.code:
            if holder.score is not None:
                run.kind = "nonexact" if holder.score < 100.0 else "exact-code"
            else:
                run.kind = "absent" if not holder.name else "exact-code"
        elif holder is None and s is not None and \
                all(b in (0, fill.get(s.name, 0)) for b in span):
            run.kind = "padding"
        else:
            run.kind = "data"


@dataclass
class Shift:
    """A place where the file-offset distance between paired retail and
    candidate bytes changes: whatever precedes `start` in the section moved,
    grew or shrank, and every byte up to `end` sits `delta` bytes off."""
    section: str
    start: int                 # retail VA of the first anchor at the new distance
    end: int                   # retail VA of the next change (or the section end)
    delta: int                 # candidate file offset minus retail file offset
    item: str = ""
    unit: str = ""


def shifts(retail: Image, candidate: Image, mapping: Mapping) -> list[Shift]:
    """The changes of file-offset distance along each retail section, in
    retail order, read at the anchors (a file is byte-identical only where
    the distance is 0 and the paired bytes agree)."""
    out: list[Shift] = []
    for s in retail.sections:
        twin = next((t for t in candidate.sections if t.name == s.name), None)
        if twin is None:
            continue
        start, stop = retail.base + s.rva, retail.base + s.rva + s.rawsize
        # before the first anchor bytes pair by their offset in the section
        current = Shift(s.name, start, stop, twin.raw - s.raw)
        out.append(current)
        for r, c in mapping.by_retail:
            if not start <= r < stop or candidate.section_of(c) is not twin:
                continue
            delta = (c - candidate.base - twin.rva + twin.raw) - (r - start + s.raw)
            if delta != current.delta:
                current.end = r
                current = Shift(s.name, r, stop, delta)
                out.append(current)
    return [shift for shift in out if shift.end > shift.start]


def raw_difference(retail: Image, candidate: Image) -> dict[str, int]:
    """Bytes that differ at the same file offset, by retail section (and
    `headers`, `overlay`, `size`), as a plain file comparison counts them."""
    a, b = retail.data, candidate.data
    out = {"size": abs(len(a) - len(b))}
    first = min(s.raw for s in retail.sections if s.rawsize)
    out["headers"] = sum(1 for i in range(first) if i >= len(b) or a[i] != b[i])
    end = first
    for s in retail.sections:
        lo, hi = s.raw, s.raw + s.rawsize
        out[s.name] = sum(1 for i in range(lo, hi) if i >= len(b) or a[i] != b[i])
        end = max(end, hi)
    out["overlay"] = sum(1 for i in range(end, max(len(a), len(b)))
                         if i >= len(a) or i >= len(b) or a[i] != b[i])
    return out


# ------------------------------------------------------------------ main ---

@dataclass
class Report:
    headers: list[tuple[str, object, object]]
    rich: list[str]
    runs: list[Run] = field(default_factory=list)
    #: `homm3 verify link-diff`'s counts, when its placements were used
    link_diff: dict[str, int] = field(default_factory=dict)
    #: bytes that differ at the same file offset (`raw_difference`)
    raw: dict[str, int] = field(default_factory=dict)
    shifts: list[Shift] = field(default_factory=list)

    def totals(self) -> dict[str, tuple[int, int]]:
        out: dict[str, list[int]] = defaultdict(lambda: [0, 0])
        for run in self.runs:
            out[run.kind][0] += 1
            out[run.kind][1] += run.differing
        return {k: (v[0], v[1]) for k, v in out.items()}


def _retail_items(base: int) -> tuple[list[Item], list[tuple[int, str, str]]]:
    from homm3.core.images import path as image_path
    from homm3.core import common
    from homm3.core.tsv import read as read_tsv
    from homm3.verify.link_diff import ledger_scores
    root = common.HOMM3_DIR
    scores = ledger_scores()
    names: list[tuple[int, str, str]] = []
    items: list[Item] = []
    for row in read_tsv(root / image_path("build/gen/bindings.tsv"))[2]:
        if not row.get("name"):
            continue
        rva = int(row["rva"], 16)
        size = int(row["size"], 16) if row.get("size") else 0
        names.append((base + rva, row["name"], row.get("unit", "")))
        code = row.get("space") == "text"
        items.append(Item(base + rva, size, row["name"], row.get("unit", ""), code,
                          scores.get(rva) if code else None))
    named = {i.va for i in items if i.code}
    for row in read_tsv(root / image_path("config/retail/functions.tsv"))[2]:
        rva = int(row["rva"], 16)
        if base + rva not in named:
            items.append(Item(base + rva, int(row["size"]), "", "", True, scores.get(rva)))
    return items, names


def measure(candidate_path: Path, placed: bool = True) -> Report:
    from homm3.core import common
    from homm3.core.post_link import linked_view, read_edits
    from homm3.verify.link_diff import read_map, unit_of
    retail_bytes, _findings = linked_view(bytes(common.load_image()[0].data), read_edits())
    candidate_bytes = candidate_path.read_bytes()
    retail, candidate = Image.read(retail_bytes), Image.read(candidate_bytes)
    report = Report(header_diff(retail_bytes, candidate_bytes),
                    rich_diff(retail_bytes, candidate_bytes))
    items, retail_names = _retail_items(retail.base)
    symbols = read_map(candidate_path.with_suffix(".map"))
    candidate_names = [(s.va, s.name, unit_of(s.tag)) for s in symbols]
    linked = {s.name for s in symbols}
    anchors = join_anchors(retail_names, candidate_names)
    nonexact: list[tuple[int, int]] = []
    if placed:
        from homm3.verify import link_diff
        contributions = link_diff.measure(candidate_path)
        report.link_diff = {k: v for k, v in contributions.counts.items()}
        anchors += [(retail.base + rva, va) for rva, va, _size, _ne in contributions.placed]
        nonexact = [(retail.base + rva, retail.base + rva + size)
                    for rva, _va, size, ne in contributions.placed if ne]
    mapping = Mapping(anchors, retail, candidate)
    fill = {s.name: (0xCC if s.characteristics & 0x20 else 0) for s in retail.sections}
    relative = [area for area in (import_area(retail),) if area]
    iat = retail.directory(12)
    if iat[0]:
        relative.append((retail.base + iat[0], retail.base + iat[0] + iat[1]))
    runs, seen = compare_sections(retail, candidate, mapping, relative)
    classify(runs, retail, items, linked, fill, nonexact)
    extras = extra_runs(candidate, seen, fill)
    by_va = sorted((s.va, s.name, unit_of(s.tag)) for s in symbols)
    keys = [v for v, _n, _u in by_va]
    for run in extras:
        i = bisect.bisect_right(keys, run.start) - 1
        if i >= 0:
            run.item, run.unit, run.offset = by_va[i][1], by_va[i][2], run.start - by_va[i][0]
    report.runs = sorted(runs + extras, key=lambda r: (-r.differing, r.start))
    report.raw = raw_difference(retail, candidate)
    report.shifts = shifts(retail, candidate, mapping)
    ordered = sorted(items, key=lambda i: i.va)
    starts = [i.va for i in ordered]
    for shift in report.shifts:
        k = bisect.bisect_right(starts, shift.start) - 1
        if k >= 0:
            shift.item, shift.unit = ordered[k].name or "unnamed", ordered[k].unit
    return report


def _show(value) -> str:
    return f"{value:#x}" if isinstance(value, int) else str(value)


def render(report: Report, limit: int) -> list[str]:
    lines = []
    if report.headers:
        lines.append("header fields that differ (retail -> candidate):")
        lines += [f"  {name}: {_show(a)} -> {_show(b)}" for name, a, b in report.headers]
    else:
        lines.append("header fields: identical")
    lines += [f"  rich {row}" for row in report.rich]
    lines.append("bytes that differ at the same file offset: " + ", ".join(
        f"{name} {count}" for name, count in report.raw.items()))
    moved = [shift for shift in report.shifts if shift.delta]
    lines.append(f"file-offset shifts (paired bytes `delta` off, {len(moved)} stretches, "
                 f"{sum(s.end - s.start for s in moved)} bytes):")
    for shift in sorted(moved, key=lambda s: -(s.end - s.start))[:limit if limit > 0 else None]:
        lines.append(f"  {shift.section:6} {shift.start:#010x}..{shift.end:#010x} "
                     f"{shift.delta:+#x} from {shift.unit or '-'} {shift.item}")
    totals = report.totals()
    lines.append("differing bytes by kind (ranges, bytes):")
    for kind, (count, size) in sorted(totals.items(), key=lambda kv: -kv[1][1]):
        lines.append(f"  {kind:11} {count:6d} {size:9d}  {OWNERS.get(kind, '')}")
    shown = report.runs if limit <= 0 else report.runs[:limit]
    lines.append(f"ranges, most differing first ({len(shown)} of {len(report.runs)}):")
    for run in shown:
        cand = "-" if run.candidate is None else f"{run.candidate:#x}"
        where = f"{run.item}+{run.offset:#x}" if run.item else "-"
        lines.append(f"  {run.start:#010x}..{run.end:#010x} cand {cand:>10} "
                     f"{run.differing:6d}/{run.size:<6d} {run.kind:10} {run.unit or '-'} {where}")
    return lines


def write_state(candidate_path: Path) -> int:
    """Record the candidate's file figures (link_diff.file_segments) in the
    selected image's link state and print them."""
    from homm3.core import common
    from homm3.core.post_link import linked_view, read_edits
    from homm3.verify import link_diff
    retail, findings = linked_view(bytes(common.load_image()[0].data), read_edits())
    for finding in findings:
        print(f"[exe-diff] {finding}", file=sys.stderr)
    figures = link_diff.file_segments(link_diff.Pe.read(retail),
                                      link_diff.Pe.read(candidate_path.read_bytes()),
                                      link_diff.candidate_date(candidate_path))
    link_diff.write_file_state(figures, link_diff.STATE)
    print(f"[exe-diff] {link_diff.file_summary(figures)}")
    print(f"[exe-diff] file figures of {candidate_path} written to "
          f"{link_diff.STATE.relative_to(common.HOMM3_DIR)}")
    return 0


def main(argv: list[str] | None = None) -> int:
    from homm3.core import common
    from homm3.build.link import candidate as candidate_path
    parser = argparse.ArgumentParser(prog="homm3 verify exe-diff",
                                     description=__doc__.splitlines()[0])
    parser.add_argument("--candidate", type=Path,
                        default=common.HOMM3_DIR / candidate_path())
    parser.add_argument("--limit", type=int, default=40,
                        help="ranges to list (0: all)")
    parser.add_argument("--json", action="store_true")
    parser.add_argument("--names-only", action="store_true",
                        help="pair addresses by names alone, without link-diff's "
                             "contribution placement (faster, coarser)")
    parser.add_argument("--write-state", action="store_true",
                        help="only measure the file per PE segment (same-offset bytes, "
                             "sizes) and record it in config/link_state[.<image>].tsv for "
                             "the README, keeping the state's other rows")
    args = parser.parse_args(argv)
    if not args.candidate.is_file():
        print(f"[exe-diff] no candidate at {args.candidate}; run `homm3 link`", file=sys.stderr)
        return 1
    if args.write_state:
        return write_state(args.candidate)
    report = measure(args.candidate, placed=not args.names_only)
    if args.json:
        print(json.dumps({"headers": [list(map(_show, h)) for h in report.headers],
                          "rich": report.rich, "totals": report.totals(),
                          "link_diff": report.link_diff, "raw": report.raw,
                          "shifts": [asdict(s) for s in report.shifts],
                          "runs": [asdict(r) for r in report.runs]}, indent=1))
    else:
        print("\n".join(render(report, args.limit)))
    return 0


if __name__ == "__main__":
    sys.exit(main())

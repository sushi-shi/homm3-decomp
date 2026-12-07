"""homm3.vc6.rtti_keys - the class symbols VC6 orders a unit's RTTI groups by.

`homm3 vc6 rtti-keys UNIT` compiles UNIT (and its precompiled-header
creator) as the build does, through the diagnostic heap shim with
HOMM3_C1XX_DUMP set (shim/c1xx_heap.c), reads each class symbol's address
out of the front end's heap, and prints every flush of RTTI groups in the
object with each class's record, its key `(record >> 2) & 0xFFF` and
retail's address of the class's group. The groups one function flushes come
out in descending key (docs/vc6/emission-order.md, "RTTI groups: the key is
the class symbol"). For each neighbouring pair the distance between the two
records says whether retail's order is evidence of the source (a near pair,
made a few hundred bytes apart) or a coin flip (a far pair).

Diagnostic only: the object compiled here is never a matching artifact.
"""
from __future__ import annotations

import os
import re
import shutil
import struct
from pathlib import Path

from homm3.vc6 import _common

NEAR = 0x1000     # records closer than this: a wrap between them is unlikely
# A class symbol's first word: 0x3004 in its low half (0x1f3004, 0x173004
# a class, 0x1c3004 a class template instance; the high bits are flags).
CLASS_KIND = 0x3004


# --------------------------------------------------------------------------
# pure pieces
# --------------------------------------------------------------------------

def record_class(name: str) -> str | None:
    """The class an RTTI record describes, as its decorated scope
    (`TMapIsUnplayable@TCampaignScenarioMap`), for ??_R2/??_R3/??_R4; None
    for the base class descriptors (??_R1) and type descriptors (??_R0),
    which a group writes for its bases too."""
    m = re.match(r"\?\?_R[234](.+?)@@(?:8|6B)", name)
    return m.group(1) if m else None


def simple_name(scope: str) -> str:
    """The identifier a class's record is interned under: the innermost
    name, without template arguments (`?$TBitmap@GK` -> `TBitmap`)."""
    first = scope[2:] if scope.startswith("?$") else scope
    return first.split("@")[0]


def key(record: int) -> int:
    return (record >> 2) & 0xFFF


def coff_symbols(data: bytes) -> list[tuple[str, list[str]]]:
    """(section name, defined symbol names in address order) per section."""
    _mach, nsec, _ts, symptr, nsym, opt, _ch = struct.unpack_from("<HHIIIHH", data, 0)
    strtab = symptr + nsym * 18

    def string(raw: bytes) -> str:
        if raw[:4] == b"\0\0\0\0":
            off = strtab + struct.unpack_from("<I", raw, 4)[0]
            return data[off:data.index(b"\0", off)].decode("latin1")
        return raw.rstrip(b"\0").decode("latin1")

    names = []
    for i in range(nsec):
        raw = data[20 + opt + i * 40:28 + opt + i * 40]
        name = raw.rstrip(b"\0").decode("latin1")
        if name.startswith("/"):
            off = strtab + int(name[1:])
            name = data[off:data.index(b"\0", off)].decode("latin1")
        names.append(name)
    symbols: list[list[tuple[int, str]]] = [[] for _ in names]
    i = 0
    while i < nsym:
        o = symptr + i * 18
        value, section, _type, storage, aux = struct.unpack_from("<IhHBB", data, o + 8)
        if section > 0 and storage in (2, 3) and not (storage == 3 and value == 0 and aux):
            symbols[section - 1].append((value, string(data[o:o + 8])))
        i += 1 + aux
    return [(n, [s for _, s in sorted(syms)]) for n, syms in zip(names, symbols)]


def flushes(sections: list[tuple[str, list[str]]]) -> list[list[str]]:
    """The classes of each run of RTTI groups between two functions, in
    object order."""
    runs: list[list[str]] = []
    current: list[str] = []
    for name, symbols in sections:
        if name == ".text":
            if current:
                runs.append(current)
            current = []
            continue
        for symbol in symbols:
            scope = record_class(symbol)
            if scope and scope not in current:
                current.append(scope)
    if current:
        runs.append(current)
    return runs


class HeapDump:
    """A HOMM3_C1XX_DUMP file: {image base, image size, heap base, heap
    size}, the image, the heap."""

    def __init__(self, path: Path):
        data = path.read_bytes()
        self.image_base, image_size, self.base, size = struct.unpack_from("<4I", data)
        self.heap = data[16 + image_size:16 + image_size + size]
        self.words = struct.unpack_from(f"<{len(self.heap) // 4}I", self.heap)
        self._refs: dict[int, list[int]] | None = None

    def word(self, address: int) -> int | None:
        o = address - self.base
        return self.words[o // 4] if 0 <= o < len(self.heap) and not o % 4 else None

    def refs(self, target: int) -> list[int]:
        if self._refs is None:
            self._refs = {}
            for i, w in enumerate(self.words):
                if self.base <= w < self.base + len(self.heap):
                    self._refs.setdefault(w, []).append(self.base + 4 * i)
        return self._refs.get(target, [])

    def class_records(self, identifier: str) -> list[int]:
        """Class symbol records whose +8 word is the interned node of
        `identifier` (the node's +4 word points at the string)."""
        found = []
        for m in re.finditer(re.escape(identifier.encode() + b"\0"), self.heap):
            string = self.base + m.start()
            for pointer in self.refs(string):
                node = pointer - 4
                for ref in self.refs(node):
                    record = ref - 8
                    kind = self.word(record)
                    if kind is not None and kind & 0xFFFF == CLASS_KIND:
                        found.append(record)
        return sorted(set(found))


def retail_groups(image_gen: Path) -> dict[str, int]:
    """Retail address of each class's RTTI group (its lowest R2/R3/R4)."""
    out: dict[str, int] = {}
    manifest = image_gen / "delink_data_manifest.tsv"
    if not manifest.is_file():
        return out
    for line in manifest.read_text(encoding="latin1").splitlines()[1:]:
        parts = line.split("\t")
        if len(parts) < 3:
            continue
        scope = record_class(parts[0])
        if scope:
            va = int(parts[2], 16) + 0x400000
            out[scope] = min(out.get(scope, va), va)
    return out


def report(unit: str, obj: Path, dumps: list[HeapDump], retail: dict[str, int]) -> list[str]:
    lines = [f"[rtti-keys] {unit}: groups per flush, descending key = object order "
             "(docs/vc6/emission-order.md)"]
    for run in flushes(coff_symbols(obj.read_bytes())):
        if len(run) < 2:
            continue
        lines.append("  flush")
        previous = None
        for scope in run:
            records = [r for d in dumps for r in d.class_records(simple_name(scope))]
            where = f"retail 0x{retail[scope]:x}" if scope in retail else "retail -"
            shown = " ".join(f"{r:08x}:{key(r):03x}" for r in records[:3]) or "(not found)"
            note = ""
            if previous is not None:
                prev_scope, prev_records = previous
                # a group whose retail copy another object emitted stands
                # elsewhere and says nothing about this object's order
                if prev_scope in retail and scope in retail and \
                        0 < retail[prev_scope] - retail[scope] < 0x1000:
                    note = "  <- retail has this ahead of the previous"
                if len(records) == 1 and len(prev_records) == 1:
                    distance = abs(records[0] - prev_records[0])
                    note += f"  [{'near' if distance < NEAR else 'far'} 0x{distance:x}]"
            lines.append(f"    {scope:60s} {shown:30s} {where}{note}")
            previous = (scope, records)
    return lines


# --------------------------------------------------------------------------
# compile and run
# --------------------------------------------------------------------------

def run(args) -> int:
    from homm3.core import cc_wrap
    from homm3.core.images import path as image_path
    from homm3.vc6 import _unit, states
    from homm3.vc6.shim import build
    unit = args.unit
    source, flags = _unit.source_for_unit(unit), _unit.flags_for_unit(unit)
    if source is None or flags is None:
        _common.die(f"rtti-keys: no unit {unit!r} in this image's manifest")
    work = (states.STATES_ROOT / unit / "rtti-keys").resolve()
    shutil.rmtree(work, ignore_errors=True)
    work.mkdir(parents=True)
    overlay = build.build_c1xx_overlay()
    env = {"MSVC_DIR": str(overlay)}
    dumps: list[Path] = []
    pch = next((f for f in flags if f.upper().startswith("/YU")), None)
    if pch:
        manifest = _unit._manifest()
        for row in manifest.get("unit", []):
            profile = manifest.get("flags", {}).get(row.get("flags"), [])
            if any(f.upper() == "/YC" + pch[3:].upper() for f in profile):
                dump = work / "pch.bin"
                process = states.build_compile(work / f"{row['unit']}.obj", row["unit"],
                                               _common.REPO / row["source"], list(profile),
                                               dict(env, HOMM3_C1XX_DUMP=cc_wrap.winepath_w(dump)))
                if process.returncode:
                    _common.die(f"rtti-keys: precompiled header failed:\n{process.stdout[-1500:]}")
                dumps.append(dump)
                break
    obj, dump = work / f"{unit}.obj", work / "unit.bin"
    process = states.build_compile(obj, unit, source, list(flags),
                                   dict(env, HOMM3_C1XX_DUMP=cc_wrap.winepath_w(dump)))
    if process.returncode or not obj.is_file() or not dump.is_file():
        _common.die(f"rtti-keys: compile failed:\n{process.stdout[-1500:]}{process.stderr[-500:]}")
    dumps.append(dump)
    image_gen = _common.REPO / image_path("build/gen")
    for line in report(unit, obj, [HeapDump(d) for d in reversed(dumps)],
                       retail_groups(image_gen)):
        print(line)
    print(f"[rtti-keys] object and dumps in {work}")
    return 0

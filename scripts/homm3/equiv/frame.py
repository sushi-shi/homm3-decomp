"""Our side's frame objects from a parallel VC6 `/Z7` object.

An escaped frame object (its address passed to a callee or stored) is
compared as memory. Without its size the prover must assume it runs up to
the next callee-saved save, exception record or the return address, which
merges every local in between into one object and blocks the per-object
renaming of a permuted frame. Our own debug information knows each named
local's offset and size: VC6 records `S_BPREL32` (EBP-relative) symbols in
the function's `.debug$S` and their types in `.debug$T` (CodeView 5, 32-bit
type indices).

The extents are ours only. Retail's escaped objects take the size of the
object of ours they correspond to: a callee reaches the same bytes from the
same pointer on both sides, and in our well-defined program those bytes lie
inside our object. Compiler temporaries have no record and keep the
conservative extent. Facts are used only when the debug object's code for
the function is byte-identical to the comparison object's.
"""
from __future__ import annotations

import struct
from dataclasses import dataclass
from functools import lru_cache
from pathlib import Path

from homm3.compare.canonicalize import CoffObject

S_END = 0x0006
S_BLOCK32 = 0x0207
S_BPREL32 = 0x1006
S_LPROC32 = 0x100A
S_GPROC32 = 0x100B
LF_MODIFIER, LF_POINTER, LF_ARRAY = 0x1001, 0x1002, 0x1003
LF_CLASS, LF_STRUCTURE, LF_UNION, LF_ENUM = 0x1004, 0x1005, 0x1006, 0x1007
FWDREF = 0x80


@dataclass(frozen=True)
class Local:
    name: str
    bp: int              # offset from EBP
    size: int | None     # None: the type's size is unknown

    def span(self, ebp_from_esp0: int = -4) -> tuple[int, int] | None:
        """[lo, hi) relative to the entry ESP (EBP = esp0 - 4 after
        `push ebp; mov ebp, esp`)."""
        if not self.size:
            return None
        lo = self.bp + ebp_from_esp0
        return lo, lo + self.size


def _numeric(d: bytes, off: int) -> tuple[int, int]:
    """A CodeView numeric leaf: (value, bytes used)."""
    v = struct.unpack_from('<H', d, off)[0]
    if v < 0x8000:
        return v, 2
    fmt = {0x8000: '<b', 0x8001: '<h', 0x8002: '<H', 0x8003: '<i', 0x8004: '<I'}.get(v)
    if fmt is None:
        raise ValueError(f"numeric leaf {v:#x}")
    return struct.unpack_from(fmt, d, off + 2)[0], 2 + struct.calcsize(fmt)


def _name(d: bytes, off: int) -> str:
    n = d[off]
    return d[off + 1:off + 1 + n].decode('latin1')


_PRIM = {1: {0: 1, 1: 2, 2: 4, 3: 8}, 2: {0: 1, 1: 2, 2: 4, 3: 8},
         3: {0: 1, 1: 2, 2: 4, 3: 8}, 4: {0: 4, 1: 8, 2: 10},
         7: {0: 1, 1: 2, 2: 2, 3: 2, 4: 4, 5: 4, 6: 8, 7: 8}}


class Types:
    def __init__(self, data: bytes):
        self.recs: dict[int, tuple[int, bytes]] = {}
        sig = struct.unpack_from('<I', data, 0)[0]
        off = 4 if sig in (1, 2) else 0
        idx = 0x1000
        while off + 4 <= len(data):
            ln, kind = struct.unpack_from('<HH', data, off)
            self.recs[idx] = (kind, data[off + 4:off + 2 + ln])
            idx += 1
            off += 2 + ln
        self.by_name: dict[str, int] = {}
        for ti, (kind, d) in self.recs.items():
            if kind in (LF_CLASS, LF_STRUCTURE, LF_UNION):
                size, name = self._aggregate(kind, d)
                prop = struct.unpack_from('<H', d, 2)[0]
                if not prop & FWDREF and name not in self.by_name:
                    self.by_name[name] = size

    @staticmethod
    def _aggregate(kind, d) -> tuple[int, str]:
        head = 16 if kind != LF_UNION else 8
        size, used = _numeric(d, head)
        return size, _name(d, head + used)

    def size(self, ti: int, depth: int = 0) -> int | None:
        if depth > 20:
            return None
        if ti < 0x1000:
            if (ti >> 8) & 7:
                return 4                       # a near32 pointer
            return _PRIM.get((ti >> 4) & 0xF, {}).get(ti & 7)
        rec = self.recs.get(ti)
        if rec is None:
            return None
        kind, d = rec
        if kind == LF_MODIFIER:
            return self.size(struct.unpack_from('<I', d, 0)[0], depth + 1)
        if kind == LF_POINTER:
            return 4
        if kind == LF_ENUM:
            return 4
        if kind == LF_ARRAY:
            return _numeric(d, 8)[0]
        if kind in (LF_CLASS, LF_STRUCTURE, LF_UNION):
            size, name = self._aggregate(kind, d)
            prop = struct.unpack_from('<H', d, 2)[0]
            if prop & FWDREF:
                return self.by_name.get(name)
            return size
        return None


def _records(d: bytes):
    sig = struct.unpack_from('<I', d, 0)[0] if len(d) >= 4 else 0
    off = 4 if sig in (1, 2) else 0
    while off + 4 <= len(d):
        ln, kind = struct.unpack_from('<HH', d, off)
        if ln < 2:
            break
        yield off, kind, d[off + 4:off + 2 + ln]
        off += 2 + ln


@lru_cache(maxsize=8)
def parse(path: str) -> dict[str, tuple[Local, ...]]:
    """Decorated function name -> its EBP-relative named locals."""
    coff = CoffObject(Path(path).read_bytes())
    types = None
    for s in coff.sections:
        if s.name == '.debug$T':
            types = Types(coff.section_bytes(s))
            break
    if types is None:
        return {}
    relocs: dict[int, dict[int, int]] = {}
    for r in coff.relocations:
        relocs.setdefault(r.section, {})[r.site] = r.symbol_index
    out: dict[str, tuple[Local, ...]] = {}
    for s in coff.sections:
        if s.name != '.debug$S':
            continue
        d = coff.section_bytes(s)
        rel = relocs.get(s.index, {})
        current, found = None, []
        for off, kind, body in _records(d):
            if kind in (S_GPROC32, S_LPROC32):
                # the code offset field (SECREL to the function) is 32
                # bytes into the record, its section index (SECTION) at 36
                sym = rel.get(off + 32)
                current = coff.symbols[sym].name if sym is not None else None
                found = []
            elif kind == S_BPREL32 and current is not None:
                bp, ti = struct.unpack_from('<iI', body, 0)
                found.append(Local(_name(body, 8), bp, types.size(ti)))
            elif kind == S_END and current is not None:
                # nested blocks end with S_END too: keep collecting until the
                # procedure's own end, recognised by its offset
                out[current] = tuple(found)
    return out


def frame_objects(unit: str, fn: str, base_body) -> list[tuple[int, int]] | None:
    """Our named frame objects as [lo, hi) entry-ESP ranges, or None when
    the debug object is unavailable or its code differs from `base_body`.
    Needs an EBP frame (`push ebp; mov ebp, esp`)."""
    if base_body.data[:3] not in (b'\x55\x8b\xec', b'\x55\x89\xe5'):
        return None
    try:
        from homm3.sema import source
        obj, _src, _rel = source._debug_obj(unit)
        from homm3.core import codeview
        code = codeview.function_bytes(obj, fn)
    except Exception:
        return None
    if not _same_code(code, base_body):
        return None
    locals_ = parse(str(obj)).get(fn)
    if not locals_:
        return None
    spans = [loc.span() for loc in locals_]
    if any(sp is None for sp in spans):
        return None      # an unknown size: no object is safe to bound
    return sorted(spans)


def _same_code(code: bytes, body) -> bool:
    """Byte-identical outside relocation fields (the /Z7 object keeps
    unresolved fields as the matching object does)."""
    from homm3.sema.source import _same_logical_code
    data = bytearray(body.data)
    dbg = bytearray(code[:len(data)] if len(code) >= len(data) else code)
    for site in body.relocs:
        data[site:site + 4] = b'\0\0\0\0'
        dbg[site:site + 4] = b'\0\0\0\0'
    return _same_logical_code(bytes(data), bytes(dbg) + code[len(data):])

"""Function bodies out of the normalized comparison objects.

Both sides are read exactly as objdiff scores them: build/objdiff/
normalized/{base,target} (per image), named by the unit's objdiff.json row.
A body is the bytes from its function symbol to the next function symbol of
its section (or the section end) with each relocation site named by its
target symbol and stored addend.
"""
from __future__ import annotations

import json
import struct
from dataclasses import dataclass, field
from functools import lru_cache
from pathlib import Path

from homm3.compare.canonicalize import CoffObject, FUNCTION_TYPE, MEM_EXECUTE

REL32 = 0x14
DIR32 = 0x06
DIR32NB = 0x07


@dataclass(frozen=True)
class Reloc:
    site: int        # function-relative byte offset of the 4-byte field
    kind: int        # COFF relocation type
    symbol: str      # target symbol name (paired by name across sides)
    addend: int      # signed value stored in the field


@dataclass
class Body:
    name: str
    data: bytes
    relocs: dict[int, Reloc] = field(default_factory=dict)
    # Functions sharing the section, by section offset relative to this
    # body: lets a jump-table entry name another function correctly.
    section_symbols: dict[int, str] = field(default_factory=dict)


@lru_cache(maxsize=64)
def _coff(path: str) -> CoffObject:
    return CoffObject(Path(path).read_bytes())


@lru_cache(maxsize=64)
def _index(path: str):
    """name -> function symbol; section -> sorted function starts;
    section -> relocations sorted by site."""
    coff = _coff(path)
    funcs, starts, relocs = {}, {}, {}
    for sym in coff.symbols.values():
        if sym.section > 0 and sym.typ == FUNCTION_TYPE and \
                coff.sections[sym.section - 1].characteristics & MEM_EXECUTE:
            funcs.setdefault(sym.name, sym)
            starts.setdefault(sym.section, set()).add(sym.value)
    for rel in coff.relocations:
        relocs.setdefault(rel.section, []).append(rel)
    return funcs, {k: sorted(v) for k, v in starts.items()}, relocs


def function_names(path: Path) -> list[str]:
    return list(_index(str(path))[0])


def body(path: Path, name: str) -> Body | None:
    """The body of function *name* in the COFF object at *path*, or None."""
    import bisect
    coff = _coff(str(path))
    funcs, starts, relocs_by_section = _index(str(path))
    sym = funcs.get(name)
    if sym is None:
        return None
    section = coff.sections[sym.section - 1]
    raw = coff.section_bytes(section)
    st = starts[sym.section]
    k = bisect.bisect_right(st, sym.value)
    end = st[k] if k < len(st) else section.raw_size
    data = raw[sym.value:end]
    relocs = {}
    for rel in relocs_by_section.get(sym.section, ()):
        if not sym.value <= rel.site < end:
            continue
        target = coff.symbols[rel.symbol_index]
        site = rel.site - sym.value
        (stored,) = struct.unpack_from("<i", raw, rel.site)
        tname = target.name
        addend = stored
        # A reference through a section symbol or a static label of this
        # same section becomes function-relative (jump tables, local labels).
        if target.section == sym.section and (
                target.index == sym.index or target.typ != FUNCTION_TYPE or
                target.name.startswith('.')):
            tname, addend = '.self', target.value + stored - sym.value
        relocs[site] = Reloc(site, rel.typ, tname, addend)
    return Body(name, data, relocs, {})


@dataclass(frozen=True)
class Unit:
    name: str
    base: Path
    target: Path


def units(objdiff_dir: Path) -> dict[str, Unit]:
    config = json.loads((objdiff_dir / "objdiff.json").read_text())
    out = {}
    for row in config.get("units", []):
        base, target = row.get("base_path"), row.get("target_path")
        if base and target:
            out[row["name"]] = Unit(row["name"], (objdiff_dir / base).resolve(),
                                    (objdiff_dir / target).resolve())
    return out


def report_rows(objdiff_dir: Path):
    """(unit, function, size, fuzzy) from the directory's report.json."""
    path = objdiff_dir / "report.json"
    if not path.is_file():
        return
    for unit in json.loads(path.read_text()).get("units", []):
        for fn in unit.get("functions", []):
            yield unit["name"], fn["name"], int(fn.get("size", 0)), \
                fn.get("fuzzy_match_percent")


_RET_INDEX: dict[str, dict[str, int]] = {}


def ret_index(objdiff_dir: Path) -> dict[str, int]:
    """name -> the `ret N` byte count of every function in the directory's
    retail target objects (the callee's own retail code: how many argument
    bytes it removes). A function whose returns disagree is left out."""
    key = str(objdiff_dir)
    if key in _RET_INDEX:
        return _RET_INDEX[key]
    import capstone
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    out: dict[str, int] = {}
    bad = set()
    for unit in units(objdiff_dir).values():
        if not unit.target.is_file():
            continue
        for name in function_names(unit.target):
            if name in bad:
                continue
            body_ = body(unit.target, name)
            if body_ is None:
                continue
            seen = set()
            for ins in md.disasm(body_.data, 0):
                if ins.mnemonic == 'ret':
                    seen.add(int(ins.op_str, 16) if ins.op_str else 0)
                elif ins.mnemonic == 'int3':
                    break
            if len(seen) == 1:
                n = seen.pop()
                if out.get(name, n) != n:
                    bad.add(name)
                    out.pop(name, None)
                else:
                    out[name] = n
            elif len(seen) > 1:
                bad.add(name)
    _RET_INDEX[key] = out
    return out


_ICF: dict[str, dict[str, str]] = {}
_ICF_KNOWN: dict[str, set] = {}


def known_bodies(objdiff_dir: Path) -> set:
    """Function names whose candidate body the ICF index has seen."""
    icf_aliases(objdiff_dir)
    return _ICF_KNOWN.get(str(objdiff_dir), set())


def icf_aliases(objdiff_dir: Path) -> dict[str, str]:
    """name -> canonical name for functions whose candidate bodies are
    identical (bytes with relocation fields masked, and every relocation's
    site, type, target and addend equal) across the directory's normalized
    candidate objects: what /OPT:ICF folds, so retail may name either. A
    name defined differently by two objects is left out."""
    key = str(objdiff_dir)
    if key in _ICF:
        return _ICF[key]
    import hashlib
    bodies: dict[str, str | None] = {}
    for unit in units(objdiff_dir).values():
        if not unit.base.is_file():
            continue
        for name in function_names(unit.base):
            b = body(unit.base, name)
            if b is None:
                continue
            data = bytearray(b.data)
            while data and data[-1] in (0x90, 0xCC):
                data.pop()
            for site in b.relocs:
                data[site:site + 4] = b'\0\0\0\0'
            h = hashlib.sha1(bytes(data))
            for site in sorted(b.relocs):
                r = b.relocs[site]
                sym = r.symbol if r.symbol != '.self' else '.self'
                h.update(f"|{site}:{r.kind}:{sym}:{r.addend}".encode())
            d = h.hexdigest()
            if name in bodies and bodies[name] != d:
                bodies[name] = None
            else:
                bodies[name] = d
    groups: dict[str, list[str]] = {}
    for name, d in bodies.items():
        if d is not None:
            groups.setdefault(d, []).append(name)
    out = {}
    _ICF_KNOWN[key] = {n for n, d in bodies.items() if d is not None}
    for names in groups.values():
        if len(names) > 1:
            canon = min(names)
            for n in names:
                out[n] = canon
    _ICF[key] = out
    return out


_ADDR: dict[str, dict[str, int]] = {}
_PLACEHOLDER = __import__('re').compile(r"(?:bss|data|rdata|idata)_([0-9a-f]+)")


def address_map(gen_dir: Path) -> dict[str, int]:
    """Data symbol -> retail RVA from the image's synth-PDB inventory
    (build[/<image>]/gen/symbol_names.csv, the claims both sides are named
    from). Address-named placeholders resolve by their name."""
    key = str(gen_dir)
    if key in _ADDR:
        return _ADDR[key]
    out: dict[str, int] = {}
    path = gen_dir / 'symbol_names.csv'
    if path.is_file():
        for line in path.read_text(errors='replace').splitlines():
            if line.startswith('#'):
                continue
            f = line.split(',')
            if len(f) >= 5 and f[4] == 'data':
                try:
                    out.setdefault(f[1], (int(f[0], 16), int(f[3], 16)))
                except ValueError:
                    pass
    _ADDR[key] = out
    return out


def data_rva(name: str, amap: dict) -> tuple[int, int | None] | None:
    """(rva, size) of a data symbol; size None for an address-named placeholder."""
    if name in amap:
        return amap[name]
    m = _PLACEHOLDER.fullmatch(name)
    return (int(m.group(1), 16), None) if m else None

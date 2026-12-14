"""Try relative layout hypotheses on copies of VC6 release objects.

Each row inserts a symbol immediately before or after an anchor in the
unit's text or bss4 order. Symbol prefixes must be unique. bss4 asserts
that the contribution consists of four-byte cells, including unnamed holes.
Only COFF metadata changes. LINK still handles folding and relocation.
"""
from __future__ import annotations

import struct
from pathlib import Path

from homm3.compare.canonicalize import CoffObject, LNK_COMDAT, SYMBOL_SIZE


def _permutation(order: list[int], names: dict[int, str],
                 moves: list[tuple[str, str, str]]) -> dict[int, int]:
    def lookup(prefix: str) -> int:
        hits = [k for k, name in names.items() if name.startswith(prefix)]
        if len(hits) != 1:
            raise ValueError(f"{prefix} matches {len(hits)} symbols")
        return hits[0]

    original = order.copy()
    for symbol, relation, anchor in moves:
        src, dst = lookup(symbol), lookup(anchor)
        if src == dst or relation not in ("before", "after"):
            raise ValueError(f"invalid move: {symbol} {relation} {anchor}")
        if order.index(src) - order.index(dst) == (-1 if relation == "before" else 1):
            continue
        order.remove(src)
        order.insert(order.index(dst) + (relation == "after"), src)
        print(f"[probe] {names[src]} {relation} {names[dst]}")
    return dict(zip(order, original))


def _text(coff: CoffObject, out: bytearray, moves: list[tuple[str, str, str]]) -> None:
    # Move whole COMDATs in the section table. Relocations index the unchanged
    # symbol table. Section numbers also occur in associative COMDAT records.
    sections = {s.index: s for s in coff.sections}
    names = {s.section: s.name for s in coff.symbols.values()
             if s.section > 0 and s.typ == 0x20 and s.value == 0
             and sections[s.section].name == ".text"
             and sections[s.section].characteristics & LNK_COMDAT}
    permute_sections(coff, out, _permutation(list(sections), names, moves))


def permute_sections(coff: CoffObject, out: bytearray, new: dict[int, int]) -> None:
    """Reindex complete COFF sections, retaining every payload and relocation."""
    sections = {s.index: s for s in coff.sections}
    if set(new) != sections.keys() or set(new.values()) != sections.keys():
        raise ValueError("not a permutation of this object's sections")
    for old, index in new.items():
        src, dst = sections[old].header_offset, sections[index].header_offset
        out[dst:dst + 40] = coff.data[src:src + 40]
    for sym in coff.symbols.values():
        if sym.section <= 0:
            continue
        struct.pack_into("<h", out, sym.offset + 12, new[sym.section])
        if sym.storage_class == 3 and sym.aux_count and sym.name == sections[sym.section].name:
            assoc = sym.offset + SYMBOL_SIZE + 12
            parent, selection = struct.unpack_from("<hB", coff.data, assoc)
            if selection == 5:
                struct.pack_into("<h", out, assoc, new[parent])


def _bss4(coff: CoffObject, out: bytearray, moves: list[tuple[str, str, str]]) -> None:
    plain = [s for s in coff.sections if s.name == ".bss" and not s.characteristics & LNK_COMDAT]
    if len(plain) != 1 or plain[0].raw_size % 4:
        raise ValueError("expected one non-COMDAT .bss in four-byte cells")
    bss = plain[0]
    cells = list(range(0, bss.raw_size, 4))
    names = {}
    symbols = [s for s in coff.symbols.values() if s.section == bss.index]
    for sym in symbols:
        if sym.name == ".bss":
            if any(r.symbol_index == sym.index for r in coff.relocations):
                raise ValueError("cannot move cells with section-relative references")
        elif sym.value not in cells or sym.value in names:
            raise ValueError("expected separate four-byte .bss cells")
        else:
            names[sym.value] = sym.name
    for cell in cells:
        names.setdefault(cell, f"@{cell:#x}")
    new = _permutation(cells, names, moves)
    for sym in symbols:
        if sym.name != ".bss":
            struct.pack_into("<I", out, sym.offset + 8, new[sym.value])


def probe_inputs(objects: list[Path], plan: Path, folder: Path) -> list[Path]:
    by_unit = {p.stem: p for p in objects}
    moves = {}
    for number, line in enumerate(plan.read_text().splitlines(), 1):
        fields = line.partition("#")[0].split()
        if not fields:
            continue
        if len(fields) != 5 or fields[0] not in by_unit or fields[1] not in ("text", "bss4"):
            raise ValueError(f"line {number}: expected UNIT text|bss4 SYMBOL before|after ANCHOR")
        unit, kind, symbol, relation, anchor = fields
        moves.setdefault(unit, {}).setdefault(kind, []).append((symbol, relation, anchor))

    folder.mkdir(parents=True, exist_ok=True)
    for unit, groups in moves.items():
        source = by_unit[unit]
        coff = CoffObject(source.read_bytes())
        out = bytearray(coff.data)
        for kind, rows in groups.items():
            print(f"[probe] {source.name} {kind}")
            (_text if kind == "text" else _bss4)(coff, out, rows)
        copy = folder / source.name
        if copy.is_symlink() or (copy.exists() and copy.samefile(source)):
            raise ValueError(f"probe copy would overwrite an input: {copy}")
        copy.write_bytes(out)
        by_unit[unit] = copy
    return [by_unit[p.stem] for p in objects]

"""Try relative layout hypotheses on copies of VC6 release objects.

Each row inserts a symbol immediately before or after an anchor in the
unit's text, data or bss4 order. A symbol is named exactly or by a unique
prefix. bss4 asserts that the contribution consists of four-byte cells,
including unnamed holes. `text` moves the sections of `.text` and its
funclets, `data` those of `.data`, `.rdata` and the RTTI and exception
records, each named by the symbol after its section symbol (a COMDAT's
COMDAT symbol), among the places of its own section name; `bss` rows give a
`.bss` symbol its offset (`SYMBOL at OFFSET`) or the plain `.bss` section
its size (`.bss size SIZE`). `checksum` rows give a code COMDAT's section
the checksum its fold group needs (`SYMBOL set VALUE`): LINK folds two
identical bodies only when their nonzero checksums agree. Only COFF metadata
changes. LINK still handles folding and relocation.

Rows are whitespace-separated, or tab-separated when they hold a tab (a
decorated name with an anonymous namespace contains spaces).
"""
from __future__ import annotations

import struct
from pathlib import Path

from homm3.compare.canonicalize import CoffObject, LNK_COMDAT, SYMBOL_SIZE

#: The section names whose members each moving kind orders: the code with
#: its exception funclets, and the initialized data with the exception and
#: RTTI records.
SECTION_KINDS = {"text": (".text", ".text$x"),
                 "data": (".data", ".rdata", ".rdata$r", ".xdata$x")}
KINDS = (*SECTION_KINDS, "bss4", "bss", "checksum")


def _moved(order: list[int], names: dict[int, str],
           moves: list[tuple[str, str, str]]) -> list[int]:
    """`order` with each move applied in turn."""
    def lookup(prefix: str) -> int:
        hits = [k for k, name in names.items() if name == prefix] or \
            [k for k, name in names.items() if name.startswith(prefix)]
        if len(hits) != 1:
            raise ValueError(f"{prefix} matches {len(hits)} symbols")
        return hits[0]

    order = order.copy()
    for symbol, relation, anchor in moves:
        src, dst = lookup(symbol), lookup(anchor)
        if src == dst or relation not in ("before", "after"):
            raise ValueError(f"invalid move: {symbol} {relation} {anchor}")
        if order.index(src) - order.index(dst) == (-1 if relation == "before" else 1):
            continue
        order.remove(src)
        order.insert(order.index(dst) + (relation == "after"), src)
    return order


def _permutation(order: list[int], names: dict[int, str],
                 moves: list[tuple[str, str, str]]) -> dict[int, int]:
    """{old position: new position} of the moves."""
    return dict(zip(_moved(order, names, moves), order))


def section_symbols(coff: CoffObject, section_names: tuple[str, ...]) -> dict[int, str]:
    """{section number: name} of the object's sections named in
    `section_names`: the symbol that follows the section's own symbol (a
    COMDAT's COMDAT symbol, a funclet's label, a plain section's first
    datum). A section with no such symbol has no name."""
    sections = {s.index: s for s in coff.sections}
    names: dict[int, str] = {}
    count: dict[int, int] = {}
    for sym in sorted(coff.symbols.values(), key=lambda s: s.index):
        section = sections.get(sym.section)
        if section is None or section.name not in section_names:
            continue
        count[sym.section] = count.get(sym.section, 0) + 1
        if count[sym.section] == 2 and not sym.name.startswith("."):
            names[sym.section] = sym.name
    return names


def associations(coff: CoffObject) -> dict[int, int]:
    """{associative COMDAT section: its parent section}."""
    sections = {s.index: s for s in coff.sections}
    parent: dict[int, int] = {}
    for sym in coff.symbols.values():
        if sym.section > 0 and sym.storage_class == 3 and sym.aux_count \
                and sym.name == sections[sym.section].name:
            number, selection = struct.unpack_from("<hB", coff.data, sym.offset + SYMBOL_SIZE + 12)
            if selection == 5 and sections[sym.section].characteristics & LNK_COMDAT:
                parent[sym.section] = number
    return parent


def _sections(coff: CoffObject, out: bytearray, moves: list[tuple[str, str, str]],
              section_names: tuple[str, ...]) -> None:
    # LINK lays out the sections of one name in header order, so the moves
    # reorder the members of each name among the slots that name holds, and
    # the section table is renumbered. Relocations index the unchanged symbol
    # table; section numbers also occur in associative COMDAT records. An
    # associative section (funclet, EH table, FPO record) may not come ahead
    # of its parent, which LINK reads first: it waits for it.
    #
    #   as compiled    [f .text] [g .text] [f$x .text$x] [h .text]
    #   f after h      [g .text] [h .text] [f .text]     [f$x .text$x]
    #                  (.text's places now hold g, h, f; f$x waits for f)
    sections = {s.index: s for s in coff.sections}
    names = section_symbols(coff, section_names)
    parent = associations(coff)
    members: dict[str, list[int]] = {}
    for index, section in sections.items():
        members.setdefault(section.name, []).append(index)
    named = {name: {k: names[k] for k in group if k in names} for name, group in members.items()}
    wanted = {name: group.copy() for name, group in members.items()}
    pending: dict[str, list[tuple[str, str, str]]] = {}

    def home(label: str) -> str | None:
        hits = [name for name, group in named.items() if label in group.values()]
        return hits[0] if len(hits) == 1 else next(iter(
            {name for name, group in named.items()
             for text in group.values() if text.startswith(label)}), None)

    for move in moves:
        if home(move[0]) is None or home(move[0]) != home(move[2]):
            raise ValueError(f"move across section names or unknown: {' '.join(move)}")
        pending.setdefault(home(move[0]), []).append(move)
    for name, rows in pending.items():
        wanted[name] = _moved(members[name], named[name], rows)
    slot = {k: members[name][i] for name, group in wanted.items() for i, k in enumerate(group)}
    order: list[int] = []
    done: set[int] = set()
    heads = {name: 0 for name in wanted}
    while len(order) < len(sections):
        ready = [(slot[wanted[name][i]], name) for name, i in heads.items()
                 if i < len(wanted[name])
                 and (wanted[name][i] not in parent or parent[wanted[name][i]] in done)]
        if not ready:
            raise ValueError("associative sections without their parent")
        _slot, name = min(ready)
        index = wanted[name][heads[name]]
        heads[name] += 1
        order.append(index)
        done.add(index)
    new = dict(zip(order, sections))
    for old, index in new.items():
        src, dst = sections[old].header_offset, sections[index].header_offset
        out[dst:dst + 40] = coff.data[src:src + 40]
    for sym in coff.symbols.values():
        if sym.section <= 0:
            continue
        struct.pack_into("<h", out, sym.offset + 12, new[sym.section])
        if sym.section in parent and sym.storage_class == 3 and sym.aux_count \
                and sym.name == sections[sym.section].name:
            struct.pack_into("<h", out, sym.offset + SYMBOL_SIZE + 12, new[parent[sym.section]])


def _plain_bss(coff: CoffObject):
    plain = [s for s in coff.sections if s.name == ".bss" and not s.characteristics & LNK_COMDAT]
    if len(plain) != 1:
        raise ValueError("expected one non-COMDAT .bss")
    bss = plain[0]
    symbols = [s for s in coff.symbols.values() if s.section == bss.index]
    for sym in symbols:
        if sym.name == ".bss" and any(r.symbol_index == sym.index for r in coff.relocations):
            raise ValueError("cannot move cells with section-relative references")
    return bss, symbols


def _bss4(coff: CoffObject, out: bytearray, moves: list[tuple[str, str, str]]) -> None:
    bss, symbols = _plain_bss(coff)
    if bss.raw_size % 4:
        raise ValueError("expected one non-COMDAT .bss in four-byte cells")
    cells = list(range(0, bss.raw_size, 4))
    names = {}
    for sym in symbols:
        if sym.name == ".bss":
            continue
        if sym.value not in cells or sym.value in names:
            raise ValueError("expected separate four-byte .bss cells")
        names[sym.value] = sym.name
    for cell in cells:
        names.setdefault(cell, f"@{cell:#x}")
    new = _permutation(cells, names, moves)
    for sym in symbols:
        if sym.name != ".bss":
            struct.pack_into("<I", out, sym.offset + 8, new[sym.value])


def _bss(coff: CoffObject, out: bytearray, rows: list[tuple[str, str, str]]) -> None:
    bss, symbols = _plain_bss(coff)
    named = {s.name: s for s in symbols if s.name != ".bss"}
    size = bss.raw_size
    for symbol, relation, number in rows:
        value = int(number, 0)
        if symbol == ".bss" and relation == "size":
            size = value
        elif relation == "at" and symbol in named:
            struct.pack_into("<I", out, named[symbol].offset + 8, value)
        else:
            raise ValueError(f"invalid bss row: {symbol} {relation} {number}")
    placed = [struct.unpack_from("<I", out, s.offset + 8)[0] for s in named.values()]
    if len(set(placed)) != len(placed) or any(v >= size for v in placed):
        raise ValueError(f".bss symbols must keep distinct offsets inside {size:#x} bytes")
    struct.pack_into("<I", out, bss.header_offset + 16, size)


def _checksum(coff: CoffObject, out: bytearray, rows: list[tuple[str, str, str]]) -> None:
    # The section symbol's auxiliary record: Length, NumberOfRelocations,
    # NumberOfLinenumbers, then the CheckSum LINK's fold comparison reads.
    sections = {s.index: s for s in coff.sections}
    labels = {name: index for index, name in section_symbols(coff, (".text",)).items()}
    records = {sym.section: sym for sym in coff.symbols.values()
               if sym.section > 0 and sym.storage_class == 3 and sym.aux_count
               and sym.name == sections[sym.section].name
               and sections[sym.section].characteristics & LNK_COMDAT}
    for symbol, relation, number in rows:
        index = labels.get(symbol)
        if relation != "set" or index is None or index not in records:
            raise ValueError(f"invalid checksum row: {symbol} {relation} {number}")
        struct.pack_into("<I", out, records[index].offset + SYMBOL_SIZE + 8, int(number, 0))


def read_plan(plan: Path, units: set[str]) -> dict[str, dict[str, list[tuple[str, str, str]]]]:
    moves: dict[str, dict[str, list[tuple[str, str, str]]]] = {}
    for number, line in enumerate(plan.read_text().splitlines(), 1):
        if "\t" in line:
            fields = [f for f in line.split("\t") if f]
        else:
            fields = line.partition("#")[0].split()
        if not fields or fields[0].startswith("#"):
            continue
        if len(fields) != 5 or fields[0] not in units or fields[1] not in KINDS:
            raise ValueError(f"line {number}: expected UNIT {'|'.join(KINDS)} "
                             "SYMBOL RELATION ANCHOR")
        unit, kind, symbol, relation, anchor = fields
        moves.setdefault(unit, {}).setdefault(kind, []).append((symbol, relation, anchor))
    return moves


def probe_inputs(objects: list[Path], plan: Path, folder: Path) -> list[Path]:
    by_unit = {p.stem: p for p in objects}
    moves = read_plan(plan, set(by_unit))
    folder.mkdir(parents=True, exist_ok=True)
    for unit, groups in moves.items():
        source = by_unit[unit]
        out = bytearray(source.read_bytes())
        moving = [k for k in SECTION_KINDS if k in groups]
        if moving:
            _sections(CoffObject(bytes(out)), out, [r for k in moving for r in groups[k]],
                      tuple(name for k in moving for name in SECTION_KINDS[k]))
        for kind in ("bss4", "bss"):
            if kind in groups:
                (_bss4 if kind == "bss4" else _bss)(CoffObject(bytes(out)), out, groups[kind])
        if "checksum" in groups:
            _checksum(CoffObject(bytes(out)), out, groups["checksum"])
        print(f"[probe] {source.name}: {', '.join(f'{len(r)} {k}' for k, r in groups.items())}")
        copy = folder / source.name
        if copy.is_symlink() or (copy.exists() and copy.samefile(source)):
            raise ValueError(f"probe copy would overwrite an input: {copy}")
        copy.write_bytes(out)
        by_unit[unit] = copy
    return [by_unit[p.stem] for p in objects]


def probe_folder(objs_dir: Path, plan: Path, folder: Path) -> Path:
    """`folder` holding every object of `objs_dir`: the planned ones as
    probed copies, the others as links to the compiled objects. The link
    reads its objects and archive members from it."""
    import shutil
    if folder.is_dir():
        shutil.rmtree(folder)
    objects = sorted(Path(objs_dir).glob("*.obj"))
    for source, path in zip(objects, probe_inputs(objects, plan, folder)):
        if path == source:
            (folder / source.name).symlink_to(source.resolve())
    return folder

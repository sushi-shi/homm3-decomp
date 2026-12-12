"""homm3.build.icf_order - retail's /OPT:ICF survivors, stated as a link step.

Which identical COMDAT copy LINK keeps is the first copy of its fold group in
MSVCRT's unstable qsort of the whole ICF array (docs/reference/link-layout.md,
"Fold survivors"). That array holds every kept executable COMDAT of every
module, the ones `/OPT:REF` drops included, so retail's survivors follow from
sections retail's image does not show. The link states them instead
(docs/reference/link-layout.md, "Fold survivors as a link step"):

1. A copy of the pinned LINK.EXE whose ICF comparator (0x4337f0) breaks ties
   of LINK's key (raw size, relocation count) by the section's COFF
   line-number count, the larger first. LINK reads that count from the
   section header into con+0x26 (0x46323a) and otherwise uses it only for
   debug line information, which the retail link line does not write. With
   every count zero the copy sorts exactly as LINK does.
2. Copies of the inputs that hold a survivor of
   `config/retail/icf-survivors.tsv` (per image), with that section's
   NumberOfLinenumbers set to 1. Each survivor then precedes the other copies
   of its group in the sorted array, so LINK's own fold loop keeps it.

Nothing else of the inputs changes, and the image is LINK's output.
"""
from __future__ import annotations

import shutil
import struct
from dataclasses import dataclass
from pathlib import Path

#: The ICF comparator of the pinned LINK.EXE 6.00.8447 (file offset of VA
#: 0x4337f0; .text starts at VA 0x401000, file offset 0x1000).
COMPARATOR_VA = 0x4337F0
COMPARATOR_OFFSET = COMPARATOR_VA - 0x400000
#: LINK's 144 comparator bytes 0x4337f0..0x43387f.
ORIGINAL = bytes.fromhex(
    "8b4424048b542408568b088b0285c9750985c00f95c18bc15ec38b491c85c0750583c8ff"
    "5ec38b501c85c9750933c05e85d20f95c0c385d2750583c8ff5ec38b41088b7208538b59"
    "14578b7a142bc38b59182bf78b3d001048003bdf750433c9eb04668b49248b5a183bdf5f"
    "5b750433d2eb04668b52243bc675118bc181e2ffff000025ffff00005e2bc2c32bc65ec3")
#: The replacement: LINK's comparison, then the line-number counts, larger
#: first (assembled with `as --32`; padded with `int3` to the original's
#: length):
#:
#:     push esi; push edi
#:     ecx = *a; edx = *b          a null: return b != null; b null: return -1
#:     ecx = a->con; edx = b->con  the same two rules
#:     eax = size(a) - size(b)     size = con+8 - con+0x14; nonzero: return it
#:     eax = relocs(a) - relocs(b) word con+0x24, 0 in the linker's own module
#:                                 (con+0x18 == [0x481000]); nonzero: return it
#:     return lines(b) - lines(a)  word con+0x26
REPLACEMENT = bytes.fromhex(
    "56578b4c240c8b098b5424108b1285c9744d85d274528b491c8b521c85c9743f85d27444"
    "8b41082b41148b72082b721429f075288b3d0010480039791874040fb7412431f6397a18"
    "74040fb7722429f0750a0fb742260fb7712629f05f5ec331c085d20f95c0ebf483c8ffeb"
    "ef")
REPLACEMENT = REPLACEMENT + b"\xcc" * (len(ORIGINAL) - len(REPLACEMENT))


def patch_linker(data: bytes) -> bytes:
    """The pinned LINK.EXE's bytes with the tie-breaking comparator."""
    found = data[COMPARATOR_OFFSET:COMPARATOR_OFFSET + len(ORIGINAL)]
    if found != ORIGINAL:
        raise ValueError("LINK.EXE: the ICF comparator at 0x4337f0 is not LINK 6.00.8447's")
    return data[:COMPARATOR_OFFSET] + REPLACEMENT + data[COMPARATOR_OFFSET + len(REPLACEMENT):]


# ------------------------------------------------------------------ table --

@dataclass(frozen=True)
class Survivor:
    """One row of the table: retail keeps `module`'s copy (the COMDAT
    section whose symbol is `symbol`) of the group at `retail`."""
    retail: int
    module: str          # `unit.obj`, or `LIB.lib(member.obj)` as /VERBOSE prints it
    symbol: str
    size: int
    relocs: int


def read_table(path: Path) -> list[Survivor]:
    rows = []
    for line in Path(path).read_text().splitlines():
        if not line.strip() or line.startswith("#") or line.startswith("retail\t"):
            continue
        retail, module, symbol, size, relocs = line.split("\t")[:5]
        rows.append(Survivor(int(retail, 16), module, symbol, int(size), int(relocs)))
    return rows


def write_table(path: Path, rows: list[Survivor], header: str) -> None:
    lines = [header.rstrip("\n"), "retail\tmodule\tsymbol\tsize\trelocs"]
    lines += [f"{r.retail:#x}\t{r.module}\t{r.symbol}\t{r.size}\t{r.relocs}"
              for r in sorted(rows, key=lambda r: (r.retail, r.module, r.symbol))]
    Path(path).write_text("\n".join(lines) + "\n")


# ----------------------------------------------------------------- marking --

def _sections(data: bytes, base: int = 0):
    """(header offset, raw size, relocs, line count, comdat symbol) of each
    section of the COFF object at `base` in `data`."""
    _m, nsec, _t, symoff, nsym, optsz, _c = struct.unpack_from("<HHIIIHH", data, base)
    strtab = base + symoff + 18 * nsym
    symbols: dict[int, str] = {}
    seen: set[int] = set()
    i = 0
    while i < nsym:
        o = base + symoff + 18 * i
        raw = data[o:o + 8]
        if raw[:4] == b"\0\0\0\0":
            start = strtab + struct.unpack_from("<I", raw, 4)[0]
            name = data[start:data.index(b"\0", start)].decode("latin-1")
        else:
            name = raw.rstrip(b"\0").decode("latin-1")
        sec, = struct.unpack_from("<h", data, o + 12)
        naux = data[o + 17]
        if 0 < sec <= nsec:
            if sec in seen and sec not in symbols:
                symbols[sec] = name          # the COMDAT symbol follows the section symbol
            seen.add(sec)
        i += 1 + naux
    out = []
    for k in range(nsec):
        header = base + 20 + optsz + 40 * k
        size, = struct.unpack_from("<I", data, header + 16)
        relocs, lines = struct.unpack_from("<HH", data, header + 32)
        out.append((header, size, relocs, lines, symbols.get(k + 1)))
    return out


def mark(data: bytearray, base: int, rows: list[Survivor], where: str) -> list[Survivor]:
    """Set NumberOfLinenumbers to 1 on each row's section of the object at
    `base`; returns the rows marked."""
    sections = _sections(bytes(data), base)
    done = []
    for row in rows:
        hits = [s for s in sections if s[4] == row.symbol]
        if len(hits) != 1:
            raise ValueError(f"{where}: {len(hits)} sections define {row.symbol}")
        header, size, relocs, _lines, _symbol = hits[0]
        if (size, relocs) != (row.size, row.relocs):
            raise ValueError(f"{where}: {row.symbol} is ({size}, {relocs}), "
                             f"the table states ({row.size}, {row.relocs})")
        struct.pack_into("<H", data, header + 34, 1)
        done.append(row)
    return done


def _members(data: bytes):
    """(basename, body offset, size) of each member of a `!<arch>` library."""
    if data[:8] != b"!<arch>\n":
        raise ValueError("not an archive")
    pos, longnames = 8, b""
    while pos + 60 <= len(data):
        name = data[pos:pos + 16].decode("latin-1").rstrip()
        size = int(data[pos + 48:pos + 58].strip() or 0)
        body = pos + 60
        pos += 60 + size + (size & 1)
        if name == "//":
            longnames = data[body:body + size]
            continue
        if name == "/":
            continue
        if name.startswith("/") and name[1:].isdigit():
            start = int(name[1:])
            end = longnames.find(b"\0", start)
            name = longnames[start:end if end >= 0 else None].decode("latin-1")
        yield name.rstrip("/").replace("\\", "/").rsplit("/", 1)[-1], body, size


def marked_inputs(objs: list[Path], libraries: list[str], rows: list[Survivor],
                  folder: Path, libpaths: list[Path] = ()) -> tuple[list[Path], list[str], bool]:
    """The link's inputs with every row's survivor marked: a changed input
    is copied into `folder` under its own name, the others stay. A library
    the objects name as a default library (searched in `libpaths`) is copied
    too; the third value says the link has to search `folder` first."""
    if folder.is_dir():
        shutil.rmtree(folder)       # no copy of an earlier table stays
    folder.mkdir(parents=True)
    objects = {Path(o).name.lower(): k for k, o in enumerate(objs)}
    archives = {Path(lib).name.lower(): k for k, lib in enumerate(libraries)}
    by_input: dict[tuple[str, str | None], list[Survivor]] = {}
    for row in rows:
        if row.module.endswith(")") and "(" in row.module:
            lib, member = row.module[:-1].split("(", 1)
            by_input.setdefault((lib.lower(), member.lower()), []).append(row)
        else:
            by_input.setdefault((row.module.lower(), None), []).append(row)
    objs, libraries = list(objs), list(libraries)
    lib_rows: dict[str, dict[str, list[Survivor]]] = {}
    for (name, member), group in by_input.items():
        if member is None:
            if name not in objects:
                raise ValueError(f"icf survivors: {name} is not an input object")
            source = Path(objs[objects[name]])
            data = bytearray(source.read_bytes())
            mark(data, 0, group, name)
            copy = folder / source.name
            copy.write_bytes(bytes(data))
            objs[objects[name]] = copy
        else:
            lib_rows.setdefault(name, {})[member] = group
    searched = False
    for name, members in lib_rows.items():
        if name in archives:
            source = Path(libraries[archives[name]])
        else:
            source = next((f for d in libpaths if Path(d).is_dir() for f in Path(d).iterdir()
                           if f.name.lower() == name), None)
            if source is None:
                raise ValueError(f"icf survivors: no library {name}")
            searched = True
        data = bytearray(source.read_bytes())
        for member, group in members.items():
            remaining = list(group)
            for basename, body, _size in _members(bytes(data)):
                if basename.lower() != member or not remaining:
                    continue
                if data[body:body + 2] != b"\x4c\x01":
                    continue
                symbols = {s[4] for s in _sections(bytes(data), body)}
                here = [r for r in remaining if r.symbol in symbols]
                if here:
                    mark(data, body, here, f"{name}({member})")
                    remaining = [r for r in remaining if r not in here]
            if remaining:
                raise ValueError(f"icf survivors: {name}({member}) defines none of "
                                 + ", ".join(r.symbol for r in remaining))
        copy = folder / source.name
        copy.write_bytes(bytes(data))
        if name in archives:
            libraries[archives[name]] = str(copy)
    return objs, libraries, searched

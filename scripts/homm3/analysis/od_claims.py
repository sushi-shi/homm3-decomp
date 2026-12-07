"""homm3.analysis.od_claims - byte targets in the /Od SoD 3.1 game.

The unoptimized Simplified Chinese SoD 3.1 game (`homm3 odbuild`) links the
same prebuilt Victor archive as Complete, but its debug link keeps every
function of every loaded member: the bodies Complete's `/OPT:REF` drops are
there in the archive's own bytes (docs/vc6/victor-library.md). A function
that has such a body carries the claim

    OD_ADDRESS(0x7401f0, 0xa8)

in its claim block (include/Game/va.h; evidence, like DC_LOC: no scanner of
the Windows images reads it). This command compares the claimed bodies with
the unit's compiled object:

    homm3 --image h3ccmped odbuild claims [UNIT ...] [--diff NAME]

Each claim reads its unit's object in build/<image>/objdiff/base (the build
compiles it), finds the function's COMDAT and compares the first `size`
bytes with the /Od image at the claimed address; the object's relocated
fields are masked on both sides, and the section may run past `size` only
with padding (nop or int3). The relocation targets themselves are not
compared.
"""
from __future__ import annotations

import argparse
import re
import struct
import sys
import tomllib
from dataclasses import dataclass
from pathlib import Path

from homm3.core import common
from homm3.core.images import path as image_path

ROOT = common.HOMM3_DIR
PADDING = (0x90, 0xCC)

#: `OD_ADDRESS(va, size)` and the definition it stands above.
CLAIM = re.compile(r"^[ \t]*OD_ADDRESS\s*\(\s*(0[xX][0-9a-fA-F]+)\s*,\s*(0[xX][0-9a-fA-F]+|\d+)\s*\)")
DEFINITION = re.compile(r"([A-Za-z_]\w*)\s*\(")
CLAIM_LINE = re.compile(r"^[ \t]*[A-Z_]+\s*\(")
KEYWORDS = {"WINAPI", "_export", "__cdecl", "__stdcall", "_cdecl", "CALLBACK", "static",
            "int", "void", "unsigned", "char", "short", "long", "BOOL"}


@dataclass(frozen=True)
class Claim:
    unit: str
    name: str
    va: int
    size: int
    line: int


@dataclass
class Result:
    claim: Claim
    found: bool
    same: int = 0
    compared: int = 0
    tail_ok: bool = True

    @property
    def exact(self) -> bool:
        return self.found and self.tail_ok and self.same == self.compared == self.claim.size


def claims_in(text: str, unit: str) -> list[Claim]:
    """Every OD_ADDRESS claim of a source and the function defined below it."""
    lines = text.splitlines()
    out = []
    for i, line in enumerate(lines):
        hit = CLAIM.match(line)
        if not hit:
            continue
        j = i + 1
        while j < len(lines) and CLAIM_LINE.match(lines[j]):
            j += 1
        header = " ".join(lines[j:j + 3])
        name = next((m.group(1) for m in DEFINITION.finditer(header)
                     if m.group(1) not in KEYWORDS), None)
        if name:
            out.append(Claim(unit, name, int(hit.group(1), 16), int(hit.group(2), 0), i + 1))
    return out


# --------------------------------------------------------------------------
# COFF

def _symbol_name(data: bytes, at: int, strtab: int) -> str:
    raw = data[at:at + 8]
    if raw[:4] == b"\0\0\0\0":
        start = strtab + struct.unpack_from("<I", raw, 4)[0]
        return data[start:data.index(b"\0", start)].decode("latin-1")
    return raw.rstrip(b"\0").decode("latin-1")


def functions(data: bytes) -> dict[str, tuple[bytes, list[int]]]:
    """Each function symbol of an i386 COFF object that starts its section:
    the section's bytes and its relocation offsets."""
    _m, nsec, _t, symoff, nsym, opt, _c = struct.unpack_from("<HHIIIHH", data, 0)
    strtab = symoff + 18 * nsym
    sections = []
    for k in range(nsec):
        at = 20 + opt + 40 * k
        size, raw, reloc = struct.unpack_from("<III", data, at + 16)
        count = struct.unpack_from("<H", data, at + 32)[0]
        relocs = [struct.unpack_from("<I", data, reloc + 10 * r)[0] for r in range(count)]
        sections.append((data[raw:raw + size], relocs))
    out = {}
    i = 0
    while i < nsym:
        at = symoff + 18 * i
        value, section, kind, _storage, aux = struct.unpack_from("<IhHBB", data, at + 8)
        if section > 0 and value == 0 and kind >> 4 == 2:
            out.setdefault(_symbol_name(data, at, strtab), sections[section - 1])
        i += 1 + aux
    return out


def lookup(table: dict, name: str):
    """A C function under its decorated spellings (`_f`, `_f@8`)."""
    if "_" + name in table:
        return table["_" + name]
    for symbol, body in table.items():
        if symbol.startswith("_" + name + "@") and symbol[len(name) + 2:].isdigit():
            return body
    return table.get(name)


def compare(claim: Claim, table: dict, read) -> Result:
    """The claim against an object's function table; `read(va, n)` gives the
    /Od image's bytes."""
    entry = lookup(table, claim.name)
    if entry is None:
        return Result(claim, False)
    body, relocs = entry
    masked = {r + k for r in relocs for k in range(4)}
    target = read(claim.va, claim.size)
    n = min(len(body), claim.size)
    same = sum(1 for k in range(n) if k in masked or body[k] == target[k])
    tail_ok = len(body) >= claim.size and all(b in PADDING for b in body[claim.size:])
    return Result(claim, True, same, claim.size, tail_ok)


# --------------------------------------------------------------------------

def units(image: str | None) -> dict[str, str]:
    """unit -> source path of the selected image's manifest."""
    with (ROOT / image_path("config/units.toml", image)).open("rb") as f:
        data = tomllib.load(f)
    return {u["unit"]: u["source"] for u in data.get("unit", []) if "source" in u}


def reader():
    from homm3.analysis.od_build import Pe, read_od_image
    pe = Pe.parse(read_od_image(ROOT))

    def read(va: int, n: int) -> bytes:
        for _name, sva, vsize, raw, rawsize, _flags in pe.sections:
            if sva <= va < sva + max(vsize, rawsize):
                at = raw + va - sva
                return pe.data[at:at + n]
        raise ValueError(f"0x{va:08x} is outside the /Od image")
    return read


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(prog="homm3 odbuild claims", description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("units", nargs="*", help="units to compare (default: every claiming unit)")
    ap.add_argument("--diff", help="print the differing offsets of one function")
    ap.add_argument("--quiet", action="store_true", help="only non-exact rows and the total")
    args = ap.parse_args(argv)
    read = reader()
    objects = ROOT / image_path("build/objdiff/base")
    total = exact = 0
    for unit, source in sorted(units(None).items()):
        if args.units and unit not in args.units:
            continue
        path = ROOT / source
        if not path.is_file():
            continue
        found = claims_in(path.read_text(errors="replace"), unit)
        if not found:
            continue
        obj = objects / f"{unit}.obj"
        table = functions(obj.read_bytes()) if obj.is_file() else {}
        for claim in found:
            r = compare(claim, table, read)
            total += 1
            exact += r.exact
            state = "exact" if r.exact else ("missing" if not r.found else
                                            f"{100.0 * r.same / max(r.compared, 1):6.2f}%"
                                            + ("" if r.tail_ok else " size"))
            if not (args.quiet and r.exact):
                print(f"{unit:20} {claim.name:36} 0x{claim.va:08x} 0x{claim.size:04x} {state}")
            if args.diff == claim.name and r.found:
                body, relocs = lookup(table, claim.name)
                target = read(claim.va, max(claim.size, len(body)))
                masked = {o + k for o in relocs for k in range(4)}
                for k in range(max(len(body), claim.size)):
                    a = body[k] if k < len(body) else None
                    if k not in masked and (a != target[k]):
                        print(f"  +0x{k:04x} ours {a if a is None else f'{a:02x}'} od {target[k]:02x}")
    print(f"[odbuild claims] {exact}/{total} exact")
    return 0 if exact == total else 1


if __name__ == "__main__":
    sys.exit(main())

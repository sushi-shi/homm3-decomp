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
    homm3 odbuild claims textntry --objects build/od-build/obj

For archive members use build/<image>/objdiff/base. For game C++ use the
/Od object and its /Gr symbol names from build/od-build/obj. The source
VA selects the decorated function independently of OD_ADDRESS where both
are available. Find the function's COMDAT and compare the first `size`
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
DEFINITION = re.compile(r"(operator\s*[^\w\s(]+|~?[A-Za-z_]\w*)\s*\(")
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
    complete: int | None = None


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
            complete = None
            k = i - 1
            while k >= 0 and CLAIM_LINE.match(lines[k]):
                va = re.match(r"^\s*VA\s*\(\s*(0[xX][0-9a-fA-F]+)\s*,", lines[k])
                if va:
                    complete = int(va[1], 0)
                    break
                k -= 1
            out.append(Claim(unit, name, int(hit.group(1), 16), int(hit.group(2), 0),
                             i + 1, complete))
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


def cpp_bodies(obj: Path, complete, chinese, exceptions):
    """Keep overloaded members distinct when translating /Gr names to __cdecl."""
    from homm3.analysis import od_build

    if not obj.is_file():
        return {}
    table = functions(obj.read_bytes())
    names = obj.with_suffix(".names")
    aliases = (od_build.convention_names(list(table), names.read_text().splitlines())
               if names.is_file() else {})
    by_name = {aliases.get(s, s): b for s, b in table.items()}
    out = {row.rva + 0x400000: by_name[name]
           for (unit, name), row in complete.items()
           if unit == obj.stem and row.rva is not None and name in by_name}
    # A reviewed parameter change alters the decorated name, for example
    # font::DrawCharacter(int, ...) vs the Chinese pointer argument. Use
    # the qualified name only when both signatures are explicitly reviewed
    # and neither build has an overload. OD_ADDRESS never selects the body.
    for (unit, name), row in complete.items():
        if (unit != obj.stem or row.rva is None or name in by_name or name not in exceptions
                or "@@" not in name):
            continue
        prefix = name.split("@@", 1)[0] + "@@"
        original = [s for u, s in complete if u == unit and s.startswith(prefix)]
        candidates = [s for s in by_name if s.startswith(prefix)]
        if len(original) == len(candidates) == 1 and candidates[0] in exceptions:
            out[row.rva + 0x400000] = by_name[candidates[0]]
    # SoD-only functions have no Complete RVA. Require their source name
    # too, so another function at the same address cannot stand in for it.
    for (unit, name), row in chinese.items():
        if unit != obj.stem or row.od_va == "-":
            continue
        symbol = name.removesuffix("@" + unit)
        if symbol in by_name:
            if symbol.startswith("??1"):
                short = "~" + symbol[3:].split("@", 1)[0]
            else:
                short = symbol.removeprefix("??0").lstrip("?").split("@", 1)[0]
            out[short, int(row.od_va, 0)] = by_name[symbol]
    return out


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


def base_relocations(data: bytes) -> set[int]:
    """The DIR32 sites (VAs) of a PE image's base relocation directory."""
    pe = struct.unpack_from("<I", data, 0x3c)[0]
    count, optsize = struct.unpack_from("<H", data, pe + 6)[0], struct.unpack_from("<H", data, pe + 20)[0]
    base = struct.unpack_from("<I", data, pe + 24 + 28)[0]
    rva, size = struct.unpack_from("<II", data, pe + 24 + 96 + 5 * 8)
    at = None
    for k in range(count):
        vsize, va, _rs, raw = struct.unpack_from("<IIII", data, pe + 24 + optsize + 40 * k + 8)
        if va <= rva < va + vsize:
            at = raw + rva - va
    sites = set()
    end = at + size if at is not None else 0
    while at is not None and at < end:
        page, block = struct.unpack_from("<II", data, at)
        if not block:
            break
        for k in range((block - 8) // 2):
            entry = struct.unpack_from("<H", data, at + 8 + 2 * k)[0]
            if entry >> 12 == 3:
                sites.add(base + page + (entry & 0xfff))
        at += block
    return sites


def od_key(read, sites: set[int], va: int, size: int) -> tuple[int, int]:
    """LINK's ICF key of the archive's COMDAT for a claimed body: VC5 pads an
    optimized function's section with nops to 16 bytes; its relocations are
    the body's DIR32 sites and its rel32 branches out of the body. An
    unoptimized function (the PCX kernels) is not padded by the compiler.
    A structured-exception frame's fs:[0] operands are DIR32 relocations to
    __except_list in the object, absent from the image's base relocations."""
    import capstone
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    relocs = sum(1 for site in sites if va <= site < va + size)
    for ins in md.disasm(read(va, size), va):
        if ins.mnemonic in ("call", "jmp") and ins.op_str.startswith("0x") \
                and not va <= int(ins.op_str, 16) < va + size:
            relocs += 1
        elif "fs:[0]" in ins.op_str:
            relocs += 1
    padded = read(va + size, 1) != b"\xcc"   # the linker fills with int3 behind
    return ((size + 15) & ~15) if padded else size, relocs   # an unpadded section


def reader():
    from homm3.analysis.od_build import Pe, read_od_image
    pe = Pe.parse(read_od_image(ROOT))
    reader.sites = base_relocations(pe.data)

    def read(va: int, n: int) -> bytes:
        for _name, sva, vsize, raw, rawsize, _flags in pe.sections:
            if sva <= va < sva + max(vsize, rawsize):
                at = raw + va - sva
                return pe.data[at:at + n]
        raise ValueError(f"0x{va:08x} is outside the /Od image")
    return read


def print_side_by_side(ours: bytes, od: bytes, va: int) -> None:
    import capstone
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    left = [f"{i.address - va:4x} {i.mnemonic} {i.op_str}" for i in md.disasm(ours, va)]
    right = [f"{i.address - va:4x} {i.mnemonic} {i.op_str}" for i in md.disasm(od, va)]
    for k in range(max(len(left), len(right))):
        a = left[k] if k < len(left) else ""
        b = right[k] if k < len(right) else ""
        mark = " " if a[5:] == b[5:] else "|"
        print(f"{a:44.44} {mark} {b}")


def main(argv: list[str] | None = None) -> int:
    from homm3.analysis import od_score
    from homm3.core import paths
    from homm3.match import status

    ap = argparse.ArgumentParser(prog="homm3 odbuild claims", description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("units", nargs="*", help="units to compare (default: every claiming unit)")
    ap.add_argument("--objects", type=Path, default=ROOT / "build/od-build/obj",
                    help="directory of Chinese game /Od objects and .names files")
    ap.add_argument("--diff", help="print the differing offsets of one function")
    ap.add_argument("--quiet", action="store_true", help="only non-exact rows and the total")
    ap.add_argument("--disasm", help="print one function's two bodies side by side")
    ap.add_argument("--keys", action="store_true",
                    help="also compare each section's /OPT:ICF key (padded size, relocations)")
    args = ap.parse_args(argv)
    read = reader()
    objects = ROOT / image_path("build/objdiff/base")
    game = paths.is_game()
    if game:
        complete, chinese = status.load_baseline(), od_score.load_ledger()
        exceptions = od_score.load_exceptions()
    total = exact = keyed = 0
    for unit, source in sorted(units(None).items()):
        if args.units and unit not in args.units:
            continue
        path = ROOT / source
        # A shared game's OD_ADDRESS belongs to the Chinese game build,
        # including when an editor compiles another copy of that C++ file.
        cpp = path.suffix == ".cpp"
        if (cpp and not game) or not path.is_file():
            continue
        found = claims_in(path.read_text(errors="replace"), unit)
        if not found:
            continue
        obj = (args.objects if cpp else objects) / f"{unit}.obj"
        by_va = cpp_bodies(obj, complete, chinese, exceptions) if cpp else {}
        base = functions(obj.read_bytes()) if not cpp and obj.is_file() else {}
        for claim in found:
            table = base
            if cpp:
                body = by_va.get(claim.complete or (claim.name, claim.va))
                table = {claim.name: body} if body else {}
            r = compare(claim, table, read)
            total += 1
            exact += r.exact
            state = "exact" if r.exact else ("missing" if not r.found else
                                            f"{100.0 * r.same / max(r.compared, 1):6.2f}%"
                                            + ("" if r.tail_ok else " size"))
            if args.keys and r.found:
                body, relocs = lookup(table, claim.name)
                ours, theirs = (len(body), len(relocs)), od_key(read, reader.sites, claim.va, claim.size)
                keyed += ours == theirs
                if ours != theirs:
                    state += f"  key ours (0x{ours[0]:x},{ours[1]}) od (0x{theirs[0]:x},{theirs[1]})"
            if not (args.quiet and r.exact and not (args.keys and "key" in state)):
                print(f"{unit:20} {claim.name:36} 0x{claim.va:08x} 0x{claim.size:04x} {state}")
            if args.disasm == claim.name and r.found:
                body, _relocs = lookup(table, claim.name)
                print_side_by_side(body, read(claim.va, max(claim.size, len(body))), claim.va)
            if args.diff == claim.name and r.found:
                body, relocs = lookup(table, claim.name)
                target = read(claim.va, max(claim.size, len(body)))
                masked = {o + k for o in relocs for k in range(4)}
                for k in range(max(len(body), claim.size)):
                    a = body[k] if k < len(body) else None
                    if k not in masked and (a != target[k]):
                        print(f"  +0x{k:04x} ours {a if a is None else f'{a:02x}'} od {target[k]:02x}")
    print(f"[odbuild claims] {exact}/{total} exact" + (f", {keyed}/{total} keys" if args.keys else ""))
    return 0 if exact == total else 1


if __name__ == "__main__":
    sys.exit(main())

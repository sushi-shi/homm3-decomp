#!/usr/bin/env python3
"""homm3 odbuild - the unoptimized Simplified Chinese SoD 3.1 game, paired with ours.

The Simplified Chinese disc’s `Heroes3.exe` (2000-07-18, the localizer tree
`D:\\Source_Code\\Game`, VC6 RTM) was linked from `/Od /ZI` objects with
incremental linking and the debug CRT: functions are reached through
incremental-link jump thunks (ILT, from 0x401005), nothing is inlined and
nothing is discarded. Every inline member, header helper and template body
its source had is its own function, every local keeps its own frame slot,
and statements compile one by one in source order.

The decisive pairing is with OUR source compiled the same way:
`homm3 odbuild compile` builds each game unit with `/Od /ZI` and, as the
/Od project did, `__cdecl` (no /Gr; `__fastcall` defined away) into
build/od-build/obj; a second /Gr compile only supplies our build's names
for the symbols. Archive members retain the release profiles used by the
linker. VC6 RTM and SP3 emit the same `/Od` code, so (od_ours.py)

  1. a body whose bytes, with relocated fields masked, are unique and equal
     on both sides pairs outright (ratio 1.0);
  2. equal bodies name each other's callees, function addresses and data
     field by field, so one of many equal template instances is told by
     its callers, and a callee whose own bytes differ is still found;
  3. a named vtable's slots pair in order;
  4. a differing pair's call list names the callees between two calls both
     sides name alike;
  5. in each unit, in the /Od link order (alphabetical by file name), the
     functions between two paired ones pair in emission order by
     instruction similarity (ratio < 1.0);
  6. Complete's functions pair through their names; the rest (CRT, library)
     through RTTI vtables, unique strings, import sets, vtable slots and the
     call graph, checked against each function's convention and argument
     bytes and against the link order.

What it shows:

  score     (od_score.py) every function of ours scored against its /Od
            body, banked CUR/MAX/HIST in config/od_baseline.tsv: the
            second byte target;
  compare   per function, the calls the /Od build makes that ours does not
            (a helper our source pastes or lacks) and the reverse;
  diff      one function's /Od body against ours, frame slots numbered by
            first use (`-0x28->-8`: the local order), calls and data named;
  frames    which rule laid the /Od build's frames out: declaration order
            (its objects were /ZI) or the name-hash buckets of plain /Od;
  sites     call sites of bodies equal on both sides where the /Od build
            calls another function of the same shape than our source does;
  ours      our functions with their /Od bodies, the method that paired
            them and how alike the bytes are; `--unpaired` lists the rest;
  lacking   /Od functions in our units' range that none of ours took: the
            helpers our source does not have and bodies Complete's link
            dropped (`/OPT:REF`);
  helpers   Complete-paired callers' /Od callees with no counterpart call in
            Complete (the inlined helpers), from the binary pairing alone.

A localizer tree of SoD 3.1: its font code was changed for Chinese text and
Complete-only changes are absent, so a difference is a lead to check with
retail, never a verdict. The executable is never run; it is only parsed and
verified against its pinned size and SHA-256.

  homm3 odbuild compile [UNIT ...]
  homm3 odbuild score [UNIT ...] [--bank] [--write-readme] [--list KIND]
  homm3 odbuild pair | compare | sites | ours | lacking | helpers [--out build/od-build]
  homm3 odbuild diff NAME [--od VA]
  homm3 odbuild show VA|NAME
  homm3 odbuild disasm OD-VA|NAME [--retail]
  homm3 odbuild unreferenced

The binary is found through $HOMM3_OD_BUILD_DIR or beside this checkout or
the main checkout in `homm3-orig/versions/sod-chs-2000-disc/` (original
disc) or `homm3-orig/versions/sod-chs-2000/` (collection reissue).
"""
from __future__ import annotations

import argparse
import bisect
import collections
from dataclasses import dataclass, field
import hashlib
import os
from pathlib import Path
import pickle
import re
import shutil
import struct
import subprocess
import sys

from homm3.core import common

ROOT = common.HOMM3_DIR
OUT = ROOT / "build/od-build"
DISC_RELATIVE = "versions/sod-chs-2000-disc"
RELATIVE = "versions/sod-chs-2000"
DISC_SHA256 = "3f5068703f25f392a61e9e120f2f1f00016c4b83e04c714f169333618c0218f4"
PIN = ("Heroes3.exe", 4521984,
       "7f6d7ba781e51fb7f9121388f351588b15ebc8d0a3febcc44144d151ccebe207")
CACHE_VERSION = 12
OURS_VERSION = (CACHE_VERSION, 5)  # Object pairing changes independently of image decoding.

u32 = lambda data, at: struct.unpack_from("<I", data, at)[0]


def locate(root: Path | None = None) -> Path | None:
    env = os.environ.get("HOMM3_OD_BUILD_DIR")
    if env:
        return Path(env) if Path(env).is_dir() else None
    root = Path(root or ROOT)
    bases = [root.parent]
    common_dir = subprocess.run(["git", "rev-parse", "--path-format=absolute",
                                 "--git-common-dir"], cwd=root,
                                capture_output=True, text=True).stdout.strip()
    if common_dir:
        bases += [Path(common_dir).parent, Path(common_dir).parent.parent]
    for relative in (DISC_RELATIVE, RELATIVE):
        for base in bases:
            for folder in ("homm3-orig", "orig"):
                path = base / folder / relative
                if (path / PIN[0]).is_file():
                    return path
    return None


POST_LINK_EDITS = "config/od_post_link_edits.tsv"


def post_link_edits(root: Path | None = None) -> list[tuple[int, bytes, bytes]]:
    """(file offset, retail bytes, link bytes) of the reviewed edits made in
    the collection copy of the Chinese image (config/od_post_link_edits.tsv)."""
    path = Path(root or ROOT) / POST_LINK_EDITS
    if not path.is_file():
        return []
    out = []
    for number, line in enumerate(path.read_text().splitlines(), 1):
        if not line.strip() or line.startswith("#") or line.startswith("kind\t"):
            continue
        kind, offset, size, retail, link = line.split("\t")[:5]
        retail, link = bytes.fromhex(retail), bytes.fromhex(link)
        if kind != "bytes" or not len(retail) == len(link) == int(size, 0):
            raise SystemExit(f"[odbuild] {path.name}:{number}: `bytes` row of equal sizes expected")
        out.append((int(offset, 0), retail, link))
    return out


def read_od_image(root: Path | None = None, *, as_linked: bool = True) -> bytes:
    """Read either pinned release. Default to the exact original disc image."""
    folder = locate(root)
    name, size, digest = PIN
    if folder is None or not (folder / name).is_file():
        raise SystemExit(f"[odbuild] {name} not found: set $HOMM3_OD_BUILD_DIR or put it in "
                         f"../homm3-orig/{DISC_RELATIVE}/ or ../homm3-orig/{RELATIVE}/")
    data = (folder / name).read_bytes()
    actual = hashlib.sha256(data).hexdigest()
    if len(data) != size or actual not in (DISC_SHA256, digest):
        raise SystemExit(f"[odbuild] {folder / name}: not a pinned SoD 3.1 /Od Heroes3.exe")
    if actual == DISC_SHA256 or not as_linked:
        return data
    image = bytearray(data)
    for offset, retail, link in post_link_edits(root):
        if image[offset:offset + len(retail)] != retail:
            raise SystemExit(f"[odbuild] {POST_LINK_EDITS}: the image does not hold "
                             f"{retail.hex()} at {offset:#x}")
        image[offset:offset + len(link)] = link
    if hashlib.sha256(image).hexdigest() != DISC_SHA256:
        raise SystemExit(f"[odbuild] {POST_LINK_EDITS}: restored image differs from the original disc")
    return bytes(image)


# --------------------------------------------------------------------------
# PE

@dataclass
class Pe:
    data: bytes
    base: int
    sections: list[tuple[str, int, int, int, int, int]]  # name, va, vsize, raw, rawsize, flags
    imports: dict[int, str] = field(default_factory=dict)  # IAT slot VA -> "dll!name"

    @classmethod
    def parse(cls, data: bytes) -> "Pe":
        pe = u32(data, 0x3c)
        if data[pe:pe + 4] != b"PE\0\0":
            raise ValueError("not a PE file")
        nsec, = struct.unpack_from("<H", data, pe + 6)
        optsize, = struct.unpack_from("<H", data, pe + 20)
        base = u32(data, pe + 24 + 28)
        sections = []
        for i in range(nsec):
            at = pe + 24 + optsize + 40 * i
            name = data[at:at + 8].rstrip(b"\0").decode("latin1")
            vsize, va, rawsize, raw = struct.unpack_from("<IIII", data, at + 8)
            flags = u32(data, at + 36)
            sections.append((name, base + va, vsize, raw, rawsize, flags))
        self = cls(data, base, sections)
        import_rva = u32(data, pe + 24 + 104)
        if import_rva:
            self._read_imports(base + import_rva)
        return self

    def offset(self, va: int) -> int | None:
        for _name, start, vsize, raw, rawsize, _flags in self.sections:
            if start <= va < start + max(vsize, rawsize) and va - start < rawsize:
                return raw + va - start
        return None

    def dword(self, va: int) -> int | None:
        at = self.offset(va)
        return None if at is None or at + 4 > len(self.data) else u32(self.data, at)

    def cstring(self, va: int, limit: int = 256) -> bytes | None:
        at = self.offset(va)
        if at is None:
            return None
        end = self.data.find(b"\0", at, at + limit)
        return None if end < 0 else self.data[at:end]

    def section_of(self, va: int):
        for section in self.sections:
            if section[1] <= va < section[1] + max(section[2], section[4]):
                return section
        return None

    def text(self) -> tuple[int, int]:
        section = next(s for s in self.sections if s[5] & 0x20000000)
        return section[1], section[1] + section[2]

    def _read_imports(self, va: int) -> None:
        while True:
            at = self.offset(va)
            lookup, _stamp, _chain, name_rva, iat = struct.unpack_from("<IIIII", self.data, at)
            if not name_rva:
                break
            dll = self.cstring(self.base + name_rva).decode("latin1").lower()
            thunks = lookup or iat
            index = 0
            while True:
                entry = self.dword(self.base + thunks + 4 * index)
                if not entry:
                    break
                if entry & 0x80000000:
                    name = f"#{entry & 0xffff}"
                else:
                    name = self.cstring(self.base + entry + 2).decode("latin1")
                self.imports[self.base + iat + 4 * index] = f"{dll}!{name}"
                index += 1
            va += 20


# --------------------------------------------------------------------------
# Functions

@dataclass
class Function:
    va: int
    end: int
    calls: list[int] = field(default_factory=list)        # direct call targets, in order
    tokens: list[tuple[str, object]] = field(default_factory=list)  # ('f', va) / ('i', name)
    imports: list[str] = field(default_factory=list)
    strings: list[bytes] = field(default_factory=list)
    data: list[int] = field(default_factory=list)          # other image refs, in order
    code_refs: list[int] = field(default_factory=list)     # function addresses taken
    ret: int | None = None                                 # largest `ret N`
    insns: int = 0
    frame: int = 0                                         # `sub esp, N` of the prologue
    saves: str = ""            # "c": the prologue spills ecx before writing it (thiscall)
    stack_args: int = 0        # highest [ebp+N] argument slot read, in dwords

    @property
    def size(self) -> int:
        return self.end - self.va


_HEX = re.compile(r"0x[0-9a-f]+")
_EBP_ARG = re.compile(r"\[ebp \+ (0x[0-9a-f]+|\d+)\]")


def _printable(raw: bytes | None) -> bool:
    if raw is None or len(raw) < 4:
        return False
    if not all(32 <= c < 127 or c in (9, 10, 13) or c >= 0xa0 for c in raw):
        return False
    return sum(c < 127 for c in raw) * 2 > len(raw)


class Image:
    """One image's functions with their calls, imports, strings and data refs."""

    def __init__(self, pe: Pe, starts: list[tuple[int, int]], thunks=None):
        import capstone
        self.pe = pe
        self.thunks: dict[int, int] = thunks or {}
        self.text_lo, self.text_hi = pe.text()
        md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        self.functions: dict[int, Function] = {}
        self.starts = sorted(va for va, _end in starts)
        for va, end in starts:
            self.functions[va] = self._scan(md, va, end)

    def resolve(self, va: int) -> int:
        return self.thunks.get(va, va)

    def function_at(self, va: int) -> Function | None:
        i = bisect.bisect_right(self.starts, va) - 1
        if i < 0:
            return None
        f = self.functions[self.starts[i]]
        return f if va < f.end else None

    def _scan(self, md, va: int, end: int) -> Function:
        pe = self.pe
        at = pe.offset(va)
        code = pe.data[at:at + (end - va)]
        f = Function(va, end)
        rows = list(md.disasm_lite(code, va))
        tables = [int(m, 16) for _a, _s, mn, ops in rows if mn == "jmp" and "*4 +" in ops
                  for m in _HEX.findall(ops)]
        stop = min([t for t in tables if va < t < end], default=end)
        prologue, held = True, False
        for address, size, mnemonic, ops in rows:
            if address >= stop:
                break
            f.insns += 1
            if mnemonic == "ret" and ops:
                f.ret = max(f.ret or 0, int(ops, 16))
            elif mnemonic == "ret" and f.ret is None:
                f.ret = 0
            if f.insns <= 4 and mnemonic == "sub" and ops.startswith("esp, "):
                f.frame = int(ops[5:], 16) if ops[5:].startswith("0x") else int(ops[5:])
            if prologue:
                # an /Od thiscall body spills ecx before anything writes it
                # (the /GZ fill brackets its ecx use with push/pop)
                if mnemonic == "push" and ops == "ecx":
                    held = True
                elif mnemonic == "pop" and ops == "ecx":
                    held = False
                elif mnemonic == "mov" and ops.startswith("dword ptr [ebp - ") and ops.endswith(", ecx"):
                    f.saves = "c"
                    prologue = False
                elif not held and (mnemonic in ("call", "rep stosd", "loop") or ops.startswith(("ecx", "cx", "cl", "ch"))):
                    prologue = False
                if f.insns > 24:
                    prologue = False
            for m in _EBP_ARG.findall(ops):
                n = int(m, 16) if m.startswith("0x") else int(m)
                if 8 <= n < 0x100:
                    f.stack_args = max(f.stack_args, (n - 8) // 4 + 1)
            if mnemonic == "call" and ops.startswith("0x"):
                target = self.resolve(int(ops, 16))
                f.calls.append(target)
                f.tokens.append(("f", target))
                continue
            if mnemonic == "jmp" and ops.startswith("0x"):
                target = int(ops, 16)
                if not va <= target < end and self.text_lo <= target < self.text_hi:
                    target = self.resolve(target)       # a tail call
                    f.calls.append(target)
                    f.tokens.append(("f", target))
                continue
            if mnemonic.startswith("j") or mnemonic.startswith("loop"):
                continue
            for text in _HEX.findall(ops):
                value = int(text, 16)
                if value < pe.base + 0x1000:
                    continue
                if value in pe.imports:
                    name = pe.imports[value]
                    f.imports.append(name)
                    f.tokens.append(("i", name))
                elif self.text_lo <= value < self.text_hi:
                    target = self.resolve(value)
                    f.code_refs.append(target)
                elif pe.section_of(value):
                    raw = pe.cstring(value)
                    if _printable(raw):
                        f.strings.append(raw)
                    else:
                        f.data.append(value)
        return f


def od_ilt(pe: Pe) -> dict[int, int]:
    """The incremental-link thunks: thunk VA -> function VA."""
    lo, _hi = pe.text()
    at = pe.offset(lo)
    data = pe.data
    thunks = {}
    i = 5   # 0x401000 is int3 padding; the table starts at 0x401005
    while data[at + i] == 0xE9:
        rel = struct.unpack_from("<i", data, at + i + 1)[0]
        thunks[lo + i] = lo + i + 5 + rel
        i += 5
    return thunks


def _called_starts(pe: Pe, found: set[int], thunks: dict[int, int]) -> set[int]:
    """Add the direct call targets of the functions found so far, until
    none is new: library code (assembler string routines, import stubs,
    bodies behind a `ret N` without padding) has no thunk and no frame
    prologue to find it by. A body is read up to its first jump table."""
    import capstone
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    lo, hi = pe.text()
    base = pe.offset(lo)
    text = pe.data[base:base + hi - lo]
    found = set(found)
    todo = sorted(found)
    while todo:
        ordered = sorted(found)
        new = set()
        for va in todo:
            i = bisect.bisect_right(ordered, va)
            end = ordered[i] if i < len(ordered) else hi
            stop = end
            for address, size, mnemonic, ops in md.disasm_lite(text[va - lo:end - lo], va):
                if address >= stop:
                    break
                if mnemonic == "jmp" and "*4 +" in ops:
                    for m in _HEX.findall(ops):
                        if va < int(m, 16) < stop:
                            stop = int(m, 16)
                elif mnemonic == "call" and size == 5 and ops.startswith("0x"):
                    target = int(ops, 16)
                    if lo <= target < hi and target not in found and target not in thunks:
                        new.add(target)
        found |= new
        todo = sorted(new)
    return found


def incremental_span(size: int) -> int:
    """VC6 RTM LINK 0x4610ec, code contribution including the next alignment."""
    extra = size // 4
    return (size + (0 if extra == 1 else extra) + 15) & ~15


def _incremental_boundaries(text: bytes, lo: int, starts: list[int]):
    """An uncalled archive member can lack both a jump and a frame.
    Recognize it after a /ZI epilogue only if the entire INT3 run is
    explained by the preceding contribution's reserve and alignment."""
    epilogue = rb"\x5f\x5e\x5b\x8b\xe5\x5d(?:\xc3|\xc2..)"
    for m in re.finditer(epilogue + rb"(\xcc+)(?=.)", text, re.S):
        end = lo + m.end()
        if end % 16:
            continue
        i = bisect.bisect_left(starts, end)
        if not i or (i < len(starts) and starts[i] == end):
            continue
        start = starts[i - 1]
        size = lo + m.start(1) - start
        if start % 16 == 0 and lo + m.start() >= start and start + incremental_span(size) == end:
            yield end


def _release_boundaries(text: bytes, lo: int, starts: list[int]):
    """Unreferenced release COMDATs in the incremental link.

    VC6 /O2 pads these sections to 16 with NOPs. Look between two known
    aligned entries, in a run that also ends in NOP padding. A single
    NOP is too weak to distinguish alignment from an instruction.
    Keep the padding in the comparison, just as it appears in the COFF.
    """
    for m in re.finditer(rb"(?:\xc3|\xc2.\x00)\x90{2,15}(?=[^\x90\xcc])", text, re.S):
        entry = lo + m.end()
        if entry % 16:
            continue
        i = bisect.bisect_left(starts, entry)
        if not i or i == len(starts) or starts[i] == entry:
            continue
        left, right = starts[i - 1], starts[i]
        if (left % 16 == right % 16 == 0 and left <= lo + m.start()
                and text[right - lo - 1] == 0x90):
            yield entry


def od_image(root: Path | None = None) -> Image:
    pe = Pe.parse(read_od_image(root))
    thunks = od_ilt(pe)
    return Image(pe, function_starts(pe, thunks), thunks)


def function_starts(pe: Pe, thunks: dict[int, int]) -> list[tuple[int, int]]:
    """(start, end less the incremental INT3 fill) of every function found in
    an incrementally linked image: jump targets, frame prologues behind INT3,
    direct call targets and archive members behind /ZI or release epilogues."""
    lo, hi = pe.text()
    # functions no relocation names have no thunk: find them after the
    # incremental-link int3 padding by their frame prologue
    at = pe.offset(lo)
    text = pe.data[at:at + hi - lo]
    found = set(thunks.values())
    for m in re.finditer(rb"\xcc\x55\x8b\xec", text):
        found.add(lo + m.start() + 1)
    # and the direct call targets (library code linked without thunks)
    for m in re.finditer(rb"\xe8", text):
        i = m.start()
        if i + 5 <= len(text):
            t = lo + i + 5 + struct.unpack_from("<i", text, i + 1)[0]
            if t in found or not lo <= t < hi:
                continue
            k = t - lo
            if k and text[k - 1] in (0xCC, 0xC3) and text[k] in (0x55, 0x8B, 0x53, 0x56, 0x57, 0x83, 0x6A, 0x68, 0x51):
                found.add(t)
    found = _called_starts(pe, found, thunks)
    found.update(_incremental_boundaries(text, lo, sorted(found)))
    found.update(_release_boundaries(text, lo, sorted(found)))
    targets = sorted(found)
    starts = []
    for i, va in enumerate(targets):
        end = targets[i + 1] if i + 1 < len(targets) else hi
        at = pe.offset(va)
        body = pe.data[at:at + end - va]
        cut = len(body)
        while cut and body[cut - 1] == 0xCC:   # incremental-link padding
            cut -= 1
        starts.append((va, va + cut))
    return starts


def retail_functions(root: Path) -> list[tuple[int, int]]:
    rows = []
    for line in (root / "config/retail/functions.tsv").read_text().splitlines():
        if line.startswith("#") or line.startswith("rva"):
            continue
        rva, size = line.split("\t")[:2]
        rows.append((0x400000 + int(rva, 16), 0x400000 + int(rva, 16) + int(size)))
    return rows


def retail_image(root: Path) -> Image:
    from homm3.core.paths import retail_exe
    pe = Pe.parse(Path(retail_exe()).read_bytes())
    return Image(pe, retail_functions(root))


def retail_names(root: Path) -> dict[int, tuple[str, str]]:
    """Complete's bound names: VA -> (name, unit), text and data."""
    names = {}
    path = root / "build/gen/bindings.tsv"
    if not path.is_file():
        return names
    for line in path.read_text().splitlines():
        if line.startswith("#") or line.startswith("rva"):
            continue
        cols = line.split("\t")
        if len(cols) > 5 and cols[4]:
            names[0x400000 + int(cols[0], 16)] = (cols[4], cols[5])
    return names


def signature(demangled: str) -> tuple[str, int, bool] | None:
    """(convention, parameter count, exotic) of a demangled function name;
    exotic when a parameter is not one dword (double, __int64, by-value
    class) or the list is variadic."""
    m = re.search(r"__(cdecl|stdcall|thiscall|fastcall) ", demangled)
    if not m:
        return None
    start = demangled.find("(", m.end())
    if start < 0:
        return None
    depth, params, cur = 0, [], ""
    for ch in demangled[start + 1:]:
        if ch in "(<":
            depth += 1
        elif ch in ")>":
            if depth == 0:
                break
            depth -= 1
        if ch == "," and depth == 0:
            params.append(cur.strip()); cur = ""
        else:
            cur += ch
    params.append(cur.strip())
    if params == ["void"] or params == [""]:
        params = []
    exotic = any("..." in q or "double" in q or "__int64" in q or "float" in q
                 or (re.match(r"(const )?(class|struct|union) ", q) and not q.rstrip().endswith(("*", "&", "const")))
                 for q in params)
    # a class returned by value travels through a hidden first argument
    ret_type = re.sub(r"^(public|protected|private): |^(static|virtual) ", "",
                      demangled[:m.start()]).strip()
    ret_type = re.sub(r"^(static|virtual) ", "", ret_type)
    hidden = bool(re.match(r"(const )?(class|struct|union) ", ret_type)) and \
        not ret_type.endswith(("*", "&", "* const"))
    return m.group(1), len(params) + hidden, exotic


def expected_shape(sig) -> tuple[str, int, int] | None:
    """(spilled registers, stack argument dwords, ret N) an /Od body of sig has."""
    conv, n, exotic = sig
    if exotic:
        return None
    if conv == "thiscall":
        return "c", n, 4 * n
    if conv == "fastcall":
        # Complete's project compiled with /Gr; the /Od project did not:
        # its __fastcall-by-default functions are __cdecl there
        return "", n, 0
    if conv == "stdcall":
        return "", n, 4 * n
    return "", n, 0


# --------------------------------------------------------------------------
# RTTI

def vtables(image: Image) -> dict[tuple[str, int], list[int]]:
    """(type descriptor name, object-locator offset) -> resolved slot targets."""
    pe = image.pe
    out = {}
    for name, start, vsize, raw, rawsize, flags in pe.sections:
        if flags & 0x20000000 or name in (".rsrc", ".reloc"):
            continue
        for at in range(raw, raw + rawsize - 8, 4):
            col = u32(pe.data, at)
            if not pe.section_of(col) or col & 3:
                continue
            first = u32(pe.data, at + 4)
            if not image.text_lo <= first < image.text_hi:
                continue
            sig, offset = pe.dword(col), pe.dword(col + 4)
            td = pe.dword(col + 12)
            if sig != 0 or td is None or not pe.section_of(td):
                continue
            tname = pe.cstring(td + 8)
            if not tname or not tname.startswith(b".?A"):
                continue
            slots = []
            k = at + 4
            while k < raw + rawsize:
                v = u32(pe.data, k)
                if not image.text_lo <= v < image.text_hi:
                    break
                slots.append(image.resolve(v))
                k += 4
                # the next vtable's locator ends this one
                nxt = u32(pe.data, k) if k + 4 <= raw + rawsize else 0
                if pe.section_of(nxt) and not image.text_lo <= nxt < image.text_hi:
                    break
            key = (tname.decode("latin1"), offset)
            out.setdefault(key, slots)
    return out


# --------------------------------------------------------------------------
# Pairing

HIGH, MEDIUM, LOW = "high", "medium", "low"


@dataclass
class Pairing:
    retail: Image
    od: Image
    pairs: dict[int, tuple[int, str, str]] = field(default_factory=dict)  # retail -> (od, method, conf)
    back: dict[int, int] = field(default_factory=dict)
    conflicts: dict[int, set] = field(default_factory=dict)
    shapes: dict[int, tuple[str, int, int]] = field(default_factory=dict)  # retail -> expected /Od shape
    data: dict[int, int] = field(default_factory=dict)     # retail data VA -> /Od data VA
    retail_vtables: dict[int, int] = field(default_factory=dict)
    od_vtables: dict[int, int] = field(default_factory=dict)
    names: dict[int, tuple[str, str]] = field(default_factory=dict)
    rejected: set = field(default_factory=set)
    ours: "OursPairing | None" = None
    od_data: dict[int, str] = field(default_factory=dict)
    od_masked: dict[int, bytes] = field(default_factory=dict)

    def add(self, c: int, o: int, method: str, conf: str) -> bool:
        if c in self.pairs or o in self.back:
            return False
        if c in self.conflicts or (c, o) in self.rejected or not self.compatible(c, o):
            return False
        self.pairs[c] = (o, method, conf)
        self.back[o] = c
        return True

    def compatible(self, c: int, o: int) -> bool:
        fc, fo = self.retail.functions.get(c), self.od.functions.get(o)
        if fc is None or fo is None:
            return False
        shape = self.shapes.get(c)
        if shape is not None:
            saves, args, ret = shape
            if fo.saves != saves or fo.stack_args > args:
                return False
            if fo.ret is not None and fo.ret != ret:
                return False
        elif fc.ret is not None and fo.ret is not None and fc.ret != fo.ret:
            # an unnamed __fastcall: its stack arguments follow two registers
            if not (fo.ret == 0 and fo.saves == "" and fo.stack_args <= fc.ret // 4 + 2):
                return False
        # an /O2 body is smaller than the /Od one it came from unless it
        # inlined callees: it cannot outgrow the /Od body and three levels
        # of its callees
        if fc.size > 64 and fc.size > 2 * self.closure(o, 3):
            return False
        if fo.size > 400 and fc.size * 8 < fo.size:
            return False
        return True

    def closure(self, o: int, depth: int) -> int:
        f = self.od.functions.get(o)
        if f is None:
            return 0
        total = f.size
        if depth:
            for x in set(f.calls):
                if x != o:
                    total += self.closure(x, depth - 1)
        return total


def _unique_index(image: Image, key) -> dict:
    seen = collections.defaultdict(set)
    for va, f in image.functions.items():
        for k in key(f):
            seen[k].add(va)
    return {k: next(iter(v)) for k, v in seen.items() if len(v) == 1}


def pair_rtti(p: Pairing) -> None:
    rv, ov = vtables(p.retail), vtables(p.od)
    votes = collections.defaultdict(collections.Counter)
    for key, slots in rv.items():
        other = ov.get(key)
        if not other or len(other) != len(slots):
            continue
        for c, o in zip(slots, other):
            votes[c][o] += 1
    used = collections.Counter()
    for c, counter in votes.items():
        if len(counter) == 1:
            used[next(iter(counter))] += 1
    for c, counter in votes.items():
        if len(counter) != 1:
            p.conflicts[c] = set(counter)   # ICF-folded in Complete
            continue
        o = next(iter(counter))
        if used[o] > 1:
            continue
        p.add(c, o, "rtti", HIGH)


def pair_strings(p: Pairing) -> None:
    rs = _unique_index(p.retail, lambda f: set(f.strings))
    os_ = _unique_index(p.od, lambda f: set(f.strings))
    votes = collections.defaultdict(collections.Counter)
    for s, c in rs.items():
        o = os_.get(s)
        if o is not None:
            votes[c][o] += 1
    for c, counter in votes.items():
        (o, n), = counter.most_common(1)
        if n * 2 > sum(counter.values()):
            p.add(c, o, "string", HIGH if n > 1 or len(counter) == 1 else MEDIUM)


def retail_vtables(root: Path) -> dict[int, int]:
    """Complete's vtables (config/retail/vtables.tsv): VA -> slot count."""
    out = {}
    for line in (root / "config/retail/vtables.tsv").read_text().splitlines():
        if line.startswith("#") or line.startswith("rva"):
            continue
        cols = line.split("\t")
        out[0x400000 + int(cols[0], 16)] = int(cols[1])
    return out


def od_vtables(image: Image) -> dict[int, int]:
    """/Od vtables: runs of thunk pointers in data, cut where code refers."""
    pe = image.pe
    referenced = set()
    for f in image.functions.values():
        referenced.update(f.data)
    out = {}
    for name, start, vsize, raw, rawsize, flags in pe.sections:
        if flags & 0x20000000 or name in (".rsrc", ".reloc", ".idata"):
            continue
        run = []
        for k in range(0, rawsize - 3, 4):
            va = start + k
            if u32(pe.data, raw + k) in image.thunks:
                if va in referenced and run:
                    out[run[0]] = len(run); run = []
                run.append(va)
            else:
                if run:
                    out[run[0]] = len(run)
                run = []
        if run:
            out[run[0]] = len(run)
    return {va: n for va, n in out.items() if va in referenced}


def pair_data(p: Pairing) -> None:
    """Pair data addresses through the in-order data refs of paired bodies."""
    votes = collections.defaultdict(collections.Counter)
    for c, (o, _m, _conf) in p.pairs.items():
        cd = list(dict.fromkeys(p.retail.functions[c].data))
        od = list(dict.fromkeys(p.od.functions[o].data))
        if cd and len(cd) == len(od):
            for x, y in zip(cd, od):
                votes[x][y] += 1
    taken = collections.Counter()
    best = {}
    for x, counter in votes.items():
        (y, n), = counter.most_common(1)
        if n * 3 >= 2 * sum(counter.values()):
            best[x] = y
            taken[y] += 1
    p.data = {x: y for x, y in best.items() if taken[y] == 1}


def pair_vtables(p: Pairing) -> int:
    """Slot i of a paired vtable pairs with slot i."""
    added = 0
    for cv, n in p.retail_vtables.items():
        ov = p.data.get(cv)
        if ov is None or p.od_vtables.get(ov) != n:
            continue
        for i in range(n):
            c = p.retail.pe.dword(cv + 4 * i)
            o = p.od.resolve(p.od.pe.dword(ov + 4 * i))
            if c in p.retail.functions and o in p.od.functions:
                if p.add(c, o, "vtable", HIGH):
                    added += 1
    return added


def pair_imports(p: Pairing) -> None:
    key = lambda f: [tuple(sorted(set(f.imports)))] if f.imports else []
    rs, os_ = _unique_index(p.retail, key), _unique_index(p.od, key)
    for k, c in rs.items():
        o = os_.get(k)
        if o is not None:
            p.add(c, o, "import", HIGH if len(k) > 1 else MEDIUM)


def _align(p: Pairing, ctoks, otoks):
    """Fixed points of two call lists: positions whose tokens are paired."""
    def same(a, b):
        if a[0] != b[0]:
            return False
        if a[0] == "i":
            return a[1] == b[1]
        return p.pairs.get(a[1], (None,))[0] == b[1]
    n, m = len(ctoks), len(otoks)
    if n * m > 250000:
        return []
    dp = [[0] * (m + 1) for _ in range(n + 1)]
    for i in range(n - 1, -1, -1):
        row, nxt = dp[i], dp[i + 1]
        for j in range(m - 1, -1, -1):
            if same(ctoks[i], otoks[j]):
                row[j] = nxt[j + 1] + 1
            else:
                row[j] = max(nxt[j], row[j + 1])
    out, i, j = [], 0, 0
    while i < n and j < m:
        if same(ctoks[i], otoks[j]):
            out.append((i, j)); i += 1; j += 1
        elif dp[i + 1][j] >= dp[i][j + 1]:
            i += 1
        else:
            j += 1
    return out


def _gap_votes(p: Pairing, ctoks, otoks, votes, weight=1):
    anchors = [(-1, -1)] + _align(p, ctoks, otoks) + [(len(ctoks), len(otoks))]
    for (i0, j0), (i1, j1) in zip(anchors, anchors[1:]):
        cs = [t[1] for t in ctoks[i0 + 1:i1] if t[0] == "f" and t[1] not in p.pairs]
        os_ = [t[1] for t in otoks[j0 + 1:j1] if t[0] == "f" and t[1] not in p.back]
        cs = list(dict.fromkeys(cs))
        os_ = list(dict.fromkeys(os_))
        if cs and len(cs) == len(os_):
            for c, o in zip(cs, os_):
                votes[c][o] += weight


def pair_callees(p: Pairing, rounds: int = 8) -> None:
    for _ in range(rounds):
        votes = collections.defaultdict(collections.Counter)
        for c, (o, _m, _conf) in list(p.pairs.items()):
            fc, fo = p.retail.functions[c], p.od.functions[o]
            _gap_votes(p, fc.tokens, fo.tokens, votes)
        added = 0
        for c, counter in votes.items():
            if c in p.pairs:
                continue
            (o, n), = counter.most_common(1)
            if len(counter) == 1 and p.add(c, o, "callee", HIGH if n > 2 else MEDIUM):
                added += 1
        if not added:
            break


def _callee_score(p: Pairing, c: int, o: int) -> int:
    fc, fo = p.retail.functions[c], p.od.functions[o]
    reach = set(fo.calls)
    for x in fo.calls:
        f = p.od.functions.get(x)
        if f is not None:
            reach.update(f.calls)
    mapped = {p.pairs[x][0] for x in fc.calls if x in p.pairs}
    cdata = {p.data[x] for x in fc.data if x in p.data}
    return len(mapped & reach) + len(set(fc.imports) & set(fo.imports)) \
        + len(set(fc.strings) & set(fo.strings)) + len(cdata & set(fo.data))


def _placed(name: str) -> bool:
    """Whether a Complete function keeps its object's place in the /Od link
    (template and library COMDATs land wherever they were first emitted)."""
    return bool(name) and "?$" not in name and "@std@@" not in name and not name.startswith(("_", "cxx_", "calls_"))


def chain(p: Pairing, confs=(HIGH,)) -> list[tuple[int, int]]:
    """The longest run of pairs whose addresses rise together in both images."""
    rows = sorted((c, o) for c, (o, _m, conf) in p.pairs.items()
                  if conf in confs and _placed(p.names.get(c, ("", ""))[0]))
    seq = [o for _c, o in rows]
    tails, tail_values, prev = [], [], [None] * len(seq)
    for i, o in enumerate(seq):
        k = bisect.bisect_left(tail_values, o)
        if k == len(tails):
            tails.append(i); tail_values.append(o)
        else:
            tails[k] = i; tail_values[k] = o
        prev[i] = tails[k - 1] if k else None
    out, i = [], tails[-1] if tails else None
    while i is not None:
        out.append(rows[i]); i = prev[i]
    return out[::-1]


def in_bracket(p: Pairing, links: list[tuple[int, int]], c: int, o: int) -> bool:
    if not _placed(p.names.get(c, ("", ""))[0]):
        return True
    cs = [x for x, _y in links]
    k = bisect.bisect_left(cs, c)
    lo = links[k - 1][1] if k else 0
    hi = links[k][1] if k < len(links) else 1 << 32
    if k < len(links) and links[k][0] == c:
        return links[k][1] == o
    return lo < o < hi


def prune(p: Pairing) -> int:
    """Drop medium pairs that leave their object's place in the /Od order."""
    links = chain(p)
    dropped = 0
    for c, (o, method, conf) in list(p.pairs.items()):
        if conf != HIGH and not in_bracket(p, links, c, o):
            del p.pairs[c]; del p.back[o]
            p.rejected.add((c, o))
            dropped += 1
    return dropped


def pair_order(p: Pairing, max_gap: int = 40) -> int:
    """Between two neighbours of the order chain, align the unpaired
    functions of both images in order (the /Od side has extra bodies: the
    helpers Complete inlined everywhere and the functions its link dropped)."""
    links = chain(p, (HIGH, MEDIUM))
    added = 0
    rstarts, ostarts = p.retail.starts, p.od.starts
    for (c0, o0), (c1, o1) in zip(links, links[1:]):
        ci = bisect.bisect_right(rstarts, c0); ce = bisect.bisect_left(rstarts, c1)
        oi = bisect.bisect_right(ostarts, o0); oe = bisect.bisect_left(ostarts, o1)
        cs = [v for v in rstarts[ci:ce] if v not in p.pairs and _placed(p.names.get(v, ("", ""))[0])]
        os_ = [v for v in ostarts[oi:oe] if v not in p.back]
        if not cs or not os_ or len(cs) > max_gap or len(os_) > 3 * max_gap:
            continue
        n, m = len(cs), len(os_)
        score = [[-1] * m for _ in range(n)]
        for i, c in enumerate(cs):
            for j, o in enumerate(os_):
                if (c, o) not in p.rejected and p.compatible(c, o):
                    fc, fo = p.retail.functions[c], p.od.functions[o]
                    r = fc.size / max(fo.size, 1)
                    score[i][j] = 1 + 2 * _callee_score(p, c, o) + (0.3 < r < 1.3)
        dp = [[0.0] * (m + 1) for _ in range(n + 1)]
        for i in range(n - 1, -1, -1):
            for j in range(m - 1, -1, -1):
                best = max(dp[i + 1][j], dp[i][j + 1])
                if score[i][j] >= 0:
                    best = max(best, dp[i + 1][j + 1] + score[i][j])
                dp[i][j] = best
        i = j = 0
        while i < n and j < m:
            if score[i][j] >= 0 and dp[i][j] == dp[i + 1][j + 1] + score[i][j]:
                strong = score[i][j] >= 3 or (n == m and all(
                    score[k][k] >= 0 for k in range(n)))
                if p.add(cs[i], os_[j], "order", MEDIUM if strong else LOW):
                    added += 1
                i += 1; j += 1
            elif dp[i][j] == dp[i + 1][j]:
                i += 1
            else:
                j += 1
    return added


def build_pairing(root: Path | None = None, *, cache: bool = True,
                  objects: Path | None = None) -> Pairing:
    """Pair Complete's functions with the /Od build's. With our units'
    /Od objects (`homm3 odbuild compile`, default build/od-build/obj) the
    pairing starts from our functions' bodies; the call-graph, string,
    import and vtable propagation then covers the rest."""
    root = Path(root or ROOT)
    objects = Path(objects or root / "build/od-build/obj")
    cpath = root / "build/od-build/images.pickle"
    images = None
    if cache and cpath.is_file():
        try:
            version, images = pickle.loads(cpath.read_bytes())
            if version != CACHE_VERSION:
                images = None
        except Exception:
            images = None
    if images is None:
        retail, od = retail_image(root), od_image(root)
        images = (retail, od)
        cpath.parent.mkdir(parents=True, exist_ok=True)
        cpath.write_bytes(pickle.dumps((CACHE_VERSION, images)))
    retail, od = images
    p = Pairing(retail, od)
    p.names = names = retail_names(root)
    from homm3.core.undname import demangle
    mangled = [n for va, (n, _u) in names.items() if va in retail.functions and n.startswith("?")]
    plain = demangle(mangled)
    for va, (n, _u) in names.items():
        if va in retail.functions and n in plain:
            sig = signature(plain[n])
            shape = expected_shape(sig) if sig else None
            if shape:
                p.shapes[va] = shape
    p.retail_vtables = retail_vtables(root)
    p.od_vtables = od_vtables(od)
    if objects.is_dir() and any(objects.glob("*.obj")):
        p.ours = _cached_ours(root, od, objects, cache)
        by_name = {n: va for va, (n, _u) in names.items() if va in retail.functions}
        for name, o in p.ours.od_of.items():
            c = by_name.get(name)
            r = p.ours.ratio[name]
            if c is None or c in p.pairs or o in p.back:
                continue
            p.pairs[c] = (o, "ours", HIGH if r >= 0.7 else MEDIUM if r >= 0.5 else LOW)
            p.back[o] = c
    pair_rtti(p)
    pair_strings(p)
    pair_imports(p)
    for _ in range(8):
        before = len(p.pairs)
        pair_callees(p)
        pair_data(p)
        pair_vtables(p)
        prune(p)
        pair_order(p)
        prune(p)
        if len(p.pairs) == before:
            break
    return p


# --------------------------------------------------------------------------
# Our source compiled at /Od

@dataclass
class ObjFunction:
    name: str
    size: int
    calls: list[str] = field(default_factory=list)   # callee symbols, in order
    refs: list[str] = field(default_factory=list)    # other symbols, in order
    masked: bytes = b""                               # code with relocated fields zeroed
    unit: str = ""
    fixups: dict[int, str] = field(default_factory=dict)   # field offset -> symbol
    order: tuple[int, int] = (0, 0)                   # (section, offset) in its object
    addends: dict[int, int] = field(default_factory=dict)  # field offset -> the field's own value
    static: bool = False                              # a file-local symbol: its name is the unit's


def object_functions(path: Path) -> dict[str, ObjFunction]:
    """Each function of a COFF object with its ordered call and reference
    symbols (REL32 relocations behind e8/e9 are calls)."""
    d = Path(path).read_bytes()
    _m, nsec, _t, symptr, nsym, optsz, _c = struct.unpack_from("<HHIIIHH", d, 0)
    strtab = symptr + nsym * 18
    sections = []
    for i in range(nsec):
        at = 20 + optsz + 40 * i
        size, raw, relocs = struct.unpack_from("<III", d, at + 16)
        nrel, = struct.unpack_from("<H", d, at + 32)
        flags = u32(d, at + 36)
        sections.append((size, raw, relocs, nrel, flags))
    names, funcs = {}, collections.defaultdict(list)
    i = 0
    while i < nsym:
        at = symptr + 18 * i
        raw = d[at:at + 8]
        if raw[:4] == b"\0\0\0\0":
            off = strtab + u32(raw, 4)
            name = d[off:d.find(b"\0", off)].decode("latin1")
        else:
            name = raw.rstrip(b"\0").decode("latin1")
        value, section, typ, storage, naux = struct.unpack_from("<IhHBB", d, at + 8)
        names[i] = name
        if section > 0 and sections[section - 1][4] & 0x20 and (typ >> 4) == 2 \
                and storage in (2, 3):
            funcs[section].append((value, name, storage == 3))
        i += 1 + naux
    out = {}
    for section, rows in funcs.items():
        size, raw, relocs, nrel, _flags = sections[section - 1]
        rows.sort()
        ends = [v for v, _n, _s in rows[1:]] + [size]
        sites = []
        for k in range(nrel):
            va, index, typ = struct.unpack_from("<IIH", d, relocs + 10 * k)
            sites.append((va, typ, names.get(index, "?")))
        sites.sort()
        for (start, name, static), end in zip(rows, ends):
            f = out[name] = ObjFunction(name, end - start)
            f.order = (section, start)
            f.static = static
            code = bytearray(d[raw + start:raw + end])
            for va, typ, target in sites:
                if not start <= va < end:
                    continue
                f.addends[va - start] = struct.unpack_from("<i", code, va - start)[0]
                code[va - start:va - start + 4] = bytes(4)
                f.fixups[va - start] = target
                if typ == 0x14 and va and d[raw + va - 1] in (0xE8, 0xE9):
                    f.calls.append(target)
                elif not target.startswith(("$", ".")):
                    f.refs.append(target)
            f.masked = bytes(code)
    return out


def object_locals(path: Path) -> dict[str, list[tuple[int, str]]]:
    """Each procedure's frame variables, [ebp+offset] -> name, from the
    CodeView symbols a /ZI object carries (S_GPROC32/S_LPROC32 opening a
    procedure, S_BPREL32 its frame variables)."""
    d = Path(path).read_bytes()
    _m, nsec, _t, _symptr, _nsym, optsz, _c = struct.unpack_from("<HHIIIHH", d, 0)
    out: dict[str, list[tuple[int, str]]] = {}
    for i in range(nsec):
        at = 20 + optsz + 40 * i
        if d[at:at + 8].rstrip(b"\0") != b".debug$S":
            continue
        size, raw = struct.unpack_from("<II", d, at + 16)
        sec = d[raw:raw + size]
        k = 4 if size >= 4 and u32(sec, 0) in (1, 2) else 0
        current = None
        while k + 4 <= len(sec):
            length, kind = struct.unpack_from("<HH", sec, k)
            body = sec[k + 4:k + 2 + length]
            if kind in (0x100A, 0x100B) and len(body) > 35:   # S_LPROC32 / S_GPROC32
                n = body[35]
                current = body[36:36 + n].decode("latin1")
                out.setdefault(current, [])
            elif kind == 0x1006 and current is not None and len(body) >= 9:   # S_BPREL32
                offset = struct.unpack_from("<i", body, 0)[0]
                n = body[8]
                out[current].append((offset, body[9:9 + n].decode("latin1")))
            if length < 2:
                break
            k += 2 + length
    return out


def base_relocations(pe: Pe) -> set[int]:
    """VAs of the image's HIGHLOW base relocations."""
    pe_at = u32(pe.data, 0x3c)
    rva, size = struct.unpack_from("<II", pe.data, pe_at + 24 + 96 + 5 * 8)
    out = set()
    va, end = pe.base + rva, pe.base + rva + size
    while va < end:
        page, block = pe.dword(va), pe.dword(va + 4)
        if not block:
            break
        at = pe.offset(va + 8)
        for k in range((block - 8) // 2):
            entry, = struct.unpack_from("<H", pe.data, at + 2 * k)
            if entry >> 12 == 3:
                out.add(pe.base + page + (entry & 0xfff))
        va += block
    return out


def relocated_branch(mnemonic: str, target: int, f: Function) -> bool:
    """VC6 emits a REL32 for a call to the function itself (SetMenus).
    A jump back to the entry point is still a local branch.
    """
    return not f.va <= target < f.end or (mnemonic == "call" and target == f.va)


def od_masked(image: Image, relocs: set[int], va: int) -> bytes:
    """An /Od body with relocated fields and call/jump displacements zeroed,
    comparable with an object's code masked at its relocations."""
    f = image.functions[va]
    at = image.pe.offset(va)
    code = bytearray(image.pe.data[at:at + f.size])
    for k in range(len(code)):
        if va + k in relocs:
            code[k:k + 4] = bytes(4)
    i = 0
    import capstone
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    for address, size, mnemonic, ops in md.disasm_lite(bytes(image.pe.data[at:at + f.size]), va):
        if mnemonic in ("call", "jmp") and size == 5 and image.pe.data[at + address - va] in (0xE8, 0xE9):
            target = address + 5 + struct.unpack_from("<i", image.pe.data, at + address - va + 1)[0]
            if relocated_branch(mnemonic, target, f):
                code[address - va + 1:address - va + 5] = bytes(4)
    return bytes(code)


#: /ZI's frame and register saves. The runtime option becomes its debug
#: form (DEBUG_RUNTIME): the /Od build links the debug multithreaded CRT
#: (LIBCMTD: `_CrtDbgReport`, `HeapValidate`, the TLS imports), and its bodies
#: keep the debug build's statements (debugTrace calls, the text-resource
#: checks, DDBlit's OutputDebugString), which our source spells under
#: `#ifdef _DEBUG`. /MTd defines `_DEBUG` and `_MT`; against `/MT /D_DEBUG`
#: it changes only the object's default library (LIBCMTD, which the link of
#: `homm3 odbuild link` needs) and its debug records. NDEBUG stays defined,
#: as in that project.
OD_FLAGS = ["/Od", "/ZI"]
DEBUG_RUNTIME = {"/MT": "/MTd", "/ML": "/MLd", "/MD": "/MDd"}
#: /Op goes too: the /Od build's int-to-float conversions stay on the x87
#: stack (`fild` then `fmul`), where /Op stores and reloads each one; without
#: it 26 more functions are exact (9,076 -> 9,102).
DROP_FLAGS = {"/O2", "/O1", "/Ox", "/Ob1", "/Ob2", "/Oy-", "/Og", "/Oi", "/Ot", "/Os", "/Gy", "/Op"}
#: The /Od project's default convention was __cdecl (Complete's is /Gr):
#: its free functions and static members take every argument on the stack.
#: zlib is the exception: the /Od bodies call it __fastcall (`@crc32@12` at
#: 0x635900, `@compress2@20` at 0x636280, `@uncompress@16` at 0x6363b0), so
#: its header declared that convention; `_fastcall` survives the define above.
CDECL_FLAGS = ["/D__fastcall=", "/DZEXPORT=_fastcall"]


#: The /Od project's spellings (config/od_compile_paths.tsv): it compiled
#: from `D:\Source_Code\Game\`, as its __FILE__ strings and its one type
#: descriptor with an anonymous namespace show. A unit without a row there
#: is presented in that directory under the file name of its Complete
#: spelling, at OD_FIXED_SECOND (a constant, not SoD's second: it keeps the
#: anonymous-namespace numbers and so the objects reproducible).
OD_TABLE = "config/od_compile_paths.tsv"
OD_SOURCE_DIRECTORY = "D:\\Source_Code\\Game"
OD_FIXED_SECOND = 963898200     # 2000-07-18T05:30:00Z, before the rebuild's proven seconds


def od_compile_paths(root: Path) -> dict[str, tuple[str, int | None]]:
    """The /Od project's source spellings and any recovered compile times."""
    from homm3.core import retail_source
    rows = retail_source.read_compile_rows(root / OD_TABLE)
    return {unit: (path, second) for unit, (path, second, _basis) in rows.items()}


def od_presentation(unit: str, complete: str, table: dict[str, tuple[str, int | None]]) -> list[str]:
    """Arguments for cc_wrap from the SoD table or Complete's file name."""
    name = complete.rsplit("\\", 1)[-1]
    spelling, second = table.get(unit, (f"{OD_SOURCE_DIRECTORY}\\{name}", None))
    return ["--retail-source", spelling, "--compiled", str(OD_FIXED_SECOND if second is None else second)]


# In /ZI builds a fresh /YX folds the source path to lower case while
# reusing the prefix preserves it. Both emit the terrain masks in hash
# order. Explicit /Yu reverses them. See docs/vc6/data-layout.md.
def od_pch_owners(root: Path) -> dict[str, str]:
    """{unit: the unit whose compile wrote the automatic header it reads},
    in project order as the game's Ninja graph has it (configure)."""
    from homm3 import manifest
    from homm3.build import configure
    from homm3.core import retail_source
    config = manifest.load(root / "config/units.toml")
    game = [row for row in config["unit"] if not row.get("library")]
    return configure.automatic_headers(config["flags"], game,
                                       retail_source.presentations(root, config["unit"]))


def compile_jobs(root: Path, units: list[str] | None = None) -> list[tuple[str, str, list[str], list[str]]]:
    """(unit, source, retail-source arguments, flags) for game units.
    Read configure's inputs directly. A previously generated Ninja graph
    can predate a path or flags change. compile_units also drops /Gr."""
    from homm3 import manifest
    from homm3.core import retail_source
    config = manifest.load(root / "config/units.toml")
    complete = retail_source.presentations(root, config["unit"])
    table = od_compile_paths(root)
    game = [row for row in config["unit"] if not row.get("library")]
    unknown = sorted(set(table) - {row["unit"] for row in game})
    if unknown:
        raise SystemExit(f"[odbuild] {OD_TABLE} names no game unit: {', '.join(unknown)}")
    jobs = []
    owners = {}
    for row in game:
        unit = row["unit"]
        source = complete[unit].source
        arguments = od_presentation(unit, source, table)
        owner = owners.setdefault(arguments[1].lower(), unit)
        if owner != unit:
            raise SystemExit(f"[odbuild] {owner} and {unit} share the path {arguments[1]}")
        if units and unit not in units:
            continue
        if retail_source.headers_beside(root, source):
            raise SystemExit(f"[odbuild] {unit}: a header beside its Complete source has no /Od spelling")
        flags = [DEBUG_RUNTIME.get(f, f) for f in config["flags"][row["flags"]] if f not in DROP_FLAGS]
        flags[2:2] = OD_FLAGS
        jobs.append((unit, row["source"], arguments, flags))
    return jobs


def object_symbols(path: Path) -> list[str]:
    """Every symbol name of a COFF object, in table order."""
    d = Path(path).read_bytes()
    _m, _nsec, _t, symptr, nsym, _optsz, _c = struct.unpack_from("<HHIIIHH", d, 0)
    strtab = symptr + nsym * 18
    out, i = [], 0
    while i < nsym:
        at = symptr + 18 * i
        raw = d[at:at + 8]
        if raw[:4] == b"\0\0\0\0":
            off = strtab + u32(raw, 4)
            out.append(d[off:d.find(b"\0", off)].decode("latin1"))
        else:
            out.append(raw.rstrip(b"\0").decode("latin1"))
        i += 1 + d[at + 17]
    return out


def convention_key(name: str) -> str:
    """A symbol's name with its calling convention taken out: the same for
    a function compiled __cdecl and /Gr (`?f@@YAXH@Z` and `?f@@YIXH@Z`,
    `_f` and `@f@4`)."""
    if name.startswith("?"):
        return name.replace("I", "A")
    if name.startswith("@") and "@" in name[1:]:
        return name[1:].rsplit("@", 1)[0]
    return name[1:] if name.startswith("_") else name


def convention_names(cdecl: list[str], gr: list[str]) -> dict[str, str]:
    """Each __cdecl-compiled symbol's name in the same unit compiled /Gr
    (our build's and Complete's spelling), where exactly one answers."""
    by_key = collections.defaultdict(set)
    for name in gr:
        by_key[convention_key(name)].add(name)
    out = {}
    for name in cdecl:
        hits = by_key.get(convention_key(name), ())
        if len(hits) == 1:
            (hit,) = hits
            if hit != name:
                out[name] = hit
    return out


def rtm_compiler(root: Path) -> Path | None:
    """The msvc6-rtm toolchain (config/project.toml): the SP3 tree with the
    RTM C1/C2 passes. The /Od build's objects are VC6 RTM output: its Rich
    header counts 172 C++ objects under Utc12_CPP 8168 and none under 8447,
    and the RTM C2 emits the same /Od code as SP3's (textntry: equal
    sections but the debug records), so the RTM passes give the linked
    objects the original's @comp.id."""
    from homm3.core.cc_wrap import find_compiler_dir
    return find_compiler_dir("msvc6-rtm", root)


def ensure_od_drive(root: Path) -> None:
    """Give the worktree's Wine prefix the drive of OD_SOURCE_DIRECTORY
    (`D:` as `drive_d`), where cc_wrap stages the /Od project's spellings."""
    from homm3.core.cc_wrap import anchor_wine_prefix
    letter = OD_SOURCE_DIRECTORY[0].lower()
    prefix = Path(anchor_wine_prefix(root=root, require=True))
    link = prefix / "dosdevices" / f"{letter}:"
    drive = prefix / f"drive_{letter}"
    drive.mkdir(exist_ok=True)
    try:
        link.symlink_to(f"../drive_{letter}")
    except FileExistsError:
        if link.resolve() != drive.resolve():
            raise SystemExit(f"[odbuild] {link} already maps outside {drive}")


def _stage_archives(root: Path, out: Path, units: list[str] | None) -> None:
    """Use exactly the objects odbuild link archives. The game comparison
    includes project sources by default. Vendor
    members can also be requested by name. Neither needs a /Gr side build.
    """
    from homm3 import manifest
    targets = []
    for row in manifest.units(root / "config/units.toml"):
        if not row.get("library"):
            continue
        selected = row["unit"] in units if units else row["source"].startswith("src/")
        if selected:
            targets.append(Path("build/objdiff/base") / (row["unit"] + ".obj"))
    if not targets:
        return
    from homm3.build import configure
    configure.ensure_game_graph(root)
    subprocess.run(["ninja", *targets], cwd=root, check=True)
    for target in targets:
        shutil.copyfile(root / target, out / target.name)
        (out / target.with_suffix(".names").name).unlink(missing_ok=True)


def compile_units(root: Path, out: Path, units: list[str] | None = None, jobs: int = 8,
                  *, before_luck_translation: bool = False) -> list[str]:
    """Stage archive members and compile game units /Od /ZI and __cdecl
    into out/<unit>.obj. Return the units that failed. Each game unit is
    also compiled /Gr, only for its symbols' names (out/<unit>.names): the
    pairing speaks of our functions by the names our build gives them.
    The English localization pass needs only the __cdecl objects."""
    import concurrent.futures
    out.mkdir(parents=True, exist_ok=True)
    _stage_archives(root, out, units)
    game = compile_jobs(root, units)
    if not game:
        return []
    ensure_od_drive(root)
    side = out.parent / "gr"
    if not before_luck_translation:
        side.mkdir(parents=True, exist_ok=True)
    env = {**os.environ, "PYTHONPATH": str(root / "scripts"), "PYTHONDONTWRITEBYTECODE": "1"}
    rtm = rtm_compiler(root)
    if rtm is not None:
        env["MSVC_DIR"] = str(rtm)
    else:
        print("[odbuild] the msvc6-rtm compiler was not found (HOMM3_MSVC6_RTM_DIR): "
              "compiling with the default VC6 SP3 passes, whose /Od code is the same "
              "but whose objects carry @comp.id 8447 instead of the original's 8168")

    # VC6 permits only one writer at a time to a PDB (C1033). The
    # __cdecl and /Gr compiles use independent PCH and PDB pairs.
    from contextlib import nullcontext
    from threading import Lock
    writers = {out: Lock(), side: Lock()}

    owners = od_pch_owners(root)
    creators = set(owners.values())

    def cl(folder, unit, source, retail, flags):
        obj = folder / f"{unit}.obj"
        shared = unit in owners
        prefix = ["--auto-pch", owners[unit]] if shared else []
        pdb = "Heroes3" if shared else unit
        with writers[folder] if shared else nullcontext():
            r = subprocess.run([sys.executable, "-m", "homm3.core.cc_wrap", "--out", str(obj),
                                "--src", source, *retail, *prefix, "--", *flags, f"/Fd{folder / pdb}.pdb"],
                               cwd=root, env=env, capture_output=True, text=True)
        return r.returncode == 0 and obj.is_file()

    def run(job):
        unit, source, retail, flags = job
        cdecl = [f for f in flags if f != "/Gr"] + CDECL_FLAGS
        if before_luck_translation:
            # The first link only consumes the VC6 game objects, no /Gr names.
            if unit == "armygrp":
                cdecl.append("/DHOMM3_BEFORE_LUCK_TRANSLATION")
            return unit, cl(out, unit, source, retail, cdecl)
        ok = cl(out, unit, source, retail, cdecl)
        if ok and cl(side, unit, source, retail, flags):
            (out / f"{unit}.names").write_text("\n".join(object_symbols(side / f"{unit}.obj")) + "\n")
        for path in side.glob(f"{unit}.*"):
            if not (unit in creators and path.suffix == ".pch"):
                path.unlink()
        return unit, ok

    # Each automatic header's writer compiles before the files that read it.
    needed = sorted({owners[job[0]] for job in game if job[0] in owners})
    for producer in compile_jobs(root, needed):
        if not run(producer)[1]:
            return [producer[0]]
    game = [job for job in game if job[0] not in needed]
    failed = []
    with concurrent.futures.ThreadPoolExecutor(jobs) as pool:
        for unit, ok in pool.map(run, game):
            if not ok:
                failed.append(unit)
    return failed


def our_objects(folder: Path) -> dict[str, ObjFunction]:
    """Our functions by pairing key (od_ours.keyed), the first unit's copy."""
    from homm3.analysis import od_ours
    out = {}
    for unit in od_ours.load_units(Path(folder)):
        for f in unit.functions:
            out.setdefault(f.name, f)
    return out


def _tokens(code: bytes, va: int = 0) -> list[str]:
    import capstone
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    return [f"{mn} {ops}" for _a, _s, mn, ops in md.disasm_lite(code, va)]


def similarity(a: list[str], b: list[str]) -> float:
    import difflib
    if not a or not b:
        return 0.0
    m = difflib.SequenceMatcher(None, a, b, autojunk=False)
    if m.real_quick_ratio() < 0.3:
        return m.real_quick_ratio()
    return m.ratio()


@dataclass
class OursPairing:
    """Our objects' functions (compiled /Od /ZI, as the /Od build was) on
    the /Od build's; od_ours.pair builds it."""
    od_name: dict[int, str]                    # /Od VA -> our symbol
    od_of: dict[str, int]                      # our symbol -> /Od VA
    ratio: dict[str, float]                    # 1.0 identical masked bytes; 0.0 no body of ours
    unit: dict[str, str]
    unmatched: dict[str, list[int]]            # unit -> /Od functions inside it no symbol took
    method: dict[str, str] = field(default_factory=dict)
    data: dict[int, str] = field(default_factory=dict)          # /Od data VA -> our symbol
    mismatches: list = field(default_factory=list)   # (caller, offset, our callee, /Od VA, kind, note)
    link_order: list = field(default_factory=list)
    twins: dict = field(default_factory=dict)        # our symbol -> (ours, /Od functions) sharing its bytes
    votes: dict = field(default_factory=dict)        # our symbol -> (sites naming its body, sites in all)


def pair_ours(od: Image, folder: Path) -> OursPairing:
    from homm3.analysis import od_ours
    r = od_ours.pair(od, folder)
    ratio = {name: (0.0 if value is None else value) for name, value in r.ratio.items()}
    return OursPairing(r.od_name, r.od_of, ratio, r.unit, r.unmatched, r.method, r.data,
                       r.mismatches, r.link_order, r.twins, r.votes)


def od_symbol(p: Pairing, va: int) -> str:
    """An /Od function's name: our symbol, else Complete's, else its address."""
    if p.ours and va in p.ours.od_name:
        return p.ours.od_name[va]
    if va in p.back and p.back[va] in p.names:
        return p.names[p.back[va]][0]
    return f"od:0x{va:08x}"


def _lcs(a: list, b: list) -> list[tuple[int, int]]:
    n, m = len(a), len(b)
    if n * m > 400000:
        return []
    dp = [[0] * (m + 1) for _ in range(n + 1)]
    for i in range(n - 1, -1, -1):
        for j in range(m - 1, -1, -1):
            dp[i][j] = dp[i + 1][j + 1] + 1 if a[i] == b[j] else max(dp[i + 1][j], dp[i][j + 1])
    out, i, j = [], 0, 0
    while i < n and j < m:
        if a[i] == b[j]:
            out.append((i, j)); i += 1; j += 1
        elif dp[i + 1][j] >= dp[i][j + 1]:
            i += 1
        else:
            j += 1
    return out


def _twin_names(p: Pairing, objects: dict[str, ObjFunction], calls: list[int],
                ours: list[str]) -> list[str]:
    """An /Od call list by name. An /Od callee no symbol took reads as a
    callee of ours with the same bytes, when our list has one: one of
    several equal template instances, told from the rest by nothing."""
    if not p.od_masked:
        relocs = base_relocations(p.od.pe)
        p.od_masked = {va: od_masked(p.od, relocs, va) for va in p.od.functions}
    twins = collections.defaultdict(list)
    for name in dict.fromkeys(ours):
        f = objects.get(name)
        if f is not None and name not in p.ours.od_of:
            twins[f.masked].append(name)
    out = []
    for x in calls:
        if x not in p.ours.od_name and x in p.od_masked and len(twins.get(p.od_masked[x], ())) == 1:
            out.append(twins[p.od_masked[x]][0])
        else:
            out.append(od_symbol(p, x))
    return out


def site_differences(p: Pairing) -> list[dict]:
    """Call sites of bodies equal on both sides whose callees paired apart,
    with what each difference rests on (od_ours: distinct bodies, or equal
    bodies told apart only by the other sites' votes)."""
    rows = []
    for caller, offset, symbol, target, kind, note in p.ours.mismatches:
        rows.append({"caller": caller, "unit": p.ours.unit.get(caller, ""), "offset": f"0x{offset:x}",
                     "ours": symbol, "od": od_symbol(p, target), "od_va": f"0x{target:08x}",
                     "kind": kind, "note": note})
    return rows


def compare_ours(p: Pairing, objects: dict[str, ObjFunction]) -> list[dict]:
    """Per function of ours paired with an /Od body: the calls the /Od build
    makes that ours does not (missing) and ours makes that it does not
    (extra), by name."""
    rows = []
    complete = {n: va for va, (n, _u) in p.names.items() if va in p.retail.functions}
    for name, o in sorted(p.ours.od_of.items(), key=lambda kv: kv[1]):
        f = objects.get(name)
        if f is None or p.ours.ratio[name] == 0.0 or o not in p.od.functions:
            continue
        theirs = _twin_names(p, objects, p.od.functions[o].calls, f.calls)
        ours = f.calls
        pairs = _lcs(theirs, ours)
        mi = {i for i, _j in pairs}; mj = {j for _i, j in pairs}
        rows.append({"od": o, "name": name, "unit": p.ours.unit.get(name, ""),
                     "ratio": p.ours.ratio[name], "retail": complete.get(name),
                     "missing": [theirs[i] for i in range(len(theirs)) if i not in mi],
                     "extra": [ours[j] for j in range(len(ours)) if j not in mj]})
    return rows


def _cached_ours(root: Path, od: Image, objects: Path, cache: bool) -> OursPairing:
    stamp = sorted((p.name, p.stat().st_mtime_ns, p.stat().st_size)
                   for p in objects.glob("*") if p.suffix in (".obj", ".names"))
    path = root / "build/od-build/ours.pickle"
    if cache and path.is_file():
        try:
            version, key, ours = pickle.loads(path.read_bytes())
            if version == OURS_VERSION and key == stamp:
                return ours
        except Exception:
            pass
    ours = pair_ours(od, objects)
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(pickle.dumps((OURS_VERSION, stamp, ours)))
    return ours


def listing(code: bytes, fields: dict[int, str]) -> list[str]:
    """Instructions of a masked body at base 0, a relocated field or call
    displacement shown as its symbol."""
    import capstone
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    out = []
    for address, size, mnemonic, ops in md.disasm_lite(code, 0):
        names = [fields[k] for k in range(address, address + size) if k in fields]
        if names and mnemonic in ("call", "jmp") and size == 5:
            ops = names[0]
        elif names:
            ops = f"{ops}  <{','.join(names)}>"
        out.append(f"{mnemonic} {ops}")
    return out


def od_fields(p: Pairing, relocs: set[int], va: int) -> dict[int, str]:
    f = p.od.functions[va]
    at = p.od.pe.offset(va)
    data = p.od.pe.data
    fields = {}
    for k in range(f.size):
        if va + k in relocs:
            target = u32(data, at + k)
            if target in p.od.thunks or p.od.text_lo <= target < p.od.text_hi:
                fields[k] = od_symbol(p, p.od.resolve(target))
            elif target in p.od_data:
                fields[k] = p.od_data[target]
            else:
                raw = p.od.pe.cstring(target)
                # a format as short as "%d" is a literal too
                short = raw is not None and 1 <= len(raw) < 4 and all(32 <= c < 127 for c in raw) \
                    and (p.od.pe.section_of(target) or ("",))[0] == ".rdata"
                fields[k] = "string" if short or _printable(raw) else f"data:0x{target:x}"
    import capstone
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    for address, size, mnemonic, ops in md.disasm_lite(data[at:at + f.size], va):
        if mnemonic in ("call", "jmp") and size == 5 and data[at + address - va] in (0xE8, 0xE9):
            target = address + 5 + struct.unpack_from("<i", data, at + address - va + 1)[0]
            if relocated_branch(mnemonic, target, f):
                fields[address - va + 1] = od_symbol(p, p.od.resolve(target))
    return fields


def body_diff(p: Pairing, objects: dict[str, ObjFunction], name: str, o: int | None = None,
              slots: bool = True, registers: bool = False) -> list[str]:
    import difflib
    f = objects[name]
    o = o if o is not None else p.ours.od_of[name]
    relocs = base_relocations(p.od.pe)
    if not p.od_data:
        p.od_data = dict(p.ours.data)
    def ours_field(k, v):
        if v.startswith("??_C@"):
            return "string"
        plus = f.addends.get(k, 0)
        return f"{v}+0x{plus:x}" if plus > 0 and k and f.masked[k - 1] not in (0xE8, 0xE9) else v
    ours = listing(f.masked, {k: ours_field(k, v) for k, v in f.fixups.items()})
    theirs = listing(od_masked(p.od, relocs, o), od_fields(p, relocs, o))
    # branch targets move with every inserted byte; compare the opcodes
    norm = lambda line: re.sub(r"^(j\w+|loop\w*) (0x[0-9a-f]+|\d+)$", r"\1", line)
    ours = [norm(x) for x in ours]
    theirs = [norm(x) for x in theirs]
    if slots:
        theirs, their_slots = _number_slots(theirs)
        ours, our_slots = _number_slots(ours)
        head = [f"frame slots in first-use order (od -> ours): " + " ".join(
            f"{a}->{b}" for a, b in zip(their_slots, our_slots))]
        names = _our_frame_names(f, name)
        if names:
            # /Od places locals in declaration order, from the frame pointer down
            mapped = dict(zip(their_slots, our_slots))
            order = sorted(their_slots, key=lambda k: -int(k, 16))
            head.append("/Od declaration order: " + " ".join(
                f"{names.get(int(mapped[k], 16), '?')}@{k}" for k in order if k in mapped)
                + "   ours: " + " ".join(f"{n}@-0x{-o:x}" for o, n in sorted(
                    names.items(), key=lambda kv: -kv[0]) if o < 0))
    else:
        head = []
    if registers:
        return head + list(difflib.unified_diff(theirs, ours, f"od:0x{o:08x}", f"ours:{name}", n=3, lineterm=""))
    return head + _loose_diff(theirs, ours, f"od:0x{o:08x}", f"ours:{name}")


_SCRATCH = re.compile(r"\b(e?[acd]x|[acd]l)\b")
_LSLOT = re.compile(r"\[L(\d+)\]")
_NOTE = re.compile(r"  <([^>]*)>$")


def _mask_registers(line: str) -> str:
    return _SCRATCH.sub(lambda m: "Rb" if m.group(1)[-1] == "l" else "R", line)


def _loose_diff(theirs: list[str], ours: list[str], a_name: str, b_name: str, context: int = 3) -> list[str]:
    """A unified diff that reads past what one changed statement renames
    in every line after it:

    - the scratch registers: /Od takes eax, ecx, edx in turn through an
      expression, so one more or one fewer operand renames the rest;
    - the frame slots: they are numbered by first use on each side, so one
      more local renumbers every later one. The two bodies are first
      aligned with every slot read as one, the aligned lines say which
      slot of ours is which of the /Od build's, and ours are renamed to
      theirs (a slot of ours with no partner keeps its name, primed).

    Lines equal but for those names are context (the /Od spelling shown)."""
    import difflib
    # a datum or handler only one side names is no difference
    named = {m for line in theirs for m in _NOTE.findall(line) if not m.startswith(("data:", "od:"))}
    note = lambda line: _NOTE.sub(lambda m: m.group(0) if m.group(1) in named else "", line)
    theirs_shown = theirs
    theirs, ours = [note(x) for x in theirs], [note(x) for x in ours]
    blank = lambda line: _LSLOT.sub("[L]", _mask_registers(line))
    first = difflib.SequenceMatcher(None, [blank(x) for x in theirs], [blank(x) for x in ours],
                                    autojunk=False)
    votes = collections.defaultdict(collections.Counter)
    for i, j, n in first.get_matching_blocks():
        for k in range(n):
            for x, y in zip(_LSLOT.findall(theirs[i + k]), _LSLOT.findall(ours[j + k])):
                votes[y][x] += 1
    rename, taken = {}, set()
    for y in sorted(votes, key=lambda y: -votes[y].most_common(1)[0][1]):
        for x, _n in votes[y].most_common():
            if x not in taken:
                rename[y] = x; taken.add(x)
                break
    ours = [_LSLOT.sub(lambda m: f"[L{rename[m.group(1)]}]" if m.group(1) in rename
                       else f"[L{m.group(1)}']", line) for line in ours]
    ka, kb = [_mask_registers(x) for x in theirs], [_mask_registers(x) for x in ours]
    matcher = difflib.SequenceMatcher(None, ka, kb, autojunk=False)
    out = [f"--- {a_name}", f"+++ {b_name}"]
    for group in matcher.get_grouped_opcodes(context):
        i0, i1, j0, j1 = group[0][1], group[-1][2], group[0][3], group[-1][4]
        out.append(f"@@ -{i0 + 1},{i1 - i0} +{j0 + 1},{j1 - j0} @@")
        for tag, a0, a1, b0, b1 in group:
            if tag == "equal":
                out += [" " + x for x in theirs_shown[a0:a1]]
                continue
            out += ["-" + x for x in theirs_shown[a0:a1]]
            out += ["+" + x for x in ours[b0:b1]]
    return out


def _our_frame_names(f: "ObjFunction", name: str) -> dict[int, str]:
    """[ebp+offset] -> variable name of our function, from its object's
    CodeView (the unit's /ZI object)."""
    from homm3.core.undname import demangle, qualified
    if not f.unit:
        return {}
    plain = demangle([name]).get(name)
    proc = qualified(plain) if plain else name
    table = object_locals(ROOT / "build/od-build/obj" / f"{f.unit}.obj").get(proc or "", [])
    return {offset: var for offset, var in table}


def frame_rule_census(p: Pairing, objects: dict[str, ObjFunction], folder: Path) -> dict[str, int]:
    """Which rule the /Od build's frames follow, counted over the functions
    whose bytes (frame offsets included) equal ours compiled /Od /ZI.

    `/ZI` (edit and continue) lays locals out in declaration order; plain
    `/Od` by the name-hash buckets. A function tells the two apart when its
    first scope's locals, read from our object's CodeView in declaration
    order, would stand in another order under the bucket rule."""
    from homm3.analysis import od_slots
    out = collections.Counter()
    tables = {}
    for name, f in objects.items():
        if p.ours.ratio.get(name) != 1.0 or not f.unit:
            continue
        if f.unit not in tables:
            tables[f.unit] = object_locals(Path(folder) / f"{f.unit}.obj")
        rows = [(o, n) for o, n in _our_frame_rows(tables[f.unit], name) if o < 0 and n != "this"]
        # the first scope: the run of locals whose offsets fall as declared
        scope = []
        for o, n in rows:
            if scope and o >= scope[-1][0]:
                break
            scope.append((o, n))
        names = [n for _o, n in scope]
        if len(names) < 2 or len(set(names)) != len(names):
            continue
        out["functions"] += 1
        rule = od_slots.rule_of(names, names)      # the frame is ours: declaration order
        out["declaration order, not bucket order" if rule == "zi" else "both rules agree"] += 1
    return dict(out)


def _our_frame_rows(table: dict, name: str) -> list[tuple[int, str]]:
    from homm3.core.undname import demangle, qualified
    plain = demangle([name]).get(name)
    return table.get((qualified(plain) if plain else name) or "", [])


_SLOT = re.compile(r"ebp - (0x[0-9a-f]+|\d+)\]")


def _number_slots(lines: list[str]) -> tuple[list[str], list[str]]:
    """Name each [ebp - N] frame slot by its first use (L0, L1, ...): /Od
    keeps one slot per local, so equal code with locals declared in another
    order differs only in these numbers."""
    order: dict[str, str] = {}
    def sub(m):
        key = m.group(1)
        if key not in order:
            order[key] = f"L{len(order)}"
        return f"{order[key]}]"
    out = [_SLOT.sub(sub, line) for line in lines]
    return out, [f"-{k}" for k in order]


# --------------------------------------------------------------------------
# Reports

def helper_leads(p: Pairing, c: int):
    """The /Od callees of c's pair with no counterpart call in Complete's c."""
    o = p.pairs[c][0]
    fc, fo = p.retail.functions[c], p.od.functions[o]
    matched = {j for _i, j in _align(p, fc.tokens, fo.tokens)}
    out = []
    for j, tok in enumerate(fo.tokens):
        if tok[0] != "f" or j in matched:
            continue
        out.append(tok[1])
    return out


def name_of(names, va):
    entry = names.get(va)
    return entry[0] if entry else f"0x{va:08x}"


def pairing_rows(p: Pairing, names):
    for c in sorted(p.pairs):
        o, method, conf = p.pairs[c]
        entry = names.get(c, ("", ""))
        yield {"retail": f"0x{c:08x}", "od": f"0x{o:08x}", "method": method,
               "confidence": conf, "name": entry[0], "unit": entry[1],
               "retail_size": p.retail.functions[c].size, "od_size": p.od.functions[o].size}


def disasm(image: Image, va: int, names_for=None) -> list[str]:
    import capstone
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    f = image.functions[va]
    at = image.pe.offset(va)
    lines = []
    for address, size, mnemonic, ops in md.disasm_lite(image.pe.data[at:at + f.size], va):
        note = ""
        for text in _HEX.findall(ops):
            value = int(text, 16)
            if value in image.pe.imports:
                note = image.pe.imports[value]
            elif image.text_lo <= value < image.text_hi:
                note = names_for(image.resolve(value)) if names_for else ""
            elif image.pe.section_of(value):
                raw = image.pe.cstring(value)
                note = repr(raw.decode("latin1"))[:60] if _printable(raw) else (
                    names_for(value) if names_for else "")
        lines.append(f"  {address:08x}  {mnemonic:6} {ops}" + (f"    ; {note}" if note else ""))
    return lines


def _write_tsv(path: Path, rows, columns):
    path.parent.mkdir(parents=True, exist_ok=True)
    with path.open("w") as fh:
        fh.write("\t".join(columns) + "\n")
        for row in rows:
            fh.write("\t".join(str(row[c]) for c in columns) + "\n")


def _resolve_selector(p: Pairing, names, text: str) -> int:
    try:
        return int(text, 16)
    except ValueError:
        hits = [va for va, (name, _u) in names.items() if text in name and va in p.retail.functions]
        if len(hits) != 1:
            raise SystemExit(f"[odbuild] {text!r}: {len(hits)} matches")
        return hits[0]


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(prog="homm3 odbuild", description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = parser.add_subparsers(dest="command", required=True)
    a = sub.add_parser("compile", help="compile our game units /Od /ZI into build/od-build/obj")
    a.add_argument("units", nargs="*")
    a.add_argument("--jobs", type=int, default=8)
    a = sub.add_parser("pair")
    a.add_argument("--out", type=Path, default=OUT)
    a = sub.add_parser("helpers")
    a.add_argument("--out", type=Path, default=OUT)
    a.add_argument("--unit", action="append")
    a.add_argument("--va", action="append")
    a = sub.add_parser("show")
    a.add_argument("selector")
    a = sub.add_parser("disasm")
    a.add_argument("selector")
    a.add_argument("--retail", action="store_true", help="Complete's body instead")
    sub.add_parser("unreferenced")
    a = sub.add_parser("compare", help="our source compiled at /Od against the /Od build")
    a.add_argument("--objects", type=Path, help="folder of our units' /Od objects")
    a.add_argument("--out", type=Path, default=OUT)
    a = sub.add_parser("diff", help="the /Od body against ours compiled /Od")
    a.add_argument("name")
    a.add_argument("--od", help="the /Od function to diff against (default: its pair)")
    a.add_argument("--registers", action="store_true",
                   help="also show lines that differ only in the scratch register taken")
    a = sub.add_parser("lacking", help="/Od functions our source has no body for")
    a.add_argument("--out", type=Path, default=OUT)
    sub.add_parser("frames", help="which frame-layout rule the /Od build follows")
    a = sub.add_parser("sites", help="equal bodies whose call sites name different callees")
    a.add_argument("--out", type=Path, default=OUT)
    a.add_argument("--top", type=int, default=15)
    a = sub.add_parser("ours", help="our functions and their /Od bodies")
    a.add_argument("--out", type=Path, default=OUT)
    a.add_argument("--unit", action="append")
    a.add_argument("--unpaired", action="store_true")
    args = parser.parse_args(argv)

    if args.command == "compile":
        failed = compile_units(ROOT, ROOT / "build/od-build/obj", args.units or None, args.jobs)
        print(f"[odbuild] compiled; {len(failed)} units failed: {' '.join(failed) or '-'}")
        return int(bool(failed))

    p = build_pairing()
    names = retail_names(ROOT)
    od_name = lambda o: (f"{name_of(names, p.back[o])}" if o in p.back else f"od:0x{o:08x}")

    if args.command == "pair":
        rows = list(pairing_rows(p, names))
        _write_tsv(args.out / "pairs.tsv", rows,
                   ["retail", "od", "method", "confidence", "retail_size", "od_size", "unit", "name"])
        named = sum(1 for va in p.retail.functions if va in names)
        named_paired = sum(1 for va in p.pairs if va in names)
        by = collections.Counter((r["method"], r["confidence"]) for r in rows)
        print(f"[odbuild] {len(p.pairs)} of {len(p.retail.functions)} Complete functions paired "
              f"({named_paired} of {named} named), /Od functions {len(p.od.functions)}")
        for (method, conf), n in sorted(by.items()):
            print(f"  {method:8} {conf:6} {n}")
        print(f"  -> {args.out / 'pairs.tsv'}")
        return 0

    if args.command == "helpers":
        rows = []
        vas = {_resolve_selector(p, names, v) for v in args.va or []}
        for c in sorted(p.pairs):
            entry = names.get(c, ("", ""))
            if args.unit and entry[1] not in args.unit:
                continue
            if vas and c not in vas:
                continue
            for h in helper_leads(p, c):
                fh = p.od.functions.get(h)
                if fh is None:
                    continue
                rows.append({"retail": f"0x{c:08x}", "caller": entry[0] or "-",
                             "unit": entry[1] or "-", "od_helper": f"0x{h:08x}",
                             "helper_size": fh.size,
                             "helper_pair": name_of(names, p.back[h]) if h in p.back else "-",
                             "helper_calls": ",".join(od_name(x) for x in fh.calls) or "-",
                             "confidence": p.pairs[c][2]})
        _write_tsv(args.out / "helpers.tsv", rows,
                   ["retail", "unit", "caller", "od_helper", "helper_size", "helper_pair",
                    "helper_calls", "confidence"])
        print(f"[odbuild] {len(rows)} inlined-callee leads -> {args.out / 'helpers.tsv'}")
        return 0

    if args.command == "show":
        c = _resolve_selector(p, names, args.selector)
        if c not in p.pairs:
            print(f"0x{c:08x} {name_of(names, c)}: not paired")
            return 1
        o, method, conf = p.pairs[c]
        print(f"0x{c:08x} {name_of(names, c)} <-> od 0x{o:08x} ({method}, {conf})")
        fo = p.od.functions[o]
        print(f"  /Od size {fo.size} frame {fo.frame} ret {fo.ret}; Complete size "
              f"{p.retail.functions[c].size}")
        print("  /Od calls:")
        leads = set(helper_leads(p, c))
        for x in fo.calls:
            mark = "  INLINED?" if x in leads else ""
            print(f"    od:0x{x:08x} {od_name(x)} ({p.od.functions[x].size if x in p.od.functions else '?'} bytes){mark}")
        return 0

    if args.command == "disasm":
        if args.retail:
            c = _resolve_selector(p, names, args.selector)
            print("\n".join(disasm(p.retail, c, lambda v: name_of(names, v))))
            return 0
        text = args.selector
        try:
            o = int(text, 16)
            if o in p.od.thunks:
                o = p.od.thunks[o]
            if o not in p.od.functions:
                o = p.pairs[o][0]
        except ValueError:
            o = p.pairs[_resolve_selector(p, names, text)][0]
        print(f"od:0x{o:08x} {od_name(o)}")
        print("\n".join(disasm(p.od, o, od_name)))
        return 0

    if args.command == "compare":
        objects = our_objects(args.objects or ROOT / "build/od-build/obj")
        rows = compare_ours(p, objects)
        path = args.out / "compare.tsv"
        path.parent.mkdir(parents=True, exist_ok=True)
        differing = 0
        with path.open("w") as fh:
            fh.write("od\tretail\tunit\tratio\tname\tmissing_in_ours\textra_in_ours\n")
            for r in rows:
                if not r["missing"] and not r["extra"]:
                    continue
                differing += 1
                retail = f"0x{r['retail']:08x}" if r["retail"] else "-"
                fh.write(f"0x{r['od']:08x}\t{retail}\t{r['unit']}\t{r['ratio']}\t{r['name']}\t"
                         f"{' '.join(r['missing']) or '-'}\t{' '.join(r['extra']) or '-'}\n")
        print(f"[odbuild] {len(rows)} of our functions paired with /Od bodies, {differing} call lists "
              f"differ -> {path}")
        return 0

    if args.command == "diff":
        objects = our_objects(ROOT / "build/od-build/obj")
        hits = [n for n in objects if n == args.name] or [n for n in objects if args.name in n]
        if len(hits) != 1:
            raise SystemExit(f"[odbuild] {args.name!r}: {len(hits)} of our functions match")
        o = int(args.od, 16) if args.od else None
        if o is None and hits[0] not in p.ours.od_of:
            c = next((va for va, (n, _u) in p.names.items() if n == hits[0]), None)
            if c in p.pairs:
                o = p.pairs[c][0]
        if o is None and hits[0] not in p.ours.od_of:
            raise SystemExit(f"[odbuild] {hits[0]}: no /Od pair")
        print("\n".join(body_diff(p, objects, hits[0], o, registers=args.registers)))
        return 0

    if args.command == "frames":
        objects = our_objects(ROOT / "build/od-build/obj")
        census = frame_rule_census(p, objects, ROOT / "build/od-build/obj")
        print("[odbuild] frame layout of the /Od build, over functions byte-equal to ours "
              "compiled /Od /ZI (offsets included):")
        for key, n in census.items():
            print(f"  {n:6}  {key}")
        return 0

    if args.command == "sites":
        rows = site_differences(p)
        _write_tsv(args.out / "sites.tsv", rows,
                   ["unit", "caller", "offset", "kind", "ours", "od", "od_va", "note"])
        kinds = collections.Counter((r["kind"], r["ours"], r["od"]) for r in rows)
        by_kind = collections.Counter(r["kind"] for r in rows)
        print(f"[odbuild] {len(rows)} call sites of equal bodies name different callees "
              f"({len(kinds)} pairs of callees) -> {args.out / 'sites.tsv'}")
        print("  " + ", ".join(f"{kind} {n}" for kind, n in by_kind.most_common())
              + "  (only `distinct` is a difference the bytes prove; see od_ours.py)")
        for (kind, mine, theirs), n in kinds.most_common(args.top):
            print(f"  {n:4} {kind:9} {mine[:64]}  ->  {theirs[:64]}")
        return 0

    if args.command == "ours":
        objects = our_objects(ROOT / "build/od-build/obj")
        rows = []
        for name, f in objects.items():
            if args.unit and f.unit not in args.unit:
                continue
            o = p.ours.od_of.get(name)
            if (o is None) != args.unpaired:
                continue
            # equal bytes shared by several functions: which of them this
            # one is rests on the sites that call it (votes) or on its place
            shared = p.ours.twins.get(name)
            votes = p.ours.votes.get(name)
            rows.append({"unit": f.unit, "od": f"0x{o:08x}" if o else "-",
                         "method": p.ours.method.get(name, "-"),
                         "ratio": p.ours.ratio.get(name, "-"), "size": len(f.masked),
                         "od_size": p.od.functions[o].size if o else "-",
                         "equal_bodies": f"{shared[0]}/{shared[1]}" if shared else "-",
                         "sites": f"{votes[0]}/{votes[1]}" if votes else "-", "name": name})
        columns = ["od", "method", "ratio", "size", "od_size", "equal_bodies", "sites", "name"]
        if args.unit:
            for r in rows:
                print("\t".join(str(r[k]) for k in columns))
        else:
            path = args.out / ("ours-unpaired.tsv" if args.unpaired else "ours.tsv")
            _write_tsv(path, rows, ["unit"] + columns)
            methods = collections.Counter(r["method"] for r in rows)
            equal = sum(1 for r in rows if r["ratio"] == 1.0)
            shared = [r for r in rows if r["equal_bodies"] != "-"]
            unvoted = sum(1 for r in shared if r["sites"] == "-")
            print(f"[odbuild] {len(rows)} of our {len(objects)} functions"
                  f"{' unpaired' if args.unpaired else f' paired, {equal} with equal bytes'}"
                  f" -> {path}")
            for method, n in methods.most_common():
                print(f"  {method:10} {n}")
            if shared:
                print(f"  {len(shared)} pairs share their bytes with other functions (equal_bodies "
                      f"ours/od): {len(shared) - unvoted} told apart by call sites, {unvoted} by "
                      f"place alone")
        return 0

    if args.command == "lacking":
        # /Od functions inside our units' ranges that none of our functions took
        callers = collections.defaultdict(list)
        for va, f in p.od.functions.items():
            for x in f.calls:
                callers[x].append(va)
        for va, f in p.od.functions.items():
            for x in f.code_refs:
                callers[x].append(va)
        unit_of = {o: unit for unit, vas in p.ours.unmatched.items() for o in vas}
        path = args.out / "lacking.tsv"
        n = 0
        with path.open("w") as fh:
            fh.write("od\tunit\tsize\tsaves\targs\tret\tneighbours\tcallers\tcallees\n")
            for o in p.od.starts:
                if o not in unit_of or o in p.ours.od_name:
                    continue
                f = p.od.functions[o]
                k = bisect.bisect_left(p.od.starts, o)
                near = [od_symbol(p, v) for v in p.od.starts[max(0, k - 1):k + 2] if v != o]
                fh.write(f"0x{o:08x}\t{unit_of[o]}\t{f.size}\t{f.saves or '-'}\t{f.stack_args}\t{f.ret}\t"
                         f"{' | '.join(near)}\t{' '.join(od_symbol(p, x) for x in callers.get(o, [])[:6]) or '-'}\t"
                         f"{' '.join(od_symbol(p, x) for x in f.calls) or '-'}\n")
                n += 1
        print(f"[odbuild] {n} /Od functions inside our units that no function of ours took -> {path}")
        return 0

    if args.command == "unreferenced":
        referenced = set()
        for f in p.od.functions.values():
            referenced.update(f.calls)
            referenced.update(f.code_refs)
        for key, slots in vtables(p.od).items():
            referenced.update(slots)
        # data tables (vtables without RTTI, callback arrays) refer through thunks
        thunk_of = {v: k for k, v in p.od.thunks.items()}
        data = p.od.pe.data
        refs_in_data = set()
        for name, start, vsize, raw, rawsize, flags in p.od.pe.sections:
            if flags & 0x20000000 or name in (".reloc", ".rsrc"):
                continue
            for at in range(raw, raw + rawsize - 3, 4):
                v = u32(data, at)
                if v in p.od.thunks:
                    refs_in_data.add(p.od.thunks[v])
        referenced |= refs_in_data
        for o in sorted(p.od.functions):
            if o not in referenced:
                print(f"od:0x{o:08x} {p.od.functions[o].size:6}  {od_name(o)}")
        return 0
    return 0


if __name__ == "__main__":
    # through the package, so the cached images unpickle in any entry point
    from homm3.analysis import od_build
    sys.exit(od_build.main())

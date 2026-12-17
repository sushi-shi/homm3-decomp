"""homm3.analysis.od_colors - C2's global register colouring for VC5 bodies.

The Victor members compile with VC5, whose back end is `c2.exe` 11.00, so
`homm3 vc6 color-trace` (the VC6 C2.DLL shim) does not reach them. This is
the same view for VC5: for every allocation pass (one per function C2
optimizes) the groups its colouring driver takes off the priority list, and
for each one that gets a register the priority, the tie key, the weight, the
eligible registers, the signed cost of each and the register chosen.

    homm3 [--image IMAGE] odbuild color-trace UNIT [--function NAME]
    homm3 [--image IMAGE] odbuild color-trace UNIT --force N=REG

VC5's colouring is VC6's in an older build (docs/vc6/regalloc.md, 3b): the
driver pops the list head at `0x4171fd`, skips a group whose weight
(`+0x3c`) is not positive and calls `0x41b785` for one with candidates. That
routine clears the nine-dword cost array `0x4931d8`, adds the interfering
groups' preferences and singleton penalties, subtracts the group's own
preferences and takes the cheapest eligible register in the order of the
class table `0x4931d0`. The chosen register is in EDI at `0x41b8fb`. A group
that gets no register can come back later in the pass under the same handle
with other flags and another priority. Group fields: `+0x04` flags, `+0x0c` priority, `+0x1c`
handle, `+0x20` candidate set, `+0x34` preferences, `+0x3c` weight, `+0x40`
tie key.

A private copy of the VC5 tree gets a `c2.exe` with one more section (the
code in od_colors.asm) and three patched sites. The unit is compiled as the
build's ninja edge does. With no trace file named the patched compiler
writes the build's object.

The groups carry no source names and C2 does not name the function of a
pass. `--function NAME` finds the pass by forcing one decision of each
candidate pass to another eligible register and looking at which function's
bytes move. `--force N=REG` (decision number, register name) does the same
for one decision and prints the instructions that change: they are the
group's footprint. Forcing names a group; it is not a fix.
"""
from __future__ import annotations

import argparse
import difflib
import os
import shutil
import struct
import sys
from dataclasses import dataclass
from pathlib import Path

from homm3.analysis import od_rotate
from homm3.core import common

ROOT = common.HOMM3_DIR

IMAGE_BASE = 0x400000
SECTION_RVA, SECTION_SIZE = 0xA3000, 0x1000
POP, COLOR, FUNC = 0x4171FD, 0x41B8FB, 0x42A90E
PRISTINE = {
    POP: bytes.fromhex("8bf18b4d00"),               # mov esi,ecx / mov ecx,[ebp]
    COLOR: bytes.fromhex("8b7424108d14bf"),         # mov esi,[esp+10h] / lea edx,[edi+edi*4]
    FUNC: bytes.fromhex("c70520114900") + struct.pack("<I", 0x491100),
}
#: The jump table at the start of the section (od_colors.asm).
ENTRY = {COLOR: 0, FUNC: 5, POP: 10}
REGISTERS = {1: "eax", 2: "ecx", 3: "edx", 4: "ebx", 6: "ebp", 7: "esi", 8: "edi"}
GROUP_BYTES = 0x50
POPPED = struct.Struct(f"<4sI{GROUP_BYTES}s9I")
COLORED = struct.Struct(f"<4sIII{GROUP_BYTES}s9i9I")

#: od_colors.asm assembled with `nasm -f bin`.
CAVE = bytes.fromhex(
    "e954000000e9d0000000e90000000089ce8b4d009c60e832010000c70560324a00504f504789"
    "3564324a00893554324a00b914000000bf68324a00f3a5bbb8324a00e8ca000000b87c000000"
    "e865010000619d6802724100c38b7424109c60e8e9000000ff054c324a00a14c324a003b0544"
    "324a00750aa148324a0089042489c7c70560324a00434f4c52891d64324a00893d68324a0089"
    "356c324a00893554324a00b914000000bf70324a00f3a5bed8314900b909000000f3a5bbe432"
    "4a00e84c000000b8a8000000e8e7000000619d8d14bf6802b94100c3c7052011490000114900"
    "9c60e862000000c70560324a0046554e43a14c324a00a364324a00b808000000e8ad00000061"
    "9d6818a94200c3c70550324a00000000008b3554324a008b4e2031c085c9740d8b1550324a00"
    "b81e184000ffd08b1550324a0089049342891550324a0083fa0972cfc3833d3c324a0000755f"
    "c7053c324a00010000006803324a00ff15a4d0480083c404a340324a006813324a00ff15a4d0"
    "480083c40485c0743050ff15e4d0480083c404a344324a006823324a00ff15a4d0480083c404"
    "85c0740f50ff15e4d0480083c404a348324a00c3a358324a00a140324a0085c0743e6837324a"
    "0050ff15c0d0480083c40885c0742ba35c324a0050ff3558324a006a016860324a00ff154cd0"
    "480083c410ff355c324a00ff15acd0480083c404c3484f4d4d335f5643355f54524143450048"
    "4f4d4d335f5643355f464f52434500484f4d4d335f5643355f464f5243455f52454700616200"
    "90900000000000000000ffffffff000000000000000000000000000000000000000000000000"
)


def patch_c2(data: bytes) -> bytes:
    """VC5 `c2.exe` with the trace section and its three entry jumps."""
    image = bytearray(data)
    pe = struct.unpack_from("<I", image, 0x3C)[0]
    count = struct.unpack_from("<H", image, pe + 6)[0]
    table = pe + 24 + struct.unpack_from("<H", image, pe + 20)[0]
    sections = [struct.unpack_from("<IIII", image, table + 40 * k + 8) for k in range(count)]

    def offset(va: int) -> int:
        for _vsize, rva, size, raw in sections:
            if rva <= va - IMAGE_BASE < rva + size:
                return raw + va - IMAGE_BASE - rva
        raise ValueError(f"0x{va:x} is in no section of c2.exe")

    for va, expected in PRISTINE.items():
        if image[offset(va):offset(va) + len(expected)] != expected:
            raise ValueError(f"not the VC5 c2.exe this trace knows (0x{va:x})")
    vsize, rva, _size, _raw = sections[-1]
    if rva + vsize > SECTION_RVA:
        raise ValueError("c2.exe's last section overlaps the trace section")
    header = table + 40 * count
    first_raw = min(raw for _vsize, _rva, _size, raw in sections)
    if header + 40 > first_raw or any(image[header:header + 40]):
        raise ValueError("c2.exe has no room for one more section header")
    raw = (len(image) + 0x1FF) & ~0x1FF
    image += bytes(raw - len(image)) + CAVE + bytes(SECTION_SIZE - len(CAVE))
    image[header:header + 8] = b".trace\0\0"
    struct.pack_into("<IIII", image, header + 8, SECTION_SIZE, SECTION_RVA, SECTION_SIZE, raw)
    struct.pack_into("<I", image, header + 36, 0xE0000020)       # code, read, write
    struct.pack_into("<H", image, pe + 6, count + 1)
    struct.pack_into("<I", image, pe + 24 + 56, SECTION_RVA + SECTION_SIZE)   # SizeOfImage
    for va, expected in PRISTINE.items():
        target = IMAGE_BASE + SECTION_RVA + ENTRY[va]
        jump = b"\xe9" + struct.pack("<i", target - (va + 5))
        image[offset(va):offset(va) + len(expected)] = jump + b"\x90" * (len(expected) - 5)
    return bytes(image)


@dataclass(frozen=True)
class Group:
    """One group as the driver saw it; `chosen` is None when it got no register."""
    address: int
    flags: int
    priority: int
    handle: int
    weight: int
    tie: int
    eligible: tuple[int, ...]
    decision: int | None = None
    chosen: int | None = None
    cost: tuple[int, ...] = ()

    def text(self) -> str:
        registers = ",".join(REGISTERS.get(r, str(r)) for r in self.eligible)
        head = (f"prio {self.priority:5} tie {self.tie:4} w {self.weight:4} "
                f"h {self.handle:#06x} f {self.flags:08x}")
        if self.chosen is None:
            return f"  {'-':>5} {head}    none of [{registers}]"
        costs = " ".join(f"{REGISTERS[r]}={self.cost[r]}" for r in self.eligible if self.cost[r])
        return (f"  #{self.decision:<4} {head} -> {REGISTERS.get(self.chosen, self.chosen):3} "
                f"of [{registers}] {costs}".rstrip())


def _group(address: int, raw: bytes, eligible, **more) -> Group:
    words = struct.unpack("<20i", raw)
    return Group(address, words[1] & 0xFFFFFFFF, words[3], words[7], words[15],
                 words[16] & 0xFFFFFFFF, tuple(r for r in range(9) if eligible[r]), **more)


def parse(data: bytes) -> list[list[Group]]:
    """The trace file as passes of groups. A popped group that is coloured
    next is one row; one that is not coloured stays a row without a register."""
    passes: list[list[Group]] = []
    at = decision = 0
    popped: Group | None = None
    while at < len(data):
        magic = data[at:at + 4]
        if magic == b"FUNC":
            if popped:
                passes[-1].append(popped)
            popped = None
            passes.append([])
            at += 8
            continue
        if not passes:
            passes.append([])
        if magic == b"POPG":
            _m, address, raw, *eligible = POPPED.unpack_from(data, at)
            if popped:
                passes[-1].append(popped)
            popped = _group(address, raw, eligible)
            at += POPPED.size
        elif magic == b"COLR":
            _m, _class, chosen, address, raw, *rest = COLORED.unpack_from(data, at)
            decision += 1
            if popped and popped.address != address:
                passes[-1].append(popped)
            popped = None
            passes[-1].append(_group(address, raw, rest[9:], decision=decision,
                                     chosen=chosen, cost=tuple(rest[:9])))
            at += COLORED.size
        else:
            raise ValueError(f"unknown trace record at byte {at}")
    if popped:
        passes[-1].append(popped)
    return passes


def object_functions(data: bytes) -> list[tuple[str, bytes]]:
    """An i386 COFF object's functions (name, section bytes) in section order."""
    _m, _nsec, _t, symbols, count, opt, _c = struct.unpack_from("<HHIIIHH", data, 0)
    strings = symbols + 18 * count
    found = []
    index = 0
    while index < count:
        at = symbols + 18 * index
        value, section, kind, _storage, aux = struct.unpack_from("<IhHBB", data, at + 8)
        if section > 0 and value == 0 and kind >> 4 == 2:
            raw = data[at:at + 8]
            if raw[:4] == b"\0\0\0\0":
                start = strings + struct.unpack_from("<I", raw, 4)[0]
                name = data[start:data.index(b"\0", start)].decode("latin-1")
            else:
                name = raw.rstrip(b"\0").decode("latin-1")
            header = 20 + opt + 40 * (section - 1)
            size, offset = struct.unpack_from("<II", data, header + 16)
            found.append((section, name, data[offset:offset + size]))
        index += 1 + aux
    return [(name, body) for _section, name, body in sorted(found)]


def plain(symbol: str) -> str:
    """A C function's source name from `_f` or `_f@8`."""
    name = symbol[1:] if symbol.startswith("_") else symbol
    head, at, tail = name.rpartition("@")
    return head if at and tail.isdigit() else name


def forcible(groups: list[Group]) -> list[tuple[int, int]]:
    """(decision, another eligible register) for each decision that had a choice."""
    return [(g.decision, next(r for r in g.eligible if r != g.chosen))
            for g in groups if g.chosen is not None and len(g.eligible) > 1]


def changed(base: list[tuple[str, bytes]], other: list[tuple[str, bytes]]) -> list[str]:
    after = dict(other)
    return [name for name, body in base if after.get(name) != body]


class Trace:
    """One unit compiled by the tracing compiler."""

    def __init__(self, unit: str):
        from homm3.core import cc_wrap
        self.probe = od_rotate.Probe(unit)
        self.unit = unit
        self.msvc = od_rotate.toolchain(self.probe.work / "msvc", self.probe.vc5, patch_c2)
        self.winepath = cc_wrap.winepath_w
        self.runs = 0

    def run(self, force: tuple[int, int] | None = None) -> tuple[bytes, list[list[Group]]]:
        self.runs += 1
        slot = self.probe.work / f"run{self.runs}"
        slot.mkdir()
        log, obj = slot / "trace.bin", slot / f"{self.unit}.obj"
        extra = {"HOMM3_VC5_TRACE": self.winepath(log)}
        if force:
            extra["HOMM3_VC5_FORCE"], extra["HOMM3_VC5_FORCE_REG"] = map(str, force)
        self.probe.compile(self.msvc, obj, extra)
        data = obj.read_bytes()
        passes = parse(log.read_bytes()) if log.is_file() else []
        shutil.rmtree(slot, ignore_errors=True)
        return data, passes

    def find_pass(self, name: str, base: bytes, passes: list[list[Group]]) -> int | None:
        """The pass that allocates `name`: passes follow the object's function
        order, with a pass more for each function C2 compiles and discards."""
        functions = object_functions(base)
        names = [plain(symbol) for symbol, _body in functions]
        if name not in names:
            common.die(f"{self.unit}.obj has no function {name!r}")
        first = names.index(name)
        spare = max(len(passes) - len(functions), 0)
        for index in range(first, min(first + spare, len(passes) - 1) + 1):
            for force in forcible(passes[index])[:3]:
                data, _passes = self.run(force)
                moved = [plain(s) for s in changed(functions, object_functions(data))]
                if moved:
                    if name in moved:
                        return index
                    break
        return None


def _disassembly(body: bytes) -> list[str]:
    import capstone
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    return [f"{i.mnemonic} {i.op_str}".strip() for i in md.disasm(body.rstrip(b"\x90"), 0)]


def footprint(before: bytes, after: bytes, limit: int = 40) -> list[str]:
    """The instructions a forced decision changes."""
    old, new = _disassembly(before), _disassembly(after)
    lines = []
    for tag, a, b, c, d in difflib.SequenceMatcher(a=old, b=new, autojunk=False).get_opcodes():
        if tag == "equal":
            continue
        for k in range(max(b - a, d - c)):
            left = old[a + k] if a + k < b else ""
            right = new[c + k] if c + k < d else ""
            lines.append(f"    {left:40} | {right}")
    if len(lines) > limit:
        lines = lines[:limit] + [f"    ... {len(lines) - limit} more"]
    return lines


def _force(text: str) -> tuple[int, int]:
    number, _sep, register = text.partition("=")
    by_name = {name: number for number, name in REGISTERS.items()}
    if not number.isdigit() or register not in by_name:
        raise argparse.ArgumentTypeError(
            f"--force takes N=REG with REG one of {', '.join(by_name)}, not {text!r}")
    return int(number), by_name[register]


def main(argv: list[str] | None = None) -> int:
    ap = argparse.ArgumentParser(prog="homm3 odbuild color-trace", description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("unit")
    ap.add_argument("--function", help="show only the pass that allocates this function")
    ap.add_argument("--force", type=_force, metavar="N=REG",
                    help="give decision N register REG and show what moves")
    args = ap.parse_args(argv)
    trace = Trace(args.unit)
    try:
        base, passes = trace.run()
        built = (ROOT / "build" / os.environ.get("HOMM3_IMAGE", "") / "objdiff/base"
                 / f"{args.unit}.obj")
        if not built.is_file():
            checked = "no built object to compare"
        elif object_functions(built.read_bytes()) == object_functions(base):
            checked = "same functions as the build's object"
        else:
            common.die("the tracing compiler does not reproduce the build's object")
        scores = trace.probe.scores_of(base)
        open_claims = ", ".join(f"{k} {v}" for k, v in scores.items() if v != 100.0)
        print(f"[color-trace] {args.unit}: {len(passes)} passes, "
              f"{sum(g.chosen is not None for p in passes for g in p)} decisions, {checked}"
              + (f"; open claims: {open_claims}" if open_claims else ""))
        if args.force:
            forced, _passes = trace.run(args.force)
            functions = object_functions(base)
            after = dict(object_functions(forced))
            moved = changed(functions, list(after.items()))
            print(f"  decision {args.force[0]} forced to {REGISTERS[args.force[1]]}: "
                  + (", ".join(plain(s) for s in moved) or "no function changes"))
            for symbol, body in functions:
                if symbol in moved and symbol in after:
                    print("\n".join(footprint(body, after[symbol])))
            for name, value in trace.probe.scores_of(forced).items():
                if value != scores[name]:
                    print(f"  {name}: {scores[name]} -> {value}")
            return 0
        only = None
        if args.function:
            only = trace.find_pass(args.function, base, passes)
            if only is None:
                common.die(f"no pass moves {args.function}: it has no decision with a choice")
        for index, groups in enumerate(passes):
            if only is not None and index != only or not groups:
                continue
            label = f" ({args.function})" if only is not None else ""
            print(f"pass {index}{label}: {sum(g.chosen is not None for g in groups)} decisions")
            for group in groups:
                print(group.text())
        return 0
    finally:
        shutil.rmtree(trace.probe.work, ignore_errors=True)


if __name__ == "__main__":
    sys.exit(main())

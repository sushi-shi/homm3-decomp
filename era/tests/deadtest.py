#!/usr/bin/env python3
"""Search the compiled game for a fault of Visual C++ 6.

For a choice between two casts of one byte, such as "repaired ? static_cast<unsigned char>(x[i]) : x[i]" in a loop,
Visual C++ 6 can merge the two reads into one and lose the address on the way, so the game reads somewhere else and
crashes only when that place runs. The comparison that made the choice stays behind without a jump, and this looks for
such comparisons; the cure is to read the byte once into a variable and to choose afterwards.

Run it after each build that is to be frozen: python3 era/tests/deadtest.py [OBJECT OR FOLDER...]
"""
from pathlib import Path
import re
import struct
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
OBJECTS = ROOT / "build/src/Game/CMakeFiles"
READS = re.compile(r"(j(?!mp)|set|cmov|sbb|adc|rcl|rcr|pushf|lahf)")
# How a switch names its tables. A table names the cases, which are code: that reads "add byte ptr [eax], al".
TABLE = re.compile(r"\t(jmp\tdword ptr \[4|mov\t[a-d][lh], byte ptr \[|movzx\t\w+, byte ptr \[)")
WRITES = re.compile(r"(test|cmp|add|sub|and|or|xor|neg|shl|shr|sar|imul|mul|div|idiv|call|bt)\b")

# hero::GetStoredPrimarySkill in the loop of a bounty, as it was compiled, and as it had to be.
WRONG = bytes.fromhex(
    "33f6"  # xor esi, esi
    "e800000000"  # call Era::archRepairs
    "84c0"  # test al, al, and no jump
    "8a042e"  # mov al, [esi+ebp], where ebp is no hero
    "25ff000000" "03f8" "46" "83fe04" "7cec" "c3")  # and eax, 255; add edi, eax; inc esi; cmp esi, 4; jl; ret
RIGHT = bytes.fromhex(
    "0fbe36"  # movsx esi, byte ptr [esi]
    "e800000000" "84c0"  # call Era::archRepairs; test al, al
    "7406" "81c600010000" "c3")  # je; add esi, 256; ret


def sample():
    """An object file with both. The label of a case in the middle must not end the search."""
    code = WRONG + RIGHT
    symbols = [(b"_wrong", 0), (b"$L1", 2), (b"_right", len(WRONG))]
    head = struct.pack("<HHIIIHH", 0x14C, 1, 0, 60 + len(code), len(symbols), 0, 0)
    section = struct.pack("<8s6I2HI", b".text", 0, 0, len(code), 60, 0, 0, 0, 0, 0x60500020)
    table = b"".join(struct.pack("<8sIhHBB", name, at, 1, 0x20, 2, 0) for name, at in symbols)
    return head + section + code + table + struct.pack("<I", 4)


def functions(path):
    """Name and instructions of each function, without the tables of its switches."""
    text = subprocess.run(["llvm-objdump", "-d", "-r", "-M", "intel", "--no-show-raw-insn", path],
                          capture_output=True, text=True, check=True).stdout
    lines = text.split("\n")
    tables = {line.split()[-1] for before, line in zip(lines, lines[1:])
              if "IMAGE_REL_I386_DIR32" in line and TABLE.search(before)}
    name, code, table = "", [], False
    for line in lines:
        if label := re.match(r"[0-9a-f]{8} <(.*)>:", line):
            table = label[1] in tables
            if not label[1].startswith("$L"):
                yield name, code
                name, code = label[1], []
        elif not table and "IMAGE_REL" not in line and (step := re.match(r"\s*([0-9a-f]+):\s+(.*\S)", line)):
            code.append((step[1], re.sub(r"\s+", " ", step[2])))
    yield name, code


def unread(code):
    """Comparisons whose answer is overwritten before anything asks for it."""
    for i, (_, step) in enumerate(code):
        if not step.startswith(("test ", "cmp ")):
            continue
        for _, later in code[i + 1:]:
            if READS.match(later) or later.startswith(("jmp", "ret")):
                break
            if WRITES.match(later):
                yield i
                break


def search(paths):
    count, found = 0, []
    for path in paths:
        for name, code in functions(path):
            count += bool(code)
            for i in unread(code):
                found.append((path.name, name, code[i][0], "; ".join(step for _, step in code[max(0, i - 1):i + 4])))
    return count, found


def main():
    with tempfile.TemporaryDirectory(dir=ROOT / "build") as folder:
        path = Path(folder) / "sample.obj"
        path.write_bytes(sample())
        count, found = search([path])
        if count != 2 or [name for _, name, _, _ in found] != ["_wrong"]:
            sys.exit(f"FAIL the search does not find its own copy of the wrong code: {count} functions, {found}")
    given = [Path(p) for p in sys.argv[1:]] or [OBJECTS]
    paths = [p for g in given for p in (sorted(g.rglob("*.obj")) if g.is_dir() else [g])]
    count, found = search(paths)
    for file, name, at, steps in found:
        print(f"FAIL {file} {name}+0x{at}: {steps}")
    print(f"{len(paths)} objects, {count} functions, {len(found)} comparisons without a reader")
    if found or not count:
        sys.exit(1)


if __name__ == "__main__":
    main()

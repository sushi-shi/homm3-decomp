"""Whether two builds with Visual C++ 6.0 made the same objects.

  python3 era/names/objects.py BEFORE AFTER [UNIT...] [--code] [--shift]

BEFORE and AFTER are two build directories of the same checkout path, or
copies of their objects. For each unit the tool says

  identical  every byte but the time stamp in the file's head
  names      the same sections, symbols and references. Only numbers differ
             that the compiler puts into names of its own, $SG123 or _$E12
  order      the same functions, data and references, listed in another order
  code       a function or its data differs, with their names. --code prints
             the instructions that differ
  missing    only one of the builds has the object

A unit with an unnamed namespace is never identical: the compiler puts a new
number into its name each time, and orders static data by it. Two builds of the
same sources differ like that.

A new enumerator can change code that has nothing to do with it. The compiler
numbers all declarations and picks one of two equally good registers by these
numbers, which repeats every 64 declarations. --shift finds out: it compiles
the unit of AFTER again with 1 to 63 more declarations in front. If each
function that differs comes out as in BEFORE with some count, the numbers are
all that differs. The counts can be several, because names that are new in the
middle of a unit move only what stands behind them. It needs AFTER to be a
configured build directory, and Wine.
"""
from __future__ import annotations

import argparse
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
import difflib
from pathlib import Path
import re
import shlex
import struct
import subprocess
import sys
import tempfile

PERIOD = 64
JOBS = 8
# $SG123, $L45, _$E6 and the number of an unnamed namespace.
OWN = re.compile(r"\$(SG|L|T|S|E|M)(\d+)|(?<=\.cpp)\d{4,}(?=@)")
SECTION, STATIC = 103, 3


def symbol_extra(name, kind, raw):
    """A section's symbol repeats a check sum of its bytes, which are compared
    themselves. The name of a source file says nothing."""
    if kind == SECTION:
        return b""
    return raw[:8] + raw[12:] if kind == STATIC and len(raw) == 18 and name.startswith(".") else raw


def parse(data):
    """(sections, symbols with the compiler's numbers made equal, symbols)"""
    _, sections, _, table, count, optional, _ = struct.unpack_from("<HHIIIHH", data, 0)
    strings = table + 18 * count

    def name(raw):
        if raw[:4] == b"\0" * 4:
            at = strings + struct.unpack("<I", raw[4:])[0]
            return data[at:data.index(b"\0", at)].decode("latin-1")
        return raw.rstrip(b"\0").decode("latin-1")

    numbers = {}

    def even(text):
        return OWN.sub(lambda found: f"${found[1] or 'A'}#{numbers.setdefault(found[0], len(numbers))}", text)

    symbols, real, i = [], [], 0
    while i < count:
        raw = data[table + 18 * i:table + 18 * i + 18]
        value, section, kind, storage, extra = struct.unpack_from("<IhHBB", raw, 8)
        called = name(raw[:8])
        real.append((i, called, value, section))
        symbols.append((even(called), value, section, kind, storage,
                        symbol_extra(called, storage, bytes(data[table + 18 * i + 18:table + 18 * (i + 1 + extra)]))))
        i += 1 + extra
    out = []
    for i in range(sections):
        raw = data[20 + optional + 40 * i:60 + optional + 40 * i]
        _, _, size, at, relocations, _, many, _, flags = struct.unpack_from("<IIIIIIHHI", raw, 8)
        out.append((name(raw[:8]), flags, bytes(data[at:at + size]) if at else size,
                    [struct.unpack_from("<IIH", data, relocations + 10 * k) for k in range(many)]))
    return out, symbols, real


def pieces(sections, real):
    """Everything with a name, with its bytes and what they refer to."""
    names, held, out = {i: name for i, name, _, _ in real}, {}, {}
    for _, name, value, section in real:
        if section > 0 and name[0] != "." and (name[0] != "$" or name.startswith("$SG")):
            held.setdefault(section, []).append((value, name))
    for section, found in held.items():
        called, _, data, relocations = sections[section - 1]
        found.sort()
        size = data if isinstance(data, int) else len(data)
        for (begin, name), end in zip(found, [value for value, _ in found[1:]] + [size]):
            fill = b"\x90" if called.startswith(".text") else b"\0"
            raw = b"" if isinstance(data, int) else data[begin:end].rstrip(fill)
            to = sorted((at - begin, OWN.sub("$", names.get(symbol, "?")), kind)
                        for at, symbol, kind in relocations if begin <= at < end)
            out.setdefault(f"{called} {OWN.sub('$', name)}", []).append((raw, tuple(to)))
    for held in out.values():
        held.sort()
    out["what the object asks of others"] = sorted(OWN.sub("$", name) for _, name, _, section in real if section == 0)
    return out


def compare(before, after):
    """(state, names of what differs)"""
    before, after = bytearray(before), bytearray(after)
    before[4:8] = after[4:8] = b"\0" * 4
    if before == after:
        return "identical", []
    a, b = parse(before), parse(after)
    if a[0] == b[0] and a[1] == b[1]:
        return "names", []
    x, y = pieces(a[0], a[2]), pieces(b[0], b[2])
    if x == y:
        return "order", []
    return "code", [name for name in x if x[name] != y.get(name)] + [f"new: {name}" for name in y if name not in x]


def instructions(path):
    text = subprocess.run(["llvm-objdump", "-d", "-r", "--no-show-raw-insn", str(path)], capture_output=True, text=True,
                          errors="replace", check=True).stdout
    out, called = {}, None
    for line in text.splitlines():
        found = re.match(r"[0-9a-f]+ <(.*)>:", line)
        if found:
            called = OWN.sub("$", found[1])
            out.setdefault(called, [])
        elif called and line.strip():
            line = re.sub(r"^\s*[0-9a-f]+:\s*", "", line)
            out[called].append(OWN.sub("$", re.sub(r"\s*<.*>", "", line)).replace("\t", " "))
    return out


def show_code(before, after, different):
    old, new = instructions(before), instructions(after)
    for name in different:
        name = name.partition(" ")[2]
        if name in old and name in new:
            print(f"    {name[:100]}")
            for line in list(difflib.unified_diff(old[name], new[name], lineterm="", n=1))[2:60]:
                print("      " + line)


def shift(before, build, relative, folder, different):
    """(counts, names left): how many more declarations in front give the code
    of BEFORE, and what comes out like that with no count."""
    command = subprocess.run(["ninja", "-C", str(build), "-t", "commands", str(relative)], capture_output=True, text=True,
                             check=True).stdout.strip().split("\n")[-1]

    def attempt(count):
        stem = folder / f"{relative.name}.{count}"
        header = stem.with_suffix(".h")
        header.write_text("enum { " + ", ".join(f"EraShift{i}" for i in range(count)) + " };\n")
        arguments = [f"/Fo{stem}.obj" if a.startswith("/Fo") else f"/Fd{stem}." if a.startswith("/Fd") else a
                     for a in shlex.split(command)]
        subprocess.run([arguments[0], f"/FI{header}", *arguments[1:]], cwd=build, capture_output=True)
        made = Path(f"{stem}.obj")
        return count, set(compare(before.read_bytes(), made.read_bytes())[1]) if made.exists() else None

    counts, left = [], set(different)
    with ThreadPoolExecutor(JOBS) as pool:
        for first in range(1, PERIOD, JOBS):
            for count, held in pool.map(attempt, range(first, min(first + JOBS, PERIOD))):
                if held is not None and left - held:
                    counts.append(count)
                    left &= held
            if not left:
                break
    return counts, [name for name in different if name in left]


def main():
    parser = argparse.ArgumentParser(prog="era/names/objects.py", description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("before", type=Path)
    parser.add_argument("after", type=Path)
    parser.add_argument("units", nargs="*", help="only objects whose path has one of these words")
    parser.add_argument("--code", action="store_true", help="print the instructions that differ")
    parser.add_argument("--shift", action="store_true", help="find out whether only the compiler's numbers differ")
    options = parser.parse_args()
    before, after = options.before.resolve(), options.after.resolve()

    def objects(folder):
        # A build directory can hold another one, such as build/cxx17, or the
        # objects that it is compared with.
        inner = {before, after, *(cache.parent for cache in folder.rglob("CMakeCache.txt"))} - {folder}
        return {path.relative_to(folder) for path in folder.rglob("*.obj") if not inner.intersection(path.parents)}

    names = {name for name in objects(before) | objects(after)
             if not options.units or any(word in str(name) for word in options.units)}
    if not names:
        sys.exit("no objects to compare")
    states, real = Counter(), 0
    with tempfile.TemporaryDirectory(prefix="era-names-") as folder:
        for name in sorted(names):
            old, new = before / name, after / name
            if not old.exists() or not new.exists():
                states["missing"] += 1
                print(f"missing    {name} is not in {before if new.exists() else after}")
                continue
            state, different = compare(old.read_bytes(), new.read_bytes())
            states[state] += 1
            if state != "code":
                continue
            print(f"code       {name}: {', '.join(one[:100] for one in different[:6])}"
                  + (f" and {len(different) - 6} more" if len(different) > 6 else ""))
            counts, left = shift(old, after, name, Path(folder), different) if options.shift else ([], different)
            if left:
                real += 1
                if options.shift:
                    print(f"           no number of declarations gives the same code of {', '.join(one[:100] for one in left)}: read it")
            else:
                print(f"           only the compiler's numbers differ: {', '.join(map(str, counts))} more declarations give the same code")
            if options.code:
                show_code(old, new, different)
    print(", ".join(f"{states[state]} {state}" for state in ("identical", "names", "order", "code", "missing") if states[state]))
    return 1 if real or states["missing"] else 0


if __name__ == "__main__":
    sys.exit(main())

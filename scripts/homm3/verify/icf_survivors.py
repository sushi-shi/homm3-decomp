"""homm3.verify.icf_survivors - which copy VC6 LINK keeps when /OPT:ICF folds.

    homm3 verify icf-survivors --relink      # verbose relink, then check the model
    homm3 verify icf-survivors --log L.link.log   # check against an existing verbose link
    homm3 --image h3maped verify icf-survivors --relink
    homm3 verify icf-survivors --log L --override keys.tsv   # survivors under other keys

The rule, read from the pinned LINK.EXE 6.00.8447 (docs/reference/link-layout.md,
"Fold survivors"):

1. Pass 1 appends to one array, in the order modules are read (objects in
   command-line order, then library members in the order /VERBOSE prints
   "Loaded"), and within a module in section-header order, every COMDAT
   section that is executable, has raw data, belongs to a real module and
   is kept: the selected (first) definition of an external COMDAT, every
   static COMDAT, and every associative COMDAT whose parent section was
   kept (exception funclets, `.text$x`). A COMDAT symbol spelled `_$E...`
   (a dynamic initializer) is left out.
2. The ICF pass sorts that array with MSVCRT's `qsort` (unstable) on
   (SizeOfRawData, NumberOfRelocations) and nothing else.
3. Each run of equal keys is compared pairwise in array order; the first
   copy that is not yet folded (and, under /OPT:REF, is referenced) absorbs
   every later identical copy. The survivor of a fold group is therefore
   the group's first copy in the sorted array.

Because the qsort permutation of equal keys depends on every element of the
array, a survivor moves with any change of array membership, order or key
anywhere in the link (a function's size, its relocation count, an object or
library member more or less).

The verbose link prints each fold group ("Selected symbol" = survivor,
"Replaced symbol(s)" in sorted-array order); `check` compares the model with
it group by group.
"""
from __future__ import annotations

import argparse
import os
import re
import struct
import subprocess
import sys
from collections.abc import Callable, Iterable, Sequence
from dataclasses import dataclass, field
from pathlib import Path

IMAGE_SCN_LNK_COMDAT = 0x1000
IMAGE_SCN_MEM_EXECUTE = 0x20000000
STATIC = 3
EXTERNAL = 2
WEAK_EXTERNAL = 105
SELECT_ASSOCIATIVE = 5
CUTOFF = 8                       # MSVCRT qsort: shortsort at or below this size


# ------------------------------------------------------------------ qsort --

def vc6_qsort(items: Sequence, compare: Callable[[object, object], int]) -> list:
    """MSVCRT's qsort (VC6 CRT qsort.c; the pinned MSVCRT.DLL's export at
    0x7801f230): middle element swapped to the front as pivot, partition
    with `<= 0` / `>= 0` scans, recursion on [lo, higuy-1] and [loguy, hi],
    and below CUTOFF + 1 elements a shortsort that repeatedly swaps the
    first maximum to the end. Returns a new list."""
    a = list(items)

    def shortsort(lo: int, hi: int) -> None:
        while hi > lo:
            top = lo
            for p in range(lo + 1, hi + 1):
                if compare(a[p], a[top]) > 0:
                    top = p
            a[top], a[hi] = a[hi], a[top]
            hi -= 1

    if len(a) < 2:
        return a
    stack = [(0, len(a) - 1)]
    while stack:
        lo, hi = stack.pop()
        size = hi - lo + 1
        if size <= CUTOFF:
            shortsort(lo, hi)
            continue
        mid = lo + size // 2
        a[mid], a[lo] = a[lo], a[mid]
        loguy, higuy = lo, hi + 1
        while True:
            loguy += 1
            while loguy <= hi and compare(a[loguy], a[lo]) <= 0:
                loguy += 1
            higuy -= 1
            while higuy > lo and compare(a[higuy], a[lo]) >= 0:
                higuy -= 1
            if higuy < loguy:
                break
            a[loguy], a[higuy] = a[higuy], a[loguy]
        a[lo], a[higuy] = a[higuy], a[lo]
        # the two ranges are disjoint, so their processing order is immaterial
        if lo + 1 < higuy:
            stack.append((lo, higuy - 1))
        if loguy < hi:
            stack.append((loguy, hi))
    return a


# ------------------------------------------------------------------- COFF --

@dataclass
class IcfSection:
    """One COMDAT code section as LINK's ICF array sees it."""
    module: str
    index: int                   # 1-based section number
    size: int
    relocs: int
    characteristics: int
    selection: int | None = None
    assoc: int = 0               # associated section (selection 5)
    symbol: str | None = None    # the COMDAT symbol (None: associative)
    storage: int | None = None

    @property
    def key(self) -> tuple[int, int]:
        return (self.size, self.relocs)

    @property
    def ident(self) -> tuple[str, int]:
        return (self.module, self.index)


@dataclass
class Module:
    """A linked COFF module: its COMDAT sections and symbol names."""
    name: str
    sections: list[IcfSection]
    defined: dict[str, int] = field(default_factory=dict)   # name -> section
    weak: dict[str, str] = field(default_factory=dict)      # weak name -> alias target
    statics: list[int] = field(default_factory=list)        # sections of static COMDATs


def _name(data: bytes, offset: int, strtab: int) -> str:
    raw = data[offset:offset + 8]
    if raw[:4] == b"\0\0\0\0":
        start = strtab + struct.unpack_from("<I", raw, 4)[0]
        return data[start:data.index(b"\0", start)].decode("latin-1")
    return raw.rstrip(b"\0").decode("latin-1")


def read_module(name: str, data: bytes) -> Module | None:
    """The COMDAT sections of an i386 COFF object, None for anything else
    (short import members, resources)."""
    if len(data) < 20 or data[:2] != b"\x4c\x01":
        return None
    _m, nsec, _t, symoff, nsym, optsz, _c = struct.unpack_from("<HHIIIHH", data, 0)
    strtab = symoff + 18 * nsym
    sections = []
    for k in range(nsec):
        base = 20 + optsz + 40 * k
        raw_size, = struct.unpack_from("<I", data, base + 16)
        relocs, = struct.unpack_from("<H", data, base + 32)
        chars, = struct.unpack_from("<I", data, base + 36)
        sections.append(IcfSection(name, k + 1, raw_size, relocs, chars))
    module = Module(name, [])
    weak_index: dict[str, int] = {}
    names: dict[int, str] = {}
    i = 0
    while i < nsym:
        o = symoff + 18 * i
        sym = _name(data, o, strtab)
        _v, sec, _ty, storage, naux = struct.unpack_from("<IhHBB", data, o + 8)
        names[i] = sym
        if storage == WEAK_EXTERNAL and naux:
            weak_index[sym] = struct.unpack_from("<I", data, o + 18)[0]
        if 0 < sec <= nsec:
            module.defined.setdefault(sym, sec)
            s = sections[sec - 1]
            if s.characteristics & IMAGE_SCN_LNK_COMDAT:
                if s.selection is None and storage == STATIC and naux:
                    # the section symbol: its aux record holds the selection
                    s.selection = data[o + 18 + 14]
                    if s.selection == SELECT_ASSOCIATIVE:
                        s.assoc = struct.unpack_from("<H", data, o + 18 + 12)[0]
                elif s.symbol is None and s.selection not in (None, SELECT_ASSOCIATIVE):
                    s.symbol, s.storage = sym, storage
                    if storage == STATIC:
                        module.statics.append(sec)
        i += 1 + naux
    module.weak = {w: names.get(target, "") for w, target in weak_index.items()}
    module.sections = [s for s in sections if s.characteristics & IMAGE_SCN_LNK_COMDAT
                       and s.selection is not None
                       and (s.symbol is not None or s.selection == SELECT_ASSOCIATIVE)]
    return module


def icf_array(modules: Iterable[Module]) -> list[IcfSection]:
    """LINK's ICF array before the sort (pass-1 order; see the module doc)."""
    array: list[IcfSection] = []
    defined: set[str] = set()
    for module in modules:
        dropped: set[int] = set()
        for s in module.sections:            # section-header order
            if s.selection == SELECT_ASSOCIATIVE:
                if s.assoc in dropped:
                    continue                 # its parent was a discarded duplicate
            elif s.storage != STATIC:
                if s.symbol in defined:
                    dropped.add(s.index)     # a duplicate: the first definition wins
                    continue
                defined.add(s.symbol)
            if not s.characteristics & IMAGE_SCN_MEM_EXECUTE or not s.size:
                continue
            if s.symbol is not None and s.symbol.startswith("_$E"):
                continue
            array.append(s)
    return array


def sort_array(array: Sequence[IcfSection],
               keys: dict[tuple[str, int], tuple[int, int]] | None = None) -> list[IcfSection]:
    """The array after ICF's qsort; `keys` overrides (size, relocs) by ident."""
    keys = keys or {}

    def key(s: IcfSection) -> tuple[int, int]:
        return keys.get(s.ident, s.key)

    return vc6_qsort(array, lambda a, b: (key(a) > key(b)) - (key(a) < key(b)))


def survivor(sorted_array: Sequence[IcfSection],
             group: Iterable[tuple[str, int]]) -> tuple[str, int] | None:
    """The first member of a fold group in the sorted array."""
    members = set(group)
    return next((s.ident for s in sorted_array if s.ident in members), None)


# ---------------------------------------------------------- verbose links --

def archive_members(path: Path) -> list[tuple[str, bytes]]:
    from homm3.verify.library_code import archive_members as members
    return list(members(path))


def _defines(module: Module | None, symbol: str | None) -> bool:
    return bool(module and symbol and symbol in module.defined)


@dataclass
class VerboseLink:
    """A /VERBOSE link: its modules in pass-1 order and LINK's fold groups."""
    modules: list[Module]
    groups: list[tuple[tuple[str, str], list[tuple[str, str]]]]   # (symbol, module)

    @classmethod
    def read(cls, log: Path, rsp: Path) -> "VerboseLink":
        lines = Path(log).read_text(errors="replace").splitlines()
        entries = [line.strip().strip('"') for line in Path(rsp).read_text().splitlines()]
        objects = [_unwine(e) for e in entries if e.lower().endswith(".obj")]
        libraries = {Path(_unwine(e)).name.lower(): _unwine(e)
                     for e in entries if e.lower().endswith(".lib")}
        libpaths = [_unwine(e.split(":", 1)[1].strip('"')) for e in entries
                    if e.upper().startswith("/LIBPATH:")]
        modules = [m for m in (read_module(Path(o).name, Path(o).read_bytes())
                               for o in objects) if m]
        archives: dict[str, dict[str, list[bytes]]] = {}
        found = None
        for line in lines:
            hit = re.match(r"\s+Found (\S+)", line)
            if hit:
                found = hit.group(1)
                continue
            hit = re.match(r"\s+Loaded (.*)\((.*)\)\s*$", line)
            if not hit:
                continue
            lib, member = hit.groups()
            if lib.lower() not in archives:
                path = libraries.get(lib.lower()) or _search(lib, libpaths)
                table: dict[str, list[bytes]] = {}
                for name, body in archive_members(Path(path)):
                    table.setdefault(name.lower(), []).append(body)
                archives[lib.lower()] = table
            bodies = archives[lib.lower()].get(member.lower(), [])
            parsed = [read_module(f"{lib}({member})", body) for body in bodies]
            if len(parsed) > 1:
                # import libraries repeat the DLL's name: the member is the
                # one defining the symbol LINK was looking for
                parsed = [m for m in parsed if _defines(m, found)] or [None]
            if parsed and parsed[0]:
                modules.append(parsed[0])
        return cls(modules, read_groups(lines))

    def array(self) -> list[IcfSection]:
        return icf_array(self.modules)

    def resolve(self, symbol: str, module: str,
                key: tuple[int, int] | None = None) -> tuple[str, int] | None:
        """The section a verbose fold line names. A weak alias (`??_E` for
        `??_G`) names its target's first definition; a static COMDAT is
        printed as its section name and is chosen by the group's key."""
        by_name = {m.name: m for m in self.modules}
        own = by_name.get(module)
        if own is None:
            return None
        if symbol.startswith('"') and symbol.endswith('"'):
            candidates = [s for s in own.sections if s.index in own.statics
                          and s.characteristics & IMAGE_SCN_MEM_EXECUTE
                          and (key is None or s.key == key)]
            return candidates[0].ident if len(candidates) == 1 else None
        if symbol in own.defined:
            return (module, own.defined[symbol])
        target = own.weak.get(symbol)
        if target:
            for m in self.modules:
                if target in m.defined and any(s.symbol == target for s in m.sections):
                    return (m.name, m.defined[target])
        return None


def _unwine(path: str) -> str:
    return path[2:].replace("\\", "/") if re.match(r"^[A-Za-z]:", path) else path


def _search(name: str, folders: list[str]) -> str:
    for folder in folders:
        directory = Path(folder)
        if directory.is_dir():
            for f in directory.iterdir():
                if f.name.lower() == name.lower():
                    return str(f)
    raise FileNotFoundError(name)


def _symbol(text: str) -> str:
    """The decorated name of a verbose symbol line ('"undecorated" (?x@@...)')."""
    text = text.strip()
    if text.startswith('"') and text.endswith(")") and ' (' in text:
        return text[text.rindex(" (") + 2:-1]
    return text


def read_groups(lines: list[str]) -> list[tuple[tuple[str, str], list[tuple[str, str]]]]:
    groups = []
    i = 0
    while i < len(lines):
        if lines[i].strip() != "Selected symbol:":
            i += 1
            continue
        entry = re.match(r"\s*(.*) from (.*)$", lines[i + 1])
        selected = (_symbol(entry.group(1)), entry.group(2).strip())
        j, replaced = i + 3, []
        while j < len(lines) and lines[j].strip():
            entry = re.match(r"\s*(.*) from (.*)$", lines[j])
            replaced.append((_symbol(entry.group(1)), entry.group(2).strip()))
            j += 1
        groups.append((selected, replaced))
        i = j
    return groups


# --------------------------------------------------------------- checking --

@dataclass
class GroupCheck:
    selected: tuple[str, str]
    members: list[tuple[str, int] | None]     # selected first, then replaced
    positions: list[int | None]

    @property
    def resolved(self) -> bool:
        return None not in self.positions

    @property
    def agrees(self) -> bool:
        """LINK's order: the survivor first, then the replaced copies in the
        order the verbose log lists them (the sorted array's)."""
        return self.resolved and self.positions == sorted(self.positions)


def check(link: VerboseLink, keys=None) -> list[GroupCheck]:
    ordered = sort_array(link.array(), keys)
    where = {s.ident: k for k, s in enumerate(ordered)}
    by_ident = {s.ident: s for s in ordered}
    out = []
    for selected, replaced in link.groups:
        entries = [selected, *replaced]
        members = [link.resolve(sym, mod) for sym, mod in entries]
        known = next((by_ident[m].key for m in members if m in by_ident), None)
        members = [m or link.resolve(sym, mod, known) for m, (sym, mod) in zip(members, entries)]
        out.append(GroupCheck(selected, members, [where.get(m) for m in members]))
    return out


def read_keys(path: Path) -> dict[tuple[str, int], tuple[int, int]]:
    """Override table: module, section number, size, relocations (tab-separated)."""
    keys = {}
    for line in Path(path).read_text().splitlines():
        if line.strip() and not line.startswith("#"):
            module, index, size, relocs = line.split("\t")[:4]
            keys[(module, int(index))] = (int(size, 0), int(relocs, 0))
    return keys


# ---------------------------------------------------------- retail check --
#
# Retail does not print its fold groups, but its image shows where each
# group's body stands. A module's kept sections are laid out in array (section)
# order, so the survivor is the member whose module brackets the group's
# address between the retail addresses of its own linked, unfolded sections
# around the member. Members of one module with the same bracket cannot be
# told apart; the constraint is then the set of them.
#
# Measured on the campaign editor (2026-12-07, lane OC): the survivors are a
# chaotic function of the array. Deleting one entry the image proves present
# leaves anywhere from 35 to 65 of 123 constraints met (the candidate itself
# meets 48), and a deletion near the array's start changes most groups while
# one at its end changes few. A survivor therefore does not point at the
# equal-key run or the module that is wrong; it agrees once the whole array
# is retail's. `--retail` is a check of that, `--edits` predicts the effect
# of a proposed array change, `--sensitivity` gives the null distribution an
# edit's score has to be read against.


def group_members(link: VerboseLink) -> list[tuple[list[tuple[str, str]], list[tuple[str, int] | None]]]:
    """Each fold group's verbose entries and the sections they name."""
    out = []
    for selected, replaced in link.groups:
        entries = [selected, *replaced]
        out.append((entries, [link.resolve(sym, mod) for sym, mod in entries]))
    return out


def retail_constraints(modules: Sequence[Module],
                       groups: Sequence[tuple[list[tuple[str, str]], list[tuple[str, int] | None]]],
                       addresses: dict[str, int], linked: set[str]) -> list[set[tuple[str, int]] | None]:
    """For each group, the members that can be retail's survivor (None when
    the image does not place the group). `addresses`: retail address per
    symbol; `linked`: symbols the candidate image contains."""
    kept = {s.ident for s in icf_array(modules)}
    folded = {m for _entries, members in groups for m in members if m}
    anchors: dict[str, list[tuple[int, int]]] = {}
    for module in modules:
        anchors[module.name] = [(s.index, addresses[s.symbol]) for s in module.sections
                                if s.ident in kept and s.ident not in folded and s.symbol in linked
                                and s.symbol in addresses]
    out: list[set[tuple[str, int]] | None] = []
    for entries, members in groups:
        address = next((addresses[sym] for sym, _mod in entries if sym in addresses), None)
        if address is None:
            out.append(None)
            continue
        hits: dict[tuple[int | None, int | None], set[tuple[str, int]]] = {}
        best: list[tuple[int, tuple[int | None, int | None]]] = []
        for member in members:
            if not member:
                continue
            known = anchors.get(member[0], [])
            before = [a for i, a in known if i < member[1]]
            after = [a for i, a in known if i > member[1]]
            lo = before[-1] if before else None
            hi = after[0] if after else None
            if (lo is None and hi is None) or (lo is not None and lo >= address) \
                    or (hi is not None and hi <= address):
                continue
            bracket = (lo, hi)
            hits.setdefault(bracket, set()).add(member)
            best.append((min(abs(address - x) for x in bracket if x is not None), bracket))
        if not best:
            out.append(None)
            continue
        out.append(hits[min(best)[1]])
    return out


def model_survivors(array: Sequence[IcfSection], groups, keys=None) -> list[tuple[str, int] | None]:
    """The model's survivor of each group for an array."""
    position = {s.ident: k for k, s in enumerate(sort_array(array, keys))}
    out = []
    for _entries, members in groups:
        present = [m for m in members if m in position]
        out.append(min(present, key=position.__getitem__) if present else None)
    return out


def agreement(survivors, constraints) -> tuple[int, int]:
    """(constraints met, constraints known)."""
    known = [(s, c) for s, c in zip(survivors, constraints) if c]
    return sum(s in c for s, c in known), len(known)


def apply_edits(array: list[IcfSection], edits: Iterable[str]) -> list[IcfSection]:
    """Edit lines: `drop MODULE INDEX` removes a section (and its associative
    children); `move MODULE INDEX AFTER` puts a section behind section AFTER
    of its module (0: first in the module). Tab-separated."""
    out = list(array)
    for line in edits:
        if not line.strip() or line.startswith("#"):
            continue
        op, module, index, *rest = line.rstrip("\n").split("\t")
        ident = (module, int(index))
        if op == "drop":
            out = [s for s in out if s.ident != ident
                   and not (s.module == module and s.selection == SELECT_ASSOCIATIVE and s.assoc == int(index))]
        elif op == "move":
            section = next(s for s in out if s.ident == ident)
            out.remove(section)
            after = int(rest[0])
            places = [k for k, s in enumerate(out) if s.module == module]
            if after == 0:
                at = places[0] if places else len(out)
            else:
                at = next(k for k, s in enumerate(out) if s.ident == (module, after)) + 1
            out.insert(at, section)
        else:
            raise ValueError(f"unknown edit {op!r}")
    return out


def read_addresses(path: Path) -> dict[str, int]:
    """Retail function addresses from the model's symbol_names.csv."""
    out: dict[str, int] = {}
    for line in Path(path).read_text(errors="replace").splitlines():
        if line.startswith("#") or line.startswith("rva,"):
            continue
        fields = line.split(",")
        if len(fields) > 4 and fields[4] == "func":
            out.setdefault(fields[1], int(fields[0], 16))
    return out


def read_linked(map_path: Path) -> set[str]:
    """The function symbols a link map places in .text."""
    out = set()
    for line in Path(map_path).read_text(errors="replace").splitlines():
        hit = re.match(r"\s*0001:[0-9a-f]+\s+(\S+)\s+[0-9a-f]+\s+f\b", line)
        if hit:
            out.add(hit.group(1))
    return out


def relink(out: Path) -> Path:
    """A verbose relink of the selected image's candidate into `out`'s folder
    (the candidate itself is not touched). Returns the log path."""
    out.parent.mkdir(parents=True, exist_ok=True)
    subprocess.run([sys.executable, "-m", "homm3.build.link", "--out", str(out), "--", "/VERBOSE"],
                   check=True, env={**os.environ, "PYTHONDONTWRITEBYTECODE": "1"})
    return out.with_suffix(".link.log")


def main(argv: list[str] | None = None) -> int:
    from homm3.core.common import HOMM3_DIR
    from homm3.core.images import path as image_path
    ap = argparse.ArgumentParser(prog="homm3 verify icf-survivors", description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--log", type=Path, help="a /VERBOSE link log (its .objs.rsp beside it)")
    ap.add_argument("--rsp", type=Path, help="the link's response file")
    ap.add_argument("--relink", action="store_true",
                    help="relink the candidate with /VERBOSE into build/<image>/exe/icf first")
    ap.add_argument("--override", type=Path, help="keys to use instead (module, section, size, relocs)")
    ap.add_argument("--groups", action="store_true", help="list every group")
    ap.add_argument("--retail", action="store_true",
                    help="check the model's survivors against the ones the retail image places")
    ap.add_argument("--edits", type=Path, help="array edits to try (drop/move lines) with --retail")
    ap.add_argument("--sensitivity", type=int, metavar="N",
                    help="with --retail: the constraints met after each of N random single deletions "
                         "of sections the candidate image links (the null distribution)")
    args = ap.parse_args(argv)
    if args.relink:
        args.log = relink(HOMM3_DIR / image_path("build/exe") / "icf" / "ICF.EXE")
    if args.log is None:
        ap.error("--log or --relink")
    rsp = args.rsp or args.log.with_name(args.log.name.replace(".link.log", ".objs.rsp"))
    link = VerboseLink.read(args.log, rsp)
    array = link.array()
    keys = read_keys(args.override) if args.override else None
    results = check(link, keys)
    agree = sum(r.agrees for r in results)
    unresolved = sum(not r.resolved for r in results)
    print(f"[icf] {len(link.modules)} modules, {len(array)} array entries, "
          f"{len(results)} fold groups: {agree} agree with the model, "
          f"{len(results) - agree - unresolved} differ, {unresolved} unresolved names")
    for r in results:
        if args.groups or not r.agrees:
            state = "ok" if r.agrees else ("unresolved" if not r.resolved else "DIFFERS")
            print(f"  {state:10} {r.selected[0]} ({r.selected[1]}) positions {r.positions}")
    if args.retail:
        groups = group_members(link)
        addresses = read_addresses(HOMM3_DIR / image_path("build/gen") / "symbol_names.csv")
        linked = read_linked(args.log.with_suffix("").with_suffix(".map"))
        constraints = retail_constraints(link.modules, groups, addresses, linked)
        met, known = agreement(model_survivors(array, groups, keys), constraints)
        print(f"[icf] retail places {known} of {len(groups)} groups; the model meets {met}")
        if args.edits:
            edited = apply_edits(array, Path(args.edits).read_text().splitlines())
            met2, _ = agreement(model_survivors(edited, groups, keys), constraints)
            print(f"[icf] with {args.edits}: {met2} of {known}")
        if args.sensitivity:
            import random
            rng = random.Random(1)
            pool = [s for s in array if s.symbol in linked]
            scores = []
            for _ in range(args.sensitivity):
                gone = rng.choice(pool).ident
                scores.append(agreement(model_survivors([s for s in array if s.ident != gone], groups, keys),
                                        constraints)[0])
            scores.sort()
            print(f"[icf] null distribution over {len(scores)} deletions: min {scores[0]}, "
                  f"median {scores[len(scores) // 2]}, max {scores[-1]}")
    return 0 if agree + unresolved == len(results) else 1


if __name__ == "__main__":
    raise SystemExit(main())

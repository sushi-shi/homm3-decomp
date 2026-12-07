"""homm3.verify.bss_order - the order VC6 gives uninitialized data, and retail's.

    homm3 verify bss-order                  # summary for the selected image
    homm3 verify bss-order --unit tradpost  # one object: candidate and retail order
    homm3 verify bss-order --model          # every object against the compiler model

The rules were recovered from the pinned toolchain (C1XX.DLL 12.00.8472,
C1.DLL, LINK.EXE 6.00.8447) and are written up with their evidence in
docs/vc6/data-layout.md ("Uninitialized data: the front end's symbol
tables") and docs/reference/link-layout.md ("Uninitialized data in the
link"). In short:

* Within one object the front end emits the objects defined without an
  initializer (or with a dynamic one) by walking its symbol tables, then
  the objects with an explicit all-zero initializer in definition order.
* The walk visits the file scope's table, 1,024 buckets in ascending order.
  An entry's bucket is the 16-bit check of its name modulo the table size;
  a bucket lists its entries most recently inserted first.
* A global-namespace variable or a file `static` is entered under its
  identifier, at its first declaration. A class's static data member, a
  function-local static and a guard (`$S<n>`) are entered under their
  decorated name (without the COFF underscore). A named or anonymous
  namespace is one entry (its name; `?%<path><number>` for an anonymous
  one) whose members sit in its own 256-bucket table, walked in place.
* The check is the front end's identifier hash folded to 16 bits:
  h = (h >> 4) + 4 * h + c over the name's bytes, check = (h >> 16) ^ (h & 0xffff).
* LINK concatenates each object's `.bss` contributions in link order, each on
  its section alignment; a COMDAT `.bss` (statics of inline and template
  functions) goes with the first object that brings it. COMMON symbols (C
  tentative definitions, VC6 template static data members) follow every
  contribution, in reverse order of the object symbol that first made each
  one COMMON, each sized by its largest declaration and aligned to the
  smaller of 32 and the size rounded up to a power of two.

`--model` checks the first part against every compiled object: each
section's symbols must split into a run that is non-decreasing in the
walk's key and a remainder (the explicit zeros). `--unit` lists an object's
symbols in candidate order with their keys and retail addresses (from DATA
claims and from the references of placed, byte-identical code, the same
placement `homm3 verify link-diff` makes); a symbol retail orders
differently from its key shows the bucket interval its original name
must hash into.
"""
from __future__ import annotations

import argparse
import re
import sys
from collections import Counter, defaultdict
from dataclasses import dataclass
from pathlib import Path

#: Buckets of the file scope's table and of a namespace's table.
FILE_BUCKETS = 1024
NAMESPACE_BUCKETS = 256
#: Statics the library headers declare `static` inside namespace `std`:
#: VC6 gives a variable of internal linkage its plain name, so the COFF
#: symbol does not show the namespace that holds its table entry.
NAMESPACED_STATICS = {"_Ios_init": "std", "_Wios_init": "std"}
#: Named namespaces of the sources (a qualifier of a class's static member
#: that is one of these, or an anonymous `?%` one, is the class's namespace).
KNOWN_NAMESPACES = {"std"}


def name_hash(name: str) -> int:
    """The front end's identifier hash (C1XX 0x10401213, the lexer's
    identifier scan at 0x1040d7ab): h = (h >> 4) + 4 * h + c, 32 bits."""
    h = 0
    for c in name.encode("latin-1"):
        h = ((h >> 4) + h * 4 + c) & 0xFFFFFFFF
    return h


def name_check(name: str) -> int:
    """The 16-bit check a name-table entry keeps (C1XX 0x10401213 stores it
    in the entry's +8 word): the hash's halves exclusive-or'ed."""
    h = name_hash(name)
    return (h >> 16) ^ (h & 0xFFFF)


def bucket(name: str, buckets: int = FILE_BUCKETS) -> int:
    return name_check(name) % buckets


_DECORATED = re.compile(r"\?((?:\$[^@]+)|[^@?]+)@((?:[^@]+@)*)@([0-9])")


@dataclass(frozen=True)
class Key:
    """Where the walk meets a symbol: (bucket, table name) from the file
    scope's table down through each enclosing namespace."""
    path: tuple[tuple[int, str], ...]

    @property
    def top(self) -> int:
        return self.path[0][0]

    def sort_key(self) -> tuple[int, ...]:
        return tuple(b for b, _n in self.path)

    def __str__(self) -> str:
        return "/".join(f"{b}:{n[:24]}" for b, n in self.path)


def _namespace_path(spaces: list[str]) -> list[tuple[int, str]]:
    """The entries of nested namespaces, outermost first: the outermost in
    the file scope's table, each further one in its parent's."""
    path = [(bucket(spaces[0]), spaces[0])]
    path += [(bucket(s, NAMESPACE_BUCKETS), s) for s in spaces[1:]]
    return path


def _is_namespace(qualifier: str) -> bool:
    return qualifier.startswith("?%") or qualifier in KNOWN_NAMESPACES


def key(symbol: str, namespace: str | None = None) -> Key | None:
    """The walk position of the object a COFF symbol names, None for what
    the walk does not emit (string literals). `namespace` places a symbol
    of internal linkage, whose COFF name is plain, in that namespace's
    table (the decorated name of anything else says where it is)."""
    if symbol.startswith("??_C@"):
        return None
    if symbol.startswith("_?"):          # function-local static or guard:
        return Key(((bucket(symbol[1:]), symbol[1:]),))  # always the file scope's
    if symbol.startswith("?"):
        m = _DECORATED.match(symbol)
        if m is None:
            return Key(((bucket(symbol), symbol),))
        ident, quals, storage = m.groups()
        qualifiers = quals.rstrip("@").split("@") if quals else []
        if storage in "012":              # a class's static data member: its
            spaces = [q for q in qualifiers[1:] if _is_namespace(q)][::-1]
            if not spaces:                # decorated name, in the table of the
                return Key(((bucket(symbol), symbol),))  # class's namespace
            return Key(tuple(_namespace_path(spaces))
                       + ((bucket(symbol, NAMESPACE_BUCKETS), symbol),))
        if not qualifiers:
            return Key(((bucket(ident), ident),))
        return Key(tuple(_namespace_path(qualifiers[::-1]))
                   + ((bucket(ident, NAMESPACE_BUCKETS), ident),))
    plain = symbol[1:] if symbol.startswith("_") else symbol
    if not re.fullmatch(r"\$S\d+", plain):   # a C++ temporary is `$S<n>` itself;
        plain = re.sub(r"\$S\d+$", "", plain)   # C1's spelling of a C file static
    space = namespace or NAMESPACED_STATICS.get(plain)
    if space:
        return Key(((bucket(space), space), (bucket(plain, NAMESPACE_BUCKETS), plain)))
    return Key(((bucket(plain), plain),))


def namespaces_of(symbols: list[str]) -> list[str]:
    """The anonymous namespaces an object's decorated names show: a plain
    (internal) symbol may sit in one of their tables."""
    found = []
    for symbol in symbols:
        for m in re.finditer(r"@(\?%[^@]+)@", symbol):
            if m.group(1) not in found:
                found.append(m.group(1))
    return found


def hash_run(symbols: list[str]) -> int:
    """How many leading symbols (in address order) follow the walk: the
    length of the longest prefix whose keys never decrease. A plain symbol
    takes the smallest of its possible keys (file scope, or a member of
    one of the object's anonymous namespaces) that keeps the order."""
    spaces = namespaces_of(symbols)
    n = 0
    previous = None
    for symbol in symbols:
        options = [key(symbol)]
        if options[0] is not None and not symbol.startswith("?"):
            options += [key(symbol, space) for space in spaces]
        fits = sorted(k.sort_key() for k in options
                      if k is not None and (previous is None or k.sort_key() >= previous))
        if not fits:
            break
        previous = fits[0]
        n += 1
    return n


def plain_namespaces(symbols: list[str]) -> dict[str, str]:
    """{plain symbol: the anonymous namespace whose table holds it} for one
    object's uninitialized symbols in the object's own (offset) order.

    A static of internal linkage keeps its plain COFF name, so the name does
    not say whether the walk met it at file scope or inside one of the
    object's anonymous namespaces (TownTypeTraits's `kCastleGenerator1Traits`
    .. are statics of its namespace). The compiler's own order decides: of
    the assignments of each plain symbol to file scope or a namespace, take
    one under which the longest run of the object's symbols follows the walk
    (a symbol that fits either way stays at file scope). The order of an
    object read with a precompiled header is no walk and decides nothing."""
    spaces = namespaces_of(symbols)
    if not spaces:
        return {}
    options: list[list[tuple[str | None, tuple]]] = []
    for symbol in symbols:
        k = key(symbol)
        row = [(None, k.sort_key())] if k is not None else []
        if k is not None and not symbol.startswith("?"):
            row += [(space, key(symbol, space).sort_key()) for space in spaces]
        options.append(row)
    # best[i][c]: the longest walk run ending in symbol i under its option c
    best: list[list[tuple[int, int, int]]] = []
    for i, row in enumerate(options):
        here = []
        for c, (_space, k) in enumerate(row):
            length, back = 1, (-1, -1)
            for j in range(i):
                for d, (_s, kj) in enumerate(options[j]):
                    if kj <= k and best[j][d][0] + 1 > length:
                        length, back = best[j][d][0] + 1, (j, d)
            here.append((length, *back))
        best.append(here)
    end = max(((best[i][c][0], -c, i, c) for i in range(len(options))
               for c in range(len(options[i]))), default=None)
    out: dict[str, str] = {}
    i, c = (end[2], end[3]) if end else (-1, -1)
    while i >= 0:
        space = options[i][c][0]
        if space is not None:
            out[symbols[i]] = space
        _n, i, c = best[i][c]
    return out


def object_key(symbol: str, spaces: dict[str, str]) -> Key | None:
    """`key` for a symbol of an object whose plain statics' namespaces
    `plain_namespaces` resolved."""
    return key(symbol, spaces.get(symbol))


# --------------------------------------------------------------------- LINK

def common_alignment(size: int) -> int:
    """LINK's placement of a COMMON symbol: the size rounded up to a power of
    two, at most 32 (measured on LINK 6.00.8447)."""
    align = 1
    while align < size and align < 32:
        align *= 2
    return align


def common_layout(objects: list[list[tuple[str, int]]], start: int,
                  groups_of: list[int] | None = None, kept=None) -> dict[str, int]:
    """Addresses LINK gives COMMON symbols. `objects` lists, per object in
    load order, its COMMON symbols as (name, size) in symbol-table order;
    `groups_of` gives each object's input group (0 for the objects named on
    the command line, then one per library in the order LINK first pulled
    a member of it; default: one group). Each group is allocated in reverse
    order of the symbol that first made each name COMMON, groups in order.
    A name `kept` does not hold (/OPT:REF dropped it) takes no room."""
    sizes: dict[str, int] = {}
    count = 1 + max(groups_of or [0])
    groups: list[list[str]] = [[] for _ in range(count)]
    for index, symbols in enumerate(objects):
        group = groups[groups_of[index] if groups_of else 0]
        for name, size in symbols:
            if name not in sizes:
                group.append(name)
            sizes[name] = max(sizes.get(name, 0), size)
    at, out = start, {}
    for group in groups:
        for name in reversed(group):
            if kept is not None and name not in kept:
                continue
            align = common_alignment(sizes[name])
            at = (at + align - 1) // align * align
            out[name] = at
            at += sizes[name]
    return out


def section_alignment(characteristics: int) -> int:
    """The alignment a COFF section asks for (IMAGE_SCN_ALIGN_*)."""
    code = (characteristics >> 20) & 0xF
    return 1 << (code - 1) if code else 16


def check_link(contribs: dict) -> tuple[int, int, list[str]]:
    """Replay LINK's `.bss` layout over the candidate's contributions: objects
    in the order they appear, each object's uninitialized sections in
    section-table order on their alignment, then the COMMON symbols
    (`common_layout`, objects in load order). Returns (contributions and
    COMMON symbols checked, those not where the replay puts them, lines)."""
    linked = [c for c in contribs.values() if c.candidate is not None]
    bss = sorted((c for c in linked if c.uninitialized and c.obj is not None),
                 key=lambda c: c.candidate)
    if not bss:
        return 0, 0, []
    objects: list[str] = []
    for c in bss:
        if c.tag not in objects:
            objects.append(c.tag)
    by_object = defaultdict(list)
    for c in bss:
        by_object[c.tag].append(c)
    at = bss[0].candidate
    checked = wrong = 0
    lines = []
    for tag in objects:
        for c in sorted(by_object[tag], key=lambda c: c.section.index):
            align = section_alignment(c.section.characteristics)
            at = (at + align - 1) // align * align
            checked += 1
            if c.candidate != at:
                wrong += 1
                lines.append(f"{tag} {c.section.name}#{c.section.index}: at {c.candidate:#x}, "
                             f"the replay puts it at {at:#x}")
                at = c.candidate
            at += c.size
    commons = {c.name: c for c in linked if c.obj is None and c.uninitialized}
    if commons:
        first: dict[str, int] = {}
        for c in linked:
            if c.obj is not None:
                first[c.tag] = min(first.get(c.tag, c.candidate), c.candidate)
        tags = sorted(first, key=lambda t: (":" in t, first[t]))   # objects, then members
        libraries: list[str] = []
        for tag in tags:
            if ":" in tag and tag.split(":")[0] not in libraries:
                libraries.append(tag.split(":")[0])
        groups_of = [1 + libraries.index(t.split(":")[0]) if ":" in t else 0 for t in tags]
        obj_of = {c.tag: c.obj for c in linked if c.obj is not None}
        lists = []
        for tag in tags:
            lists.append([(s.name, s.value) for _i, s in sorted(obj_of[tag].symbols.items())
                          if s.section == 0 and s.storage_class == 2 and s.value > 0])
        layout = common_layout(lists, at, groups_of, set(commons))
        for name, c in sorted(commons.items(), key=lambda kv: kv[1].candidate):
            checked += 1
            if layout.get(name) != c.candidate:
                wrong += 1
                lines.append(f"COMMON {name}: at {c.candidate:#x}, the replay puts it at "
                             f"{layout.get(name, 0):#x}")
    return checked, wrong, lines


# ------------------------------------------------------------- retail match

def misplaced(slots: list) -> tuple[int, int, list[str]]:
    """(placed symbols, misplaced symbols, one line per section with any).

    A section's symbols are where retail has them when each one's retail
    address minus its offset in the section is the same: the section's
    base. The base most of them agree on is the section's; the others are
    misplaced (another order, size, gap, or another object's symbol).
    COMMON symbols have no section and are not counted here."""
    by: dict[int, list] = defaultdict(list)
    for slot in slots:
        if slot.retail is not None and slot.owner.obj is not None:
            by[id(slot.owner)].append(slot)
    placed = wrong = 0
    lines = []
    for owned in by.values():
        bases = Counter(s.retail - s.offset for s in owned)
        base, _n = max(bases.items(), key=lambda kv: (kv[1], -kv[0]))
        off = sorted((s for s in owned if s.retail - s.offset != base), key=lambda s: s.offset)
        placed += len(owned)
        wrong += len(off)
        if off:
            owner = owned[0].owner
            lines.append(f"{owner.tag} {owner.section.name}#{owner.section.index} "
                         f"({owner.size} B): {len(off)} of {len(owned)} symbol(s) away from "
                         f"their offset, e.g. " + ", ".join(
                             f"{s.name} +{s.offset:#x} -> +{s.retail - base:#x}" for s in off[:3]))
    return placed, wrong, lines


# --------------------------------------------------------------------- CLI

def precompiled_readers() -> set[str]:
    """Units of the selected image that read a precompiled header (`/Yu`):
    after a `/Yu` load the walk is gone, and the order is the reverse of
    insertion, the precompiled part's symbols first (docs/vc6/data-layout.md)."""
    from homm3 import manifest
    profiles = manifest.flag_profiles()
    out = set()
    for unit in manifest.units():
        flags = profiles.get(unit.get("flags", ""), [])
        if any(f.startswith("/Yu") for f in flags):
            out.add(unit["unit"])
    return out


def check_model(objs_dir: Path) -> int:
    """Every compiled object's `.bss` sections against the walk."""
    from homm3.core.coff import Coff
    total = agree = 0
    readers = precompiled_readers()
    skipped = 0
    for path in sorted(objs_dir.glob("*.obj")):
        if path.stem in readers:
            skipped += 1
            continue
        coff = Coff(path)
        sections = defaultdict(list)
        names = _section_names(path)
        for name, value, section, storage in coff.symbols:
            if section >= 1 and names[section - 1] == ".bss" and storage in (2, 3) \
                    and not name.startswith("."):
                sections[section].append((value, name))
        for index, rows in sections.items():
            symbols = [n for _v, n in sorted(rows)]
            if len(symbols) < 2:
                continue
            total += 1
            run = hash_run(symbols)
            if run == len(symbols):
                agree += 1
                continue
            print(f"{path.name} .bss#{index}: walk order for {run} of {len(symbols)}; "
                  f"then {', '.join(symbols[run:run + 4])}"
                  f"{' ...' if len(symbols) > run + 4 else ''}")
    print(f"[bss-order] {agree} of {total} .bss sections follow the walk entirely; "
          f"the rest end in symbols outside it (explicit zeros, or what the model misses)"
          + (f"; {skipped} object(s) read a precompiled header (/Yu): reverse insertion order, "
             f"which the object alone cannot check" if skipped else ""))
    return 0


def _section_names(path: Path) -> list[str]:
    import struct
    data = path.read_bytes()
    _m, count, _t, _p, _n, optional, _c = struct.unpack_from("<HHIIIHH", data, 0)
    return [data[20 + optional + 40 * i:20 + optional + 40 * i + 8].rstrip(b"\0").decode("latin-1")
            for i in range(count)]


def _slots():
    """The candidate's uninitialized slots with their retail identities, as
    `homm3 verify link-diff` places them."""
    from homm3.verify import link_diff as L
    from homm3.core import common
    from homm3.core.images import path as image_path
    from homm3.build.link import retail_line
    from homm3.core.cc_wrap import msvc_dir
    candidate_path = L.CANDIDATE
    if not candidate_path.is_file():
        raise SystemExit(f"[bss-order] no candidate at {candidate_path}; run `homm3 link`")
    view, _findings = L.link_view(bytes(common.load_image()[0].data), L.read_edits())
    expected = L.Pe.read(view)
    candidate = L.Pe.read(candidate_path.read_bytes())
    symbols = L.read_map(candidate_path.with_suffix(".map"))
    line = retail_line()
    lib_dirs = [candidate_path.parent, *[L.ROOT / f for f in (line.libpaths if line else ())],
                msvc_dir() / "lib"]
    identities = L.Identities(lib_dirs)
    contribs = L.contributions(symbols, identities, L.ROOT / image_path("build/objdiff/base"),
                               lib_dirs)
    L.import_thunks(contribs, symbols, identities, candidate)
    L.place_candidate(contribs, candidate)
    L.pair_initializers(contribs, symbols, identities, expected, candidate)
    L.place_handlers(contribs, expected, candidate)
    L.place_cleanups(contribs, expected, candidate)
    L.propagate(contribs, expected, candidate)
    L.place_literals(contribs, expected, candidate)
    while L.place_referenced(contribs, expected, candidate) \
            + L.place_siblings(contribs, expected, candidate, identities.runtime_libraries) \
            + L.place_between(contribs, expected, candidate):
        L.propagate(contribs, expected, candidate)
    L.unpaired_initializers(contribs, symbols, identities, expected, candidate)
    _n, _details, slots = L.place_uninitialized(contribs, expected, candidate, identities)
    return slots, expected.base, contribs


def _section_bases(slots) -> dict[int, int]:
    """{id(owner): the retail base most of a section's symbols agree on}."""
    bases: dict[int, Counter] = defaultdict(Counter)
    for slot in slots:
        if slot.retail is not None and slot.owner.obj is not None:
            bases[id(slot.owner)][slot.retail - slot.offset] += 1
    return {owner: max(c.items(), key=lambda kv: (kv[1], -kv[0]))[0]
            for owner, c in bases.items()}


def _longest_walk(keys: list[tuple]) -> set[int]:
    """Indices of a longest non-decreasing subsequence of `keys`."""
    import bisect
    tails: list[tuple] = []
    tail_index: list[int] = []
    parent = [-1] * len(keys)
    for i, k in enumerate(keys):
        j = bisect.bisect_right(tails, k)
        if j == len(tails):
            tails.append(k)
            tail_index.append(i)
        else:
            tails[j] = k
            tail_index[j] = i
        parent[i] = tail_index[j - 1] if j else -1
    out, i = set(), tail_index[-1] if tail_index else -1
    while i >= 0:
        out.add(i)
        i = parent[i]
    return out


def describe_unit(slots, base: int, unit: str) -> None:
    """One object's uninitialized sections: each symbol in candidate order
    with its walk key and retail address; then, in retail order, which
    symbols follow the walk (a longest non-decreasing run of keys) and,
    for the others, the bucket interval between the walk symbols around
    them that an original name would have to hash into, or the object
    whose retail run holds a symbol defined here."""
    bases = _section_bases(slots)
    spans = sorted((bases[id(s.owner)], bases[id(s.owner)] + s.owner.size, s.owner.tag)
                   for s in slots if s.owner.obj is not None and id(s.owner) in bases)
    owned = defaultdict(list)
    for slot in slots:
        if slot.owner.obj is not None and slot.owner.tag.split(":")[-1].removesuffix(".obj") == unit:
            owned[id(slot.owner)].append(slot)
    if not owned:
        print(f"[bss-order] no uninitialized section of {unit} in the candidate")
        return
    for group in owned.values():
        group.sort(key=lambda s: s.offset)
        spaces = {} if unit in precompiled_readers() else \
            plain_namespaces([s.name for s in group if s.name])
        owner = group[0].owner
        home = bases.get(id(owner))
        print(f"{owner.tag} {owner.section.name}#{owner.section.index} ({owner.size} B)"
              + (f", retail base {home + base:#x}" if home is not None else ""))
        for s in group:
            k = object_key(s.name, spaces) if s.name else None
            where = f"{s.retail + base:#010x}" if s.retail is not None else "-" * 10
            print(f"  +{s.offset:#06x} {s.size:6d}  retail {where}  key {str(k) if k else '-':30.30s}"
                  f"  {s.name}")
        if home is None:
            continue
        inside = sorted((s for s in group if s.retail is not None
                         and home <= s.retail < home + owner.size and s.name
                         and object_key(s.name, spaces)),
                        key=lambda s: s.retail)
        keys = [object_key(s.name, spaces).sort_key() for s in inside]
        walk = _longest_walk(keys)
        anchors = [i for i in sorted(walk)]
        for i, s in enumerate(inside):
            if i in walk:
                continue
            before = max((j for j in anchors if j < i), default=None)
            after = min((j for j in anchors if j > i), default=None)
            lo = keys[before][0] if before is not None else 0
            hi = keys[after][0] if after is not None else FILE_BUCKETS - 1
            tail = after is None
            print(f"  ! {s.name} (+{s.retail - home:#x} in retail): key {keys[i][0]}, retail puts it "
                  f"between walk buckets {lo} and {hi}"
                  + (" (behind the walk: an explicit zero?)" if tail else ""))
        for s in group:
            if s.retail is None or home <= s.retail < home + owner.size:
                continue
            holder = next((tag for lo, hi, tag in spans if lo <= s.retail < hi), "no placed section")
            print(f"  ! {s.name}: retail {s.retail + base:#x} is in {holder}'s run")


def precompiled_verdicts(slots) -> list[tuple[str, int, int, int]]:
    """Per object section with four or more placed symbols: (object, placed,
    longest walk-ordered run, longest run in the candidate's own order) over
    retail's addresses. A `/Yu` candidate is in reverse insertion order, so
    a walk run longer than the candidate's says retail compiled the object
    without the precompiled header, and the reverse says it read one."""
    bases = _section_bases(slots)
    groups = defaultdict(list)
    for s in slots:
        if s.owner.obj is not None and s.retail is not None and s.name and key(s.name) \
                and id(s.owner) in bases:
            home = bases[id(s.owner)]
            if home - 0x40 <= s.retail < home + s.owner.size + 0x40:
                groups[id(s.owner)].append(s)
    out = []
    for group in groups.values():
        if len(group) < 4:
            continue
        group.sort(key=lambda s: s.retail)
        walk = len(_longest_walk([key(s.name).sort_key() for s in group]))
        own = len(_longest_walk([(s.offset,) for s in group]))
        out.append((group[0].owner.tag, len(group), walk, own))
    return sorted(out)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(prog="homm3 verify bss-order",
                                     description=__doc__.splitlines()[0])
    parser.add_argument("--model", action="store_true",
                        help="check every compiled object's .bss against the compiler model")
    parser.add_argument("--link", action="store_true",
                        help="replay LINK's .bss and COMMON layout over the candidate")
    parser.add_argument("--pch", action="store_true",
                        help="per object: does retail's .bss follow the walk or "
                             "insertion order (read a precompiled header)?")
    parser.add_argument("--unit", action="append", default=[],
                        help="list one object's uninitialized symbols (repeatable)")
    args = parser.parse_args(argv)
    from homm3.core.images import path as image_path
    from homm3.core.common import HOMM3_DIR
    if args.model:
        return check_model(HOMM3_DIR / image_path("build/objdiff/base"))
    slots, base, contribs = _slots()
    if args.link:
        checked, wrong, lines = check_link(contribs)
        for line in lines:
            print(f"  {line}")
        print(f"[bss-order] LINK replay: {checked - wrong} of {checked} uninitialized "
              f"contributions and COMMON symbols where the rules put them")
        return 0
    if args.pch:
        readers = precompiled_readers()
        for tag, placed, walk, own in precompiled_verdicts(slots):
            unit = tag.split(":")[-1].removesuffix(".obj")
            verdict = ("walk (no precompiled header)" if walk > own else
                       "insertion order (precompiled header)" if own > walk else "either")
            print(f"{'/Yu' if unit in readers else '   '} {tag:36s} {placed:5d} placed, "
                  f"walk {walk:5d}, candidate order {own:5d}: {verdict}")
        return 0
    if args.unit:
        for unit in args.unit:
            describe_unit(slots, base, unit)
        return 0
    placed, wrong, lines = misplaced(slots)
    for line in lines:
        print(f"  {line}")
    print(f"[bss-order] {wrong} of {placed} placed uninitialized symbols are away from "
          f"their retail offset in their section")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

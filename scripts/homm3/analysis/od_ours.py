"""homm3.analysis.od_ours - our /Od objects' functions on the /Od build's.

`homm3 odbuild compile` builds each game unit the way the /Od build's
objects were built, so a function whose source is right has the /Od
build's bytes. The pairing uses these steps, each feeding the next:

  identical  a body whose masked bytes are equal on both sides and unique
             on both sides pairs outright;
  site       two equal bodies have their relocated fields at the same
             offsets, so each call, function address and data reference of
             one names the other's: the callee pairs whatever its own
             bytes are (a body equal to a hundred template instances is
             told from them by who calls it), and so does each datum
             (`?gpGame@@3PAVgame@@A`, a vtable);
  vtable     a named vtable's slots pair in order;
  crt        file-local initializers register in .CRT$XCU order even if
             the compiler emitted their bodies in a different order.
             Retry after weak defaults and order supply more anchors.
  calls      a paired but differing body's call list, aligned with ours,
             names the callees in between when both sides have as many;
  order      in each unit, in the /Od build's link order, the functions
             between two paired ones pair in emission order by instruction
             similarity (frame slots numbered by first use, so a body whose
             locals were declared in another order still reads alike);
  weak-vtable a slot naming a weak external can identify its COFF default
             when two incremental linker jumps share the matching body.
  ilt        distinguish equal bodies by their incremental jumps and a
             matching reference between two independently eligible names.

A site where the two builds call different functions from equal bytes is
kept (`mismatches`) with what the difference rests on:

  distinct   the two callees' bodies differ, and each equals its own /Od
             body: the /Od build does call another function there;
  twin       the two callees have the same bytes, so only the other call
             sites' votes say which /Od body is which symbol; the note
             gives the votes and whether emission order agrees;
  one-body   our callee has no /Od body of its own: every site of it
             calls a body that an equal-bodied symbol of ours took, and
             no free /Od body with those bytes takes sites of the two.
             The /Od build has one function where our source has two names;
  unnamed    the /Od callee took no symbol of ours;
  extern     one of the two is a library function, without a body of ours.

Nothing in the /Od image names a function: the names are ours, so a pair
of equal bodies proves a shape, not a spelling. `twins` counts, for every
pair with equal bytes, how many functions on each side share them.

File-local symbols (`static` functions, the `_$E12` initializers) are named
`name@unit`: their plain names repeat between units.
"""
from __future__ import annotations

import bisect
import collections
from dataclasses import dataclass, field
from pathlib import Path
import re
import struct

from homm3.analysis import od_build as ob

u32 = ob.u32


# --------------------------------------------------------------------------
# Our side: the objects

@dataclass
class Unit:
    name: str
    functions: list = field(default_factory=list)       # ObjFunction, in emission order, keyed
    vtables: dict = field(default_factory=dict)         # vtable symbol -> slot symbols (keyed)
    statics: set = field(default_factory=set)
    weak: dict[str, str] = field(default_factory=dict)  # weak external -> COFF default
    initializers: list[str] = field(default_factory=list)


def keyed(unit: str, statics: set, symbol: str) -> str:
    """A symbol's pairing key: file-local names carry their unit."""
    return f"{symbol}@{unit}" if symbol in statics else symbol


def object_tables(path: Path) -> tuple[dict[str, list[str]], dict[str, str], list[str]]:
    """Vtable slots, weak external defaults and the ordered startup row."""
    d = Path(path).read_bytes()
    _m, nsec, _t, symptr, nsym, optsz, _c = struct.unpack_from("<HHIIIHH", d, 0)
    strtab = symptr + nsym * 18
    names, tables, weak = {}, [], {}
    i = 0
    while i < nsym:
        at = symptr + 18 * i
        raw = d[at:at + 8]
        if raw[:4] == b"\0\0\0\0":
            off = strtab + u32(raw, 4)
            name = d[off:d.find(b"\0", off)].decode("latin1")
        else:
            name = raw.rstrip(b"\0").decode("latin1")
        value, section, _typ, storage, naux = struct.unpack_from("<IhHBB", d, at + 8)
        names[i] = name
        if storage == 105 and naux:  # IMAGE_SYM_CLASS_WEAK_EXTERNAL, aux TagIndex
            weak[name] = u32(d, at + 18)
        if section > 0 and name.startswith("??_7"):
            tables.append((name, section, value))
        i += 1 + naux
    def pointers(section):
        at = 20 + optsz + 40 * (section - 1)
        size, raw, relocs = struct.unpack_from("<III", d, at + 16)
        nrel, = struct.unpack_from("<H", d, at + 32)
        slots = {}
        for k in range(nrel):
            va, index, typ = struct.unpack_from("<IIH", d, relocs + 10 * k)
            if typ == 0x06:
                slots[va] = names.get(index, "?")
        return size, raw, slots

    out = {}
    for name, section, value in tables:
        size, _, slots = pointers(section)
        row, k = [], value
        while k in slots and k < size:
            row.append(slots[k]); k += 4
        out[name] = row
    # Only use a complete array of DIR32 pointers with zero addends.
    sections = range(20 + optsz, 20 + optsz + 40 * nsec, 40)
    crt = [i for i, at in enumerate(sections, 1) if d[at:at + 8] == b".CRT$XCU"]
    initializers = []
    if len(crt) == 1:
        size, raw, slots = pointers(crt[0])
        if size % 4 == 0 and slots.keys() == set(range(0, size, 4)) and not any(d[raw:raw + size]):
            initializers = [slots[k] for k in range(0, size, 4)]
    return out, {name: names[index] for name, index in weak.items()}, initializers


def load_units(folder: Path) -> list[Unit]:
    units = []
    for path in sorted(Path(folder).glob("*.obj")):
        fs = ob.object_functions(path)
        unit = Unit(path.stem)
        # the object is compiled __cdecl, as the /Od build was; its symbols
        # are spoken of by their names in our /Gr build
        names = {}
        listed = path.with_suffix(".names")
        if listed.is_file():
            names = ob.convention_names(ob.object_symbols(path), listed.read_text().split("\n"))
        statics = {f.name for f in fs.values() if f.static}
        unit.statics = {names.get(s, s) for s in statics}
        key = lambda s: keyed(unit.name, unit.statics, names.get(s, s))
        for f in sorted(fs.values(), key=lambda f: f.order):
            f.unit = unit.name
            f.masked = f.masked.rstrip(b"\xcc")
            f.fixups = {k: key(s) for k, s in f.fixups.items()}
            f.calls = [key(s) for s in f.calls]
            f.refs = [key(s) for s in f.refs]
            f.name = key(f.name)
            unit.functions.append(f)
        tables, weak, initializers = object_tables(path)
        unit.vtables = {name: [key(s) for s in row] for name, row in tables.items()}
        unit.weak = {key(name): key(target) for name, target in weak.items()}
        unit.initializers = [key(s) for s in initializers]
        units.append(unit)
    return units


def object_anchors(units, pairs):
    """Median paired body address among functions only this unit defines."""
    copies = collections.Counter(f.name for u in units for f in u.functions)
    anchors = {}
    for unit in units:
        addresses = sorted(pairs[f.name] for f in unit.functions
                           if copies[f.name] == 1 and f.name in pairs)
        if addresses:
            anchors[unit.name] = addresses[len(addresses) // 2]
    return anchors


# --------------------------------------------------------------------------
# The /Od side

@dataclass
class OdBody:
    masked: bytes
    sites: dict            # offset -> ("c", function VA) | ("d", data VA)


def od_bodies(od, relocs: set[int]) -> dict[int, OdBody]:
    """Each /Od function's masked bytes and, by offset, what each masked
    field refers to: a function (through its thunk) or a datum."""
    import capstone
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    data = od.pe.data
    ordered = sorted(relocs)
    out = {}
    for va, f in od.functions.items():
        at = od.pe.offset(va)
        raw = data[at:at + f.size]
        code = bytearray(raw)
        sites = {}
        a = bisect.bisect_left(ordered, va); b = bisect.bisect_left(ordered, va + f.size)
        for r in ordered[a:b]:
            k = r - va
            target = u32(raw, k) if k + 4 <= len(raw) else 0
            code[k:k + 4] = bytes(4)
            if target in od.thunks or od.text_lo <= target < od.text_hi:
                sites[k] = ("c", od.resolve(target))
            else:
                sites[k] = ("d", target)
        for address, size, mnemonic, _ops in md.disasm_lite(bytes(raw), va):
            k = address - va
            if mnemonic in ("call", "jmp") and size == 5 and raw[k] in (0xE8, 0xE9):
                target = address + 5 + struct.unpack_from("<i", raw, k + 1)[0]
                if ob.relocated_branch(mnemonic, target, f):
                    code[k + 1:k + 5] = bytes(4)
                    sites[k + 1] = ("c", od.resolve(target))
        out[va] = OdBody(bytes(code), sites)
    return out


# --------------------------------------------------------------------------
# Similarity of two differing bodies

_LABELS = ("$", "__ehhandler$", "__unwindfunclet$", "__catch$", "__tryend$")
_SLOT = re.compile(r"\[ebp - (0x[0-9a-f]+|\d+)\]")
_BRANCH = re.compile(r"^(j\w+|loop\w*) (0x[0-9a-f]+|\d+)$")


def normal_tokens(code: bytes) -> list[str]:
    """Instructions with frame slots numbered by first use and branch
    targets dropped: what stays equal when locals are declared in another
    order or a statement is added."""
    import capstone
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    order: dict[str, str] = {}

    def slot(m):
        return f"[L{order.setdefault(m.group(1), len(order))}]"
    out = []
    for _a, _s, mn, ops in md.disasm_lite(code, 0):
        line = f"{mn} {ops}"
        if _BRANCH.match(line):
            line = mn
        out.append(_SLOT.sub(slot, line))
    return out


def similarity(a: list[str], b: list[str], floor: float = 0.0) -> float:
    import difflib
    if not a or not b:
        return 0.0
    m = difflib.SequenceMatcher(None, a, b, autojunk=False)
    if m.real_quick_ratio() < floor or m.quick_ratio() < floor:
        return 0.0
    return m.ratio()


# --------------------------------------------------------------------------
# The pairing

@dataclass
class Result:
    od_of: dict = field(default_factory=dict)        # our key -> /Od VA
    od_name: dict = field(default_factory=dict)      # /Od VA -> our key
    ratio: dict = field(default_factory=dict)        # 1.0: equal masked bytes; None: no body of ours
    method: dict = field(default_factory=dict)       # identical | site | vtable | calls | order | weak-vtable | crt | ilt
    unit: dict = field(default_factory=dict)         # the unit whose copy the pairing read
    data: dict = field(default_factory=dict)         # /Od data VA -> our symbol
    mismatches: list = field(default_factory=list)   # (caller, offset, our callee, /Od VA, kind, note)
    twins: dict = field(default_factory=dict)        # our key -> (ours, /Od functions) with its bytes, when not 1/1
    votes: dict = field(default_factory=dict)        # our key -> (sites naming its /Od body, sites in all)
    unmatched: dict = field(default_factory=dict)    # unit -> /Od functions in its range nothing took
    link_order: list = field(default_factory=list)   # units in the /Od build's link order


class Pairer:
    def __init__(self, units: list[Unit], od_starts: list[int], bodies: dict[int, OdBody],
                 od_calls: dict[int, list[int]], vtable_slots=None, thunk_counts=None,
                 data_pointers=None, jump_targets=()):
        self.units = units
        self.starts = od_starts
        self.bodies = bodies
        self.od_calls = od_calls
        self.vtable_slots = vtable_slots or (lambda va, n: [])
        self.thunk_counts = thunk_counts or {}
        self.data_pointers = data_pointers or {}
        self.jump_targets = jump_targets
        self.r = Result()
        self.ours: dict[str, object] = {}            # key -> ObjFunction, first unit wins
        self.definers = collections.defaultdict(list)
        for unit in units:
            for f in unit.functions:
                self.ours.setdefault(f.name, f)
                self.definers[f.name].append(unit.name)
        self._tokens: dict = {}
        self._scores: dict = {}      # (name, /Od VA) -> (floor asked, score)
        self.pending: list[str] = []                 # equal pairs whose sites were not read yet
        self.vtables = {}
        for unit in units:
            for name, row in unit.vtables.items():
                self.vtables.setdefault(name, row)
        self.named_vtables: set = set()

    # -- helpers
    def tokens(self, key) -> list[str]:
        if key not in self._tokens:
            code = self.ours[key].masked if isinstance(key, str) else self.bodies[key].masked
            self._tokens[key] = normal_tokens(code)
        return self._tokens[key]

    def score(self, name: str, o: int, floor: float = 0.0) -> float:
        f = self.ours[name]
        if f.masked == self.bodies[o].masked:
            return 1.0
        cached = self._scores.get((name, o))
        if cached is None or (cached[0] > floor and cached[1] == 0.0):
            value = round(min(similarity(self.tokens(name), self.tokens(o), floor), 0.999), 3)
            cached = self._scores[name, o] = (floor, value)
        return cached[1]

    def take(self, name: str, o: int, method: str) -> bool:
        r = self.r
        if name in r.od_of or o in r.od_name or o not in self.bodies:
            return False
        r.od_of[name] = o; r.od_name[o] = name; r.method[name] = method
        f = self.ours.get(name)
        if f is None:
            r.ratio[name] = None; r.unit[name] = ""
            return True
        r.ratio[name] = self.score(name, o)
        r.unit[name] = f.unit
        if r.ratio[name] == 1.0:
            self.pending.append(name)
        return True

    def release(self, name: str) -> None:
        r = self.r
        del r.od_name[r.od_of[name]]
        for table in (r.od_of, r.ratio, r.method, r.unit):
            del table[name]

    # -- identical
    def identical(self) -> None:
        by_hash = collections.defaultdict(list)
        for va, body in self.bodies.items():
            by_hash[body.masked].append(va)
        count = collections.Counter(f.masked for f in self.ours.values())
        for name, f in self.ours.items():
            hits = by_hash.get(f.masked, ())
            if len(hits) == 1 and count[f.masked] == 1 and len(f.masked) >= 8:
                self.take(name, hits[0], "identical")

    # -- site
    def read_sites(self, batch):
        r = self.r
        updated = {}
        for name in batch:
            f = self.ours[name]
            body = self.bodies[r.od_of[name]]
            for k, symbol in f.fixups.items():
                site = body.sites.get(k)
                if site is None:
                    continue
                kind, target = site
                if symbol.startswith(_LABELS):
                    continue          # a jump table's or handler's own label
                if kind == "d":
                    if not symbol.startswith(("$", "??_C@", "__real@")):
                        self.data_vote(symbol, target - f.addends.get(k, 0))
                    continue
                self.votes[symbol][target] += 1
                updated[symbol] = self.votes[symbol]
                self.rvotes[target][symbol] += 1
                self.where[symbol, target].append((name, k))
        return updated

    def sites(self, *, after_repair: bool = False) -> int:
        """Read the fields of every equal pair not read yet; take the
        callees the votes agree on. Returns how many pairs were added."""
        added = 0
        self.votes = getattr(self, "votes", collections.defaultdict(collections.Counter))
        self.rvotes = getattr(self, "rvotes", collections.defaultdict(collections.Counter))
        self.where = getattr(self, "where", collections.defaultdict(list))
        while True:
            batch, self.pending = self.pending, []
            updated = self.read_sites(batch)
            # A late weak slot can supply new evidence. Leave disputes
            # already resolved by repair() alone unless a new site votes.
            new = self.settle(updated if after_repair else self.votes, self.rvotes, "site")
            new += self.read_vtables()
            added += new
            if not new and not self.pending:
                return added

    def data_vote(self, symbol: str, target: int) -> None:
        votes = self.__dict__.setdefault("dvotes", collections.defaultdict(collections.Counter))
        votes[target][symbol] += 1
        self.r.data[target] = votes[target].most_common(1)[0][0]

    def settle(self, votes, rvotes, method: str, strict: bool = False, final: bool = False) -> int:
        """Pair each symbol with the /Od function its sites name. A body
        equal to ours is taken when no other of its callers' symbols has
        that body and more sites (two builds may call different functions
        of one shape from equal bytes). Otherwise most of the symbol's
        sites must name the function and most of the function's sites the
        symbol; a body unlike ours is then taken on two sites, or at last
        (`final`) on one: equal callers do name it, and nothing else
        claimed either side."""
        r = self.r
        new = 0
        equal = lambda s, t: s in self.ours and self.ours[s].masked == self.bodies[t].masked
        for symbol in sorted(votes, key=lambda s: -sum(votes[s].values())):
            if symbol in r.od_of:
                continue
            for target, n in votes[symbol].most_common():
                if target in r.od_name or target not in self.bodies or not equal(symbol, target):
                    continue
                rivals = [s for s, k in rvotes[target].items()
                          if s != symbol and s not in r.od_of and k >= n and equal(s, target)]
                if not rivals and not strict:
                    new += self.take(symbol, target, method)
                    break
            if symbol in r.od_of:
                continue
            (target, n), = votes[symbol].most_common(1)
            if target in r.od_name or target not in self.bodies:
                continue
            total = sum(votes[symbol].values())
            back = rvotes[target]
            if n * 5 < total * 3 or back[symbol] * 5 < sum(back.values()) * 3:
                continue
            if strict and (n != total or back[symbol] != sum(back.values())):
                continue
            f = self.ours.get(symbol)
            if f is not None and f.masked != self.bodies[target].masked and not final:
                floor = 0.0 if n >= 2 and not strict else 0.5
                if self.score(symbol, target) < max(floor, 0.3 if len(f.masked) < 60 else 0.0):
                    continue
            new += self.take(symbol, target, method)
        return new

    def read_vtables(self) -> int:
        new = 0
        for target, symbol in list(self.r.data.items()):
            if symbol in self.named_vtables or symbol not in self.vtables:
                continue
            self.named_vtables.add(symbol)
            row = self.vtables[symbol]
            for name, o in zip(row, self.vtable_slots(target, len(row))):
                if o is not None and name not in self.r.od_of and o not in self.r.od_name:
                    f = self.ours.get(name)
                    if f is None or f.masked == self.bodies[o].masked or self.score(name, o) >= 0.3:
                        new += self.take(name, o, "vtable")
        return new

    # -- calls
    def calls(self) -> int:
        """A differing pair's call lists, aligned: between two calls both
        name alike, as many unnamed /Od calls as unpaired calls of ours pair
        in order when every such vote agrees."""
        r = self.r
        votes = collections.defaultdict(collections.Counter)
        rvotes = collections.defaultdict(collections.Counter)
        for name, o in r.od_of.items():
            f = self.ours.get(name)
            if f is None or r.ratio[name] == 1.0:
                continue
            calls = self.od_calls.get(o, [])
            theirs = [r.od_name.get(x, x) for x in calls]
            mine = f.calls
            anchors = [(-1, -1)] + ob._lcs(theirs, mine) + [(len(theirs), len(mine))]
            for (i0, j0), (i1, j1) in zip(anchors, anchors[1:]):
                xs = [calls[i] for i in range(i0 + 1, i1) if calls[i] not in r.od_name]
                ns = [mine[j] for j in range(j0 + 1, j1) if mine[j] not in r.od_of]
                if xs and len(xs) == len(ns):
                    for x, n in zip(xs, ns):
                        votes[n][x] += 1; rvotes[x][n] += 1
        return self.settle(votes, rvotes, "calls", strict=True)

    # -- order
    def link_order(self) -> list[Unit]:
        """Units by where their own functions lie in the /Od image."""
        r = self.r
        place = {}
        for unit in self.units:
            at = sorted(r.od_of[f.name] for f in unit.functions
                        if f.name in r.od_of and len(self.definers[f.name]) == 1
                        and r.method[f.name] == "identical")
            if at:
                place[unit.name] = at[len(at) // 2]
        ordered = sorted((u for u in self.units if u.name in place), key=lambda u: place[u.name])
        r.link_order = [u.name for u in ordered]
        return ordered

    def order(self, floors: tuple[float, float] | None) -> int:
        """`floors`: the least similarity of a differing pair, for a body
        of 200 bytes or more and for a smaller one. With None, just
        refresh the unpaired ranges after resolving duplicate bodies."""
        r = self.r
        starts = self.starts
        new = 0
        home = {}
        ordered = self.link_order()
        for unit in ordered:
            for f in unit.functions:
                home.setdefault(f.name, unit.name)
        for unit in ordered:
            rows = [f for f in unit.functions if home[f.name] == unit.name]
            anchors = [(i, r.od_of[f.name]) for i, f in enumerate(rows) if f.name in r.od_of]
            mono = _rising(anchors)
            if not mono:
                continue
            lo_i = bisect.bisect_left(starts, mono[0][1]); hi_i = bisect.bisect_left(starts, mono[-1][1])
            bounds = [(-1, starts[max(0, lo_i - mono[0][0] - 2)] - 1)] + mono + \
                [(len(rows), starts[min(len(starts) - 1, hi_i + (len(rows) - mono[-1][0]) + 2)] + 1)]
            leftover = []
            for (i0, v0), (i1, v1) in zip(bounds, bounds[1:]):
                a = bisect.bisect_right(starts, v0); b = bisect.bisect_left(starts, v1)
                os_ = [va for va in starts[a:b] if va not in r.od_name]
                cs = [f for f in rows[i0 + 1:i1] if f.name not in r.od_of]
                if not os_:
                    continue
                if cs and floors is not None:
                    for f, o in self.align(cs, os_, floors):
                        new += self.take(f.name, o, "order")
                leftover += [va for va in os_ if va not in r.od_name]
            r.unmatched[unit.name] = leftover
        return new

    def align(self, cs: list, os_: list[int], floors: tuple[float, float]) -> list[tuple[object, int]]:
        """Pair a gap's functions in order. Equal bodies pair only when the
        gap holds as many of them on both sides: one of several equal
        template instances is told by its callers (sites), not by a guess."""
        n, m = len(cs), len(os_)
        mine = collections.Counter(f.masked for f in cs)
        theirs = collections.Counter(self.bodies[o].masked for o in os_)
        score = [[0.0] * m for _ in range(n)]
        for i, f in enumerate(cs):
            size = len(f.masked)
            floor = floors[0] if size >= 200 else floors[1]
            twin = f.masked in theirs
            for j, o in enumerate(os_):
                other = self.bodies[o].masked
                if twin:
                    if f.masked == other and mine[f.masked] == theirs[other]:
                        score[i][j] = 1.0
                elif other not in mine and min(size, len(other)) * 3 >= max(size, len(other)):
                    s = self.score(f.name, o, floor)
                    score[i][j] = s if s >= floor else 0.0
        dp = [[0.0] * (m + 1) for _ in range(n + 1)]
        for i in range(n - 1, -1, -1):
            for j in range(m - 1, -1, -1):
                best = max(dp[i + 1][j], dp[i][j + 1])
                if score[i][j]:
                    best = max(best, dp[i + 1][j + 1] + score[i][j])
                dp[i][j] = best
        out, i, j = [], 0, 0
        while i < n and j < m:
            if score[i][j] and dp[i][j] == dp[i + 1][j + 1] + score[i][j]:
                out.append((cs[i], os_[j])); i += 1; j += 1
            elif dp[i][j] == dp[i + 1][j]:
                i += 1
            else:
                j += 1
        return out

    def repair(self) -> int:
        """Votes arrive as pairs do, so an early pair may hold an /Od
        function that the sites give to another symbol: one whose bytes
        equal the function's while the holder's do not (the holder goes
        back to unpaired), or an equal-bodied one with more sites."""
        r = self.r
        moved = 0
        for target, back in self.rvotes.items():
            held = r.od_name.get(target)
            if held is None or held not in self.ours or r.method.get(held) == "identical":
                continue
            body = self.bodies[target].masked
            equal = [(k, s) for s, k in back.items()
                     if s != held and s in self.ours and self.ours[s].masked == body]
            if not equal:
                continue
            rivals = [(k, s) for k, s in equal if s not in r.od_of]
            if r.ratio.get(held) == 1.0:
                if not rivals or max(rivals)[0] <= back.get(held, 0):
                    continue
            elif r.method.get(held) not in ("calls", "order"):
                continue
            self.release(held)
            moved += 1
            if rivals:
                self.take(max(rivals)[1], target, "site")
        return moved

    def weak_vtables(self) -> None:
        """Resolve a weak slot only after aligning real definitions. VC6
        gives a vector deleting destructor a jump even where it falls back
        to the scalar destructor. The slot proves the alias's destination,
        but the alias itself has no position in object emission order."""
        defaults = collections.defaultdict(set)
        for unit in self.units:
            for name, target in unit.weak.items():
                defaults[name].add(target)
        r = self.r
        for name, targets in defaults.items():
            if (name in self.ours or len(targets) != 1 or r.method.get(name) != "vtable"
                    or self.votes.get(name)):
                continue
            target, = targets
            va = r.od_of[name]
            if (target not in self.ours or target in r.od_of or self.thunk_counts.get(va) != 2
                    or self.ours[target].masked != self.bodies[va].masked):
                continue
            self.release(name)
            self.take(target, va, "weak-vtable")

    def initializer_agrees(self, name: str, va: int) -> bool:
        """A registration and every already identified callee must agree
        in both directions. Never displace a pair to make a row fit."""
        r = self.r
        if r.od_of.get(name, va) != va or r.od_name.get(va, name) != name:
            return False
        f, body = self.ours[name], self.bodies[va]
        if f.masked != body.masked:
            return False
        for offset, symbol in f.fixups.items():
            site = body.sites.get(offset)
            if site and site[0] == "c":
                target = site[1]
                if r.od_of.get(symbol, target) != target or r.od_name.get(target, symbol) != symbol:
                    return False
        return True

    def startup_tables(self) -> None:
        """Search relocated .data for whole .CRT$XCU contributions. Bound
        each by the surrounding objects' independently paired code. An
        object with no paired code needs a unique row anywhere in the
        remaining image. In particular, two free locale guards cannot be
        distinguished by their identical instructions."""
        if not self.data_pointers:
            return
        anchors = object_anchors(self.units, self.r.od_of)
        ordered = [0, *sorted(anchors.values()), 1 << 32]
        bounds = {mid: (lo, hi) for lo, mid, hi in zip(ordered, ordered[1:], ordered[2:])}
        by_body = collections.defaultdict(list)
        for site, va in self.data_pointers.items():
            by_body[self.bodies[va].masked].append(site)
        candidates = {}
        for unit in self.units:
            names = unit.initializers
            if (not names or all(s in self.r.od_of for s in names)
                    or len(set(names)) != len(names)
                    or any(s not in self.ours or not self.ours[s].static for s in names)):
                continue
            lo, hi = bounds.get(anchors.get(unit.name), (0, 1 << 32))
            rows = set()
            for base in by_body[self.ours[names[0]].masked]:
                row = tuple(self.data_pointers.get(base + 4 * i, 0) for i in range(len(names)))
                if (len(set(row)) == len(row) and all(lo < va < hi for va in row)
                        and all(self.initializer_agrees(s, va) for s, va in zip(names, row))):
                    rows.add(row)
            if rows:
                candidates[tuple(names)] = rows

        # A long row can contain a shorter one. Eliminate occupied bodies
        # in rounds so the result does not depend on object traversal order.
        while candidates:
            fixed = {names: next(iter(rows)) for names, rows in candidates.items() if len(rows) == 1}
            count = collections.Counter(va for row in fixed.values() for va in row)
            occupied = set()
            for names, row in fixed.items():
                if any(count[va] != 1 for va in row):
                    continue
                for name, va in zip(names, row):
                    self.take(name, va, "crt")
                occupied.update(row)
            if not occupied:
                break
            candidates = {names: {row for row in rows if occupied.isdisjoint(row)}
                          for names, rows in candidates.items() if names not in fixed}

    def incremental_pairs(self) -> None:
        """Resolve entire sets of twins together after the ordinary pairing.
        Earlier guesses must not influence the bucket calibration or change
        the sequence of order and startup passes in unrelated modules."""
        if not self.jump_targets:
            return
        from homm3.analysis import od_ilt
        r = self.r
        unique = {va: name for va, name in r.od_name.items() if r.method[name] == "identical"}
        changes = od_ilt.linked_twins(self.jump_targets, self.ours, self.bodies, unique, r.od_of)
        if not changes:
            return
        for name in changes:
            if name in r.od_of:
                self.release(name)
        for name in sorted(changes):
            self.take(name, changes[name], "ilt")
        self.pending.clear()
        # The old owners' field votes would misreport the very call sites
        # that distinguish these twins. Report the final assignments only.
        self.votes.clear()
        self.rvotes.clear()
        self.where.clear()
        self.dvotes = collections.defaultdict(collections.Counter)
        r.data.clear()
        self.read_sites(name for name, ratio in r.ratio.items() if ratio == 1.0)
        self.order(None)

    def mismatches(self) -> None:
        """Sites of equal pairs whose callees paired apart, each with what
        the difference rests on (the module's text)."""
        r = self.r
        place = {}
        for unit in self.units:
            if unit.name in r.link_order:
                for i, f in enumerate(unit.functions):
                    place.setdefault(f.name, (r.link_order.index(unit.name), i))
        for (symbol, target), rows in self.where.items():
            if r.od_of.get(symbol) == target:
                continue
            other = r.od_name.get(target)
            mine = self.ours.get(symbol)
            total = sum(self.votes[symbol].values())
            note = f"{len(rows)} of {total} sites"
            if other is None:
                kind = "unnamed"
            elif mine is None or other not in self.ours:
                kind = "extern"
            elif mine.masked != self.bodies[target].masked:
                kind = "distinct"
            elif symbol not in r.od_of:
                # no body of its own: unless a free /Od function with these
                # bytes takes sites of the two symbols, there is one function
                spare = [t for s in (symbol, other) for t in self.votes[s]
                         if t not in r.od_name and t in self.bodies
                         and self.bodies[t].masked == mine.masked]
                kind = "twin" if spare else "one-body"
                if spare:
                    note += f"; a free /Od body with these bytes at 0x{spare[0]:08x} takes sites of the two"
            else:
                kind = "twin"
                back = self.rvotes[target]
                note += f"; the /Od body has {back[other]} sites of its own symbol"
                if symbol in place and other in place and place[symbol][0] == place[other][0]:
                    agrees = (place[symbol] < place[other]) == (r.od_of[symbol] < target)
                    note += "; emission order " + ("agrees" if agrees else "says the names are swapped")
            for caller, k in rows:
                r.mismatches.append((caller, k, symbol, target, kind, note))
        r.mismatches.sort(key=lambda row: (row[0], row[1]))

    def ambiguity(self) -> None:
        """For each pair of equal bytes, how many functions share them on
        each side, and the sites that told this one from the rest."""
        r = self.r
        mine = collections.Counter(f.masked for f in self.ours.values())
        theirs = collections.Counter(body.masked for body in self.bodies.values())
        for name, o in r.od_of.items():
            f = self.ours.get(name)
            if f is None:
                continue
            if name in self.votes:
                r.votes[name] = (self.votes[name][o], sum(self.votes[name].values()))
            if r.ratio[name] == 1.0 and (mine[f.masked], theirs[f.masked]) != (1, 1):
                r.twins[name] = (mine[f.masked], theirs[f.masked])

    def run(self) -> Result:
        self.identical()
        self.sites()
        # A reordered initializer can take another's address in order().
        # Read the registration row and its callees before that first guess.
        self.startup_tables()
        if self.pending:
            self.sites()
        # the surest pairs first: each round's pairs bound the next one's gaps
        for floors in ((0.9, 0.95), (0.7, 0.85), (0.45, 0.8)):
            for _ in range(12):
                new = self.order(floors)
                new += self.sites()
                new += self.calls()
                new += self.sites()
                if not new:
                    break
        while self.settle(self.votes, self.rvotes, "site", final=True) + self.sites():
            pass
        self.repair()
        self.order((0.45, 0.8))
        self.pending = []  # Only confirmed weak defaults and startup rows supply new sites.
        self.weak_vtables()
        self.startup_tables()
        if self.pending:
            self.sites(after_repair=True)
            for unit, addresses in self.r.unmatched.items():
                self.r.unmatched[unit] = [va for va in addresses if va not in self.r.od_name]
        self.incremental_pairs()
        self.mismatches()
        self.ambiguity()
        return self.r


def _rising(anchors: list[tuple[int, int]]) -> list[tuple[int, int]]:
    """The longest run of anchors whose /Od addresses rise with emission order."""
    values, tails, prev = [], [], [None] * len(anchors)
    for k, (_i, va) in enumerate(anchors):
        pos = bisect.bisect_left(values, va)
        if pos == len(values):
            values.append(va); tails.append(k)
        else:
            values[pos] = va; tails[pos] = k
        prev[k] = tails[pos - 1] if pos else None
    out, k = [], tails[-1] if tails else None
    while k is not None:
        out.append(anchors[k]); k = prev[k]
    out.reverse()
    return out


def direct_pointers(pe, relocs, bodies):
    """Relocated .data pointers to bodies, excluding ILT jumps."""
    for section, start, _, _, size, _ in pe.sections:
        if section == ".data":
            return {a: va for a in relocs if start <= a <= start + size - 4
                    and a % 4 == 0 and (va := pe.dword(a)) in bodies}
    return {}


def pair(od, folder: Path) -> Result:
    relocs = ob.base_relocations(od.pe)
    bodies = od_bodies(od, relocs)

    def slots(va: int, n: int) -> list:
        out = []
        for k in range(n):
            value = od.pe.dword(va + 4 * k)
            target = od.resolve(value) if value is not None else None
            out.append(target if target in od.functions else None)
        return out
    pairer = Pairer(load_units(folder), od.starts, bodies,
                    {va: f.calls for va, f in od.functions.items()}, slots,
                    collections.Counter(od.thunks.values()), direct_pointers(od.pe, relocs, bodies),
                    tuple(od.thunks.values()))
    return pairer.run()

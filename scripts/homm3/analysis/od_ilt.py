"""Recover symbol constraints from the Chinese incremental link table.

    homm3 odbuild ilt --sweep
    homm3 odbuild ilt --shared
    homm3 odbuild ilt --shared events
    homm3 odbuild ilt --at 0x41af00 --dc 0x370
    homm3 odbuild ilt --at 0x72a230 --symbol '?OnSleep@heroWindow@@MAEX_N@Z'
    homm3 odbuild ilt --twins
    homm3 odbuild ilt --destructors
    homm3 odbuild ilt --vectors
    homm3 odbuild ilt --fit seerhut
    homm3 odbuild ilt --coff-order build/od-build --at 0x678ef0

The jumps are in LINK's external symbol table order, independent of body
order. A hit is corroboration of a proposed original decorated name. A miss
can mean that our spelling, ABI or pairing changed. See docs/reference/od-structure.md.
"""
from __future__ import annotations

import argparse
import csv
from bisect import bisect_left, bisect_right
from collections import Counter, defaultdict
from functools import cache
from pathlib import Path
import re
from typing import NamedTuple

from homm3.analysis import od_build, od_score


# Tied maxima for the pinned image and the paired /Od baseline. Retain both
# interpretations of residue 7123. --sweep rederives the interval.
SIZES = (7123, 7124)


@cache
def symbol_hash(name):
    """LINK.EXE 0x43234f..0x432372, signed bytes and unsigned division."""
    h = 0
    for c in name.encode("latin-1"):
        char = c if c < 128 else c - 256
        h = (h + (h ^ (h >> 1)) + char * 0x40001) & 0xffffffff
    return h % 0x1eca9d3b


def bucket(h, size):
    # Linear hashing. Once the low bucket has been split, use one more bit.
    base = 1 << (size.bit_length() - 1)
    b = h % (base * 2)
    return b if b < size else b - base


def debug_name(name):
    """Try SoD's default cdecl for /Gr functions and callback parameters."""
    if name.startswith("@") and name.count("@") == 2:
        return "_" + name[1:].rsplit("@", 1)[0]
    # Global operators have a special name code and a single delimiter
    # (??5@YI for operator>>). Leave member operators and type names alone.
    if name.startswith("??"):
        name = re.sub(r"^(\?\?_?[0-9A-Z]@Y)I", r"\1A", name, count=1)
    name = re.sub(r"@@([YSCK])I", r"@@\1A", name, count=1)
    # /Gr also applies to an unqualified pointer to a free function, even
    # inside a thiscall method. Look in the signature for P6 followed by
    # the convention and a callback with its own terminator before the
    # outer function ends. A P6I in the identifier is not a callback.
    if "P6I" in name:
        owner, sep, sig = name.partition("@@")
        sig = re.sub(r"P6I(?=\w+(?:@@\w*)*(?:@Z|XZ).+Z$)", "P6A", sig)
        name = owner + sep + sig
    return name


def dc_name(offset):
    from homm3.core import inputs
    symbols = inputs.dreamcast_symbols()
    text = symbols.layout.image_base + symbols.layout.sections[0].rva
    name = symbols.names.get(text + offset)
    if not name:
        raise ValueError(f"no Dreamcast symbol at .text+{offset:#x}")
    # SH4 ordinary/virtual members use A where x86 thiscall uses E.
    return re.sub(r"@@([AEIMQU][ABCD])A", r"@@\1E", name, count=1)


def lengths(values, *, probes=frozenset()):
    """Length ending at each item. Probe positions never extend later chains."""
    ends = []
    for pos, value in enumerate(values):
        j = bisect_right(ends, value)
        if pos not in probes:
            if j == len(ends):
                ends.append(value)
            else:
                ends[j] = value
        yield j + 1


def anchors(samples, size):
    buckets = [bucket(h, size) for _, h in samples]
    up = list(lengths(buckets))
    down = list(lengths(-b for b in reversed(buckets)))[::-1]
    best = max(up)
    possible = [(rank, i, b) for (i, _), b, rank, tail in zip(samples, buckets, up, down)
                if rank + tail - 1 == best]
    counts = Counter(rank for rank, _, _ in possible)
    # A sole candidate at this rank occurs on every maximum chain.
    return best, [(i, b) for rank, i, b in possible if counts[rank] == 1]


def bounds(chain, i, size):
    """Adjacent compulsory buckets, excluding the queried jump itself."""
    lo = bisect_left(chain, (i,))
    hi = bisect_left(chain, (i + 1,))
    return (chain[lo - 1][1] if lo else 0,
            chain[hi][1] if hi < len(chain) else size - 1)


def linked_twins(targets, ours, bodies, unique, current):
    """Identify equal bodies by two jump names and a common code reference.

    Calibrate solely on unique byte matches in this measurement. The
    persisted ledger and the ambiguous pairs being decided never vote.
    """
    counts = Counter(targets)
    singles = {va: i for i, va in enumerate(targets) if counts[va] == 1}
    samples = [(i, symbol_hash(debug_name(unique[va]))) for va, i in singles.items()
               if va in unique and not ours[unique[va]].static]
    if not samples:
        return {}
    chains = {size: anchors(samples, size)[1] for size in SIZES}
    intervals = {va: [bounds(chain, i, size) for size, chain in chains.items()]
                 for va, i in singles.items()}
    by_code = defaultdict(list)
    for va in singles:
        if va in bodies:
            by_code[bodies[va].masked].append(va)
    possible = set()
    for name, f in ours.items():
        if f.static or len(f.masked) < 8:
            continue
        h = symbol_hash(debug_name(name))
        keys = [bucket(h, size) for size in chains]
        for va in by_code.get(f.masked, ()):
            if all(lo <= key <= hi for (lo, hi), key in zip(intervals[va], keys)):
                possible.add((name, va))

    # A caller and callee must agree at the same relocated field. Require
    # unique identities at both ends among all such edges, in both directions.
    edges = set()
    for name, va in possible:
        for offset, other in ours[name].fixups.items():
            site = bodies[va].sites.get(offset)
            if site and site[0] == "c" and other != name and (other, site[1]) in possible:
                edges.add(((name, va), (other, site[1])))
    supported = {pair for edge in edges for pair in edge}
    names = Counter(name for name, va in supported)
    addresses = Counter(va for name, va in supported)
    pairs = {name: va for name, va in supported if names[name] == addresses[va] == 1
             and (name not in current or bodies[current[name]].masked == ours[name].masked)}

    # Only move a prior owner if it has an independent home. Losing a
    # partner can invalidate the other end, so prune to a fixed point.
    owners = {va: name for name, va in current.items()}
    while True:
        linked = {name for edge in edges if all(pairs.get(k) == v for k, v in edge)
                  for name, va in edge}
        keep = {k: v for k, v in pairs.items()
                if k in linked and (v not in owners or owners[v] in pairs)}
        if len(keep) == len(pairs):
            return {k: v for k, v in keep.items() if current.get(k) != v}
        pairs = keep


def sweep(samples):
    # Across this whole split round each symbol switches at most once.
    residues = [h % 8192 for _, h in samples]
    scores = defaultdict(list)
    for size in range(4096, 8193):
        best = max(lengths(r if r < size else r - 4096 for r in residues))
        scores[best].append(size)
    best = max(scores)
    print(f"[ilt] 4096..8192 buckets, best chain {best} at", *scores[best])


class Table:
    def __init__(self, thunks, ledger):
        self.ledger = ledger
        self.targets = list(thunks.values())
        self.indices = defaultdict(list)
        for i, va in enumerate(self.targets):
            self.indices[va].append(i)
        self.names = defaultdict(list)
        self.twins = []
        for row in ledger.values():
            if row.state == "unpaired":
                continue
            va = int(row.od_va, 16)
            name = row.name.removesuffix("@" + row.unit)
            if row.state == "paired":
                self.names[va].append(name)
            elif row.state == "ambiguous":
                self.twins.append((row.unit, name, va))
        self.samples = [(i, symbol_hash(debug_name(self.names[va][0])))
                        for i, va in enumerate(self.targets)
                        if len(self.indices[va]) == len(self.names[va]) == 1]
        if not self.samples:
            raise ValueError("no one-to-one paired /Od symbols for ILT calibration")
        self.chains = {size: anchors(self.samples, size) for size in SIZES}

    def bounds(self, i, size):
        return bounds(self.chains[size][1], i, size)

    def supports(self, va, name):
        h = symbol_hash(name)
        return any(self.contains(i, size, bucket(h, size)) for size in SIZES
                   for i in self.indices.get(va, ()))

    def matched_twins(self, bodies, *, report=False):
        """Keep only agreements with the original pairing. Conflicts require
        reviewing both addresses, even if just one matches the bucket."""
        by_code = defaultdict(list)
        for va, body in bodies.items():
            by_code[body.masked].append(va)
        matches = {}
        conflicts = 0
        for unit, name, va in self.twins:
            candidates = [v for v in by_code[bodies[va].masked]
                          if self.supports(v, debug_name(name))]
            if candidates == [va]:
                matches[unit, name] = va
            elif len(candidates) == 1:
                conflicts += 1
                if report:
                    print(f"  conflict {va:#x} vs {candidates[0]:#x} {unit} {name}")
        print(f"[ilt] {len(self.twins):,} ambiguous pairs, {len(matches):,} uniquely corroborated,"
              f" {conflicts} unique alternatives held for review")
        return matches

    def destructors(self, image, *, report=False):
        """Recover the class at both ends of a deleting destructor call.
        For two-jump bodies also require separate scalar/vector aliases."""
        dtors = defaultdict(list)
        deleting = []
        for row in self.ledger.values():
            if row.name.startswith("??1"):
                dtors[row.name[3:].rsplit("@@", 1)[0]].append(row)
            if row.name.startswith("??_G"):
                deleting.append(row)

        # In this image the common 54-byte thunk calls the ordinary
        # destructor then operator delete. Use the actual calls and both
        # symbols to distinguish otherwise identical bodies.
        by_bucket = defaultdict(set)
        for va, jumps in self.indices.items():
            f = image.functions.get(va)
            if (not f or f.size != 54 or f.saves != "c" or f.ret != 4
                    or len(f.calls) != 2 or f.calls[1] != 0x749ee0):
                continue
            for i in jumps:
                for size in SIZES:
                    lo, hi = self.bounds(i, size)
                    for b in range(lo, hi + 1):
                        by_bucket[size, b].add(va)

        def hits(row):
            name = row.name
            for size in SIZES:
                b = bucket(symbol_hash(name), size)
                for va in by_bucket[size, b]:
                    jumps = self.indices[va]
                    if len(jumps) > 1:
                        alias = bucket(symbol_hash("??_E" + name[4:]), size)
                        if len(jumps) != 2 or not any(
                                self.contains(i, size, b) and self.contains(j, size, alias)
                                for i, j in (jumps, jumps[::-1])):
                            continue
                    d = image.functions[va].calls[0]
                    for callee in dtors[name[4:].rsplit("@@", 1)[0]]:
                        h = bucket(symbol_hash(callee.name), size)
                        if any(self.contains(i, size, h) for i in self.indices.get(d, ())):
                            yield va, d, callee.name

        candidates = {}
        for row in deleting:
            found = set(hits(row))
            if len(found) == 1:
                candidates[row.name] = found.pop()
        occupied = defaultdict(set)
        by_name = defaultdict(list)
        for row in self.ledger.values():
            if row.state != "unpaired":
                occupied[int(row.od_va, 16)].add(row.name)
            by_name[row.name].append(row)
        owners = Counter(v for va, d, _ in candidates.values() for v in (va, d))

        def conflict(n, v):
            if len(by_name[n]) != 1 or owners[v] != 1 or occupied[v] - {n}:
                return True
            row, = by_name[n]
            return row.state != "unpaired" and int(row.od_va, 16) != v

        disputed = set()
        matches = {}
        for name, (va, d, callee) in candidates.items():
            pair = [(name, va), (callee, d)]
            if any(conflict(n, v) for n, v in pair):
                disputed.add(name)
                if report:
                    print(f"  review {va:#x} -> {d:#x} {name}")
                continue
            for n, v in pair:
                row, = by_name[n]
                if row.state != "paired":
                    matches[row.unit, n] = v
        print(f"[ilt] {len(candidates)} unique deleting destructor chains,"
              f" {len(disputed)} held for review, {len(matches)} extra or corroborated symbols")
        # A name may have been reassigned to a different class since the
        # pairing ledger was written. Do not silently import the old class's
        # address for another method when its decorated name is reused.
        classes = {name[4:].rsplit("@@", 1)[0] for name in disputed}
        held = set()
        if classes:
            for row in self.ledger.values():
                member = re.match(r"^\?(?:\?_[EG]|\?[01]|[^?@]+@)(.+)@@", row.name)
                if member and member[1] in classes:
                    held.add((row.unit, row.name))
        return matches, held

    def vector_insertions(self, image, *, report=False):
        """Recover the specialization across VC6 vector overloads.
        Identical pointer-vector code can otherwise exchange identities
        at every call. Require four distinct matching names together.
        """
        members = defaultdict(lambda: defaultdict(list))
        for row in self.ledger.values():
            method, sep, rest = row.name.partition("@?$vector@")
            if not sep or method not in ("?insert", "?begin", "?end", "?push_back", "?size", "?resize"):
                continue
            owner, sep, signature = rest.rpartition("@std@@Q")
            if not sep or not signature.startswith(("AE", "BE")):
                continue
            if method == "?insert" and signature.startswith("AEX"):
                method = "count"
            members[owner][method].append(row)

        calls = {va: f.calls for va, f in image.functions.items()}
        users = defaultdict(set)
        for va, callees in calls.items():
            for dest in callees:
                users[dest].add(va)

        def supports(name, va, size):
            b = bucket(symbol_hash(name), size)
            return any(self.contains(i, size, b) for i in self.indices.get(va, ()))

        candidates = defaultdict(set)
        for single, seq in calls.items():
            if len(seq) != 3 or seq[0] != seq[2] or image.functions[single].ret != 8:
                continue
            begin, count, _ = seq
            body = calls.get(count, ())
            if len(body) < 3 or image.functions[count].ret != 12 or len(set(body[:3])) != 1:
                continue
            required = {"?insert": single, "count": count, "?begin": begin, "?size": body[0]}
            if len(set(required.values())) != 4:
                continue
            for names in members.values():
                for size in SIZES:
                    def identify(roles):
                        hits = []
                        for role, va in roles.items():
                            rows = [r for r in names.get(role, ()) if supports(r.name, va, size)]
                            if len(rows) != 1:
                                return []
                            hits.append((rows[0].name, va))
                        return hits

                    hits = identify(required)
                    if not hits:
                        continue
                    # The two extra names must agree on one caller.
                    for push in users[single]:
                        if (len(calls[push]) == 2 and calls[push][1] == single
                                and image.functions[push].ret == 4):
                            hits.extend(identify({"?push_back": push, "?end": calls[push][0]}))
                    for name, va in hits:
                        candidates[name].add(va)

        at = defaultdict(set)
        for name, addresses in candidates.items():
            for va in addresses:
                at[va].add(name)
        pairs = {name: va for name, vs in candidates.items() if len(vs) == 1
                 for va in vs if len(at[va]) == 1}
        occupied = {va: name for name, va in pairs.items()}
        held = set()
        matches = {}
        for row in self.ledger.values():
            key = row.unit, row.name
            old = int(row.od_va, 16) if row.state != "unpaired" else None
            if row.name in pairs:
                va = pairs[row.name]
                matches[key] = va
                if report and old != va:
                    print(f"  {row.od_va} -> {va:#x} {row.name}")
            elif old in occupied:
                held.add(key)
            elif old is not None and row.name.startswith("?resize@?$vector@"):
                # Do not let an unconfirmed resize supply another type's
                # first use after its insert has been identified.
                for dest in calls.get(old, ()):
                    name = occupied.get(dest, "")
                    if (name.startswith("?insert@") and
                            name.partition("@")[2].rpartition("@std@@Q")[0] !=
                            row.name.partition("@")[2].rpartition("@std@@Q")[0]):
                        held.add(key)
        print(f"[ilt] {len(matches)} vector members supported by insertion chains,"
              f" {len(held)} conflicting pairings withheld")
        return matches, held

    def contains(self, i, size, b):
        lo, hi = self.bounds(i, size)
        return lo <= b <= hi


def displaced_neighbors(samples, size, held, best):
    """How many other names must give way to admit each held jump alone?"""
    values = [bucket(h, size) for _, h in samples]
    probes = {p for p, (i, _) in enumerate(samples) if i in held}
    reverse = {len(values) - 1 - p for p in probes}
    left = list(lengths(values, probes=probes))
    right = list(lengths((-v for v in reversed(values)), probes=reverse))[::-1]
    # Each length includes the probe. Dropping one neighbor to add it
    # preserves the best total, so the two assignments are tied.
    return {samples[p][0]: best - (left[p] + right[p] - 2) for p in probes}


def shared_order(table, ledger, unit):
    """Separate conflicts in jump order from mismatched function bodies."""
    retail = od_score.retail_scores(current=True)
    exceptions = od_score.load_exceptions()
    paired = {int(r.od_va, 16): r for r in ledger.values() if r.state == "paired"}
    shared = []
    for i, h in table.samples:
        r = paired[table.targets[i]]
        if (r.cur == 100 and od_score.retail_of(retail, r.unit, r.name) == 100
                and not od_score.exception_for(exceptions, r.unit, r.name)):
            shared.append((i, h))
    print(f"[shared] {len(shared):,} single-name jumps with exact bodies in both games")
    if not shared:
        return
    for size in SIZES:
        best, _ = anchors(shared, size)
        print(f"  {size} buckets, at most {best:,} names in order,"
              f" at least {len(shared) - best:,} conflicts")

    # For a family of related declarations, its own members cannot
    # supply independent bounds on the proposed names.
    chains = table.chains
    if unit:
        held = {i for i, _ in table.samples if paired[table.targets[i]].unit == unit}
        others = [(i, h) for i, h in table.samples if i not in held]
        chains = {size: anchors(others, size) if others else (0, []) for size in SIZES}
        costs = [displaced_neighbors(table.samples, size, held, best)
                 for size, (best, _) in chains.items()]
        print(f"  Bounds exclude all samples from {unit}")
    tested, outside = Counter(), Counter()
    for i, h in shared:
        va = table.targets[i]
        owner = paired[va].unit
        if unit and owner != unit:
            continue
        tested[owner] += 1
        intervals = [(bucket(h, size), *bounds(chain, i, size))
                     for size, (_, chain) in chains.items()]
        if any(lo <= b <= hi for b, lo, hi in intervals):
            continue
        outside[owner] += 1
        if unit:
            ranges = ", ".join(f"{b} outside {lo}..{hi}" for b, lo, hi in dict.fromkeys(intervals))
            cost = min(c[i] for c in costs)
            effect = "tie with a neighbor" if cost == 1 else f"displaces at least {cost} names"
            print(f"  {va:#x} {debug_name(table.names[va][0])} {ranges} ({effect})")
    print(f"  Outside both sets of bounds {outside.total():,}/{tested.total():,}")
    if not unit:
        for owner, count in outside.most_common():
            print(f"    {owner} {count}/{tested[owner]}")


class FirstSeen(NamedTuple):
    """Where the /ZI link first introduces an external to the hash table."""
    module: int
    phase: int
    index: int


def first_externals(objects):
    """VC6 reads a module's definitions before resolving its references."""
    positions = {}
    for module, symbols in enumerate(objects):
        for index, (name, value, section, storage) in enumerate(symbols):
            if storage not in (2, 105):  # EXTERNAL and WEAK_EXTERNAL
                continue
            phase = 1 if section == 0 and value == 0 else 0
            pos = FirstSeen(module, phase, index)
            if name not in positions or pos < positions[name]:
                positions[name] = pos
    return positions


def collision_bounds(chain, slot, size, positions):
    """Tighten endpoint ties only where both first occurrences are known.

    The position belongs to the existing paired declaration. The result
    applies to a rename or type change that preserves that first use.
    """
    lo, hi = bounds(chain, slot, size)
    here = positions.get(slot)
    if here is None:
        return lo, hi
    before = bisect_left(chain, (slot,)) - 1
    after = bisect_left(chain, (slot + 1,))
    # A new external goes to the head of its chain. A predecessor in the
    # jump list must therefore have entered later to occupy the same bucket.
    if before >= 0:
        prev = positions.get(chain[before][0])
        if prev is not None and prev < here:
            lo += 1
    if after < len(chain):
        nxt = positions.get(chain[after][0])
        if nxt is not None and nxt > here:
            hi -= 1
    return lo, hi


class Pairing(NamedTuple):
    unit: str
    name: str
    state: str
    od_va: str
    cur: float | None


def read_pairings(report):
    """Use current measured identities without banking the score report."""
    with report.open() as handle:
        return {(r["unit"], r["name"]): Pairing(
            r["unit"], r["name"], r["state"], r["od_va"],
            float(r["score"]) if r["score"] != "-" else None)
            for r in csv.DictReader(handle, delimiter="\t")}


def coff_order(table, snapshot):
    """Compare equal buckets with the first external in saved Chinese objects."""
    from homm3.core.coff import Coff

    with (snapshot / "layout.tsv").open() as handle:
        units = list(dict.fromkeys(r["unit"] for r in csv.DictReader(handle, delimiter="\t")))
    first = first_externals(Coff(snapshot / "obj" / (unit + ".obj")).symbols for unit in units)
    positions = {}
    for i, _ in table.samples:
        name = debug_name(table.names[table.targets[i]][0])
        if name in first:
            positions[i] = first[name]
    print(f"[coff] {len(positions):,} of {len(table.samples):,} unique jumps have a first external")
    # Use the old bucket-only anchors as the test set. Recomputing a longest
    # chain with the new rule would filter out the contradictions of interest.
    for size, (_, chain) in table.chains.items():
        counts = Counter()
        for (i, a), (j, b) in zip(chain, chain[1:]):
            if a != b:
                continue
            if i not in positions or j not in positions:
                counts["unknown"] += 1
                continue
            x, y = positions[i], positions[j]
            if x > y:
                counts["within" if x.module == y.module else "across"] += 1
            else:
                counts["conflict"] += 1
                print(f"  bucket {a} unexpected order at {size} buckets")
                for slot, pos in ((i, x), (j, y)):
                    va = table.targets[slot]
                    print(f"    {va:#x} {units[pos.module]} {table.names[va][0]}")
        print(f"  {size} buckets, {counts['across']:,} cross-object and {counts['within']:,} "
              f"same-object pairs agree, {counts['conflict']} conflicts, {counts['unknown']} unknown")
    return positions


def fit_names(table, units):
    """List paired bodies whose decorated name misses every bound of its jumps.

    A miss marks a spelling to review (class, member, parameter or return
    type); a file-local body has no jump and is not checked.
    """
    path = od_build.OUT / "layout.tsv"
    totals = Counter()
    with path.open() as handle:
        for row in csv.DictReader(handle, delimiter="\t"):
            unit, native = row["unit"], row["native"]
            if native in ("-", "") or (units and unit not in units) or row["name"].startswith("_$E"):
                continue
            va = int(native, 16)
            if not table.indices.get(va):
                continue
            name = debug_name(row["name"].removesuffix("@" + unit))
            if table.supports(va, name):
                totals[unit, "fit"] += 1
                continue
            totals[unit, "miss"] += 1
            bounds_text = " ".join(f"{lo}..{hi}" for i in table.indices[va]
                                   for lo, hi in sorted({table.bounds(i, size) for size in SIZES}))
            print(f"  miss {unit} {native} {name} bounds {bounds_text}")
    for unit in sorted({u for u, _ in totals}):
        print(f"  {unit}: {totals[unit, 'fit']} fit, {totals[unit, 'miss']} miss")
    print(f"[ilt] {sum(v for (u, k), v in totals.items() if k == 'fit'):,} names fit,"
          f" {sum(v for (u, k), v in totals.items() if k == 'miss'):,} miss")


def main(argv=None):
    ap = argparse.ArgumentParser(prog="homm3 odbuild ilt", description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--at", type=lambda x: int(x, 0), help="Chinese body VA")
    ap.add_argument("--symbol", action="append", default=[], help="proposed x86 decorated name")
    ap.add_argument("--dc", action="append", type=lambda x: int(x, 0), default=[],
                    help="try a native Dreamcast .text offset with x86 thiscall")
    ap.add_argument("--twins", action="store_true", help="compare ambiguous rows with all byte twins")
    ap.add_argument("--destructors", action="store_true", help="follow scalar deleting destructor calls")
    ap.add_argument("--vectors", action="store_true", help="follow vector insertion overloads")
    ap.add_argument("--od-ledger", type=Path, help="override the debug pairing ledger")
    ap.add_argument("--coff-order", type=Path, metavar="SNAPSHOT",
                    help="check equal-bucket jump order using a saved Chinese od-build directory "
                         "(score.tsv, layout.tsv and obj/). With --at, assume unchanged first use.")
    ap.add_argument("--sweep", action="store_true", help="score all sizes in the 4096..8192 split round")
    ap.add_argument("--shared", nargs="?", const="", metavar="UNIT",
                    help="check jump order for exact shared bodies, optionally holding out one unit")
    ap.add_argument("--fit", nargs="*", metavar="UNIT",
                    help="check every paired body's current decorated name (build/od-build/"
                         "layout.tsv) against its jump bounds; all units when none are named")
    args = ap.parse_args(argv)
    pe = od_build.Pe.parse(od_build.read_od_image())
    if args.coff_order and not args.od_ledger:
        ledger = read_pairings(args.coff_order / "score.tsv")
    else:
        ledger = od_score.load_ledger(args.od_ledger or od_score.BASELINE)
    table = Table(od_build.od_ilt(pe), ledger)
    print(f"[ilt] {len(table.targets):,} jumps to {len(table.indices):,} bodies,"
          f" {len(table.samples):,} single-name samples")
    for size, (best, chain) in table.chains.items():
        print(f"  {size} buckets, chain {best:,}, {len(chain):,} common anchors")
    positions = coff_order(table, args.coff_order) if args.coff_order else None
    if args.sweep:
        sweep(table.samples)
    if args.shared is not None:
        shared_order(table, ledger, args.shared)
    if args.twins or args.destructors or args.vectors:
        image = od_build.od_image()
    if args.twins:
        table.matched_twins(od_score._od_bodies(od_build.ROOT, image), report=True)
    if args.destructors:
        table.destructors(image, report=True)
    if args.vectors:
        table.vector_insertions(image, report=True)
    if args.fit is not None:
        fit_names(table, args.fit)
    names = args.symbol
    try:
        names.extend(dc_name(off) for off in args.dc)
    except ValueError as exc:
        ap.error(str(exc))
    if args.at is not None:
        indices = table.indices.get(args.at, [])
        print(f"  {args.at:#x} {len(indices)} jumps")
        for i in indices:
            print(f"    slot {i}, bounds", *(f"{lo}..{hi}" for lo, hi in
                                            sorted({table.bounds(i, size) for size in SIZES})))
            if positions is not None:
                if i not in positions:
                    print("    first external unknown")
                    continue
                for size in SIZES:
                    lo, hi = collision_bounds(table.chains[size][1], i, size, positions)
                    interval = f"{lo}..{hi}" if lo <= hi else "no compatible interval"
                    print(f"    {size} buckets, unchanged first use {interval}")
        names.extend(debug_name(n) for n in table.names.get(args.at, ()))
    for name in dict.fromkeys(names):
        buckets = sorted({bucket(symbol_hash(name), size) for size in SIZES})
        if args.at is None:
            result = " ".join(f"{va:#x}" for va in table.indices if table.supports(va, name))
        else:
            result = "compatible" if table.supports(args.at, name) else "no supporting jump"
            if positions is not None and indices and all(i in positions for i in indices):
                fits = any(lo <= bucket(symbol_hash(name), size) <= hi
                           for i in indices for size in SIZES
                           for lo, hi in [collision_bounds(table.chains[size][1], i, size, positions)])
                result += ", fits first use" if fits else ", misses first use"
        print(f"  {name} buckets {','.join(map(str, buckets))}  {result}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

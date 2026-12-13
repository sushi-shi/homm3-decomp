"""Recover symbol constraints from the Chinese incremental link table.

    homm3 odbuild ilt --sweep
    homm3 odbuild ilt --at 0x41af00 --dc 0x370
    homm3 odbuild ilt --at 0x72a230 --symbol '?OnSleep@heroWindow@@MAEX_N@Z'
    homm3 odbuild ilt --twins

The jumps are in LINK's external symbol table order, independent of body
order. A hit is corroboration of a proposed original decorated name. A miss
can mean that our spelling, ABI or pairing changed. See docs/reference/od-structure.md.
"""
from __future__ import annotations

import argparse
from bisect import bisect_left, bisect_right
from collections import Counter, defaultdict
from functools import cache
import re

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
    """Try SoD's default cdecl for a /Gr free function or static member."""
    if name.startswith("@") and name.count("@") == 2:
        return "_" + name[1:].rsplit("@", 1)[0]
    return re.sub(r"@@([YSCK])I", r"@@\1A", name, count=1)


def dc_name(offset):
    from homm3.core import inputs
    symbols = inputs.dreamcast_symbols()
    text = symbols.layout.image_base + symbols.layout.sections[0].rva
    name = symbols.names.get(text + offset)
    if not name:
        raise ValueError(f"no Dreamcast symbol at .text+{offset:#x}")
    # SH4 ordinary/virtual members use A where x86 thiscall uses E.
    return re.sub(r"@@([AEIMQU][ABCD])A", r"@@\1E", name, count=1)


def lengths(values):
    """Length of a longest nondecreasing subsequence ending at each item."""
    ends = []
    for value in values:
        j = bisect_right(ends, value)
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
        # Exclude this jump itself from both bounds, even if it is an anchor.
        _, chain = self.chains[size]
        lo = bisect_left(chain, (i,))
        hi = bisect_left(chain, (i + 1,))
        return (chain[lo - 1][1] if lo else 0,
                chain[hi][1] if hi < len(chain) else size - 1)

    def supports(self, va, name):
        h = symbol_hash(name)
        return any(lo <= bucket(h, size) <= hi for size in SIZES
                   for i in self.indices.get(va, ()) for lo, hi in [self.bounds(i, size)])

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


def main(argv=None):
    ap = argparse.ArgumentParser(prog="homm3 odbuild ilt", description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--at", type=lambda x: int(x, 0), help="Chinese body VA")
    ap.add_argument("--symbol", action="append", default=[], help="proposed x86 decorated name")
    ap.add_argument("--dc", action="append", type=lambda x: int(x, 0), default=[],
                    help="try a native Dreamcast .text offset with x86 thiscall")
    ap.add_argument("--twins", action="store_true", help="compare ambiguous rows with all byte twins")
    ap.add_argument("--sweep", action="store_true", help="score all sizes in the 4096..8192 split round")
    args = ap.parse_args(argv)
    pe = od_build.Pe.parse(od_build.read_od_image())
    table = Table(od_build.od_ilt(pe), od_score.load_ledger())
    print(f"[ilt] {len(table.targets):,} jumps to {len(table.indices):,} bodies,"
          f" {len(table.samples):,} single-name samples")
    for size, (best, chain) in table.chains.items():
        print(f"  {size} buckets, chain {best:,}, {len(chain):,} common anchors")
    if args.sweep:
        sweep(table.samples)
    if args.twins:
        image = od_build.od_image()
        table.matched_twins(od_score._od_bodies(od_build.ROOT, image), report=True)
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
        names.extend(debug_name(n) for n in table.names.get(args.at, ()))
    for name in dict.fromkeys(names):
        buckets = sorted({bucket(symbol_hash(name), size) for size in SIZES})
        if args.at is None:
            result = " ".join(f"{va:#x}" for va in table.indices if table.supports(va, name))
        else:
            result = "compatible" if table.supports(args.at, name) else "no supporting jump"
        print(f"  {name} buckets {','.join(map(str, buckets))}  {result}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

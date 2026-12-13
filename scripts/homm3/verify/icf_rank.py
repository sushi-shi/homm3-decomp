"""Which input can reach the first rank of a fold in VC6's unstable sort?

An alternative orders a local group of entries. The multiset of keys
stays fixed. Follow the first partition containing a member of the fold,
keeping independent choices separate until their exchanges overlap.
Other sections can have the same key. No compiler or linker is run.
"""
from __future__ import annotations

from collections import defaultdict
from dataclasses import dataclass
from itertools import product
from math import prod

from homm3.verify.import_slots import CUTOFF, qsort_order, qsort_partition


@dataclass(frozen=True)
class Choices:
    """Count, swaps in all or any orders, and a shortest example."""
    count: int = 1
    required: frozenset = frozenset()
    possible: frozenset = frozenset()
    example: frozenset = frozenset()

    def together(self, other):
        return Choices(self.count * other.count, self.required | other.required,
                       self.possible | other.possible, self.example | other.example)

    def either(self, other):
        return Choices(self.count + other.count, self.required & other.required,
                       self.possible | other.possible, min(self.example, other.example, key=len))


def collect(table, key, choices):
    table[key] = table[key].either(choices) if key in table else choices


def matchings(slots):
    """Disjoint neighbouring swaps within one run. Yield the identity first."""
    if len(slots) < 2:
        yield slots, frozenset()
        return
    for tail, swaps in matchings(slots[1:]):
        yield slots[:1] + tail, swaps
    for tail, swaps in matchings(slots[2:]):
        yield (slots[1], slots[0]) + tail, swaps | {slots[:2]}


def runs(array, labels, possible, pivot, library, keep):
    """A relaxation of class order for a fixed first pivot. Skip small keys
    and stop at ordinary definitions and module boundaries. At least one
    endpoint must be unmapped or unable to win in the starting order.
    """
    viable = {i for hits in possible.values() for i in hits}
    run = []
    for i, section in enumerate(array[:library]):
        if section.key <= array[pivot].key:
            continue
        if run:
            prev = run[-1]
            if (section.module != array[prev].module or section.selection != 2
                    or (prev in viable and i in viable) or (prev, i) in keep
                    or (section.key == array[prev].key and labels.get(prev) == labels.get(i))):
                if len(run) > 1:
                    yield tuple(run)
                run = []
        if section.selection == 2:
            run.append(i)
    if len(run) > 1:
        yield tuple(run)


def eligible(labels, runs, target):
    """Bound the winner from the two closest possible chains of addresses.
    Let each entry take any of its positions independently. This can only
    enlarge the set of feasible winners.
    """
    slots = {i: {i} for i in labels}
    for run in runs:
        for i, j in zip(run, run[1:]):
            if i in slots:
                slots[i].add(j)
            if j in slots:
                slots[j].add(i)
    positions = defaultdict(set)
    for i, va in labels.items():
        positions[va].update(slots[i])
    lo, hi = -1, max(map(max, slots.values())) + 1
    for va in sorted(positions):
        if va == target:
            break
        lo = min(i for i in positions[va] if i > lo)
    for va in sorted(positions, reverse=True):
        if va == target:
            break
        hi = max(i for i in positions[va] if i < hi)
    return {i for i in slots if labels[i] == target and any(lo < j < hi for j in slots[i])}


def expand(rows, blocks):
    """Each block is (start, {permutation of a contiguous span: choices})."""
    for picked in product(*(orders.items() for _, orders in blocks)):
        trial = rows.copy()
        ways = Choices()
        for (start, _), (values, weight) in zip(blocks, picked):
            trial[start:start + len(values)] = values
            ways = ways.together(weight)
        yield trial, ways


def compress(blocks, start, orders, factor):
    """Discard common ends and take invariant blocks out of the product."""
    first = next(iter(orders))
    if len(orders) == 1:
        return factor.together(orders[first])
    varying = [i for i, v in enumerate(first) if any(seq[i] != v for seq in orders)]
    lo, hi = varying[0], varying[-1] + 1
    blocks.append((start + lo, {seq[lo:hi]: weight for seq, weight in orders.items()}))
    return factor


def combined(orders):
    it = iter(orders.values())
    ways = next(it)
    for weight in it:
        ways = ways.either(weight)
    return ways


class RankLimit(Exception):
    """A local product is too large to decide this query."""


class RankSearch:
    def __init__(self, keys, members, *, limit=None, joint=None):
        self.keys = keys
        self.members = members
        self.target = keys[min(members)]
        self.partitions = self.sorts = 0
        self.results = {}
        self.limit = limit
        self.joint = joint

    def check_product(self, blocks):
        if self.limit and prod(len(opts) for _, opts in blocks) > self.limit:
            raise RankLimit

    def component_orders(self, rows, pivot, order, start, stop, lo, hi, component):
        """Replay the two scans only across the slots this component touches.

        A retained span receives replacements from the opposite strict
        keys in reverse order. A supplying block can change their positions
        but not how many it supplies. Include its full span at either end.
        The opening and closing swaps were resolved before forming spans.
        """
        self.check_product(component)
        key = self.keys[rows[pivot]]
        low = start == 0
        a, b = start + lo, start + hi

        def opened(i):
            return pivot if i == 0 else 0 if i == pivot else i

        supplies = [opened(order[j]) for j in range(a, b) if opened(order[j]) != j]
        own, other = [], []
        for at, opts in component:
            if start <= at < stop:
                own.append((at - a, opts))
            else:
                supplies.extend((at, at + len(next(iter(opts))) - 1))
                other.append((at, opts))
        c, d = (min(supplies), max(supplies) + 1) if supplies else (0, 0)
        dest = [rows[opened(i)] for i in range(a, b)]
        src = [rows[opened(i)] for i in range(c, d)]
        masks, streams = {}, {}
        for trial, weight in expand(dest, own):
            # Ties stay in place. Every strict opposite key is exchanged.
            mask = tuple(None if (self.keys[i] > key if low else self.keys[i] < key)
                         else i for i in trial)
            collect(masks, mask, weight)
        for trial, weight in expand(src, [(at - c, opts) for at, opts in other]):
            stream = tuple(i for i in reversed(trial)
                           if (self.keys[i] < key if low else self.keys[i] > key))
            collect(streams, stream, weight)
        orders = {}
        for mask, w in masks.items():
            for stream, v in streams.items():
                if len(stream) != mask.count(None):
                    raise ValueError("unbalanced partition exchanges")
                take = iter(stream)
                collect(orders, tuple(next(take) if i is None else i for i in mask), w.together(v))
        return orders

    def search(self, pivot, groups):
        # Identity only matters within the fold being followed.
        representative = {}
        rows = [i if i in self.members else representative.setdefault(k, i)
                for i, k in enumerate(self.keys)]
        blocks = []
        factor = Choices()
        for slots in groups:
            start = slots[0]
            orders = {}
            for perm, swaps in matchings(slots):
                seq = rows[start:slots[-1] + 1]
                for i, j in zip(slots, perm):
                    seq[i - start] = rows[j]
                collect(orders, tuple(seq), Choices(1, swaps, swaps, swaps))
            factor = compress(blocks, start, orders, factor)
        expected = factor.count * prod(combined(o).count for _, o in blocks)
        self.visit(rows, blocks, factor, pivot)
        if sum(w.count for w in self.results.values()) != expected:
            raise ValueError("rank search lost permutations")
        return self.results

    def partition(self, rows, pivot):
        self.partitions += 1
        order = list(range(len(rows)))
        h, l = qsort_partition([self.keys[i] for i in rows], order, 0, len(rows) - 1, pivot)
        return order, h, l

    def visit(self, rows, blocks, factor, pivot=None):
        mid = len(rows) // 2
        if self.joint is not None and self.results:
            return
        if pivot is None:
            pivot = mid
        # A pivot tying the target can spread its members across both
        # children. Test the same remaining order for every required VA
        # before the split. Single-fold searches can follow one child.
        tied = self.joint is not None and self.keys[rows[pivot]] == self.target
        if len(rows) <= CUTOFF or (pivot == mid and (not blocks or tied)):
            self.check_product(blocks)
            for trial, ways in expand(rows, blocks):
                self.sorts += 1
                order = qsort_order([self.keys[i] for i in trial])
                if self.joint is not None:
                    labels, eligible = self.joint
                    seen = set()
                    for j in order:
                        i = trial[j]
                        if i in self.members and labels[i] not in seen:
                            if i not in eligible:
                                break
                            seen.add(labels[i])
                    else:
                        self.results[True] = ways
                        return
                    continue
                winner = next(trial[i] for i in order if trial[i] in self.members)
                collect(self.results, winner, factor.together(ways))
            return

        order, h, l = self.partition(rows, pivot)
        pivot_key = self.keys[rows[pivot]]
        # Resolve blocks touching the opening swap or the meeting of the
        # scans. In a block strictly outside those boundaries the number
        # of strict highs and strict lows cannot change. The two scans
        # therefore still meet in exactly the same place.
        for idx, (b, opts) in enumerate(blocks):
            end = b + len(next(iter(opts)))
            if (b == 0 or b <= pivot < end or (b <= l and end > h)
                    or (self.target <= pivot_key and b <= order[0] < end)):
                for trial, ways in expand(rows, [blocks[idx]]):
                    self.visit(trial, blocks[:idx] + blocks[idx + 1:],
                               factor.together(ways), pivot)
                return

        # Equal keys can straddle both children. The scans skip ties, so
        # every unresolved block keeps all its ties on its own side. The
        # meeting interval has already been resolved. Skip unrelated ties
        # and follow the first range containing an actual member.
        left = self.target < pivot_key
        if self.target == pivot_key:
            left = any(rows[i] in self.members for i in order[:h])
            if not left:
                for i in order[h:l]:
                    if rows[i] in self.members:
                        for _, opts in blocks:
                            factor = factor.together(combined(opts))
                        collect(self.results, rows[i], factor)
                        return
        start, stop = (0, h) if left else (l, len(rows))
        # Each retained block consumes a fixed interval of the opposite
        # scan's stream. Each opposite block supplies a fixed interval.
        # When either order changes, only the retained block itself or
        # the recipients of those supplies can change. Overlapping spans
        # must be evaluated together. Everything else is independent.
        positions = {i: j for j, i in enumerate(order[start:stop])}
        spans = []
        for b, opts in blocks:
            end = b + len(next(iter(opts)))
            if start <= b < stop:
                spans.append((b - start, end - start, (b, opts)))
            else:
                dest = [positions[i] for i in range(b, end) if i in positions]
                if dest:
                    spans.append((min(dest), max(dest) + 1, (b, opts)))
                else:
                    factor = factor.together(combined(opts))
        components = []
        for lo, hi, block in sorted(spans, key=lambda span: span[0]):
            if components and lo < components[-1][1]:
                components[-1][1] = max(components[-1][1], hi)
                components[-1][2].append(block)
            else:
                components.append([lo, hi, [block]])
        projected = []
        for lo, hi, component in components:
            orders = self.component_orders(rows, pivot, order, start, stop, lo, hi, component)
            factor = compress(projected, lo, orders, factor)
        self.visit([rows[i] for i in order[start:stop]], projected, factor)


def can_win(keys, rows, alternatives, members, eligible, *, labels=None, limit=None):
    """Test one fold on a side projection, after the opening swap.

    Every alternative permutes the same original entries. Distinguish
    three kinds of equal key: unrelated, eligible and ineligible. An
    occurrence can change eligibility when it changes position, but the
    number of members of this fold in each block cannot change. With
    labels, require all folds of one key to win on the same permutation.
    """
    representatives = {}

    def identity(i):
        state = ((labels[i] if labels else None, i in eligible) if i in members else None)
        return representatives.setdefault((keys[i], state), i)

    trial = [identity(i) for i in rows]
    blocks = []
    for start, choices in alternatives:
        orders = {tuple(map(identity, seq)): Choices() for seq in choices}
        compress(blocks, start, orders, Choices())
    if labels and (len({keys[i] for i in members}) != 1 or keys[rows[0]] == keys[min(members)]):
        raise ValueError("joint ranks require one key strictly on the projected side")
    search = RankSearch(keys, members, limit=limit, joint=(labels, eligible) if labels else None)
    # The projected stream has already moved the pivot to slot zero.
    search.visit(trial, blocks, Choices(), pivot=0)
    return bool(search.results) if labels else not eligible.isdisjoint(search.results)


def report(array, labels, possible, pivot, library, addresses, keep):
    if len(array) <= CUTOFF:
        raise ValueError("rank search requires a first partition")
    groups = list(runs(array, labels, possible, pivot, library, keep))
    keys = [(s.size << 16) | s.relocs for s in array]
    for va in addresses:
        members = {i for i, v in labels.items() if v == va}
        if len(members) < 2:
            raise ValueError(f"{va:#x} is not a fold group")
        key = keys[min(members)]
        if key <= keys[pivot]:
            raise ValueError(f"{va:#x} needs a key strictly above pivot {pivot}")
        allowed = eligible(labels, groups, va)
        search = RankSearch(keys, members)
        winners = search.search(pivot, groups)
        total = sum(v.count for v in winners.values())
        print(f"[icf] pivot {pivot}, {va:#x}, {len(groups)} runs, {total:,} orders, "
              f"{search.partitions:,} partitions, {search.sorts:,} terminal sorts")
        print("  first copies:", " ".join(f"{i}={winners[i].count:,}" for i in sorted(winners)))
        viable = {i: w for i, w in winners.items() if i in allowed}
        print("  eligible slots:", *sorted(allowed))
        if not viable:
            print("  no eligible winner")
            continue
        passing = combined(viable)
        print(f"  orders with an eligible winner: {passing.count:,}")
        for action, edges in (("swap", passing.required),
                              ("keep", combined(winners).possible - passing.possible)):
            if edges:
                print(f"  must {action}:", " ".join(f"{i}:{j}" for i, j in sorted(edges)))
        print("  one shortest example:", " ".join(f"{i}:{j}" for i, j in sorted(passing.example))
              or "unchanged")

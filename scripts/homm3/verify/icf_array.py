"""Solve the visible order constraints on VC6's ICF array offline.

    homm3 verify icf-array build/stock.tsv --from-log STOCK.link.log --reference-map EXACT.map
    homm3 verify icf-array build/stock.tsv --enumerate 100
    homm3 verify icf-array build/stock.tsv --edits MOVES.tsv --groups
    homm3 verify icf-array build/probe.tsv --upper 4435 --vary-unmapped inline --enumerate 2048

The snapshot stores the keys in pass-1 order. Every member of a fold has
the same target address. Only its first member after stock qsort survives.
The addresses in input order, skipping losers and unmapped entries, must
then be strictly increasing. This checks relative order among mapped ICF
contributions only. Edits assume the same live bodies and fold groups.
"""
from __future__ import annotations

import argparse
from bisect import bisect_left
from collections import Counter, defaultdict
from dataclasses import replace
from itertools import product
from operator import gt, lt
from pathlib import Path

from homm3.verify import icf_survivors as icf
from homm3.verify.import_slots import qsort_order

Ident = tuple[str, int]
HEADER = "module\tsection\tsize\trelocs\tselection\tparent\ttarget\tsymbol"


def capture(log: Path, reference: Path) -> tuple[list[icf.IcfSection], dict[Ident, int]]:
    stem = log.with_suffix("")
    link = icf.VerboseLink.read(log, stem.with_suffix(".objs.rsp"))
    groups = icf.check(link)
    if not groups or not all(g.agrees for g in groups):
        raise ValueError("the current objects must reproduce all verbose fold groups")
    array = link.array()
    # Long-format import libraries reuse the DLL name and section 1 for
    # many different members. Use their real tags for the map lookup.
    counts = Counter(s.ident for s in array)
    if any(counts[m] != 1 for g in groups for m in g.members):
        raise ValueError("ambiguous fold member")
    plain = [replace(s, lines=0, module=s.module if counts[s.ident] == 1
                     else f"{s.module}[{s.symbol}]") for s in array]
    if len({s.ident for s in plain}) != len(plain):
        raise ValueError("ambiguous section identities")

    def labels(path):
        by_name = defaultdict(set)
        for va, name, tag in icf._map_functions(path):
            by_name[name, icf._map_key(tag)].add(va)
        addresses = {}
        for s, entry in zip(array, plain):
            hits = by_name.get((s.symbol, s.module.lower()))
            if hits:
                if len(hits) != 1:
                    raise ValueError(f"{path}: ambiguous {s.ident}")
                addresses[entry.ident] = next(iter(hits))
        for g in groups:
            hits = {addresses[m] for m in g.members if m in addresses}
            if len(hits) != 1:
                raise ValueError(f"{path}: cannot locate fold {g.selected}")
            addresses.update(dict.fromkeys(g.members, next(iter(hits))))
        if len(set(addresses.values())) != len(addresses) - sum(len(g.members) - 1 for g in groups):
            raise ValueError(f"{path}: distinct contributions share a target")
        return addresses

    original = labels(stem.with_suffix(".map"))
    target = labels(reference)
    if original.keys() != target.keys():
        raise ValueError("the maps must place the same ICF contributions")
    # Keep only the keys seen by the unmodified comparator, even if the
    # input log came from the diagnostic link with marked sections.
    return plain, target


def write_array(path, array, target):
    with path.open("w") as out:
        print(HEADER, file=out)
        for s in array:
            va = hex(target[s.ident]) if s.ident in target else "-"
            print(s.module, s.index, s.size, s.relocs, s.selection, s.assoc, va,
                  s.symbol or "-", sep="\t", file=out)


def read_array(path):
    array, target = [], {}
    with path.open() as src:
        if next(src, "").rstrip() != HEADER:
            raise ValueError(f"{path}: expected {HEADER}")
        for line in src:
            module, index, size, relocs, selection, parent, va, symbol = line.rstrip("\n").split("\t")
            s = icf.IcfSection(module, int(index), int(size), int(relocs), 0, int(selection),
                               int(parent), None if symbol == "-" else symbol)
            array.append(s)
            if va != "-":
                target[s.ident] = int(va, 0)
    return array, target


def ranks(stream):
    """Length of a longest strictly increasing subsequence ending at each slot."""
    tails, lengths = [], {}
    for slot, va in stream:
        k = bisect_left(tails, va)
        tails[k:k + 1] = [va]
        lengths[slot] = k + 1
    return lengths


def longest(labels):
    """Every slot that can participate in a maximum ordered placement.
    Slots of equal prefix length are mutually exclusive alternatives."""
    left = ranks(labels.items())
    right = ranks((i, -labels[i]) for i in reversed(labels))
    length = max(left.values())
    layers = [set() for _ in range(length)]
    possible = defaultdict(list)
    for i, va in labels.items():
        if left[i] + right[i] - 1 == length:
            layers[left[i] - 1].add(va)
            possible[va].append(i)
    return layers, possible


def placements(choices, winners):
    """Count increasing selections and minimize changes to stock winners.
    Each state ends at one input slot. Adjacent groups may interleave."""
    states = {-1: (1, 0)}
    for va in sorted(choices):
        new = {}
        for i in choices[va]:
            prior = [state for j, state in states.items() if j < i]
            if prior:
                changes = min(c for _, c in prior) + (i != winners[va])
                new[i] = sum(n for n, _ in prior), changes
        states = new
    return sum(n for n, _ in states.values()), min(c for _, c in states.values())


def stock_order(array):
    """The integer qsort model compares size first, then the COFF WORD."""
    return qsort_order([(s.size << 16) | s.relocs for s in array])


def winners_for(order, labels):
    winners = {}
    for i in order:
        if i in labels:
            winners.setdefault(labels[i], i)
    return winners


def variants(array, labels, layers, limit):
    """Enumerate minimum single-entry moves inside their original modules.
    A longest subsequence identifies the addresses to leave in place.
    For each omitted address, bound the gap by the earliest possible prefix
    and latest possible suffix. Check joint feasibility after insertion."""
    slots = defaultdict(list)
    for i, va in labels.items():
        slots[va].append(i)
    common = {next(iter(layer)) for layer in layers if len(layer) == 1}
    alternatives = [layer for layer in layers if len(layer) > 1]
    seen = set()
    attempts = 0
    for trial, selection in enumerate(product(*alternatives), 1):
        if trial > limit:
            raise ValueError(f"exceeded {limit} subsequence choices, enumeration incomplete")
        keep = common.union(selection)
        if len(keep) != len(layers):
            continue
        bounds = {}
        first = -1
        for va in sorted(slots):
            if va in keep:
                first = next((i for i in slots[va] if i > first), len(array))
            else:
                bounds[va] = first + 1
        if first == len(array):
            continue
        last = len(array)
        options = []
        for va in sorted(slots, reverse=True):
            if va in keep:
                last = next(i for i in reversed(slots[va]) if i < last)
            else:
                options.append([(i, gap) for i in slots[va] for gap in range(bounds[va], last + 1)
                                if (gap and array[gap - 1].module == array[i].module)
                                or (gap < len(array) and array[gap].module == array[i].module)])
        for moves in product(*reversed(options)):
            attempts += 1
            if attempts > limit:
                raise ValueError(f"exceeded {limit} placement attempts, enumeration incomplete")
            moved = {i for i, _ in moves}
            insert = defaultdict(list)
            for i, gap in moves:  # increasing target order within a gap
                insert[gap].append(i)
            order = []
            for j in range(len(array) + 1):
                order.extend(insert.get(j, ()))
                if j < len(array) and j not in moved:
                    order.append(j)
            signature = tuple((j, i) for j, i in enumerate(order) if i != j)
            if signature in seen:
                continue
            seen.add(signature)
            candidate = {j: labels[i] for j, i in enumerate(order) if i in labels}
            candidate_layers, viable = longest(candidate)
            if len(candidate_layers) == len(slots):
                yield order, candidate, viable


def report_variants(array, labels, layers, folded, limit, groups):
    costs, vectors, reachable = Counter(), set(), set()
    for order, candidate, viable in variants(array, labels, layers, limit):
        wins = winners_for(stock_order([array[i] for i in order]), candidate)
        _, cost = placements(viable, wins)
        costs[cost] += 1
        vectors.add(tuple(order[wins[va]] for va in folded))
        reachable.update(va for va in folded if wins[va] in viable[va])
    print(f"[icf] {sum(costs.values())} minimum within-module permutations, "
          f"{len(vectors)} stock winner sequences")
    if costs:
        print(f"[icf] {len(folded) - len(reachable)} groups never select a viable member, "
              f"winner changes needed -> permutations: {dict(sorted(costs.items()))}")
        if groups:
            for va in folded:
                if va not in reachable:
                    print(f"  {va:#x} no viable stock winner in these permutations")


def optional_owners(array, labels, vary, library):
    """A parent and its associated exception sections vary together."""
    optional = set()
    for arg in vary:
        if arg == "inline":
            optional.update(i for i in range(library) if array[i].selection == 2 and i not in labels)
        else:
            i = int(arg)
            if not 0 <= i < len(array) or array[i].selection == icf.SELECT_ASSOCIATIVE:
                raise ValueError(f"expected a parent section at slot {i}")
            optional.add(i)
    parents = {array[i].ident: i for i in optional}
    owner = [parents.get((s.module, s.assoc), i) if s.selection == icf.SELECT_ASSOCIATIVE else i
             for i, s in enumerate(array)]
    if owner[0] in optional or any(owner[i] in optional for i in labels):
        raise ValueError("the first slot and mapped sections must remain present")
    return optional, owner


def partition_folds(array, labels, possible, folded, pivot, side, vary, limit):
    """For the upper side, if the suffix has more strict lows than the
    prefix has strict highs, the right scan cannot reach the prefix.
    The left scan skips every prefix key <= pivot. Removing those slots
    preserves the whole right subarray, including ties. Reverse scans
    and comparisons to preserve the left subarray for the lower side.
    """
    if not 0 <= pivot < len(array):
        raise ValueError(f"absent pivot slot {pivot}")
    library = next((i for i, s in enumerate(array) if ".lib(" in s.module.lower()), len(array))
    optional, owner = optional_owners(array, labels, vary, library)
    if owner[pivot] in optional:
        raise ValueError(f"the pivot at slot {pivot} must remain present")
    key = array[pivot].key
    slots = list(range(len(array)))
    slots[0], slots[pivot] = slots[pivot], slots[0]
    if side == "upper":
        wanted, other = gt, lt
        scan = slots[1:]
    else:
        wanted, other = lt, gt
        scan = slots[:0:-1]
    # Reserve one guaranteed opposite key beyond all possible exchanges.
    remaining = sum(other(s.key, key) and owner[i] not in optional for i, s in enumerate(array))
    keep = []
    cut = 0
    for i in scan:
        take = wanted(array[i].key, key)
        reserve = other(array[i].key, key) and owner[i] not in optional
        if remaining - reserve <= len(keep) + take:
            break
        if take:
            keep.append(i)
        remaining -= reserve
        cut += 1
    projected = keep + scan[cut:]
    if side == "lower":
        projected.reverse()
    active = sorted(optional.intersection(owner[i] for i in projected))
    trials = 1 << len(active)
    if trials > max(1, limit):
        raise ValueError(f"pivot {pivot} needs --enumerate {trials} for {len(active)} variable slots")
    selected = {va for va in folded if wanted(array[possible[va][0]].key, key)}
    targets = {i: va for i, va in labels.items() if va in selected}
    keys = [(s.size << 16) | s.relocs for s in array]
    counts = Counter()
    always = selected.copy()
    for mask in product((False, True), repeat=len(active)):
        omit = {i for i, drop in zip(active, mask) if drop}
        trial = [pivot] + [i for i in projected if owner[i] not in omit]
        if len(trial) <= icf.CUTOFF:
            raise ValueError("projected array too short for the first partition")
        # Undo just the opening swap so the ordinary sorter starts with
        # the hypothesized pivot. Its recursive pivots are unconstrained.
        mid = len(trial) // 2
        trial[0], trial[mid] = trial[mid], trial[0]
        order = qsort_order([keys[i] for i in trial])
        wins = winners_for((trial[i] for i in order), targets)
        bad = {va for va in selected if wins[va] not in possible[va]}
        counts[len(bad)] += 1
        always.intersection_update(bad)
    boundary = f"prefix [1, {cut + 1})" if side == "upper" else f"suffix [{len(array) - cut}, {len(array)})"
    print(f"[icf] pivot {pivot} {key} {array[pivot].symbol or array[pivot].module}, "
          f"{boundary}, {len(active)}/{len(optional)} optional slots in replay")
    if active:
        print("  active:", *active)
    print(f"  {len(selected)} {side} groups, {trials} subset{'s' if trials != 1 else ''}, "
          f"impossible winners -> subset count: {dict(sorted(counts.items()))}")
    if always:
        print("  never viable:", " ".join(map(hex, sorted(always))))


def describe(array, target, groups, limit, *, upper=(), lower=(), vary=()):
    labels = {i: target[s.ident] for i, s in enumerate(array) if s.ident in target}
    if not labels or len(labels) != len(target) or len({s.ident for s in array}) != len(array):
        raise ValueError("expected unique sections and all mapped entries from the snapshot")
    counts = Counter(labels.values())
    folded = sorted(va for va, count in counts.items() if count > 1)
    group_keys = {}
    for i, s in enumerate(array):
        if s.size <= 0 or not 0 <= s.relocs <= 0xffff:
            raise ValueError(f"{s.ident}: invalid sort key")
        if i in labels and group_keys.setdefault(labels[i], s.key) != s.key:
            raise ValueError(f"{labels[i]:#x}: edit splits a fold group")
    layers, possible = longest(labels)
    print(f"[icf] {len(array)} entries, {len(counts) - len(folded)} fixed bodies, "
          f"{len(folded)} groups, {len(layers)}/{len(counts)} in order before sorting")
    if len(layers) < len(counts):
        if upper or lower:
            raise ValueError("pivot analysis needs a feasible mapped order, use a probe snapshot or --edits")
        print(f"[icf] at least {len(counts) - len(layers)} input moves for any winners")
        for va in sorted(counts.keys() - possible.keys()):
            print(f"  absent from every longest subsequence: {va:#x}")
        for layer in layers:
            if len(layer) > 1:
                print("  alternatives:", " ".join(map(hex, sorted(layer))))
        if limit:
            report_variants(array, labels, layers, folded, limit, groups)
        return
    if upper or lower:
        for pivot in upper or lower:
            partition_folds(array, labels, possible, folded, pivot,
                            "upper" if upper else "lower", vary, limit)
        return
    order = stock_order(array)
    wins = winners_for(order, labels)
    total, cost = placements(possible, wins)
    fixed = sum(len(possible[va]) == 1 for va in folded)
    print(f"[icf] {fixed} unique winners, {len(folded) - fixed} ambiguous groups, "
          f"{total} ordered selections, minimum {cost} changes to stock winners")
    for x, y in zip(folded, folded[1:]):
        if possible[x][-1] > possible[y][0]:
            print(f"  coupled: {x:#x} before {y:#x}")
    if len(array) > icf.CUTOFF:
        # The first pivot stays at higuy. Equal keys can straddle it,
        # so only strictly smaller groups belong wholly to the left.
        mid = len(array) // 2
        pivot = array[mid]
        left = [va for va in folded if group_keys[va] < pivot.key]
        bad = [va for va in left if wins[va] not in possible[va]]
        print(f"[icf] first pivot {mid} {pivot.key} {pivot.module} {pivot.symbol or pivot.index}, "
              f"{order.index(mid)} slots on the left")
        print(f"[icf] {len(left)} groups strictly below pivot, {len(bad)} impossible stock winners")
        if bad:
            print("  " + " ".join(map(hex, bad)))
    if groups:
        for va in folded:
            print(f"  {va:#x} stock slot {wins[va]}, possible {possible[va]} of {counts[va]} members")


def main(argv=None):
    ap = argparse.ArgumentParser(prog="homm3 verify icf-array", description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("array", type=Path, help="standalone TSV snapshot in pass-1 order")
    ap.add_argument("--from-log", type=Path, help="write the snapshot from a verbose link and its objects")
    ap.add_argument("--reference-map", type=Path, help="target order from a link of the same bodies")
    view = ap.add_mutually_exclusive_group()
    view.add_argument("--groups", action="store_true", help="show viable input slots for each fold")
    view.add_argument("--upper", type=int, nargs="+", metavar="SLOT",
                      help="condition on each zero-based first pivot and check larger folds")
    view.add_argument("--lower", type=int, nargs="+", metavar="SLOT",
                      help="condition on each zero-based first pivot and check smaller folds")
    ap.add_argument("--vary-unmapped", nargs="+", default=(), metavar="SLOT",
                    help="vary slots or 'inline' (unmapped selection 2 before libraries) in pivot analysis")
    ap.add_argument("--enumerate", type=int, default=0, metavar="LIMIT",
                    help="limit attempts for minimum moves or subsets per pivot")
    ap.add_argument("--edits", type=Path, help="icf-survivors move/drop TSV, retaining all mapped entries")
    ap.add_argument("--override", type=Path, help="icf-survivors key overrides TSV")
    args = ap.parse_args(argv)
    if bool(args.from_log) != bool(args.reference_map):
        ap.error("use --from-log and --reference-map together")
    if args.enumerate < 0:
        ap.error("expected a nonnegative enumeration limit")
    if args.vary_unmapped and not (args.upper or args.lower):
        ap.error("--vary-unmapped requires --upper or --lower")
    try:
        if args.from_log:
            write_array(args.array, *capture(args.from_log, args.reference_map))
        array, target = read_array(args.array)
        if args.edits:
            array = icf.apply_edits(array, args.edits.read_text().splitlines())
        if args.override:
            keys = icf.read_keys(args.override)
            for s in array:
                s.size, s.relocs = keys.pop(s.ident, s.key)
            if keys:
                raise ValueError(f"override names an absent section: {next(iter(keys))}")
        describe(array, target, args.groups, args.enumerate,
                 upper=args.upper, lower=args.lower, vary=args.vary_unmapped)
    except (OSError, ValueError, StopIteration) as exc:
        ap.error(str(exc) or "missing section")
    return 0

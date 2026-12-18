"""Solve the visible order constraints on VC6's ICF array offline.

    homm3 verify icf-array build/stock.tsv --from-log STOCK.link.log --reference-map EXACT.map
    homm3 verify icf-array build/stock.tsv --enumerate 100
    homm3 verify icf-array build/stock.tsv --edits MOVES.tsv --groups
    homm3 verify icf-array build/probe.tsv --upper 4435 --vary-unmapped inline --enumerate 2048
    homm3 verify icf-array build/probe.tsv --upper 4422 --key-ranges projected
    homm3 verify icf-array build/probe.tsv --upper 4422 --fold-ranks 0x50ac00 0x54d330
    homm3 verify icf-array build/stock.tsv --solve --enumerate 150 --vary-unmapped inline --max-drops 2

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
from dataclasses import dataclass, replace
from functools import cache
from itertools import product
from math import comb
from operator import gt, lt
from pathlib import Path

from homm3.verify import icf_survivors as icf
from homm3.verify.import_slots import qsort_indices, qsort_order, qsort_partition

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


def placements(choices, winners, *, swaps=None):
    """Count increasing selections and minimize changes to stock winners.
    Adjacent groups may interleave. Optionally reconstruct one minimum
    plan of (address, stock slot, replacement slot) triples."""
    states = {-1: (1, 0)}
    trace = []
    for va in sorted(choices):
        new = {}
        parents = {}
        for i in choices[va]:
            prior = [j for j in states if j < i]
            if prior:
                j = min(prior, key=lambda p: states[p][1])
                changes = states[j][1] + (i != winners[va])
                new[i] = sum(states[p][0] for p in prior), changes
                if swaps is not None:
                    parents[i] = j
        if swaps is not None:
            trace.append((va, parents))
        states = new
    i = min(states, key=lambda p: states[p][1])
    total, cost = sum(n for n, _ in states.values()), states[i][1]
    if swaps is not None:
        plan = []
        for va, parents in reversed(trace):
            if i != winners[va]:
                plan.append((va, winners[va], i))
            i = parents[i]
        swaps.extend(reversed(plan))
    return total, cost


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


def optional_owners(array, labels, vary, library, moves=()):
    """Keep associated exception code with its parent. A+B ties two
    otherwise separate emissions to the same source hypothesis."""
    roots = {}
    grouped = set()
    for arg in vary:
        if arg == "inline":
            for i in range(library):
                if array[i].selection == 2 and i not in labels:
                    roots.setdefault(i, i)
            continue
        group = list(map(int, str(arg).split("+")))
        for i in group:
            if not 0 <= i < len(array) or array[i].selection == icf.SELECT_ASSOCIATIVE:
                raise ValueError(f"expected a parent section at slot {i}")
            if len(group) == 1:
                roots.setdefault(i, i)
                continue
            if i in moves or i in grouped:
                raise ValueError(f"conflicting choices for grouped slot {i}")
            grouped.add(i)
            roots[i] = group[0]
    roots.update((i, i) for i in moves)
    optional = set(roots.values())
    parents = {array[i].ident: root for i, root in roots.items()}
    owner = [parents.get((s.module, s.assoc), i) if s.selection == icf.SELECT_ASSOCIATIVE else roots.get(i, i)
             for i, s in enumerate(array)]
    if owner[0] in optional or any(owner[i] in optional for i in labels):
        raise ValueError("the first slot and mapped sections must remain present")
    return optional, owner


def projection(keys, optional, owner, pivot, side, *, spare=0):
    """For the upper side, if the suffix has more strict lows than the
    prefix has strict highs, the right scan cannot reach the prefix.
    The left scan skips every prefix key <= pivot. Removing those slots
    preserves the whole right subarray, including ties. Reverse scans
    and comparisons to preserve the left subarray for the lower side.
    """
    key = keys[pivot]
    slots = list(range(len(keys)))
    slots[0], slots[pivot] = slots[pivot], slots[0]
    if side == "upper":
        wanted, other = gt, lt
        scan = slots[1:]
    else:
        wanted, other = lt, gt
        scan = slots[:0:-1]
    # Reserve one guaranteed opposite key beyond all possible exchanges.
    remaining = sum(other(k, key) and owner[i] not in optional for i, k in enumerate(keys))
    keep = []
    cut = 0
    for i in scan:
        take = wanted(keys[i], key)
        reserve = other(keys[i], key) and owner[i] not in optional
        if remaining - reserve <= len(keep) + take + spare:
            break
        if take:
            keep.append(i)
        remaining -= reserve
        cut += 1
    projected = keep + scan[cut:]
    if side == "lower":
        projected.reverse()
    active = sorted(optional.intersection(owner[i] for i in projected))
    return cut, projected, active


def replay_side(projected, pivot, owner, omit, keys, targets):
    trial = [pivot] + [i for i in projected if owner[i] not in omit]
    if len(trial) <= icf.CUTOFF:
        raise ValueError("projected array too short for the first partition")
    # Undo just the opening swap so the ordinary sorter starts with
    # the hypothesized pivot. Its recursive pivots are unconstrained.
    mid = len(trial) // 2
    trial[0], trial[mid] = trial[mid], trial[0]
    seen = set()
    first = min((keys[i] for i in targets), default=None)
    for i in qsort_indices([keys[i] for i in trial], trial, first_key=first):
        if i in targets and targets[i] not in seen:
            seen.add(targets[i])
            yield targets[i], i


@dataclass
class UnknownKey:
    """Increase a single packed (size, relocs) key from value through end.

    Record only comparisons that could change as the value increases.
    In particular, <= and < stop on different sides of an exact tie.
    """
    value: int
    end: int = (1 << 48) - 1

    def __le__(self, other):
        if other is self:
            return True
        if self.value <= other:
            self.end = min(self.end, other)
            return True
        return False

    def __lt__(self, other):
        if other is self:
            return False
        if self.value < other:
            self.end = min(self.end, other - 1)
            return True
        return False

    def __gt__(self, other):
        return not self <= other

    def __ge__(self, other):
        return not self < other


def key_ranges(keys, pivot, side, labels, targets, possible, library, choices):
    """Check one unknown key at a time, keeping identities and references fixed."""
    if not targets:
        raise ValueError(f"no fold groups strictly on the {side} side of slot {pivot}")
    owner = list(range(len(keys)))
    # One changed key can take away a supplier or require one more swap.
    # Leave room for either event even when the changed key crosses the pivot.
    _, projected, _ = projection(keys, set(), owner, pivot, side, spare=1)
    scopes = {
        "projected": (i for i in projected if i < library),
        "game": range(library),
        "library": range(library, len(keys)),
    }
    if len(choices) == 1 and choices[0] in scopes:
        slots = [i for i in scopes[choices[0]] if i not in labels and i != pivot]
    else:
        slots = sorted(set(map(int, choices)))
    if any(not 0 <= i < len(keys) or i in labels or i == pivot for i in slots):
        raise ValueError("key ranges require unmapped slots other than the pivot")
    # In the opening swap slot zero goes to the pivot's original position.
    # Skipped slots in the same gap all give exactly the same restored
    # array, since none of them carries a target address.
    def position(slot):
        return pivot if slot == 0 else slot

    visible = set(projected)
    searches = []
    gaps = defaultdict(list)
    for i in slots:
        if i in visible:
            searches.append((None, [i]))
        else:
            gaps[bisect_left(projected, position(i), key=position)].append(i)
    searches.extend(gaps.items())
    print(f"[icf] pivot {pivot}, {len(set(targets.values()))} {side} groups, "
          f"distinct key searches {len(searches)} for {len(slots)} slot{'s' if len(slots) != 1 else ''}")
    total = passed = 0
    for gap, same in searches:
        i = same[0]
        rows = projected if gap is None else projected[:gap] + [i] + projected[gap:]
        saved = keys[i]
        start = 1 << 16  # a nonempty COFF contribution
        allowed = []
        while start < 1 << 48:
            key = keys[i] = UnknownKey(start)
            wins = replay_side(rows, pivot, owner, set(), keys, targets)
            if all(slot in possible[va] for va, slot in wins):
                lo = allowed.pop()[0] if allowed and allowed[-1][1] + 1 == start else start
                allowed.append((lo, key.end))
            total += 1
            start = key.end + 1
        keys[i] = saved
        if allowed:
            passed += len(same)
            for slot in same:
                for lo, hi in allowed:
                    print(f"  slot {slot}: {divmod(lo, 65536)} through {divmod(hi, 65536)}")
    print(f"[icf] {total:,} comparison intervals, slots with a key passing "
          f"the {side} winner checks {passed}/{len(slots)}")


def partition_folds(array, labels, possible, folded, pivot, side, vary, limit, ranges=(),
                    ranks=(), keep=()):
    if not 0 <= pivot < len(array):
        raise ValueError(f"absent pivot slot {pivot}")
    library = next((i for i, s in enumerate(array) if ".lib(" in s.module.lower()), len(array))
    if ranks:
        from homm3.verify import icf_rank
        return icf_rank.report(array, labels, possible, pivot, library, ranks, keep)
    key = array[pivot].key
    wanted = gt if side == "upper" else lt
    keys = [(s.size << 16) | s.relocs for s in array]
    selected = {va for va in folded if wanted(array[possible[va][0]].key, key)}
    targets = {i: va for i, va in labels.items() if va in selected}
    if ranges:
        return key_ranges(keys, pivot, side, labels, targets, possible, library, ranges)
    optional, owner = optional_owners(array, labels, vary, library)
    if owner[pivot] in optional:
        raise ValueError(f"the pivot at slot {pivot} must remain present")
    cut, projected, active = projection(keys, optional, owner, pivot, side)
    trials = 1 << len(active)
    if trials > max(1, limit):
        raise ValueError(f"pivot {pivot} needs --enumerate {trials} for {len(active)} variable slots")
    counts = Counter()
    always = selected.copy()
    for mask in product((False, True), repeat=len(active)):
        omit = {i for i, drop in zip(active, mask) if drop}
        wins = dict(replay_side(projected, pivot, owner, omit, keys, targets))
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


def omissions(active, weights, delta, budget, drops, rejected, outer):
    """Branch on visible parents first. Count the hidden completions
    of each branch without materializing them unless the side passes.

    With L and R slots omitted to the left and right of original slot m,
    m - L == (n - L - R) // 2 iff L - R is 2*m - n or 2*m - n + 1.
    Each parent's signed weight accounts for all its associated slots.
    """
    # Within either set, try the current positions with all permitted
    # omissions before testing an alternative first emitter.
    parents = sorted(active, key=drops.__contains__) + sorted(
        weights.keys() - set(active), key=lambda i: (i in drops, i))

    outer_delta, outer_weights = outer

    @cache
    def count(k, need, left, prior):
        if k == len(parents):
            return int(need in (0, -1) and prior in (0, -1))
        total = count(k + 1, need, left, prior)
        i = parents[k]
        cost = int(i in drops)
        if left >= cost:
            total += count(k + 1, need - weights[i], left - cost, prior - outer_weights.get(i, 0))
        return total

    omitted = set()

    def walk(k, need, left, prior):
        ways = count(k, need, left, prior)
        if not ways or (k == len(active) and rejected(omitted, ways)):
            return
        if k == len(parents):
            yield omitted.copy()
            return
        yield from walk(k + 1, need, left, prior)
        i = parents[k]
        cost = int(i in drops)
        if left >= cost:
            omitted.add(i)
            yield from walk(k + 1, need - weights[i], left - cost, prior - outer_weights.get(i, 0))
            omitted.remove(i)

    yield from walk(0, delta, budget, outer_delta)
    count.cache_clear()


def family_orders(array, labels, layers, limit):
    """VC6 emits exception code immediately after its parent. Enumerate
    placements of the whole block, never gaps inside one."""
    blocks = []
    for i, s in enumerate(array):
        if s.selection != icf.SELECT_ASSOCIATIVE:
            blocks.append([i])
        elif not blocks or array[blocks[-1][0]].ident != (s.module, s.assoc) or i in labels:
            raise ValueError(f"{s.ident}: expected unmapped exception code following its parent")
        else:
            blocks[-1].append(i)
    if len(layers) == len(set(labels.values())):
        yield list(range(len(array)))
        return
    heads = [block[0] for block in blocks]
    mapped = {j: labels[i] for j, i in enumerate(heads) if i in labels}
    for order, _, _ in variants([array[i] for i in heads], mapped, layers, limit):
        yield [i for j in order for i in blocks[j]]


def alternative_copies(array, labels, folded, before):
    """Alternative first emitters, named by original slots. Each choice
    places one inline family just once. The destination marks a
    gap in the input, without changing the saved identity of the copy."""
    moves = {}
    for pair in before:
        src, dst = map(int, pair.split(":"))
        if (src in moves or not 0 < dst < len(array) or not 0 < src < len(array) or src == dst
                or (src in labels and labels[src] not in folded)
                or array[src].selection != 2 or array[dst].selection == icf.SELECT_ASSOCIATIVE):
            raise ValueError(f"{pair}: expected an unmapped or folded inline and another parent slot")
        if dst > src:
            run = array[src + 1:dst]
            if (not any(s.selection == 2 for s in run)
                    or any(s.module != array[src].module or s.selection not in (2, icf.SELECT_ASSOCIATIVE)
                           for s in run)):
                raise ValueError(f"{pair}: a later position must stay in the same inline run")
        moves[src] = dst
    return moves


def expand_choices(order, parents, moves):
    """Represent both positions in one stream. Owner -i marks the
    alternate copy of family i. Exactly one of i and -i will be omitted."""
    families = defaultdict(list)
    for i in order:
        if parents[i] in moves:
            families[parents[i]].append(i)
    insert = defaultdict(list)
    for src, dst in moves.items():  # retain requested order within a gap
        insert[dst].extend(families[src])
    expanded, owner = [], []
    for i in order:
        for j in insert.get(i, ()):
            expanded.append(j)
            owner.append(-parents[j])
        expanded.append(i)
        owner.append(parents[i])
    return expanded, owner


def cheaper_side(keys, owner, variable, pivot, max_slots, group_keys):
    """Only groups strictly on the chosen side are independent of
    hidden choices. Fall back to the full replay for short arrays."""
    best = None
    for side, wanted in (("lower", lt), ("upper", gt)):
        selected = {va for va, key in group_keys.items() if wanted(key, keys[pivot])}
        if not selected or not variable:
            continue
        _, projected, visible = projection(keys, variable, owner, pivot, side)
        if len(projected) + 1 - max_slots <= icf.CUTOFF:
            continue
        active = {abs(i) for i in visible} - {abs(owner[pivot])}
        if best is None or len(active) < len(best[0]):
            best = sorted(active), projected, selected
    return best or ([], [], set())


@dataclass
class PivotCase:
    first: int
    pivot: int
    forced: set[int]
    delta: int
    weights: dict[int, int]
    outer: tuple[int, dict[int, int]]
    active: list[int]
    projected: list[int]
    selected: set[int]

    def hide_equivalent_moves(self, keys, owner, moves, variable, targets, possible):
        """A move can leave the entire selected side unchanged. Keep both
        positions in the midpoint count and in any eventual full replay."""
        if not targets or not moves:
            return
        pivot = keys[self.pivot]
        opposite = lt if keys[next(iter(targets))] > pivot else gt
        positions = defaultdict(list)
        for j, i in enumerate(self.projected):
            if abs(owner[i]) in moves:
                positions[abs(owner[i])].append(j)

        def observable(i):
            # Strictly opposite keys all behave alike in this partition.
            # Ties can enter either side, so keep their exact positions.
            if opposite(keys[i], pivot):
                return None
            va = targets.get(i)
            return keys[i], va, va is not None and i in possible[va]

        def equivalent(slot):
            indices = positions.get(slot)
            if not indices or len(indices) % 2:
                return False
            span = self.projected[indices[0]:indices[-1] + 1]

            def placement(omit):
                # Retain other variable owners so the equivalence still
                # holds if another family is removed.
                return [(owner[i] if owner[i] in variable and abs(owner[i]) != slot else None, observable(i))
                        for i in span if owner[i] != omit]

            return placement(slot) == placement(-slot)

        self.active = [i for i in self.active if not equivalent(i)]

    def placement_counts(self):
        """For binary moves, count feasible visible masks and all completions.
        A mask with many hidden completions needs only one side replay.
        """
        def sums(slots):
            counts = Counter({(0, 0): 1})
            for i in slots:
                a, b = self.weights[i], self.outer[1].get(i, 0)
                counts.update({(x + a, y + b): n for (x, y), n in counts.items()})
            return counts

        hidden = sums(self.weights.keys() - set(self.active))
        masks = total = 0
        for (x, y), n in sums(self.active).items():
            ways = sum(hidden[self.delta - x + dx, self.outer[0] - y + dy]
                       for dx in (0, 1) for dy in (0, 1))
            if ways:
                masks += n
                total += n * ways
        return masks, total

    def signature(self, keys, owner, variable, targets, possible):
        return (self.delta, tuple(sorted(self.weights.items())), tuple(self.forced), keys[self.pivot],
                self.outer[0], tuple(sorted(self.outer[1].items())),
                tuple(keys[i] for i in self.projected),
                tuple((j, owner[i]) for j, i in enumerate(self.projected) if owner[i] in variable),
                tuple((j, targets[i], i in possible[targets[i]])
                      for j, i in enumerate(self.projected) if i in targets))


def midpoint_cases(keys, owner, variable, max_slots, group_keys, *, left=None):
    """If the first partition sends all folds left and all variable
    rows are skipped by the left scan, deleting them commutes with the
    partition. Look one level deeper with both midpoint constraints.
    All returned slots still refer to the original expanded input."""
    n = len(keys)
    slots = [(i, o) for i, o in enumerate(owner) if o in variable]
    for pivot in range((n - max_slots) // 2, (n + max_slots) // 2 + 1):
        weight = Counter()
        for i, o in slots:
            weight[o] += 1 if i < pivot else -1
        # Default placement omits the alternate copies (negative owners).
        # A pivot in one of those copies forces the reverse choice.
        forced = {-owner[pivot]} if owner[pivot] < 0 else set()
        delta = 2 * pivot - n - sum(weight[o] for o in variable if o < 0)
        weights = {o: weight[o] - weight[-o] for o in variable if o > 0}
        delta -= sum(weights[i] for i in forced)
        weights.pop(abs(owner[pivot]), None)
        minimum = sum(min(0, w) for w in weights.values())
        maximum = sum(max(0, w) for w in weights.values())
        if minimum > delta + 1 or maximum < delta:
            continue
        if (left is None and slots and n - max_slots > icf.CUTOFF
                and owner[pivot] not in variable and group_keys
                and keys[pivot] > max(group_keys.values())
                and not projection(keys, variable, owner, pivot, "upper")[2]):
            indices = list(range(n))
            split, _ = qsort_partition(keys.copy(), indices, 0, n - 1, pivot)
            indices = indices[:split]
            if split - max_slots > icf.CUTOFF:
                yield from midpoint_cases(
                    [keys[i] for i in indices], [owner[i] for i in indices],
                    variable, max_slots, group_keys, left=(indices, pivot, delta, weights))
                continue
        active, projected, selected = cheaper_side(keys, owner, variable, pivot, max_slots, group_keys)
        if left is None:
            first = pivot
            outer = (0, {})
        else:
            indices, first, prior, prior_weights = left
            outer = (prior - sum(prior_weights[i] for i in forced), prior_weights)
            pivot = indices[pivot]
            projected = [indices[i] for i in projected]
        yield PivotCase(first, pivot, forced, delta, weights, outer, active, projected, selected)


def solve(array, labels, layers, folded, limit, vary, max_drops, save, before, *,
          quiet=False, case_budget=None):
    """Find a stock sort giving the entire mapped address order.
    Only drop unmapped families. Index every hypothesis by input slot
    before the minimum moves so the same requests work across orders.
    """
    library = next((i for i, s in enumerate(array) if ".lib(" in s.module.lower()), len(array))
    moves = alternative_copies(array, labels, folded, before)
    fixed = {i: va for i, va in labels.items() if i not in moves}
    optional, original_owner = optional_owners(array, fixed, vary, library, moves)
    drops = optional - moves.keys()
    if case_budget is not None and (drops or not quiet):
        raise ValueError("case budgets require a binary placement search with separate results")
    variable = optional | {-i for i in moves}
    budget = len(drops) if max_drops is None else min(max_drops, len(drops))
    subsets = (1 << len(moves)) * sum(comb(len(drops), k) for k in range(budget + 1))
    sizes = Counter(i for i in original_owner if i in optional)
    added = sum(sizes.pop(i) for i in moves)
    max_slots = added + sum(n for _, n in sizes.most_common(budget))
    addresses = sorted(set(labels.values()))
    group_keys = {va: (array[i].size << 16) | array[i].relocs for i, va in labels.items() if va in folded}
    if len(layers) < len(addresses) and not limit:
        raise ValueError("use --enumerate LIMIT to allow minimum within-module moves")
    if not quiet:
        print(f"[icf] {len(moves)} alternative positions, {len(drops)} omission groups, "
              f"at most {budget} omissions, {subsets:,} combinations per order")
    replays = full = orders = 0
    excluded = defaultdict(Counter)
    # A cached rejection concerns just one side. Equal signatures have
    # identical sort keys, optional masks and eligible members in that
    # projection, and exactly the same midpoint constraint.
    failed = {}
    for base in family_orders(array, labels, layers, limit):
        orders += 1
        order, owner = expand_choices(base, original_owner, moves)
        # Both positions of a folded copy participate here. This
        # overestimates viable slots. Full replay keeps exactly one
        # position and checks even the coupled address choices.
        candidate = {j: labels[i] for j, i in enumerate(order) if i in labels}
        _, possible = longest(candidate)
        rows = [array[i] for i in order]
        keys = [(s.size << 16) | s.relocs for s in rows]
        checked = 0
        for case in midpoint_cases(keys, owner, variable, max_slots, group_keys):
            def omitted(chosen):
                removed = chosen | case.forced
                return removed | {-i for i in moves if i not in removed}

            targets = {i: va for i, va in candidate.items() if va in case.selected}
            case.hide_equivalent_moves(keys, owner, moves, variable, targets, possible)
            signature = case.signature(keys, owner, variable, targets, possible)
            failures = excluded[order[case.first]]
            if signature in failed:
                previous = failed[signature]
                checked += sum(previous.values())
                failures.update(previous)
                continue
            if case_budget is not None:
                masks, total = case.placement_counts()
                if masks > case_budget:
                    checked += total
                    failures["deferred"] += total
                    print(f"[icf] deferred pivot {order[case.first]}, split {order[case.pivot]},"
                          f" {total:,} subsets requiring {masks:,} side replays")
                    continue
            pruned = Counter()

            def reject(choices, ways):
                nonlocal replays
                if not case.selected:
                    return False
                replays += 1
                wins = replay_side(case.projected, case.pivot, owner, omitted(choices), keys, targets)
                for va, i in wins:
                    if i not in possible[va]:
                        pruned[va] += ways
                        return True
                return False

            initial_full = full
            for choices in omissions(case.active, case.weights, case.delta, budget, drops, reject, case.outer):
                full += 1
                omit = omitted(choices)
                kept = [i for i, o in enumerate(owner) if o not in omit]
                if kept[len(kept) // 2] != case.first:
                    raise ValueError("midpoint disagrees with omission counts")
                rank = qsort_order([keys[i] for i in kept])
                wins = winners_for((kept[i] for i in rank), candidate)
                if any(wins[a] >= wins[b] for a, b in zip(addresses, addresses[1:])):
                    continue
                print(f"[icf] solution in order {orders}, original pivot slot {order[case.first]}, "
                      f"{len(kept)} entries, {len(wins)} ordered addresses")
                dropped = omit & drops
                print("  omitted parents:", *(i for i, o in enumerate(original_owner)
                                             if o in dropped and array[i].selection != icf.SELECT_ASSOCIATIVE))
                if moves:
                    print("  moved before:", *(f"{i}:{moves[i]}" for i in moves if i in omit))
                if orders > 1 or len(layers) < len(addresses):
                    print("  minimum moves (new=old):", *(f"{j}={i}" for j, i in enumerate(base) if i != j))
                if save:
                    write_array(save, [rows[i] for i in kept], {array[i].ident: va for i, va in labels.items()})
                return
            if full == initial_full:
                failed[signature] = pruned
            checked += sum(pruned.values()) + full - initial_full
            failures.update(pruned)
            if full > initial_full:
                failures[None] += full - initial_full
        if checked != subsets:
            raise ValueError(f"incomplete midpoint search, covered {checked} of {subsets} subsets")
    if quiet:
        return orders * subsets, replays, full, excluded
    print(f"[icf] no solution in {orders} orders × {subsets:,} combinations = {orders * subsets:,} trials, "
          f"{replays:,} side replays, {full:,} full replays")
    for slot, counts in sorted(excluded.items()):
        if counts:
            va, freq = counts.most_common(1)[0]
            reason = "full order" if va is None else f"{va:#x}"
            print(f"  pivot {slot} {array[slot].key}, {sum(counts.values()):,} trials, "
                  f"most frequent first conflict {reason} ({freq:,})")


def describe(array, target, groups, limit, *, upper=(), lower=(), vary=(),
             search=False, max_drops=None, save=None, before=(), ranges=(),
             ranks=(), keep=()):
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
    if search:
        return solve(array, labels, layers, folded, limit, vary, max_drops, save, before)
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
                            "upper" if upper else "lower", vary, limit, ranges, ranks, keep)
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
    view.add_argument("--solve", action="store_true",
                      help="seek the first array whose stock winners satisfy all mapped addresses")
    view.add_argument("--upper", type=int, nargs="+", metavar="SLOT",
                      help="condition on each zero-based first pivot and check larger folds")
    view.add_argument("--lower", type=int, nargs="+", metavar="SLOT",
                      help="condition on each zero-based first pivot and check smaller folds")
    variation = ap.add_mutually_exclusive_group()
    variation.add_argument("--vary-unmapped", nargs="+", default=(), metavar="SLOT",
                           help="vary parent slots, A+B together, or 'inline' (unmapped selection 2 before libraries)")
    variation.add_argument("--key-ranges", nargs="+", default=(), metavar="SLOT",
                           help="vary one unmapped key at a time by slot, 'game', 'library' or 'projected' (visible game slots)")
    variation.add_argument("--fold-ranks", nargs="+", type=lambda x: int(x, 0), metavar="VA",
                           help="find possible first copies under neighbouring inline swaps above --upper")
    ap.add_argument("--keep-pairs", nargs="+", default=(), metavar="I:J",
                    help="exclude these neighbouring swaps from --fold-ranks")
    ap.add_argument("--max-drops", type=int, help="omit at most this many groups in --solve")
    ap.add_argument("--try-before", nargs="+", default=(), metavar="SRC:DST",
                    help="try each folded or unmapped inline family at its current position or before DST")
    ap.add_argument("--save-solution", type=Path, help="write the first feasible --solve array to this TSV")
    ap.add_argument("--enumerate", type=int, default=0, metavar="LIMIT",
                    help="limit attempts for minimum moves or subsets per pivot")
    ap.add_argument("--edits", type=Path, help="icf-survivors move/drop TSV, retaining all mapped entries")
    ap.add_argument("--override", type=Path, help="icf-survivors key overrides TSV")
    args = ap.parse_args(argv)
    if bool(args.from_log) != bool(args.reference_map):
        ap.error("use --from-log and --reference-map together")
    if args.enumerate < 0:
        ap.error("expected a nonnegative enumeration limit")
    if args.vary_unmapped and not (args.upper or args.lower or args.solve):
        ap.error("--vary-unmapped requires --upper, --lower or --solve")
    if args.key_ranges and not (args.upper or args.lower):
        ap.error("--key-ranges requires --upper or --lower")
    if args.fold_ranks and not args.upper:
        ap.error("--fold-ranks requires --upper")
    if args.keep_pairs and not args.fold_ranks:
        ap.error("--keep-pairs requires --fold-ranks")
    if (args.max_drops is not None or args.save_solution or args.try_before) and not args.solve:
        ap.error("--max-drops, --try-before and --save-solution require --solve")
    if args.max_drops is not None and args.max_drops < 0:
        ap.error("expected a nonnegative omission limit")
    try:
        if args.from_log:
            write_array(args.array, *capture(args.from_log, args.reference_map))
        array, target = read_array(args.array)
        if args.edits:
            array = icf.apply_edits(array, args.edits.read_text().splitlines())
        keep = set()
        for pair in args.keep_pairs:
            try:
                i, j = map(int, pair.split(":"))
            except ValueError:
                raise ValueError(f"expected a pair I:J, got {pair!r}") from None
            if not 0 <= i < j < len(array):
                raise ValueError(f"expected two increasing slot numbers in {pair}")
            keep.add((i, j))
        if args.override:
            keys = icf.read_keys(args.override)
            for s in array:
                s.size, s.relocs = keys.pop(s.ident, s.key)
            if keys:
                raise ValueError(f"override names an absent section: {next(iter(keys))}")
        describe(array, target, args.groups, args.enumerate,
                 upper=args.upper, lower=args.lower, vary=args.vary_unmapped,
                 search=args.solve, max_drops=args.max_drops, save=args.save_solution,
                 before=args.try_before, ranges=args.key_ranges, ranks=args.fold_ranks, keep=keep)
    except (OSError, ValueError, StopIteration) as exc:
        ap.error(str(exc) or "missing section")
    return 0

"""Multi-position search for VC6 inline families on a saved ICF array.

Keep the position of each ordinary definition. Each alternative of a
source block emits its parents and their associated records exactly once.
Address propagation and pivot projection are relaxations. Only a complete
stock sort of a single assignment can produce a solution.
"""
from __future__ import annotations

from collections import Counter, defaultdict
from dataclasses import dataclass
from functools import cache
from itertools import product
import json
from math import prod
from operator import gt, lt

from homm3.verify import icf_array as model
from homm3.verify import icf_native as native
from homm3.verify import icf_rank

ASSOC = model.icf.SELECT_ASSOCIATIVE


def positions(array, labels, info, data, args):
    # No assumed winners. Even a currently viable winner may have another
    # position. Ordinary address order later removes impossible choices.
    gaps, _ = native.native_gaps(array, labels, {}, data, info, paired=args.paired,
                                 extra=args.extra, tails=True, later=True, domains=True)
    by_module = defaultdict(list)
    for i, s in enumerate(array[:len(info)]):
        if s.selection != ASSOC:
            by_module[s.module].append(i)
    choices = {}
    for i, row in enumerate(info):
        if array[i].selection != 2:
            continue
        options = {i: "current"}
        choices[i] = options
        if not i:
            continue
        for j in gaps.get(i, ()):
            options[j] = "SoD interval"
        # A second object really emitted this symbol. Its section number
        # brackets the position even if no copy survived there. Do not
        # invent a slot through a reordered stretch of the object.
        sites = row.get("sites", ())
        required = any(s["module"] == array[i].module and s["users"] for s in sites)
        for site in sites:
            m = site["module"]
            if "section" not in site or m == array[i].module or not by_module[m]:
                continue
            if not args.all_copies:
                # With the recorded local references and header visibility
                # retained, a later object cannot replace the first copy.
                if required or ("units" in row and m not in row["units"]):
                    continue
            slots = by_module[m]
            before = [j for j in slots if array[j].ident[1] < site["section"]]
            after = [j for j in slots if array[j].ident[1] > site["section"]]
            end = slots[-1] + 1
            while end < len(info) and array[end].selection == ASSOC:
                end += 1
            j = min(after, default=end)
            if j and j != i and max(before, default=-1) < j:
                options[j] = f'{m} section {site["section"]}'
    return choices


def preserve_order(array, info, choices):
    """Keep local pairs on which SoD and the optimized stream agree.
    A displaced debug neighbour can hide closer anchors in address
    order. Only constrain the relative order of copies in the same TU.
    """
    anchors = defaultdict(list)
    for i, row in enumerate(info):
        if row.get("placement") == array[i].module:
            anchors[array[i].module].append((i, row["od"]))
    excluded = defaultdict(dict)
    for i, options in choices.items():
        if len(options) == 1 or not info[i].get("od"):
            continue
        m = array[i].module
        va = info[i]["od"]
        lo = max((j for j, v in anchors[m] if j < i and v < va), default=-1)
        hi = min((j for j, v in anchors[m] if j > i and v > va), default=len(info))
        for j in list(options):
            if j != i and array[j].module == m and not lo < j <= hi:
                excluded[i][j] = lo if j <= lo else hi
                del options[j]
    return excluded


def reference_bounds(array, labels, info, choices, mode, typed=()):
    """Keep local relocation counts by final VA, allowing the names of
    identical callees to change. Every first definition must have at
    least one reference of its own. Reserve only unavoidable first
    copies. Losing definitions and still optional arrivals are free.
    """
    incoming = Counter()
    reviewed = Counter()
    keep = set()
    for spec in typed:
        module, _, va = spec.rpartition(":")
        if not module or not va:
            raise ValueError(f"{spec}: expected MODULE:VA")
        keep.add((module, int(va, 0)))
    destinations = {}
    pinned = set()
    templates = {array[i].symbol for i, row in enumerate(info)
                 if row.get("decoded", "").startswith("std::") and "<" in row["decoded"]}
    for i, row in enumerate(info):
        if i not in labels:
            continue
        for site in row.get("sites", ()):
            if "references" not in site:
                raise ValueError("recapture --objects to count individual COFF references")
            # A vector<int> insertion may call _Construct<int> twice.
            # Neither relocation can explain a different element type
            # if the template's callees are retained. The capture counts
            # individual relocations but lists each caller only once, so
            # leave sites with mixed callers unrestricted.
            key = site["module"], labels[i]
            if key in keep:
                # All references at this address in this TU have identified
                # receiver types. None can explain another specialization.
                reviewed[key] += site["references"]
                if site["references"]:
                    pinned.add((i, site["module"]))
            elif (mode == "templates" and site["users"]
                    and all(name in templates for _, name in site["users"])):
                pinned.add((i, site["module"]))
            else:
                incoming[site["module"], labels[i]] += site["references"]
        if i not in choices:
            continue
        module = array[i].module
        # A compiler helper can be present without a local use. Do not
        # assume a reference requirement for such an entry.
        if not any(s["module"] == module and s["references"] for s in row.get("sites", ())):
            continue
        for j, reason in choices[i].items():
            if j == i:
                dst = module
            elif reason == "SoD interval":
                dst = row.get("placement") or row["user_unit"]
            else:
                dst = reason.rsplit(" section ", 1)[0]
            destinations[i, j] = dst, labels[i]

    for module, va in sorted(keep):
        refs = reviewed[module, va]
        if not refs:
            raise ValueError(f"{module}:{va:#x}: no captured references")
        print(f"[domains] {module} {va:#x} retains {refs} typed references")
    excluded = defaultdict(dict)
    while True:
        mandatory = Counter()
        movable = []
        for i, gaps in choices.items():
            if (i, i) not in destinations:
                continue
            if all(destinations[i, j] == destinations[i, i] for j in gaps):
                if (i, array[i].module) not in pinned:
                    mandatory[destinations[i, i]] += 1
            else:
                movable.append(i)
        changed = False
        for i in movable:
            for j in list(choices[i]):
                key = destinations[i, j]
                if (key != destinations[i, i] and (i, key[0]) not in pinned
                        and mandatory[key] >= incoming[key]):
                    excluded[i][j] = (*key, incoming[key])
                    del choices[i][j]
                    changed = True
        if not changed:
            return excluded


def family(row):
    # Use the actual specialization. std::vector<int> and
    # std::vector<long> do not have a common declaration sequence.
    owner = row.get("owner", "")
    decoded = row.get("decoded", "")
    if owner.startswith("std::") and decoded.startswith(owner + "<"):
        depth = 0
        for j, ch in enumerate(decoded[len(owner):], len(owner)):
            depth += (ch == "<") - (ch == ">")
            if not depth:
                return decoded[:j + 1]
    return owner


def blocks(array, info, choices):
    """Model a consecutive class run entering the same gaps as a unit.
    Require positive order evidence and the same destination set. Never
    group unrelated operations just because their linker keys match."""
    groups = []
    previous = None
    for i, row in enumerate(info):
        if array[i].selection == ASSOC:
            continue
        if len(choices.get(i, ())) < 2:
            previous = None
            continue
        if previous is not None:
            p = info[previous]
            a, b = p.get("dc_line"), row.get("dc_line")
            dc = a and b and p.get("dc_file") == row.get("dc_file")
            if (array[previous].module == array[i].module
                    and family(row) and family(row) == family(p)
                    and p.get("od") and row.get("od") and p["od"] < row["od"]
                    and (not dc or a < b)
                    and choices[previous].keys() - {previous} == choices[i].keys() - {i}
                    and all(reason == "SoD interval" for slot in (previous, i)
                            for gap, reason in choices[slot].items() if gap != slot)):
                groups[-1].append(i)
                previous = i
                continue
        groups.append([i])
        previous = i
    # A caller and the helper it alone invokes in the new unit can
    # explain a single emission. Require the same gap and a common
    # definition header. Their current copies can be in distinct units.
    singles = [g[0] for g in groups if len(g) == 1]
    by_address = {info[g[0]]["od"]: g for g in groups if len(g) == 1 and info[g[0]].get("od")}
    linked = set()
    for i in singles:
        r = info[i]
        if len(choices[i]) != 2 or not native.body_header(r) or i in linked:
            continue
        gap, = choices[i].keys() - {i}
        if choices[i][gap] != "SoD interval" or array[i].module == array[gap].module:
            continue
        callers = {call[0] for call, m in zip(r.get("od_users", ()), r.get("callers", ()))
                   if m == array[gap].module}
        if len(callers) != 1:
            continue
        group = by_address.get(next(iter(callers)))
        if not group or len(group) != 1 or group[0] in linked:
            continue
        j = group[0]
        if (j != i and not any(len(g) > 1 and i == g[0] for g in groups)
                and native.body_header(info[j]) == native.body_header(r)
                and len(choices[j]) == 2 and choices[j].get(gap) == "SoD interval"
                and array[j].module != array[gap].module):
            group.append(i)
            linked.add(i)
    return [g for g in groups if g[0] not in linked]


@dataclass
class Layout:
    slots: list[int]
    owners: list[tuple[int, int] | None]
    labels: dict[int, int]
    possible: dict[int, list[int]]


def expand(array, labels, info, groups, choices):
    """One stream of conditional occurrences. (root, root) keeps the
    block in place. (root, gap) places it immediately before gap."""
    roots = {i: group[0] for group in groups for i in group}
    arrivals = defaultdict(list)
    for i, root in roots.items():
        for gap, reason in choices[i].items():
            if gap == i:
                continue
            # Multiple actual copies entering a gap follow COFF sections.
            # Debug-only arrivals retain their mutual Chinese order.
            if reason == "SoD interval":
                priority = (1, info[i]["od"])
            else:
                priority = (0, int(reason.rsplit(" ", 1)[1]))
            arrivals[gap].append((priority, i, (root, gap)))

    slots, owners = [], []

    def emit(i, tag):
        slots.append(i)
        owners.append(tag)
        j = i + 1
        while j < len(array) and array[j].selection == ASSOC:
            slots.append(j)
            owners.append(tag)
            j += 1

    for j, s in enumerate(array):
        if s.selection != ASSOC:
            for _, i, tag in sorted(arrivals.get(j, ())):
                emit(i, tag)
            root = roots.get(j)
            emit(j, None if root is None else (root, root))
    candidate = {j: labels[i] for j, i in enumerate(slots) if i in labels}
    layers, possible = model.longest(candidate)
    if len(layers) != len(set(labels.values())):
        raise ValueError(f"{len(layers)} addresses feasible even with all positions, check the input order")
    return Layout(slots, owners, candidate, possible)


def propagate(array, labels, info, choices, *, independent=False):
    """Every address needs at least one survivor. When all viable
    positions belong to the same decision it must supply one of them.
    Recompute the address bounds after each round of eliminations."""
    rounds = 0
    removed = defaultdict(dict)
    while True:
        if independent:
            groups = [[i] for i, options in choices.items() if len(options) > 1]
        else:
            groups = blocks(array, info, choices)
        layout = expand(array, labels, info, groups, choices)
        constraints = defaultdict(list)
        for va, js in layout.possible.items():
            support = {layout.owners[j] for j in js}
            if None not in support and len({root for root, _ in support}) == 1:
                root = next(iter(support))[0]
                constraints[root].append((va, {gap for _, gap in support}))
        changed = False
        for group in groups:
            root = group[0]
            for va, allowed in constraints[root]:
                for gap in list(choices[root].keys() - allowed):
                    if gap == root:
                        raise ValueError(f"input needs a move at {root}, supply a feasible starting order")
                    for i in group:
                        removed[i][gap] = va
                        del choices[i][gap]
                    changed = True
        if not changed:
            # Swapping two neighbours is one decision, even if both
            # positions have independent support. Check that no other
            # insertion can distinguish the two descriptions.
            arrivals = Counter(j for i, opts in choices.items() for j in opts if j != i)
            singles = {g[0] for g in groups if len(g) == 1}
            for i in singles:
                if (i + 1 in singles and set(choices[i]) == {i, i + 2}
                        and set(choices[i + 1]) == {i + 1, i}
                        and arrivals[i] == arrivals[i + 2] == 1 and not arrivals[i + 1]):
                    del choices[i][i + 2]
                    changed = True
        if not changed:
            return groups, layout, rounds, removed
        rounds += 1

def incompatible_pairs(array, info, choices, layout):
    """Two individually allowed moves can reverse the order of a pair
    when both move into the intervening gap. Test their joint positions."""
    arrivals = defaultdict(list)
    for i, tag in zip(layout.slots, layout.owners):
        if not tag or tag[0] == tag[1] or i not in choices:
            continue
        m = array[i].module
        if info[i].get("placement") == m and array[tag[1]].module == m:
            arrivals[m].append((i, info[i]["od"], tag))
    forbidden = set()
    for rows in arrivals.values():
        for j, (i, va, a) in enumerate(rows):
            for k, vb, b in rows[:j]:
                if i < k and va < vb and a[0] != b[0]:
                    forbidden.add(tuple(sorted((a, b))))
    return sorted(forbidden)


def connected_choices(opts, forbidden):
    """Enumerate only inside a connected set of order constraints.
    Unrelated decisions stay factored, even in a very large search."""
    graph = defaultdict(set)
    conflicts = defaultdict(set)
    for a, b in forbidden:
        graph[a[0]].add(b[0])
        graph[b[0]].add(a[0])
        conflicts[a].add(b)
        conflicts[b].add(a)
    done = set()
    for root in opts:
        if root in done:
            continue
        component = {root}
        pending = [root]
        while pending:
            for other in graph[pending.pop()] - component:
                component.add(other)
                pending.append(other)
        done.update(component)
        rows = [frozenset()]
        for i in sorted(component):
            rows = [picked | {tag} for picked in rows for tag in opts[i]
                    if picked.isdisjoint(conflicts[tag])]
        yield rows


def cost(picked):
    return sum(i != gap for i, gap in picked)


def pivots(stream, owners, choices, changes):
    """Count positions before each possible midpoint without enumerating
    assignments. A nested call sees the same optional rows on the left."""
    variable = sum(owners[i] is not None for i in stream)
    weight = Counter(owners[i] for i in stream)
    n = len(stream) - variable
    for root, tags in choices.items():
        sizes = {weight[tag] for tag in tags}
        if len(sizes) != 1:
            raise ValueError(f"{root}: alternative changes family size")
        n += sizes.pop()
    earlier = Counter()
    for j, i in enumerate(stream):
        if j > n // 2 + len(stream) - n:
            break
        if j >= n // 2:
            need = n // 2 - earlier[None]
            current = 0
            gains, losses = [], []
            for tags in choices.values():
                amounts = [earlier[tag] for tag in tags]
                current += amounts[0]
                gains.append(max(amounts) - amounts[0])
                losses.append(amounts[0] - min(amounts))
            # A bounded search cannot combine every block's largest
            # displacement. Reject unreachable pivots before projecting.
            shifts = gains if need > current else losses
            if abs(need - current) <= sum(sorted(shifts, reverse=True)[:changes]):
                yield j, (need, earlier.copy())
        earlier[owners[i]] += 1


def split_cases(keys, layout, choices, folds, changes=None):
    owners = layout.owners
    tags = set(owners) - {None}
    stream = list(range(len(keys)))
    for j, outer in pivots(stream, owners, choices, changes):
        if (owners[j] is None and keys[j] > max(folds.values())
                and not model.projection(keys, tags, owners, j, "upper")[2]):
            # All optional rows are skipped by the left scan. Removing
            # copies commutes with the partition, as in midpoint_cases.
            order = stream.copy()
            split, _ = model.qsort_partition(keys.copy(), order, 0, len(keys) - 1, j)
            left = order[:split]
            for k, inner in pivots(left, owners, choices, changes):
                yield j, left, k, outer, inner
        else:
            yield j, stream, j, outer, (0, Counter())


def masks(blocks, visible, outer, inner, changes, *, projected=None):
    """Sum hidden alternatives by both midpoint weights. Count only the
    visible masks admitting at least one hidden completion."""
    def hidden(block):
        return all(i not in visible for i, gap in block[0])

    order = sorted(blocks, key=hidden)
    n = sum(not hidden(block) for block in order)
    rows = [[(tags, sum(outer[1][t] for t in tags), sum(inner[1][t] for t in tags),
              cost(tags) if changes is not None else 0) for tags in block] for block in order]
    # Rank bounds only need the tags that survived the side projection.
    # Keep one representative per trace, but count the original assignments.
    weights = Counter()
    if projected is not None:
        for i in range(n):
            unique = {}
            for row in rows[i]:
                tags, a, b, edits = row
                rep = unique.setdefault((tags & projected, a, b, edits), row)
                weights[rep[0]] += 1
            rows[i] = list(unique.values())

    @cache
    def unchanged(start, stop):
        # A nonempty suffix with zero budget can only keep the original
        # positions. The count below already rejects a forced move there.
        original = [row[0] for row in rows[start:stop]]
        return (set().union(*(row[0] for row in original)), sum(row[1] for row in original),
                sum(row[2] for row in original))

    @cache
    def count(k, a, b, left):
        if a < 0 or b < 0 or left < 0:
            return 0, 0
        if k == len(rows):
            ok = int(a == b == 0)
            return ok, ok
        trials = ways = 0
        for tags, u, v, edits in rows[k]:
            partial, total = count(k + 1, a - u, b - v, left - edits)
            trials += partial
            ways += weights.get(tags, 1) * total
        return (trials if k < n else int(ways > 0)), ways

    def select(k, a, b, left, stop, picked, weight=1):
        _, ways = count(k, a, b, left)
        if not ways:
            return
        if k == stop:
            yield picked, ways * weight, (a, b, left)
        elif changes is not None and left == 0:
            kept, u, v = unchanged(k, stop)
            yield picked | kept, ways * weight, (a - u, b - v, left)
        else:
            for tags, u, v, edits in rows[k]:
                yield from select(k + 1, a - u, b - v, left - edits, stop, picked | tags,
                                  weight * weights.get(tags, 1))

    def completions(needs, picked):
        return select(n, *needs, len(rows), picked)

    defaults = set().union(*(block[0] for block in order[n:]))
    needed = outer[0], inner[0], changes or 0
    trials, ways = count(0, *needed)
    return trials, ways, select(0, *needed, n, set()), defaults, completions


def projection(layout, keys, folds, stream, pivot, opts, outer, inner, changes, blocks):
    """Find the cheaper projected side, accounting for the number of
    feasible choices per block. Strictly opposite keys have identical
    scan behaviour. Ties must retain their exact positions."""
    tags = set(layout.owners) - {None}
    local_keys = [keys[i] for i in stream]
    owners = [layout.owners[i] for i in stream]
    key = local_keys[pivot]
    best = None
    for side, wanted, opposite in (("upper", gt, lt), ("lower", lt, gt)):
        selected = {va for va, k in folds.items() if wanted(k, key)}
        if not selected:
            continue
        _, projected, _ = model.projection(local_keys, tags, owners, pivot, side)
        projected = [stream[j] for j in projected]
        if sum(layout.owners[i] is None for i in projected) < model.icf.CUTOFF:
            continue
        targets = {i: va for i, va in layout.labels.items() if va in selected}
        # In a run of equivalent fixed rows, either insertion produces
        # the same projected key/eligibility sequence. Retain the identity
        # of every other optional row, which can disappear independently.
        spans = defaultdict(list)
        for j, i in enumerate(projected):
            tag = layout.owners[i]
            if tag:
                spans[tag[0]].append(j)
        visible = set()
        for root, js in spans.items():
            alternatives = opts[root]
            if len(alternatives) < 2:
                continue
            if len({layout.owners[projected[j]] for j in js}) < len(alternatives):
                visible.add(root)
                continue
            span = projected[js[0]:js[-1] + 1]

            def trace(choice):
                for i in span:
                    tag = layout.owners[i]
                    if tag and tag[0] == root:
                        if tag != choice:
                            continue
                        tag = None
                    va = targets.get(i)
                    yield (tag, None if opposite(keys[i], key) else keys[i], va,
                           va is not None and i in layout.possible[va])

            first = list(trace(alternatives[0]))
            if any(list(trace(t)) != first for t in alternatives[1:]):
                visible.add(root)
        result = masks(blocks, visible, outer, inner, changes)
        if best is None or result[0] < best[0][0]:
            best = result, projected, targets
    return best or (masks(blocks, set(), outer, inner, changes), [], {})


def local_permutations(layout, rows, blocks, defaults, width, budget=None):
    """Keep local permutations independent of the long moves. If even
    one alternative changes which entries reach this side of the sort,
    branch on that decision first. Include associated rows in the test.
    """
    hits = defaultdict(list)
    for j, i in enumerate(rows):
        hits[layout.owners[i]].append((j, layout.slots[i]))
    branch = set()
    spans = []
    for block in blocks:
        if defaults & block[0]:
            continue
        occupied = [j for t in set().union(*block) for j, _ in hits[t]]
        if not occupied:
            continue
        lo, hi = min(occupied), max(occupied) + 1
        contents = {tuple(sorted(i for t in picked for _, i in hits[t])) for picked in block}
        if hi - lo > width or len(contents) != 1:
            branch.update(root for root, _ in block[0])
        else:
            spans.append((lo, hi, block))
    # A single family can join two otherwise independent local clusters.
    # Branch on the cheapest such family before expanding either cluster.
    def split(intervals):
        size = prod(len(block) for _, _, block in intervals)
        if not budget or size <= budget:
            clusters.append((intervals[0][0], max(hi for _, hi, _ in intervals),
                             [b for _, _, b in intervals]))
            return
        cuts = []
        for at in sorted({lo for lo, _, _ in intervals}):
            left = [s for s in intervals if s[1] <= at]
            right = [s for s in intervals if s[0] >= at]
            crossing = [s for s in intervals if s[0] < at < s[1]]
            if left and right:
                work = prod(len(b) for _, _, b in crossing) * sum(
                    prod(len(b) for _, _, b in side) for side in (left, right))
                cuts.append((work, crossing, left, right))
        if cuts:
            _, bridge, left, right = min(cuts, key=lambda cut: cut[0])
            split(left)
            split(right)
        else:
            bridge = intervals
        branch.update(root for _, _, block in bridge for root, _ in block[0])

    clusters = []
    pending = []
    end = 0
    for span in sorted(spans, key=lambda s: s[0]):
        if pending and span[0] >= end:
            split(pending)
            pending = []
        pending.append(span)
        end = max(end, span[1])
    if pending:
        split(pending)
    return branch, clusters


def local_orders(owners, rows, pivot, fixed, clusters):
    def keep(indices, chosen):
        return [i for i in indices if owners[i] is None or owners[i] in chosen]

    base = [pivot]
    alternatives = []
    prev = 0
    for lo, hi, cluster in clusters:
        base.extend(keep(rows[prev:lo], fixed))
        orders = [keep(rows[lo:hi], fixed.union(*picked)) for picked in product(*cluster)]
        alternatives.append((len(base), orders))
        base.extend(orders[0])
        prev = hi
    base.extend(keep(rows[prev:], fixed))
    return base, alternatives


def rank_bounds(layout, keys, blocks, outer, inner, pivot, rows, targets, defaults, ways, args):
    """Reject a whole family if one required fold has no eligible first
    member. Counts respect both midpoints and the change budget. Allowing
    every local permutation in the rank bound relaxes those constraints.
    The joint check additionally asks for one order within a sort key.
    Different keys can still have different witnesses.
    """
    branch, clusters = local_permutations(layout, rows, blocks, defaults, args.rank_bounds,
                                         args.case_budget)
    trials, total, choices, _, _ = masks(blocks, branch, outer, inner, args.max_changes,
                                         projected={layout.owners[i] for i in rows})
    if total != ways:
        raise ValueError("rank branches lost assignments")
    if args.case_budget is not None and trials > args.case_budget:
        return trials, None
    members = defaultdict(set)
    for i, va in targets.items():
        members[va].add(i)
    eligible = {va: set(layout.possible[va]) for va in members}
    # Prefer large folds with few eligible positions. Try successful
    # exclusions first in the following branches.
    order = sorted(members, key=lambda va: (len(eligible[va]), -len(members[va])))
    groups = []
    if args.joint_keys:
        by_key = defaultdict(list)
        for va in order:
            by_key[keys[min(members[va])]].append(va)
        closest = sorted(by_key, key=lambda key: abs(keys[pivot] - key))[:args.joint_keys]
        order = [va for key in closest for va in by_key[key]]
        for key in closest:
            same = tuple(by_key[key])
            if len(same) > 1:
                groups.append((same, set().union(*(members[v] for v in same)),
                               set().union(*(eligible[v] for v in same))))
    conflicts = Counter()
    rejected = Counter()
    covered = 0
    limit = args.case_budget if args.joint_keys else None

    def conflict(base, alternatives):
        for va in sorted(order, key=lambda va: -conflicts[va]):
            try:
                if not icf_rank.can_win(keys, base, alternatives, members[va], eligible[va],
                                        limit=limit):
                    return va
            except icf_rank.RankLimit:
                continue
        for same, entries, allowed in groups:
            try:
                if not icf_rank.can_win(keys, base, alternatives, entries, allowed,
                                        labels=targets, limit=limit):
                    return same
            except icf_rank.RankLimit:
                continue

    for picked, n, _ in choices:
        covered += n
        base, alternatives = local_orders(layout.owners, rows, pivot, defaults | picked, clusters)
        bad = conflict(base, alternatives)
        if bad is not None:
            conflicts[bad] += 1
            rejected[bad] += n
    if covered != ways:
        raise ValueError(f"rank branches cover {covered:,} of {ways:,} assignments")
    return trials, rejected


def solve(array, labels, groups, choices, layout, forbidden, args):
    opts = {g[0]: [(g[0], k) for k in choices[g[0]]] for g in groups}
    tags = set(layout.owners) - {None}
    keys = [(array[i].size << 16) | array[i].relocs for i in layout.slots]
    counts = Counter(labels.values())
    folds = {va: keys[j] for j, va in layout.labels.items() if counts[va] > 1}
    addresses = sorted(counts)
    blocks = list(connected_choices(opts, forbidden))
    expected = prod(map(len, blocks))
    print(f"[domains] {len(blocks)} independent sets of choices after joint ordering")
    if args.max_changes is not None:
        # Coefficient k counts assignments changing exactly k source blocks.
        ways = [1] + [0] * min(len(groups), args.max_changes)
        for block in blocks:
            frequencies = Counter(map(cost, block))
            ways = [sum(n * ways[j - k] for k, n in frequencies.items() if k <= j)
                    for j in range(len(ways))]
        expected = sum(ways)
        print(f"[domains] up to {args.max_changes} changed decisions, {expected:,} assignments")
    total = deferred = partial = full = 0
    for first, stream, k, outer, inner in split_cases(keys, layout, opts, folds, args.max_changes):
        pivot = stream[k]
        who = layout.owners[pivot]
        modes = opts if who is None else {**opts, who[0]: [who]}
        permitted = blocks
        if who is not None:
            permitted = [[tags for tags in block if who in tags]
                         if (who[0], who[0]) in block[0] else block for block in blocks]
            if not all(permitted):
                continue
        result, rows, targets = projection(layout, keys, folds, stream, k, modes, outer, inner,
                                           args.max_changes, permitted)
        trials, ways, branches, defaults, completions = result
        if not ways:
            continue
        total += ways
        desc = f"pivot {layout.slots[first]}"
        if pivot != first:
            desc += f" split {layout.slots[pivot]}"
        if args.rank_bounds is not None:
            count, rejected = rank_bounds(layout, keys, permitted, outer, inner, pivot, rows,
                                          targets, defaults, ways, args)
            if rejected is None:
                deferred += ways
                print(f"  {desc} open, {count:,} rank branches")
            else:
                partial += count
                missing = ways - sum(rejected.values())
                deferred += missing
                reasons = " ".join(hex(va) if isinstance(va, int) else
                                   "joint(" + ",".join(map(hex, va)) + ")" for va in rejected)
                unit = "branch" if count == 1 else "branches"
                print(f"  {desc} {count:,} rank {unit}, {missing:,} open, conflicts {reasons or 'none'}")
            continue
        if args.case_budget is not None and trials > args.case_budget:
            deferred += ways
            print(f"  {desc} open, {ways:,} layouts, {trials:,} projected replays")
            continue
        rejected = Counter()
        full_start = full
        for picked, n, needs in branches:
            if targets:
                partial += 1
                wins = model.replay_side(rows, pivot, layout.owners, tags - picked - defaults, keys, targets)
                bad = next((va for va, i in wins if i not in layout.possible[va]), None)
                if bad is not None:
                    rejected[bad] += n
                    continue
            for kept, _, _ in completions(needs, picked):
                if args.case_budget is not None and full - full_start >= args.case_budget:
                    break
                full += 1
                ix = [i for i, tag in enumerate(layout.owners) if tag is None or tag in kept]
                if len(ix) != len(array) or ix[len(ix) // 2] != first:
                    raise ValueError("selected positions changed the family sizes or pivot")
                rank = model.qsort_order([keys[i] for i in ix])
                wins = model.winners_for((ix[j] for j in rank), layout.labels)
                if any(wins[a] >= wins[b] for a, b in zip(addresses, addresses[1:])):
                    continue
                print(f"[domains] solution at {desc}, {len(wins):,} addresses")
                for group in groups:
                    root = group[0]
                    if (root, root) not in kept:
                        print("  move", *group, "before", next(g for i, g in kept if i == root))
                if args.save_solution:
                    model.write_array(args.save_solution, [array[layout.slots[i]] for i in ix],
                                      {array[i].ident: va for i, va in labels.items()})
                return
        missing = ways - sum(rejected.values()) - (full - full_start)
        deferred += missing
        leader = f", first conflict most often {rejected.most_common(1)[0][0]:#x}" if rejected else ""
        print(f"  {desc} rejected {ways - missing:,} of {ways:,}{leader}")
    if total != expected:
        raise ValueError(f"midpoint counts cover {total:,} of {expected:,} combinations")
    work = (f"{partial:,} rank {'branch' if partial == 1 else 'branches'}" if args.rank_bounds is not None
            else f"{partial:,} partial and {full:,} full replays")
    print(f"[domains] rejected {total - deferred:,} of {total:,} layouts, {deferred:,} open, {work}")


def run(array, target, info, data, args):
    labels = {i: target[s.ident] for i, s in enumerate(array) if s.ident in target}
    choices = positions(array, labels, info, data, args)
    initial = sum(len(v) - 1 for v in choices.values())
    candidates = sum(len(v) > 1 for v in choices.values())
    anchors = {} if args.relax_order else preserve_order(array, info, choices)
    ordered = sum(map(len, anchors.values()))
    refs = (reference_bounds(array, labels, info, choices, args.reference_bounds, args.typed_references)
            if args.reference_bounds else {})
    unsupported = sum(map(len, refs.values()))
    groups, layout, rounds, removed = propagate(array, labels, info, choices, independent=args.independent)
    left = sum(len(v) - 1 for v in choices.values())
    moving = sum(map(len, groups))
    eliminated = sum(map(len, removed.values()))
    print(f"[domains] {len(choices):,} inline parents, {initial:,} alternatives for {candidates:,},"
          f" {ordered:,} cross a shared anchor, {eliminated:,} excluded by address order,"
          f" {unsupported:,} lack a spare reference,"
          f" {initial - left - ordered - eliminated - unsupported} duplicate swaps,"
          f" {rounds} propagation rounds")
    widths = Counter(len(choices[g[0]]) for g in groups)
    print(f"[domains] {len(choices) - moving:,} fixed under these assumptions, {moving} variable"
          f" in {len(groups)} decisions, positions per decision: {dict(sorted(widths.items()))}")
    members = {i: g for g in groups for i in g}
    forbidden = [] if args.relax_order else incompatible_pairs(array, info, choices, layout)
    print(f"[domains] {len(forbidden)} incompatible pairs of moves")
    if args.save_domains:
        entries = {}
        conflicts = defaultdict(list)
        for a, b in forbidden:
            conflicts[a[0]].append((a[1], *b))
            conflicts[b[0]].append((b[1], *a))
        for i, options in choices.items():
            row = info[i]
            entries[i] = dict(module=array[i].module, section=array[i].ident[1], symbol=array[i].symbol,
                              family=family(row), header=native.body_header(row), group=members.get(i, [i]),
                              target=labels.get(i), dc_file=row.get("dc_file"), dc_line=row.get("dc_line"),
                              class_location=row.get("class_location"), arguments=row.get("argument_locations", []),
                              positions=options, incompatible=conflicts[members.get(i, [i])[0]],
                              excluded_at_va=removed.get(i, {}),
                              excluded_by_references=refs.get(i, {}),
                              excluded_by_slot=anchors.get(i, {}), od=row.get("od"),
                              od_units=row.get("units"), od_users=row.get("od_users", []),
                              sites=row.get("sites", []))
        args.save_domains.write_text(json.dumps(entries, indent=2) + "\n")
    if args.proposals:
        for g in groups:
            i = g[0]
            print("  ", *g, family(info[i]) or array[i].symbol, "before", *list(choices[i])[1:])
    if args.solve:
        solve(array, labels, groups, choices, layout, forbidden, args)

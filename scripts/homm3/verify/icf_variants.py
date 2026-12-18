r"""Replay VC6 /OPT:ICF for compiled source alternatives, without linking.

    homm3 verify icf-variants stock.tsv --objects build/old --catalog changes.json --upto 3
    homm3 verify icf-variants stock.tsv --objects build/old \
        --variant command=build/new/command.obj --variant army=build/new/army.obj

Start with an icf-array capture and the directory of its compiled objects.
Each unit has its original object plus one choice per --variant. A variant
may reorder contributions, or add, remove or change discarded bodies. A
reordering with no way to place all live addresses is marked impossible.
Reachability, fold groups and library loads are assumptions. Confirm them
with a stock /VERBOSE link after adopting source changes.
"""
from __future__ import annotations

import argparse
import csv
import json
from collections import Counter, defaultdict
from contextlib import nullcontext
from dataclasses import dataclass
from functools import cache
from itertools import chain, groupby, product
from pathlib import Path

from homm3.delink.coffx import Obj
from homm3.verify import icf_array as layout, icf_survivors as icf
from homm3.verify.import_slots import qsort_indices


@dataclass(frozen=True)
class Result:
    entries: int
    swaps: tuple[tuple[int, int, int], ...] | None
    blocked: frozenset[int]

    @property
    def changes(self):
        return None if self.swaps is None else len(self.swaps)


class Positions:
    """Count changes to the first copies selected by LINK's unstable sort.
    Reuse the placement bounds while live members retain their order."""

    def __init__(self, array, target):
        labels = {j: target[s.ident] for j, s in enumerate(array) if s.ident in target}
        counts = Counter(labels.values())
        if not counts:
            raise ValueError("the snapshot has no live addresses")
        layers, choices = layout.longest(labels)
        if len(layers) != len(counts):
            raise ValueError("the snapshot cannot reproduce the reference order before sorting")
        self.labels = labels
        self.order = tuple(labels)
        self.addresses = len(counts)
        self.allowed = {v: choices[v] for v in counts if counts[v] > 1}
        self.members = {j: v for j, v in labels.items() if v in self.allowed}
        self.keys = {v: array[j].key for j, v in self.members.items()}
        for j, v in self.members.items():
            if self.keys[v] != array[j].key:
                raise ValueError(f"{v:#x}: members have different sort keys")

    def evaluate(self, stream):
        keys, slots = zip(*stream)
        order = tuple(j for j in slots if j >= 0)
        if order == self.order:
            allowed = self.allowed
            members = self.members
            positions = list(slots)
            original = None
        else:
            labels = {i: self.labels[j] for i, j in enumerate(slots) if j >= 0}
            layers, choices = layout.longest(labels)
            if len(layers) != self.addresses:
                return Result(len(stream), None, frozenset())
            allowed = {v: choices[v] for v in self.allowed}
            members = {i: v for i, v in labels.items() if v in allowed}
            positions = list(range(len(slots)))
            original = slots
        winners = layout.winners_for(qsort_indices(list(keys), positions), members)
        # Individually possible slots can still reverse two adjacent folds.
        plan = []
        layout.placements(allowed, winners, swaps=plan)
        # Report snapshot slots even when a variant changes the live order.
        if original is not None:
            plan = [(va, original[before], original[after]) for va, before, after in plan]
        blocked = frozenset(v for v, j in winners.items() if j not in allowed[v])
        return Result(len(stream), tuple(plan), blocked)


def local_labels(obj):
    """VC6 renumbers $L labels when an unrelated function is emitted.
    Identify a target by owner section, associated child and byte offset."""
    children = {}
    seen = Counter()
    for sec in obj.section_table:
        parent = sec["assoc"]
        if parent:
            key = parent, sec["name"]
            seen[key] += 1
            children[sec["index"]] = (parent, sec["name"], seen[key])
    labels = {}
    for idx, value, sec in obj.iter_symbols():
        name = obj.sym_name(idx)
        if sec > 0 and name.startswith("$L") and name[2:].isdigit():
            parent, kind, ordinal = children.get(sec, (sec, "", 0))
            if name in labels:
                raise ValueError(f"ambiguous local label {name}")
            labels[name] = parent, kind, ordinal, value
    return labels


def body(obj, labels, section):
    def resolve(name):
        if name not in labels:
            return name
        parent, kind, ordinal, value = labels[name]
        if parent != section:
            raise ValueError(f"nonlocal label {name} in section {section}")
        return kind, ordinal, value

    relocs = obj.typed_relocations(section)
    return (obj.section_payload(section),
            {site: (resolve(name), kind) for site, (name, kind) in relocs.items()})


def read_object(name, path):
    mod = icf.read_module(name, path.read_bytes())
    if not mod:
        raise ValueError(f"{path}: expected an i386 COFF object")
    return mod


def identity(section):
    return section.ident, section.symbol, section.key, section.selection, section.assoc


def streams(array, target, objects, alternatives):
    """Check pass-1 ownership before composing independently compiled choices.
    A module may add or remove a private contribution or a duplicate
    guaranteed to lose to the same earlier definition in every case."""
    units = list(dict.fromkeys(s.module for s in array if s.module.endswith(".obj")))
    for name in alternatives:
        if name not in units:
            raise ValueError(f"{name}: no such object in the capture")
    modules = {name: read_object(name, objects / name) for name in units}
    original = icf.icf_array(modules.values())
    if ([identity(s) for s in original] != [identity(s) for s in array[:len(original)]]
            or any(s.module in modules for s in array[len(original):])):
        raise ValueError("the objects do not reproduce the snapshot's pass-1 array")

    def externals(module):
        return {s.symbol: s.selection for s in module.sections
                if s.symbol and s.storage != icf.STATIC}

    owners = defaultdict(set)
    for m in modules.values():
        for symbol in externals(m):
            owners[symbol].add(m.name)
    for s in array[len(original):]:
        if s.symbol:
            owners[s.symbol].add(s.module)

    def entry(s, slot=-1):
        return (s.size << 16) | s.relocs, slot

    indices = {s.ident: j for j, s in enumerate(array) if s.ident in target}
    # VC6 can give identical bytes different checksums according to the
    # names that follow a section. A split or merge would invalidate the
    # snapshot. Check for splits and for matching contributions in other
    # groups, including those introduced by other variants. Equal checksums
    # alone are insufficient, e.g. exception copies store different vtables.
    counts = Counter(target.values())
    sums = defaultdict(set)
    changed = []
    for j, s in enumerate(original):
        if s.ident in target:
            sums[s.key, s.selection, s.checksum].add(j)

    def pick_any(sections):
        return {s.symbol for s in sections if s.symbol and s.selection == icf.SELECT_ANY
                and s.storage != icf.STATIC}

    # The TSV lacks storage classes. Consult the validated COFF prefix
    # for the first copies. Each earlier choice has to retain the winner,
    # even when a later choice introduces a copy absent in the snapshot.
    earlier = set()
    blocks = []
    captured = chain(original, array[len(original):])
    for name, run in groupby(captured, key=lambda s: s.module if s.module in alternatives else None):
        sections = list(run)
        guaranteed = pick_any(sections)
        base = [entry(s, indices.get(s.ident, -1)) for s in sections]
        choices = [("", base)]
        blocks.append(choices)
        if name is None:
            earlier.update(guaranteed)
            continue
        before = Obj(objects / name)
        labels = local_labels(before)
        live = {s.symbol: s for s in sections if s.ident in indices}
        if None in live or len(live) != sum(s.ident in indices for s in sections):
            raise ValueError(f"{name}: live symbols must be unique and named")
        declared = externals(modules[name])
        expected = Counter(live.keys())
        for number, path in enumerate(alternatives[name], 1):
            replacement = read_object(name, path)
            for symbol, selection in declared.items() ^ externals(replacement).items():
                owners[symbol].add(name)
                if len(owners[symbol]) > 1 and not (selection == icf.SELECT_ANY and symbol in earlier):
                    raise ValueError(f"{path}: changes a shared definition of {symbol}")
            trial = icf.icf_array((modules | {name: replacement}).values())
            emitted = [s for s in trial if s.module == name]
            guaranteed.intersection_update(pick_any(emitted))
            if Counter(s.symbol for s in emitted if s.symbol in live) != expected:
                raise ValueError(f"{path}: live symbols disappeared or were duplicated")
            after = Obj(path)
            new_labels = local_labels(after)
            rows = []
            for s in emitted:
                old = live.get(s.symbol)
                if old is None:
                    rows.append(entry(s))
                    continue
                if (old.key != s.key or body(before, labels, old.index)
                        != body(after, new_labels, s.index)):
                    raise ValueError(f"{path}: changed live code or relocation in {s.symbol}")
                previous = original[indices[old.ident]]
                if s.selection != previous.selection:
                    raise ValueError(f"{path}: changed COMDAT selection in {s.symbol}")
                if s.checksum != previous.checksum:
                    j = indices[old.ident]
                    cohort = sums[s.key, s.selection, s.checksum]
                    cohort.add(j)
                    changed.append((path, j, cohort))
                rows.append(entry(s, indices[old.ident]))
            choices.append((f"{name}#{number}", rows))
        earlier.update(guaranteed)
    # Live bytes and relocations were checked against the originals. Use
    # those same originals to compare the few possible collisions.
    @cache
    def original_body(j):
        s = original[j]
        obj = Obj(objects / s.module)
        return body(obj, local_labels(obj), s.index)

    for path, j, cohort in changed:
        s = original[j]
        if counts[target[s.ident]] > 1 or any(
                original_body(j) == original_body(k) for k in cohort if k != j):
            raise ValueError(f"{path}: checksum change in {s.symbol} may alter folds, relink first")
    return blocks


def cases(blocks):
    for combination in product(*blocks):
        names, chunks = zip(*combination)
        yield " ".join(filter(None, names)) or "baseline", list(chain.from_iterable(chunks))


@dataclass(frozen=True)
class Change:
    """One source edit. All its translation units must move together."""

    name: str
    evidence: str
    source: str
    basis: str
    objects: tuple[tuple[str, Path], ...]


def read_catalog(path):
    """Object paths are relative to the catalog, including in archived runs."""
    rows = json.loads(path.read_text())
    if not isinstance(rows, list):
        raise ValueError(f"{path}: expected an array of source changes")
    names = set()
    for n, row in enumerate(rows, 1):
        where = f"{path}: change {n}"
        if not isinstance(row, dict) or set(row) != {"name", "evidence", "source", "basis", "objects"}:
            raise ValueError(f"{where}: expected name, evidence, source, basis and objects")
        for field in ("name", "evidence", "source", "basis"):
            if not isinstance(row[field], str) or not row[field].strip():
                raise ValueError(f"{where}: missing {field}")
        name = row["name"]
        if name in names or name == "baseline" or any(c.isspace() for c in name):
            raise ValueError(f"{where}: invalid or repeated change name {name!r}")
        names.add(name)
        grade = row["evidence"]
        if grade not in ("proven", "supported", "ambiguous", "contradicted"):
            raise ValueError(f"{where}: unknown evidence grade {grade!r}")
        units = row["objects"]
        if not isinstance(units, dict) or (not units and grade != "contradicted"):
            raise ValueError(f"{where}: list every affected unit and its compiled object")
        objects = {}
        for unit, filename in units.items():
            module = unit.removesuffix(".obj") + ".obj"
            if (not unit or module in objects or not isinstance(filename, str)
                    or not filename.strip()):
                raise ValueError(f"{where}: invalid or repeated object for {unit!r}")
            objects[module] = path.parent / filename
        yield Change(name, grade, row["source"], row["basis"], tuple(objects.items()))


def catalog_choices(changes):
    """Index each distinct object once. Contradictions never enter the sort."""
    alternatives = defaultdict(list)
    bundles = []
    fixed = set()
    for change in changes:
        if change.evidence == "contradicted":
            continue
        selected = {}
        for unit, path in change.objects:
            paths = alternatives[unit]
            if path not in paths:
                paths.append(path)
            selected[unit] = f"{unit}#{paths.index(path) + 1}"
        if change.evidence == "proven":
            if fixed.intersection(selected):
                raise ValueError("two proven changes touch the same unit, compile them together")
            fixed.update(selected)
        bundles.append((change, selected))
    for change, selected in bundles:
        if change.evidence != "proven" and fixed.intersection(selected):
            raise ValueError(f"{change.name}: start from a capture including the proven changes "
                             "before varying a shared unit")
    return alternatives, bundles


def catalog_cases(blocks, bundles, limit):
    """Use whole compiled objects. Edits sharing a TU need a joint compile."""
    fixed = [(change, choice) for change, choice in bundles if change.evidence == "proven"]
    optional = [(change, choice) for change, choice in bundles if change.evidence != "proven"]
    # Preserve the physical object order of the capture. A fixed run has no
    # alternate label and may include the library tail.
    indexed = [(block[1][0].rsplit("#", 1)[0] if len(block) > 1 else None, dict(block))
               for block in blocks]

    def stream(selected):
        return list(chain.from_iterable(choices[selected.get(unit, "")] for unit, choices in indexed))

    yield "baseline", stream({})
    required = {unit: label for _, choice in fixed for unit, label in choice.items()}

    def extend(start, names, selected):
        if names or fixed:
            yield " ".join([c.name for c, _ in fixed] + names), stream(selected)
        if limit is not None and len(names) >= limit:
            return
        for n in range(start, len(optional)):
            change, choice = optional[n]
            if not selected.keys().isdisjoint(choice):
                continue
            yield from extend(n + 1, names + [change.name], selected | choice)

    yield from extend(0, [], required)


def main(argv=None):
    ap = argparse.ArgumentParser(prog="homm3 verify icf-variants", description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("snapshot", type=Path)
    ap.add_argument("--objects", type=Path, required=True,
                    help="directory of original objects used for the captured link")
    ap.add_argument("--variant", action="append", default=[], metavar="UNIT=OBJ",
                    help="repeat to supply more alternatives or units")
    ap.add_argument("--catalog", type=Path, help="JSON source changes with evidence and compiled objects")
    ap.add_argument("--upto", type=int, help="include at most N optional changes per combination")
    ap.add_argument("--tsv", type=Path, help="save every combination")
    args = ap.parse_args(argv)
    alternatives = defaultdict(list)
    for choice in args.variant:
        unit, _, path = choice.partition("=")
        if not unit or not path:
            ap.error(f"expected UNIT=OBJ, got {choice!r}")
        alternatives[unit.removesuffix(".obj") + ".obj"].append(Path(path))
    try:
        bundles = []
        if args.catalog:
            if alternatives:
                raise ValueError("use a catalog or --variant, not both")
            if args.upto is not None and args.upto < 0:
                raise ValueError("--upto must be nonnegative")
            changes = list(read_catalog(args.catalog))
            alternatives, bundles = catalog_choices(changes)
            print(f"[icf] {len(changes)} catalog entries, {len(bundles)} admitted")
            for c in changes:
                print(f"  {c.name} [{c.evidence}] {c.source}  {c.basis}")
        elif args.upto is not None:
            raise ValueError("--upto needs --catalog")
        array, target = layout.read_array(args.snapshot)
        pos = Positions(array, target)
        blocks = streams(array, target, args.objects, alternatives)
        if args.catalog:
            trials = catalog_cases(blocks, bundles, args.upto)
        else:
            trials = cases(blocks)
        print(f"[icf] {len(pos.allowed)} folds")
        print("[icf] assuming unchanged library loads, reachability and fold membership")
        for unit, paths in alternatives.items():
            for n, path in enumerate(paths, 1):
                print(f"  {unit}#{n} {path}")
        require_changes = any(c.evidence == "proven" for c, _ in bundles)
        blocked = set(pos.allowed)
        count = impossible = 0
        best = last = first = None
        with (args.tsv.open("w", newline="") if args.tsv else nullcontext()) as out:
            if out:
                writer = csv.writer(out, delimiter="\t", lineterminator="\n")
                writer.writerow(("objects", "entries", "minimum_survivor_swaps", "example_swaps"))
            for names, stream in trials:
                r = pos.evaluate(stream)
                count += 1
                last = names, r
                if first is None:
                    first = last
                # A baseline without the required corrections is a control.
                eligible = names != "baseline" or not require_changes
                if r.swaps is None:
                    impossible += 1
                elif eligible:
                    blocked.intersection_update(r.blocked)
                    if best is None or r.changes < best[1].changes:
                        best = last
                if out:
                    example = " ".join(f"{va:#x}:{j}->{k}" for va, j, k in r.swaps or ())
                    writer.writerow((names, r.entries, r.changes if r.swaps is not None else "impossible",
                                     example))
        print(f"[icf] {count:,} combinations including the control")
        shown = set()
        summaries = [("baseline", first)]
        if not args.catalog:
            summaries.append(("all last", last))
        if best is not None:
            summaries.append(("fewest swaps", best))
        for title, (names, r) in summaries:
            outcome = "impossible order" if r.swaps is None else f"minimum survivor swaps {r.changes}"
            print(f"[icf] {title}: {r.entries} inputs, {outcome} ({names})")
            if r.swaps and r.swaps not in shown:
                shown.add(r.swaps)
                for va, j, k in r.swaps:
                    print(f"  {va:#x} example: [{j}] {array[j].symbol} -> [{k}] {array[k].symbol}")
        if impossible:
            print(f"[icf] {impossible} combinations cannot reproduce the live order")
        if best is None:
            print("[icf] no admitted combination can reproduce the live order")
            return 1
        print(f"[icf] folds that never select an eligible member: {len(blocked)}")
        for va in sorted(blocked):
            names = [array[j].symbol for j, v in pos.members.items() if v == va]
            print(f"  {va:#x} {pos.keys[va]} {', '.join(names)}")
    except (OSError, ValueError) as error:
        ap.error(str(error))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

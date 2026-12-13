"""Predict Chinese SoD's incremental game code layout from saved /ZI objects.

    homm3 odbuild layout [--objects build/od-build/obj] [--out build/od-build]
    homm3 odbuild layout --gaps

Use the existing SoD pairings to infer object order. Keep the first COMDAT
copy in that order. Predict the number of incremental jumps and accumulate
code addresses from the start of .text without resetting at paired functions.
Compare each local span and jump count separately to isolate the causes of
drift. Archive members and .text$x exception handlers are outside this run.
"""
from __future__ import annotations

import argparse
from collections import Counter, defaultdict
from pathlib import Path
import struct

from homm3 import manifest
from homm3.analysis import od_build as ob, od_claims, od_ours


def ilt_size(jumps: int) -> int:
    """VC6 RTM LINK 0x436969. One leading unused slot and room to grow."""
    return 5 * (jumps + 1) + min(5 * jumps, 0xffff) if jumps else 0


def align(n: int) -> int:
    return (n + 15) & ~15


def check_sections(path: Path, unit: od_ours.Unit) -> None:
    """This model requires one function per 16-aligned .text COMDAT."""
    data = path.read_bytes()
    _, count, _, _, _, opt, _ = struct.unpack_from("<HHIIIHH", data)
    sections = []
    for i in range(count):
        at = 20 + opt + i * 40
        if data[at:at + 8].rstrip(b"\0") != b".text":
            continue
        size = ob.u32(data, at + 16)
        flags = ob.u32(data, at + 36)
        if size:
            if flags & 0x00f01020 != 0x00501020:
                raise ValueError(f"{path} section {i + 1} is not a 16-aligned code COMDAT")
            sections.append(((i + 1, 0), size))
    if sections != [(f.order, f.size) for f in unit.functions]:
        raise ValueError(f"{path} needs more than one-function-per-COMDAT layout")


def object_order(units, pairs):
    """Use only the median VA of bodies a single object defines. Objects
    lacking these anchors get a provisional Complete or filename slot."""
    from homm3.build.link_order import reviewed_rows

    anchors = od_ours.object_anchors(units, pairs)
    ordered = sorted((u for u in units if u.name in anchors), key=lambda u: anchors[u.name])
    provisional = [u for u in units if u.name not in anchors]
    after = {row["unit"]: row["after"] for row in reviewed_rows()} if provisional else {}
    for unit in provisional:
        i = next((i + 1 for i, u in enumerate(ordered) if u.name == after.get(unit.name)), None)
        if i is None:
            i = next((i for i, u in enumerate(ordered) if u.name > unit.name), len(ordered))
        ordered.insert(i, unit)
    return ordered, [u.name for u in provisional]


def contributions(units):
    """Static names are already unit-local. Weak aliases get their own
    ILT entries when the link resolves them to a defined external."""
    kept = {}
    weak = defaultdict(set)
    for unit in units:
        for f in unit.functions:
            kept.setdefault(f.name, f)
        for alias, target in unit.weak.items():
            weak[alias].add(target)
    jumps = Counter(f.name for f in kept.values() if not f.static)
    for alias, targets in weak.items():
        if alias in kept:
            continue
        if len(targets) != 1:
            raise ValueError(f"conflicting weak defaults for {alias}")
        target, = targets
        if target in jumps:
            jumps[target] += 1
    return list(kept.values()), jumps


def native_spans(od):
    # Check the padding-based boundary against the independent Victor claim.
    source = ob.ROOT / "vendor/victor-4.11/viccore.c"
    end = next(c.va for c in od_claims.claims_in(source.read_text(), "viccore")
               if c.name == "victorLibMain")
    if end not in od.functions:
        raise ValueError(f"missing first Victor contribution at {end:#x}")
    starts = [va for va in od.starts if va < end]
    return dict(zip(starts, starts[1:] + [end]))


def report_runs(paired, following, counts, out):
    """Whole missing objects leave no consecutive anchors within one unit.
    Rank native runs by the number of incremental jumps they account for.
    The neighboring units identify the bounds, not necessarily the owner.
    """
    rows = []
    start = left = None
    bodies = jumps = 0
    end = max(following.values())
    for va in sorted(following) + [end]:
        if va != end and va not in paired:
            if start is None:
                start = va
            bodies += 1
            jumps += counts[va]
            continue
        if start is not None:
            rows.append(dict(start=hex(start), end=hex(va), bodies=bodies,
                             jumps=jumps, span=va - start,
                             left_va=hex(left) if left is not None else "-",
                             left_unit=paired.get(left, "-"), right_unit=paired.get(va, "-")))
            start = None
            bodies = jumps = 0
        left = va
    rows.sort(key=lambda r: (-r["jumps"], -r["span"]))
    path = out / "unpaired-runs.tsv"
    ob._write_tsv(path, rows, ("start", "end", "bodies", "jumps", "span",
                               "left_va", "left_unit", "right_unit"))
    print(f"  {len(rows):,} unpaired native runs, {sum(r['jumps'] for r in rows):,}"
          f" jumps including runs across object boundaries -> {path}")


def report_gaps(od, pairs, functions, following, sizes, counts, out):
    """Find unpaired native runs with no room between their object anchors.

    An earlier first copy, a wrong pairing or a version difference can also
    produce a gap. Keep both anchors and the native callers for review.
    """
    callers = defaultdict(set)
    for va, body in od.functions.items():
        for target in body.calls:
            callers[target].add(va)

    paired = {pairs.od_of[f.name]: f.unit for f in functions if f.name in pairs.od_of}
    report_runs(paired, following, counts, out)
    rows = []
    gaps = 0
    for left, right in zip(functions, functions[1:]):
        if left.unit != right.unit:
            continue
        lo = pairs.od_of.get(left.name)
        hi = pairs.od_of.get(right.name)
        if lo not in following or hi not in following or following[lo] >= hi:
            continue
        run = []
        va = following[lo]
        while va < hi and va not in paired:
            run.append(va)
            va = following[va]
        if va != hi:
            continue  # a paired function moved across this interval
        gaps += 1
        for va in run:
            rows.append(dict(unit=left.unit, native=hex(va), size=sizes[va],
                             jumps=counts[va], called_by_left=int(lo in callers[va]),
                             callers=" ".join(map(hex, sorted(callers[va]))) or "-",
                             left_va=hex(lo), left=left.name, left_method=pairs.method.get(left.name, "-"),
                             right_va=hex(hi), right=right.name, right_method=pairs.method.get(right.name, "-")))
    path = out / "gaps.tsv"
    ob._write_tsv(path, rows, ("unit", "native", "size", "jumps", "called_by_left", "callers",
                               "left_va", "left", "left_method", "right_va", "right", "right_method"))
    print(f"  {len(rows):,} unpaired native bodies in {gaps:,} gaps between consecutive"
          f" object functions, {sum(r['called_by_left'] for r in rows):,} called by the left anchor -> {path}")


def report_startup(od, pairs, ordered, following, predicted, out: Path) -> None:
    """Predict slot offsets from the first observed registration, never
    resynchronizing at object boundaries. Compare the paired target and
    the accumulated code address separately."""
    native = od_ours.direct_pointers(od.pe, ob.base_relocations(od.pe), following)
    if not native:
        return
    base = cursor = min(native)
    slots = {}
    for unit in ordered:
        for i, name in enumerate(unit.initializers):
            slots[cursor + 4 * i] = (unit.name, name)
        # VC6 RTM LINK 0x461121 adds floor(20% of raw bytes) for this
        # contribution. The next pointer array starts on a DWORD boundary.
        size = 4 * len(unit.initializers)
        cursor += (size + size // 5 + 3) & ~3
    rows = []
    same = exact = 0
    for site in sorted(slots.keys() | native.keys()):
        unit, name = slots.get(site, ("-", "-"))
        target = native.get(site)
        paired = pairs.od_of.get(name)
        address = predicted.get(name)
        same += target is not None and paired == target
        exact += target is not None and address == target
        rows.append(dict(offset=hex(site - base), unit=unit, name=name,
                         native=hex(target) if target else "-", paired=hex(paired) if paired else "-",
                         predicted=hex(address) if address else "-"))
    path = out / "startup.tsv"
    ob._write_tsv(path, rows, list(rows[0]))
    print(f"  Startup from {base:#x}, {len(slots):,}/{len(native):,} entries,"
          f" {same:,} paired targets and {exact:,} predicted pointer values agree -> {path}")


def report(od, pairs, units, out: Path, *, gaps=False) -> None:
    ordered, provisional = object_order(units, pairs.od_of)
    functions, jumps = contributions(ordered)
    counts = Counter(od.thunks.values())
    following = native_spans(od)
    lo, _ = od.pe.text()
    first = align(lo + ilt_size(jumps.total()))
    native_first = min(following)
    native_end = max(following.values())
    sizes = {}
    for va, end in following.items():
        offset = od.pe.offset(va)
        sizes[va] = len(od.pe.data[offset:offset + end - va].rstrip(b"\xcc"))
    native_matches = sum(ob.incremental_span(sizes[va]) == end - va for va, end in following.items())

    print(f"[layout] {len(ordered)} objects, provisional order for {', '.join(provisional) or '-'}")
    print(f"  Native ILT predicts {align(lo + ilt_size(len(od.thunks))):#x}, observed {native_first:#x}"
          f"\n  Native contribution spans {native_matches:,}/{len(following):,} agree")
    print(f"  Object ILT {jumps.total():,}/{len(od.thunks):,} jumps,"
          f" first body {first:#x} ({first - native_first:+d} bytes)")

    rows = []
    cursor = first
    seen = set()
    correct_ilt = correct_span = correct_va = correct_next = 0
    first_miss = {}
    predicted = {}
    for index, f in enumerate(functions):
        predicted[f.name] = cursor
        va = pairs.od_of.get(f.name)
        size = ob.incremental_span(f.size)
        row = dict(unit=f.unit, name=f.name, method=pairs.method.get(f.name, "-"),
                   predicted=hex(cursor), native="-", delta="-", size=f.size, native_size="-", span=size,
                   native_span="-", jumps=jumps[f.name], native_jumps="-", next="-")
        if va in following:
            seen.add(va)
            end = following[va]
            adjacent = (pairs.od_of.get(functions[index + 1].name) == end
                        if index + 1 < len(functions) else end == native_end)
            correct_ilt += counts[va] == jumps[f.name]
            correct_span += size == end - va
            correct_va += va == cursor
            correct_next += adjacent
            row.update(native=hex(va), delta=cursor - va, native_size=sizes[va], native_span=end - va,
                       native_jumps=counts[va], next="same" if adjacent else "other")
            for kind, differs in (("span", size != end - va), ("successor", not adjacent),
                                  ("jump count", jumps[f.name] != counts[va])):
                if differs:
                    first_miss.setdefault(kind, row)
        rows.append(row)
        cursor += size

    report_startup(od, pairs, ordered, following, predicted, out)
    for va in sorted(following.keys() - seen):
        row = dict.fromkeys(rows[0], "-")
        row.update(native=hex(va), native_size=sizes[va], native_span=following[va] - va,
                   native_jumps=counts[va])
        rows.append(row)
    path = out / "layout.tsv"
    ob._write_tsv(path, rows, list(rows[0]))
    print(f"  Game bodies {len(functions):,}/{len(following):,}, {len(seen):,} paired,"
          f" {len(functions) - len(seen):,} unpaired object and {len(following) - len(seen):,} unpaired native")
    print(f"  Among paired bodies {correct_ilt:,} jump counts, {correct_span:,} spans,"
          f" {correct_next:,} successors and {correct_va:,} accumulated addresses agree")
    jump_deltas = [r["jumps"] - r["native_jumps"] for r in rows if r["delta"] != "-"]
    extra = sum(d for d in jump_deltas if d > 0)
    missing = sum(-d for d in jump_deltas if d < 0)
    unpaired_jumps = sum(r["jumps"] for r in rows if r["native"] == "-")
    unpaired_native = sum(r["native_jumps"] for r in rows if r["predicted"] == "-")
    print(f"  Paired jumps {extra:,} extra, {missing:,} missing."
          f" Unpaired jumps {unpaired_jumps:,} object, {unpaired_native:,} native")
    # Moving a contribution only changes the intermediate addresses. Its
    # aligned size is independent of its position in this section.
    paired_delta = sum(r["span"] - r["native_span"] for r in rows if r["delta"] != "-")
    unpaired_delta = (sum(r["span"] for r in rows if r["native"] == "-")
                      - sum(r["native_span"] for r in rows if r["predicted"] == "-"))
    print(f"  End difference by cause: first body {first - native_first:+,}, "
          f"paired spans {paired_delta:+,}, unpaired spans {unpaired_delta:+,} bytes")
    print(f"  End {cursor:#x} vs {native_end:#x} ({cursor - native_end:+d} bytes) -> {path}")
    for kind, row in first_miss.items():
        print(f"  First differing {kind} at {row['native']} in {row['unit']} {row['name']}")
    if gaps:
        report_gaps(od, pairs, functions, following, sizes, counts, out)


def main(argv=None):
    parser = argparse.ArgumentParser(prog="homm3 odbuild layout", description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--objects", type=Path, default=ob.OUT / "obj")
    parser.add_argument("--out", type=Path, default=ob.OUT)
    parser.add_argument("--gaps", action="store_true",
                        help="rank all unpaired native runs and detail gaps within one object")
    args = parser.parse_args(argv)
    game = {u["unit"] for u in manifest.units(ob.ROOT / "config/units.toml") if not u.get("library")}
    units = [u for u in od_ours.load_units(args.objects) if u.name in game]
    missing = game - {u.name for u in units}
    if missing:
        parser.error(f"missing {len(missing)} game objects in {args.objects}")
    for unit in units:
        check_sections(args.objects / f"{unit.name}.obj", unit)
    od = ob.od_image()
    pairs = ob._cached_ours(ob.ROOT, od, args.objects, True)
    report(od, pairs, units, args.out, gaps=args.gaps)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

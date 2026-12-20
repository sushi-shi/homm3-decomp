"""homm3 odbuild structure - the source files the /Od SoD 3.1 link shows.

The unoptimized Chinese SoD 3.1 game was linked incrementally from /ZI
objects in link order (alphabetical by file name), without /OPT:REF or
ICF: each object's own functions lie together, in definition order, and
an inline function (a header body, a template instance) lies behind its
first caller in the first object that emitted it. Our /Od objects tell
the two kinds apart exactly: VC6 /ZI emits every function as a COMDAT, an
ordinary definition with selection NODUPLICATES (1) and an inline one with
ANY (2).

So, over our ordinary definitions paired with an /Od body (od_score):

  runs      the /Od image read in address order, each function labelled
            with our unit: a unit is one run unless one of its functions
            lies in another unit's object (or the pairing is wrong; the
            method and score of each such function are listed);
  units     the order of the units' runs against the alphabetical order
            of their retail file names (`--retail-source`);
  order     within each unit, our definition order (the object's section
            order) against the /Od order, keeping Complete's (retail RVA)
            wherever a function has one: a function without a retail
            address out of its /Od place is a source-order fix; one whose
            retail place disagrees with /Od is reported (Complete wins);
  strays    functions our source defines ordinarily in one unit whose /Od
            body lies in another unit's object (behind a caller there): the
            original had them inline in a header, or in that file;
  first-user  inline functions whose /Od copy lies in another object than
            the first of ours (in link order) that emits it: the original
            called that helper first from there.

  homm3 odbuild structure [--objects build/od-build/obj] [--out build/od-build]

Writes structure.tsv (one row per finding) and shared-order.tsv (the
relative order of ordinary functions in the two original games).
"""
from __future__ import annotations

import argparse
import bisect
import collections
import csv
import io
from dataclasses import dataclass
from pathlib import Path
import re
import struct

from homm3.core import common

ROOT = common.HOMM3_DIR
OUT = ROOT / "build/od-build"
NODUPLICATES, ANY = 1, 2


def comdat_selection(path: Path) -> dict[str, int]:
    """Each function symbol of a COFF object -> its COMDAT selection (1: an
    ordinary definition under /Gy or /ZI, 2: inline or template), 0 when
    its section is not a COMDAT."""
    d = Path(path).read_bytes()
    _m, nsec, _t, symptr, nsym, optsz, _c = struct.unpack_from("<HHIIIHH", d, 0)
    strtab = symptr + nsym * 18
    flags = [struct.unpack_from("<I", d, 20 + optsz + 40 * i + 36)[0] for i in range(nsec)]
    selection: dict[int, int] = {}
    functions = []
    i = 0
    while i < nsym:
        at = symptr + 18 * i
        raw = d[at:at + 8]
        if raw[:4] == b"\0\0\0\0":
            off = strtab + struct.unpack_from("<I", raw, 4)[0]
            name = d[off:d.find(b"\0", off)].decode("latin1")
        else:
            name = raw.rstrip(b"\0").decode("latin1")
        value, section, typ, storage, naux = struct.unpack_from("<IhHBB", d, at + 8)
        if storage == 3 and naux and value == 0 and section > 0 and typ == 0 \
                and name.startswith(".") and section not in selection:
            comdat = flags[section - 1] & 0x1000
            selection[section] = d[at + 18 + 14] if comdat else 0
        if section > 0 and (typ >> 4) == 2 and storage in (2, 3):
            functions.append((name, section))
        i += 1 + naux
    return {name: selection.get(section, 0) for name, section in functions}


def retail_file_names(root: Path = ROOT) -> dict[str, str]:
    """unit -> the file name Complete's compile gave (`--retail-source`),
    lower case, else our source's."""
    from homm3.build import configure
    text = configure.ensure_game_graph(root).read_text().replace("$\n    ", "")
    out = {}
    for m in re.finditer(r"^build build/objdiff/base/(\S+)\.obj(?: \| \S+)?: cl (\S+) \|[^\n]*\n((?:  [^\n]*\n)+)",
                         text, re.M):
        unit, source, body = m.groups()
        retail = re.search(r"--retail-source '([^']+)'", body)
        path = retail.group(1) if retail else source
        out[unit] = re.split(r"[\\/]", path)[-1].lower()
    return out


def retail_rvas(root: Path = ROOT) -> dict[tuple[str, str], int]:
    path = root / "build/gen/symbol_names.csv"
    if not path.is_file():
        # A game-only SoD checkout has no generated Complete labels.
        from homm3.match import status
        return {key: row.rva for key, row in
                status.load_baseline(root / "config/match_baseline.tsv").items()
                if row.rva is not None}
    data = "\n".join(line for line in path.read_text().splitlines() if not line.startswith("#"))
    return {(r["unit"], r["name"]): int(r["rva"], 0)
            for r in csv.DictReader(io.StringIO(data)) if r.get("kind") == "func"}


@dataclass
class Own:
    unit: str
    name: str            # pairing key
    od: int
    index: int           # our definition order in the unit
    rva: int | None      # Complete's
    method: str
    score: float


def _plain(unit: str, name: str) -> str:
    return name[:-len(unit) - 1] if name.endswith("@" + unit) else name


def own_functions(root: Path = ROOT, objects: Path | None = None, rows=None) -> list[Own]:
    """Our ordinary (NODUPLICATES) definitions paired with an /Od body."""
    from homm3.analysis import od_build as ob, od_ours, od_score
    objects = Path(objects or root / "build/od-build/obj")
    rows = rows if rows is not None else od_score.measure(root, objects)
    by_name = {r.name: r for r in rows}
    rvas = retail_rvas(root)
    out = []
    for path in sorted(objects.glob("*.obj")):
        unit = path.stem
        kinds = comdat_selection(path)
        names = {}
        listed = path.with_suffix(".names")
        if listed.is_file():
            names = ob.convention_names(ob.object_symbols(path), listed.read_text().split("\n"))
        functions = ob.object_functions(path)
        statics = {names.get(f.name, f.name) for f in functions.values() if f.static}
        ordered = sorted(functions.values(), key=lambda f: f.order)
        index = 0
        for f in ordered:
            if kinds.get(f.name) != NODUPLICATES:
                continue
            key = od_ours.keyed(unit, statics, names.get(f.name, f.name))
            index += 1
            r = by_name.get(key)
            if r is None or r.od_va is None or r.score is None:
                continue
            out.append(Own(unit, key, r.od_va, index, rvas.get((unit, _plain(unit, key))),
                           r.method, r.score.percent))
    return out


def inline_emitters(root: Path = ROOT, objects: Path | None = None) -> dict[str, list[str]]:
    """Each inline (COMDAT ANY) function of ours -> the units whose objects
    emit it (every unit that calls it, at /Od)."""
    from homm3.analysis import od_build as ob
    objects = Path(objects or root / "build/od-build/obj")
    out = collections.defaultdict(list)
    for path in sorted(objects.glob("*.obj")):
        names = {}
        listed = path.with_suffix(".names")
        if listed.is_file():
            names = ob.convention_names(ob.object_symbols(path), listed.read_text().split("\n"))
        for name, kind in comdat_selection(path).items():
            if kind == ANY:
                out[names.get(name, name)].append(path.stem)
    return out


def first_user_findings(emitters: dict[str, list[str]], od_of: dict[str, int],
                        owns: list[Own], units: list[str]) -> list[dict]:
    """Inline functions whose /Od body lies in another object than the
    first of ours (in the /Od link order) that emits it. The /Od link keeps
    the first object's copy, behind its first caller there, so the
    original's first caller is in that object: our first user calls a
    helper the original did not there, or the object holding the /Od copy
    calls it in the original and not in ours."""
    starts = sorted((f.od, f.unit) for f in owns)
    keys = [va for va, _u in starts]
    rank = {u: i for i, u in enumerate(units)}
    out = []
    for name, users in emitters.items():
        va = od_of.get(name)
        if va is None:
            continue
        k = bisect.bisect_right(keys, va) - 1
        if k < 0:
            continue
        holder = starts[k][1]
        placed = [u for u in users if u in rank]
        if not placed:
            continue
        first = min(placed, key=rank.__getitem__)
        if holder != first:
            out.append({"name": name, "od": va, "holder": holder, "first": first,
                        "holder_emits": holder in users})
    return out


def runs(owns: list[Own]) -> list[tuple[str, list[Own]]]:
    """The /Od image's own functions in address order, cut where the unit changes."""
    out: list[tuple[str, list[Own]]] = []
    for f in sorted(owns, key=lambda f: f.od):
        if out and out[-1][0] == f.unit:
            out[-1][1].append(f)
        else:
            out.append((f.unit, [f]))
    return out


def strays(seq: list[tuple[str, list[Own]]]) -> list[tuple[Own, str, str]]:
    """Functions outside their unit's object: (function, the unit before,
    the unit after). A run lying between two runs of one other unit, and
    shorter than the two, is inside that unit's object; after those are
    taken out, every run of a unit but its longest is out of place."""
    seq = [(unit, list(fs)) for unit, fs in seq]
    out = []
    changed = True
    while changed:
        changed = False
        for i in range(1, len(seq) - 1):
            (left, lf), (unit, fs), (right, rf) = seq[i - 1], seq[i], seq[i + 1]
            if left == right != unit and len(fs) < len(lf) + len(rf):
                out += [(f, left, right) for f in fs]
                seq[i - 1:i + 2] = [(left, lf + rf)]
                changed = True
                break
    longest = {}
    for i, (unit, fs) in enumerate(seq):
        if unit not in longest or len(fs) > len(seq[longest[unit]][1]):
            longest[unit] = i
    for i, (unit, fs) in enumerate(seq):
        if longest[unit] != i:
            before = seq[i - 1][0] if i else "-"
            after = seq[i + 1][0] if i + 1 < len(seq) else "-"
            out += [(f, before, after) for f in fs]
    return out


def heaviest_rising(values: list[int], weights: list[int]) -> set[int]:
    """Indices of a heaviest strictly increasing subsequence of `values`."""
    n = len(values)
    best, prev = list(weights), [None] * n
    for k in range(n):
        for j in range(k):
            if values[j] < values[k] and best[j] + weights[k] > best[k]:
                best[k] = best[j] + weights[k]
                prev[k] = j
    out, k = set(), max(range(n), key=best.__getitem__) if n else None
    while k is not None:
        out.add(k); k = prev[k]
    return out


def order_findings(owns: list[Own], stray: set[str]) -> list[dict]:
    """Per unit, the functions to move so that our definition order follows
    the /Od order, keeping in place as many functions with a retail address
    as can be (their order is Complete's, which wins). A function to move:

      fix   it has no retail address (Complete inlined or dropped it), so
            nothing contradicts the /Od place: a source-order fix;
      sod   it has one, and Complete's order puts it where ours does: the
            /Od build had it elsewhere (a move before Complete, or a
            pairing error); Complete's order stands.
    """
    by_unit = collections.defaultdict(list)
    for f in owns:
        if f.name not in stray:
            by_unit[f.unit].append(f)
    out = []
    for unit, fs in sorted(by_unit.items()):
        fs.sort(key=lambda f: f.index)
        keep = heaviest_rising([f.od for f in fs], [1000 if f.rva is not None else 1 for f in fs])
        kept = [f for k, f in enumerate(fs) if k in keep]
        for k, f in enumerate(fs):
            if k in keep:
                continue
            # the kept function the /Od build has it behind
            before = [g for g in kept if g.od < f.od]
            after = before[-1].name if before else "-"
            out.append({"unit": unit, "name": f.name, "od": f.od, "index": f.index,
                        "od_after": after, "verdict": "sod" if f.rva is not None else "fix",
                        "method": f.method})
    return out


def unit_order(seq, files: dict[str, str]) -> tuple[list[str], list[tuple[str, str]]]:
    """Units by where their main run lies, and the adjacent pairs whose
    retail file names do not sort that way."""
    first = {}
    sizes = collections.defaultdict(int)
    for unit, fs in seq:
        if len(fs) > sizes[unit]:
            sizes[unit] = len(fs)
            first[unit] = fs[0].od
    units = sorted(first, key=first.get)
    names = [files.get(u, u) for u in units]
    breaks = [(units[i], units[i + 1]) for i in range(len(units) - 1) if names[i] > names[i + 1]]
    return units, breaks


def shared_order(owns: list[Own], path: Path) -> None:
    """Compare native addresses independently of our object and source order.

    Only unique masked matches identify a Chinese body here. Omit tied
    Complete addresses since they cannot establish order between aliases.
    """
    from homm3.analysis import od_ilt
    counts = collections.Counter(f.rva for f in owns if f.rva is not None)
    rows = sorted((f for f in owns if f.method == "identical" and counts[f.rva] == 1),
                  key=lambda f: f.rva)
    up = list(od_ilt.lengths(f.od for f in rows))
    down = list(od_ilt.lengths(-f.od for f in reversed(rows)))[::-1]
    best = max(up, default=0)
    # A row on a longest chain has exactly one possible rank on it.
    ranks = [a if a + b - 1 == best else 0 for a, b in zip(up, down)]
    choices = collections.Counter(ranks)
    summary = collections.Counter()
    with path.open("w") as fh:
        fh.write("unit\tname\tcomplete_rva\tsod_va\trank\tmembership\n")
        for f, rank in zip(rows, ranks):
            member = "none" if not rank else "all" if choices[rank] == 1 else "some"
            summary[member] += 1
            fh.write(f"{f.unit}\t{f.name}\t{f.rva:#x}\t{f.od:#x}\t{rank or '-'}\t{member}\n")
    print(f"[odbuild] Complete vs SoD ordinary definitions, longest common order "
          f"{best:,}/{len(rows):,}, in all longest orders {summary['all']:,}, "
          f"some {summary['some']:,}, none {summary['none']:,} -> {path}")


def _od():
    from homm3.analysis import od_score
    return od_score._od_image(ROOT)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(prog="homm3 odbuild structure", description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--objects", type=Path, default=OUT / "obj")
    parser.add_argument("--out", type=Path, default=OUT)
    args = parser.parse_args(argv)
    owns = own_functions(objects=args.objects)
    files = retail_file_names()
    seq = runs(owns)
    stray_rows = strays(seq)
    stray = {f.name for f, _b, _a in stray_rows}
    units, breaks = unit_order(seq, files)
    orders = order_findings(owns, stray)
    from homm3.analysis import od_build as ob
    od = ob._cached_ours(ROOT, _od(), args.objects, True)
    firsts = first_user_findings(inline_emitters(objects=args.objects), od.od_of, owns, units)
    path = args.out / "structure.tsv"
    path.parent.mkdir(parents=True, exist_ok=True)
    shared_order(owns, args.out / "shared-order.tsv")
    with path.open("w") as fh:
        fh.write("kind\tunit\tname\tod\tdetail\tmethod\tscore\n")
        for f, before, after in stray_rows:
            fh.write(f"stray\t{f.unit}\t{f.name}\t0x{f.od:08x}\tin {before}/{after}\t{f.method}\t{f.score:.2f}\n")
        for a, b in breaks:
            fh.write(f"unit-order\t{a}\t{files.get(a, a)} before {files.get(b, b)}\t-\t{b}\t-\t-\n")
        for r in orders:
            fh.write(f"order-{r['verdict']}\t{r['unit']}\t{r['name']}\t0x{r['od']:08x}\t"
                     f"after {r['od_after']}\t{r['method']}\t-\n")
        for r in firsts:
            emits = "" if r["holder_emits"] else "; ours does not call it there"
            fh.write(f"first-user\t{r['first']}\t{r['name']}\t0x{r['od']:08x}\t"
                     f"/Od copy in {r['holder']}{emits}\t-\t-\n")
    count = collections.Counter(f"order-{r['verdict']}" for r in orders)
    print(f"[odbuild] {len(owns)} of our ordinary definitions paired, {len(units)} units, "
          f"{len(seq)} runs; {len(stray_rows)} functions outside their unit's run; "
          f"{len(breaks)} adjacent units out of file-name order; order: "
          + ", ".join(f"{k} {v}" for k, v in sorted(count.items()))
          + f"; {len(firsts)} inline functions held by another object than our first user"
          + f" ({sum(not r['holder_emits'] for r in firsts)} of them in an object of ours that does"
          + f" not call them) -> {path}")
    return 0


if __name__ == "__main__":
    import sys
    sys.exit(main())

"""homm3.verify.import_slots - LINK's import slot order from a /VERBOSE link.

    homm3 link --out build/slots/game.exe -- /VERBOSE
    homm3 verify import-slots build/slots/game.link.log --candidate build/slots/game.exe
    homm3 verify import-slots LOG --candidate EXE --runs KERNEL32.dll:1=+2 \\
        --runs IFC20.dll:1=+1 --runs KERNEL32.dll:2=+1

LINK sorts every `.idata$5` contribution, in load order, by DLL name with
MSVCRT's unstable `qsort`: each loaded import (those `/OPT:REF` later drops
included) and each DLL's null thunk. The comparison reads DLL names only,
so the permutation is a function of the sequence of names: of the run
lengths of the load order (docs/reference/link-layout.md, "Import
libraries and dropped imports").

Two checks follow from that:

- **The model.** The candidate's own table is predicted from its verbose
  load order and compared with the linked file, slot for slot.
- **Retail's dropped imports.** Retail's hint/name records give the load
  order of the imports its table holds; the imports it loaded and dropped
  are only a count per run. For a vector of run lengths (the candidate's,
  changed by `--runs DLL:N=+K`, the N-th run of DLL) each DLL is solved on
  its own: which load positions were dropped imports, such that the
  remaining ones, read in sorted order, are retail's slots. A DLL without
  a solution refutes the vector; the solutions say between which present
  imports the dropped ones were loaded, which names the object (and the
  stretch of its functions) that referred to them.

Nothing here is gated.
"""
from __future__ import annotations

import argparse
import bisect
import itertools
import re
import sys
from collections import Counter
from pathlib import Path

#: MSVCRT qsort's cutoff below which it runs its shortsort.
CUTOFF = 8


def qsort_partition(a, p, lo, hi, mid):
    """Partition parallel keys and indices. The range between the two
    scans (higuy inclusive, loguy exclusive) is already in final order."""
    a[mid], a[lo] = a[lo], a[mid]
    p[mid], p[lo] = p[lo], p[mid]
    pivot = a[lo]
    loguy, higuy = lo, hi + 1
    while True:
        loguy += 1
        while loguy <= hi and a[loguy] <= pivot:
            loguy += 1
        higuy -= 1
        while higuy > lo and a[higuy] >= pivot:
            higuy -= 1
        if higuy < loguy:
            break
        a[loguy], a[higuy] = a[higuy], a[loguy]
        p[loguy], p[higuy] = p[higuy], p[loguy]
    a[lo], a[higuy] = a[higuy], a[lo]
    p[lo], p[higuy] = p[higuy], p[lo]
    return higuy, loguy


def qsort_indices(a, p, *, first_key=None):
    """Sort parallel key and index lists in place, yielding finished
    ranges in order. A caller seeking an impossible fold can stop early.
    Skip subtrees strictly below first_key only after partitioning."""
    stack = [(0, len(a) - 1)] if a else []
    while stack:
        lo, hi = stack.pop()
        if lo > hi:  # already final, from higuy through loguy - 1
            yield from p[hi:lo]
            continue
        size = hi - lo + 1
        if size <= CUTOFF:
            end = hi + 1
            while hi > lo:
                top = lo
                for q in range(lo + 1, hi + 1):
                    if a[q] > a[top]:
                        top = q
                a[top], a[hi] = a[hi], a[top]
                p[top], p[hi] = p[hi], p[top]
                hi -= 1
            yield from p[lo:end]
            continue
        mid = lo + size // 2
        higuy, loguy = qsort_partition(a, p, lo, hi, mid)
        if loguy <= hi:
            stack.append((loguy, hi))
        if first_key is None or a[higuy] >= first_key:
            stack.append((loguy, higuy))
            if lo < higuy:
                stack.append((lo, higuy - 1))


def qsort_order(keys: list[int]) -> list[int]:
    """The order MSVCRT's qsort leaves `keys` in, as original indices
    (icf_survivors.vc6_qsort specialised to integer keys)."""
    return list(qsort_indices(list(keys), list(range(len(keys)))))


def load_sequence(log: str) -> list[tuple[str, str, str]]:
    """[(library, member, symbol that pulled it)] in load order, from a
    `/VERBOSE` log (`Found <symbol>` ... `Loaded <library>(<member>)`)."""
    out, found = [], ""
    for line in log.splitlines():
        match = re.match(r"\s+Found (.+?)\s*$", line)
        if match:
            text = match[1]
            decorated = re.search(r"\((\S+)\)$", text)
            found = decorated[1] if decorated and text.startswith('"') else text
            continue
        match = re.match(r"\s+Loaded (\S+)\((.+)\)\s*$", line)
        if match:
            out.append((match[1], match[2], found))
    return out


def contributions(sequence: list[tuple[str, str, str]]) -> list[tuple[str, str | None]]:
    """The `.idata$5` contributions in load order: (DLL name, the import's
    symbol; None for the DLL's null thunk)."""
    out = []
    for _library, member, symbol in sequence:
        if member.lower().endswith(".obj"):
            continue                 # an import library names its members for the DLL
        if symbol.startswith("__IMPORT_DESCRIPTOR_") or symbol == "__NULL_IMPORT_DESCRIPTOR":
            continue
        if symbol.endswith("_NULL_THUNK_DATA"):
            out.append((member, None))
        else:
            out.append((member, symbol.removeprefix("__imp_")))
    return out


def spelled(symbol: str, names: set[str]) -> str | None:
    """The name of `names` (a DLL's hint/name strings) that the loaded
    symbol `symbol` imports; None when the table does not hold it."""
    if symbol in names:
        return symbol
    stdcall = re.match(r"^_(.*)@\d+$", symbol)
    if stdcall and stdcall[1] in names:
        return stdcall[1]
    if symbol.startswith("_") and symbol[1:] in names:
        return symbol[1:]
    return None


def _table(path: Path):
    from homm3.verify import link_diff
    return link_diff.import_table(link_diff.Pe.read(path.read_bytes()))


def _ranks(dlls) -> dict[str, int]:
    return {dll: i for i, dll in enumerate(sorted(set(dlls), key=lambda s: s.encode("latin-1")))}


def predicted_slots(contribs: list[tuple[str, str | None]]) -> dict[str, list[str]]:
    """{DLL: the loaded symbols in the order LINK's sort leaves them}."""
    rank = _ranks(dll for dll, _ in contribs)
    out: dict[str, list[str]] = {}
    for index in qsort_order([rank[dll] for dll, _ in contribs]):
        dll, symbol = contribs[index]
        if symbol is not None:
            out.setdefault(dll, []).append(symbol)
    return out


def model_findings(contribs, table) -> list[str]:
    """Where the prediction from `contribs` and a linked table disagree."""
    slots = predicted_slots(contribs)
    findings = []
    for entry in table:
        names = [thunk[0] for thunk in entry.thunks]
        if any(not isinstance(name, str) for name in names):
            continue                                   # ordinals carry no name to pair
        held = set(names)
        got = [name for name in (spelled(s, held) for s in slots.get(entry.dll, [])) if name]
        if got != names:
            findings.append(f"{entry.dll}: predicted slot order differs from the linked table")
    return findings


def solve(sorted_positions: list[int], sigma: list[int], null: int, regions: list[int],
          drops: list[int], limit: int) -> list[tuple[int, ...]]:
    """Every set of dropped load positions (at most `limit`) for one DLL.

    `sorted_positions`: the DLL's load positions (0-based, its own
    contributions only) in the order the sort leaves them; `sigma`: per
    slot of retail's table, the import's rank in retail's load order;
    `null`: the null thunk's load position; `regions`: the lengths of the
    DLL's runs; `drops`: the dropped imports of each run. The positions
    kept must be order-isomorphic to `sigma`."""
    total, wanted = len(sorted_positions), len(sigma)
    bounds = list(itertools.accumulate(regions))
    region = [bisect.bisect_right(bounds, x) for x in range(total)]
    solutions: list[tuple[int, ...]] = []
    dropped: list[int] = []
    used = [0] * len(regions)
    kept_positions: list[int] = []
    kept_ranks: list[int] = []

    def walk(i: int, j: int) -> None:
        if len(solutions) >= limit:
            return
        if i == total:
            if j == wanted:
                solutions.append(tuple(sorted(dropped)))
            return
        x = sorted_positions[i]
        if x == null:
            walk(i + 1, j)
            return
        if j < wanted:
            rank = sigma[j]
            at = bisect.bisect_left(kept_positions, x)
            if x >= rank and (at == 0 or kept_ranks[at - 1] < rank) \
                    and (at == len(kept_positions) or kept_ranks[at] > rank):
                kept_positions.insert(at, x)
                kept_ranks.insert(at, rank)
                walk(i + 1, j + 1)
                kept_positions.pop(at)
                kept_ranks.pop(at)
        if used[region[x]] < drops[region[x]]:
            used[region[x]] += 1
            dropped.append(x)
            walk(i + 1, j)
            dropped.pop()
            used[region[x]] -= 1

    walk(0, 0)
    return solutions


def _runs(contribs) -> list[tuple[str, list[tuple[str, str | None]]]]:
    return [(dll, list(group)) for dll, group in itertools.groupby(contribs, key=lambda c: c[0])]


def retail_placements(contribs, retail_table, extra: dict[tuple[str, int], int],
                      limit: int) -> list[str]:
    """The report of `--runs`: per DLL, the solutions for the run-length
    vector `contribs` has after `extra` ({(DLL, run number from 1): +K})."""
    runs = _runs(contribs)
    seen: Counter = Counter()
    lengths = []
    for dll, group in runs:
        seen[dll] += 1
        lengths.append((dll, len(group) + extra.get((dll, seen[dll]), 0), group))
    rank = _ranks(dll for dll, _n, _g in lengths)
    keys = [rank[dll] for dll, n, _g in lengths for _ in range(n)]
    order = qsort_order(keys)
    lines = ["runs: " + ", ".join(f"{dll} {n}" for dll, n, _g in lengths)]
    for entry in retail_table:
        dll = next((d for d in rank if d.lower() == entry.dll.lower()), None)
        if dll is None:
            lines.append(f"{entry.dll}: not loaded by the candidate")
            continue
        if any(record is None for record in entry.records):
            lines.append(f"{dll}: ordinal imports, no load order to read")
            continue
        slots = sorted(range(len(entry.records)), key=lambda i: entry.records[i])
        rank_of = {slot: r for r, slot in enumerate(slots)}
        sigma = [rank_of[i] for i in range(len(entry.records))]
        by_rank = [entry.thunks[slot][0] for slot in slots]
        held = set(by_rank)
        own = [i for i, key in enumerate(keys) if key == rank[dll]]
        compact = {g: j for j, g in enumerate(own)}
        positions = [compact[i] for i in order if keys[i] == rank[dll]]
        regions = [n for d, n, _g in lengths if d == dll]
        present = [sum(1 for _d, symbol in group if symbol is not None and spelled(symbol, held))
                   for d, _n, group in lengths if d == dll]
        drops = [size - kept - (1 if r == 0 else 0)
                 for r, (size, kept) in enumerate(zip(regions, present))]
        null = regions[0] - 1
        if sum(present) != len(sigma) or min(drops) < 0:
            lines.append(f"{dll}: the candidate loads {sum(present)} of retail's "
                         f"{len(sigma)} imports; no vector to test")
            continue
        solutions = solve(positions, sigma, null, regions, drops, limit)
        capped = " (limit reached)" if len(solutions) >= limit else ""
        lines.append(f"{dll}: {len(sigma)} imports, dropped per run {drops}: "
                     f"{len(solutions)} solution(s){capped}")
        if not sum(drops) or not solutions:
            continue
        bounds = list(itertools.accumulate(regions))
        per_run: list[set] = [set() for _ in regions]
        for solution in solutions:
            chosen = set(solution)
            before = 0
            places: list[list[str]] = [[] for _ in regions]
            for x in range(len(positions)):
                if x == null:
                    continue
                if x in chosen:
                    places[bisect.bisect_right(bounds, x)].append(
                        by_rank[before - 1] if before else "(first)")
                else:
                    before += 1
            for r, place in enumerate(places):
                per_run[r].add(tuple(place))
        for r, variants in enumerate(per_run):
            if not drops[r]:
                continue
            lines.append(f"  run {r + 1}: {len(variants)} placement(s) of its {drops[r]} "
                         "dropped import(s), each loaded after:")
            for column in range(drops[r]):
                after = sorted({variant[column] for variant in variants},
                               key=lambda name: by_rank.index(name) if name in held else -1)
                lines.append(f"    #{column + 1}: " + ", ".join(after))
    return lines


def main(argv: list[str] | None = None) -> int:
    from homm3.core import common
    from homm3.build.link import candidate as candidate_path
    parser = argparse.ArgumentParser(prog="homm3 verify import-slots",
                                     description=__doc__.splitlines()[0])
    parser.add_argument("log", type=Path, help="the /VERBOSE log of the candidate's link")
    parser.add_argument("--candidate", type=Path, default=common.HOMM3_DIR / candidate_path(),
                        help="the file that link wrote")
    parser.add_argument("--runs", action="append", default=[], metavar="DLL:N=+K",
                        help="retail loaded K more imports in the N-th run of DLL "
                             "(repeatable); solves retail's dropped imports for that vector")
    parser.add_argument("--limit", type=int, default=1000000,
                        help="solutions to enumerate per DLL")
    args = parser.parse_args(argv)
    contribs = contributions(load_sequence(args.log.read_text(encoding="latin-1")))
    findings = model_findings(contribs, _table(args.candidate))
    for finding in findings:
        print(f"[import-slots] {finding}")
    print(f"[import-slots] {len(contribs)} .idata$5 contributions; the model "
          + ("reproduces the candidate's table" if not findings else "does NOT reproduce it"))
    if not args.runs:
        return 0
    extra = {}
    for text in args.runs:
        match = re.fullmatch(r"(.+):(\d+)=\+?(\d+)", text)
        if not match:
            parser.error(f"--runs {text}: expected DLL:N=+K")
        extra[(match[1], int(match[2]))] = int(match[3])
    from homm3.core.post_link import linked_view, read_edits
    retail, _findings = linked_view(bytes(common.load_image()[0].data), read_edits())
    from homm3.verify import link_diff
    table = link_diff.import_table(link_diff.Pe.read(retail))
    for line in retail_placements(contribs, table, extra, args.limit):
        print(f"[import-slots] {line}")
    return 0


if __name__ == "__main__":
    sys.exit(main())

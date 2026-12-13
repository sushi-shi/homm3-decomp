"""Annotate named game definitions using exact Chinese SoD matches.

    homm3 odbuild addresses [UNIT ...] [--write]

The Complete RVA identifies a source claim. The unit and decorated name
identify the same function in the Chinese ledger. Require a current source
fingerprint and a unique pairing, including for overloads. Never replace
an existing claim or derive an extent by subtracting adjacent addresses.
"""
from __future__ import annotations

import argparse
from collections import Counter
import re

from homm3.analysis import od_build, od_claims, od_score
from homm3.core import claim_macros, paths
from homm3.match import status
from homm3.retail_labels import source


def candidates(selected, image):
    complete = status.load_baseline()
    chinese = od_score.load_ledger()
    addresses = Counter(int(row.od_va, 0) for row in chinese.values() if row.od_va != "-")
    rvas = {key: row.rva for key, row in complete.items() if row.rva is not None}
    owners = Counter(rvas.values())
    hashes = status.source_hashes(only_units=selected, rvas=rvas)
    for (unit, name), row in chinese.items():
        if selected and unit not in selected:
            continue
        if row.state != "paired" or row.cur != 100 or not row.src_hash or row.od_va == "-":
            continue
        key = unit, name.removesuffix("@" + unit)
        rva = rvas.get(key)
        if rva is None or owners[rva] != 1 or hashes.get(key) != row.src_hash:
            continue
        va = int(row.od_va, 0)
        body = image.functions.get(va)
        if addresses[va] == 1 and body and body.size > 0:
            yield (unit, rva), (va, body.size)


def annotate(unit, text, by_rva):
    lines = text.split("\n")
    masked = source.mask_lexical_noise(text).split("\n")
    edits = {}
    seen = set()
    present = 0
    for i, line in enumerate(masked):
        match = re.match(r"^([ \t]*)VA\s*\(\s*(0[xX][0-9a-fA-F]+)\s*,", line)
        if not match:
            continue
        key = unit, source.rva_of(match[2], unit)
        if key not in by_rva:
            continue
        if key in seen:
            raise ValueError(f"{unit}:{i + 1}: repeated VA {match[2]}")
        seen.add(key)
        va, size = by_rva[key]
        j = i + 1
        while j < len(masked) and claim_macros.CLAIM_LINE_RE.match(masked[j]):
            old = od_claims.CLAIM.match(masked[j])
            if old:
                if (int(old[1], 0), int(old[2], 0)) != (va, size):
                    raise ValueError(f"{unit}:{j + 1}: existing OD_ADDRESS disagrees with ledger")
                present += 1
                break
            if masked[j].lstrip().startswith("DC_LOC"):
                break
            j += 1
        if j < len(masked) and not od_claims.CLAIM.match(masked[j]):
            if not masked[j].strip():
                raise ValueError(f"{unit}:{i + 1}: interrupted claim block")
            cr = "\r" if lines[i].endswith("\r") else ""
            edits[j] = f"{match[1]}OD_ADDRESS({va:#x}, {size:#x}){cr}"
    for j in reversed(edits):
        lines.insert(j, edits[j])
    return "\n".join(lines), len(edits), present


def main(argv=None):
    parser = argparse.ArgumentParser(prog="homm3 odbuild addresses", description=__doc__)
    parser.add_argument("units", nargs="*")
    parser.add_argument("--write", action="store_true")
    args = parser.parse_args(argv)
    if not paths.is_game():
        parser.error("select the game for Chinese SoD addresses")
    files = od_claims.units(None)
    if missing := set(args.units) - files.keys():
        parser.error(f"unknown units: {', '.join(sorted(missing))}")
    selected = set(args.units) or set(files)
    by_rva = dict(candidates(selected, od_build.od_image()))
    updates = {}
    added = present = 0
    for unit in sorted(selected):
        path = od_score.ROOT / files[unit]
        if path.suffix != ".cpp":
            continue
        data, n, existing = annotate(unit, path.read_bytes().decode("latin1"), by_rva)
        present += existing
        if n:
            updates[path] = data.encode("latin1")
            added += n
    if args.write:
        for path, data in updates.items():
            path.write_bytes(data)
    print(f"[odbuild addresses] {present} already present, {added} "
          f"{'added to' if args.write else 'available in'} {len(updates)} sources")


if __name__ == "__main__":
    main()

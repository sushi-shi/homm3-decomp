"""Names for the numbers in the ERA C++.

  python3 era/names constants [VALUE...]   names and bare uses by value
  python3 era/names enums [TEXT]           census of the enums
  python3 era/names literals [TEXT]        numbers where a name is due

Run it in `nix develop .#era`, after the Linux build (`nix run .#linux`), which
gives the compiler's arguments and the generated headers. README.md beside
this file says more."""
from __future__ import annotations

import argparse
from collections import Counter
from pathlib import Path
import sys

import census
import constants
import domains
import facts
import literals

ROOT = facts.ROOT


def write(path, header, rows):
    path = Path(path)
    path.parent.mkdir(parents=True, exist_ok=True)
    rows = ["\t".join(str(field).replace("\t", " ") for field in row) for row in rows]
    path.write_text("\n".join([header, *rows]) + "\n", encoding="utf-8")
    print(f"{len(rows)} rows in {path}")


def show_constants(options, table, known):
    if options.export:
        print(f"{constants.export(table, options.export)} names in {options.export}")
    if options.table:
        write(options.table, "value\tkind\tdomain\tname\twhere\tsource", constants.table_rows(table, known))
    if options.words:
        constants.show(table, known, [int(word, 0) for word in options.words])
        return 0
    rows = constants.names(table)
    print(f"{len(rows)} names for {len({row[0] for row in rows})} values, "
          f"{sum(constants.owner(row[4]) == 'era' for row in rows)} of them ERA's")
    print(f"{sum(1 for _ in known.sites())} numbers written bare in the ERA sources")
    mixed = constants.mixed(known)
    count = sum(len(sites) for _, sites in mixed.values())
    print(f"{len(mixed)} values have a name in a kind and are written bare there, {count} times")
    settled = {id(row): state for state, _, row, _, _, _ in literals.sort(known) if state in ("kept", "plain", "amount")}
    if not options.all:
        mixed = {key: (uses, [site for site in sites if id(site[1]) not in settled]) for key, (uses, sites) in mixed.items()}
        mixed = {key: held for key, held in mixed.items() if held[1]}
    left = sum(len(sites) for _, sites in mixed.values())
    print(f"{count - left} of them say themselves what they are, see literals" if not options.all else "all of them:")
    for (enum, value), (uses, sites) in sorted(mixed.items(), key=lambda item: -len(item[1][1])):
        print(f"  {known.enum_name(enum)} {value} = {' or '.join(sites[0][2])}: {uses} by name, {len(sites)} bare")
        for file, row, _ in sites[:4] if not options.all else sites:
            print(f"      {file}:{row['line']}: {domains.source_line(file, row['line'])[:120]}")
    path = Path(options.luau)
    if not path.exists():
        print(f"no Luau names to compare: {path} is not there")
        return 0
    good, bad, missing, ends, (near, far), alone = constants.luau(table, path)
    print(f"Interface: {good} names correspond to an enumerator of the same value, {len(bad)} do not, "
          f"{len(missing)} have none; {ends} more are the ends of a list")
    for name, word, value, called, held in bad:
        print(f"  {name}.{word} = {value}: {called} is {held}")
    for name, word, value, called in missing:
        print(f"  {name}.{word} = {value}: C++ has no {called}")
    print(f"Tables of one rule: {near} names correspond to an enum, {len(far)} have another name there, or none")
    for name, word, value, enum, found in far:
        print(f"  {name}.{word} = {value}: {enum} has {' or '.join(found) or 'no member'}")
    print(f"{len(alone)} tables of one rule describe what C++ has no enum for"
          + (": " + ", ".join(f"{name} ({count})" for name, count in alone) if options.all else ""))
    return 0


def show_enums(options, table, known):
    enums = [row for row in table["enums"].values() if row["file"] and constants.owner(row["file"]) == "era"]
    members, places = census.uses(table)
    text = " ".join(options.words)
    if options.table:
        write(options.table, "enum\tfile\tline\tmembers\tuses\tplaces", (
            (known.enum_name(key), row["file"], row["line"], " ".join(f"{n}={v}" for n, v, _ in row["members"]),
             sum(members[key, n] for n, _, _ in row["members"]),
             ", ".join(f"{known.terms[place][0]} {count}" for place, count in places[key].most_common(6)))
            for key, row in table["enums"].items() if row["file"] and constants.owner(row["file"]) == "era"))
    if text:
        for key, row in table["enums"].items():
            if text.lower() in (known.enum_name(key) + " " + " ".join(n for n, _, _ in row["members"])).lower():
                print(f"{known.enum_name(key)}  {row['file']}:{row['line']}")
                for name, value, _ in row["members"]:
                    print(f"  {name} = {value}: {members[key, name]} uses")
                for place, count in places[key].most_common(12):
                    print(f"  meets {known.terms[place][0]} ({count})")
        return 0
    written = [row for row in enums if not row["file"].startswith("build/")]
    print(f"{len(enums)} enums of ERA with {sum(len(row['members']) for row in enums)} members, "
          f"{len(written)} written by hand, {sum(not row['name'] for row in written)} of these without a name")
    found = census.pairs(table, known)
    for kind, title in (("same", "say the same"), ("alike", "share members"), ("meet", "meet one declaration")):
        rows = [row for row in found if row[0] == kind]
        print(f"{len(rows)} pairs {title}")
        for _, a, b, shared in rows if options.all or kind != "meet" else rows[:0]:
            left, right = table["enums"][a], table["enums"][b]
            print(f"  {known.enum_name(a)} ({left['file']}:{left['line']}) and {known.enum_name(b)} ({right['file']}:{right['line']}): "
                  + ", ".join(f"{name}={value}" for name, value in shared[:8]))
    lost = list(census.unused(table))
    print(f"{sum(len(names) for _, names in lost)} members never used")
    for row, names in lost:
        print(f"  {row['file']}:{row['line']} {row['name']}: {' '.join(names)}")
    return 0


def show_literals(options, table, known):
    text = " ".join(options.words)
    states, reasons, rows = Counter(), Counter(), []
    used = set()
    for state, file, row, enum, members, why in literals.sort(known):
        states[state] += 1
        if state in ("plain", "kept"):
            reasons[state, why[0]] += 1
            used.add(why[1])
        rows.append((state, f"{file}:{row['line']}", row["kind"], row["text"], ", ".join(literals.places(known, row)),
                     f"{known.enum_name(enum)}{'.' + '|'.join(members) if members else ''}" if enum else "",
                     why[0] if state in ("plain", "kept") else "", domains.source_line(file, row["line"])))
    if options.table:
        write(options.table, "state\twhere\tposition\tvalue\tdeclaration\tenum\treason\tsource", rows)
    print(f"{len(rows)} numbers: " + ", ".join(
        f"{states[state]} {state}" for state in ("typed", "named", "unclear", "flow", "kept", "plain", "amount")))
    missing = list(literals.unread(known))
    print(f"{len(missing)} numbers that the syntax tree does not show")
    for file, line, number in missing[:None if options.all else 10]:
        print(f"  {file}:{line}: {number}")
    for rule in literals.rules():
        if rule[5] not in used:
            print(f"{literals.KEPT.name}:{rule[5]} fits no number")
    if options.all:
        for (state, reason), count in reasons.most_common():
            print(f"  {count:6} {state}: {reason}")
    due = ("typed", "named", "unclear")
    left = [row for row in rows if (text in "\t".join(row) if text else row[0] in (*due, "flow") if options.all else row[0] in due)]
    for row in left if text or options.all else left[:40]:
        print(f"  {row[0]:7} {row[1]}: {row[3]} {row[2]} {row[4]} {row[5]} | {row[7][:100]}")
    return 1 if options.check and (any(states[state] for state in due) or missing) else 0


def main():
    parser = argparse.ArgumentParser(prog="era/names", description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("report", choices=("constants", "enums", "literals"))
    parser.add_argument("words", nargs="*", help="values, or a text to look for")
    parser.add_argument("--table", metavar="FILE", help="write the whole table")
    parser.add_argument("--export", metavar="FILE", help="constants: write value, name, kind, scope, file, line")
    parser.add_argument("--luau", metavar="FILE", default=str(ROOT / "build/names/luau-constants.tsv"),
                        help="constants: the names on the Luau side (value, name, table, file, line)")
    parser.add_argument("--all", action="store_true", help="print every row")
    parser.add_argument("--check", action="store_true", help="literals: fail while a name is due")
    parser.add_argument("--base", default=domains.BASE, help="what the ERA branch is compared with (default %(default)s)")
    parser.add_argument("--jobs", type=int, default=8)
    options = parser.parse_args()
    table = facts.load(options.jobs)
    known = domains.Domains(table, options.base)
    return {"constants": show_constants, "enums": show_enums, "literals": show_literals}[options.report](options, table, known)


if __name__ == "__main__":
    sys.exit(main())

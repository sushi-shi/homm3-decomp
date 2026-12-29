"""Account for every trigger of the original ERM scripts, one ledger row each.

    python3 era/parity.py "$ERA_2306"             report, and fail on gaps
    python3 era/parity.py "$ERA_2306" --seed      add rows for new triggers
    python3 era/parity.py "$ERA_2306" --open wog  list the open rows of a mod

A ledger holds the scripts of one mod, sorted by script and line. Line 0 is
the script itself: its constants, its instructions that run once and any
rule outside a trigger. "$OB(63)" is what runs after a visit to object 63,
written !$ in the script instead of !?.

    status   meaning
    open     not compared with the port yet
    same     the port does the same; `port` names the module and handler
    fixed    was different; `note` says what changed
    dead     never runs or has no effect in the original; the port has it too,
             kept from running by the same cause, see bugs.py
    differs  still different; `note` says how and what it needs
    none     nothing to port; `note` says why
"""
import argparse
from collections import Counter
import csv
import hashlib
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parent
LEDGERS = {
    "Advanced Classes Mod": "ac", "AMER_HumanAI": "human_ai", "Difficulty Mod": "difficulty",
    "Easy Cheats": "easy_cheats", "Enhanced Henchmen": "henchmen",
    "Era Erm Framework": "framework", "ERA Scripts": "es", "Game Enhancement Mod": "gem",
    "Mixed Neutrals": "mixed", "Quick Savings": "quick_savings",
    "Secondary Skills Scrolling": "scrolling", "TrainerX": "trainer",
    "WoG": "portraits", "WoG Scripts": "wog",
}
FIELDS = ["script", "line", "trigger", "status", "port", "note"]
STATUSES = ("open", "same", "fixed", "dead", "differs", "none")
TRIGGER = re.compile(r"!([?$])\s*[A-Z]{2}[^;]*;")


def sources(reference):
    """The inventoried scripts, checked against their pinned blobs."""
    found = {str(p.relative_to(reference)).lower(): p
             for p in (reference / "Mods").rglob("*") if p.is_file()}
    with open(ROOT / "ports.tsv", encoding="utf-8") as table:
        for row in csv.DictReader(table, delimiter="\t", quoting=csv.QUOTE_NONE):
            path = found.get(row["source"].lower())
            if path is None:
                raise SystemExit(f"missing original {row['source']}")
            data = path.read_bytes()
            if hashlib.sha1(b"blob %d\0" % len(data) + data).hexdigest() != row["git_blob"]:
                raise SystemExit(f"{row['source']} is not the pinned version")
            # Campaigns reuse file names, so keep the folder below Data/s.
            _, mod, inner = row["source"].split("/", 2)
            yield mod, re.sub(r"(?i)^data/s/", "", inner), data.decode("cp1251", "replace")


def triggers(text):
    yield 0, "(script)"
    for match in TRIGGER.finditer(text):
        name = ("$" if match[1] == "$" else "") + " ".join(match.group()[2:-1].split())
        yield text.count("\n", 0, match.start()) + 1, name


def load(path):
    if not path.exists():
        return {}
    with open(path, encoding="utf-8", newline="") as table:
        reader = csv.DictReader(table, delimiter="\t", quoting=csv.QUOTE_NONE)
        if reader.fieldnames != FIELDS:
            raise SystemExit(f"{path}: expected the columns {' '.join(FIELDS)}")
        rows = {}
        for row in reader:
            key = row["script"], int(row["line"]), row["trigger"]
            if None in row.values() or None in row or key in rows:
                raise SystemExit(f"{path}: malformed or repeated row {key}")
            rows[key] = row
        return rows


def save(path, rows):
    def order(row):
        return row["script"].lower(), int(row["line"]), row["trigger"]
    with open(path, "w", encoding="utf-8", newline="") as table:
        table.write("\t".join(FIELDS) + "\n")
        for row in sorted(rows, key=order):
            table.write("\t".join(str(row[f]) for f in FIELDS) + "\n")


def problems(row):
    if row["status"] not in STATUSES:
        yield f"unknown status {row['status']!r}"
    if row["status"] in ("same", "fixed", "dead") and not row["port"]:
        yield "names no port"
    if row["status"] in ("fixed", "dead", "differs", "none") and len(row["note"]) < 8:
        yield "needs a note"


def read_calls(table, events):
    """Match the typed event list exactly, including extension points with no shipped listener."""
    fields = ["event", "original", "calls", "verdict", "note"]
    reader = csv.DictReader(table, delimiter="\t", quoting=csv.QUOTE_NONE)
    if reader.fieldnames != fields:
        raise ValueError(f"calls.tsv: expected the columns {' '.join(fields)}")
    rows = {}
    for row in reader:
        key = row["event"]
        if None in row or not all(row.values()) or key in rows:
            raise ValueError(f"calls.tsv:{reader.line_num}: malformed or repeated event {key}")
        if key not in events:
            raise ValueError(f"calls.tsv:{reader.line_num}: unknown event {key}")
        if row["verdict"] not in ("same", "fixed", "differs") or (
                row["verdict"] != "same" and len(row["note"]) < 8):
            raise ValueError(f"calls.tsv:{reader.line_num}: missing verdict or explanation for {key}")
        rows[key] = row
    if missing := sorted(set(events) - rows.keys()):
        raise ValueError(f"calls.tsv: missing events {', '.join(missing)}")
    return rows


def event_routes(destination):
    """Join original triggers, native dispatch sites and declarations in the pack."""
    import archive_pack as pack
    import schema

    with (ROOT / "parity/calls.tsv").open(encoding="utf-8", newline="") as table:
        records = read_calls(table, schema.events)
    modules = {name: [] for name in records}
    for path in sorted((ROOT / "scripts").glob("*.luau")):
        source = path.read_bytes()
        if path.stem == "api" or b"--@library" in source.splitlines()[:3]:
            continue
        for key in set(pack.ENTRY.findall(source)):
            name = key.decode()
            if name not in records:
                raise ValueError(f"{path.name}: unknown event {name}")
            modules[name].append(path.stem)
    for name, row in records.items():
        if not modules[name] and row["original"] != "none":
            raise ValueError(f"calls.tsv: no module handles {name}")
    if destination:
        destination.parent.mkdir(exist_ok=True, parents=True)
        with destination.open("w", encoding="utf-8", newline="") as table:
            writer = csv.writer(table, delimiter="\t", lineterminator="\n", quoting=csv.QUOTE_NONE,
                                quotechar=None)
            writer.writerow(["event", "original", "calls", "subscriptions", "verdict", "note"])
            for name in schema.events:
                row = records[name]
                writer.writerow([name, row["original"], row["calls"], " ".join(modules[name]) or "-",
                                 row["verdict"], row["note"]])
    print(f"{len(records)} typed events, {sum(map(len, modules.values()))} subscriptions, "
          f"{sum(not names for names in modules.values())} events without a shipped listener")


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("reference", type=Path, help="checkout of ERA Project 2.306")
    parser.add_argument("--seed", action="store_true")
    parser.add_argument("--open", metavar="LEDGER")
    parser.add_argument("--routes", type=Path, help="write the event ledger with subscribing Luau modules")
    args = parser.parse_args()
    try:
        event_routes(args.routes)
    except ValueError as exc:
        parser.error(str(exc))

    expected = {name: {} for name in LEDGERS.values()}
    for mod, script, text in sources(args.reference):
        for line, trigger in triggers(text):
            keys = expected[LEDGERS[mod]]
            if (script, line, trigger) in keys:
                raise SystemExit(f"{mod}/{script}:{line} {trigger} appears twice")
            keys[script, line, trigger] = None
    errors = []
    total = Counter()
    for name, keys in sorted(expected.items()):
        path = ROOT / "parity" / f"{name}.tsv"
        rows = load(path)
        if args.seed:
            for script, line, trigger in keys:
                rows.setdefault((script, line, trigger), dict(zip(
                    FIELDS, (script, line, trigger, "open", "", ""))))
            save(path, rows.values())
        errors += [f"{name}: no row for {key}" for key in keys if key not in rows]
        errors += [f"{name}: no such trigger {key}" for key in rows if key not in keys]
        errors += [f"{name}: {key} {problem}" for key, row in rows.items() for problem in problems(row)]
        count = Counter(row["status"] for row in rows.values())
        total += count
        print(f"{name:14}" + "".join(f"{count[s]:6} {s}" for s in STATUSES))
        if args.open == name:
            for script, line, trigger in sorted(k for k, r in rows.items() if r["status"] == "open"):
                print(f"  {script}:{line}  {trigger}")
    print(f"{'all':14}" + "".join(f"{total[s]:6} {s}" for s in STATUSES))
    if errors:
        raise SystemExit("\n".join(errors[:40]) + f"\n{len(errors)} problems")


if __name__ == "__main__":
    main()

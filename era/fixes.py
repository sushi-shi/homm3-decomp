"""Trace changes in the Luau edition to the frozen ERA release observations.

    python3 era/fixes.py --against ../h3-era-reference
    python3 era/fixes.py --topic factions --list

Each topic has one tab-separated file. A row is a decision about a problem,
which may have more than one observation. The source markers stay anchored
to the reference even after the code that contained them has moved or gone.
"""
import argparse
from collections import Counter
import csv
from dataclasses import asdict, dataclass
import hashlib
import json
from pathlib import Path
import re
import subprocess
import sys

import bugs

ROOT = Path(__file__).resolve().parents[1]
FOLDER = ROOT / "era/fixes"
SLUG = r"[a-z][a-z0-9]*(?:-[a-z0-9]+)*"
COLUMNS = ["issue", "markers", "status", "before", "after", "reason", "check"]
STATUSES = ("fixed", "guarded", "dormant", "intentional", "duplicate", "open")


def fingerprint(entries):
    data = json.dumps(sorted(entries, key=lambda row: row["id"]), sort_keys=True, ensure_ascii=False)
    return hashlib.sha256(data.encode("utf-8")).hexdigest()


def labels_digest(markers):
    # A stable list of observations still allows two issue numbers to be
    # swapped. Protect the references printed in the decision tables too.
    labels = {key: value["id"] for key, value in markers.items()}
    return hashlib.sha256(json.dumps(labels, sort_keys=True).encode("utf-8")).hexdigest()


def revision(folder):
    return subprocess.check_output(["git", "-C", str(folder), "rev-parse", "HEAD"], text=True).strip()


def freeze(assignment, destination):
    """Assignment is a JSON object mapping topic-number to a bugs.py marker ID."""
    entries = [asdict(marker) for marker in bugs.inventory()]
    index = {entry["id"]: entry for entry in entries}
    if not entries or len(entries) != len(index) or Counter(assignment.values()) != Counter(index.keys()):
        raise ValueError("the assignments must partition the current bugs.py inventory")
    result = {"revision": revision(ROOT), "sha256": fingerprint(entries),
              "markers": {key: index[ref] for key, ref in assignment.items()}}
    result["labels_sha256"] = labels_digest(result["markers"])
    snapshot(result)
    destination.parent.mkdir(exist_ok=True, parents=True)
    with destination.open("x", encoding="utf-8") as file:
        json.dump(result, file, ensure_ascii=False, indent=2)
        file.write("\n")


def snapshot(data, against=None):
    if not re.fullmatch(r"[a-f0-9]{40}", data["revision"]):
        raise ValueError("expected a full reference commit ID")
    markers = data["markers"]
    if not markers or data["sha256"] != fingerprint(markers.values()):
        raise ValueError("changed reference observations")
    if data.get("labels_sha256") != labels_digest(markers):
        raise ValueError("changed reference marker numbers")
    if len({m["id"] for m in markers.values()}) != len(markers):
        raise ValueError("repeated source observation")
    for key, marker in markers.items():
        if not re.fullmatch(r"[a-z]+-[1-9]\d*", key) or marker["kind"] not in ("bug", "uncertain", "dormant"):
            raise ValueError(f"{key}: malformed marker")
    if against:
        if revision(against) != data["revision"]:
            raise ValueError("wrong reference checkout")
        entries = json.loads(subprocess.check_output([sys.executable, str(against / "era/bugs.py"), "--json"]))
        if fingerprint(entries) != data["sha256"]:
            raise ValueError("inventory differs from the reference checkout")
    return markers


@dataclass(frozen=True)
class Decision:
    name: str
    markers: tuple[str, ...]
    status: str
    before: str
    after: str
    reason: str
    check: str


def decisions(path):
    checks = {}
    with path.open(encoding="utf-8", newline="") as file:
        rows = csv.DictReader(file, delimiter="\t", quoting=csv.QUOTE_NONE)
        if rows.fieldnames != COLUMNS:
            raise ValueError(f"{path}: expected {' '.join(COLUMNS)}")
        for row in rows:
            at = f"{path}:{rows.line_num}"
            if None in row or not all(v and v.strip() for v in row.values()):
                raise ValueError(f"{at}: expected {len(COLUMNS)} populated columns")
            if not re.fullmatch(SLUG, row["issue"]) or row["status"] not in STATUSES:
                raise ValueError(f"{at}: invalid issue or disposition")
            refs = () if row["markers"] == "-" else tuple(row["markers"].split())
            if not refs and row["status"] != "fixed":
                raise ValueError(f"{at}: only newly fixed issues may have no reference markers")
            if row["status"] in ("fixed", "guarded"):
                source, sep, case = row["check"].partition("#")
                if not sep or not case.strip() or Path(source).is_absolute() or ".." in Path(source).parts \
                        or not (ROOT / source).is_file():
                    raise ValueError(f"{at}: cite the regression check as path#case")
                file = (ROOT / source).resolve()
                if not file.is_relative_to(ROOT) or file.is_relative_to(path.resolve().parent):
                    raise ValueError(f"{at}: cite a test outside the decisions folder")
                if file not in checks:
                    checks[file] = file.read_text(encoding="utf-8", errors="replace")
                if case not in checks[file]:
                    raise ValueError(f"{at}: no {case!r} in {source}")
                if row["before"] == row["after"]:
                    raise ValueError(f"{at}: give the changed behavior")
            yield Decision(f"{path.stem}/{row['issue']}", tuple(f"{path.stem}-{n}" for n in refs),
                           row["status"], row["before"], row["after"], row["reason"], row["check"])


def review(markers, rows, topic=None):
    covered, issues = {}, {}
    for entry in rows:
        if entry.name in issues:
            raise ValueError(f"{entry.name}: duplicate issue ID")
        issues[entry.name] = entry
        for key in entry.markers:
            if key not in markers:
                raise ValueError(f"{entry.name}: unknown reference marker {key}")
            if key in covered:
                raise ValueError(f"{entry.name}: {key} also belongs to {covered[key]}")
            covered[key] = entry.name
    for entry in issues.values():
        if entry.status == "duplicate":
            if entry.after not in issues:
                if topic and not entry.after.startswith(topic + "/"):
                    continue  # another topic is checked when the whole table runs
                raise ValueError(f"{entry.name}: missing issue {entry.after}")
            if issues[entry.after].status == "duplicate":
                raise ValueError(f"{entry.name}: link directly to the owning issue")
    return issues, set(markers) - covered.keys()


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--freeze", type=Path, help="assign IDs from a JSON object and freeze this checkout")
    parser.add_argument("--folder", type=Path, default=FOLDER)
    parser.add_argument("--against", type=Path, help="check the source facts against the frozen checkout")
    parser.add_argument("--topic", help="check one topic while working on it")
    parser.add_argument("--list", action="store_true", help="print issues and missing decisions")
    args = parser.parse_args()
    file = args.folder / "reference.json"
    try:
        if args.freeze:
            freeze(json.loads(args.freeze.read_text(encoding="utf-8")), file)
            return True
        data = json.loads(file.read_text(encoding="utf-8"))
        markers = snapshot(data, args.against)
        paths = sorted(args.folder.glob("*.tsv"))
        if args.topic:
            markers = {k: v for k, v in markers.items() if k.startswith(args.topic + "-")}
            if not markers:
                raise ValueError(f"unknown topic {args.topic}")
            paths = [p for p in paths if p.stem == args.topic]
        issues, missing = review(markers, (r for p in paths for r in decisions(p)), args.topic)
        totals = Counter(i.status for i in issues.values())
        print(f"Reference {data['revision']}, {len(markers)} observations, {len(missing)} unassigned")
        print(", ".join(f"{totals[k]} {k}" for k in STATUSES))
        if args.list:
            for entry in issues.values():
                print(f"{entry.status:11} {entry.name}  {entry.before} -> {entry.after}  ({entry.check})")
        for key in sorted(missing)[:None if args.list else 5]:
            print(f"unassigned  {key}  {markers[key]['id']}  {markers[key]['text']}")
        for entry in issues.values():
            if entry.status == "open" and not args.list:
                print(f"open        {entry.name}  {entry.reason}")
        return not missing and not totals["open"]
    except (OSError, KeyError, TypeError, ValueError, subprocess.CalledProcessError) as error:
        parser.error(str(error))


if __name__ == "__main__":
    raise SystemExit(0 if main() else 1)

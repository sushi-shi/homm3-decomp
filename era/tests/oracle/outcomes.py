"""Compare player outcomes across two builds from matching original recordings.

Run oracle.py with --outcomes for each build, then pass both report directories.
Draw changes are counted separately. Missing cases and changed inputs fail.
"""
import argparse
from collections import Counter
import gzip
import hashlib
import json
from pathlib import Path


def encoded(value):
    return json.dumps(value, separators=(",", ":"), ensure_ascii=False).encode()


def observable(state):
    """Keep the saved fields, ignoring animation and the kinds of empty slots."""
    for name, value in state.items():
        if name.endswith(".animated"):
            continue
        if name.startswith("map.") and name.endswith(".subtype") and state.get(name[:-7] + "type") == "0":
            continue
        if name.endswith(".portalCount") and state.get(name[:-5]) == "-1":
            continue
        if name.startswith("bank.") and name.endswith(".creature") and state.get(name + "s") == "0":
            continue
        yield name, value


def random_inputs(sections):
    """Distinguish a replayed draw from a reset, and preserve command boundaries."""
    return [(s.seeds, [(d.low, d.high, d.result) for d in s.draws]) for s in sections]


def capture(directory, source, sections, state, *, pictures=(), exports=None):
    """Do not encode caller names or stack frames. The implementation should be free to move."""
    events = []
    for section in sections:
        events.append({
            "command": section.command,
            "menu_dialogs": section.menu_dialogs,
            "dialogs": [say for _, say in section.says],
            "combat": section.battle,
            "log": [entry[:2] for entry in section.log],
            "places": section.places,
            "computers": section.computers,
            "tables": section.tables,
            "options": section.options,
            "before_menu": section.before_menu,
            "after_menu": section.menu_options,
            "failed": section.failed,
        })
    # An image can be within tolerance in one build and identical in another.
    # An omitted frame or a new discrepancy is a visible outcome change.
    frames = [(name, "shown" if verdict in ("equal", "alike", "accepted", "undefined") else verdict)
              for name, verdict in pictures]
    result = {"events": events, "pictures": frames, "state": dict(observable(state))}
    if exports is not None:
        result["exports"] = exports
    data = encoded(result)
    key = hashlib.sha256(data).hexdigest()
    directory.mkdir(exist_ok=True, parents=True)
    file = directory / (key + ".json.gz")
    # Write through a sibling so interrupting a rerun leaves the previous report usable.
    pending = file.with_suffix(".tmp")
    pending.write_bytes(gzip.compress(data, compresslevel=1, mtime=0))
    pending.replace(file)
    rolls = hashlib.sha256(encoded(random_inputs(sections))).hexdigest()
    return {"input": source, "result": key, "draws": rolls}


def load(folder, key):
    if len(key) != 64 or not all(c in "0123456789abcdef" for c in key):
        raise ValueError(f"{folder}: invalid outcome hash")
    path = folder / (key + ".json.gz")
    data = gzip.decompress(path.read_bytes())
    if hashlib.sha256(data).hexdigest() != key:
        raise ValueError(f"{path}: outcome hash mismatch")
    return data


class Missing:
    def __repr__(self):
        return "<absent>"


MISSING = Missing()


def differences(left, right, path=""):
    """Traverse events in order, then final state. A missing value differs from null."""
    if type(left) is type(right) and isinstance(left, dict):
        for key in dict.fromkeys([*left, *right]):
            name = f"{path}.{key}" if path else key
            yield from differences(left.get(key, MISSING), right.get(key, MISSING), name)
    elif type(left) is type(right) and isinstance(left, list):
        if len(left) != len(right):
            yield path + ".length", len(left), len(right)
        for i in range(max(len(left), len(right))):
            a = left[i] if i < len(left) else MISSING
            b = right[i] if i < len(right) else MISSING
            yield from differences(a, b, f"{path}[{i}]")
    elif type(left) is not type(right) or left != right:
        yield path, left, right


def planned_changes(path):
    if path is None:
        return {}
    rows = json.loads(path.read_text(encoding="utf-8"))
    if not isinstance(rows, list):
        raise ValueError(f"{path}: expected a list of changes")
    result = {}
    for i, row in enumerate(rows, 1):
        if (not isinstance(row, dict) or set(row) - {"case", "path", "before", "after", "reason"}
                or not any(field in row for field in ("before", "after"))
                or not all(isinstance(row.get(k), str) and row[k].strip() for k in ("case", "path", "reason"))):
            raise ValueError(f"{path}: invalid change {i}")
        key = row["case"], row["path"]
        if key in result:
            raise ValueError(f"{path}: duplicate change for {key}")
        result[key] = row
    return result


def same_value(a, b):
    if a is MISSING or b is MISSING:
        return a is b
    return json.dumps(a, sort_keys=True) == json.dumps(b, sort_keys=True)


def compare(reference, candidate, changes_file=None, *, audit=None):
    if reference.resolve() == candidate.resolve():
        raise ValueError("the candidate and the reference must be separate")
    planned = planned_changes(changes_file)
    reports = [json.loads((folder / "results.json").read_text(encoding="utf-8"))
               for folder in (reference, candidate)]
    for folder, report in zip((reference, candidate), reports):
        if report["files_checked"] != report["files"] or report["other_checks"] or not report["cases"]:
            raise ValueError(f"{folder}: incomplete run or failed setup checks")
    left, right = (report["cases"] for report in reports)
    if not reports[0]["success"]:
        raise ValueError(f"{reference}: the reference comparison did not pass")
    if any(reports[0].get(key) != reports[1].get(key) for key in ("pictures", "exact_pictures")):
        raise ValueError("different picture comparison settings")
    # Includes expanded 'like' fixtures and symbolic setup commands for the
    # port. The corresponding numeric state slots can move between builds.
    if reports[0].get("inputs") != reports[1].get("inputs"):
        raise ValueError("the scenario commands have changed")
    if left.keys() != right.keys():
        raise ValueError("different cases: " + ", ".join(sorted(left.keys() ^ right.keys())[:5]))
    counts = Counter()
    for title in sorted(left):
        for row in (left[title], right[title]):
            if row.get("errors"):
                raise ValueError(f"{title}: {row['errors'][0]}")
        before, after = left[title].get("outcome"), right[title].get("outcome")
        if not before or not after or right[title]["result"] == "unplayed":
            raise ValueError(f"{title}: missing outcome, rerun with --outcomes")
        if before["input"] != after["input"]:
            raise ValueError(f"{title}: original input changed")
        if before["draws"] != after["draws"]:
            counts["draws"] += 1
        a, b = load(reference / "outcomes", before["result"]), load(candidate / "outcomes", after["result"])
        unexpected, expected = [], 0
        if a != b:
            for name, old, new in differences(json.loads(a), json.loads(b)):
                entry = planned.pop((title, name), None)
                matches = (entry and same_value(old, entry.get("before", MISSING))
                           and same_value(new, entry.get("after", MISSING)))
                if audit is not None:
                    # An absent field differs from a field explicitly set to null.
                    row = {"case": title, "path": name, "review": "planned" if matches else "unexpected"}
                    if old is not MISSING:
                        row["before"] = old
                    if new is not MISSING:
                        row["after"] = new
                    if matches:
                        row["reason"] = entry["reason"]
                    audit.write(json.dumps(row, ensure_ascii=False) + "\n")
                if matches:
                    print(f"CHANGE {title}: {name}: {old!r} -> {new!r}: {entry['reason']}"[:500])
                    expected += 1
                else:
                    unexpected.append((name, old, new))
        if unexpected:
            counts["differ"] += 1
            name, old, new = unexpected[0]
            print(f"FAIL {title}: {len(unexpected)} differences, first at {name}: {old!r} -> {new!r}"[:500])
        elif expected:
            counts["changed"] += 1
        else:
            counts["agree"] += 1
    if planned:
        raise ValueError(f"{changes_file}: unused changes: {list(planned)[:5]}")
    print(f"{counts['agree']} outcomes agree, {counts['changed']} changed as planned, {counts['differ']} differ, "
          f"{counts['draws']} cases have changed draws")
    if not reports[1]["success"]:
        print("The candidate's comparison with ERA also reported differences. See its differences.tsv.")
    return not counts["differ"]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("reference", type=Path)
    parser.add_argument("candidate", type=Path)
    parser.add_argument("--changes", type=Path, help="JSON file of deliberate field changes for these cases")
    parser.add_argument("--audit", type=Path, help="write all changed fields as JSON lines to a new file")
    args = parser.parse_args()
    try:
        if args.audit:
            with args.audit.open("x", encoding="utf-8") as audit:
                passed = compare(args.reference, args.candidate, args.changes, audit=audit)
        else:
            passed = compare(args.reference, args.candidate, args.changes)
        raise SystemExit(0 if passed else 1)
    except (ValueError, KeyError, OSError, EOFError) as error:
        parser.exit(2, f"{error}\n")


if __name__ == "__main__":
    main()

"""Review a Luau generator run against the frozen, independently recorded ERA run.

Every changed seed needs its own before and after fingerprints. A new seed,
an altered observer or a different sequence of random values cannot be
approved as a change to the map. Retain the first caller and pool differences
to distinguish a rules change from another map with the same object count.
"""

import json
import re

from oracle import Problem, file_hash


def unique(pairs):
    entries = dict(pairs)
    if len(entries) != len(pairs):
        raise Problem("duplicate map result or approval field")
    return entries


def load(path):
    try:
        return json.loads(path.read_text(), object_pairs_hook=unique)
    except (OSError, ValueError) as error:
        raise Problem(f"cannot read {path}: {error}") from error


def same(a, b):
    # JSON booleans and floating-point values must not stand in for integers.
    return json.dumps(a, sort_keys=True) == json.dumps(b, sort_keys=True)


def check_run(requests, records, port):
    """Return each map's matched draw count and the next caller, if any."""
    finished, breaks = {}, {}
    for kind, *fields in records:
        if kind in ("different", "say", "fail", "stuck", "crash", "fault"):
            raise Problem(f"generator {kind}: {' '.join(fields)}")
        if kind not in ("map", "break"):
            continue
        name, *data = fields
        table = finished if kind == "map" else breaks
        if name not in requests or name in table:
            raise Problem(f"duplicate or unrequested {kind} for {name}")
        table[name] = data
    if missing := requests.keys() - finished.keys():
        raise Problem(f"unfinished maps: {sorted(missing)}")
    callers = {}
    for name, result in finished.items():
        answer, used, total, seeds, _ = map(int, result)
        feed = port / f"{name}.feed"
        made = (port / f"{name}.rolls").stat().st_size // 4
        if answer != 0 or seeds != 1 or total * 8 != feed.stat().st_size:
            raise Problem(f"{name}: result {answer}, seeded {seeds} times, trace of {total} draws")
        if not (0 <= used <= min(total, made)):
            raise Problem(f"{name}: bad matching prefix {used} of {total}, generated {made}")
        if name in breaks:
            index, caller, _ = breaks[name]
            if not caller or int(index) != used or used == made:
                raise Problem(f"{name}: missing or inconsistent first changed caller")
            callers[name] = {"draw": used + 1, "caller": caller}
        elif used != made:
            raise Problem(f"{name}: {made - used} untraced draws")
        elif made < total:
            callers[name] = {"draw": used + 1, "caller": "end of map"}
    return callers


def review_inputs(reference, candidate):
    for key in ("fixture", "definitions"):
        if not same(reference[key], candidate[key]):
            raise Problem(f"changed generator {key}")
    for key in ("generator.era", "functions.txt"):
        if reference["sha256"][key] != candidate["sha256"][key]:
            raise Problem(f"changed recording dependency {key}")
    before, after = reference["maps"], candidate["maps"]
    if not before or before.keys() != after.keys():
        raise Problem(f"different set of map requests: {sorted(before.keys() ^ after.keys())}")
    for name, old in before.items():
        original, finished = old["original"], old["port"]
        if "fault" not in original:
            if any(not same(original[k], finished[k]) for k in ("map", "draws", "rolls", "pool")):
                raise Problem(f"{name}: reference did not match the original")
        elif finished["draws"] < original["draws"] or "map" in original:
            raise Problem(f"{name}: reference has an inconsistent fault prefix")
        row = after[name]
        for key in ("request", "original"):
            if not same(old[key], row[key]):
                raise Problem(f"{name}: changed {key} evidence")
        for side in (finished, row["port"]):
            if (set(side) != {"draws", "objects", "map", "pool", "rolls"} or
                    any(type(side[k]) is not int or side[k] < 1 for k in ("draws", "objects")) or
                    any(not re.fullmatch("[0-9a-f]{64}", str(side[k])) for k in ("map", "pool", "rolls"))):
                raise Problem(f"{name}: incomplete generator result")
        if finished["draws"] == row["port"]["draws"] and finished["rolls"] != row["port"]["rolls"]:
            raise Problem(f"{name}: changed random values")


def review(reference_path, candidate, decisions):
    """Repeatable using the two reports. Both the reasons and the first differences are audited."""
    reference = load(reference_path)
    review_inputs(reference, candidate)
    if not isinstance(decisions, dict):
        raise Problem("expected a dictionary of decisions indexed by map")
    first = candidate["first"]
    if not isinstance(first, dict) or first.keys() - reference["maps"].keys():
        raise Problem("unexpected map diagnostics")
    audit = []
    for name in sorted(reference["maps"]):
        old = reference["maps"][name]
        before, after = old["port"], candidate["maps"][name]["port"]
        detail = first.get(name, {})
        if same(before, after) and name not in first:
            continue
        if not isinstance(detail, dict) or detail.keys() - {"caller", "pool"} or (name in first and not detail):
            raise Problem(f"{name}: unexpected diagnostic")
        if (before["pool"] != after["pool"]) != ("pool" in detail):
            raise Problem(f"{name}: inconsistent first treasure change")
        if before["draws"] != after["draws"] and "caller" not in detail:
            raise Problem(f"{name}: missing first changed draw")
        difference = {"before": before, "after": after, "first": detail}
        entry = decisions.get(name)
        if entry is None:
            reason = None
        else:
            if not isinstance(entry, dict) or set(entry) != {*difference, "reason"}:
                raise Problem(f"{name}: invalid map approval")
            reason = entry["reason"]
            if not isinstance(reason, str) or not reason.strip():
                raise Problem(f"{name}: a map change needs a reason")
            if not same({k: entry[k] for k in difference}, difference):
                reason = None
        audit.append({"map": name, "request": old["request"], "reason": reason, **difference})
    if unused := decisions.keys() - {row["map"] for row in audit}:
        raise Problem(f"unused map changes: {sorted(unused)}")
    return {"reference": file_hash(reference_path), "changes": audit}


def compare(reference, candidate, path, changes):
    decisions = load(changes) if changes else {}
    audit = review(reference, candidate, decisions)
    pending = []
    for row in audit["changes"]:
        name = row["map"]
        if row["reason"] is None:
            pending.append(name)
        print(f"{'ok' if row['reason'] else 'FAIL'} {name}: {row['reason'] or 'unreviewed map change'}")
        print(f"     {row['first']}")
    if pending:
        changes_file = path.with_suffix(".unexpected.json")
        changes_file.parent.mkdir(parents=True, exist_ok=True)
        changes_file.write_text(json.dumps(audit, indent=2) + "\n")
        raise Problem(f"{len(pending)} unreviewed maps, see {changes_file}")
    candidate["review"] = audit
    print(f"Matched {len(candidate['maps'])} requests, {len(audit['changes'])} reviewed changes")


def verify(reference, path, changes):
    """Check the stored comparison with the same code and the current approval file."""
    candidate = load(path)
    decisions = load(changes) if changes else {}
    audit = review(reference, candidate, decisions)
    if not same(candidate.get("review"), audit) or any(row["reason"] is None for row in audit["changes"]):
        raise Problem(f"{path}: stale or unapproved map comparison")
    return len(audit["changes"])

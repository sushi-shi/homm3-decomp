"""Every enum of the ERA layer with its members and uses, and which of them
say the same as another one or as an enum of the engine."""
from __future__ import annotations

from collections import Counter, defaultdict

from constants import owner, words


def uses(table):
    """(enum, member) -> uses, and enum -> {declaration it meets: count}"""
    members, places = Counter(), defaultdict(Counter)
    for row in table["names"].values():
        members[row["of"], row["name"]] += 1
        if row["kind"] in ("cmp", "store", "arg", "return", "case", "table", "index"):
            for key in row["to"]:
                places[row["of"]][key] += 1
    return members, places


def bare_words(row):
    """The members without the words that all of them share, with the value."""
    split = [(words(name), value) for name, value, _ in row["members"]]
    shared = 0
    while len(split) > 1 and all(len(w) > shared + 1 for w, _ in split) and len({w[shared] for w, _ in split}) == 1:
        shared += 1
    return {(" ".join(w[shared:]), value) for w, value in split}


def pairs(table, domains):
    """(kind, enum, enum, what they share) for an ERA enum and any other:

    same     every member of the smaller one has its word and value in the other
    alike    two or more members have the same word and value
    meet     members of both go to one declaration"""
    enums = {key: row for key, row in table["enums"].items() if row["members"] and row["file"]}
    era = [key for key in enums if owner(enums[key]["file"]) == "era"]
    named = {key: bare_words(row) for key, row in enums.items()}
    _, places = uses(table)
    fed = defaultdict(set)
    for enum, targets in places.items():
        if enum in enums:
            for key in targets:
                fed[key].add(enum)
    out, done = [], set()
    for a in era:
        for b in enums:
            if a == b or (b, a) in done or enums[a]["line"] == enums[b]["line"] and enums[a]["file"] == enums[b]["file"]:
                continue
            shared = named[a] & named[b]
            least = min(len(named[a]), len(named[b]))
            if len(shared) >= 2 or (shared and least == 1 and max(len(named[a]), len(named[b])) <= 3):
                done.add((a, b))
                out.append(("same" if len(shared) == least else "alike", a, b, sorted(shared, key=lambda item: item[1])))
    for key, group in fed.items():
        if domains.transport(key):
            continue
        for a in group:
            for b in group:
                if a < b and (owner(enums[a]["file"]) == "era" or owner(enums[b]["file"]) == "era") and (a, b) not in done \
                        and (b, a) not in done:
                    done.add((a, b))
                    out.append(("meet", a, b, [(domains.terms[key][0], places[a][key])]))
    return out


def unused(table):
    members, _ = uses(table)
    for key, row in table["enums"].items():
        if row["file"] and owner(row["file"]) == "era" and not row["file"].startswith("build/"):
            lost = [name for name, _, _ in row["members"] if not members[key, name]]
            if lost:
                yield row, lost

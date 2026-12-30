"""Names by value: every enumerator and integral constant that ERA code can
see, and every number written bare in the ERA sources, by what it is."""
from __future__ import annotations

from collections import Counter, defaultdict
import csv
from pathlib import Path
import re

import facts
from domains import ROOT, source_line

ERA = re.compile(r"(?:src|include)/Game/era(?:_\w+)?\.(?:cpp|h|inc)|build/cxx17/era/.*|era/.*")
DEFINE = re.compile(r"(?m)^[ \t]*#[ \t]*define[ \t]+(\w+)[ \t]+\(?(-?(?:0[xX][0-9a-fA-F]+|\d+))[uUlL]*\)?[ \t]*(?://.*|/\*.*)?$")


def owner(file):
    return "era" if ERA.fullmatch(file) else "engine"


def visible(file):
    """What a source file of the engine keeps to itself is no name for ERA."""
    return bool(file) and (owner(file) == "era" or file.startswith("include/") and file.endswith(".h"))


def names(table):
    """[value, name, kind, enum or scope, file, line], ERA's and the engine's."""
    out = []
    for row in table["enums"].values():
        if visible(row["file"]):
            scope = row["name"] or row["scope"]
            out += [[value, name, "enumerator", scope, row["file"], line] for name, value, line in row["members"]]
    for key, row in table["constants"].items():
        if row["value"] is not None and visible(row["file"]) and not key.startswith("#"):
            scope, _, name = row["name"].rpartition("::")
            out.append([row["value"], name, "constant", scope, row["file"], row["line"]])
    for folder in ("include/Game", "include/ResourceManager", "src/Game"):
        for path in sorted((ROOT / folder).iterdir()):
            file = str(path.relative_to(ROOT))
            if path.suffix in (".h", ".cpp") and visible(file):
                text = path.read_bytes().decode("latin-1")
                out += [[facts.value_of(found[2].lstrip("-")) * (-1 if found[2][0] == "-" else 1), found[1], "constant", "",
                         file, text.count("\n", 0, found.start()) + 1] for found in DEFINE.finditer(text)]
    return sorted(out, key=lambda r: (r[0], r[4], r[5], r[1]))


def export(table, path):
    rows = names(table)
    path = Path(path)
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text("value\tname\tkind\tscope\tfile\tline\n" + "".join("\t".join(map(str, row)) + "\n" for row in rows))
    return len(rows)


def group(domains, row):
    """(domain, member names) of a number: the enum it belongs to, else the
    declaration it meets, else how it is used."""
    status, how, enum, members = domains.judge(row)
    if enum:
        return domains.enum_name(enum), members, how
    if row["to"]:
        return domains.terms[row["to"][0]][0], [], ""
    return "(" + row["kind"] + ")", [], ""


def by_value(table, domains):
    """value -> {"names": [...], "bare": {domain: [site, ...]}}"""
    out = defaultdict(lambda: {"names": [], "bare": defaultdict(list)})
    for row in names(table):
        out[row[0]]["names"].append(row)
    for file, _, row in domains.sites():
        domain, _, _ = group(domains, row)
        out[row["value"]]["bare"][domain].append((file, row))
    return out


def mixed(domains):
    """(domain, value, members) -> (uses by name, bare sites), where one
    domain has the value both ways. `typed` and `named` domains only."""
    bare, named = defaultdict(list), Counter()
    for file, _, row in domains.sites():
        status, how, enum, members = domains.judge(row)
        if status == "named" and how != "flow":
            bare[enum, row["value"]].append((file, row, members))
    for key, row in domains.names.items():
        if domains.inside(key.rsplit(":", 1)[0], row["line"]):
            named[row["of"], row["value"]] += 1
    return {key: (named[key], sites) for key, sites in bare.items()}


def show(table, domains, values):
    index = by_value(table, domains)
    for value in values:
        entry = index[value]
        print(f"{value}: {len(entry['names'])} names, {sum(map(len, entry['bare'].values()))} bare uses")
        for _, name, kind, scope, file, line in entry["names"]:
            print(f"  {scope + '::' if scope else ''}{name}  ({kind}, {file}:{line})")
        for domain, sites in sorted(entry["bare"].items(), key=lambda item: -len(item[1])):
            print(f"  bare, {domain}: {len(sites)}")
            for file, row in sites[:12]:
                print(f"    {file}:{row['line']}: {source_line(file, row['line'])[:110]}")


def table_rows(table, domains):
    index = by_value(table, domains)
    for value in sorted(index):
        for _, name, kind, scope, file, line in index[value]["names"]:
            yield value, kind, scope, name, f"{file}:{line}", ""
        for domain, sites in sorted(index[value]["bare"].items()):
            for file, row in sites:
                yield value, "bare", domain, row["text"], f"{file}:{row['line']}", source_line(file, row["line"])


# ------------------------------------------------------ the names in Luau

def words(name):
    """The words of a name in either language, without the prefixes that the
    engine puts before a member: eSpellFireWall -> fire, wall."""
    spaced = re.sub(r"(?<=[a-z0-9])(?=[A-Z])|(?<=[A-Z])(?=[A-Z][a-z])|_", " ", name)
    return [word for word in spaced.lower().split() if word]


def corresponds(cpp, scope, luau, table):
    """The C++ name is the Luau name, perhaps after words that name its enum."""
    a, b = words(cpp), words(luau)
    if a[:1] in (["e"], ["k"], ["const"]):
        a = a[1:]
    return bool(b) and a[-len(b):] == b


def luau(table, path):
    """(rows that correspond, [(table, value, Luau name, C++ names)] that do
    not) for each table of names in Luau. A table is met with the C++ enum
    that carries the most of its names and values."""
    with open(path, encoding="utf-8") as file:
        rows = list(csv.DictReader(file, delimiter="\t"))
    enums = defaultdict(lambda: defaultdict(list))
    for value, name, _, scope, _, _ in names(table):
        enums[scope][value].append(name)
    tables = defaultdict(list)
    for row in rows:
        try:
            tables[row["table"]].append((int(row["value"]), row["name"]))
        except ValueError:
            continue
    good, bad, alone = 0, [], []
    for name, members in sorted(tables.items()):
        def score(scope):
            return sum(any(corresponds(cpp, scope, luau, name) for cpp in enums[scope].get(value, ())) for value, luau in members)
        best = max(enums, key=lambda scope: (score(scope), -len(enums[scope])))
        if not score(best):
            alone.append((name, len(members)))
            continue
        for value, luau in members:
            if any(corresponds(cpp, best, luau, name) for cpp in enums[best].get(value, ())):
                good += 1
            else:
                bad.append((name, best, value, luau, enums[best].get(value, [])))
    return good, bad, alone

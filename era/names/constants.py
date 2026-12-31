"""Names by value: every enumerator and integral constant that ERA code can
see, and every number written bare in the ERA sources, by what it is."""
from __future__ import annotations

from collections import Counter, defaultdict
import csv
import importlib.util
from pathlib import Path
import re
import sys

import facts
from domains import ROOT, source_line

ERA = re.compile(r"(?:src|include)/Game/era(?:_\w+)?\.(?:cpp|h|inc)|build/linux/Era/generated/.*|era/.*")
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


def corresponds(cpp, luau, table):
    """Whether two names follow the rule: the Luau name is some words of the
    enumerator, without what its enumeration shares, or `Catalog`, the domain
    and the name. `digit1` stands for 1 and `endKey` for an `end` that Luau
    reserves."""
    domain = table.rpartition(".")[2].lower()
    a, b = words(cpp), "".join(words(luau))
    if a[:1] == ["catalog"]:
        return "".join(a) == "catalog" + domain + b
    forms = {b, re.sub(r"^digit", "", b)}
    if b.endswith(domain) and b != domain:
        forms.add(b[:-len(domain)])
    return any("".join(a[i:j]) in forms for i in range(len(a)) for j in range(i + 1, len(a) + 1))


# How a table of Luau counts: as the enum, its flags by their bits, or from 1.
COUNTS = (lambda value: value, lambda value: 1 << value if 0 <= value < 32 else None, lambda value: value - 1)


def interface():
    """The domains of era/domains.py by their tables, `C.spell`. They say for
    each name which enumerator is behind it."""
    spec = importlib.util.spec_from_file_location("era_domains", ROOT / "era/domains.py")
    module = importlib.util.module_from_spec(spec)
    sys.modules[spec.name] = module
    spec.loader.exec_module(module)
    return {"C." + domain.table: domain for domain in module.domains.values()}


def luau(table, path):
    """What the names of the two languages say of each other:

    good     how many names of the interface correspond to an enumerator
    bad      [(table, name, value, enumerator, its value)] that do not
    missing  [(table, name, value, enumerator)] that C++ does not have
    ends     how many are the first, the last or the count of a list
    local    (how many names of tables of one rule correspond to an enum,
             [(table, name, value, enum, C++ names)] that do not)
    alone    tables of one rule that describe what C++ has no enum for

    The value of an enumerator is what Clang says, not what era/domains.py
    has read. A table of one rule is met with the enum that shares most of its
    names and values, at least three of them and half of its own, so a table
    can meet an enum by chance."""
    with open(path, encoding="utf-8") as file:
        rows = list(csv.DictReader(file, delimiter="\t"))
    enums, numbers = {}, defaultdict(set)
    for key, row in table["enums"].items():
        if visible(row["file"]):
            held = enums[key] = defaultdict(list)
            for name, value, _ in row["members"]:
                held[value].append(name)
                numbers[name].add(value & 0xffffffff)
    for row in table["constants"].values():
        if row["value"] is not None and visible(row["file"]):
            numbers[row["name"].rpartition("::")[2]].add(row["value"] & 0xffffffff)
    tables = defaultdict(dict)
    for row in rows:
        try:
            tables[row["table"]][row["name"]] = int(row["value"])
        except ValueError:
            continue
    good, bad, missing, ends, near, far, alone = 0, [], [], 0, 0, [], []
    known = interface()
    for name, members in sorted(tables.items()):
        if name in known:
            domain = known[name]
            for word, value in sorted(members.items(), key=lambda item: item[1]):
                if word in domain.ends:
                    ends += 1
                    continue
                # C++ keeps the engine's word where the game shows another name.
                own = domain.shown.get(word, word)
                called = domain.cpp.get(word) or f"Catalog{domain.name}{own[0].upper()}{own[1:]}"
                if called not in numbers:
                    missing.append((name, word, value, called))
                elif any(count(value) is not None and count(value) & 0xffffffff in numbers[called] for count in COUNTS) and corresponds(called, own, name):
                    good += 1
                else:
                    bad.append((name, word, value, called, " or ".join(map(str, sorted(numbers[called])))))
            continue
        best, most = None, 0
        for scope, held in enums.items():
            for count in COUNTS:
                score = sum(any(corresponds(cpp, word, name) for cpp in held.get(count(value), ()))
                            for word, value in members.items())
                if score > most:
                    best, most = (scope, held, count), score
        if most < 3 or 2 * most < len(members):
            alone.append((name, len(members)))
            continue
        scope, held, count = best
        for word, value in sorted(members.items(), key=lambda item: item[1]):
            found = held.get(count(value), [])
            if any(corresponds(cpp, word, name) for cpp in found):
                near += 1
            else:
                row = table["enums"][scope]
                far.append((name, word, value, row["name"] or row["scope"], found))
    return good, bad, missing, ends, (near, far), alone

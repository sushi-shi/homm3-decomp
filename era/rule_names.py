"""Find the numbers of the rules that name something and have no name.

A number that counts or measures stays a number. One that stands for a spell or
the side of a battle takes its name, see era/AUTHORING.md. What a number is
follows from where it comes from and where it goes. Where a name would make the
line no easier to read the number stays as well, see `Rules.plain`.

    python3 era/rule_names.py constants [NUMBER ...]   names and bare uses of each value
    python3 era/rule_names.py tables [DOMAIN ...]      the tables of names, repeated and unused ones
    python3 era/rule_names.py literals [AREA ...]      the numbers that stand where a name is due
    python3 era/rule_names.py fix FILE ...             write the names that are beyond doubt
    python3 era/rule_names.py same REF [AREA ...]      the rules do the same as at a commit
    python3 era/rule_names.py lists DIRECTORY          what is left to do, one file per area
    python3 era/rule_names.py names FILE               every name of the Luau side

`--table FILE` writes all rows of a pass, `--add DIRECTORY` reads a mod as well.
"""
import argparse
from collections import Counter, defaultdict
from dataclasses import dataclass
import csv
import io
import json
from pathlib import Path
import re
import signal
import subprocess
import sys
import tarfile
import tempfile

import domains
import flow
import luau
from domains import By, Domain
import schema
import world

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
# The one way to keep a number where the check wants a name.
MARK = "-- bare number: "
# What a number that wants a name can be. The check refuses the first two.
DUE = ("due", "unnamed", "likely", "several", "depends")
# A loop or a roll up to here is short: the sides, the colors, a skill's ranks.
SHORT = 16


@dataclass
class Finding:
    site: flow.Site
    state: str          # one of DUE,
                        #   due       the place wants a name of this domain
                        #   unnamed   and the domain has none for the number
                        #   likely    amounts go to the same place
                        #   several   names of several domains do
                        #   depends   the domain follows from another number
                        # or "plain", "kept", "amount", "definition" or "open"
    domain: str
    names: list         # to write in its place, the best one first
    line: int
    column: int
    text: str


class Rules:
    """All rules, read and followed."""

    def __init__(self, sources, bindings=None):
        sys.setrecursionlimit(max(sys.getrecursionlimit(), 20000))
        self.reader = flow.Reader(sources, bindings).read()
        self.lines = {name: file.source.split("\n") for name, file in self.reader.modules.items()}
        self.marks = {name: self._marks(file) for name, file in self.reader.modules.items()}
        self.used = set()
        # The numbers that a table beside `type Path = number` defines. Where
        # such a name goes says nothing about its own number.
        self.defined = {}
        for name, file in self.reader.modules.items():
            for kind in file.domains.values():
                table = flow.shape(file.scope.get(kind.table, flow.Value()))
                for one in map(flow.shape, table.fields.values() if isinstance(table, flow.Table) else ()):
                    if isinstance(one, flow.Number) and one.site is not None and one.site.module == name:
                        self.defined[name, one.site.at] = kind

    @staticmethod
    def _marks(file):
        """The lines with an exception. One on a line of its own is for the next."""
        out = {}
        for text, at in file.parser.comments:
            if text.startswith(MARK.rstrip()):
                line = file.line(at)
                alone = not file.source[file.source.rfind("\n", 0, at) + 1:at].strip()
                out[line + alone] = text[len(MARK):].strip(), line
        return out

    def findings(self):
        return [self.judge(site) for _, site in sorted(self.reader.sites.items())]

    def judge(self, site):
        file = self.reader.modules[site.module]
        line = file.line(site.at)
        found = Finding(site, "open", "", [], line, site.at - file.source.rfind("\n", 0, site.at),
                        self.lines[site.module][line - 1].strip())
        if (site.module, site.at) in self.defined:
            found.state, found.domain = "definition", label(self.defined[site.module, site.at])
            return found
        kinds = site.found()
        # An amount whose few names do not meet this number leaves the word to others.
        named = [k for k in kinds if isinstance(k, By) or not k.measure or k.called(site.value)]
        kinds = named or kinds[:1]
        # What a mod declares is meant more closely than what the interface says.
        close = [k for k in kinds if isinstance(k, Domain) and k.origin in self.reader.modules]
        kinds = close if len(close) == 1 else kinds
        found.domain = " or ".join(sorted(label(kind) for kind in kinds))
        value = site.value if isinstance(site.value, int) else None
        if not kinds:
            found.state = "definition" if site.how == "constant" else "open"
        elif all(kind in flow.AMOUNTS for kind in kinds):
            found.state = "definition" if site.how == "constant" else "amount"
        elif len(kinds) > 1 and all(isinstance(kind, Domain) for kind in kinds) and value is not None and len(
                {kind.called(value)[0] if kind.called(value) else kind for kind in kinds}) == 1:
            # The same word in all of them, such as the resources among the pictures.
            found.state = "due"
            found.names = self.names(site, min(kinds, key=lambda kind: len(kind.names)), value)
        elif len(kinds) > 1:
            found.state = "several"
            found.names = [name for kind in kinds if isinstance(kind, Domain) for name in self.names(site, kind, value)[:1]]
        elif isinstance(kinds[0], By):
            found.state = "depends"
        else:
            kind = kinds[0]
            found.names = self.names(site, kind, value)
            if kind.measure and not found.names:
                found.state = "amount"
            elif kind.open and (site.how in ("constant", "field", "named") or site.place == "named"):
                found.state = "definition"
            elif kind.open and not found.names:
                found.state = "unnamed"
                found.names = self.near(site, value)
            elif site.doubt:
                found.state = "likely"
            else:
                found.state = "due" if found.names else "unnamed"
        if found.state in ("due", "unnamed") and self.plain(site, kinds, value):
            found.state = "plain"
        elif found.state in DUE and line in self.marks[site.module]:
            found.state = "kept"
            self.used.add((site.module, line))
        return found

    def plain(self, site, kinds, value):
        """What stands in the place of a name and reads as well without it."""
        how, place = site.how, site.place
        # `x < 0`, whatever x counts.
        if how == "limit" and value == 0:
            return "sign"
        # `for side = 0, 1`, or a roll among the same few.
        if (how in ("loop first", "loop last") or place == "roll") and 0 <= value <= SHORT:
            return "loop"
        # A yes or no that is kept as a number.
        if value in (0, 1) and all(kind is domains.FLAG for kind in kinds):
            return "flag"
        # The first row of a list, the first column, one answer or the other.
        if value in (0, 1) and all(kind.open or kind is domains.ROW for kind in kinds) or (
                value == 2 and kinds == [domains.ANSWER]):
            return "first"
        # `{0, 1, 2, 3}` counts what it lists.
        if place == "count":
            return "count"
        # `[0] = "None", "Basic"` counts the rest of the list as well.
        if place == "head" and value == 0:
            return "head"
        nothing = all(not kind.called(value) or any(call in flow.NOTHING for call in kind.called(value)) for kind in kinds)
        # Zero where the names say none, no or not yet as well.
        if value == 0 and nothing:
            return "none"
        # `x < 1` is the same test for a whole number.
        if value == 1 and how == "limit" and all(
                not kind.called(0) or any(call in flow.NOTHING for call in kind.called(0)) for kind in kinds):
            return "none"
        # What a function answers without an answer, `or -1`, the start of a
        # variable that gets its value later, a list that is filled later.
        if value in (0, -1) and (place in ("answer", "filler") or how == "named" and site.name in
                                 self.reader.modules[site.module].changed):
            return "nothing yet"
        return ""

    def names(self, site, kind, value):
        """How the rule writes the names of a number, the best one first."""
        calls = kind.called(value)
        if site.how in ("limit", "loop first", "loop last"):
            # The end of a range, unless it has a meaning such as "none".
            nothing = [c for c in calls if c in flow.NOTHING]
            ends = [c for c in calls if c in kind.ends]
            if ends and not nothing and len(set(kind.names.values())) > 9:
                calls = ends + [c for c in calls if c not in ends]
        head = self.table(site, kind)
        return [f"{head}.{call}" for call in calls]

    def near(self, site, value):
        """The names that the tables of a file or of its imports have for a
        number. One of them can be meant where the domain has no names."""
        out = []
        for name, table in site.scope.visible(site.at) if site.scope else ():
            table = flow.shape(table)
            if not isinstance(table, flow.Table) or table.names is not None or table.module == "catalog":
                continue
            for head, one in [(name, table), *((f"{name}.{part}", flow.shape(v)) for part, v in table.fields.items())]:
                if names_of(one) and one.names is None:
                    out.extend(f"{head}.{call}" for call, v in one.fields.items() if flow.shape(v).value == value)
        # Those of the file itself first.
        return sorted(out, key=lambda name: name.count("."))[:5]

    def table(self, site, kind):
        """What the names of a domain are called at a place of a file."""
        whole = None
        for name, value in site.scope.visible(site.at) if site.scope else ():
            value = flow.shape(value)
            if not isinstance(value, flow.Table):
                continue
            if value.names is kind:
                return name
            if kind.origin in self.reader.modules:
                exports = self.reader.modules[kind.origin].exports
                if value is exports and kind.table in value.fields:
                    whole = whole or f"{name}.{kind.table}"
                if value is flow.shape(self.reader.modules[kind.origin].scope.get(kind.table)):
                    return name
            elif value.module == "catalog":
                whole = whole or f"{name}.{kind.table}"
        if whole:
            return whole
        return f"C.{kind.table}" if domains.domains.get(kind.name) is kind else f"{kind.origin}.{kind.table}"


def label(kind):
    if isinstance(kind, By):
        return f"by {kind.selector}"
    return f"{kind.origin}.{kind.name}" if "/" in kind.origin and " " not in kind.origin else kind.name


# ------------------------------------------------------------------ sources

def load(root=ROOT, additions=()):
    """The rules of the pack, of the examples and of the given mods."""
    import pack
    sources, bindings, paths = {}, {}, {}
    rules = root / "era/rules"
    for folder in (rules, *sorted(p for p in (root / "era/examples").iterdir() if p.is_dir()), *additions):
        head = "" if folder == rules else folder.name + "/"
        for path in sorted(folder.glob("*/*.luau")):
            name = f"{path.parent.name}/{path.stem}"
            if path.parent.name == "api" and (head or path.stem not in pack.LIBRARIES):
                continue
            sources[head + name], paths[head + name] = path.read_text(encoding="utf-8"), path
        for path in sorted(folder.glob("*/*.json")):
            for feature in json.loads(path.read_text(encoding="utf-8")).values():
                for hook in feature.get("events", {}).values() if isinstance(feature, dict) else ():
                    for one in hook if isinstance(hook, list) else [hook]:
                        one = {"rule": one} if isinstance(one, str) else one
                        module, _, member = one["rule"].partition(".")
                        module = module if "/" in module else f"{path.parent.name}/{module}"
                        if head + module not in sources and "/" not in one["rule"].partition(".")[0]:
                            same = [n for n in sources if n.startswith(head) and n.endswith("/" + module.split("/")[1])]
                            module = same[0][len(head):] if len(same) == 1 else module
                        bindings.setdefault((head + module, member), []).append(one.get("when", {}))
    return sources, bindings, paths


def subscriptions(modules):
    """The handlers of a pack with the conditions of their hooks."""
    return [[event["rule"], event.get("when", {})] for feature in modules.values() for event in feature.get("events", [])]


def check(folder):
    """For the packer: the numbers of a staged pack that need a name."""
    import pack
    sources, bindings = {}, {}
    for path in sorted(folder.glob("*/*/*.luau")):
        scope, area, _ = path.relative_to(folder).parts
        if area != "api":
            sources[f"{scope}/{area}/{path.stem}"] = path.read_text(encoding="utf-8")
        elif path.stem in pack.LIBRARIES:
            sources[f"api/{path.stem}"] = path.read_text(encoding="utf-8")
    for rule, when in json.loads((folder / "subscriptions.json").read_text(encoding="utf-8")):
        path, _, member = rule.partition(".")
        bindings.setdefault((path, member), []).append(when)
    rules = Rules(sources, bindings)
    out = []
    for one in rules.findings():
        if one.state in ("due", "unnamed"):
            what = f"write {one.names[0]}" if one.names and one.state == "due" else "give it a name"
            out.append(f"{one.site.module}:{one.line}: {one.site.value} is a {one.domain}, {what}")
    for module, marks in rules.marks.items():
        for line, (reason, at) in marks.items():
            if (module, line) not in rules.used:
                out.append(f"{module}:{at}: there is no number here that needs an exception")
            elif not reason:
                out.append(f"{module}:{at}: say why the number stays bare")
    return out


# ------------------------------------------------------------------- passes

def foreign(root=ROOT):
    """The names of the C++ side, from the passes over the ERA C++."""
    for path in (root / "build/names/cpp-constants.tsv", root.parent / "h3-era-names-cpp/build/names/cpp-constants.tsv"):
        if path.is_file():
            with path.open(encoding="utf-8", newline="") as rows:
                return list(csv.DictReader(rows, delimiter="\t"))
    return []


def tables(rules):
    """Every table of named numbers: owner, name, members, and its domain."""
    out = [("C", d.table, dict(d.names), d) for d in domains.domains.values() if d.names]
    for module, file in rules.reader.modules.items():
        for name, value in file.scope.items():
            value = flow.shape(value)
            if not isinstance(value, flow.Table) or value.names is not None or value.module or not value.fields:
                continue
            # A local name for the table of another module is no table.
            if any(one.site is not None and one.site.module != module for one in map(flow.shape, value.fields.values())
                   if isinstance(one, flow.Number)):
                continue
            members = {}
            for call, one in value.fields.items():
                one = flow.shape(one)
                if not isinstance(one, flow.Number) or not one.constant or not isinstance(one.value, int) or call[0] == "#":
                    break
                members[call] = one.value
            else:
                kind = next((k for k in file.domains.values() if k.table == name), None)
                if len(members) > 1 and (kind or len(set(members.values())) == len(members)):
                    out.append((module, name, members, kind))
        # `local wild, beaten = 1, 2`
        for one in file.body:
            if one.kind == "local" and len(one.names) > 1 and all(v.kind in ("number", "unary") for v in one.values):
                members = {}
                for binding in one.names:
                    value = flow.shape(file.scope.get(binding.name, flow.Value()))
                    if isinstance(value, flow.Number) and value.constant and isinstance(value.value, int):
                        members[binding.name] = value.value
                if len(members) == len(one.names) and len(set(members.values())) == len(members):
                    out.append((module, f"line {file.line(one.at)}", members, None))
    return out


def uses(rules):
    """How often a rule writes each name of a table."""
    count = Counter()
    for (module, _), (kind, name) in rules.reader.uses.items():
        count[kind.name if kind.name in domains.domains else label(kind), name] += 1
    return count


def show(rows, head, table, limit=60):
    if table:
        with open(table, "w", encoding="utf-8", newline="") as out:
            writer = csv.writer(out, delimiter="\t", lineterminator="\n")
            writer.writerow(head)
            writer.writerows(rows)
        print(f"{len(rows)} rows in {table}")
        return
    for row in rows[:limit]:
        print("  ".join(str(cell) for cell in row))
    if len(rows) > limit:
        print(f"... {len(rows) - limit} more, see --table or --all")


def constants(rules, options):
    """Names and bare numbers by value."""
    named, count = defaultdict(list), uses(rules)
    for owner, table, members, kind in tables(rules):
        for call, value in members.items():
            named[value].append((label(kind) if kind else f"{owner}.{table}", call, owner))
    for one in world.settings:
        for word, value in (("low", one.low), ("high", one.high), ("start", one.start)):
            named[value].append((f"world.py {one.name}", word, "world.py"))
    for name, value in vars(schema).items():
        if isinstance(value, schema.Choice):
            for i, word in enumerate(value.names.split()):
                named[i].append((f"schema.py {name}", word, "schema.py"))
    cpp = defaultdict(list)
    for row in foreign():
        cpp[int(row["value"])].append((row["scope"], row["name"], row["file"]))
    bare = defaultdict(lambda: defaultdict(list))
    for one in rules.findings():
        if isinstance(one.site.value, int) and one.state != "definition":
            bare[one.site.value][one.domain or "open"].append(one)
    rows = []
    for value in sorted({*named, *bare}):
        homes = defaultdict(list)
        for home, call, _ in named[value]:
            homes[home].append(call)
        for home in sorted({*homes, *bare[value]}):
            sites = bare[value].get(home, [])
            rows.append((value, home, "/".join(homes.get(home, [])), sum(count[home, call] for call in homes.get(home, [])),
                         len(sites), " ".join(f"{s.site.module}:{s.line}" for s in sites[:6]),
                         "/".join(sorted({n for _, n, _ in cpp[value]}))[:200] if options.cpp else ""))
    head = ("value", "domain", "names", "named", "bare", "where", "C++")
    if options.what:
        wanted = {int(v, 0) for v in options.what}
        show([r for r in rows if r[0] in wanted], head, options.table, 10000)
        return
    mixed = [r for r in rows if r[2] and r[4]]
    print(f"{len({r[0] for r in rows})} values, {sum(len(v) for v in named.values())} names in Luau, "
          f"{sum(len(v) for v in cpp.values())} in C++, {sum(r[4] for r in rows)} bare numbers")
    print(f"mixed, named and also bare in one domain: {len(mixed)} values with {sum(r[4] for r in mixed)} bare uses")
    if options.table:
        show(rows, head, options.table)
    else:
        show([r[:6] for r in sorted(mixed, key=lambda r: -r[4])], head, None, 10000 if options.all else 40)


def census(rules, options):
    """The tables of names, those that repeat another, and what nobody uses."""
    count, found = uses(rules), tables(rules)
    rows, repeats = [], []
    for owner, table, members, kind in found:
        home = (kind.name if owner == "C" else label(kind)) if kind else ""
        unused = [call for call in members if kind and not count[home, call]]
        rows.append((owner, table, home, len(members), sum(count[home, call] for call in members) if kind else "",
                     len(unused) if kind else "", " ".join(f"{c}={v}" for c, v in members.items())))
    meant = defaultdict(Counter)
    for one in rules.findings():
        if one.site.how in ("constant", "field") and one.domain in domains.domains and one.site.name:
            meant[one.site.module][one.site.name] = one.domain
    for owner, table, members, kind in found:
        if owner == "C":
            continue
        homes = {meant[owner][call] for call in members if meant[owner][call]}
        homes = {home for home in homes if not domains.domains[home].open and not kind}
        for home in homes:
            repeats.append(("same domain", f"{owner}.{table}", f"C.{domains.domains[home].table}",
                            " ".join(f"{c}={v}" for c, v in members.items())))
        for other, name, others, one in found:
            if (owner, table) >= (other, name) and other != "C" or (owner, table) == (other, name):
                continue
            same = {call for call in members if others.get(call) == members[call]}
            if len(same) > 1 and len(same) == min(len(members), len(others)):
                repeats.append(("same names", f"{owner}.{table}", f"{other}.{name}", " ".join(sorted(same))))
    # The two languages. A name of the engine follows from its enumerator, so only
    # the others can disagree.
    lists = defaultdict(dict)
    for row in foreign():
        if row["kind"] == "enumerator" and row["scope"] and "::Catalog" not in row["scope"]:
            lists[row["scope"], row["file"]][row["name"]] = int(row["value"])
    plain = lambda word: re.sub(r"[^a-z0-9]", "", word.lower())
    for owner, table, members, kind in found:
        if kind is not None and kind.cpp:
            continue
        for (scope, path), others in lists.items():
            pairs = [(c, o) for c, v in members.items() for o, n in others.items()
                     if n == v and len(c) > 2 and plain(o).endswith(plain(c))]
            if len({c for c, _ in pairs}) > max(1, len(members) * 0.6):
                repeats.append(("in C++ too", f"{owner}.{table}", f"{scope} in {path}", " ".join(f"{c}/{o}" for c, o in pairs[:8])))
    renamed = (HERE / "renames.tsv").read_text(encoding="utf-8").splitlines()[1:]
    if options.what:
        for row in rows:
            if row[2].split(".")[-1] in options.what or row[1] in options.what:
                print("  ".join(map(str, row[:6])))
                for part in row[6].split():
                    call = part.split("=")[0]
                    print(f"    {part}  {count[row[2], call]} uses")
        return
    print(f"{len(found)} tables with {sum(len(t[2]) for t in found)} names: {sum(t[0] == 'C' for t in found)} of the game, "
          f"{sum(t[0] != 'C' and t[3] is not None for t in found)} of a mod, "
          f"{sum(t[3] is None for t in found)} without a type")
    print(f"{sum(r[5] for r in rows if r[5] != '')} names that no rule uses, {len(renamed)} that took the name of the engine")
    print(f"{len(repeats)} tables that repeat another:")
    if options.table:
        show(rows, ("owner", "table", "domain", "members", "uses", "unused", "names"), options.table)
    show(sorted(set(repeats)), (), None, 10000 if options.all else 60)


def literals(rules, options):
    """The numbers that stand where a name is due."""
    found = rules.findings()
    if options.what:
        found = [f for f in found if any(f.site.module.startswith(w) for w in options.what)]
    states = Counter(f.state for f in found)
    print(f"{len(found)} numbers: " + ", ".join(f"{states[s]} {s}" for s in
          (*DUE, "open", "plain", "kept", "definition", "amount") if states[s]))
    kinds = Counter((f.state, f.domain) for f in found if f.state in DUE)
    for (state, domain), n in kinds.most_common(10000 if options.all else 40):
        print(f"{n:6} {state:8} {domain}")
    rows = [row(f) for f in found if f.state in DUE or f.state == "open"]
    if options.table:
        show(rows, HEAD, options.table)


HEAD = ("file", "line", "column", "number", "use", "state", "domain", "name", "source")


def row(one):
    return (one.site.module, one.line, one.column, one.site.value, one.site.how or "value", one.state, one.domain or "?",
            " | ".join(one.names), one.text)


def lists(rules, options):
    """One list per area for those who fix them."""
    target = Path(options.what[0])
    target.mkdir(parents=True, exist_ok=True)
    areas = defaultdict(list)
    for one in rules.findings():
        if one.state in DUE or one.state == "open" and one.site.how != "field":
            areas[one.site.module.split("/")[-2]].append(row(one))
    for area, rows in sorted(areas.items()):
        states = Counter(r[5] for r in rows)
        with open(target / f"{area}.tsv", "w", encoding="utf-8", newline="") as out:
            writer = csv.writer(out, delimiter="\t", lineterminator="\n", quoting=csv.QUOTE_NONE, quotechar=None, escapechar="\\")
            writer.writerow(HEAD)
            writer.writerows(rows)
        print(f"{area}: {len(rows)} rows, " + ", ".join(f"{n} {s}" for s, n in states.most_common()))


def names(rules, target):
    """Every named number of the Luau side, for the passes over the C++."""
    rows = []
    for owner, table, members, kind in tables(rules):
        path = "era/domains.py" if owner == "C" else f"era/rules/{owner}.luau"
        for call, value in members.items():
            rows.append((value, call, f"C.{table}" if owner == "C" else f"{owner}.{table}", path, 0))
    show(sorted(rows, key=lambda r: (r[0], r[2], r[1])), ("value", "name", "table", "file", "line"), target)


def fix(rules, options, paths):
    """Write the names that are beyond doubt. What a zero means, only a reader
    can tell: the attacker, a Pikeman or nothing at all."""
    edits = defaultdict(list)
    for one in rules.findings():
        if one.state == "due" and one.site.value != 0 and "/" not in one.names[0]:
            edits[one.site.module].append(one)
    total = 0
    for module, found in sorted(edits.items()):
        path = paths[module]
        if options.what and not any(path.is_relative_to(Path(w).resolve()) for w in options.what):
            continue
        text = path.read_text(encoding="utf-8")
        for one in sorted(found, key=lambda f: -f.site.at):
            text = text[:one.site.at] + one.names[0] + text[one.site.end:]
        if re.search(r"\bC\.", text) and 'require("../api/catalog")' not in text and 'require("./catalog")' not in text:
            text = re.sub(r'(local E = require\("\.\./api/events"\)\n|--!strict\n(?:--[^\n]*\n)*)',
                          lambda m: m[0] + 'local C = require("../api/catalog")\n', text, count=1)
        path.write_text(text, encoding="utf-8")
        total += len(found)
        print(f"{len(found):5} {path.relative_to(ROOT) if path.is_relative_to(ROOT) else path}")
    print(f"{total} numbers have a name now")


# -------------------------------------------------------------- the same rules

def former(ref):
    """The rules and the names of the catalog at a commit."""
    folder = tempfile.TemporaryDirectory()
    parts = ["era", "include", "src/Game"]
    archive = subprocess.run(["git", "-C", str(ROOT), "archive", ref, *parts], check=True, stdout=subprocess.PIPE).stdout
    with tarfile.open(fileobj=io.BytesIO(archive)) as files:
        files.extractall(folder.name, filter="data")
    root = Path(folder.name)
    if (root / "era/domains.py").exists():
        out = subprocess.run([sys.executable, "-c", "import json, domains; print(json.dumps("
                              "{d.name: d.names for d in domains.domains.values()}))"],
                             cwd=root / "era", check=True, stdout=subprocess.PIPE).stdout
        catalog = json.loads(out)
    else:
        catalog = {kind: {call: i for i, call in enumerate(calls)}
                   for kind, calls in json.loads((root / "era/rules/catalog.json").read_bytes()).items()}
    return folder, root, catalog


def spelled(rules):
    """Every module as tokens with numbers in place of their names, and the
    names that it defines, which come apart."""
    out = {}
    for module, file in rules.reader.modules.items():
        tokens, skip, given = file.parser.tokens, set(), {}
        for first, last in file.parser.types:
            skip.update(range(first, last))
        defined = set()
        walk(file.body, rules.reader, tokens, skip, given, defined)
        stream = []
        for i, (kind, text, _) in enumerate(tokens):
            if i in given:
                stream.append(repr(given[i]))
            elif i not in skip:
                stream.append(repr(luau.number(text)) if kind == "number" else text)
        # A sign and its number are one token, whichever way they were written.
        joined = []
        for i, text in enumerate(stream):
            before = joined[-2] if len(joined) > 1 else ""
            if joined and joined[-1] == "-" and re.fullmatch(r"\d+(\.\d+)?", text) and (
                    before in luau.KEYWORDS - {"end", "nil", "true", "false"} or not re.match(r"[\w\])}\"'`]", before[-1:] or "(")):
                joined[-1] = "-" + text
            else:
                joined.append(text)
        out[module] = joined, defined
    return out


def walk(node, reader, tokens, skip, given, defined):
    """Put numbers in place of names, and take out what only defines names."""
    if isinstance(node, list):
        for one in node:
            walk(one, reader, tokens, skip, given, defined)
        return
    if not isinstance(node, luau.Node):
        return
    if node.kind == "alias":
        skip.update(range(*node.span))
        return
    if node.kind == "local" and node.values and all(naming(v, reader) for v in node.values) and len(node.names) == len(node.values):
        values = [flow.shape(reader.shapes.get(v)) for v in node.values]
        if all(settled(v, reader, b.name, node) for v, b in zip(values, node.names)):
            for binding, value in zip(node.names, values):
                defined.update(meaning(binding.name, value))
            skip.update(range(*node.span))
            return
    if node.kind in ("name", "field"):
        value = reader.constants.get(node)
        if value is not None:
            first, last = node.span
            skip.update(range(first, last))
            given[first] = value
            return
    if node.kind == "table":
        for one in node.fields:
            # An export of names.
            if one.kind == "named" and one.value.kind in ("name", "field") and names_of(flow.shape(reader.shapes.get(one.value))):
                defined.update(meaning(one.name, flow.shape(reader.shapes.get(one.value))))
                first, last = one.span
                skip.update(range(first, last))
                if tokens[last][1] in (",", ";"):
                    skip.add(last)
    for name, part in node.__dict__.items():
        if name != "type" and isinstance(part, (list, luau.Node)):
            walk(part, reader, tokens, skip, given, defined)


def naming(node, reader):
    """Whether an expression only makes names: a number, a table of names or
    an import."""
    while node.kind == "cast":
        node = node.of
    if node.kind == "call" and node.of.kind == "name" and node.of.name == "require":
        return True
    if node.kind == "call" and node.of.kind == "field" and node.of.name == "freeze" and len(node.args) == 1:
        node = node.args[0]
        return node.kind == "table" and bool(node.fields) and all(
            f.kind == "named" and naming(f.value, reader) for f in node.fields)
    if node.kind == "unary":
        return node.sign == "-" and node.of.kind == "number"
    return node.kind == "number" or node.kind in ("name", "field")


def names_of(value):
    return isinstance(value, flow.Table) and (value.names is not None or bool(value.fields) and all(
        isinstance(flow.shape(v), flow.Number) and flow.shape(v).constant for v in value.fields.values()))


def settled(value, reader, name, node):
    if isinstance(value, flow.Number):
        return value.value is not None and name not in reader.owner[node].changed and (value.constant or value.site is not None)
    return names_of(value) or isinstance(value, flow.Table) and value.module is not None


def meaning(name, value):
    if isinstance(value, flow.Number):
        return [(name, value.value)]
    if value.names is not None or value.module is not None:
        return []
    return [(f"{name}.{call}", flow.shape(v).value) for call, v in value.fields.items()]


def same(options, additions):
    """Compare the rules with those of a commit, token by token."""
    folder, root, catalog = former(options.what[0])
    with folder:
        before = spelled(read(root, (), catalog))
    after = spelled(read(ROOT, additions, None))
    if options.what[1:]:
        before, after = ({name: file for name, file in files.items() if name.startswith(tuple(options.what[1:]))}
                         for files in (before, after))
    differences = 0
    for module in sorted({*before, *after}):
        if module not in before or module not in after:
            print(f"{module}: only {'after' if module in after else 'before'}")
            differences += 1
            continue
        (old, names), (new, more) = before[module], after[module]
        known = {name for name, _ in more}
        for name, value in sorted(names - more):
            if name in known:
                print(f"{module}: {name} is no longer {value}")
                differences += 1
        if old == new:
            continue
        import difflib
        for sign, a, b, c, d in difflib.SequenceMatcher(None, old, new, autojunk=False).get_opcodes():
            if sign != "equal":
                differences += max(b - a, d - c)
                print(f"{module}: {' '.join(old[max(0, a - 6):a])} [{' '.join(old[a:b])}] -> [{' '.join(new[c:d])}] {' '.join(new[d:d + 4])}")
    print(f"{len(after)} files, {sum(len(t) for t, _ in after.values())} tokens, {differences} differences")
    return differences


def read(root, additions, catalog):
    """The rules of a tree with its own catalog."""
    kept = {d.name: d.names for d in domains.domains.values()}
    try:
        if catalog is not None:
            for name, calls in catalog.items():
                if name in domains.domains:
                    domains.domains[name].names = calls
        sources, bindings, _ = load(root, additions)
        rules = Rules(sources, bindings)
    finally:
        for name, calls in kept.items():
            domains.domains[name].names = calls
    return rules


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("command", choices=("constants", "tables", "literals", "lists", "fix", "same", "names", "check"))
    parser.add_argument("what", nargs="*")
    parser.add_argument("--table", help="write every row to this file")
    parser.add_argument("--all", action="store_true", help="print every row")
    parser.add_argument("--cpp", action="store_true", help="show the C++ names of each value as well")
    parser.add_argument("--add", action="append", type=Path, default=[], metavar="DIRECTORY")
    options = parser.parse_args()
    signal.signal(signal.SIGPIPE, signal.SIG_DFL) if hasattr(signal, "SIGPIPE") else None
    additions = [path.resolve() for path in options.add]
    if options.command == "check":
        found = check(Path(options.what[0]))
        print("\n".join(found))
        sys.exit(bool(found))
    if options.command == "same":
        sys.exit(same(options, additions) != 0)
    sources, bindings, paths = load(ROOT, additions)
    rules = Rules(sources, bindings)
    if options.command == "fix":
        fix(rules, options, paths)
    elif options.command == "names":
        names(rules, options.what[0])
    else:
        {"constants": constants, "tables": census, "literals": literals, "lists": lists}[options.command](rules, options)


if __name__ == "__main__":
    main()

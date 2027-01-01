"""Which kind of thing each number of the ERA sources is.

A declaration holds values of an enum when its type is that enum, when members
of the enum are compared with it, stored in it or passed to it anywhere in the
sources, or when its value comes from or goes to such a declaration."""
from __future__ import annotations

from collections import Counter, defaultdict, deque
from pathlib import Path
import re
import subprocess

import facts

ROOT = facts.ROOT
BASE = "origin/engine-complete-4.0"
NAMING = frozenset({"cmp", "limit", "store", "arg", "return", "case", "begin", "table", "index"})
CARRYING = frozenset({"cmp", "store", "arg", "return", "case"})
#: What meets members of more enums than this carries any number (a list of
#: arguments, the answer of a call) and says nothing about its kind.
TRANSPORT = 3
REACH = 3


def era_file(path: str) -> bool:
    return bool(re.fullmatch(r"(?:src|include)/Game/era(?:_\w+)?\.(?:cpp|h)", path))


def scope(base=BASE):
    """file -> set of lines, or None for the whole file: the ERA layer and
    what the branch added to the engine."""
    out, path = {}, None
    text = subprocess.run(["git", "-C", str(ROOT), "diff", "-U0", "--no-ext-diff", base, "--", "src", "include"],
                          capture_output=True, check=True).stdout.decode("latin-1")
    for line in text.splitlines():
        if line.startswith("+++ "):
            path = line[6:] if line.startswith("+++ b/") else None
            if path and not path.endswith((".cpp", ".h", ".inc", ".c")):
                path = None
            if path:
                out[path] = None if era_file(path) else set()
        elif path and out[path] is not None and line.startswith("@@"):
            found = re.match(r"@@ -\S+ \+(\d+)(?:,(\d+))? @@", line)
            first, count = int(found[1]), int(found[2] or 1)
            out[path].update(range(first, first + count))
    # Files that are not committed yet.
    for folder in ("src/Game", "include/Game"):
        for file in (ROOT / folder).glob("era*"):
            if era_file(str(file.relative_to(ROOT))):
                out.setdefault(str(file.relative_to(ROOT)), None)
    return out


class Domains:
    def __init__(self, table, base=BASE):
        self.__dict__.update(table)
        self.scope = scope(base)
        self.of, self.carries = {}, {}
        self.met = defaultdict(Counter)
        for row in self.names.values():
            if row["kind"] in NAMING and row["of"] in self.enums:
                for key in row["to"]:
                    self.met[key][row["of"]] += 1
            # A constant of an enum's type stands for that enum.
            elif row["kind"] in NAMING and self.constants.get(row["of"], {}).get("enum"):
                for key in row["to"]:
                    self.met[key][self.constants[row["of"]]["enum"]] += 1
        self.near = defaultdict(set)
        for flow in self.flows:
            source, target, kind = flow.split("\t")
            if kind in CARRYING:
                self.near[source].add(target)
                self.near[target].add(source)

    def inside(self, file, line):
        if file not in self.scope:
            return False
        lines = self.scope[file]
        return lines is None or line in lines

    def sites(self):
        for key, row in self.numbers.items():
            file = key.rsplit(":", 1)[0]
            if self.inside(file, row["line"]):
                yield file, int(key.rsplit(":", 1)[1]), row

    def transport(self, key):
        """Whether numbers of any kind pass here: the argument that a script
        gives, the value that a member answers, the size of a write."""
        if key not in self.carries:
            kinds = set(self.met[key])
            if len(kinds) <= TRANSPORT and not self.terms.get(key, ("", "", None))[2]:
                for other in self.near.get(key, ()):
                    row = self.terms.get(other)
                    kinds.update([row[2]] if row and row[2] else self.met[other] if len(self.met[other]) <= TRANSPORT else ())
                    if len(kinds) > 2 * TRANSPORT:
                        break
                self.carries[key] = len(kinds) > 2 * TRANSPORT
            else:
                self.carries[key] = len(kinds) > TRANSPORT
        return self.carries[key]

    def own(self, key):
        """(enums, how) of one declaration by itself."""
        row = self.terms.get(key)
        if row and row[2]:
            return [row[2]], "typed"
        if key in self.met and not self.transport(key):
            return [enum for enum, _ in self.met[key].most_common()], "named"
        return [], ""

    def domain(self, key):
        """(enums, how) of a declaration, also through others."""
        if key in self.of:
            return self.of[key]
        enums, how = self.own(key)
        if not enums and not self.transport(key):
            seen, queue, found = {key}, deque([(key, 0)]), Counter()
            while queue:
                current, steps = queue.popleft()
                if steps >= REACH or found:
                    continue
                for other in self.near.get(current, ()):
                    if other in seen or self.transport(other):
                        continue
                    seen.add(other)
                    more, _ = self.own(other)
                    if more:
                        found.update(more[:1])
                    else:
                        queue.append((other, steps + 1))
            enums, how = [enum for enum, _ in found.most_common(3)], "flow" if found else ""
        self.of[key] = enums, how
        return enums, how

    def enum_name(self, key):
        row = self.enums[key]
        if row["name"]:
            return row["name"]
        first = row["members"][0][0] if row["members"] else "?"
        return (row["scope"] + "::" if row["scope"] else "") + "{" + first + "...}"

    def judge(self, row):
        """(status, how, enum, members) for one number.

        `named` one or more members have the value; `lacking` the kind is
        known and has no member with it; `unknown` nothing says the kind."""
        found = []
        if row.get("enum"):
            found.append((row["enum"], "typed"))
        if row.get("cast"):
            found.append((row["cast"], "typed"))
        for key in row["to"]:
            enums, how = self.domain(key)
            found += [(enum, how) for enum in enums]
        found.sort(key=lambda item: ("typed", "named", "flow").index(item[1]))
        for enum, how in found:
            members = [name for name, value, _ in self.enums[enum]["members"] if value == row["value"]]
            if members:
                return "named", how, enum, members
        return ("lacking", found[0][1], found[0][0], []) if found else ("unknown", "", None, [])


_LINES = {}


def source_line(file, line):
    if file not in _LINES:
        _LINES[file] = (ROOT / file).read_bytes().decode("latin-1").split("\n")
    return _LINES[file][line - 1].strip()

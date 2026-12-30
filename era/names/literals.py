"""Numbers where a name is due, and the ones that measure or count.

A number is
  typed   where the declaration it meets has an enum for its type
  named   where members of an enum meet the same declaration elsewhere
  flow    where the value comes from or goes to such a declaration
  kept    where a row of kept.tsv says what it measures or counts
  waits   where a row of waits.tsv has a name that this branch cannot see yet
  open    where nobody has said yet what it is

kept.tsv has one row for a kind of place, never one for a value alone:
position, declaration, value, file and the reason, all but the reason as
patterns. The first row that fits is the reason of a number. A row whose
declaration is `*` does not cover a number of a typed place.

waits.tsv has the names that the rules share with C++ and the generated header
era_choices.h does not have here: file, function, position, declaration, value
and name. A row fits exactly these numbers.
"""
from __future__ import annotations

from collections import Counter
from fnmatch import fnmatchcase
from pathlib import Path
import re

KEPT = Path(__file__).with_name("kept.tsv")
WAITS = Path(__file__).with_name("waits.tsv")


def rules():
    out = []
    for number, line in enumerate(KEPT.read_text(encoding="utf-8").splitlines(), 1):
        if line and not line.startswith("#"):
            fields = line.split("\t")
            if len(fields) != 5 or not fields[4]:
                raise SystemExit(f"kept.tsv:{number}: five fields: position, declaration, value, file, reason")
            out.append([re.compile("|".join(re.escape(one).replace(r"\*", ".*").replace(r"\?", ".") for one in field.split("|")))
                        for field in fields[:4]] + [fields[4], number, fields[1] == "*"])
    return out


def places(domains, row):
    return [domains.terms[key][0] for key in row["to"]] or [""]


def waiting():
    """(file, function, position, declaration, value) -> (name, line)"""
    out = {}
    for number, line in enumerate(WAITS.read_text(encoding="utf-8").splitlines() if WAITS.exists() else (), 1):
        if line and not line.startswith("#"):
            *place, name = line.split("\t")
            out[tuple(place)] = name, number
    return out


def fitting(domains, held, file, row, typed=False):
    """(last field, number) of the first row that fits a number, or None."""
    for kind, place, value, where, reason, number, anywhere in held:
        if not (anywhere and typed) and kind.fullmatch(row["kind"]) and where.fullmatch(file) \
                and value.fullmatch(row["text"]) and any(place.fullmatch(name) for name in places(domains, row)):
            return reason, number
    return None


def sort(domains, kept=None, waits=None):
    """Yields (state, file, row, enum, members, reason) for every number."""
    kept = rules() if kept is None else kept
    waits = waiting() if waits is None else waits
    for file, offset, row in sorted(domains.sites(), key=lambda site: site[:2]):
        status, how, enum, members = domains.judge(row)
        name = waits.get((file, row["in"], row["kind"], places(domains, row)[0], str(row["value"])))
        found = name or fitting(domains, kept, file, row, status == "named" and how == "typed")
        yield ("waits" if name else "kept" if found else how if status == "named" else "open", file, row, enum, members, found)


def unread(domains):
    """Numbers of the sources that the syntax tree does not show: in branches
    of the preprocessor that no build takes, in macros that nobody uses."""
    import facts
    seen = {}
    for file, offset, row in domains.sites():
        seen.setdefault(file, set()).add(row["at"])
    for key, row in domains.names.items():
        if row["of"].startswith("#"):
            seen.setdefault(key.rsplit(":", 1)[0], set())
    skipped = re.compile(rb'//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\\n])*"|\'(?:\\.|[^\'\\\n])*\'|^[ \t]*#(?:[^\n]*\\\r?\n)*[^\n]*',
                         re.S | re.M)
    # The values of enumerators are where names begin. A function without a
    # body, an assertion of a build without them and the length of a new array
    # are no numbers of the program or only count.
    enum = re.compile(rb"\benum\b[^;{}()]*\{[^}]*\}|\)(?: const)? = 0;|\bassert\([^;]*\);|\bnew \w+\[[^]]*\]")
    number = re.compile(rb"(?<![\w.])(?:0[xX][0-9a-fA-F]+|[0-9]+)(?:[uUlL]*|i64|ui64)(?![\w.])")
    for file in sorted(domains.scope):
        if not (facts.ROOT / file).exists():
            continue
        data = (facts.ROOT / file).read_bytes()
        text = data
        for one in (skipped, enum):
            text = one.sub(lambda found: re.sub(rb"[^\n]", b" ", found.group()), text)
        for found in number.finditer(text):
            line = data.count(b"\n", 0, found.start()) + 1
            if domains.inside(file, line) and found.start() not in seen.get(file, ()):
                yield file, line, found.group().decode()


def summary(domains):
    states, kinds = Counter(), Counter()
    for state, _, row, _, _, _ in sort(domains):
        states[state] += 1
        kinds[state, row["kind"]] += 1
    return states, kinds

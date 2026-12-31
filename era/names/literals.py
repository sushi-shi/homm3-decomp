"""Numbers where a name is due, and the ones that say themselves what they are.

A name goes where a reader would have to look something up to know what the
number means: which creature, which side, what a -1 stands for as an argument.
Where the line says it already, the number stays.

A number is
  typed   a name exists: the declaration it meets has an enum for its type
  named   a name exists: members of an enum meet the same declaration elsewhere
  flow    a name may exist: the value comes from or goes to such a declaration
  unclear a -1 as an argument, for which there is no name yet
  plain   its place says what it is, see PLAIN and KINDS below
  kept    a row of kept.tsv says why it stays although a name exists
  amount  nothing that it meets has a name for it

`typed`, `named` and `unclear` are for a person to look at. `flow` is a hint.

kept.tsv has the exceptions only: position, declaration, value, file and the
reason, all but the reason as patterns.
"""
from __future__ import annotations

from collections import Counter
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[2]
_TEXT = {}
KEPT = Path(__file__).with_name("kept.tsv")

# What a number in these positions says by itself, for the values given. The
# last field tells whether that holds although the declaration has an enum
# for its type.
PLAIN = {
    "begin": ({-1, 0, 1}, "where a loop begins", True),
    "limit": ({-1, 0, 1}, "a test of the sign, or whether there is any", True),
    "cmp": ({-1}, "whether anything was found", False),
    "return": ({-1, 0}, "nothing, or nothing found", False),
    "store": ({-1, 0}, "nothing yet", False),
    "index": ({0}, "the first", False),
    "sum": (None, "arithmetic", True),
    "shift": (None, "the place of a bit", True),
    "mask": (None, "bits", False),
    "flag": (None, "whether a bit is set", True),
    "zeros": (None, "a record or table of zeros", True),
    "size": (None, "how many there are", True),
    "sizeof": (None, "in a sizeof", True),
    "letter": (None, "a place in a text, or its end", True),
    "address": (None, "where the elements begin", True),
}
# The same by the name of the declaration: its last word, or the parameter.
KINDS = (
    (r"x|y|z|w|h|left|top|right|bottom|width|height|[ds][xywh]|[xy][02]|inset|border|pitch|room|page", None, "pixels, or steps of a bar"),
    (r"red|green|blue|r|g|b|light|step|rgb565", None, "a part of a color"),
    (r"size|count|length|interval|timeout|amount|resetAfter", None, "how many, or how long"),
    (r"seq|seqnum|sequence|group|frame|framenum|position|start", {0}, "the first one"),
    (r"otherwise|fallback|min", {0}, "nothing given, or the least"),
    (r"cchMultiByte|cchWideChar", {-1}, "Windows counts the text itself"),
    (r"low|high|iLower|iUpper", None, "the least and the most"),
    (r"delta|by|change", {-1, 1}, "one back or one on"),
)
# What the functions of the libraries take and answer: bytes, a base, success.
LIBRARY = re.compile(r"(?:mem|str|_str|f|TAbstractFile::)(?:read|write|cmp|ncmp|nicmp|icmp|set|cpy|tol|toul|seek|close|scanf)(?:\(\d+\)|\(size\))?|std::.*")


def rules():
    out = []
    for number, line in enumerate(KEPT.read_text(encoding="utf-8").splitlines(), 1):
        if line and not line.startswith("#"):
            fields = line.split("\t")
            if len(fields) != 5 or not fields[4]:
                raise SystemExit(f"kept.tsv:{number}: five fields: position, declaration, value, file, reason")
            out.append([re.compile("|".join(re.escape(one).replace(r"\*", ".*").replace(r"\?", ".") for one in field.split("|")))
                        for field in fields[:4]] + [fields[4], number])
    return out


def places(domains, row):
    return [domains.terms[key][0] for key in row["to"]] or [""]


def fitting(domains, held, file, row):
    """(reason, line) of the first row of kept.tsv that fits a number."""
    for kind, place, value, where, reason, number in held:
        if kind.fullmatch(row["kind"]) and where.fullmatch(file) and value.fullmatch(row["text"]) \
                and any(place.fullmatch(name) for name in places(domains, row)):
            return reason, number
    return None


def chosen(file, offset):
    """Whether a number is one of the two values of a condition."""
    if file not in _TEXT:
        _TEXT[file] = (ROOT / file).read_bytes()
    before = _TEXT[file][max(0, offset - 80):offset].rstrip(b" \n-")
    return before[-1:] == b"?" or before[-1:] == b":" and before[-2:] != b"::" and not re.search(rb"(?:case [^:?]*|default):$", before)


def plain(domains, file, offset, row, typed):
    """What the place of a number says about it, or nothing."""
    values, reason, anywhere = PLAIN.get(row["kind"], ((), "", False))
    if (anywhere or not typed) and (values is None or row["value"] in values):
        return reason
    if typed:
        return ""
    # `found ? it : -1` and `missing ? -1 : it` name what is not there.
    if row["value"] in (-1, 0) and chosen(file, offset):
        return "nothing, where there is none"
    for name in places(domains, row):
        if LIBRARY.fullmatch(name):
            return "bytes, or an answer of the library"
        word = re.search(r"(\w+)(?:\[[^]]*\])*\)?$", name)
        word = re.sub(r"^m_|.*(?=[XYWH]$|Width$|Height$)", "", word[1]) if word else ""
        for names, values, reason in KINDS:
            if re.fullmatch(names, word, re.I) and (values is None or row["value"] in values):
                return reason
    return ""


def sort(domains, kept=None):
    """Yields (state, file, row, enum, members, reason) for every number."""
    kept = rules() if kept is None else kept
    for file, offset, row in sorted(domains.sites(), key=lambda site: site[:2]):
        status, how, enum, members = domains.judge(row)
        exists = status == "named"
        found = fitting(domains, kept, file, row)
        told = plain(domains, file, offset, row, exists and how == "typed")
        unclear = not exists and row["kind"] == "arg" and row["value"] == -1
        state = "plain" if told else "kept" if found else how if exists else "unclear" if unclear else "amount"
        yield state, file, row, enum, members, (told, 0) if told else found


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

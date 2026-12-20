"""Physical locations for the integer value map.

Named references come from Clang. Collect literal tokens separately so a
missing receiver, an inactive #if or an earlier keep decision cannot hide
a number. Only the original typed facts can establish a shared context.
"""
from __future__ import annotations

from collections import defaultdict
import csv
import json
from pathlib import Path
import re

from homm3.analysis import constants
from homm3.core import content_cache, cpp_tokens

CACHE_NAME = "enum-literal-sites.pickle"


def _negative(tokens, at):
    """Distinguish a directly signed literal from subtraction in source."""
    if not at or tokens[at - 1].text != "-":
        return False
    if at == 1:
        return True
    prev = tokens[at - 2]
    if prev.text in ("return", "case", "throw"):
        return True
    if at >= 4 and tokens[at - 3].text == "define" and tokens[at - 4].text == "#":
        return True
    if prev.text == ")":
        # (short)-1 is a cast. (x)-1 and get()-1 are subtraction.
        start = at - 3
        while start >= 0 and tokens[start].text in constants.INTEGRAL_WORDS:
            start -= 1
        return (0 <= start < at - 3 and tokens[start].text == "("
                and (not start or tokens[start - 1].text != "sizeof"))
    return prev.kind == "operator" and prev.text not in (")", "]", "++", "--")


def integers(source):
    """Yield signed value, line, byte column of the digits and original token."""
    tokens = constants._code_tokens(source)
    offsets = [0]
    for line in source.split("\n"):
        offsets.append(offsets[-1] + len(line) + 1)
    i = 0
    while i < len(tokens):
        token = tokens[i]
        if (token.text in constants.ANNOTATIONS and i + 1 < len(tokens)
                and tokens[i + 1].text == "("):
            if token.text == "DATA_COMPGEN":
                # DATA_COMPGEN(address, name, value) emits the third argument.
                i += 2
                for _ in range(2):
                    while i < len(tokens) and tokens[i].text not in (",", ")"):
                        i += 1
                    if i >= len(tokens) or tokens[i].text == ")":
                        break
                    i += 1
            else:
                i = constants._skip_balanced(tokens, i + 1, "(", ")")
            continue
        if token.kind == "number":
            value = constants.parse_int(token.text)
            if value is not None:
                if _negative(tokens, i):
                    value = -value
                yield value, token.line, token.pos - offsets[token.line - 1] + 1, token.text
        i += 1


def _site(path, line, column, spelling, facts, source):
    return {"path": path, "line": line, "column": column, "spelling": spelling,
            "roles": sorted(f"{image}:{role}" for image, role in facts),
            "source": source}


class Sites:
    def __init__(self):
        self.named = defaultdict(lambda: defaultdict(set))
        self.raw = defaultdict(set)
        self.lines = {}

    def scan(self, root, use_cache=True):
        # Cache the tokens alone. The units and roles can change even if
        # the file itself has not changed, for example after a header edit.
        version = content_cache.content_key(Path(__file__), Path(constants.__file__),
                                            Path(cpp_tokens.__file__))
        old = content_cache.load(CACHE_NAME, root) if use_cache else {}
        current = {}
        by_value = defaultdict(list)
        for file in constants.tree_files(root):
            path = file.relative_to(root).as_posix()
            source = file.read_text(encoding="latin-1")
            lines = source.split("\n")
            self.lines[path] = lines
            key = content_cache.content_key(version, source)
            tokens = old.get(key)
            if tokens is None:
                tokens = list(integers(source))
            current[key] = tokens
            for value, line, column, spelling in tokens:
                roles = self.raw.get((value, path, line, column), ())
                by_value[value].append(_site(path, line, column, spelling, roles,
                                             lines[line - 1].strip()))
        if use_cache and current.keys() != old.keys():
            content_cache.store(CACHE_NAME, current, root)
        return by_value

    def references(self, member):
        result = []
        for (path, line, col), roles in sorted(self.named.get(member, {}).items()):
            lines = self.lines.get(path, ())
            source = lines[line - 1].strip() if 0 < line <= len(lines) else ""
            entry = _site(path, line, col, member.name, roles, source)
            # A reference in a macro expansion can point at the invocation
            # (including a generated identifier), not the name's token.
            token = re.match(r"\w+", lines[line - 1][col - 1:]) if source else None
            if source and (not token or token[0] != member.name):
                entry["expansion"] = True
            result.append(entry)
        return result


def rows(group):
    for member in group["members"]:
        for ref in member["references"]:
            yield member["kind"], member["domain"], member["where"], ref
    for ref in group["literals"]:
        yield "literal", "", "", ref


def write(groups, cross_file, out):
    with (out / "constant_sites.tsv").open("w", encoding="utf-8", newline="") as stream:
        table = csv.writer(stream, delimiter="\t", lineterminator="\n")
        table.writerow(["value", "kind", "domain", "declaration", "path", "line",
                        "column", "spelling", "roles", "expansion", "source"])
        for g in sorted(groups, key=lambda group: group["value"]):
            for kind, domain, declaration, s in rows(g):
                table.writerow([g["value"], kind, domain, declaration, s["path"], s["line"],
                                s["column"], s["spelling"], " ".join(s["roles"]),
                                int(s.get("expansion", False)), s["source"]])
    with (out / "constant_cross_file.tsv").open("w", encoding="utf-8", newline="") as stream:
        table = csv.writer(stream, delimiter="\t", lineterminator="\n")
        table.writerow(["files", "value", "image", "context", "key", "transport",
                        "references", "literals"])
        for r in cross_file:
            refs = " | ".join(f"{name} {' '.join(uses)}"
                              for name, uses in r["references"].items())
            table.writerow([r["files"], r["value"], r["image"], r["context"], r["key"],
                            int(r["transport"]), refs, " ".join(r["literals"])])


def show_site(s):
    tag = " [expansion]" if s.get("expansion") else ""
    print(f"    {s['path']}:{s['line']}:{s['column']}{tag}  {s['source']}")


def show_cross_file(rows, args):
    selected = [r for r in rows
                if (not args.value or r["value"] in args.value)
                and (args.min_files is None or r["files"] >= args.min_files)
                and (not args.mixed or (r["literals"] and r["references"]))]
    if args.json:
        print(json.dumps(selected, indent=1))
        return
    print(f"{len(selected)} cross-file context{'s' if len(selected) != 1 else ''}")
    if args.summary:
        return
    for r in selected:
        note = " [transport]" if r["transport"] else ""
        print(f"{r['files']:3d} files  {r['value']}  {r['image']}  {r['context']}{note}")
        for label, uses in r["references"].items():
            print(f"    {label}  {' '.join(uses)}")
        if r["literals"]:
            print("    literal  " + " ".join(r["literals"]))

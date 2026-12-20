"""Enum census: every enum declaration, its uses and its look-alikes.

``homm3 enums`` is the HoMM3 counterpart of ``homm2 verify enum-reuse``. It
lists every ``enum`` block of ``src/`` and ``include/`` (all three images'
sources), where its members are used, which other blocks look like copies
of it, and which Dreamcast CodeView enum it corresponds to. A committed
ledger (``config/reviews/enum-reuse.tsv``) holds one reviewed decision per
block.

Equal values are leads, never proof. Two blocks are one domain only when
their producers and consumers are the same quantity; the reports below
rank where to look, and the ledger records what a reviewer decided.

What it reads
-------------
The scan is lexical, on the named-constant index of
``homm3.analysis.constants`` (no compiler runs). A *block* is one ``enum``
declaration. Its key is ``file:Scope::Name``; an anonymous block is keyed
by its first member, ``file:Scope::<FIRST_MEMBER>``.

*Images*: a block belongs to every image one of whose units includes its
file, through quoted ``#include`` lines resolved against the includer's
directory and ``include/``.

*Use contexts*: every reference to a member outside enum bodies is
classified by the token pattern around it:

  switch:S      ``case MEMBER:`` under ``switch (... S)``
  cmp:X         compared with X (``==``, ``!=``, ``<`` ...)
  store:X       assigned or or-ed into X
  mask:X        ``X & MEMBER``
  arg:f#N       argument N (from 0) of a call or constructor ``f``
  return:f      returned from function ``f``
  index:A       subscript of array ``A``
  other         anything else

X, S and A are the last identifier of the other operand (a field, local or
accessor name such as ``m_codeY`` or ``getType()``); the scan does not
resolve types, so one context name can stand for unrelated variables. A
context fed by many blocks is a transport (a widget message id, each
window's own controls) and is reported, not used to pair blocks.
A member name declared by several blocks is resolved by an explicit
``Scope::`` qualifier, then by the member function's class, then by the
file; what stays ambiguous is counted and left out.

*Resolved contexts*: ``homm3 enums --resolve`` parses every unit of the
three images with libclang (``homm3.analysis.enum_contexts``) and names
each context by the declaration the value meets: the field, global,
parameter, return value or array index domain. When those facts exist the
context reports below are built from them instead of the lexical names,
so two blocks pair only when they feed one declaration, and the constant
and literal reports say which declaration a value shares with a block.
The facts are cached per unit; the census says when sources changed since.

Reports (ignored ``build/gen/enums/``)
--------------------------------------
  enum_census.tsv         one row per block: members, images, native match,
                          reference count, most frequent contexts
  enum_clusters.tsv       duplicate clusters: blocks joined by an identical
                          member set, an alias initializer, or a strong
                          role match; largest first
  enum_identical.tsv      groups of blocks with identical name=value sets
  enum_role_pairs.tsv     pairs sharing two or more (value, name-suffix)
                          members after each block's common prefix
  enum_value_shapes.tsv   blocks with the same value tuple (four or more
                          members) under different names
  enum_context_pairs.tsv  pairs whose members feed the same non-transport
                          context
  enum_contexts.tsv       contexts fed by two or more blocks
  enum_const_copies.tsv   integral consts and #defines whose value and name
                          resemble an enumerator; with resolved contexts,
                          also every constant that meets a declaration fed
                          by a block holding its value, and the contexts
                          both feed
  enum_literals.tsv       (resolved contexts only) integer literals that
                          meet a declaration a block feeds and equal one of
                          its members
  enum_native.tsv         Dreamcast enums and the blocks that carry their
                          members; members spelled differently here

Usage
-----
  homm3 enums                    write the reports, then check the ledger
  homm3 enums --summary          reports and counts, no ledger check
  homm3 enums --show TEXT        blocks whose key contains TEXT, with uses
  homm3 enums --extend-ledger    append unlisted blocks as pending
  homm3 enums --decide FILE      set ledger rows from a decisions file and
                                 lower the ceiling to the new pending count
  homm3 enums --json             the census as JSON on stdout
  homm3 enums --resolve [--jobs N]
                                 refresh the libclang contexts first
  homm3 enums --context TEXT     every block, constant and literal meeting
                                 the declarations whose name contains TEXT
  homm3 enums --rewrite "KEY OLD=NEW ..." [--blocked STATUS.json] [--apply]
                                 replace a block's members at their resolved
                                 references (see homm3.analysis.enum_rewrite)

Ledger
------
``config/reviews/enum-reuse.tsv``: ``source_enum``, ``members``
(``name=value;...`` as reviewed), ``decision`` (``pending``, ``retain``,
``canonical``, ``reuse``), ``current_enums``, ``member_reuse`` and
``reason``. A ``#pending-ceiling N`` line holds the largest pending count
allowed. The check fails when a block has no row, when a row other than
``reuse`` names a block that no longer exists, when a decided block's
members differ from the reviewed ones, when a ``reuse`` row maps a member
to a canonical member that is missing or has another value, or when more
rows are pending than the ceiling. Lower the ceiling as rows are decided.
"""
from __future__ import annotations

import argparse
from collections import Counter, defaultdict
from dataclasses import dataclass, field
import json
import os
from pathlib import Path
import re
import sys
import tomllib

from homm3.analysis import constants
from homm3.analysis import enum_contexts

LEDGER = "config/reviews/enum-reuse.tsv"
REPORT_DIR = "build/gen/enums"
DECISIONS = ("pending", "retain", "canonical", "reuse")
LEDGER_HEADER = "source_enum\tmembers\tdecision\tcurrent_enums\tmember_reuse\treason"
#: A context fed by more blocks than this carries several domains by design.
TRANSPORT_BLOCKS = 6
COMPARE = frozenset({"==", "!=", "<", "<=", ">", ">="})
ASSIGN = frozenset({"=", "|=", "&=", "^=", "+=", "-="})
NOT_CALLS = frozenset({"if", "while", "for", "switch", "return", "sizeof", "case",
                       "catch", "static_cast", "reinterpret_cast", "const_cast"})
UNITS = {"game": "config/units.toml", "h3maped": "config/units.h3maped.toml",
         "h3ccmped": "config/units.h3ccmped.toml"}


@dataclass
class Block:
    key: str
    path: str
    line: int
    name: str                 # "" for an anonymous enum
    scope: str                # enclosing class qualification
    members: list             # [(name, value or None)]
    images: tuple = ()
    contexts: Counter = field(default_factory=Counter)
    #: other blocks its initializers name -> number of members that do
    aliases: Counter = field(default_factory=Counter)
    native: str = ""

    @property
    def values(self) -> tuple:
        return tuple(value for _, value in self.members)

    def member_text(self) -> str:
        return ";".join(f"{name}={'?' if value is None else value}"
                        for name, value in self.members)


# --------------------------------------------------------------------------
# Blocks


def blocks_from_entries(entries) -> list[Block]:
    """Group the index's tree enumerators into their enum declarations."""
    grouped: dict[tuple, list] = defaultdict(list)
    for entry in entries:
        if entry.origin == "tree" and entry.kind == "enumerator" and entry.block:
            path = entry.where.rsplit(":", 1)[0]
            grouped[(path, entry.block)].append(entry)
    blocks, seen = [], Counter()
    for (path, block), members in grouped.items():
        line, name = block.split("|", 1)
        scope = members[0].scope
        if name:
            qualified = scope
            scope = scope[:-len(name)].rstrip(":") if scope.endswith(name) else scope
        else:
            qualified = f"{scope}::<{members[0].name}>" if scope else f"<{members[0].name}>"
        key = f"{path}:{qualified}"
        seen[key] += 1
        if seen[key] > 1:
            key = f"{key}#{seen[key]}"
        blocks.append(Block(key, path, int(line), name, scope,
                            [(m.name, m.value) for m in members]))
    blocks.sort(key=lambda b: (b.path, b.line))
    return blocks


# --------------------------------------------------------------------------
# Images


_INCLUDE = re.compile(r'^[ \t]*#[ \t]*include[ \t]*"([^"]+)"', re.M)


def include_closure(root: Path, start: str, cache: dict,
                    includes: tuple | None = None) -> set:
    """Tree files `start` reaches through quoted includes (itself included)."""
    if includes is None:
        includes = tree_includes(root)
    seen, todo = set(), [start]
    while todo:
        current = todo.pop()
        if current in seen:
            continue
        seen.add(current)
        if current not in cache:
            found = []
            path = root / current
            if path.is_file():
                text = path.read_text(encoding="latin-1")
                for target in _INCLUDE.findall(text):
                    for base in (Path(current).parent, *map(Path, includes)):
                        candidate = (base / target).as_posix()
                        candidate = _normalize(candidate)
                        if (root / candidate).is_file():
                            found.append(candidate)
                            break
            cache[current] = found
        todo.extend(cache[current])
    return seen


def manifest_includes(data: dict) -> tuple:
    """A unit manifest's include directories below include/, in order."""
    return tuple(name for name in data.get("build", {}).get("includes", ["include"])
                 if name == "include" or name.startswith("include/"))


def tree_includes(root: Path) -> tuple:
    """Every manifest's include directories below include/, each once."""
    found: dict = {}
    for manifest in UNITS.values():
        path = Path(root) / manifest
        if path.is_file():
            found.update(dict.fromkeys(manifest_includes(tomllib.loads(path.read_text()))))
    return tuple(found) or ("include",)


def _normalize(path: str) -> str:
    parts = []
    for part in path.split("/"):
        if part == "..":
            if parts:
                parts.pop()
        elif part not in (".", ""):
            parts.append(part)
    return "/".join(parts)


def file_images(root: Path) -> dict:
    """file -> sorted tuple of the images one of whose units reaches it."""
    reach: dict[str, set] = defaultdict(set)
    cache: dict = {}
    for image, manifest in UNITS.items():
        path = root / manifest
        if not path.is_file():
            continue
        data = tomllib.loads(path.read_text())
        includes = manifest_includes(data)
        for unit in data.get("unit", []):
            source = unit.get("source", "")
            if source.startswith("vendor/"):
                continue
            for name in include_closure(root, source, cache.setdefault(includes, {}),
                                        includes):
                reach[name].add(image)
    return {name: tuple(sorted(images)) for name, images in reach.items()}


# --------------------------------------------------------------------------
# Use contexts


def _last_identifier_left(toks, at) -> str:
    """Name of the operand that ends at toks[at] (walking left)."""
    if at < 0:
        return "?"
    tok = toks[at]
    if tok.text == ")":
        open_ = _matching_open(toks, at, "(", ")")
        if open_ > 0 and toks[open_ - 1].kind == "word":
            return toks[open_ - 1].text + "()"
        return "?"
    if tok.text == "]":
        open_ = _matching_open(toks, at, "[", "]")
        return _last_identifier_left(toks, open_ - 1)
    if tok.kind == "word":
        return tok.text
    return "?"


def _first_operand_right(toks, at) -> str:
    """Name of the operand that starts at toks[at]: the last identifier of
    an `a.b->c` chain, with `()` when it is called."""
    name, n = "?", len(toks)
    while at < n:
        tok = toks[at]
        if tok.kind == "word":
            name = tok.text
            at += 1
            if at < n and toks[at].text == "(":
                return name + "()"
            if at < n and toks[at].text == "[":
                at = _skip(toks, at, "[", "]")
            if at < n and toks[at].text in (".", "->", "::"):
                at += 1
                continue
            return name
        if tok.text in ("(", "*", "&", "!", "~", "-"):
            at += 1
            continue
        return name
    return name


def _matching_open(toks, close, open_text, close_text) -> int:
    depth = 0
    for at in range(close, -1, -1):
        text = toks[at].text
        if text == close_text:
            depth += 1
        elif text == open_text:
            depth -= 1
            if depth == 0:
                return at
    return 0


def _skip(toks, at, open_text, close_text) -> int:
    depth, n = 0, len(toks)
    while at < n:
        text = toks[at].text
        if text == open_text:
            depth += 1
        elif text == close_text:
            depth -= 1
            if depth == 0:
                return at + 1
        at += 1
    return at


def _enclosing_call(toks, at):
    """(callee, argument index) when toks[at] sits in a call's parentheses."""
    depth, commas = 0, 0
    for i in range(at - 1, max(at - 400, -1), -1):
        text = toks[i].text
        if text in (")", "]", "}"):
            depth += 1
        elif text in ("(", "[", "{"):
            if depth:
                depth -= 1
                continue
            if text != "(":
                return None
            j = i - 1
            if j >= 0 and toks[j].text == ">":       # f<T>(...)
                j = _matching_open(toks, j, "<", ">") - 1
            if j >= 0 and toks[j].kind == "word" and toks[j].text not in NOT_CALLS:
                return toks[j].text, commas
            return None
        elif text == "," and depth == 0:
            commas += 1
        elif text == ";" and depth == 0:
            return None
    return None


def classify(toks, start, end, switches, functions, is_member) -> str:
    """Context of the member reference toks[start..end] (qualified name)."""
    before = toks[start - 1].text if start else ""
    after = toks[end + 1].text if end + 1 < len(toks) else ""
    # `A | B | MEMBER`: the context is that of the whole or-expression.
    while before in ("|", "+") and start >= 2 and is_member(toks[start - 2].text):
        start -= 2
        while start >= 2 and toks[start - 1].text == "::":
            start -= 2
        before = toks[start - 1].text if start else ""
    if before == "(" and after in ("|", ")") and start >= 2:
        # `X & (A | B)` and `X = (A | B)`
        outer = toks[start - 2].text
        if outer in ("&", "|") or outer in ASSIGN or outer in COMPARE:
            start -= 1
            before = outer
    if before == "case":
        return "switch:" + (switches[-1][1] if switches else "?")
    if before in COMPARE:
        return "cmp:" + _last_identifier_left(toks, start - 2)
    if after in COMPARE:
        return "cmp:" + _first_operand_right(toks, end + 2)
    if before in ASSIGN:
        return "store:" + _last_identifier_left(toks, start - 2)
    if before == "&" and start >= 2 and (toks[start - 2].kind == "word"
                                          or toks[start - 2].text in (")", "]")):
        return "mask:" + _last_identifier_left(toks, start - 2)
    if after == "&":
        return "mask:" + _first_operand_right(toks, end + 2)
    if before == "return":
        return "return:" + (functions[-1][1] if functions else "?")
    if before == "[" and after == "]":
        return "index:" + _last_identifier_left(toks, start - 2)
    if before in ("(", ",") or after in (",", ")"):
        call = _enclosing_call(toks, start)
        if call:
            return f"arg:{call[0]}#{call[1]}"
    return "other"


def scan_uses(source: str, path: str, by_name: dict, blocks_by_key: dict,
              stats: Counter, sink=None) -> None:
    """Add this file's member references to their blocks' contexts.

    ``sink(block, toks, start, end, context)`` receives every resolved
    reference: ``toks[start..end]`` is the name with its ``Scope::``
    qualifiers.
    """
    toks = constants._code_tokens(source)
    n = len(toks)
    switches: list = []       # (brace depth of the body, subject)
    functions: list = []      # (brace depth of the body, name, class)
    classes: list = []        # (brace depth of the body, name)
    depth = 0
    pending_switch = pending_function = pending_class = None
    i = 0

    def is_member(text):
        return text in by_name

    while i < n:
        tok = toks[i]
        text = tok.text
        if text == "enum":
            # Skip the declaration; record alias initializers.
            j = i + 1
            while j < n and toks[j].text not in ("{", ";", "(", ")", ","):
                j += 1
            if j < n and toks[j].text == "{":
                end = _skip(toks, j, "{", "}")
                owner = None
                for k in range(j + 1, end - 1):
                    word = toks[k]
                    if word.kind != "word" or word.text not in by_name:
                        continue
                    if toks[k - 1].text in ("{", ","):
                        candidates = [b for b in by_name[word.text]
                                      if b.path == path and b.line == tok.line]
                        owner = candidates[0] if candidates else owner
                    elif owner is not None and len(by_name[word.text]) == 1:
                        other = by_name[word.text][0]
                        if other is not owner:
                            owner.aliases[other.key] += 1
                i = end
                continue
        if text == "switch" and i + 1 < n and toks[i + 1].text == "(":
            close = _skip(toks, i + 1, "(", ")")
            pending_switch = _last_identifier_left(toks, close - 2)
            i += 1          # the condition itself may hold members: scan it
            continue
        if text in ("class", "struct") and i + 1 < n and toks[i + 1].kind == "word":
            # The class name is the last word before the body or base clause.
            k, name = i + 1, ""
            while k < n and toks[k].text not in ("{", ";", "(", ")", "=", ",", ">", ":"):
                if toks[k].kind == "word":
                    name = toks[k].text
                k += 1
            if k < n and toks[k].text == ":":
                while k < n and toks[k].text not in ("{", ";"):
                    k += 1
            if k < n and toks[k].text == "{":
                pending_class = name
                i = k
                continue
        if text == "{":
            depth += 1
            if pending_switch is not None:
                switches.append((depth, pending_switch))
                pending_switch = None
            elif pending_class is not None:
                classes.append((depth, pending_class))
                pending_class = None
            elif not functions:
                # A definition body: `name(...) [const] {` or `...) : init {`.
                j = i - 1
                while j >= 0 and toks[j].text in ("const", "throw"):
                    j -= 1
                if j >= 0 and toks[j].text == ")":
                    open_ = _matching_open(toks, j, "(", ")")
                    # Walk back over a constructor's initializer list.
                    guard = 0
                    while (open_ >= 2 and toks[open_ - 1].kind == "word"
                           and toks[open_ - 2].text in (",", ":") and guard < 64):
                        guard += 1
                        k = open_ - 3
                        if k >= 0 and toks[k].text == ")":
                            open_ = _matching_open(toks, k, "(", ")")
                        else:
                            break
                    if open_ >= 1 and toks[open_ - 1].kind == "word":
                        owner = ""
                        if open_ >= 3 and toks[open_ - 2].text == "::":
                            owner = toks[open_ - 3].text
                        functions.append((depth, toks[open_ - 1].text, owner))
            i += 1
            continue
        if text == "}":
            for stack in (switches, functions, classes):
                if stack and stack[-1][0] == depth:
                    stack.pop()
            depth -= 1
            i += 1
            continue
        if text == ";":
            pending_switch = pending_class = None
        if tok.kind == "word" and text in by_name:
            if (i + 1 < n and toks[i + 1].text == "::") or (
                    i and toks[i - 1].text in (".", "->")):
                i += 1          # a scope name or a data member, not an enumerator
                continue
            start = i
            qualifiers = []
            while start >= 2 and toks[start - 1].text == "::" and toks[start - 2].kind == "word":
                qualifiers.insert(0, toks[start - 2].text)
                start -= 2
            block = _resolve(by_name[text], qualifiers, path, functions, classes)
            if block is None:
                stats["ambiguous references"] += 1
                if sink is not None:
                    sink(None, toks, start, i, "")
            else:
                context = classify(toks, start, i, switches, functions, is_member)
                block.contexts[context] += 1
                stats["references"] += 1
                if sink is not None:
                    sink(block, toks, start, i, context)
        i += 1


def _resolve(candidates, qualifiers, path, functions, classes):
    """The block a member reference means, or None when it stays ambiguous."""
    if len(candidates) == 1:
        return candidates[0]
    if qualifiers:
        tail = qualifiers[-1]
        chosen = [b for b in candidates
                  if b.name == tail or b.scope.split("::")[-1] == tail]
        if len(chosen) == 1:
            return chosen[0]
        candidates = chosen or candidates
    owners = [f[2] for f in functions if f[2]] + [c[1] for c in classes if c[1]]
    for owner in reversed(owners):
        chosen = [b for b in candidates if owner in b.scope.split("::")]
        if len(chosen) == 1:
            return chosen[0]
    chosen = [b for b in candidates if b.path == path]
    if len(chosen) == 1:
        return chosen[0]
    stem = Path(path).stem.lower()
    chosen = [b for b in candidates if Path(b.path).stem.lower() == stem]
    if len(chosen) == 1:
        return chosen[0]
    return None


# --------------------------------------------------------------------------
# Look-alikes


_WORDS = re.compile(r"[A-Z]+(?![a-z])|[A-Z]?[a-z]+|\d+")


def name_tokens(name: str) -> tuple:
    return tuple(part.lower() for part in _WORDS.findall(name))


def role_names(block: Block) -> dict:
    """value -> set of member names with the block's common prefix and
    suffix tokens removed (the part that says what the member is)."""
    tokens = [name_tokens(name) for name, _ in block.members]
    prefix = suffix = 0
    if len(tokens) > 1:
        shortest = min(len(t) for t in tokens)
        while prefix < shortest - 1 and len({t[prefix] for t in tokens}) == 1:
            prefix += 1
        while (suffix < shortest - prefix - 1
               and len({t[len(t) - 1 - suffix] for t in tokens}) == 1):
            suffix += 1
    roles: dict = defaultdict(set)
    for (name, value), parts in zip(block.members, tokens):
        if value is None:
            continue
        core = parts[prefix:len(parts) - suffix] if len(tokens) > 1 else parts
        if not _is_placeholder(core):
            roles[value].add("_".join(core))
    return roles


_PLACEHOLDER_WORDS = frozenset({"ordinal", "unknown", "unk", "field", "type", "value",
                                "state", "id", "widget", "control", "placeholder"})


def _is_placeholder(core) -> bool:
    """A member name that only repeats its number (`FOO_3`, `FOO_ORDINAL_3`,
    `WIDGET_7A_ID`): it names no role, so it cannot match another block."""
    return bool(core) and all(part.isdigit() or part in _PLACEHOLDER_WORDS
                              or re.fullmatch(r"[0-9a-f]{1,4}", part) and any(c.isdigit() for c in part)
                              for part in core) and any(any(c.isdigit() for c in part)
                                                        for part in core)


def placeholder_members(block: Block) -> int:
    tokens = [name_tokens(name) for name, _ in block.members]
    prefix = 0
    if len(tokens) > 1:
        shortest = min(len(t) for t in tokens)
        while prefix < shortest - 1 and len({t[prefix] for t in tokens}) == 1:
            prefix += 1
    return sum(1 for parts in tokens if _is_placeholder(parts[prefix:] if len(tokens) > 1
                                                        else parts[1:]))


def identical_groups(blocks) -> list:
    groups = defaultdict(list)
    for block in blocks:
        if all(value is not None for _, value in block.members):
            groups[frozenset(block.members)].append(block)
    return sorted((g for g in groups.values() if len(g) > 1),
                  key=lambda g: (-len(g), -len(g[0].members), g[0].key))


def role_pairs(blocks) -> list:
    """(a, b, shared roles) for pairs with two or more shared
    (value, role name) members; a single-member pair needs the whole name."""
    index = defaultdict(set)
    roles = {}
    for block in blocks:
        roles[block.key] = role_names(block)
        for value, names in roles[block.key].items():
            for name in names:
                if name:
                    index[(value, name)].add(block.key)
    shared = defaultdict(list)
    for (value, name), keys in index.items():
        if len(keys) < 2 or len(keys) > 60:
            continue
        ordered = sorted(keys)
        for x in range(len(ordered)):
            for y in range(x + 1, len(ordered)):
                shared[(ordered[x], ordered[y])].append((value, name))
    by_key = {b.key: b for b in blocks}
    pairs = []
    for (a, b), items in shared.items():
        smaller = min(len(by_key[a].members), len(by_key[b].members))
        if len(items) >= 2 or (smaller == 1 and len(items) == 1):
            pairs.append((by_key[a], by_key[b], sorted(items)))
    pairs.sort(key=lambda p: (-len(p[2]), p[0].key, p[1].key))
    return pairs


def value_shapes(blocks, minimum=4) -> list:
    groups = defaultdict(list)
    for block in blocks:
        values = block.values
        if len(values) >= minimum and None not in values:
            groups[values].append(block)
    result = []
    for values, group in groups.items():
        if len(group) < 2:
            continue
        sequential = values == tuple(range(values[0], values[0] + len(values)))
        result.append((sequential, values, group))
    result.sort(key=lambda r: (r[0], -len(r[2]), -len(r[1])))
    return result


def context_table(blocks) -> dict:
    table = defaultdict(dict)
    for block in blocks:
        for context, count in block.contexts.items():
            if context != "other" and not context.endswith(":?"):
                table[context][block.key] = count
    return table


def resolved_context_table(census) -> dict:
    """pair key -> {block key: references}, from the libclang facts: the
    declarations (fields, parameters, returns, array index domains) that
    blocks feed. Arithmetic relations are left out."""
    keys = census.by_key()
    table = {}
    for pair, feeders in census.joined.feeders.items():
        if not enum_contexts.is_evidence(pair):
            continue
        rows = {feeder: sum(roles.values()) for feeder, roles in feeders.items()
                if feeder in keys}
        if rows:
            table[pair] = rows
    return table


def context_label(census, pair: str, feeders=None) -> str:
    """`roles:Declaration` for a resolved pair key."""
    joined = census.joined
    roles = set()
    for feeder, counts in joined.feeders.get(pair, {}).items():
        if feeders is None or feeder in feeders:
            roles.update(counts)
    return f"{','.join(sorted(roles))}:{joined.facts.display(pair)}"


def context_pairs(blocks, table=None) -> list:
    shared = defaultdict(list)
    for context, feeders in (context_table(blocks) if table is None else table).items():
        if len(feeders) < 2 or len(feeders) > TRANSPORT_BLOCKS:
            continue
        keys = sorted(feeders)
        for x in range(len(keys)):
            for y in range(x + 1, len(keys)):
                shared[(keys[x], keys[y])].append(context)
    by_key = {b.key: b for b in blocks}
    pairs = []
    for (a, b), contexts in shared.items():
        overlap = set(by_key[a].values) & set(by_key[b].values) - {None}
        pairs.append((by_key[a], by_key[b], sorted(contexts), len(overlap)))
    pairs.sort(key=lambda p: (-len(p[2]), -p[3], p[0].key, p[1].key))
    return pairs


def clusters(blocks, identical, pairs) -> list:
    """Union of the strong links: identical sets, role pairs covering at
    least half of the smaller block, and alias initializers that cover at
    least half of both blocks (one dialog's `IDD = IDD_X` does not make
    the dialog a copy of the resource-id enum)."""
    parent = {b.key: b.key for b in blocks}
    by_key = {b.key: b for b in blocks}

    def find(key):
        while parent[key] != key:
            parent[key] = parent[parent[key]]
            key = parent[key]
        return key

    def join(a, b):
        ra, rb = find(a), find(b)
        if ra != rb:
            parent[max(ra, rb)] = min(ra, rb)

    for group in identical:
        # A lone count (`kNumStrings = 5` in each text struct) belongs to
        # its owner: equal counts are not one domain.
        if len(group[0].members) == 1 and constants.COUNT_NAME.search(group[0].members[0][0]):
            continue
        for block in group[1:]:
            join(group[0].key, block.key)
    for block in blocks:
        for other, count in block.aliases.items():
            if other in by_key and count * 2 >= max(len(block.members),
                                                    len(by_key[other].members)):
                join(block.key, other)
    for a, b, items in pairs:
        smaller = min(len(a.members), len(b.members))
        lone_count = smaller == 1 and any(
            len(x.members) == 1 and constants.COUNT_NAME.search(x.members[0][0])
            for x in (a, b))
        if len(items) * 2 >= smaller and not lone_count:
            join(a.key, b.key)
    groups = defaultdict(list)
    for block in blocks:
        groups[find(block.key)].append(block)
    return sorted((g for g in groups.values() if len(g) > 1),
                  key=lambda g: (-len(g), -sum(len(b.members) for b in g), g[0].key))


def const_copies(entries, blocks) -> list:
    """Integral consts and #defines with a literal value whose name shares
    most of its words with an enumerator of that value."""
    by_value = defaultdict(list)
    for block in blocks:
        for name, value in block.members:
            if value is not None:
                by_value[value].append((block, name, set(name_tokens(name))))
    noise = {"g", "k", "e", "id", "s", "m"}
    rows = []
    for entry in entries:
        if entry.origin != "tree" or entry.kind not in ("const", "define"):
            continue
        if entry.value is None or constants.parse_int(entry.expression.strip()) is None:
            continue
        words = set(name_tokens(entry.name)) - noise
        if not words:
            continue
        best = None
        for block, name, tokens in by_value.get(entry.value, ()):
            common = words & (tokens - noise)
            score = len(common) / len(words)
            if common and score >= 0.5 and (best is None or score > best[0]):
                best = (score, block, name)
        if best:
            rows.append((entry, best[1], best[2], best[0]))
    rows.sort(key=lambda r: (-r[3], r[0].where))
    return rows


def native_matches(entries, blocks) -> tuple:
    """Per Dreamcast enum: the blocks carrying its members. Returns
    (rows, block key -> native summary).

    A class-nested Dreamcast enum (`TQuickHeroWindow::EOtherWidgetIDs`)
    matches only blocks nested in the class of that name: generic member
    names such as BACKGROUND_ID or ROLLOVER_ID recur in every window."""
    native = defaultdict(dict)
    for entry in entries:
        if entry.origin == "dc" and entry.kind == "enumerator":
            native[entry.scope or "<unnamed>"][entry.name] = entry.value
    rows, summary = [], {}
    for dc_name, members in sorted(native.items()):
        dc_values = defaultdict(set)
        for name, value in members.items():
            dc_values[value].add(name)
        best = []
        dc_class = dc_name.split("::")[0] if "::" in dc_name else ""
        for block in blocks:
            if dc_class and block.scope.split("::")[0] != dc_class:
                continue
            same = sum(1 for name, value in block.members
                       if name in members and members[name] == value)
            if not same:
                continue
            respelled = [f"{name}={value} (DC {'/'.join(sorted(dc_values[value]))})"
                         for name, value in block.members
                         if name not in members and value in dc_values]
            missing = len(members) - same
            best.append((same, block, respelled, missing))
        best.sort(key=lambda r: (-r[0], r[1].key))
        tail = dc_name.split("::")[-1]
        for same, block, respelled, missing in best[:4]:
            exact_name = block.name == tail
            if same * 2 >= min(len(members), len(block.members)) or exact_name:
                rows.append((dc_name, len(members), block, same, missing, respelled))
                previous = summary.get(block.key)
                if previous is None or same > previous[0]:
                    summary[block.key] = (same, f"{dc_name} ({same}/{len(members)})")
        if not best:
            rows.append((dc_name, len(members), None, 0, len(members), []))
    return rows, {key: text for key, (_, text) in summary.items()}


def const_evidence(census, copies) -> list:
    """Rows (constant entry or None, constant feeder, block, member, name
    score, shared contexts): the name-alike copies with the contexts both
    feed, then every constant that feeds a context of a block holding its
    value under any name."""
    joined = census.joined
    keys = census.by_key()
    entries = {}
    for entry in census.entries:
        if entry.origin == "tree" and entry.kind in ("const", "define"):
            entries.setdefault((entry.where.rsplit(":", 1)[0], entry.name), entry)

    def shared(feeder, block):
        return sorted({pair for (role, pair) in joined.by_feeder.get(feeder, ())
                       if enum_contexts.is_evidence(pair) and block.key in joined.feeders[pair]})

    rows, seen = [], set()
    for entry, block, name, score in copies:
        feeder = enum_contexts.const_feeder(entry.where.rsplit(":", 1)[0], entry.name)
        seen.add((feeder, block.key))
        rows.append((entry, feeder, block, name, score, shared(feeder, block)))
    for feeder, contexts in joined.by_feeder.items():
        if not feeder.startswith("const "):
            continue
        path, _, name = feeder[6:].rpartition(":")
        entry = entries.get((path, name))
        if entry is None or entry.value is None:
            continue
        for block_key in sorted({other for (role, pair) in contexts
                                 if enum_contexts.is_evidence(pair)
                                 for other in joined.feeders[pair] if other in keys}):
            if (feeder, block_key) in seen:
                continue
            block = keys[block_key]
            members = [m for m, value in block.members if value == entry.value]
            if members:
                rows.append((entry, feeder, block, members[0], 0.0, shared(feeder, block)))
    rows.sort(key=lambda r: (-len(r[5]), -r[4], r[0].where))
    return rows


def literal_evidence(census) -> list:
    """(pair key, block, member, value, places): literals that meet a
    declaration a block also feeds and equal one of the block's members."""
    joined = census.joined
    keys = census.by_key()
    rows = []
    for pair, values in joined.literals.items():
        blocks = [keys[f] for f in joined.feeders.get(pair, ()) if f in keys]
        for block in blocks:
            for name, value in block.members:
                if value in values:
                    rows.append((pair, block, name, value, len(blocks), values[value]))
    rows.sort(key=lambda r: (r[4], -len(r[5]), r[1].key, r[3]))
    return rows


# --------------------------------------------------------------------------
# Census


@dataclass
class Census:
    blocks: list
    entries: list
    stats: Counter
    #: enum_contexts.Joined when resolved facts exist, else None
    joined: object = None

    def by_key(self) -> dict:
        return {block.key: block for block in self.blocks}


def build(root: Path, *, use_cache: bool = True, dreamcast: bool = True,
          resolved: bool = True) -> Census:
    index = constants.build_index(root, nh3api=None, dreamcast=dreamcast,
                                  use_cache=use_cache)
    blocks = blocks_from_entries(index.entries)
    images = file_images(root)
    by_name = defaultdict(list)
    for block in blocks:
        block.images = images.get(block.path, ())
        for name, _ in block.members:
            by_name[name].append(block)
    stats = Counter()
    by_key = {b.key: b for b in blocks}
    for path in constants.tree_files(root):
        relative = path.relative_to(root).as_posix()
        scan_uses(path.read_text(encoding="latin-1"), relative, by_name, by_key, stats)
    _, summary = native_matches(index.entries, blocks)
    for block in blocks:
        block.native = summary.get(block.key, "")
    census = Census(blocks, index.entries, stats)
    if resolved and (root / enum_contexts.FACTS_DIR).is_dir():
        facts = enum_contexts.load(root)
        if facts:
            census.joined = enum_contexts.join(blocks, facts)
    return census


def write_reports(census: Census, out: Path) -> dict:
    out.mkdir(parents=True, exist_ok=True)
    blocks = census.blocks
    identical = identical_groups(blocks)
    pairs = role_pairs(blocks)
    shapes = value_shapes(blocks)
    joined = census.joined
    table = resolved_context_table(census) if joined else context_table(blocks)
    cpairs = context_pairs(blocks, table)
    groups = clusters(blocks, identical, pairs)
    copies = const_copies(census.entries, blocks)
    native_rows, _ = native_matches(census.entries, blocks)

    def label(context, feeders=None):
        return context_label(census, context, feeders) if joined else context

    def write(name, header, rows):
        with open(out / name, "w", encoding="utf-8") as handle:
            handle.write("\t".join(header) + "\n")
            for row in rows:
                handle.write("\t".join(str(cell) for cell in row) + "\n")

    write("enum_census.tsv",
          ("key", "line", "members", "placeholders", "images", "native", "aliases",
           "references", "contexts", "member_list"),
          ((b.key, b.line, len(b.members), placeholder_members(b),
            ",".join(b.images) or "-", b.native or "-",
            "; ".join(f"{key} x{n}" for key, n in sorted(b.aliases.items())) or "-",
            sum(b.contexts.values()),
            "; ".join(f"{c} x{n}" for c, n in b.contexts.most_common(8)) or "-",
            b.member_text()) for b in blocks))
    write("enum_clusters.tsv", ("cluster", "blocks", "key", "members", "images",
                                "references", "native", "member_list"),
          ((number, len(group), b.key, len(b.members), ",".join(b.images) or "-",
            sum(b.contexts.values()), b.native or "-", b.member_text())
           for number, group in enumerate(groups, 1) for b in group))
    write("enum_identical.tsv", ("group", "blocks", "key", "member_list"),
          ((number, len(group), b.key, b.member_text())
           for number, group in enumerate(identical, 1) for b in group))
    write("enum_role_pairs.tsv", ("shared", "a", "a_members", "b", "b_members", "roles"),
          ((len(items), a.key, len(a.members), b.key, len(b.members),
            "; ".join(f"{value}:{name}" for value, name in items[:12]))
           for a, b, items in pairs))
    write("enum_value_shapes.tsv", ("sequential", "blocks", "values", "key", "member_list"),
          (("yes" if sequential else "no", len(group),
            ",".join(str(v) for v in values[:16]), b.key, b.member_text())
           for sequential, values, group in shapes for b in group))
    write("enum_context_pairs.tsv", ("shared_contexts", "value_overlap", "a", "b", "contexts"),
          ((len(contexts), overlap, a.key, b.key,
            "; ".join(label(c, (a.key, b.key)) for c in contexts[:10]))
           for a, b, contexts, overlap in cpairs))
    write("enum_contexts.tsv", ("context", "blocks", "transport", "feeders"),
          ((label(context), len(feeders), "yes" if len(feeders) > TRANSPORT_BLOCKS else "no",
            "; ".join(f"{key} x{count}" for key, count in
                      sorted(feeders.items(), key=lambda kv: -kv[1])[:12]))
           for context, feeders in sorted(table.items(), key=lambda kv: (-len(kv[1]), kv[0]))
           if len(feeders) > 1))
    if joined:
        evidence = const_evidence(census, copies)
        write("enum_const_copies.tsv", ("constant", "kind", "where", "value", "enumerator",
                                        "block", "name_score", "shared_contexts", "contexts"),
              ((e.qualified, e.kind, e.where, e.value, name, block.key, f"{score:.2f}",
                len(shared), "; ".join(label(c, (feeder, block.key)) for c in shared[:8]) or "-")
               for e, feeder, block, name, score, shared in evidence))
        literals = literal_evidence(census)
        write("enum_literals.tsv", ("context", "feeding_blocks", "block", "member", "value",
                                    "sites", "places"),
              ((label(pair, (block.key,)), feeding, block.key, name, value, len(places),
                " ".join(sorted({place for place, _ in places})[:8]))
               for pair, block, name, value, feeding, places in literals))
    else:
        evidence = literals = []
        write("enum_const_copies.tsv", ("constant", "kind", "where", "value", "enumerator",
                                        "block", "score"),
              ((e.qualified, e.kind, e.where, e.value, name, block.key, f"{score:.2f}")
               for e, block, name, score in copies))
    write("enum_native.tsv", ("dc_enum", "dc_members", "block", "same", "dc_only",
                              "respelled_here"),
          ((dc, count, block.key if block else "-", same, missing,
            "; ".join(respelled[:10]) or "-")
           for dc, count, block, same, missing, respelled in native_rows))
    members = sum(len(b.members) for b in blocks)
    return {
        "enum blocks": len(blocks),
        "members": members,
        "anonymous blocks": sum(1 for b in blocks if not b.name),
        "class-nested blocks": sum(1 for b in blocks if b.scope),
        "blocks in .cpp files": sum(1 for b in blocks if not b.path.endswith((".h", ".hpp", ".inl"))),
        "blocks with no reference": sum(1 for b in blocks if not b.contexts),
        "placeholder members (name is its number)": sum(placeholder_members(b)
                                                        for b in blocks),
        "blocks with placeholder members": sum(1 for b in blocks if placeholder_members(b)),
        "blocks by image": dict(Counter(",".join(b.images) or "none" for b in blocks)),
        "references": census.stats["references"],
        "ambiguous references": census.stats["ambiguous references"],
        "identical groups": len(identical),
        "blocks in identical groups": sum(len(g) for g in identical),
        "role pairs": len(pairs),
        "value-shape groups (non-sequential)": sum(1 for s in shapes if not s[0]),
        "contexts": ("resolved by declaration (libclang)" if joined
                     else "lexical (run `homm3 enums --resolve`)"),
        "resolved references": joined.references if joined else 0,
        "resolved units / stale / missing / clang errors": (
            f"{joined.facts.units} / {len(joined.facts.stale)} / {len(joined.facts.missing)}"
            f" / {joined.facts.errors}" if joined else "-"),
        "context pairs": len(cpairs),
        "contexts fed by 2+ blocks": sum(1 for f in table.values() if len(f) > 1),
        "transport contexts": sum(1 for f in table.values() if len(f) > TRANSPORT_BLOCKS),
        "constants sharing a context with a block of their value": sum(
            1 for row in evidence if row[5]),
        "literal sites meeting a block's context with a member's value": sum(
            len(row[5]) for row in literals),
        "duplicate clusters": len(groups),
        "blocks in clusters": sum(len(g) for g in groups),
        "largest clusters": [(len(g), g[0].key) for g in groups[:10]],
        "const/define copies": len(copies),
        "Dreamcast enums": len({row[0] for row in native_rows}),
        "Dreamcast enums with a block": len({row[0] for row in native_rows if row[2]}),
        "blocks with a native match": sum(1 for b in blocks if b.native),
    }


# --------------------------------------------------------------------------
# Ledger


@dataclass
class Row:
    source: str
    members: str
    decision: str
    current: str
    reuse: str
    reason: str

    def text(self) -> str:
        return "\t".join((self.source, self.members, self.decision, self.current,
                          self.reuse, self.reason))


def read_ledger(path: Path) -> tuple:
    """(rows, pending ceiling or None, problems)."""
    rows, ceiling, problems = [], None, []
    if not path.is_file():
        return rows, ceiling, [f"{path}: missing (run `homm3 enums --extend-ledger`)"]
    for number, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
        if not line.strip() or line == LEDGER_HEADER:
            continue
        if line.startswith("#"):
            match = re.match(r"#pending-ceiling\s+(\d+)", line)
            if match:
                ceiling = int(match.group(1))
            continue
        cells = line.split("\t")
        if len(cells) != 6:
            problems.append(f"{path.name}:{number}: expected 6 columns, found {len(cells)}")
            continue
        row = Row(*cells)
        if row.decision not in DECISIONS:
            problems.append(f"{path.name}:{number}: unknown decision {row.decision!r}")
        if row.decision != "pending" and not row.reason.strip():
            problems.append(f"{path.name}:{number}: {row.source}: a decision needs a reason")
        rows.append(row)
    return rows, ceiling, problems


def check_ledger(census: Census, rows, ceiling, tree_words=None) -> list:
    problems = []
    by_key = census.by_key()
    listed = {}
    for row in rows:
        if row.source in listed:
            problems.append(f"{row.source}: listed twice")
        listed[row.source] = row
    for key in by_key:
        if key not in listed:
            problems.append(f"{key}: no ledger row (homm3 enums --extend-ledger)")
    members_now = {(key, name): value for key, block in by_key.items()
                   for name, value in block.members}
    for row in rows:
        block = by_key.get(row.source)
        if row.decision == "reuse":
            if block is not None:
                problems.append(f"{row.source}: reuse row, but the enum still exists")
            for item in filter(None, row.reuse.split(";")):
                member, _, target = item.partition("->")
                if target == "-":
                    if tree_words is not None and member in tree_words:
                        problems.append(f"{row.source}: retired member {member} is still spelled")
                    continue
                target_key, _, target_member = target.rpartition("::")
                reviewed = dict(part.split("=", 1) for part in row.members.split(";") if "=" in part)
                if (target_key, target_member) not in members_now:
                    problems.append(f"{row.source}: {member} maps to missing {target}")
                    continue
                # An initializer the index cannot evaluate (a macro call such
                # as H3_NATIVE_KEY_CODE) has no value to compare.
                value = members_now[(target_key, target_member)]
                if value is not None and str(value) != reviewed.get(member, str(value)):
                    problems.append(f"{row.source}: {member}={reviewed[member]} maps to "
                                    f"{target}={value}")
            if not row.reuse.strip():
                problems.append(f"{row.source}: a reuse row needs member_reuse")
            continue
        if block is None:
            problems.append(f"{row.source}: {row.decision} row, but the enum is gone "
                            f"(decide reuse, or remove the row)")
        elif row.decision != "pending" and row.members != block.member_text():
            problems.append(f"{row.source}: members changed since the review")
    pending = sum(1 for row in rows if row.decision == "pending")
    if ceiling is None:
        problems.append("ledger has no #pending-ceiling line")
    elif pending > ceiling:
        problems.append(f"{pending} pending rows exceed the ceiling of {ceiling}")
    return problems


def extend_ledger(census: Census, path: Path) -> int:
    rows, ceiling, _ = read_ledger(path) if path.is_file() else ([], None, [])
    listed = {row.source for row in rows}
    added = [Row(b.key, b.member_text(), "pending", b.key, "", "")
             for b in census.blocks if b.key not in listed]
    rows.extend(added)
    pending = sum(1 for row in rows if row.decision == "pending")
    ceiling = pending if ceiling is None else max(ceiling, pending) if added else ceiling
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(f"#pending-ceiling {ceiling}\n{LEDGER_HEADER}\n"
                    + "".join(row.text() + "\n" for row in rows), encoding="utf-8")
    return len(added)


def apply_decisions(census: Census, path: Path, decisions: Path) -> tuple:
    """Set ledger rows from a decisions file; (rows set, pending count).

    Each line of the file is ``source_enum``, ``decision``, ``current_enums``
    (empty for the enum itself), ``member_reuse`` and ``reason``, separated
    by tabs. A row whose block exists takes the block's present members, so
    a block that lost a merged member is reviewed as it now stands. The
    ceiling drops to the new pending count; it never rises.
    """
    rows, ceiling, _ = read_ledger(path)
    by_source = {row.source: row for row in rows}
    by_key = census.by_key()
    count = 0
    for number, line in enumerate(decisions.read_text(encoding="utf-8").splitlines(), 1):
        if not line.strip() or line.startswith("#"):
            continue
        cells = line.split("\t")
        if len(cells) != 5:
            raise ValueError(f"{decisions.name}:{number}: expected 5 columns, found {len(cells)}")
        source, decision, current, reuse, reason = cells
        row = by_source.get(source)
        if row is None:
            raise ValueError(f"{decisions.name}:{number}: no ledger row for {source}")
        if decision not in DECISIONS:
            raise ValueError(f"{decisions.name}:{number}: unknown decision {decision!r}")
        row.decision, row.current, row.reuse, row.reason = (
            decision, current or source, reuse, reason)
        if source in by_key:
            row.members = by_key[source].member_text()
        count += 1
    pending = sum(1 for row in rows if row.decision == "pending")
    ceiling = pending if ceiling is None else min(ceiling, pending)
    path.write_text(f"#pending-ceiling {ceiling}\n{LEDGER_HEADER}\n"
                    + "".join(row.text() + "\n" for row in rows), encoding="utf-8")
    return count, pending


# --------------------------------------------------------------------------
# Command


def show_contexts(census, texts) -> int:
    """Print every feeder of the resolved contexts matching `texts`."""
    joined = census.joined
    if not joined:
        print("[enums] no resolved contexts (homm3 enums --resolve)", file=sys.stderr)
        return 2
    wanted = [text.lower() for text in texts]
    pairs = set(joined.feeders) | set(joined.literals)
    for pair in sorted(pairs, key=joined.facts.display):
        display = joined.facts.display(pair)
        if not any(text in display.lower() for text in wanted):
            continue
        print(display)
        for feeder, roles in sorted(joined.feeders.get(pair, {}).items()):
            places = joined.places[(pair, feeder)]
            members = sorted(joined.members[(pair, feeder)])
            print(f"  {feeder}  [{', '.join(f'{r} x{n}' for r, n in sorted(roles.items()))}]")
            print(f"      members: {' '.join(members[:14])}{' ...' if len(members) > 14 else ''}")
            print(f"      at: {' '.join(sorted(set(places))[:10])}"
                  f"{' ...' if len(set(places)) > 10 else ''}")
        for value, places in sorted(joined.literals.get(pair, {}).items()):
            roles = Counter(role for _, role in places)
            where = sorted({place for place, _ in places})
            print(f"  literal {value} (0x{value & 0xffffffff:x})  "
                  f"[{', '.join(f'{r} x{n}' for r, n in sorted(roles.items()))}]  "
                  f"{' '.join(where[:8])}{' ...' if len(where) > 8 else ''}")
    return 0


def main(argv=None) -> int:
    from homm3.core import common
    parser = argparse.ArgumentParser(prog="homm3 enums", description=__doc__.split("\n\n")[0])
    parser.add_argument("--summary", action="store_true", help="print the counts only")
    parser.add_argument("--show", metavar="TEXT", action="append", default=[],
                        help="print blocks whose key contains TEXT")
    parser.add_argument("--extend-ledger", action="store_true",
                        help="append unlisted blocks to the ledger as pending")
    parser.add_argument("--json", action="store_true", help="print the census as JSON")
    parser.add_argument("--no-cache", action="store_true")
    parser.add_argument("--no-ledger", action="store_true", help="skip the ledger check")
    parser.add_argument("--decide", metavar="FILE",
                        help="set ledger rows from FILE (source_enum, decision, "
                             "current_enums, member_reuse, reason; tab separated)")
    parser.add_argument("--rewrite", metavar='"KEY OLD=NEW ..."', action="append", default=[],
                        help="list the edits that replace a block's members at their "
                             "resolved references (homm3.analysis.enum_rewrite)")
    parser.add_argument("--blocked", metavar="STATUS.json", action="append", default=[],
                        help="with --rewrite: `status functions --json` output; references "
                             "in functions whose CUR is below MAX are left alone")
    parser.add_argument("--apply", action="store_true", help="with --rewrite: write the edits")
    parser.add_argument("--resolve", action="store_true",
                        help="refresh the libclang contexts of every image first "
                             "(homm3.analysis.enum_contexts; cached per unit)")
    parser.add_argument("--jobs", type=int, default=max(1, (os.cpu_count() or 2) // 2),
                        help="with --resolve: parallel parses")
    parser.add_argument("--context", metavar="TEXT", action="append", default=[],
                        help="print the resolved contexts whose declaration contains TEXT, "
                             "with every block, constant and literal that meets them")
    parser.add_argument("--by-value", action="store_true",
                        help="map enumerators, constants and macros by integer value")
    parser.add_argument("--value", action="append", type=constants._parse_value, default=[],
                        help="show one integer in the value map (repeatable)")
    parser.add_argument("--duplicates", action="store_true",
                        help="show values named in more than one domain")
    parser.add_argument("--cross-file", action="store_true",
                        help="rank repeated literals and competing names for the same "
                             "destination by the number of source files involved")
    parser.add_argument("--min-files", metavar="N", type=int,
                        help="show destinations in at least N files (implies --cross-file, "
                             "minimum 2)")
    parser.add_argument("--mixed", action="store_true",
                        help="show destinations using both a literal and a name for the "
                             "same value (implies --cross-file)")
    args = parser.parse_args(argv)
    if args.min_files is not None and args.min_files < 2:
        parser.error("--min-files must be at least 2")
    if args.min_files is not None or args.mixed:
        args.cross_file = True
    map_values = args.by_value or args.value or args.duplicates or args.cross_file
    if args.cross_file and args.duplicates:
        parser.error("--cross-file ranks uses, --duplicates selects definitions. Choose one.")
    if map_values and (args.context or args.show or args.rewrite or args.apply
                       or args.blocked or args.extend_ledger or args.decide):
        parser.error("choose either a value map or block operations")
    root = Path(common.HOMM3_DIR)
    if args.resolve and enum_contexts.resolve(root, args.jobs):
        print("[enums] --resolve failed", file=sys.stderr)
        return 2
    if map_values:
        from homm3.analysis import enum_values
        return enum_values.run(root, args)
    census = build(root, use_cache=not args.no_cache)
    if census.joined and (census.joined.facts.stale or census.joined.facts.missing):
        facts = census.joined.facts
        print(f"[enums] resolved contexts: {len(facts.stale)} unit(s) changed since they were "
              f"parsed, {len(facts.missing)} never parsed (homm3 enums --resolve)",
              file=sys.stderr)
    if args.context:
        return show_contexts(census, args.context)
    if args.rewrite:
        from homm3.analysis import enum_rewrite
        try:
            return enum_rewrite.run(root, census, args.rewrite, args.blocked, args.apply)
        except ValueError as error:
            print(f"[enums] {error}", file=sys.stderr)
            return 2
    if args.json:
        json.dump([{"key": b.key, "path": b.path, "line": b.line, "name": b.name,
                    "scope": b.scope, "members": b.members, "images": b.images,
                    "native": b.native, "aliases": dict(b.aliases),
                    "contexts": dict(b.contexts)} for b in census.blocks],
                  sys.stdout, indent=1)
        print()
        return 0
    if args.show:
        for block in census.blocks:
            if any(text.lower() in block.key.lower() for text in args.show):
                print(f"{block.key}  (line {block.line}; {', '.join(block.images) or 'no image'})")
                if block.native:
                    print(f"  native: {block.native}")
                print(f"  {block.member_text()}")
                if census.joined:
                    contexts = census.joined.by_feeder.get(block.key, {})
                    for (role, pair), count in sorted(contexts.items(),
                                                      key=lambda kv: -kv[1])[:30]:
                        text = census.joined.facts.display(pair) if pair else ""
                        print(f"  {count:5d}  {role}:{text}")
                else:
                    for context, count in block.contexts.most_common(20):
                        print(f"  {count:5d}  {context}")
        return 0
    summary = write_reports(census, root / REPORT_DIR)
    for name, value in summary.items():
        if isinstance(value, list):
            print(f"{name}:")
            for item in value:
                print(f"    {item[0]:4d}  {item[1]}")
        else:
            print(f"{name}: {value}")
    print(f"reports: {REPORT_DIR}/")
    ledger = root / LEDGER
    if args.extend_ledger:
        print(f"ledger: {extend_ledger(census, ledger)} row(s) added to {LEDGER}")
    if args.decide:
        try:
            count, pending = apply_decisions(census, ledger, Path(args.decide))
        except ValueError as error:
            print(f"[enums] {error}", file=sys.stderr)
            return 2
        print(f"ledger: {count} row(s) set; {pending} pending")
    if args.no_ledger or args.summary:
        return 0
    rows, ceiling, problems = read_ledger(ledger)
    if rows:
        words = set()
        for path in constants.tree_files(root):
            words.update(re.findall(r"[A-Za-z_]\w*", path.read_text(encoding="latin-1")))
        problems += check_ledger(census, rows, ceiling, words)
        counts = Counter(row.decision for row in rows)
        print("ledger: " + ", ".join(f"{counts.get(d, 0)} {d}" for d in DECISIONS)
              + f"; pending ceiling {ceiling}")
    for problem in problems[:40]:
        print(f"[enums] {problem}", file=sys.stderr)
    if len(problems) > 40:
        print(f"[enums] ... and {len(problems) - 40} more", file=sys.stderr)
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())

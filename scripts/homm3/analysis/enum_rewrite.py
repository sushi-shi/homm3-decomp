"""Rewrite the references to one enum block's members.

A merge of two enums replaces every use of the retired block's members by
the canonical spelling. A plain text replace cannot do that when several
blocks declare the same member name (``EXIT_BUTTON_ID`` in five windows,
``CANCEL_BUTTON_ID`` with two different values): each reference has to be
attributed to its block first. This module does it with the census's own
resolution (``enum_census.scan_uses``): an explicit ``Scope::`` qualifier,
then the member function's class, then the file.

  homm3 enums --rewrite "KEY OLD=NEW [OLD=NEW ...]" [--rewrite ...]
              [--blocked STATUS.json ...] [--apply]

``KEY`` is a block key or a text that only one block's key contains; ``NEW``
is the replacement as it is to be spelled at the use (``DIALOG_RETURN_OK``,
``game::NUM_PLAYERS``). The whole qualified reference is replaced
(``TShipWindow::BUY_BUTTON_ID`` becomes ``NEW``). Without ``--apply`` the
edits are only listed.

``--blocked`` names the output of ``homm3 [--image K] status functions
--json`` taken after a fresh build. A function whose CUR is below its banked
MAX would bank the lower score if one of its tokens changed, so references
inside such a function are listed as ``BLOCKED`` and left alone. The
function of a reference is the ``VA``/``VA_COMPGEN`` claim above the body
that contains it.

References to a mapped name that the scan cannot attribute to one block are
listed as ``AMBIGUOUS`` and never edited: decide those by hand. The member
declarations themselves are not removed.
"""
from __future__ import annotations

from collections import Counter, defaultdict
from dataclasses import dataclass
import json
from pathlib import Path
import re

from homm3.analysis import constants
from homm3.analysis import enum_census

_CLAIM = re.compile(r"^VA(?:_COMPGEN)?\((0x[0-9a-fA-F]+)")


@dataclass
class Edit:
    path: str
    line: int
    start: int            # offset of the first replaced character
    end: int              # offset one past the last
    old: str
    new: str
    va: int | None        # the claimed function that contains the reference
    state: str            # "edit", "BLOCKED" or "AMBIGUOUS"


def parse_spec(text: str) -> tuple:
    """``"KEY OLD=NEW ..."`` -> (key text, {old: new})."""
    parts = text.split()
    if len(parts) < 2 or any("=" not in part for part in parts[1:]):
        raise ValueError(f"rewrite spec needs 'KEY OLD=NEW ...': {text!r}")
    return parts[0], dict(part.split("=", 1) for part in parts[1:])


def select_block(blocks, text: str):
    exact = [b for b in blocks if b.key == text]
    chosen = exact or [b for b in blocks if text in b.key]
    if len(chosen) != 1:
        found = ", ".join(b.key for b in chosen[:8]) or "none"
        raise ValueError(f"{text!r} selects {len(chosen)} blocks ({found})")
    return chosen[0]


def claim_spans(source: str) -> list:
    """(first line, last line, VA) of every claimed function body."""
    lines = source.split("\n")
    spans, i, n = [], 0, len(lines)
    while i < n:
        match = _CLAIM.match(lines[i])
        if match:
            j = i + 1
            while j < n and not lines[j].startswith("{") and not _CLAIM.match(lines[j]):
                j += 1
            if j < n and lines[j].startswith("{"):
                k = j + 1
                while k < n and not lines[k].startswith("}"):
                    k += 1
                spans.append((i + 1, k + 1, int(match.group(1), 16)))
                i = k
            else:
                i = j - 1
        i += 1
    return spans


def blocked_functions(paths) -> dict:
    """VA -> (cur, max) for functions whose CUR is below their banked MAX."""
    blocked = {}
    for path in paths:
        for row in json.loads(Path(path).read_text(encoding="utf-8")):
            cur, best = row.get("cur"), row.get("max")
            if cur is None or best is None:
                continue
            # MAX is banked with four decimals.
            if round(cur, 4) < best - 1e-9:
                blocked[int(row["va"], 16)] = (cur, best)
    return blocked


def collect(sources: dict, blocks, specs, blocked=None) -> list:
    """Edits for {path: source}; ``specs`` is [(block, {old: new})]."""
    blocked = blocked or {}
    by_name = defaultdict(list)
    for block in blocks:
        for name, _ in block.members:
            by_name[name].append(block)
    wanted = {}
    for block, mapping in specs:
        for old in mapping:
            if old not in dict(block.members):
                raise ValueError(f"{block.key} has no member {old}")
        wanted[block.key] = mapping
    names = {old for mapping in wanted.values() for old in mapping}
    by_key = {b.key: b for b in blocks}
    edits = []
    for path, source in sources.items():
        if not any(name in source for name in names):
            continue
        spans = claim_spans(source)

        def va_of(line):
            for first, last, va in spans:
                if first <= line <= last:
                    return va
            return None

        def sink(block, toks, start, end, context, path=path, va_of=va_of):
            name = toks[end].text
            if name not in names:
                return
            first, last = toks[start].pos, toks[end].pos + len(name)
            old = source[first:last]
            va = va_of(toks[end].line)
            if block is None:
                edits.append(Edit(path, toks[end].line, first, last, old, "", va, "AMBIGUOUS"))
                return
            mapping = wanted.get(block.key)
            if mapping is None or name not in mapping:
                return
            state = "BLOCKED" if va in blocked else "edit"
            edits.append(Edit(path, toks[end].line, first, last, old, mapping[name], va, state))

        enum_census.scan_uses(source, path, by_name, by_key, Counter(), sink)
    return edits


def apply_edits(source: str, edits) -> str:
    for edit in sorted(edits, key=lambda e: e.start, reverse=True):
        if edit.state == "edit":
            source = source[:edit.start] + edit.new + source[edit.end:]
    return source


def run(root: Path, census, spec_texts, blocked_paths, apply: bool) -> int:
    specs = []
    for text in spec_texts:
        key, mapping = parse_spec(text)
        specs.append((select_block(census.blocks, key), mapping))
    sources = {path.relative_to(root).as_posix(): path.read_text(encoding="latin-1")
               for path in constants.tree_files(root)}
    blocked = blocked_functions(blocked_paths)
    edits = collect(sources, census.blocks, specs, blocked)
    counts = Counter()
    for edit in edits:
        counts[edit.state] += 1
        where = f"{edit.va:#010x}" if edit.va is not None else "unclaimed"
        note = ""
        if edit.state == "BLOCKED":
            cur, best = blocked[edit.va]
            note = f"  (CUR {cur} < MAX {best})"
        target = f" -> {edit.new}" if edit.new else ""
        print(f"{edit.path}:{edit.line}: [{where}] {edit.state} {edit.old}{target}{note}")
    if apply:
        by_path = defaultdict(list)
        for edit in edits:
            by_path[edit.path].append(edit)
        for path, group in by_path.items():
            changed = apply_edits(sources[path], group)
            if changed != sources[path]:
                (root / path).write_text(changed, encoding="latin-1")
    print(f"{counts['edit']} reference(s) {'rewritten' if apply else 'to rewrite'}, "
          f"{counts['BLOCKED']} blocked, {counts['AMBIGUOUS']} ambiguous")
    return 0

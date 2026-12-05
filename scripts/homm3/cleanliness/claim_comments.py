"""Claim comments gate (`python3 -m homm3.cleanliness.claim_comments`).

A definition's evidence comment stands ABOVE its claim macros:

    // why this is what it is          <- comment
    VA(0x00597570, 0x75)               <- claims
    DC_ADDRESS(0x14ac3c, 0x4)
    void VideoOpen(...)                <- definition

never between the claims and the definition they annotate:

    VA(0x00597570, 0x75)
    // why this is what it is          <- finding
    void VideoOpen(...)

A comment between two claim lines describes the claim under it (the lists of
several addresses with one note each) and is not a finding; neither is a
trailing comment on a claim line. `--fix` moves each offending comment run
above its claim block. `run_gate()` is one of the build's source-evidence
gates (homm3.build.build): the build fails on any finding.
"""
from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path

#: The claim macros of include/Game/va.h that annotate the declaration under them.
MACROS = ("VA", "VA_AT", "VA_COMPGEN", "VA_COMPGEN_AT", "DC_ADDRESS",
          "MAC_ADDRESS", "MAC_COMPGEN_ADDRESS", "DATA_COMPGEN_GUARD")
_CLAIM = re.compile(r"^\s*(?:%s)\s*\(.*\)\s*(?://.*|/\*.*\*/\s*)?$" % "|".join(MACROS))
_ROOTS = ("src", "include", "vendor/victor-4.12")
_SUFFIXES = (".cpp", ".c", ".h", ".inl")


def _comment_run(lines: list[str], start: int) -> int:
    """The index after the run of whole-line comments beginning at `start`
    (`//` lines and `/* ... */` blocks); `start` itself when none begins."""
    i = start
    while i < len(lines):
        text = lines[i].strip()
        if text.startswith("//"):
            i += 1
        elif text.startswith("/*"):
            while i < len(lines) and "*/" not in lines[i]:
                i += 1
            if i == len(lines):
                return start
            if lines[i].split("*/", 1)[1].strip():
                return start if i == start else i
            i += 1
        else:
            break
    return i


def findings(text: str) -> list[tuple[int, int, int]]:
    """(claim start, comment start, comment end) line indices, 0-based and
    end-exclusive, of every comment run that separates a claim block from
    the definition it annotates."""
    lines = text.split("\n")
    out = []
    i = 0
    while i < len(lines):
        if not _CLAIM.match(lines[i]):
            i += 1
            continue
        start = i
        while True:  # the claim block: claim lines, with notes between them
            while i < len(lines) and _CLAIM.match(lines[i]):
                i += 1
            after = _comment_run(lines, i)
            if after > i and after < len(lines) and _CLAIM.match(lines[after]):
                i = after
                continue
            break
        if after > i and after < len(lines):
            follower = lines[after].strip()
            if follower and not follower.startswith("#"):
                out.append((start, i, after))
        i = max(after, i)
    return out


def fix(text: str) -> str:
    lines = text.split("\n")
    for start, comment, end in reversed(findings(text)):
        lines[start:end] = lines[comment:end] + lines[start:comment]
    return "\n".join(lines)


def source_files(root: Path) -> list[Path]:
    files = []
    for base in _ROOTS:
        top = root / base
        if top.is_dir():
            files += [p for p in top.rglob("*")
                      if p.suffix in _SUFFIXES and p.is_file()
                      and (base != "include" or "vendor" not in p.relative_to(top).parts)]
    return sorted(files)


def check(root: Path) -> list[str]:
    out = []
    for path in source_files(root):
        text = path.read_text(encoding="utf-8", errors="replace")
        for _start, comment, _end in findings(text):
            out.append(f"{path.relative_to(root)}:{comment + 1}: comment between "
                       "a claim macro and its definition; move it above the claims")
    return out


def run_gate() -> list[str]:
    """The build's source-evidence gate entry: every finding is fatal."""
    from homm3.core import common
    return check(Path(common.HOMM3_DIR))


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(prog="homm3.cleanliness.claim_comments",
                                 description=__doc__.split("\n\n")[0])
    ap.add_argument("--fix", action="store_true",
                    help="move each offending comment above its claim block")
    ap.add_argument("--root", type=Path, default=None,
                    help="checkout to scan (default: this checkout)")
    args = ap.parse_args(argv)
    if args.root is None:
        from homm3.core import common
        args.root = Path(common.HOMM3_DIR)
    if args.fix:
        changed = 0
        for path in source_files(args.root):
            text = path.read_text(encoding="utf-8", errors="replace")
            new = fix(text)
            if new != text:
                path.write_text(new, encoding="utf-8")
                changed += 1
        print(f"claim comments: moved in {changed} file(s)")
    rows = check(args.root)
    for row in rows:
        print(row)
    print(f"claim comments: {len(rows)} finding(s)")
    return 1 if rows else 0


if __name__ == "__main__":
    sys.exit(main())

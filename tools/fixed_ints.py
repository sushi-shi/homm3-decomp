#!/usr/bin/env python3
"""Spell the built-in integer types as i8 ... u64 (include/fixed_ints.h).

    fixed_ints.py convert [PATH...]   rewrite files (default: include src tests)
    fixed_ints.py check [PATH...]     list the files convert would change
    fixed_ints.py merge REF           merge a branch that has the original types

See docs/integer-types.md. Running convert again changes nothing.
"""
from __future__ import annotations

import argparse
import os
import re
import subprocess
import sys
import tempfile
from pathlib import Path

HEADER = "fixed_ints.h"
FOLDERS = ("include", "src", "tests")
SUFFIXES = (".h", ".cpp", ".c", ".inl")

# clang_vc6.cpp and three headers of the port supply names that the compiler
# and the C library fix.
SKIPPED = {HEADER, "clang_vc6.cpp", "winsock.h", "zlib_byte.h", "zlib_errno.h"}
# The probe is a DLL of its own that sees only the Windows headers.
SKIPPED_FOLDERS = ("tests/feel",)

# The words of each type in sorted order. Plain `char` holds text and stays,
# and so does `long double`.
TYPES = {
    "char signed": "i8", "char unsigned": "u8",
    "short": "i16", "short signed": "i16", "short unsigned": "u16",
    "int short": "i16", "int short signed": "i16", "int short unsigned": "u16",
    "int": "i32", "signed": "i32", "int signed": "i32",
    "unsigned": "u32", "int unsigned": "u32",
    "long": "i32", "long signed": "i32", "long unsigned": "u32",
    "int long": "i32", "int long signed": "i32", "int long unsigned": "u32",
    "__int64": "i64", "__int64 signed": "i64", "__int64 unsigned": "u64",
    "long long": "i64", "int long long": "i64", "long long signed": "i64",
    "long long unsigned": "u64", "int long long unsigned": "u64",
}
WORDS = {"signed", "unsigned", "short", "long", "int", "char", "double", "__int64"}
NAMES = set(TYPES.values())

# Windows and MFC fix these signatures. They keep the documented types.
CONVENTIONS = {"WINAPI", "CALLBACK", "APIENTRY", "PASCAL", "__stdcall", "__cdecl"}
MESSAGE_HANDLERS = {"OnCreate", "OnMouseWheel", "OnSize", "OnVKeyToItem"}

TOKEN = re.compile(r"""
    (?P<directive>^[ \t]*\#(?:\\\r?\n|/\*.*?\*/|//[^\n]*|[^\n])*)
  | (?P<comment>//[^\n]*|/\*.*?\*/)
  | (?P<text>(?:u8|[LuU])?R"(?P<mark>[^()\\\s]*)\(.*?\)(?P=mark)"
      |(?:u8|[LuU])?(?:"(?:[^"\\\n]|\\.)*"|'(?:[^'\\\n]|\\.)*'))
  | (?P<number>\.?\d(?:[\w.]|'(?=\w)|(?<=[eEpP])[+-])*)
  | (?P<word>[A-Za-z_]\w*)
  | (?P<space>\s+)
  | (?P<other>.)
""", re.VERBOSE | re.DOTALL | re.MULTILINE)

INCLUDE = re.compile(r'[ \t]*#[ \t]*include[ \t]*(["<])([^">]+)')


def tokenize(source: str) -> list[tuple[str, str]]:
    return [(match.lastgroup, match.group()) for match in TOKEN.finditer(source)]


def is_gap(token: tuple[str, str]) -> bool:
    return token[0] in ("space", "comment")


def next_token(tokens, index: int) -> int:
    index += 1
    while index < len(tokens) and is_gap(tokens[index]):
        index += 1
    return index


def closing_parenthesis(tokens, index: int) -> int:
    """The `)` that closes the first `(` at or after index.

    `unsigned (__stdcall* start)(void*)` closes one first. That one is skipped.
    """
    depth = 0
    while index < len(tokens):
        if tokens[index][1] == "(":
            depth += 1
        elif tokens[index][1] == ")" and depth:
            depth -= 1
            if depth == 0:
                return index
        elif depth == 0 and tokens[index][1] in ("{", ";"):
            break
        index += 1
    return index


def fixed_signatures(tokens) -> set[int]:
    """The tokens of the signatures that Windows, MFC or the C library fix.

    `int CALLBACK compareItems(LPARAM, LPARAM, LPARAM)` starts after the last
    `;`, `{` or `}` and ends at the closing parenthesis.
    """
    kept = set()
    for index, (kind, value) in enumerate(tokens):
        if kind != "word":
            continue
        if value not in CONVENTIONS and value != "afx_msg":
            if value not in MESSAGE_HANDLERS:
                continue
            # void CMapView::OnSize(UINT nType, int cx, int cy) {...}
            before = [token[1] for token in tokens[max(0, index - 2):index]]
            if before != [":", ":"]:
                continue
            end = closing_parenthesis(tokens, index)
            after = next_token(tokens, end)
            if after >= len(tokens) or tokens[after][1] != "{":
                continue  # A call of the base class.
        else:
            end = closing_parenthesis(tokens, index)
        start = index
        while start and tokens[start - 1][1] not in (";", "{", "}") \
                and tokens[start - 1][0] != "directive":
            start -= 1
        kept.update(range(start, end))
    return kept


def type_run(tokens, index: int) -> tuple[int, str | None]:
    """The end of the type that starts at index, and its new name."""
    words = []
    end = index
    while index < len(tokens) and tokens[index][1] in WORDS:
        words.append(tokens[index][1])
        end = index + 1
        index = next_token(tokens, index)
    if tokens[index:index + 1] == [("word", "const")]:
        if tokens[next_token(tokens, index):][:1] in ([("word", word)] for word in WORDS):
            raise ValueError("write const before the type: " + " ".join(words))
    return end, TYPES.get(" ".join(sorted(words)))


def shorter_literal(text: str) -> str:
    """1UL is 64 bits wide on 64-bit Linux, so drop the L: 1U."""
    if text[:2].lower() != "0x" and re.search(r"[.eE]", text):
        return text  # long double
    return re.sub(r"^((?:0[xX][0-9a-fA-F]+|\d+)[uU]?)[lL]([uU]?)$", r"\1\2", text)


def add_include(source: str) -> str:
    """Put the header before the first project include of the file.

    #ifndef HOMM3_FONT_H        #ifndef HOMM3_FONT_H        #ifndef HOMM3_HSV_H
    #define HOMM3_FONT_H        #define HOMM3_FONT_H        #define HOMM3_HSV_H

    #include <vector>           #include <vector>           #include "fixed_ints.h"  <--

    #include "fixed_ints.h" <-- #include "fixed_ints.h" <-- struct HSV {
    #include "palette.h"
    """
    newline = "\r\n" if "\r\n" in source else "\n"
    line = f'#include "{HEADER}"' + newline
    depth = 0
    position = guard = library = project = None
    offset = 0
    for kind, value in tokenize(source):
        if kind == "directive":
            name = re.match(r"[ \t]*#[ \t]*(\w*)", value)[1]
            include = INCLUDE.match(value)
            if name in ("if", "ifdef", "ifndef"):
                depth += 1
            elif name == "endif":
                depth -= 1
            elif name == "define" and guard is None and depth == 1:
                guard = offset
            elif include and include[2] == HEADER:
                return source
            elif include and depth == 1:
                if include[1] == "<":
                    library = offset
                elif project is None:
                    project = offset
        offset += len(value)
    if project is not None:
        # Stay above the comment that explains the next include.
        position = project
        while True:
            above = source.rfind("\n", 0, max(position - 1, 0)) + 1
            if above >= position or not source.startswith("//", above):
                return source[:position] + line + source[position:]
            position = above
    position = library if library is not None else guard
    if position is None:
        raise ValueError("no include guard")
    position = source.index("\n", position) + 1
    return source[:position] + newline + line + source[position:]


def rename(tokens) -> list[tuple[str, str, str]]:
    """Each token as (kind, old text, new text)."""
    kept = fixed_signatures(tokens)
    result = []
    index = 0
    while index < len(tokens):
        kind, value = tokens[index]
        end = index + 1
        new = value
        if index not in kept:
            if kind == "word" and value in WORDS:
                end, name = type_run(tokens, index)
                old = "".join(text for _, text in tokens[index:end])
                comments = "".join(text for part, text in tokens[index:end] if part == "comment")
                value, new = old, name + comments if name else old
            elif kind == "number":
                new = shorter_literal(value)
        result.append((kind, value, new))
        index = end
    return result


def column(before: int, text: str) -> int:
    """The column after text that starts at column `before`."""
    line = text.rfind("\n")
    return before + len(text) if line < 0 else len(text) - line - 1


def convert(source: str, header: bool) -> str:
    """The text of one file with the new names.

    Lines that were aligned with the parenthesis above, and comments behind
    the code, stay aligned:

        unsigned int sum(int a,         u32 sum(i32 a,
                         int b);  //            i32 b);           //
    """
    parts = rename(tokenize(source))
    result = []
    opened = []  # The old and new column behind each open parenthesis.
    old = new = 0
    for index, (kind, before, after) in enumerate(parts):
        if kind == "space":
            if "\n" in before:
                line, indent = before[:before.rfind("\n") + 1], before[before.rfind("\n") + 1:]
                if opened and len(indent) == opened[-1][0]:
                    after = line + " " * opened[-1][1]
            elif len(before) > 1 and index + 1 < len(parts) \
                    and parts[index + 1][1].startswith("//"):
                after = before + " " * (old - new)
        old, new = column(old, before), column(new, after)
        if before == "(":
            opened.append((old, new))
        elif before == ")" and opened:
            opened.pop()
        result.append(after)
    converted = "".join(result)
    # A .cpp file gets the names through its headers.
    if header and any(kind == "word" and value in NAMES for kind, value in tokenize(converted)):
        converted = add_include(converted)
    return converted


def convert_bytes(path: str, data: bytes) -> bytes:
    if Path(path).name in SKIPPED or Path(path).as_posix().startswith(SKIPPED_FOLDERS):
        return data
    return convert(data.decode("latin-1"), path.endswith(".h")).encode("latin-1")


def files(paths: list[str]) -> list[Path]:
    found = []
    for path in map(Path, paths):
        if path.is_dir():
            found += sorted(p for p in path.rglob("*") if p.suffix in SUFFIXES and p.is_file())
        elif path.is_file():
            found.append(path)
        else:
            raise SystemExit(f"fixed_ints: no such file or folder: {path}")
    return found


def rewrite(paths: list[str], write: bool) -> int:
    changed = 0
    for path in files(paths):
        before = path.read_bytes()
        after = convert_bytes(str(path), before)
        if after != before:
            changed += 1
            if write:
                path.write_bytes(after)
            else:
                print(path)
    print(f"fixed_ints: {changed} file(s) {'changed' if write else 'to change'}", file=sys.stderr)
    return changed


def git(*arguments: str, data: bytes | None = None, index: str | None = None) -> str:
    environment = dict(os.environ)
    if index:
        environment["GIT_INDEX_FILE"] = index
    run = subprocess.run(["git", *arguments], input=data, env=environment,
                         stdout=subprocess.PIPE, check=True)
    return run.stdout.decode().strip()


def converted_commit(commit: str, *parents: str) -> str:
    """A loose commit that holds the tree of `commit` with the new names."""
    with tempfile.TemporaryDirectory() as folder:
        index = os.path.join(folder, "index")
        git("read-tree", commit, index=index)
        updates = []
        listing = git("ls-files", "--stage", "--", *(f"{name}/" for name in FOLDERS), index=index)
        for line in listing.splitlines():
            entry, path = line.split("\t", 1)
            mode, blob, _ = entry.split()
            if not path.endswith(SUFFIXES):
                continue
            before = subprocess.run(["git", "cat-file", "blob", blob],
                                    stdout=subprocess.PIPE, check=True).stdout
            after = convert_bytes(path, before)
            if after != before:
                blob = git("hash-object", "-w", "--stdin", data=after)
                updates.append(f"{mode} {blob}\t{path}\n")
        git("update-index", "--index-info", data="".join(updates).encode(), index=index)
        tree = git("write-tree", index=index)
    options = [word for parent in parents for word in ("-p", parent)]
    return git("commit-tree", tree, *options, "-m", f"{commit[:9]} with fixed integer types")


def merge(ref: str) -> int:
    """Three-way merge with the new names on every side.

        base  --convert-->  base'  ---\\
        ours                ours   ----+-- merge --> the working tree
        ref   --convert-->  ref'   ---/

    The commit still records `ref` itself as its second parent.
    """
    if git("status", "--porcelain", "--untracked-files=no"):
        raise SystemExit("fixed_ints: commit or remove your changes first")
    theirs = git("rev-parse", "--verify", ref + "^{commit}")
    base = git("merge-base", "HEAD", theirs)
    if base == theirs:
        print(f"fixed_ints: {ref} is merged already")
        return 0
    old = converted_commit(base)
    new = converted_commit(theirs, old)
    ours = converted_commit("HEAD", old)
    # Files that only this branch has take no part in the merge.
    shared = git("ls-tree", "-r", "--name-only", base, "--", *FOLDERS).splitlines()
    left = set(git("diff", "--name-only", "HEAD", ours).splitlines()).intersection(shared)
    if left:
        raise SystemExit("fixed_ints: convert and commit these files first:\n  "
                         + "\n  ".join(sorted(left)))
    # Record the merge without its changes, then apply them from the copies.
    git("merge", "--no-commit", "--no-ff", "-s", "ours", theirs)
    result = subprocess.run(["git", "merge-recursive", old, "--", "HEAD", new]).returncode
    if result > 1:
        raise SystemExit("fixed_ints: git merge-recursive failed; `git merge --abort` goes back")
    if result:
        print("fixed_ints: resolve the conflicts, `git add` the files, then `git commit`")
    else:
        print("fixed_ints: merged without conflicts; build it, then `git commit`")
    return result


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("command", choices=("convert", "check", "merge"))
    parser.add_argument("argument", nargs="*")
    options = parser.parse_args()
    if options.command == "merge":
        if len(options.argument) != 1:
            parser.error("merge needs one branch or commit")
        return merge(options.argument[0])
    paths = options.argument or [name for name in FOLDERS if Path(name).is_dir()]
    changed = rewrite(paths, options.command == "convert")
    return 1 if changed and options.command == "check" else 0


if __name__ == "__main__":
    sys.exit(main())

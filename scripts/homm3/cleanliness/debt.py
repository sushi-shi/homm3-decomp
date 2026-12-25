#!/usr/bin/env python3
"""homm3.cleanliness.debt - the reconstruction-debt census.

One row per debt category: source constructs a reconstruction tends to
introduce that the original developers probably did not write (the HoMM1
reconstruction-debt review, Kings-field/Gruntz README checklists). Each row
states how it is measured, counts it over src/ and include/ (vendor/ is never
read), and links the category's record under docs/cleanup/. A count is a
review input, not a defect total: a Win32 boundary cast or a goto that
retail's control flow requires is correct source once it has a verdict.

Measuring
---------
The text rows read every file with comments and string/char literals
stripped (homm3.cleanliness.board._strip) and `#if 0` bodies blanked, so
annotations, evidence comments and disabled carcasses never count, except
where a row says otherwise (`#if 0` and the flagged-lever comments count the
disabled regions and comments themselves). Two rows read other tools:

  literals          the open count `homm3 constants --literals` prints
                    (literals not kept by config/reviews/literals.tsv)
  equal enums       pending rows of config/reviews/enum-reuse.tsv
  compiler warnings config/reviews/compiler-warnings.tsv, the triaged
                    snapshot of `homm3 warnings --compiler clang`

Reviewed sites
--------------
config/reviews/debt.tsv records sites reviewed and kept, with the reason:
tab-separated `category  file  detail  reason`, file and detail fnmatch
globs over the site's path and its stripped, whitespace-normalized source
line (the literal-table convention). A kept site leaves the open count; a
row that keeps nothing is stale and is listed by `--stale`.

Usage
-----
  homm3 debt                      the table (open / total per category)
  homm3 debt --sites KEY [...]    every open site of the categories
  homm3 debt --kept KEY           the kept sites with their reasons
  homm3 debt --stale              review rows that keep nothing
  homm3 debt --refresh-warnings REPORT...
                                  rewrite the warning triage snapshot from
                                  `homm3 warnings --compiler clang` reports,
                                  keeping earlier verdicts
  homm3 debt --json               machine-readable rows
  homm3 debt --readme             the checklist as rendered
  homm3 debt --write-readme       splice only the checklist into
                                  docs/todos/reconstruction_debt.md

`homm3 status update --write-readme` renders the same checklist between the
`reconstruction-debt` sentinels of docs/todos/reconstruction_debt.md (the
README no longer carries it).
"""
from __future__ import annotations

import argparse
import json
import os
import re
import sys
from dataclasses import dataclass, field
from fnmatch import fnmatchcase
from pathlib import Path
from typing import Callable

from homm3.cleanliness import board
from homm3.core import common
from homm3.core.claim_macros import CLAIM_LINE_PREFIXES

REPO = common.HOMM3_DIR
ROOTS = ("src", "include")
EXTS = board.EXTS
CPP = {".c", ".cpp", ".cc", ".cxx"}
REVIEWS = Path("config/reviews/debt.tsv")
REVIEW_FIELDS = ("category", "file", "detail", "reason")
WARNINGS = Path("config/reviews/compiler-warnings.tsv")
ENUM_LEDGER = Path("config/reviews/enum-reuse.tsv")

README_START = "<!-- reconstruction-debt:start -->"
README_END = "<!-- reconstruction-debt:end -->"
README_HEADING = "## Reconstruction debt"
DEBT_DOC = "docs/todos/reconstruction_debt.md"


# --- the tree ----------------------------------------------------------------------

_IF0 = re.compile(r"^[ \t]*#[ \t]*if[ \t]+0\b", re.MULTILINE)
_PP_OPEN = re.compile(r"^[ \t]*#[ \t]*if(?:n?def)?\b", re.MULTILINE)
_PP_ELSE = re.compile(r"^[ \t]*#[ \t]*(?:else|elif)\b", re.MULTILINE)
_PP_END = re.compile(r"^[ \t]*#[ \t]*endif\b", re.MULTILINE)
_PP_ANY = re.compile(r"^[ \t]*#[ \t]*(if(?:n?def)?|else|elif|endif)\b", re.MULTILINE)


def blank_if0(code: str) -> str:
    """Blank every `#if 0` region (to its #else/#elif or #endif), keeping
    newlines so offsets still give line numbers."""
    out = list(code)
    for start in _IF0.finditer(code):
        depth = 0
        end = len(code)
        for m in _PP_ANY.finditer(code, start.start()):
            word = m.group(1)
            if word.startswith("if"):
                depth += 1
            elif word == "endif":
                depth -= 1
                if depth == 0:
                    end = m.start()
                    break
            elif depth == 1:
                end = m.start()
                break
        for i in range(start.end(), end):
            if out[i] != "\n":
                out[i] = " "
    return "".join(out)


@dataclass
class Source:
    rel: str            # repository-relative posix path
    area: str           # game | <editor image key>
    raw: str            # the file as written
    code: str           # comments/literals stripped, #if 0 bodies blanked
    stripped: str       # comments/literals stripped, #if 0 bodies kept

    @property
    def cpp(self) -> bool:
        return Path(self.rel).suffix in CPP

    def line(self, offset: int) -> int:
        return self.code.count("\n", 0, offset) + 1

    def text(self, offset: int) -> str:
        start = self.code.rfind("\n", 0, offset) + 1
        end = self.code.find("\n", offset)
        return " ".join(self.code[start:end if end >= 0 else None].split())


def load_tree(root: Path | None = None) -> list[Source]:
    root = Path(root or REPO)
    from homm3.core import images
    out = []
    for top in ROOTS:
        base = root / top
        if not base.is_dir():
            continue
        for path in sorted(base.rglob("*")):
            if path.suffix not in EXTS or not path.is_file():
                continue
            raw = path.read_text(errors="ignore")
            stripped = board._strip(raw)
            area = images.owner(path, root)
            out.append(Source(path.relative_to(root).as_posix(), area, raw,
                              blank_if0(stripped), stripped))
    return out


# --- sites -------------------------------------------------------------------------

@dataclass(frozen=True)
class Site:
    rel: str
    line: int
    text: str
    kind: str = ""      # the row's sub-kind (detail column)
    evidence: str = ""  # an exact identifier verdict from its native-name census


def _sites(pattern: re.Pattern, *, field_: str = "code", kind="",
           cpp_only=False, headers_only=False, group=0, keep=None):
    def measure(tree):
        out = []
        for src in tree:
            if cpp_only and not src.cpp or headers_only and src.cpp:
                continue
            code = getattr(src, field_)
            for m in pattern.finditer(code):
                if keep is not None and not keep(src, m):
                    continue
                at = m.start(group)
                out.append(Site(src.rel, src.line(at), src.text(at),
                                kind(m) if callable(kind) else kind))
        return out
    return measure


def _union(*measures):
    def measure(tree):
        seen, out = set(), []
        for m in measures:
            for site in m(tree):
                key = (site.rel, site.line, site.kind)
                if key not in seen:
                    seen.add(key)
                    out.append(site)
        return sorted(out, key=lambda s: (s.rel, s.line))
    return measure


# casts: every written named cast (the board bans C-style casts at 0)
_NAMED_CAST = re.compile(r"\b(static|const|reinterpret|dynamic)_cast\s*<")

_CAST_TARGET = re.compile(r"\b(static|const|reinterpret|dynamic)_cast\s*<")
_NARROW = {"char", "signed char", "unsigned char", "short", "unsigned short", "short int",
           "BYTE", "WORD", "SHORT", "USHORT", "UCHAR", "CHAR", "u8", "u16", "i8", "i16",
           "uint8_t", "int8_t", "uint16_t", "int16_t"}
_UNSIGNED = {"unsigned", "unsigned int", "unsigned long", "DWORD", "UINT", "ULONG",
             "size_t", "u32", "uint32_t"}
_SIGNED = {"int", "long", "signed", "signed int", "signed long", "LONG", "INT", "i32",
           "int32_t", "__int64", "unsigned __int64"}
_FLOATING = {"float", "double", "long double"}


def _cast_kind(code: str, m, enums) -> str:
    """The family of a written cast, from its target type: static casts by
    target (enum, pointer/reference, narrowing, unsigned, int/long, floating,
    bool, void discard, class or typedef), the others by their keyword."""
    keyword = m.group(1)
    if keyword != "static":
        return keyword
    depth, i = 1, m.end()
    while i < len(code) and depth:
        depth += {"<": 1, ">": -1}.get(code[i], 0)
        i += 1
    target = " ".join(code[m.end():i - 1].replace("const ", " ").split())
    if target.endswith(("*", "&")):
        return "static pointer"
    base = target.split("::")[-1]
    if base in enums or target in enums:
        return "static enum"
    for kinds, label in ((_NARROW, "static narrowing"), (_UNSIGNED, "static unsigned"),
                         (_SIGNED, "static int/long"), (_FLOATING, "static floating")):
        if target in kinds:
            return label
    if target == "bool":
        return "static bool"
    if target == "void":
        return "static void"
    return "static class/typedef"


def _casts(tree):
    enums = frozenset(name for src in tree for name in board._ENUM_DECL.findall(src.code))
    out = []
    for src in tree:
        for m in _CAST_TARGET.finditer(src.code):
            out.append(Site(src.rel, src.line(m.start()), src.text(m.start()),
                            _cast_kind(src.code, m, enums)))
    return out


# unions: definitions, named or anonymous
_UNION = re.compile(r"\bunion\b(?:\s+[A-Za-z_]\w*)?\s*\{")

def _unions(tree):
    """Union definitions; a site's kind is its first member's name, so a
    review row (`unions:m_value`) can name one union of a header."""
    out = []
    for src in tree:
        for m in _UNION.finditer(src.code):
            body = src.code[m.end():m.end() + 400]
            first = re.search(r"([A-Za-z_]\w*)\s*(?:\[[^\]]*\]\s*)*(?::\s*\d+\s*)?;", body)
            out.append(Site(src.rel, src.line(m.start()), src.text(m.start()),
                            first.group(1) if first else ""))
    return out


# gotos and their labels
_GOTO = re.compile(r"\bgoto\s+([A-Za-z_]\w*)\s*;")
_ADDRESS_LABEL = re.compile(r"(?:^|_)(?:LAB|lab|loc|label|L|block)_?(?:0x)?[0-9A-Fa-f]{3,}$"
                            r"|0x[0-9A-Fa-f]+")

# placeholder and padding members: declarations of placeholder-named data
_MEMBER_NAME = (r"(?:_?m_(?:unknown|unk|pad|padding|field|reserved|gap|spare|unused)\w*"
                r"|_?m_[a-z]\w*Padding\w*"
                r"|(?:unknown|unk|pad|padding|field|gap)_?(?:0x)?[0-9A-Fa-f]+\w*"
                r"|[A-Za-z_]*[Rr]eserved(?:_?(?:0x)?[0-9A-Fa-f]+)?(?![\w])|_?[Uu]nknown\w*)")
_MEMBER_DECL = re.compile(
    r"(?<![\w.>:])(" + _MEMBER_NAME + r")(?:\s*\[[^\]\n]*\])*\s*(?::\s*\d+\s*)?[;,]")


def _member_kind(m) -> str:
    name = m.group(1).lstrip("_").lower()
    for kind in ("reserved", "pad", "gap", "spare", "unused", "field", "unknown", "unk"):
        if kind in name:
            return {"gap": "pad", "padding": "pad", "unk": "unknown"}.get(kind, kind)
    return "unknown"


_BODY_BEFORE = re.compile(r"(?:\)|\bconst|\belse|\bdo|\btry)\s*$")
_TYPE_BEFORE = re.compile(r"(?:\bclass|\bstruct|\bunion|\benum|\bnamespace)\b[^;{}()]*$")


def _body_spans(code: str) -> list[tuple[int, int]]:
    """Sorted (start, end) spans inside function bodies: brace blocks opened
    after `)`/`const`/a statement, not class, struct, enum or namespace
    bodies, and every block nested in one."""
    stack: list[tuple[int, bool]] = []
    spans = []
    for m in re.finditer(r"[{}]", code):
        if m.group() == "{":
            window = code[max(0, m.start() - 240):m.start()]
            body = bool(_BODY_BEFORE.search(window)) and not _TYPE_BEFORE.search(window)
            body = body or bool(stack and stack[-1][1])
            stack.append((m.start(), body))
        elif stack:
            at, body = stack.pop()
            if body and not (stack and stack[-1][1]):
                spans.append((at, m.start()))
    return sorted(spans)


def _in_function_body(src: Source, offset: int) -> bool:
    import bisect
    spans = src.__dict__.get("_spans")
    if spans is None:
        spans = src.__dict__["_spans"] = _body_spans(src.code)
    i = bisect.bisect_right(spans, (offset, float("inf"))) - 1
    return i >= 0 and spans[i][0] < offset <= spans[i][1]


def _declares(prefix: str) -> bool:
    """Whether the text before a name ends in a type spelling (a
    declaration) rather than an operator, call or member access."""
    p = prefix.rstrip()
    if not p or re.search(r"(?:>>|<<|->|\.|::|=|\(|,|\breturn|\bdelete|\bsizeof)$", p):
        return False
    if p.endswith("&") or p.endswith("*"):
        before = p.rstrip("&* \t")
        return bool(re.search(r"(?:[A-Za-z_]\w*|>)$", before))
    return bool(re.search(r"(?:[A-Za-z_]\w*|>|\])$", p))


def _placeholder_members(tree):
    out = []
    for src in tree:
        for m in _MEMBER_DECL.finditer(src.code):
            before = src.code[max(0, m.start() - 160):m.start()]
            # a declaration: a type spelling precedes the name on its line
            prefix = before.rsplit("\n", 1)[-1].rsplit(";", 1)[-1].rsplit("{", 1)[-1]
            if not _declares(prefix):
                continue
            kind = _member_kind(m)
            if _in_function_body(src, m.start()):
                # a local buffer for a file format's reserved bytes
                if kind != "reserved":
                    continue
                kind = "reserved local"
            out.append(Site(src.rel, src.line(m.start()), src.text(m.start()), kind))
    return out


# placeholder names (other than the members above): address-derived or
# unknown-role identifiers
_PLACEHOLDER_NAME = re.compile(
    r"\b(?!(?:" + _MEMBER_NAME + r")\b)"
    r"([A-Za-z_]\w*?(?:(?:^|_)(?:sub|fun|FUN|func|loc|LAB|DAT|dat|var|local|arg|param|field|data|unk)"
    r"_?(?:0x)?[0-9A-Fa-f]{3,}|_0x[0-9A-Fa-f]+)\w*"
    r"|\w*(?:[Uu]nknown|(?<![A-Za-z])unk|Unk)_?(?:0x)?[0-9A-Fa-f]*(?![\w])"
    r"|\w*_(?:ORDINAL|[Oo]rdinal)_?[0-9A-Fa-f]{2,}\w*)\b")


def _placeholder_names(tree):
    seen = {}
    for src in tree:
        for m in _PLACEHOLDER_NAME.finditer(src.code):
            name = m.group(1)
            if re.fullmatch(_MEMBER_NAME, name):
                continue
            seen.setdefault(name, Site(src.rel, src.line(m.start()), src.text(m.start()), name))
    return sorted(seen.values(), key=lambda s: (s.rel, s.line))


# Some original globals and external interfaces also carry the g_ prefix.
_PROJECT_GLOBAL = re.compile(r"\bg_[A-Za-z]\w*")


GLOBAL_NAMES = Path("config/reviews/global-names.tsv")


def _global_statuses(root: Path) -> dict[str, tuple[str, str]]:
    """Read each identifier's status and optional evidence for retaining it."""
    path = root / GLOBAL_NAMES
    if not path.is_file():
        return {}
    out = {}
    for line in path.read_text().splitlines():
        if not line or line.startswith("#"):
            continue
        fields = line.split("\t")
        if len(fields) >= 2 and fields[0] != "name":
            out[fields[0]] = fields[1], fields[3].strip() if len(fields) > 3 else ""
    return out


def _project_globals(tree, root: Path | None = None):
    statuses = _global_statuses(Path(root or REPO))
    seen = {}
    for src in tree:
        for m in _PROJECT_GLOBAL.finditer(src.code):
            name = m.group()
            if name not in seen:
                seen[name] = Site(src.rel, src.line(m.start()), src.text(m.start()),
                                  *statuses.get(name, ("not in census", "")))
    return sorted(seen.values(), key=lambda s: (s.rel, s.line))


# locals with slot-holder or generic names: the reuse census starts here
_GENERIC_LOCAL = re.compile(
    r"(?<![\w.>:])(?:[A-Za-z_][\w:<>]*[\s*&]+)"
    r"((?:temp|tmp|scratch|reused|spare|junk|dummy|unused)(?:[A-Z0-9_]\w*)?"
    r"|(?:value|val|var|local)\d+)\s*(?:=|;|\[|\()")


def _generic_locals(tree):
    out = []
    for src in tree:
        for m in _GENERIC_LOCAL.finditer(src.code):
            if _in_function_body(src, m.start(1)):
                out.append(Site(src.rel, src.line(m.start(1)), src.text(m.start(1)), m.group(1)))
    return out


# bare blocks: a `{` opening a statement block after `;`, `{` or `}`, whose
# own level holds a statement (aggregate initializers hold none)
_BLOCK_OPEN = re.compile(r"(?<=[;{}])\s*\{")


def _bare_blocks(tree):
    out = []
    for src in tree:
        code = src.code
        for m in _BLOCK_OPEN.finditer(code):
            at = m.end() - 1
            depth, i, statement = 1, at + 1, False
            while i < len(code) and depth:
                c = code[i]
                if c == "{":
                    depth += 1
                elif c == "}":
                    depth -= 1
                elif c == ";" and depth == 1:
                    statement = True
                i += 1
            if not statement:
                continue
            # skip a `{` that follows a preprocessor line or a `}` closing a
            # class/enum (`};` is caught by `;`), and file/namespace scope
            if not _in_function_body(src, at):
                continue
            # a lone `{` is named by its first statement line, so a review
            # row can keep one block of a file
            text, nxt = src.text(at), src.code.find("\n", at)
            while text == "{" and nxt >= 0:
                if src.text(nxt + 1):
                    text = "{ " + src.text(nxt + 1)
                nxt = src.code.find("\n", nxt + 1)
            out.append(Site(src.rel, src.line(at), text))
    return out


# `#if 0` regions and flagged levers (counted in the written text)
def _if0(tree):
    out = []
    for src in tree:
        for m in _IF0.finditer(src.stripped):
            raw_line = src.raw.splitlines()[src.stripped.count("\n", 0, m.start())]
            kind = "carcass" if "@carcass" in raw_line else "disabled"
            out.append(Site(src.rel, src.stripped.count("\n", 0, m.start()) + 1,
                            raw_line.strip(), kind))
    return out


_FLAGGED = re.compile(r"FLAGGED FOR CLEANUP")


def _flagged(tree):
    out = []
    for src in tree:
        for m in _FLAGGED.finditer(src.raw):
            line = src.raw.count("\n", 0, m.start()) + 1
            text = src.raw.splitlines()[line - 1].strip()
            # a pointer to another note ("the FLAGGED FOR CLEANUP note there")
            # is not a lever of its own
            if re.search(r"FLAGGED FOR CLEANUP\s+note\b", text):
                continue
            out.append(Site(src.rel, line, text))
    return out


# compiler expansions written as source (homm3 compgen-search, lane K)
_COMPGEN_KINDS = frozenset({
    ("new", "new+if-init"), ("new", "new+init"), ("new", "assign?:"),
    ("guard", "bit-guard"), ("ctor", "vfptr-store"), ("ctor", "memset-this"),
    ("ctor", "ctor-call-stmt"), ("conversion", "null-guarded-adjust"),
    ("conversion", "not-not"), ("conversion", "ftol"), ("eh", "state-local"),
    ("loop", "if-do-while"),
})


def _function_flagged(lines: list[str], first: int, last: int) -> bool:
    """A FLAGGED FOR CLEANUP note in the function (1-based first..last) or
    in the comment block directly above its first line."""
    start = first - 1
    while start > 0 and lines[start - 1].lstrip().startswith(("//", *CLAIM_LINE_PREFIXES)):
        start -= 1
    return any(_FLAGGED.search(x) for x in lines[start:last])


def _compiler_expansions(tree, root: Path):
    """compgen-search's compiler-shaped kinds over helper-search's trees;
    None when the trees are not extracted (`homm3 helper-search extract`)."""
    from homm3.analysis import compgen_search, helper_search
    functions = helper_search.load(root)
    if not functions:
        return None
    families = sorted({family for family, _kind in _COMPGEN_KINDS})
    raw = {src.rel: src.raw.splitlines() for src in tree}
    out, seen = [], set()
    for function, hit in compgen_search.scan(functions, families):
        if (hit.family, hit.kind) not in _COMPGEN_KINDS:
            continue
        lines = raw.get(function.file)
        if lines is None or _function_flagged(lines, function.line, function.end or function.line):
            continue
        key = (function.file, function.line, hit.family, hit.kind, hit.text)
        if key in seen:
            continue
        seen.add(key)
        out.append(Site(function.file, function.line, f"{function.name}: {hit.text}",
                        f"{hit.family}/{hit.kind}"))
    return out


# inline-budget devices
_INLINE_BUDGET = re.compile(
    r"\bHOMM3_RELEASE_VERIFY\s*\(|\b__forceinline\b"
    r"|#\s*pragma\s+(?:inline_depth|inline_recursion|auto_inline)\b")


def _inline_budget(tree):
    out = []
    for src in tree:
        if src.rel == "include/Game/va.h":
            continue        # the macro's own definition
        for m in _INLINE_BUDGET.finditer(src.code):
            if re.match(r"\s*#\s*define\b", src.text(m.start())):
                continue    # a compiler shim (the CodeWarrior prefix's spelling)
            word = m.group().split("(")[0].strip()
            kind = ("verify" if "VERIFY" in word else "forceinline" if "force" in word
                    else "pragma")
            out.append(Site(src.rel, src.line(m.start()), src.text(m.start()), kind))
    return out


# negative offsets, this-relative arithmetic, manual varargs
_NEGATIVE = re.compile(
    r"\[\s*-\s*(?:0[xX][0-9A-Fa-f]+|\d+)\s*\]"
    r"|reinterpret_cast\s*<[^<>]*\*\s*>\s*\([^()]*\)\s*-\s*(?:0[xX][0-9A-Fa-f]+|\d+)"
    r"|\bCONTAINING_RECORD\b|\bcontainer_of\b")
_THIS_ARITH = re.compile(
    r"(?:_cast\s*<[^<>]*\*\s*>\s*\(\s*this\s*\)|\bthis)\s*[-+]\s*(?:0[xX][0-9A-Fa-f]+|\d+|sizeof|offsetof)")
_VARARGS = re.compile(r"\bva_start\s*\(|\bva_arg\s*\(|&\s*[A-Za-z_]\w*\s*\)?\s*\+\s*1\b(?=[^;]*\bva_|)")
_VA_START = re.compile(r"\bva_start\s*\(")
_ADDR_PLUS = re.compile(r"\(\s*&\s*[A-Za-z_]\w*\s*\+\s*1\s*\)|&\s*[A-Za-z_]\w*\s*\+\s*1\b")


def _varargs(tree):
    out = []
    for src in tree:
        for pattern, kind in ((_VA_START, "va_start"), (_ADDR_PLUS, "address+1")):
            for m in pattern.finditer(src.code):
                text = src.text(m.start())
                if kind == "address+1" and "va" not in text and "..." not in text \
                        and "fmt" not in text.lower() and "format" not in text.lower():
                    continue
                out.append(Site(src.rel, src.line(m.start()), text, kind))
    return out


# dead declarations: a function name declared in a header and spelled
# nowhere else in the tree
_DECL = re.compile(
    r"^[ \t]*(?:(?:virtual|static|inline|explicit|friend|extern|__inline)\s+)*"
    r"(?!(?:return|delete|throw|if|while|for|switch|case|goto|new|else|do|typedef|using|operator)\b)"
    r"[A-Za-z_][\w:<>,]*(?:\s+[\w:<>,]+)*[\s*&]+(?:__\w+\s+)?([A-Za-z_]\w*)\s*\("
    r"[^;{}]*\)\s*(?:const\s*)?(?:=\s*0\s*)?;", re.MULTILINE)
_WORD = re.compile(r"[A-Za-z_]\w*")


def _dead_declarations(tree):
    from collections import Counter
    words = Counter()
    for src in tree:
        words.update(_WORD.findall(src.code))
    out = []
    for src in tree:
        if src.cpp:
            continue
        for m in _DECL.finditer(src.code):
            name = m.group(1)
            if words[name] == 1:
                out.append(Site(src.rel, src.line(m.start(1)), src.text(m.start(1)), name))
    return out


# int functions whose every return is 0/1 or a truth value
_INT_FUNC = re.compile(
    r"^[ \t]*(?:(?:static|inline|virtual|__inline|__forceinline|extern)\s+)*"
    r"(int|long|short|char|signed\s+char|unsigned\s+char|unsigned\s+int|unsigned|BYTE|INT|LONG)"
    r"\s+(?:__\w+\s+)?([A-Za-z_][\w:~]*)\s*\(", re.MULTILINE)
_RETURN = re.compile(r"\breturn\b([^;]*);")
_TRUTH_LITERAL = re.compile(r"^\(?\s*(?:0|1|TRUE|FALSE|true|false)\s*\)?$")
_TRUTH_OPERATOR = re.compile(r"==|!=|<=|>=|&&|\|\||^\s*!|(?<![<\-])<(?![<=])|(?<![>\-])>(?![>=])")
# A function template can take a multiword type (writeValue<unsigned char>).
# Its angle brackets do not compare operands. Preserve any outer comparison.
_TYPED_CALL = re.compile(r"\b([A-Za-z_]\w*)<\s*(?:(?:const|volatile|signed|unsigned|short|long)\s+)*"
                         r"[A-Za-z_]\w*(?:::\w+)*(?:\s*[*&])?\s*>\s*(?=\()")



def _matching(code: str, at: int, open_: str, close: str) -> int:
    depth = 0
    for i in range(at, len(code)):
        if code[i] == open_:
            depth += 1
        elif code[i] == close:
            depth -= 1
            if depth == 0:
                return i
    return -1


def _truth_valued(expression: str) -> bool | None:
    """True for 0/1/TRUE/FALSE/true/false; None for a comparison or logical
    expression (truth-valued, but not a literal); False otherwise."""
    e = _TYPED_CALL.sub(r"\1", expression.strip())
    if _TRUTH_LITERAL.match(e):
        return True
    if "?" in e or "<<" in e or ">>" in e or "->" in e and not _TRUTH_OPERATOR.search(e.replace("->", "")):
        return False
    if _TRUTH_OPERATOR.search(e.replace("->", "")):
        # a template argument or a cast is not a comparison
        if re.search(r"_cast\s*<|<\s*[A-Za-z_]\w*\s*>", e):
            return False
        return None
    return False


def _bool_returns(tree):
    out = []
    for src in tree:
        code = src.code
        for m in _INT_FUNC.finditer(code):
            close = _matching(code, m.end() - 1, "(", ")")
            if close < 0:
                continue
            after = code[close + 1:close + 200]
            body_at = re.match(r"\s*(?:const\s*)?\{", after)
            if not body_at:
                continue
            open_ = close + 1 + body_at.end() - 1
            end = _matching(code, open_, "{", "}")
            if end < 0:
                continue
            returns = [r.group(1) for r in _RETURN.finditer(code, open_, end)]
            if not returns:
                continue
            kinds = [_truth_valued(r) for r in returns]
            if any(k is False for k in kinds):
                continue
            literals = {r.strip().strip("()").strip() for r, k in zip(returns, kinds) if k}
            if not literals and len(returns) < 1:
                continue
            values = {"0" if v in ("0", "FALSE", "false") else "1" for v in literals}
            # two truth literals, or a truth-valued expression: the value set is {0, 1}
            if values == {"0", "1"} or any(k is None for k in kinds):
                out.append(Site(src.rel, src.line(m.start(2)), src.text(m.start(2)),
                                m.group(1).split()[-1]))
    return out


# Win32/DirectX/SDK macros and constants written by hand
_SDK_HAND = (
    ("LOWORD", re.compile(r"\b(?:w|l)Param\b\s*\)?\s*&\s*0[xX][Ff]{4}\b"
                          r"|_cast\s*<\s*(?:WORD|short|SHORT|unsigned short|USHORT)\s*>\s*\(\s*(?:w|l)Param\s*\)")),
    ("HIWORD", re.compile(r"\b(?:w|l)Param\b\s*\)?\s*>>\s*16\b"
                          r"|\(\s*(?:static_cast\s*<[^<>]+>\s*\(\s*)?(?:w|l)Param\s*\)?\s*>>\s*16")),
    ("MAKELONG", re.compile(r"<<\s*16\s*\)?\s*\|(?![|=])|\|\s*\(?\s*[\w.>\-]+\s*<<\s*16\b")),
    ("HRESULT_CODE", re.compile(r"\b\w*(?:[Ee]rr|hr|HR|[Rr]esult)\w*\s*&\s*0[xX][Ff]{4}\b")),
    ("HRESULT number", re.compile(r"\b0[xX](?:887[678]|8000[04]|8007|8004)[0-9A-Fa-f]{4}\b")),
    ("message number", re.compile(
        r"\b(?:Send|Post)(?:DlgItem)?Message[AW]?\s*\((?:[^,()]|\([^()]*\))*,\s*"
        r"(?:(?:[^,()]|\([^()]*\))*,\s*)??(?:0[xX][0-9A-Fa-f]+|[1-9]\d*)\s*,"
        r"|\b(?:msg|message|uMsg|nMsg|iMsg)\s*[=!]=\s*(?:0[xX][0-9A-Fa-f]+|[1-9]\d+)\b")),
    ("key number", re.compile(
        r"\b(?:nChar|vk\w*|virtualKey|wParam)\s*[=!]=\s*(?:0[xX][0-9A-Fa-f]+|[1-9]\d*)\b"
        r"|\bGet(?:Async)?KeyState\s*\(\s*(?:0[xX][0-9A-Fa-f]+|\d+)\s*\)")),
    ("menu number", re.compile(
        r"\b(?:Check|Enable|Delete|Remove)MenuItem\s*\((?:[^,;()]|\([^()]*\))*,\s*"
        r"(?:0[xX][0-9A-Fa-f]+|[1-9]\d*|(?:[^,;()]|\([^()]*\))*,\s*(?:0[xX][0-9A-Fa-f]+|\d+)\s*\))")),
    ("MessageBox flags", re.compile(
        r"\bMessageBox[AW]?\s*\((?:[^,;()]|\([^()]*\))*,(?:[^,;()]|\([^()]*\))*,"
        r"(?:(?:[^,;()]|\([^()]*\))*,)?\s*(?:0[xX][0-9A-Fa-f]+|[1-9]\d*)\s*\)")),
)


# MAKELONG shapes count only in a message argument's statement
_MESSAGE_CONTEXT = re.compile(r"\b(?:[wl]Param|[WL]PARAM|LRESULT|(?:Send|Post)\w*Message)\b")


def _sdk_by_hand(tree):
    out = []
    for src in tree:
        for kind, pattern in _SDK_HAND:
            for m in pattern.finditer(src.code):
                if kind == "MAKELONG":
                    start = max(src.code.rfind(";", 0, m.start()), src.code.rfind("{", 0, m.start()))
                    end = src.code.find(";", m.end())
                    if not _MESSAGE_CONTEXT.search(src.code[start + 1:end if end >= 0 else None]):
                        continue
                out.append(Site(src.rel, src.line(m.start()), src.text(m.start()), kind))
    return out


# MFC inline helpers written out by hand (the editors): an AFX*.INL member's
# body pasted into a caller (homm3.cleanliness.mfc_inline inventories the
# staged MFC headers and matches their bodies).
def _mfc_by_hand(tree, root: Path | None = None):
    from homm3.cleanliness import mfc_inline
    items = mfc_inline.inventory(Path(root or REPO).resolve())
    if not items:
        return None
    out = []
    for src in tree:
        if src.area == "game":
            continue
        for offset, _kind, member in mfc_inline.find_sites(src.code, items):
            out.append(Site(src.rel, src.line(offset), src.text(offset), member))
    return out


# per-TU compiler configuration that is a fitting device: units whose flag
# profile differs from its image family's base profile
def _profile_variants(_tree, root: Path | None = None):
    import tomllib
    root = Path(root or REPO)
    out = []
    for manifest in sorted((root / "config").glob("units*.toml")):
        data = tomllib.loads(manifest.read_text())
        flags = data.get("flags", {}) or {}
        profiles = {k: v for k, v in data.items() if isinstance(v, list) and k != "includes"}
        profiles.update(flags)
        units = data.get("unit", [])
        counts: dict[str, int] = {}
        for unit in units:
            counts[unit.get("flags", "")] = counts.get(unit.get("flags", ""), 0) + 1
        family_base: dict[str, str] = {}
        for name, n in sorted(counts.items(), key=lambda kv: -kv[1]):
            family = name.split("_")[0]
            family_base.setdefault(family, name)
        for unit in units:
            name = unit.get("flags", "")
            base = family_base.get(name.split("_")[0])
            if not base or name == base:
                continue
            extra = sorted(set(profiles.get(name, [])) - set(profiles.get(base, [])))
            missing = sorted(set(profiles.get(base, [])) - set(profiles.get(name, [])))
            # precompiled-header creation/use is the original project's setting
            if all(f.startswith(("/Yc", "/Yu")) for f in extra + missing):
                continue
            delta = " ".join(extra + [f"-{f}" for f in missing])
            out.append(Site(manifest.relative_to(root).as_posix(), 0,
                            f"{unit.get('unit')}: {name} ({delta})", name))
    return out


# --- rows read from other tools ----------------------------------------------------

def _literal_count(root: Path) -> tuple[int | None, str]:
    try:
        from homm3.analysis import constants
        index = constants.build_index(root, nh3api=constants.nh3api_root(None))
        files = constants.tree_files(root)
        rows = [r for r in constants.scan_literals(index, root, files, minimum=3)
                if r.score >= 2]
        load = getattr(constants, "load_reviewed", None)
        split = getattr(constants, "partition", None)
        if load and split:
            keeps, _errors = load(root / constants.REVIEWED)
            open_rows, kept, _stale = split(rows, keeps)
            return len(open_rows), f"{len(kept):,} kept by config/reviews/literals.tsv"
        return len(rows), ""
    except Exception as exc:     # the row reports the failure, never a zero
        return None, f"not measured: {exc}"


def _bool_literal_count(root: Path) -> tuple[int | None, str]:
    """`homm3 bool-literals` findings from its cache (build/bool-literals/):
    declarations bool natively and 0/1 literals meeting a bool."""
    from homm3.cleanliness import bool_literals
    if not (root / bool_literals.CACHE).is_dir():
        return None, "not measured: run `homm3 bool-literals`"
    try:
        findings, _decls, _overrides, sites, _rows = bool_literals.report(root, quiet=True)
    except Exception as exc:     # the row reports the failure, never a zero
        return None, f"not measured: {exc}"
    declare = sum(f["kind"] == "declare" for f in findings)
    review = sum(f["kind"] in ("declare-native", "declare-wide") for f in findings)
    return declare + len(sites), (f"{declare} declaration(s), {len(sites)} literal(s); "
                                  f"{review} kept for review (wider than a byte, or bool "
                                  f"only here)")


def _enum_pending(root: Path) -> tuple[int | None, str]:
    path = root / ENUM_LEDGER
    if not path.is_file():
        return None, "no ledger"
    decisions: dict[str, int] = {}
    for line in path.read_text().splitlines()[2:]:
        fields = line.split("\t")
        if len(fields) > 2:
            decisions[fields[2]] = decisions.get(fields[2], 0) + 1
    pending = decisions.pop("pending", 0)
    return pending, ", ".join(f"{n} {d}" for d, n in sorted(decisions.items()))


PARTLY_READ = "# partly read: "


def partly_read_units(root: Path) -> list[str]:
    """The units Clang left at an error in the run behind the snapshot. It
    prints no flow diagnostics after one, so they may hide findings."""
    path = root / WARNINGS
    if not path.is_file():
        return []
    return [unit for line in path.read_text().splitlines() if line.startswith(PARTLY_READ)
            for unit in line[len(PARTLY_READ):].split(", ")]


def warning_rows(root: Path) -> list[dict]:
    path = root / WARNINGS
    if not path.is_file():
        return []
    lines = [l for l in path.read_text().splitlines() if l and not l.startswith("#")]
    if not lines:
        return []
    header = lines[0].split("\t")
    return [dict(zip(header, l.split("\t"))) for l in lines[1:]]


WARNING_CLASSES = {
    "-Wuninitialized": "uninitialized",
    "-Wsometimes-uninitialized": "uninitialized",
    "-Wconditional-uninitialized": "uninitialized",
    "-Wunsequenced": "sequencing",
    "-Wimplicit-int-conversion": "width",
    "-Wshorten-64-to-32": "width",
    "-Wconstant-conversion": "width",
    "-Wsign-compare": "sign",
}
WARNING_FIELDS = ("class", "code", "path", "line", "message", "source", "verdict")


def refresh_warnings(root: Path, reports: list[Path]) -> tuple[int, int]:
    """Rewrite config/reviews/compiler-warnings.tsv from `homm3 warnings
    --compiler clang` reports (their diagnostics.json): the triage classes'
    project diagnostics, each keeping the verdict an earlier row gave the
    same path, code, message and source line. Units that stopped at an error
    are named in the head. Returns (rows, verdicts kept)."""
    old = {(r.get("path"), r.get("code"), r.get("message"), r.get("source")): r.get("verdict", "")
           for r in warning_rows(root)}
    found = {}
    partly = sorted({job["unit"] for report in reports
                     for job in json.loads((Path(report) / "jobs.json").read_text())
                     if job["compiler"] == "clang" and job["status"] != "complete"})
    for report in reports:
        for d in json.loads((Path(report) / "diagnostics.json").read_text()):
            cls = WARNING_CLASSES.get(d.get("code"))
            if (cls is None or d.get("compiler") != "clang"
                    or not str(d.get("origin", "")).startswith("project")):
                continue
            rel = Path(d["path"])
            if rel.is_absolute():
                try:
                    rel = rel.resolve().relative_to(root.resolve())
                except ValueError:
                    continue
            path = root / rel
            lines = path.read_text(errors="ignore").splitlines() if path.is_file() else []
            line = int(d.get("line") or 0)
            source = " ".join(lines[line - 1].split()) if 0 < line <= len(lines) else ""
            message = " ".join(str(d.get("message", "")).split()).replace("\t", " ")
            key = (rel.as_posix(), d["code"], message, source)
            found[key] = (cls, line)
    rows, kept = [], 0
    for (rel, code, message, source), (cls, line) in sorted(
            found.items(), key=lambda kv: (kv[0][0], kv[1][1], kv[0][1])):
        verdict = old.get((rel, code, message, source), "")
        kept += bool(verdict)
        rows.append("\t".join((cls, code, rel, str(line), message, source, verdict)))
    out = root / WARNINGS
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text("# homm3 debt --refresh-warnings REPORT...: clang triage classes; "
                   "an empty verdict is open\n"
                   + (PARTLY_READ + ", ".join(partly) + "\n" if partly else "")
                   + "\t".join(WARNING_FIELDS) + "\n"
                   + "".join(r + "\n" for r in rows))
    return len(rows), kept


def _warning_count(root: Path) -> tuple[int | None, int | None, str]:
    rows = warning_rows(root)
    if not rows:
        return None, None, "not triaged yet"
    open_rows = [r for r in rows if not r.get("verdict", "").strip()]
    kinds: dict[str, int] = {}
    for r in open_rows:
        kinds[r.get("class", "?")] = kinds.get(r.get("class", "?"), 0) + 1
    detail = [f"{n} {k}" for k, n in sorted(kinds.items())]
    partly = partly_read_units(root)
    if partly:
        detail.append(f"{len(partly)} unit(s) read only up to an error")
    return len(open_rows), len(rows), ", ".join(detail)


# --- reviews -----------------------------------------------------------------------

@dataclass(frozen=True)
class Review:
    line: int
    category: str
    file: str
    detail: str
    reason: str

    @property
    def deferred(self) -> bool:
        """A row recording why a site waits (its function is below MAX and
        belongs to the matching lanes): the site stays open."""
        return self.reason.lower().startswith("left to the matching lane")

    def keeps(self, site: Site) -> bool:
        _category, _, kind = self.category.partition(":")
        return ((not kind or fnmatchcase(site.kind, kind))
                and fnmatchcase(site.rel, self.file)
                and fnmatchcase(site.text, self.detail))


def load_reviews(root: Path) -> tuple[list[Review], list[str]]:
    path = root / REVIEWS
    rows, errors = [], []
    if not path.is_file():
        return rows, errors
    header = False
    for number, text in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
        if not text.strip() or text.startswith("#"):
            continue
        parts = text.split("\t")
        if not header:
            header = True
            if tuple(parts) != REVIEW_FIELDS:
                errors.append(f"{REVIEWS}:{number}: header must be " + "\t".join(REVIEW_FIELDS))
            continue
        if len(parts) != len(REVIEW_FIELDS) or not parts[3].strip():
            errors.append(f"{REVIEWS}:{number}: needs category, file, detail and a reason")
            continue
        rows.append(Review(number, *parts))
    return rows, errors


# --- the categories ----------------------------------------------------------------

@dataclass
class Category:
    key: str
    label: str
    record: str          # docs path (repository-relative)
    what: str            # the README description: what is open and how it closes
    measure: Callable | None = None      # tree -> [Site]
    lane: str = "D"      # the lane working it
    kinds: bool = True   # print the per-kind breakdown
    pending: str = ""    # why the row is not measured yet (shown as —)


CATEGORIES = (
    Category("casts", "Casts", "docs/cleanup/casts.md",
             "every written named cast, until it has a verdict (needed at an ABI "
             "boundary, or the real type replaces it)",
             _casts, lane="C2: enum, reinterpret; D: record"),
    Category("unions", "Unions", "docs/cleanup/unions.md",
             "union definitions; a member-resolution census per union, and no "
             "avoidable alternate views", _unions, kinds=False),
    Category("gotos", "gotos", "docs/reconstruction/goto-audit.md",
             "goto statements, each justified against retail's CFG; no "
             "address-derived labels",
             _sites(_GOTO, kind=lambda m: "address label" if _ADDRESS_LABEL.search(m.group(1))
                    else "goto"), lane="C2"),
    Category("members", "Placeholder and padding members", "docs/cleanup/members.md",
             "`m_unknown*`, `m_unk*`, `m_field*`, `m_pad*`, `m_*Padding`, `reserved*` declarations: "
             "name them from their readers or record why they are unused",
             _placeholder_members),
    Category("names", "Placeholder names", "docs/cleanup/naming-ownership.md",
             "other unknown-role, ordinal and address-derived identifiers (distinct names)",
             _placeholder_names, lane="C2", kinds=False),
    Category("globals", "Project-named globals", "docs/cleanup/naming-ownership.md",
             "distinct `g_` names: a Dreamcast/Loki spelling where a native reference "
             "proves one (docs/reference/original-names.tsv), else a recorded reason",
             _project_globals, lane="N"),
    Category("locals", "Reused and slot-holder locals", "docs/cleanup/locals.md",
             "locals with slot-holder or generic names (`temp*`, `tmp*`, `unused*`, "
             "`dummy*`, `value2`, ...): split a local reused for unrelated values, "
             "name a slot holder by its role",
             _generic_locals, kinds=False),
    Category("warnings", "Compiler warnings", "docs/cleanup/compiler-warnings.md",
             "clang uninitialized-read, sequencing, width and sign diagnostics "
             "without a triage verdict"),
    Category("profiles", "Per-TU compiler settings", "docs/cleanup/inline-configuration.md",
             "units on a flag profile other than their image family's base "
             "(excluding precompiled headers): an original build setting or a fitting device",
             _profile_variants),
    Category("bool-returns", "0/1 `int` functions", "docs/cleanup/boolean-types.md",
             "integer functions whose every return is 0/1 or a comparison: bool, "
             "enum or range candidates (native mangling decides interfaces)",
             _bool_returns),
    Category("bool-literals", "`bool` from native names", "docs/cleanup/bool-literals.md",
             "declarations a native decorated name types `bool` (Dreamcast `_N`, Loki `b`) "
             "and `0`/`1` meeting a `bool` (`homm3 bool-literals`, from its cache)"),
    Category("literals", "Undecided literals", "docs/cleanup/enums-constants.md",
             "bare literals `homm3 constants --literals` ranks (score >= 2) that "
             "are neither named nor kept", lane="C2"),
    Category("enums", "Equal-valued enums", "docs/cleanup/enum-census.md",
             "duplicate enum blocks without a reuse/retain decision "
             "(config/reviews/enum-reuse.tsv)", lane=""),
    Category("inline-budget", "Inline-budget devices", "docs/cleanup/inline-configuration.md",
             "`HOMM3_RELEASE_VERIFY`, `__forceinline` and inline pragmas: each "
             "a recovered invariant or a lever to remove", _inline_budget, lane="C2"),
    Category("mfc", "MFC inline bodies by hand", "docs/cleanup/mfc-inline-helpers.md",
             "AFX*.INL member bodies written out in the editors instead of "
             "`CWnd`/`CRect`/`CString`/`CButton` calls", _mfc_by_hand),
    Category("sdk", "SDK macros and constants by hand", "docs/cleanup/sdk-constants.md",
             "`LOWORD`/`HIWORD`/`MAKELONG`, `HRESULT_CODE`, `DDERR_*`/`DSERR_*`/`DPERR_*`, "
             "`WM_*`/`VK_*`/`MB_*` written as numbers", _sdk_by_hand),
    Category("bare-blocks", "Bare blocks", "docs/cleanup/control-flow.md",
             "`{ }` statement blocks with no control statement", _bare_blocks,
             lane="C2", kinds=False),
    Category("if0", "`#if 0` regions", "docs/cleanup/control-flow.md",
             "disabled source (carcass copies of library instantiations included)",
             _if0, lane="C2"),
    Category("flagged", "Flagged levers", "docs/cleanup/levers.md",
             "`FLAGGED FOR CLEANUP` levers accepted for an exact match",
             _flagged, lane="C2", kinds=False),
    Category("compgen", "Compiler expansions written as source",
             "docs/cleanup/compiler-expansions.md",
             "`homm3 compgen-search` sites of the compiler-shaped kinds (`new` + init, "
             "bit guards, vftable stores, `memset(this)`, constructor calls, null-guarded "
             "adjusts, `!!`, `_ftol`, EH state locals, `if`+`do`/`while`) outside functions "
             "with a FLAGGED FOR CLEANUP note: write the construct",
             _compiler_expansions, lane="K"),
    Category("negative-offsets", "Negative offsets", "docs/reconstruction/address-arithmetic-audit.md",
             "`[-N]` indexing, pointer steps back and container-of", _sites(_NEGATIVE),
             kinds=False),
    Category("this-arithmetic", "`this`-relative arithmetic",
             "docs/reconstruction/owner-pointer-audit.md",
             "pointer arithmetic on `this`", _sites(_THIS_ARITH), kinds=False),
    Category("varargs", "Manual varargs", "docs/cleanup/varargs.md",
             "`va_start` users and address-of-argument walks", _varargs),
    Category("dead-declarations", "Dead declarations", "docs/cleanup/naming-ownership.md",
             "functions declared in a header and spelled nowhere else",
             _dead_declarations, kinds=False),
)


@dataclass
class Row:
    category: Category
    open: int | None
    total: int | None
    detail: str
    sites: list = field(default_factory=list)
    kept: list = field(default_factory=list)
    deferred: dict = field(default_factory=dict)   # open sites with a deferral row


def _kinds(sites) -> str:
    counts: dict[str, int] = {}
    for s in sites:
        if s.kind:
            counts[s.kind] = counts.get(s.kind, 0) + 1
    return ", ".join(f"{n:,} {k}" for k, n in sorted(counts.items(), key=lambda kv: (-kv[1], kv[0])))


def _by_area(sites, tree) -> str:
    area = {s.rel: s.area for s in tree}
    counts: dict[str, int] = {}
    for s in sites:
        a = area.get(s.rel, "game")
        counts[a] = counts.get(a, 0) + 1
    return ", ".join(f"{k} {n:,}" for k, n in sorted(counts.items(), key=lambda kv: kv[0] != "game"))


def measure(root: Path | None = None, *, keys=None, literals: bool = True) -> list[Row]:
    root = Path(root or REPO)
    tree = load_tree(root)
    reviews, _errors = load_reviews(root)
    rows = []
    for cat in CATEGORIES:
        if keys and cat.key not in keys:
            continue
        if cat.pending:
            rows.append(Row(cat, None, None, f"not measured: {cat.pending}"))
            continue
        if cat.key == "literals":
            if not literals:
                rows.append(Row(cat, None, None, "not measured (--no-literals)"))
                continue
            n, detail = _literal_count(root)
            rows.append(Row(cat, n, None, detail))
            continue
        if cat.key == "bool-literals":
            n, detail = _bool_literal_count(root)
            rows.append(Row(cat, n, None, detail))
            continue
        if cat.key == "enums":
            n, detail = _enum_pending(root)
            rows.append(Row(cat, n, None, detail))
            continue
        if cat.key == "warnings":
            n, total, detail = _warning_count(root)
            rows.append(Row(cat, n, total, detail))
            continue
        sites = (_profile_variants(tree, root) if cat.key == "profiles"
                 else _project_globals(tree, root) if cat.key == "globals"
                 else _mfc_by_hand(tree, root) if cat.key == "mfc"
                 else _compiler_expansions(tree, root) if cat.key == "compgen"
                 else cat.measure(tree))
        if sites is None:
            why = ("the helper-search trees are not extracted (`homm3 helper-search extract`)"
                   if cat.key == "compgen" else "the MFC headers are not staged")
            rows.append(Row(cat, None, None, f"not measured: {why}"))
            continue
        own = [r for r in reviews if r.category.partition(":")[0] == cat.key]
        open_sites, kept, deferred = [], [], {}
        for s in sites:
            row = next((r for r in own if r.keeps(s)), None)
            if row is None and s.evidence:
                row = Review(0, cat.key, s.rel, s.text, s.evidence)
            if row is not None and row.deferred:
                deferred[s] = row
                kept.append((s, row))
                open_sites.append(s)
            elif row is None:
                open_sites.append(s)
            else:
                kept.append((s, row))
        parts = [p for p in ((_kinds(open_sites) if cat.kinds else ""),
                             (_by_area(open_sites, tree) if cat.key != "profiles" else ""),
                             (f"{len(deferred)} left to the matching lanes" if deferred else ""))
                 if p]
        rows.append(Row(cat, len(open_sites), len(sites), "; ".join(parts), open_sites, kept,
                        deferred))
    return rows


def stale_reviews(root: Path | None = None) -> list[Review]:
    root = Path(root or REPO)
    rows = {r.category.key: r for r in measure(root, literals=False)}
    reviews, _ = load_reviews(root)
    used = {review.line for row in rows.values() for _s, review in row.kept}
    return [r for r in reviews if r.line not in used]


# --- rendering ---------------------------------------------------------------------

def _count(row: Row) -> str:
    if row.open is None:
        return "—"
    if row.total is not None and row.total != row.open:
        return f"{row.open:,} / {row.total:,}"
    return f"{row.open:,}"


def readme_section(rows: list[Row] | None = None, link_from: str = "") -> list[str]:
    """The checklist block; `link_from` (a repo-relative file) makes the
    record links relative to that file."""
    rows = measure() if rows is None else rows
    lines = [README_START, "",
             "Source constructs a reconstruction introduces and the original "
             "probably did not have, one line per category: open sites (open / "
             "measured where some have a recorded verdict), over `src/` and "
             "`include/`. A count is a review input, not a defect total. "
             "`homm3 debt` measures it (`--sites KEY` lists the sites).", ""]
    table = [["", "Category", "Open", "Lane", "What closes it", "Record"]]
    for row in rows:
        mark = "x" if row.open == 0 else " "
        link = os.path.relpath(row.category.record, os.path.dirname(link_from)) \
            if link_from else row.category.record
        record = f"[{Path(row.category.record).stem}]({link})"
        table.append([f"[{mark}]", row.category.label, _count(row), row.category.lane or "—",
                      row.category.what, record])
    lines += [_table_line(table[0]), "| --- | --- | ---: | --- | --- | --- |"]
    lines += [_table_line(r) for r in table[1:]]
    lines += ["", README_END]
    return lines


_SECTION: dict = {}


def cached_readme_section() -> list[str]:
    """The DEBT_DOC checklist measured once per process: every writer of one
    run (build, status update) renders the same rows."""
    if "block" not in _SECTION:
        _SECTION["block"] = readme_section(link_from=DEBT_DOC)
    return _SECTION["block"]


def write_doc(block: list[str], root: Path | None = None) -> bool:
    """Splice `block` into DEBT_DOC; True when the file changed."""
    path = (root or REPO) / DEBT_DOC
    text = path.read_text()
    new = splice_readme(text, block)
    if new != text:
        path.write_text(new)
    return new != text


def strip_readme(text: str) -> str:
    """Drop the checklist section (heading, sentinels and body) from a README."""
    if README_START not in text or README_END not in text:
        return text
    head, rest = text.split(README_START, 1)
    _old, tail = rest.split(README_END, 1)
    if head.rstrip().endswith(README_HEADING):
        head = head.rstrip()[: -len(README_HEADING)]
    return head.rstrip("\n") + "\n\n" + tail.lstrip("\n")


def _table_line(cells) -> str:
    return "| " + " | ".join(cells) + " |"


def splice_readme(text: str, block: list[str]) -> str:
    """Put `block` between the debt sentinels; add the section (heading and
    sentinels) before `## Branches` (else at the end) when it is absent."""
    body = "\n".join(block)
    if README_START in text and README_END in text:
        head, rest = text.split(README_START, 1)
        _old, tail = rest.split(README_END, 1)
        return head + body + tail
    section = f"{README_HEADING}\n\n{body}\n\n"
    anchor = "\n## Branches"
    if anchor in text:
        head, tail = text.split(anchor, 1)
        return head + "\n" + section.rstrip("\n") + "\n" + anchor + tail
    return text.rstrip("\n") + "\n\n" + section


# --- CLI ---------------------------------------------------------------------------

def main(argv=None) -> int:
    parser = argparse.ArgumentParser(prog="homm3 debt", description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--sites", nargs="+", metavar="KEY", help="list open sites")
    parser.add_argument("--kept", nargs="+", metavar="KEY", help="list kept sites")
    parser.add_argument("--stale", action="store_true", help="review rows that keep nothing")
    parser.add_argument("--json", action="store_true")
    parser.add_argument("--refresh-warnings", nargs="+", metavar="REPORT",
                        help="rewrite config/reviews/compiler-warnings.tsv from "
                             "`homm3 warnings --compiler clang` report directories")
    parser.add_argument("--readme", action="store_true", help="print the README section")
    parser.add_argument("--write-readme", action="store_true",
                        help="splice the checklist into docs/todos/reconstruction_debt.md")
    parser.add_argument("--no-literals", action="store_true",
                        help="skip the literal scan (the slowest row)")
    args = parser.parse_args(argv)
    keys = set(args.sites or []) | set(args.kept or []) or None
    if keys:
        unknown = keys - {c.key for c in CATEGORIES}
        if unknown:
            parser.error(f"unknown category {sorted(unknown)}; keys: "
                         + " ".join(c.key for c in CATEGORIES))
    if args.refresh_warnings:
        n, kept = refresh_warnings(REPO, [Path(r) for r in args.refresh_warnings])
        print(f"{WARNINGS}: {n} diagnostics, {kept} with a kept verdict")
        return 0
    if args.stale:
        for r in stale_reviews():
            print(f"{REVIEWS}:{r.line}: {r.category}\t{r.file}\t{r.detail}")
        return 0
    rows = measure(keys=keys, literals=not args.no_literals)
    if args.sites or args.kept:
        for row in rows:
            if args.sites and row.category.key in args.sites:
                for s in row.sites:
                    print(f"{s.rel}:{s.line}: [{s.kind}] {s.text}" if s.kind
                          else f"{s.rel}:{s.line}: {s.text}")
                    if s in row.deferred:
                        print(f"    {row.deferred[s].reason}")
            if args.kept and row.category.key in args.kept:
                for s, review in row.kept:
                    print(f"{s.rel}:{s.line}: {s.text}\n    kept: {review.reason}")
        return 0
    if args.readme:
        print("\n".join(readme_section(rows, link_from=DEBT_DOC)))
        return 0
    if args.write_readme:
        changed = write_doc(readme_section(rows, link_from=DEBT_DOC))
        print(f"{DEBT_DOC} checklist {'refreshed' if changed else 'unchanged'}")
        return 0
    if args.json:
        json.dump([{"key": r.category.key, "label": r.category.label, "lane": r.category.lane,
                    "open": r.open, "total": r.total, "detail": r.detail,
                    "record": r.category.record} for r in rows], sys.stdout, indent=1)
        print()
        return 0
    width = max(len(r.category.label) for r in rows)
    for row in rows:
        lane = f" [{row.category.lane}]" if row.category.lane else ""
        print(f"{row.category.label:<{width}}  {_count(row):>13}  "
              f"{row.category.key}{lane}  {row.detail}")
    return 0


if __name__ == "__main__":
    sys.exit(main())

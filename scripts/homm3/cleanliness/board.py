#!/usr/bin/env python3
"""homm3.cleanliness.board - the source-quality scoreboard + down-only ratchet.

The gruntz board ported at today's size: metrics counted over src/ +
include/ with comments and string/char literals stripped first (so the
extensive `//` annotations and literals never inflate a count), committed
floors in config/cleanliness/baseline.tsv, and a RATCHET rule - a metric
may only go DOWN. `homm3 build` dies when a ratcheted metric rises above
its floor, and rolls floors with min(count, floor) so a regression stays
visible instead of being blessed. `board --update` is the one deliberate
way to move a floor - lower by fixing the tree, higher only as an
explicit, reviewed act.

Every pinned image has its own board (docs/tooling/images.md). The game's
counts every file outside the editors' trees (the shared sources the
editors also compile included); an editor's (`homm3 --image KEY build`,
`HOMM3_IMAGE=KEY python -m homm3.cleanliness.board`) counts only its own
src/<sources>/ and include/<sources>/ against
config/cleanliness/baseline.<KEY>.tsv, while the enum, macro and
local-class registries see what that image compiles (the game's trees
plus its own). The rules and the banned rows are the
same for every image.

The rows (ratcheted unless noted; floors start at the tree's current counts):

  C-style casts       BANNED at floor 0 (gruntz cast-metric-policy):
                      every cast is a named C++ cast. Shapes:
                      numeric/builtin casts, pointer casts, casts applied
                      to `this`. Known gap (accepted, as in gruntz): a
                      value cast to a bare class/enum name `(eHero)x` is
                      regex-indistinguishable from parenthesized
                      expressions - caught in review.
  reinterpret_casts   named-cast DEBT, ratcheted down: each one is often
                      the only lexical evidence of an integer carrier or
                      a mis-modeled member view. static_cast is free.
  volatile qualifiers BANNED at floor 0. `volatile` is not an admissible
                      way to home a temporary, perturb VC6's register
                      allocator, retain a dead store, or spend an inline
                      budget. Recover the real helper/type/lifetime first;
                      an inline-depth probe may diagnose an over-expansion,
                      but it must not be retained. A Dreamcast line gap plus
                      a meaningful release-elided invariant may use
                      HOMM3_RELEASE_VERIFY; a gap by itself is not proof.
                      The one admission is a reviewed row of
                      config/cleanliness/volatile_allowlist.tsv (image,
                      file, declaration, evidence) for a qualifier retail
                      proves twice: semantically (another thread or a
                      modal loop really shares the object) and in codegen
                      (retail keeps instructions or an order VC6 does not
                      emit for the non-volatile object, shown by compiling
                      both). Admitted sites leave the row and are reported
                      on `admitted volatile qualifiers`; a row that admits
                      no site fails the gate. A score gain is not evidence.
  inline-gate         BANNED at floor 0. `INLINE_GATE(...)` is a no-op marker
  artifacts           invented by the decompilation, not original source.
  inline-depth pins   source-false compiler-steering debt. Local experiments
                      are useful, but committed pins only ratchet down while
                      the natural declaration/TU/compiler state is recovered.
  end-position inserts  insert(end(), ...) sites to review for a recovered
                      push_back or other container helper. Count bulk/range
                      inserts too; the census does not prove they are wrong.
  std internal references  authored std::_ names, including explicit library
                      specializations. Restore the public/source helper in
                      callers; retained library definitions need review.
  cpp extern decls    a declaration re-spelled in a consumer .cpp instead
                      of living in its OWNER's header. Fix: declare once
                      in the owner header and #include it. Not counted: an
                      object the same .cpp defines at file scope with an
                      initializer. That file is the owner, and the
                      declaration is its forward reference to a table
                      defined after the objects it points at (retail's
                      g_rmgTerrainRules, whose element type lives in
                      rmg_terrain.cpp's anonymous namespace).
  .cpp-local views    an unproven/duplicate class definition in a .cpp.
                      A unique class whose CodeView methods originate only
                      in that .cpp is a legitimate source-local class; so
                      is an editor image's anonymous-namespace class whose
                      RTTI type descriptor spells that file as its scope
                      (`Name@?%C:\\Dev\\...\\File.cpp<n>`, the image's
                      vtables.tsv).
                      A type such a class declares as a direct
                      member stays with it, as its member enums do: the
                      owner's proof covers `Owner::Nested`, which has no
                      procedure of its own to prove it when it is plain
                      data (TNormalTerrainTypeTraits::TTileProps).
  .cpp-local enums    the enum twin: a cross-TU domain stranded in a .cpp
                      gets re-declared by the next TU that needs it. Member
                      enums stay with their proven source-local class.
  casts to enum types static_cast<E>(...) where E is any enum declared in
                      the tree. An enum-to-enum cast (and its lexically
                      indistinguishable int-to-enum sibling) usually
                      means two mis-modeled domains. A single cast on a line
                      may carry the narrow
                      `HOMM3_ENUM_CAST_REVISION_BOUNDARY` admission when a
                      retail-only ordinal must cross a DC-proven enum ABI;
                      every ordinary cast remains ratcheted at zero.
  magic case labels   a `case <number>:` is an un-named member of some
                      domain. Fix: declare the enum, case on enumerators.
                      A range check is exempt: one contiguous run of
                      numeric labels falling through to a lone `break;`
                      before `default:` bounds a number, it names nothing.
  unnamed domain      `x == 0x36` - the comparison twin of magic case
  compares            labels. `== 0`/`== 1` are exempt (null/bool tests),
                      and so is arithmetic: a loop counter against its
                      own `for` bound, a running `+=` sum against its
                      expected total.
  view preprocessors  per-TU reconstruction scaffolds whose directive
                      identifier ends in `_VIEW`. Recovered declarations,
                      helpers, layouts and source order become canonical;
                      this debt ratchets to zero and may never rise.
  per-TU              the same scaffold under any other suffix: an
  preprocessor        object-like `#define HOMM3_X` at the top of a .cpp
  scaffolds           paired with `#if defined(HOMM3_X)` / `#ifdef` forks
                      around declarations, fields, helpers, enums,
                      layouts, friends or inline-ness so only chosen TUs
                      see a recovered fact. The rule, precisely: any
                      identifier `HOMM3_[A-Z0-9_]+` inside an #if /
                      #ifdef / #ifndef / #elif / #define / #undef logical
                      directive, EXCEPT include guards (`..._H`),
                      function-like macro names (any `#define NAME(`
                      anywhere in the tree, so a use of
                      HOMM3_MAKE_DPLAY_ERROR inside a DPERR_* constant is
                      not a scaffold) and whatever include/Game/va.h defines
                      (the annotation/verify machinery). The one target
                      selector `HOMM3_TARGET_MAC` is exempt only in
                      conditionals: the Mac compiler command line defines it,
                      while a source-local #define or
                      #undef remains a counted scaffold. Ratchets to zero.
                      Sanctioned feature switches (below) are likewise
                      exempt only in conditionals.
  sanctioned feature  NOT ratcheted; reported on its own row. A reviewed,
  switches            user-approved opt-in build flag that selects
                      deliberate non-retail behavior for the whole build
                      (never a per-TU view of a recovered fact). Matching
                      builds leave it undefined, so the retail arm is the
                      one compiled and scored. The only member is
                      HOMM3_RMG_HOTFIX (defined, non-crashing alternatives
                      to retail RMG undefined behavior; see
                      docs/reference/rmg-undefined-behavior.md). Its
                      conditional sites are counted so the surface stays
                      visible; a source #define/#undef of it is still a
                      per-TU scaffold, and any other HOMM3_ name in the
                      same directive still counts there. Admitting another
                      switch is a reviewed edit of
                      _SANCTIONED_FEATURE_SWITCHES.
  sanctioned feature  NOT ratcheted; the .cpp-local views twin. A class
  local classes       compiled only in a sanctioned switch's own arm
                      (`#if defined(X)`/`#ifdef X`, or the #else of
                      `#if !defined(X)`/`#ifndef X`) has no retail or
                      CodeView owner to restore, so it is reported here
                      instead. Compound conditions and #elif arms remain
                      ordinary .cpp-local views.

Every invocation self-tests first: each metric's embedded positive
samples must be detected and its negatives must count zero, so the gate
proves it can still fail before it judges the tree.
"""
from __future__ import annotations

import re
import sys
from pathlib import Path

from homm3.core import common, images

REPO = common.HOMM3_DIR
ROOTS = ("src", "include")
EXTS = {".c", ".cpp", ".cc", ".cxx", ".h", ".hpp", ".inl"}
_CPP = {".c", ".cpp", ".cc", ".cxx"}
BASELINE = REPO / "config/cleanliness/baseline.tsv"

_BLOCK = re.compile(r"/\*.*?\*/", re.DOTALL)
_LINE = re.compile(r"//[^\n]*")
_STR = re.compile(r'"(?:\\.|[^"\\\n])*"')
# Char literals must CLOSE within a few chars: the carcass is full of MSVC
# backtick names (`scalar deleting destructor'(unsigned __flags)) whose
# lone apostrophe must not swallow the rest of the line (the labels.py
# masker lesson).
_CHR = re.compile(r"'(?:\\.|[^'\\\n]){1,4}'")
_ENUM_CAST_REVISION_MARKER = "HOMM3_ENUM_CAST_REVISION_BOUNDARY"
_ENUM_CAST_REVISION_COMMENT = re.compile(
    r"/\*\s*" + _ENUM_CAST_REVISION_MARKER + r"\s*\*/")


def _strip(text: str) -> str:
    # Preserve the one auditable enum-cast admission token while stripping
    # every other comment.  The enum scanner below accepts it only when the
    # source line contains exactly one enum cast, so it cannot blanket-waive a
    # line containing several unrelated domain conversions.
    text = _ENUM_CAST_REVISION_COMMENT.sub(
        " " + _ENUM_CAST_REVISION_MARKER + " ", text)
    text = _BLOCK.sub(" ", text)
    text = _LINE.sub("", text)
    text = _STR.sub(" ", text)
    text = _CHR.sub(" ", text)
    return text


# --- C-style cast detectors -------------------------------------------------------
# The lookbehind (?<![\w>)]) excludes call/decl parens (`foo(int)`,
# `sizeof(char*)`) and the second link of a cast chain (same fidelity as
# gruntz). The lookahead requires an expression to FOLLOW, excluding
# parameter lists (`void f(int);`) and grouping parens.
_EXPR_START = r"(?=[\w(&*~!'\"-])"
_NUMERIC_CAST = re.compile(
    r"(?<![\w>)])\(\s*(?:const\s+|unsigned\s+|signed\s+)*"
    r"(?:int|char|short|long|float|double|void|bool|size_t|__int64"
    r"|BYTE|WORD|DWORD)"
    r"(?:\s+(?:int|char|long|double))*\s*\)\s*" + _EXPR_START)
_PTR_CAST = re.compile(
    r"(?<![\w>)])\(\s*(?:const\s+|unsigned\s+|signed\s+)*"
    r"[A-Za-z_]\w*(?:::\w+)*(?:\s*<[^()<>;]*>)?(?:\s+const)?"
    r"\s*\*+\s*(?:const\s*)?\)\s*" + _EXPR_START)
_THIS_CAST = re.compile(r"\)\s*this\b")


def _ends_control_condition(code: str, closing: int) -> bool:
    """Distinguish ``if (...) this->call()`` from ``(Type)this``.

    Input has already had comments and literals stripped. Balance nested
    parentheses so casts inside a condition still count independently.
    """
    depth = 1
    for opening in range(closing - 1, -1, -1):
        if code[opening] == ")":
            depth += 1
        elif code[opening] == "(":
            depth -= 1
            if depth == 0:
                return bool(re.search(r"\b(?:if|while|for|switch)\s*$",
                                      code[:opening]))
    return False


def _c_cast_sites(code: str, _ctx) -> list:
    out = {}
    for pattern in (_NUMERIC_CAST, _PTR_CAST, _THIS_CAST):
        for m in pattern.finditer(code):
            if pattern is _THIS_CAST and _ends_control_condition(code, m.start()):
                continue
            out[m.start()] = None
    return sorted(out)


def _regex_sites(pattern):
    return lambda code, _ctx: [m.start() for m in pattern.finditer(code)]


# --- the other ratcheted shapes (gruntz spellings) --------------------------------
_REINTERPRET = re.compile(r"\breinterpret_cast\s*<")
_VOLATILE = re.compile(r"\bvolatile\b")
# _strip replaces the language-linkage string with spaces, leaving
# `extern   {`; declarations inside that block belong to its linkage scope.
_CPP_EXTERN = re.compile(r'^[ \t]*extern\b(?![ \t]*\{)', re.MULTILINE)
# The object an extern declaration names: the last identifier before its
# optional array bounds and the terminating semicolon. Functions end in `)`
# and never match, so a re-declared prototype is always counted.
_CPP_EXTERN_OBJECT = re.compile(r"(\w+)\s*(?:\[[^\]]*\]\s*)*;")
# struct/class DEFINITION (name then body brace, optional base clause) -
# not forward decls, not elaborated uses (`class TBar* p;`).
_CPP_LOCAL_DEF = re.compile(
    r"\b(?:struct|class)\s+(?P<name>\w+(?:::\w+)*)\b(?:\s+final)?\s*(?::[^;{]*)?\{")
_CPP_LOCAL_ENUM = re.compile(
    r"\b(?:typedef\s+)?enum\b\s*\w*\s*\{")

def _cpp_extern_sites(code: str, _ctx) -> list:
    """An owner's forward declaration is not a consumer re-declaration.

    A .cpp that declares an object `extern` and then defines it at file
    scope with an initializer (`name[...] = ...`) owns that object: the
    declaration only lets earlier functions name a table whose definition
    follows its initializers' operands. No header can own it when its type
    is private to the file. Everything else still counts.
    """
    out = []
    for match in _CPP_EXTERN.finditer(code):
        end = code.find(";", match.end())
        # `extern const T name[...] = {...};` is itself the definition: the
        # keyword only gives a const object external linkage.
        if end >= 0 and "=" in code[match.end():end]:
            continue
        declared = _CPP_EXTERN_OBJECT.search(code, match.end(), end + 1) if end >= 0 else None
        if declared and re.search(
                r"^(?!extern\b)\w[^;{}()=\n]*\b" + re.escape(declared.group(1))
                + r"\s*(?:\[[^\]]*\]\s*)*=", code, re.MULTILINE):
            continue
        out.append(match.start())
    return out


def _cpp_local_view_sites(code: str, ctx) -> list:
    """A source-proven local class is not a per-TU reconstruction view, and
    neither is a type it declares as a direct member (the twin of the
    member-enum rule below).

    Only direct members qualify: a class in a method body, in another nested
    class, or after the closing class brace is still checked.
    """
    allowed = ctx.get("dc_local_classes", frozenset()) if isinstance(ctx, dict) else frozenset()
    feature_only = _feature_arm_spans(code)
    classes = {match.end() - 1: match for match in _CPP_LOCAL_DEF.finditer(code)}
    out = []
    stack = []  # one entry per open brace: the body of a proven local class?
    for brace in re.finditer(r"[{}]", code):
        if brace.group() == "}":
            if stack:
                stack.pop()
            continue
        match = classes.get(brace.start())
        proven = (match is not None
                  and match.group('name').rsplit('::', 1)[-1] in allowed)
        member = bool(stack) and stack[-1]
        if (match is not None and not proven and not member
                and not _within(match.start(), feature_only)):
            out.append(match.start())
        stack.append(proven)
    return out


def _feature_local_class_sites(code: str, _ctx) -> list:
    """A class that exists only in a sanctioned feature arm has no retail or
    CodeView owner to restore; report it instead of ratcheting it."""
    feature_only = _feature_arm_spans(code)
    return [match.start() for match in _CPP_LOCAL_DEF.finditer(code)
            if _within(match.start(), feature_only)]


def _within(offset: int, spans) -> bool:
    return any(start <= offset < end for start, end in spans)


def _feature_arm_spans(code: str) -> list:
    """[start, end) spans compiled ONLY when a sanctioned feature switch is
    defined: the `#if defined(X)` / `#ifdef X` arm, or the `#else` arm of
    `#if !defined(X)` / `#ifndef X`. Any compound condition, and every
    `#elif` arm, stays ordinary source."""
    spans = []
    stack = []  # [polarity, open hotfix-arm start or None]
    for directive in _PP_LOGICAL.finditer(code):
        text = " ".join(directive.group().replace("\\\n", " ").split())
        keyword = re.match(r"#\s*(\w+)", text)
        keyword = keyword.group(1) if keyword else ""
        if keyword in ("if", "ifdef", "ifndef"):
            polarity = _feature_polarity(text)
            stack.append([polarity, directive.end() if polarity == 1 else None])
        elif not stack:
            continue
        elif keyword in ("elif", "else", "endif"):
            frame = stack[-1]
            if frame[1] is not None:
                spans.append((frame[1], directive.start()))
                frame[1] = None
            if keyword == "else" and frame[0] == -1:
                frame[1] = directive.end()
            if keyword == "elif":
                frame[0] = None
            if keyword == "endif":
                stack.pop()
    return spans


def _feature_polarity(text: str):
    for name in _SANCTIONED_FEATURE_SWITCHES:
        quoted = re.escape(name)
        if re.fullmatch(r"#\s*(?:ifdef\s+" + quoted + r"|if\s+defined\s*\(?\s*"
                        + quoted + r"\s*\)?)", text):
            return 1
        if re.fullmatch(r"#\s*(?:ifndef\s+" + quoted + r"|if\s+!\s*defined\s*\(?\s*"
                        + quoted + r"\s*\)?)", text):
            return -1
    return None


def _cpp_local_enum_sites(code: str, ctx) -> list:
    """Keep member domains with a unique, CodeView-proven local class.

    Only direct class members qualify: an enum in a method body, another
    nested class, or after the closing class brace is still checked.
    """
    allowed = ctx.get("dc_local_classes", frozenset())
    classes = {}
    for match in _CPP_LOCAL_DEF.finditer(code):
        name = match.group('name').rsplit('::', 1)[-1]
        classes[match.end() - 1] = name in allowed
    enums = {match.start(): match for match in _CPP_LOCAL_ENUM.finditer(code)}
    out = []
    stack = []
    for token in re.finditer(r"[{}]|\b(?:typedef\s+)?enum\b\s*\w*\s*(?=\{)", code):
        if token.group() == "{":
            stack.append(classes.get(token.start(), False))
        elif token.group() == "}":
            if stack:
                stack.pop()
        elif token.start() in enums and (not stack or not stack[-1]):
            out.append(token.start())
    return out


_RTTI_ANONYMOUS_CLASS = re.compile(r"^([A-Za-z_]\w*)@\?%.*\\([^\\]+\.cpp)\d+$")


def _image_rtti_private_origins(image: str | None) -> dict:
    """{class: {source file}} for an editor image's anonymous-namespace
    classes: an RTTI type descriptor spells the scope's source path
    (`TTerrainPlacementMapAdapter@?%C:\\Dev\\Heroes 3 Exp 2\\Editor\\
    MapSpecsGeneralPage.cpp2959323531`). Only direct classes of the scope;
    a file name is compared without spaces (`Map Editor.cpp` is the unit
    MapEditor)."""
    if _image(image) == images.DEFAULT_IMAGE:
        return {}
    table = REPO / "config/retail" / _image(image) / "vtables.tsv"
    origins = {}
    if not table.is_file():
        return origins
    for line in table.read_text(errors="ignore").splitlines():
        fields = line.split("\t")
        if len(fields) < 3 or line.startswith("#"):
            continue
        match = _RTTI_ANONYMOUS_CLASS.match(fields[2])
        if match:
            origins.setdefault(match.group(1), set()).add(
                match.group(2).replace(" ", "").lower())
    return origins


def _dc_local_classes(sources, dc_origins=None, rtti_origins=None):
    from collections import Counter, defaultdict
    from homm3.match.source_ownership import read_dc, read_win_filters, family_name
    origins = defaultdict(set)
    private_origins = defaultdict(set)
    for name, files in (rtti_origins or {}).items():
        private_origins[name].update(files)
    for row in (read_dc(REPO) if dc_origins is None else dc_origins):
        if row.declaration_only:
            continue  # This metric needs proven procedure locations only.
        name = family_name(row.name)
        if name.startswith("`anonymous namespace'::"):
            member = name[len("`anonymous namespace'::"):]
            if "::" not in member:
                continue
            owner = member.rsplit("::", 1)[0]
            # Anonymous-namespace classes are distinct in each source module.
            # Only the direct class is admitted here; nested/other generated
            # spellings still need their own evidence.
            if "::" not in owner and "`" not in owner:
                private_origins[owner].add(row.file)
            continue
        if "::" in name and "`" not in name:
            owner = name.rsplit("::", 1)[0]
            # The lexical class metric names nested definitions by their
            # local identifier. Merge source evidence for that identifier;
            # uniqueness below still rejects another physical definition or
            # a competing namespace/header owner with the same local name.
            origins[owner.rsplit("::", 1)[-1]].add(row.file)
    # The exact Windows function inventory also records reviewed ownership
    # for Complete-only local classes. Do not invent a second class ledger.
    # The source-ownership gate independently rejects unused filters and
    # filters attempting to waive a known Dreamcast counterpart.
    windows, errors = read_win_filters(REPO)
    windows_origins = defaultdict(set)
    if not errors:
        for file, function, _signature in windows:
            if file.startswith('src/') and '::' in function:
                owner = family_name(function).rsplit('::', 1)[0].rsplit('::', 1)[-1]
                windows_origins[owner].add(file)
    counts = Counter()
    file_counts = Counter()
    private_sites = defaultdict(set)
    for path, code in sources:
        classes = {}
        for match in _CPP_LOCAL_DEF.finditer(code):
            name = match.group('name').rsplit('::', 1)[-1]
            counts[name] += 1
            file_counts[path, name] += 1
            classes[match.end() - 1] = name
        anonymous = {m.end() - 1 for m in re.finditer(r"\bnamespace\s*\{", code)}
        scopes = []
        for brace in re.finditer(r"[{}]", code):
            if brace.group() == "{":
                if brace.start() in classes and scopes == [True]:
                    private_sites[path].add(classes[brace.start()])
                scopes.append(brace.start() in anonymous)
            elif scopes:
                scopes.pop()
    # Require a single physical definition and positive .cpp source evidence,
    # with no competing header origin. A duplicate view remains debt even if
    # it happens to use an authentic class name.
    return {path: frozenset(name for name, files in origins.items()
                           if counts[name] == 1 and files == {path.name.lower()})
                  | frozenset(name for name, files in windows_origins.items()
                              if counts[name] == 1
                              and path.is_relative_to(REPO)
                              and files == {path.relative_to(REPO).as_posix()}
                              and not origins[name] and not private_origins[name])
                  | frozenset(name for name in private_sites[path]
                              if file_counts[path, name] == 1
                              and path.name.lower() in private_origins[name]
                              and all(f.endswith('.cpp') for f in private_origins[name]))
            for path, _code in sources if path.suffix in _CPP}

_MAGIC_CASE = re.compile(
    r"^[ \t]*case[ \t]+(?:0[xX][0-9a-fA-F]+|-?[0-9]+)[ \t]*:", re.MULTILINE)
# A switch that opens with numeric labels all falling through to a lone
# `break;` ahead of `default:` - the shape of a range check.
_RANGE_CHECK = re.compile(
    r"\bswitch\s*\([^{};]*\)\s*\{\s*"
    r"((?:case\s+(?:0[xX][0-9a-fA-F]+|-?[0-9]+)\s*:\s*)+)"
    r"break\s*;\s*default\s*:")
_CASE_VALUE = re.compile(r"case\s+(0[xX][0-9a-fA-F]+|-?[0-9]+)\s*:")


def _case_value(text: str) -> int:
    return int(text, 16) if text[:2] in ("0x", "0X") else int(text, 10)


def _magic_case_sites(code: str, _ctx) -> list:
    """`case 5:` names no domain member - unless the switch is a range check.

    A switch whose labels are one contiguous ascending run of numbers, all
    falling through to a lone `break;` before a `default:` that repairs the
    value (CheckConfigFile's preference bounds: `case 0: case 1: case 2:
    break; default: x = 0;`), tests a numeric range. Its labels are bounds,
    not members of an enum nobody declared, and inventing enumerators for
    them would not recover anything. Every other numeric label counts.
    """
    exempt = []
    for match in _RANGE_CHECK.finditer(code):
        values = [_case_value(v) for v in _CASE_VALUE.findall(match.group(1))]
        if len(values) >= 2 and values == list(range(values[0], values[0] + len(values))):
            exempt.append((match.start(1), match.end(1)))
    return [m.start() for m in _MAGIC_CASE.finditer(code)
            if not any(start <= m.end() - 1 < end for start, end in exempt)]
_UNNAMED_COMPARE = re.compile(
    r"[=!]=[ \t]*(?:0[xX](?!0\b|1\b)[0-9a-fA-F]+|(?!0\b|1\b)[0-9]+)\b")
_COMPARED_NAME = re.compile(r"(\w+)\s*$")


def _unnamed_compare_sites(code: str, _ctx) -> list:
    """`x == 0x36` names no domain member - unless x is arithmetic.

    A loop counter tested against its own `for` bound after the loop
    (`for (d = 0; d < 5; ++d) ... if (d == 5)`: the loop ran out) and a
    running sum checked against its expected total (`total += ...;
    if (total != 100)`) compare counts, not members of an unnamed enum.
    The left operand's identifier must carry that bound (`d < 5`, the same
    literal) or an accumulation (`total +=`) in the code just before the
    comparison; everything else still counts.
    """
    out = []
    for match in _UNNAMED_COMPARE.finditer(code):
        left = _COMPARED_NAME.search(code[max(0, match.start() - 80):match.start()])
        if left and not left.group(1)[0].isdigit():
            name = re.escape(left.group(1))
            literal = re.escape(match.group(0)[2:].strip())
            before = code[max(0, match.start() - 2000):match.start()]
            if (re.search(rf"\b{name}\s*\+=", before)
                    or re.search(rf"\b{name}\s*<=?\s*{literal}\b", before)):
                continue
        out.append(match.start())
    return out


_INLINE_GATE = re.compile(r"\bINLINE_GATE\s*\(")
_INLINE_DEPTH_ZERO = re.compile(
    r"^[ \t]*#[ \t]*pragma[ \t]+inline_depth[ \t]*\([ \t]*0[ \t]*\)",
    re.MULTILINE)
_INSERT_CALL = re.compile(r"\binsert\s*\(")
_END_ARGUMENT = re.compile(r"(?:^|\.|->)\s*end\s*\(\s*\)\s*$")
_STD_INTERNAL = re.compile(r"\bstd\s*::\s*_[A-Za-z_]\w*\b")


def _end_insert_sites(code: str, _ctx) -> list:
    """Count an end() first argument, including multiline/nested receivers.

    An end() in a later range/value argument is not the insertion position.
    Keep this a source census: a range insertion can be legitimate and still
    needs inspection, unlike a single-value append spelled to steer inlining.
    """
    out = []
    for call in _INSERT_CALL.finditer(code):
        depth = 0
        for pos in range(call.end(), len(code)):
            char = code[pos]
            if char in "([":
                depth += 1
            elif char in ")]":
                if depth == 0:
                    break
                depth -= 1
            elif char == "," and depth == 0:
                if _END_ARGUMENT.search(code[call.end():pos].strip()):
                    out.append(call.start())
                break
            elif char in ";{}":
                break
    return out

# One preprocessor directive may span several physical lines. Count every
# view identifier in the complete logical directive, while `_strip` keeps
# comments and quoted fixture text from becoming false source artifacts.
# The body class may not swallow a backslash-newline: a greedy `[^\r\n]*`
# eats the trailing `\`, the optional continuation group then matches
# zero times and the regex SUCCEEDS without backtracking - every
# `|| defined(X)` on a continuation line was invisible until 2026-09-04.
_PP_BODY = r"(?:[^\\\r\n]|\\(?!\r?\n))*"
_PP_LOGICAL = re.compile(
    r"^[ \t]*\#" + _PP_BODY + r"(?:\\\r?\n" + _PP_BODY + r")*",
    re.MULTILINE)
_VIEW_DIRECTIVE_IDENT = re.compile(r"\b[A-Z][A-Z0-9_]*_VIEW\b")


def _view_preprocessor_sites(code: str, _ctx) -> list:
    out = []
    for directive in _PP_LOGICAL.finditer(code):
        out.extend(directive.start() + match.start()
                   for match in _VIEW_DIRECTIVE_IDENT.finditer(
                       directive.group()))
    return out

# Per-TU scaffolds under any other suffix. Only the conditional and
# (un)definition directives can gate visibility; #include / #pragma /
# #else / #endif never carry the identifier that decides a fork.
_SCAFFOLD_DIRECTIVE = re.compile(
    r"^[ \t]*\#[ \t]*(?:if|ifdef|ifndef|elif|define|undef)\b")
_SCAFFOLD_IDENT = re.compile(r"\bHOMM3_[A-Z0-9_]+\b")
_FUNCLIKE_DEFINE = re.compile(
    r"^[ \t]*\#[ \t]*define[ \t]+([A-Za-z_]\w*)\(", re.MULTILINE)
_ANY_DEFINE = re.compile(
    r"^[ \t]*\#[ \t]*define[ \t]+([A-Za-z_]\w*)", re.MULTILINE)
VA_HEADER = REPO / "include/Game/va.h"
# This switch selects annotation attributes for the source inventory while
# it parses VC6 project branches. It changes no game declaration or body.
# Only its conditional use in the annotation contract is legitimate; the
# same name in a game TU/header, or a source #define, remains a scaffold.
_OWNERSHIP_ANNOTATION_SWITCH = "HOMM3" + "_SOURCE_OWNERSHIP"
_ANNOTATION_CONDITIONAL = re.compile(r"^[ \t]*\#[ \t]*(?:if|ifdef|elif)\b")
# This names a retail platform, not a per-TU declaration or inline switch.
# It is introduced by the Mac compiler command line. A source #define/#undef
# is still debt and must fail the zero floor.
_MAC_TARGET_SWITCH = "HOMM3" + "_TARGET_MAC"
_TARGET_CONDITIONAL = re.compile(r"^[ \t]*\#[ \t]*(?:if|ifdef|ifndef|elif)\b")
# Reviewed whole-build feature switches (see the module docstring). Each
# selects deliberate, documented non-retail behavior for every TU at once,
# so a conditional on one is a feature fork, not a per-TU reconstruction
# view. The build command line defines them; a source #define/#undef is debt.
_SANCTIONED_FEATURE_SWITCHES = frozenset({"HOMM3" + "_RMG_HOTFIX"})


def _legit_pp_names(sources) -> frozenset:
    """Tree-wide pre-pass: every function-like macro name plus every
    name include/Game/va.h defines. Both are legitimate wherever they appear
    in a directive (a use of a function-like macro inside another
    #define is still that macro, not a scaffold)."""
    names = set()
    for path, code in sources:
        names.update(_FUNCLIKE_DEFINE.findall(code))
        if path == VA_HEADER:
            names.update(_ANY_DEFINE.findall(code))
    return frozenset(names)


def _scaffold_preprocessor_sites(code: str, ctx) -> list:
    legit = (ctx.get("pp_legit", frozenset())
             | frozenset(_FUNCLIKE_DEFINE.findall(code)))
    out = []
    for directive in _PP_LOGICAL.finditer(code):
        text = directive.group()
        if not _SCAFFOLD_DIRECTIVE.match(text):
            continue
        for match in _SCAFFOLD_IDENT.finditer(text):
            name = match.group()
            if name.endswith("_H") or name in legit:
                continue
            if name == _MAC_TARGET_SWITCH and _TARGET_CONDITIONAL.match(text):
                continue
            if (name in _SANCTIONED_FEATURE_SWITCHES
                    and _TARGET_CONDITIONAL.match(text)):
                continue
            if (ctx.get("path") == VA_HEADER
                    and name == _OWNERSHIP_ANNOTATION_SWITCH
                    and _ANNOTATION_CONDITIONAL.match(text)):
                continue
            out.append(directive.start() + match.start())
    return out

def _feature_switch_sites(code: str, _ctx) -> list:
    """Conditional uses of a sanctioned feature switch: exactly the sites
    the scaffold row exempts, reported on their own unratcheted row."""
    out = []
    for directive in _PP_LOGICAL.finditer(code):
        text = directive.group()
        if not _TARGET_CONDITIONAL.match(text):
            continue
        out.extend(directive.start() + match.start()
                   for match in _SCAFFOLD_IDENT.finditer(text)
                   if match.group() in _SANCTIONED_FEATURE_SWITCHES)
    return out

# The enum-cast row needs the tree's declared enum NAMES (collected in a
# pre-pass over the stripped sources) - the registry travels in ctx.
_ENUM_DECL = re.compile(r"\benum\s+([A-Za-z_]\w*)")


def _enum_cast_pattern(names) -> re.Pattern | None:
    if not names:
        return None
    return re.compile(r"static_cast\s*<\s*(?:const\s+)?(?:"
                      + "|".join(map(re.escape, sorted(names)))
                      + r")\s*>")


def _enum_cast_sites(code: str, ctx) -> list:
    pattern = ctx.get("enum_cast_re")
    if pattern is None:
        return []
    out = []
    for match in pattern.finditer(code):
        line_start = code.rfind("\n", 0, match.start()) + 1
        line_end = code.find("\n", match.end())
        if line_end < 0:
            line_end = len(code)
        line = code[line_start:line_end]
        admitted = (_ENUM_CAST_REVISION_MARKER in line
                    and len(pattern.findall(line)) == 1)
        if not admitted:
            out.append(match.start())
    return out


# (label, sites(code, ctx)->[offset], cpp_only, how-to-fix note)
METRICS = (
    ("C-style casts", _c_cast_sites, False,
     "spell it as a named C++ cast (static_cast / reinterpret_cast)"),
    ("reinterpret_casts", _regex_sites(_REINTERPRET), False,
     "model the real type instead; reinterpret_cast debt only drains"),
    ("volatile qualifiers", _regex_sites(_VOLATILE), False,
     "`volatile` is not a codegen lever. Diagnose with `homm3 dreamcast "
     "show <selector>`, `homm3 vc6 predict-inline <selector>`, and `homm3 "
     "sema diff <selector> --structure` plus `--source`. Then: (1) restore "
     "the Dreamcast-proven helper, type, local lifetime, or statement order; "
     "(2) use statement-scoped `#pragma inline_depth(0)` only as an "
     "uncommitted diagnostic, then recover the natural compiler state; or "
     "(3) when a Dreamcast line gap and a real "
     "release-elided invariant agree, spell that invariant as "
     "`HOMM3_RELEASE_VERIFY(expression)`. Retained verifies need an evidence "
     "comment, retail checkpoint, and flattening negative "
     "control. Never replace volatile with self-assignment, dead code, or "
     "synthetic caller mass; accept a non-MAX current dip while recovering "
     "the true source. volatile stays banned as a codegen lever; a qualifier "
     "retail really carries is admitted only through a reviewed row of "
     "config/cleanliness/volatile_allowlist.tsv, with both semantic evidence "
     "(another thread or a modal loop shares the object) and codegen "
     "evidence (retail instructions or order VC6 does not emit for the "
     "non-volatile object, shown by compiling both); a score gain is not "
     "evidence"),
    ("inline-gate artifacts", _regex_sites(_INLINE_GATE), False,
     "remove INLINE_GATE: it is a source-false no-op wrapper"),
    ("inline-depth pins", _regex_sites(_INLINE_DEPTH_ZERO), False,
     "do not add committed compiler-steering pins; use them only as local "
     "diagnostics, then recover the natural declaration/body/TU state"),
    ("end-position inserts", _end_insert_sites, False,
     "review the source evidence for push_back or another container helper; "
     "do not bypass a helper to steer inlining; bulk/range inserts may be genuine"),
    ("std internal references", _regex_sites(_STD_INTERNAL), False,
     "restore the public/source helper at call sites; retain internal library "
     "definitions only where supported by evidence"),
    ("cpp extern decls", _cpp_extern_sites, True,
     "declare it ONCE in the owner's header and #include that - a "
     "consumer .cpp never re-declares (a forward declaration of an object "
     "the same .cpp defines is the owner's, and is not counted)"),
    (".cpp-local views", _cpp_local_view_sites, True,
     "restore the unique CodeView source owner; unproven or duplicate .cpp views remain forbidden"),
    (".cpp-local enums", _cpp_local_enum_sites, True,
     "a cross-TU domain stranded in a .cpp gets re-declared by the next "
     "TU that needs it - move the enum to include/"),
    ("casts to enum types", _enum_cast_sites, False,
     "a cast into an enum domain usually means two mis-modeled enums - "
     "unify or re-model them; raise the floor only via `board --update`"),
    ("magic case labels", _magic_case_sites, False,
     "declare the domain enum and case on its enumerators"),
    ("unnamed domain compares", _unnamed_compare_sites, False,
     "name the domain member: declare/extend the enum and compare on it"),
    ("view preprocessor artifacts", _view_preprocessor_sites, False,
     "make the recovered declaration/body canonical and remove the per-TU "
     "view guard plus its companion fork"),
    ("per-TU preprocessor scaffolds", _scaffold_preprocessor_sites, False,
     "make the recovered declaration/layout/body canonical for EVERY "
     "consumer, then delete the object-like `#define HOMM3_X` and its "
     "#if/#ifdef/#else fork; never add a new per-TU guard, and reconcile "
     "two arms to the one shape retail bytes + the DC dump prove"),
    ("sanctioned feature switches", _feature_switch_sites, False,
     "informational only: conditionals on a reviewed whole-build feature "
     "switch; not ratcheted"),
    ("sanctioned feature local classes", _feature_local_class_sites, True,
     "informational only: .cpp classes compiled only under a reviewed "
     "whole-build feature switch; not ratcheted"),
)

# Reviewed volatile admissions (see the module docstring): reported on their
# own row, never ratcheted; an unused or malformed row is a finding.
VOLATILE_ALLOWLIST = "config/cleanliness/volatile_allowlist.tsv"
_ALLOWLIST_COLUMNS = ("image", "file", "declaration", "evidence")
ADMITTED_VOLATILE = "admitted volatile qualifiers"
ALLOWLIST_FINDING = "volatile allowlist"

# Reviewed native spellings: a site whose very text a native build proves
# (Loki's assert strings print `reinterpret_cast< Bytef * >( _m_pInBuf )` and
# `green_mask != 0x7e0`) is what the developers wrote, not debt to model
# away. A row names the file, the metric and a token of the offending line;
# every such line of that file is admitted, reported on its own row, never
# ratcheted. An unused or malformed row is a finding.
NATIVE_ALLOWLIST = "config/cleanliness/native_spellings.tsv"
_NATIVE_COLUMNS = ("image", "file", "metric", "token", "evidence")
NATIVE_METRICS = frozenset({"reinterpret_casts", "unnamed domain compares",
                            "magic case labels", "casts to enum types"})
ADMITTED_NATIVE = "admitted native spellings"
NATIVE_FINDING = "native spellings"

# Reported, never ratcheted: a reviewed feature's surface may grow with it.
REPORTED_ONLY = frozenset({"sanctioned feature switches",
                           "sanctioned feature local classes",
                           ADMITTED_VOLATILE, ADMITTED_NATIVE})
# Every other row ratchets: floors only move down (raises are explicit --update).
RATCHET = {label for label, _, _, _ in METRICS} - REPORTED_ONLY
_FIX = {label: fix for label, _, _, fix in METRICS}


def _image(image: str | None) -> str:
    return image or images.selected(REPO)


def baseline_path(image: str | None = None) -> Path:
    """The game's floors in BASELINE; another image's beside it, spelled
    like the score ledgers (`baseline.<image>.tsv`)."""
    key = _image(image)
    if key == images.DEFAULT_IMAGE:
        return BASELINE
    return BASELINE.with_name(f"{BASELINE.stem}.{key}{BASELINE.suffix}")


def _scored(path: Path, image: str) -> bool:
    """Whether `path` counts on `image`'s board: an editor's own trees, or
    for the game everything the scan reads (the foreign trees are skipped)."""
    if image == images.DEFAULT_IMAGE:
        return True
    return images.owned(path, REPO, image)




def _normal(text: str) -> str:
    return " ".join(text.split())


def read_volatile_allowlist(image: str) -> tuple[dict, list[str]]:
    """{(file, declaration): evidence} for `image`, and the malformed rows.
    The file is tab-separated with a header (win_only.tsv style); every
    row needs all four columns, evidence included."""
    rows, errors = {}, []
    allowlist = REPO / VOLATILE_ALLOWLIST
    if not allowlist.is_file():
        return rows, errors
    header = None
    for number, line in enumerate(allowlist.read_text().splitlines(), 1):
        if not line.strip() or line.startswith("#"):
            continue
        fields = line.split("\t")
        if header is None:
            header = tuple(fields)
            if header != _ALLOWLIST_COLUMNS:
                errors.append(f"{VOLATILE_ALLOWLIST}:{number}: header must be "
                              + "\t".join(_ALLOWLIST_COLUMNS))
                return {}, errors
            continue
        if len(fields) != len(header) or not all(f.strip() for f in fields):
            errors.append(f"{VOLATILE_ALLOWLIST}:{number}: needs image, file, "
                          "declaration and evidence")
            continue
        key, file, declaration, evidence = fields
        if key == image:
            rows[file, _normal(declaration)] = evidence
    return rows, errors


def read_native_allowlist(image: str) -> tuple[dict, list[str]]:
    """{(file, metric, token): evidence} for `image`, and the malformed rows."""
    rows, errors = {}, []
    allowlist = REPO / NATIVE_ALLOWLIST
    if not allowlist.is_file():
        return rows, errors
    header = None
    for number, line in enumerate(allowlist.read_text().splitlines(), 1):
        if not line.strip() or line.startswith("#"):
            continue
        fields = line.split("\t")
        if header is None:
            header = tuple(fields)
            if header != _NATIVE_COLUMNS:
                errors.append(f"{NATIVE_ALLOWLIST}:{number}: header must be "
                              + "\t".join(_NATIVE_COLUMNS))
                return {}, errors
            continue
        if len(fields) != len(header) or not all(f.strip() for f in fields):
            errors.append(f"{NATIVE_ALLOWLIST}:{number}: needs image, file, metric, "
                          "token and evidence")
            continue
        key, file, metric, token, evidence = fields
        if metric not in NATIVE_METRICS:
            errors.append(f"{NATIVE_ALLOWLIST}:{number}: {metric!r} admits no native "
                          "spelling (only " + ", ".join(sorted(NATIVE_METRICS)) + ")")
            continue
        if key == image:
            rows[file, metric, _normal(token)] = evidence
    return rows, errors


def _line_at(code: str, offset: int) -> str:
    start = code.rfind("\n", 0, offset) + 1
    end = code.find("\n", offset)
    return code[start:end if end >= 0 else len(code)]


def count(per_file: bool = False, *, dc_origins=None, image: str | None = None):
    image = _image(image)
    admitted_rows, allowlist_errors = read_volatile_allowlist(image)
    admitted_used = set()
    admitted = 0
    native_rows, native_errors = read_native_allowlist(image)
    native_used = set()
    native_admitted = 0
    sources = []
    for root in ROOTS:
        base = REPO / root
        if not base.is_dir():
            continue
        for path in sorted(base.rglob("*")):
            if (path.suffix not in EXTS or not path.is_file()
                    or images.foreign(path, REPO, image)):
                continue
            try:
                code = _strip(path.read_text(errors="ignore"))
            except OSError:
                continue
            sources.append((path, code))

    names = frozenset(name for _path, code in sources
                      for name in _ENUM_DECL.findall(code))
    ctx = {"enums": names, "enum_cast_re": _enum_cast_pattern(names),
           "pp_legit": _legit_pp_names(sources)}

    local_classes = _dc_local_classes(sources, dc_origins, _image_rtti_private_origins(image))
    totals = {label: 0 for label, _, _, _ in METRICS}
    offenders = []
    for path, code in sources:
        if not _scored(path, image):
            continue
        ctx["path"] = path
        ctx["dc_local_classes"] = local_classes.get(path, frozenset())
        for label, sites, cpp_only, _fix in METRICS:
            if cpp_only and path.suffix not in _CPP:
                continue
            found = sites(code, ctx)
            if label == "volatile qualifiers" and admitted_rows:
                rel = path.relative_to(REPO).as_posix()
                kept = []
                for off in found:
                    key = (rel, _normal(_line_at(code, off)))
                    if key in admitted_rows and key not in admitted_used:
                        admitted_used.add(key)
                        admitted += 1
                    else:
                        kept.append(off)
                found = kept
            if label in NATIVE_METRICS and native_rows:
                rel = path.relative_to(REPO).as_posix()
                kept = []
                for off in found:
                    text = _normal(_line_at(code, off))
                    hits = [key for key in native_rows
                            if key[:2] == (rel, label) and key[2] in text]
                    if hits:
                        native_used.update(hits)
                        native_admitted += 1
                    else:
                        kept.append(off)
                found = kept
            totals[label] += len(found)
            if found and per_file:
                for off in found:
                    line = code.count("\n", 0, off) + 1
                    snippet = code[off:off + 48].split("\n")[0]
                    offenders.append((label,
                                      f"{path.relative_to(REPO)}:{line}: "
                                      f"{snippet}"))
    rows = [(label, totals[label]) for label, _, _, _ in METRICS]
    rows.append((ADMITTED_VOLATILE, admitted))
    rows.append((ADMITTED_NATIVE, native_admitted))
    offenders.extend((NATIVE_FINDING, error) for error in native_errors)
    offenders.extend((NATIVE_FINDING, f"{NATIVE_ALLOWLIST}: {file}: `{token}` admits no "
                      f"{image} {metric} site")
                     for file, metric, token in sorted(set(native_rows) - native_used))
    offenders.extend((ALLOWLIST_FINDING, error) for error in allowlist_errors)
    offenders.extend((ALLOWLIST_FINDING, f"{VOLATILE_ALLOWLIST}: {file}: "
                      f"`{declaration}` admits no {image} volatile site")
                     for file, declaration in sorted(set(admitted_rows) - admitted_used))
    return (rows, offenders) if per_file else rows


def load_baseline(image: str | None = None) -> dict[str, int]:
    baseline = baseline_path(image)
    if not baseline.is_file():
        return {}
    out = {}
    for line in baseline.read_text().splitlines():
        if line.startswith("#") or "\t" not in line:
            continue
        label, n = line.rsplit("\t", 1)
        try:
            out[label] = int(n)
        except ValueError:
            pass
    return out


def save_baseline(rows, image: str | None = None) -> None:
    head = ("# MANUALLY RATCHETED - homm3.cleanliness.board floors; build\n"
            "# rolls them DOWN-only, `board --update` is the only bless.\n")
    baseline_path(image).write_text(
        head + "".join(f"{label}\t{n}\n" for label, n in rows))


def merge_downonly(rows, image: str | None = None) -> list:
    """min(count, committed floor) for ratcheted rows; a label missing
    from `rows` keeps its floor (unmeasured is not zero)."""
    base = load_baseline(image)
    out = []
    for label, n in rows:
        floor = base.get(label)
        out.append((label, min(n, floor) if label in RATCHET
                    and floor is not None else n))
    measured = {label for label, _ in rows}
    out.extend((label, n) for label, n in base.items()
               if label not in measured)
    return out


# --- the embedded negative controls -----------------------------------------------
# {label: (must_detect, must_pass)} - each metric proves it can fail on
# every invocation before it judges the tree. The selftest ctx declares
# eHero/eTown so the enum-cast row is exercised with a fixed registry.

_SAMPLES = {
    "C-style casts": (
        ("x = (int)y;",
         "p = (TCreature *)q;",
         "s = (const char*)buf;",
         "return (unsigned char)v;",
         "t = (DWORD)ticks;",
         "(void)unused_result;",
         "((advManager*)this)->DoEvent();",
         "return (Handle)this;",
         "return (Value)this->field;",
         "if (ready) consume((Handle)this);",
         "if (check((Handle)this)) this->draw();",
         "n = (size_t)len;"),
        ("void f(int);",
         "int DoTownKnob(unsigned char up);",
         "n = sizeof(int);",
         "if (x) y = 1;",
         "if (ready) this->draw();",
         "if (check(value) && ready)\n    this->draw();",
         "while (ready) this->step();",
         "for (int i = 0; i < count; ++i) this->step();",
         "switch (value) this->draw();",
         "call(a, b);",
         "q = static_cast<int>(x);",
         "r = reinterpret_cast<TCreature *>(p);",
         "VA(0x00405de0, 0xD)",
         "void* strip::`scalar deleting destructor'(unsigned __flags)",
         "typedef void (*PFN)(int);",
         "z = (a) - b;",
         'printf("(int)x");',
         "// a comment saying (char*)cast")),
    "reinterpret_casts": (
        ("p = reinterpret_cast<TCreature *>(q);",
         "h = reinterpret_cast < HWND >(w);"),
        ("q = static_cast<int>(x);",
         "// reinterpret_cast<int> named in prose",
         "my_reinterpret_caster(x);")),
    "volatile qualifiers": (
        ("volatile int homed = value;",
         "int* volatile forced_register = pointer;",
         "const volatile unsigned char* device = address;"),
        ("int stable = value;",
         "int volatile_count = 0;",
         'trace("volatile int homed");',
         "// volatile was a rejected negative control")),
    "inline-gate artifacts": (
        ("INLINE_GATE(call());",
         "#define INLINE_GATE(statement) statement"),
        ("call();",
         "my_INLINE_GATE_counter();",
         'trace("INLINE_GATE(call())");',
         "// INLINE_GATE(call()) was removed")),
    "inline-depth pins": (
        ("#pragma inline_depth(0)\ncall();\n#pragma inline_depth()",
         "# pragma inline_depth ( 0 )"),
        ("#pragma inline_depth()",
         "#pragma inline_depth(1)",
         "// #pragma inline_depth(0) was a probe")),
    "end-position inserts": (
        ("values.insert(values.end(), value);",
         "values.insert(\n values.end(),\n 1, value);",
         "values.insert(values.end(), first, last);",
         "values->insert(values->end(), value);",
         "insert(end(), value);",
         "values.insert(getValues(a, b).end(), value);",
         "values.insert(buckets[slot(a, b)].end(), value);"),
        ("values.push_back(value);",
         "values.insert(values.begin(), value);",
         "values.insert(where, other.begin(), other.end());",
         "values.insert(where, other.end());",
         "values.insert(values.endPosition(), value);",
         "insertInto(values.end(), value);",
         'trace("values.insert(values.end(), value)");',
         "// values.insert(values.end(), value) was removed")),
    "std internal references": (
        ("std::_cpp_min<long>(a, b);",
         "std ::\n _MIN(a, b);",
         "void std::_Construct(widget** slot, widget* const& value) {}"),
        ("std::min(a, b);",
         "other_std::_helper();",
         "std::vector<int> values;",
         'VA_STL(0x1234, 9, "std::_Construct");',
         "// std::_Sort is a compiler-generated symbol",
         "/* std::_cpp_min(a, b) */")),
    "cpp extern decls": (
        ("extern int g_heroCount;",
         '  extern "C" void mm_init();',
         "extern TRule* const g_rules[];\nTRule* rule = g_rules[terrain];",
         "extern TRule* const g_rules[];\nvoid f()\n{\n    g_rules[0] = 0;\n}",
         "extern void draw();\nvoid draw()\n{\n}"),
        ("int externalize();",
         "// extern lives in the owner header",
         "internal_extern_helper();",
         'extern "C" {\nint errno;\n}',
         "extern TRule* const g_rules[];\nTRule* const g_rules[2] = {\n"
         "    &g_first, &g_second\n};",
         "extern const int akMapFileVersion[3] = { 14, 21, 28 };")),
    ".cpp-local views": (
        ("struct TFoo { int a; };",
         "class advPopup : public TWindow {"),
        ("struct TFoo;",
         "class TBar* p;",
         "enum eHero { KNIGHT };")),
    ".cpp-local enums": (
        ("enum eHero { KNIGHT };",
         "typedef enum { RES_A, RES_B } TRes;",
         "enum eTown\n{"),
        ("enum eHero;",
         "int enumerate(void);",
         "// enum eGone { X }; retired")),
    "casts to enum types": (
        ("h = static_cast<eHero>(t);",
         "t = static_cast< const eTown >(x);",
         "h = static_cast<eHero>(t); q = static_cast<eTown>(x); "
         "/* HOMM3_ENUM_CAST_REVISION_BOUNDARY */"),
        ("n = static_cast<int>(h);",
         "q = static_cast<eOther>(x);",
         "p = static_cast<eHero*>(v);",
         "h = static_cast<eHero>(t) "
         "/* HOMM3_ENUM_CAST_REVISION_BOUNDARY */;")),
    "magic case labels": (
        ("case 5:",
         "  case 0x1f:  DoThing(); break;",
         "case -1:",
         "switch (x) {\ncase 0: case 2:\n    break;\ndefault:\n    x = 0;\n}",
         "switch (x) {\ncase 1:\ncase 2:\n    return x;\n}"),
        ("case eHero::KNIGHT:",
         "case KNIGHT_ID:",
         "int case5 = 1;",
         "// case 3: retired",
         "switch (cfg.speed) {\ncase 0: case 1: case 2:\n    break;\ndefault:\n    cfg.speed = 0;\n}",
         "switch (v[1]) {\ncase 5: case 6: case 7: case 8: case 9:\ncase 10:\n    break;\ndefault:\n    v[1] = 5;\n}")),
    "unnamed domain compares": (
        ("if (x == 0x36)",
         "while (kind != 7)",
         "ok = id == 12;",
         "for (d = 0; d < 4; ++d) {}\nif (d == 5) d = 0;",
         "total += chance[i];\nif (kind != 100) report(total);"),
        ("if (x == 0)",
         "if (x == 1)",
         "while (p != 0)",
         "// compare == 55 in prose",
         "for (d = 0; d < 5; ++d) { if (ok(d)) break; }\nif (d == 5) d = 0;",
         "total += chance[i];\nif (total != 100) report(total);")),
}

# Build the samples in pieces so the repository's literal user-facing
# census remains honest while the runtime selftest still feeds complete
# directives to the parser.
_VIEW_WORD = "VI" + "EW"
_VIEW_DEFINE_SAMPLE = (
    "#define HOMM3_SAMPLE_"
    + _VIEW_WORD)
_VIEW_UNDEF_SAMPLE = (
    "#undef HOMM3_SAMPLE_"
    + _VIEW_WORD)
_VIEW_IFDEF_SAMPLE = (
    "#if"
    + "def HOMM3_SAMPLE_"
    + _VIEW_WORD)
_VIEW_IFNDEF_SAMPLE = (
    "#ifn"
    + "def HOMM3_SAMPLE_"
    + _VIEW_WORD)
_VIEW_IF_SAMPLE = (
    "#if defined(HOMM3_SAMPLE_"
    + _VIEW_WORD
    + ") || \\\n    defined(HOMM3_SECOND_"
    + _VIEW_WORD
    + ")")
_VIEW_ELIF_SAMPLE = (
    "#elif defined(HOMM3_SAMPLE_"
    + _VIEW_WORD
    + ")")
_VIEW_WORLD_CONSTANT = (
    "#define "
    + _VIEW_WORD
    + "_WORLD_TILE_SCALE_FULL 16.0f")
_VIEW_NAMED_INCLUDE_GUARD = (
    "#ifndef HOMM3_"
    + _VIEW_WORD
    + "ARMYWINDOW_H")
_VIEW_COMMENT_SAMPLE = (
    "// #define HOMM3_COMMENT_"
    + _VIEW_WORD)
_SAMPLES["view preprocessor artifacts"] = (
    (_VIEW_DEFINE_SAMPLE, _VIEW_UNDEF_SAMPLE, _VIEW_IFDEF_SAMPLE,
     _VIEW_IFNDEF_SAMPLE, _VIEW_IF_SAMPLE, _VIEW_ELIF_SAMPLE),
    (_VIEW_WORLD_CONSTANT, _VIEW_NAMED_INCLUDE_GUARD,
     "#if defined(HOMM3_SAMPLE_DECLS)",
     _VIEW_COMMENT_SAMPLE))

# The scaffold row's samples are built the same way: the prefix is split
# so a tree-wide grep for the real identifiers never lands on this file.
_SCAFFOLD_PREFIX = "HOMM3" + "_"
_SCAFFOLD_DECLS = _SCAFFOLD_PREFIX + "SAMPLE_DECLS"
_SCAFFOLD_INLINE = _SCAFFOLD_PREFIX + "SAMPLE_INLINE"
_SCAFFOLD_LAYOUT = _SCAFFOLD_PREFIX + "SECOND_LAYOUT"
_SCAFFOLD_ERROR = _SCAFFOLD_PREFIX + "SAMPLE_ERROR"
_SCAFFOLD_VERIFY = _SCAFFOLD_PREFIX + "SAMPLE_VERIFY"
_SCAFFOLD_RELEASE_VERIFY = _SCAFFOLD_PREFIX + "RELEASE_VERIFY"
_SCAFFOLD_MAC_TARGET = _SCAFFOLD_PREFIX + "TARGET_MAC"
_SCAFFOLD_RMG_HOTFIX = _SCAFFOLD_PREFIX + "RMG_HOTFIX"
_SAMPLES["per-TU preprocessor scaffolds"] = (
    ("#define " + _SCAFFOLD_DECLS,
     "#undef " + _SCAFFOLD_DECLS,
     "#if" + "def " + _SCAFFOLD_DECLS,
     "#ifn" + "def " + _SCAFFOLD_INLINE,
     "#if defined(" + _SCAFFOLD_DECLS + ") || \\\n    defined("
     + _SCAFFOLD_LAYOUT + ")",
     "#elif defined(" + _SCAFFOLD_DECLS + ")",
     "#if !defined(" + _SCAFFOLD_INLINE + ")",
     "  # define " + _SCAFFOLD_DECLS + " 1",
     "#define " + _SCAFFOLD_MAC_TARGET + " 1",
     "#undef " + _SCAFFOLD_MAC_TARGET,
     "#define " + _SCAFFOLD_RMG_HOTFIX,
     "#undef " + _SCAFFOLD_RMG_HOTFIX,
     "#if defined(" + _SCAFFOLD_RMG_HOTFIX + ") || defined("
     + _SCAFFOLD_DECLS + ")"),
    ("#ifn" + "def " + _SCAFFOLD_PREFIX + "SAMPLE_H\n#define "
     + _SCAFFOLD_PREFIX + "SAMPLE_H",
     "#define " + _SCAFFOLD_ERROR + "(code) (0x88770000UL + (code))\n"
     "#define DPERR_SAMPLE " + _SCAFFOLD_ERROR + "(5)",
     "#define " + _SCAFFOLD_VERIFY + "(expression) \\\n    "
     + _SCAFFOLD_RELEASE_VERIFY + "(expression)",
     _SCAFFOLD_RELEASE_VERIFY + "(x == 1);",
     "#pragma " + _SCAFFOLD_DECLS,
     "#include <va.h>",
     "#else\n#endif",
     "#if defined(" + _SCAFFOLD_MAC_TARGET + ")",
     "#ifdef " + _SCAFFOLD_MAC_TARGET,
     "#ifndef " + _SCAFFOLD_MAC_TARGET,
     "#elif defined(" + _SCAFFOLD_MAC_TARGET + ")",
     "#if defined(" + _SCAFFOLD_RMG_HOTFIX + ")",
     "#if !defined(" + _SCAFFOLD_RMG_HOTFIX + ")",
     "#ifdef " + _SCAFFOLD_RMG_HOTFIX,
     "#ifndef " + _SCAFFOLD_RMG_HOTFIX,
     "#elif defined(" + _SCAFFOLD_RMG_HOTFIX + ")",
     "int " + _SCAFFOLD_DECLS + " = 1;",
     "// #define " + _SCAFFOLD_PREFIX + "COMMENT_DECLS"))

_SAMPLES["sanctioned feature switches"] = (
    ("#if defined(" + _SCAFFOLD_RMG_HOTFIX + ")",
     "#ifdef " + _SCAFFOLD_RMG_HOTFIX,
     "#ifndef " + _SCAFFOLD_RMG_HOTFIX,
     "#elif !defined(" + _SCAFFOLD_RMG_HOTFIX + ")"),
    ("#define " + _SCAFFOLD_RMG_HOTFIX,
     "#undef " + _SCAFFOLD_RMG_HOTFIX,
     "#if defined(" + _SCAFFOLD_DECLS + ")",
     "#if defined(" + _SCAFFOLD_MAC_TARGET + ")",
     "// #if defined(" + _SCAFFOLD_RMG_HOTFIX + ")",
     "int " + _SCAFFOLD_RMG_HOTFIX + "_SITES = 1;"))
_FEATURE_ONLY_CLASS = (
    "#if defined(" + _SCAFFOLD_RMG_HOTFIX + ")\nstruct TFailure {};\n#endif",
    "#ifdef " + _SCAFFOLD_RMG_HOTFIX + "\nstruct TFailure {};\n#endif",
    "#ifndef " + _SCAFFOLD_RMG_HOTFIX + "\nint a;\n#else\nstruct TFailure {};\n#endif",
    "#if defined(" + _SCAFFOLD_RMG_HOTFIX + ")\n#if 1\n#endif\nstruct TFailure {};\n#endif")
_RETAIL_ARM_CLASS = (
    "#if defined(" + _SCAFFOLD_RMG_HOTFIX + ")\nint a;\n#else\nstruct TView {};\n#endif",
    "#if !defined(" + _SCAFFOLD_RMG_HOTFIX + ")\nstruct TView {};\n#endif",
    "#if defined(" + _SCAFFOLD_RMG_HOTFIX + ") || defined(" + _SCAFFOLD_DECLS
    + ")\nstruct TView {};\n#endif",
    "#if defined(" + _SCAFFOLD_RMG_HOTFIX + ")\nint a;\n#elif 1\nstruct TView {};\n#endif",
    "#if defined(" + _SCAFFOLD_RMG_HOTFIX + ")\nint a;\n#endif\nstruct TView {};",
    "#if defined(" + _SCAFFOLD_MAC_TARGET + ")\nstruct TView {};\n#endif")
_SAMPLES["sanctioned feature local classes"] = (_FEATURE_ONLY_CLASS, _RETAIL_ARM_CLASS)
_SAMPLES[".cpp-local views"] = (_SAMPLES[".cpp-local views"][0] + _RETAIL_ARM_CLASS,
                                _SAMPLES[".cpp-local views"][1] + _FEATURE_ONLY_CLASS)

# Exact-count samples: a positive only proves `>= 1`, which is how the
# continuation-line blindness above survived - the joined sample still
# scored on its first line. These must count to the digit.
_MULTI_SAMPLES = {
    "end-position inserts": (
        ("a.insert(a.end(), x); b.insert(\nb.end(), y);", 2),),
    "std internal references": (
        ("std::_cpp_min(a, std::_cpp_max(b, c));", 2),),
    "view preprocessor artifacts": (
        (_VIEW_IF_SAMPLE, 2),),
    "per-TU preprocessor scaffolds": (
        ("#if defined(" + _SCAFFOLD_DECLS + ") \\\n    || defined("
         + _SCAFFOLD_LAYOUT + ")", 2),
        ("#if 0 \\\n || defined(" + _SCAFFOLD_DECLS + ")", 1),
        ("#if defined(" + _SCAFFOLD_DECLS + ") \\\n    || 0\nint "
         + _SCAFFOLD_LAYOUT + ";", 1),
        ("#define " + _SCAFFOLD_INLINE + " \\\n    1\n#define "
         + _SCAFFOLD_DECLS, 2),
        ("#if defined(" + _SCAFFOLD_RMG_HOTFIX + ") \\\n    || defined("
         + _SCAFFOLD_DECLS + ")", 1)),
    "sanctioned feature switches": (
        ("#if defined(" + _SCAFFOLD_RMG_HOTFIX + ") \\\n    && !defined("
         + _SCAFFOLD_RMG_HOTFIX + ")", 2),),
}


def selftest() -> list[str]:
    failures = []
    counters = {label: sites for label, sites, _, _ in METRICS}
    names = frozenset({"eHero", "eTown"})
    # Mirror count()'s pre-pass: va.h's verify macro is legitimate.
    ctx = {"enums": names, "enum_cast_re": _enum_cast_pattern(names),
           "pp_legit": frozenset({_SCAFFOLD_RELEASE_VERIFY})}
    for label, (positives, negatives) in _SAMPLES.items():
        sites = counters[label]
        for sample in positives:
            if len(sites(_strip(sample), ctx)) < 1:
                failures.append(f"{label}: MISSED positive {sample!r}")
        for sample in negatives:
            if len(sites(_strip(sample), ctx)) != 0:
                failures.append(f"{label}: FALSE POSITIVE {sample!r}")
    for label, samples in _MULTI_SAMPLES.items():
        sites = counters[label]
        for sample, expected in samples:
            got = len(sites(_strip(sample), ctx))
            if got != expected:
                failures.append(f"{label}: counted {got}, expected "
                                f"{expected} in {sample!r}")
    annotation_switch = "#if defined(" + _OWNERSHIP_ANNOTATION_SWITCH + ")"
    for path, sample, expected in (
            (VA_HEADER, annotation_switch, 0),
            (REPO / "src/Game/game.cpp", annotation_switch, 1),
            (REPO / "include/Game/game.h", annotation_switch, 1),
            (VA_HEADER, "#define " + _OWNERSHIP_ANNOTATION_SWITCH, 1),
            (VA_HEADER, "#if defined(" + _SCAFFOLD_LAYOUT + ")", 1)):
        got = len(_scaffold_preprocessor_sites(sample, dict(ctx, path=path)))
        if got != expected:
            failures.append(f"annotation switch: counted {got}, expected "
                            f"{expected} for {path.name}: {sample!r}")
    missing = set(counters) - set(_SAMPLES)
    failures.extend(f"{label}: NO SELFTEST SAMPLES" for label in sorted(missing))
    volatile_fix = _FIX["volatile qualifiers"]
    for required in ("dreamcast show", "predict-inline", "uncommitted",
                     "HOMM3_RELEASE_VERIFY", "synthetic caller mass",
                     "volatile_allowlist.tsv"):
        if required not in volatile_fix:
            failures.append(
                f"volatile qualifiers: repair diagnostic lost {required!r}")
    return failures


# --- entry points -----------------------------------------------------------------

def _board(image: str) -> str:
    return "cleanliness" if image == images.DEFAULT_IMAGE else f"{image} cleanliness"


def check_and_roll(write: bool, *, dc_origins=None, image: str | None = None) -> list[str]:
    """The build-tail gate: selftest, count, compare ratcheted rows to
    their floors; on `write` roll the baseline down-only. Returns fatal
    violation lines (empty = pass); prints the scoreboard line. A missing
    baseline has no floors: the first green build writes them."""
    image = _image(image)
    broken = selftest()
    if broken:
        return [f"cleanliness SELFTEST BROKEN: {b}" for b in broken]
    rows, offenders = count(per_file=True, dc_origins=dc_origins, image=image)
    base = load_baseline(image)
    violations = []
    for label, n in rows:
        floor = base.get(label)
        if label in RATCHET and floor is not None and n > floor:
            violations.append(
                f"{_board(image)} ratchet violated: {label} rose {floor} -> {n}"
                f" ({_FIX[label]})")
            hits = [f"  {where}" for lbl, where in offenders if lbl == label]
            violations.extend(hits[:10])
    violations.extend(f"{_board(image)} {where}" for label, where in offenders
                      if label in (ALLOWLIST_FINDING, NATIVE_FINDING))
    if violations:
        return violations
    if write:
        save_baseline(merge_downonly(rows, image), image)
    cells = ", ".join(f"{label} {n}" for label, n in rows)
    print(f"[build] {_board(image)}: {cells} (floors hold)")
    return []


def main(argv=None) -> int:
    argv = list(sys.argv[1:] if argv is None else argv)
    broken = selftest()
    if broken:
        for b in broken:
            print(f"SELFTEST BROKEN: {b}", file=sys.stderr)
        return 2
    if "--selftest" in argv:
        total = sum(len(p) + len(n) for p, n in _SAMPLES.values())
        print(f"selftest OK ({len(_SAMPLES)} metrics, {total} samples)")
        return 0
    image = _image(None)
    rows, offenders = count(per_file=True, image=image)
    if "--update" in argv:
        save_baseline(rows, image)
        print(f"{_board(image)} baseline blessed: "
              + ", ".join(f"{label} {n}" for label, n in rows))
        return 0
    base = load_baseline(image)
    rc = 0
    for label, n in rows:
        floor = base.get(label)
        delta = (f" ({n - floor:+d} vs floor)"
                 if floor is not None and n != floor else "")
        print(f"{label}\t{n}{delta}")
        if label in RATCHET and floor is not None and n > floor:
            rc = 1
            print(f"  fix: {_FIX[label]}")
    for label, where in offenders:
        if label in (ALLOWLIST_FINDING, NATIVE_FINDING):
            rc = 1
        print(f"  [{label}] {where}")
    return rc


if __name__ == "__main__":
    sys.exit(main())

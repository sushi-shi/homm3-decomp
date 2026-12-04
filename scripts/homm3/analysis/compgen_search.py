"""homm3 compgen-search - compiler output written out as source.

A decompiler-style reconstruction can transcribe what VC6 emitted for a C++
construct instead of the construct: the allocation, null test and
constructor of a `new T(args)`, the destructor call and `operator delete`
of a `delete p`, the guard flag of a function-local static, a vftable store
in a constructor body. This module reads helper-search's normalized libclang
trees (`homm3 helper-search extract` refreshes them) and lists every site of
each family:

  homm3 compgen-search [--family F[,F...]] [--images KEYS] [--unit U]
                       [--exact | --non-exact] [--json] [--limit N]

Families (each row is a lead to review against Dreamcast and Mac, never
proof by itself):

  new         an allocation (`operator new`, `malloc`, `new char[...]`,
              an allocator call) assigned to a variable and followed by an
              `if` testing it (`if (p) {...} else p = 0`) or a conditional
              `p ? init(p) : 0` -> `new T(args)`
  delete      an explicit destructor call; `operator delete`/`free` of an
              object right after its destructor or a teardown call
              -> `delete p` / implicit destruction
  guard       a global or static flag tested and set in the same `if`
              (`if (!(g & 1)) { g |= 1; ... }`, `if (!g) { g = 1; ... }`)
              -> a function-local static or a file-scope initializer
  ctor        constructor or destructor bodies that store vftable-named
              members, call constructors or destructors as statements, or
              clear `this` with memset
  copy        `memcpy`/`memmove` of `sizeof` an object between two objects
              -> `a = b`; zero loops over a whole array -> `= {0}`
  conversion  `p ? p + k : 0` (a null-guarded base adjustment) -> an
              upcast; `!!x` and `x != 0 ? 1 : 0` -> a bool conversion;
              `_ftol` calls -> a float-to-int cast
  eh          try-level or unwind-state locals, inline assembly
  loop        `if (c) do {...} while (c')` -> `for`/`while`; a range test
              of a switch's value just before the switch

Trees drop casts and parentheses (helper_search's normalization), so a row
quotes the normalized statement, not the source spelling: open the function
at its file:line to read it.
"""
from __future__ import annotations

import argparse
from dataclasses import dataclass
import json
from pathlib import Path
import re
import sys
from typing import Iterator

FAMILIES = ("new", "delete", "guard", "ctor", "copy", "conversion", "eh", "loop")

ALLOCATORS = {"operator new", "malloc", "calloc", "realloc", "_malloc",
              "operator new[]", "GlobalAlloc", "LocalAlloc", "HeapAlloc"}
FREES = {"operator delete", "free", "_free", "operator delete[]", "GlobalFree",
         "LocalFree", "HeapFree"}
TEARDOWN = re.compile(r"(^~|Destroy|Destruct|Cleanup|CleanUp|Deinit|DeInit|Shutdown|Free\b|Release\b)")
VFPTR = re.compile(r"(vftable|vfptr|vtable|vtbl|VTable|Vtbl)", re.I)
STATE_LOCAL = re.compile(r"(^|_)(try_?level|unwind\w*|eh_?state|state__)$", re.I)
# A function written to stand for a constructor or destructor body.
CTOR_NAMED = re.compile(r"(^|_)(ctor|dtor|[Cc]onstruct\w*|[Dd]estruct\w*|initiali[sz]e|[Ii]nit|"
                        r"[Ii]nitialize\w*)$")


@dataclass
class Hit:
    family: str
    kind: str
    text: str


def is_node(node) -> bool:
    return isinstance(node, tuple) and len(node) >= 2


def short(name: str) -> str:
    return name.split("::")[-1]


def walk(node) -> Iterator[tuple]:
    """Every subtree, preorder."""
    if not is_node(node):
        return
    stack = [node]
    while stack:
        current = stack.pop()
        yield current
        for child in reversed(current[2:]):
            if is_node(child):
                stack.append(child)


def blocks(node) -> Iterator[tuple]:
    """Statement lists: compound bodies, and the single statement of an
    unbraced if/loop arm as a one-element list."""
    for sub in walk(node):
        if sub[0] == "{}":
            yield sub[2:]
        elif sub[0] in ("if", "while", "for", "do", "switch"):
            for arm in sub[2:]:
                if is_node(arm) and arm[0] != "{}" and is_statement(arm):
                    yield (arm,)


def is_statement(node) -> bool:
    return node[0] in ("if", "while", "for", "do", "switch", "return", "=", "call",
                       "decl", "sdecl", "inc", "dec", "delete", "break", "continue",
                       "goto", "label", ";", "case", "default") or node[0].endswith("=")


def mentions(node, target) -> bool:
    return any(sub == target for sub in walk(node))


def strip_not_zero(cond):
    """`p`, `p != 0` and `0 != p` -> p; anything else unchanged."""
    if is_node(cond) and cond[0] == "!=" and len(cond) == 4:
        if cond[3] == ("i", "0"):
            return cond[2]
        if cond[2] == ("i", "0"):
            return cond[3]
    return cond


def negated(cond):
    """`!x`, `x == 0`, `0 == x` -> x; otherwise None."""
    if not is_node(cond):
        return None
    if cond[0] == "!" and len(cond) == 3:
        return cond[2]
    if cond[0] == "==" and len(cond) == 4:
        if cond[3] == ("i", "0"):
            return cond[2]
        if cond[2] == ("i", "0"):
            return cond[3]
    return None


def is_global(node) -> bool:
    """A global, a static member or a static local (helper_search spells all
    three `g`), possibly behind a member access or a subscript."""
    while is_node(node) and node[0] in (".", "[]"):
        node = node[2]
    return is_node(node) and node[0] == "g"


def assignment(stmt):
    """(target, value) of `t = v`, `auto t = v`; else None."""
    if not is_node(stmt):
        return None
    if stmt[0] == "=" and len(stmt) == 4:
        return stmt[2], stmt[3]
    if stmt[0] in ("decl",) and len(stmt) == 3:
        return ("l", stmt[1]), stmt[2]
    return None


def allocation(value) -> str | None:
    """The allocator a value comes from: `operator new(...)`, `malloc(...)`,
    a `new char[...]`/`new unsigned char[...]` byte block, or a call whose
    name says it allocates."""
    if not is_node(value):
        return None
    if value[0] == "call":
        name = value[1]
        if name in ALLOCATORS or short(name) in ALLOCATORS:
            return short(name)
        if re.search(r"(^|[a-z_])(Alloc|Allocate|alloc)\w*$", short(name)) and \
                not re.search(r"Free|Release", short(name)):
            return short(name)
    if value[0] == "new" and value[1] in ("char", "unsigned char", "signed char",
                                          "BYTE", "byte", "void"):
        return f"new {value[1]}[]"
    return None


def render(node) -> str:
    from homm3.analysis.helper_search import render as base_render
    text = base_render(node)
    return text if len(text) <= 220 else text[:217] + "..."


# --------------------------------------------------------------------------
# Detectors: each takes a function body and its kind and yields hits.

def find_new(body, kind="") -> Iterator[Hit]:
    for stmts in blocks(body):
        for index, stmt in enumerate(stmts):
            pair = assignment(stmt)
            if pair is None:
                continue
            target, value = pair
            alloc = allocation(value)
            if alloc is None:
                continue
            follow = stmts[index + 1] if index + 1 < len(stmts) else None
            if is_node(follow) and follow[0] == "if" and len(follow) >= 4 \
                    and strip_not_zero(follow[2]) == target:
                has_else = len(follow) >= 5
                yield Hit("new", f"{alloc}+if" + ("/else" if has_else else ""),
                          f"{render(stmt)}; {render(follow)}")
            elif is_node(follow) and follow[0] in ("=", "decl") and \
                    any(sub[0] == "?:" and len(sub) == 5 and
                        strip_not_zero(sub[2]) == target for sub in walk(follow)):
                yield Hit("new", f"{alloc}+?:", f"{render(stmt)}; {render(follow)}")
    for stmts in blocks(body):
        for index, stmt in enumerate(stmts[:-1]):
            pair = assignment(stmt)
            if pair is None or not is_node(pair[1]) or pair[1][0] != "new" \
                    or allocation(pair[1]):
                continue
            target, value = pair
            ctor_args = [k for k in value[2:] if is_node(k) and k[0] == "ctor" and len(k) > 2]
            follow = stmts[index + 1]
            if ctor_args or not is_node(follow):
                continue
            if follow[0] == "if" and strip_not_zero(follow[2]) == target and \
                    (any(s[0] == "call" and len(s) > 2 and s[2] == ("*", "", target)
                         and CTOR_NAMED.search(short(s[1])) for s in walk(follow[3]))
                     or sum(1 for s in walk(follow[3]) if s[0] == "=" and len(s) == 4
                            and is_node(s[2]) and s[2][0] == "." and
                            s[2][2] == ("*", "", target)) >= 2):
                yield Hit("new", "new+if-init", f"{render(stmt)}; {render(follow)}")
            elif follow[0] == "call" and len(follow) > 2 and follow[2] == ("*", "", target) \
                    and CTOR_NAMED.search(short(follow[1])):
                yield Hit("new", "new+init", f"{render(stmt)}; {render(follow)}")
    # `p = operator new(n) ? init(...) : 0` in one expression
    for sub in walk(body):
        if sub[0] == "?:" and len(sub) == 5 and sub[4] == ("i", "0"):
            cond = strip_not_zero(sub[2])
            if is_node(cond) and cond[0] == "=" and len(cond) == 4 and allocation(cond[3]):
                yield Hit("new", "assign?:", render(sub))


def find_delete(body, kind="") -> Iterator[Hit]:
    for sub in walk(body):
        if sub[0] == "call" and "::~" in sub[1]:
            yield Hit("delete", "explicit-dtor", render(sub))
    for stmts in blocks(body):
        for index, stmt in enumerate(stmts):
            if not (is_node(stmt) and stmt[0] == "call" and
                    (stmt[1] in FREES or short(stmt[1]) in FREES) and len(stmt) >= 3):
                continue
            freed = stmt[2]
            previous = stmts[index - 1] if index else None
            if is_node(previous) and previous[0] == "call" and len(previous) >= 3 \
                    and TEARDOWN.search(short(previous[1])) and \
                    (previous[2] == ("*", "", freed) or previous[2] == freed):
                yield Hit("delete", "teardown+free", f"{render(previous)}; {render(stmt)}")
            elif short(stmt[1]) in ("operator delete", "operator delete[]"):
                yield Hit("delete", "operator-delete", render(stmt))


def find_guard(body, kind="") -> Iterator[Hit]:
    for sub in walk(body):
        if sub[0] != "if" or len(sub) < 4:
            continue
        tested = negated(sub[2])
        if tested is None:
            continue
        mask = None
        if is_node(tested) and tested[0] == "&" and len(tested) == 4 and \
                is_node(tested[3]) and tested[3][0] == "i":
            mask, tested = tested[3], tested[2]
        if not is_global(tested):
            continue
        arm = sub[3]
        stmts = arm[2:] if is_node(arm) and arm[0] == "{}" else (arm,)
        for stmt in stmts[:3]:
            if not is_node(stmt) or len(stmt) != 4 or stmt[2] != tested:
                continue
            if mask is not None and stmt[0] == "|=" and stmt[3] == mask:
                yield Hit("guard", "bit-guard", render(sub)[:220])
                break
            if mask is None and stmt[0] == "=" and stmt[3] not in (("i", "0"), ("b", "false")):
                yield Hit("guard", "flag-guard", render(sub)[:220])
                break


def find_ctor(body, kind="") -> Iterator[Hit]:
    for sub in walk(body):
        if sub[0] == "=" and len(sub) == 4 and is_node(sub[2]) and sub[2][0] == "." \
                and VFPTR.search(short(sub[2][1])):
            yield Hit("ctor", "vfptr-store", render(sub))
        if sub[0] == "call" and short(sub[1]) in ("memset", "memset_") and len(sub) >= 3 \
                and sub[2] in (("this", ""), ("&", "", ("*", "", ("this", "")))):
            yield Hit("ctor", "memset-this", render(sub))
    for sub in walk(body):
        if sub[0] == "call" and CTOR_NAMED.search(short(sub[1])) and \
                kind in ("CONSTRUCTOR", "DESTRUCTOR"):
            label = "init-call-in-ctor" if kind == "CONSTRUCTOR" else "named-call-in-dtor"
            yield Hit("ctor", label, render(sub))
    if kind in ("CONSTRUCTOR", "DESTRUCTOR") and is_node(body) and body[0] == "{}":
        for stmt in body[2:]:
            if is_node(stmt) and stmt[0] == "ctor" and len(stmt) > 2:
                yield Hit("ctor", "ctor-call-stmt", render(stmt))
            if kind == "DESTRUCTOR" and is_node(stmt) and stmt[0] == "call" and \
                    "::~" in stmt[1]:
                yield Hit("ctor", "dtor-call-in-dtor", render(stmt))


def _sizeof_type(node) -> bool:
    return is_node(node) and node[0] == "sizeof"


def find_copy(body, kind="") -> Iterator[Hit]:
    for sub in walk(body):
        if sub[0] == "call" and short(sub[1]) in ("memcpy", "memmove", "CopyMemory") \
                and len(sub) == 5 and _sizeof_type(sub[4]):
            yield Hit("copy", "memcpy-sizeof", render(sub))
        if sub[0] == "call" and short(sub[1]) in ("memset", "ZeroMemory") and \
                len(sub) >= 4 and _sizeof_type(sub[-1]) and \
                sub[2] not in (("this", ""),):
            yield Hit("copy", "memset-sizeof", render(sub))
        if sub[0] == "for" and len(sub) >= 6:
            loop_body = sub[5]
            stmts = loop_body[2:] if is_node(loop_body) and loop_body[0] == "{}" else (loop_body,)
            if len(stmts) == 1 and is_node(stmts[0]) and stmts[0][0] == "=" and \
                    len(stmts[0]) == 4 and stmts[0][3] in (("i", "0"), ("b", "false")) \
                    and is_node(stmts[0][2]) and stmts[0][2][0] == "[]":
                yield Hit("copy", "zero-loop", render(sub))


def find_conversion(body, kind="") -> Iterator[Hit]:
    for sub in walk(body):
        if sub[0] == "?:" and len(sub) == 5:
            cond = strip_not_zero(sub[2])
            yes, no = sub[3], sub[4]
            if no == ("i", "0") and is_node(yes) and yes[0] in ("+", "-") and len(yes) == 4 \
                    and cond in (yes[2], yes[3]) and \
                    any(is_node(k) and k[0] == "i" for k in (yes[2], yes[3])):
                yield Hit("conversion", "null-guarded-adjust", render(sub))
            if (yes, no) in ((("i", "1"), ("i", "0")), (("b", "true"), ("b", "false"))):
                yield Hit("conversion", "cond-1-0", render(sub))
        if sub[0] == "!" and len(sub) == 3 and is_node(sub[2]) and sub[2][0] == "!":
            yield Hit("conversion", "not-not", render(sub))
        if sub[0] == "call" and short(sub[1]) in ("_ftol", "__ftol"):
            yield Hit("conversion", "ftol", render(sub))


def find_eh(body, kind="") -> Iterator[Hit]:
    for sub in walk(body):
        if sub[0] in ("decl", "l") and STATE_LOCAL.search(sub[1] or ""):
            yield Hit("eh", "state-local", render(sub))
        if sub[0] in ("MS_ASM_STMT", "ASM_STMT", "GCC_ASM_STMT"):
            yield Hit("eh", "asm", sub[0])
        if sub[0] == "call" and short(sub[1]) in ("_except_handler3", "__CxxFrameHandler",
                                                  "_local_unwind2", "_global_unwind2"):
            yield Hit("eh", "eh-runtime", render(sub))


def _switch_value(node):
    return node[2] if is_node(node) and node[0] == "switch" and len(node) >= 3 else None


def find_loop(body, kind="") -> Iterator[Hit]:
    for sub in walk(body):
        if sub[0] == "if" and len(sub) == 4:
            arm = sub[3]
            first = arm[2] if is_node(arm) and arm[0] == "{}" and len(arm) == 3 else arm
            if is_node(first) and first[0] == "do":
                yield Hit("loop", "if-do-while", render(sub))
    for stmts in blocks(body):
        for index in range(1, len(stmts)):
            loop = stmts[index]
            pair = assignment(stmts[index - 1])
            if pair is None or not is_node(loop) or loop[0] != "do" or len(loop) < 4:
                continue
            counter = pair[0]
            cond = loop[3]
            tests = is_node(cond) and cond[0] in ("<", "<=") and len(cond) == 4 and (
                counter in (cond[2], cond[3]) or
                any(is_node(k) and k[0] in ("++", "--") and k[2] == counter
                    for k in (cond[2], cond[3])))
            if tests:
                yield Hit("loop", "init-do-while", f"{render(stmts[index - 1])}; {render(loop)}")
    for stmts in blocks(body):
        for index in range(1, len(stmts)):
            value = _switch_value(stmts[index])
            previous = stmts[index - 1]
            if value is None or not is_node(previous) or previous[0] != "if":
                continue
            cond = previous[2]
            if any(s[0] in ("<", "<=") and len(s) == 4 and value in (s[2], s[3])
                   for s in walk(cond)):
                yield Hit("loop", "switch-range-test", render(previous))


DETECTORS = {"new": find_new, "delete": find_delete, "guard": find_guard,
             "ctor": find_ctor, "copy": find_copy, "conversion": find_conversion,
             "eh": find_eh, "loop": find_loop}


def scan(functions, families=FAMILIES) -> list[tuple]:
    rows = []
    for function in functions:
        for family in families:
            for hit in DETECTORS[family](function.body, function.kind):
                rows.append((function, hit))
    return rows


def main(argv=None) -> int:
    from homm3.analysis import helper_search as H
    from homm3.core import common
    parser = argparse.ArgumentParser(prog="homm3 compgen-search",
                                     description=__doc__.split("\n\n")[0])
    parser.add_argument("--family", type=lambda s: s.split(","), default=list(FAMILIES))
    parser.add_argument("--images", type=lambda s: s.split(","), default=None)
    parser.add_argument("--unit", action="append")
    parser.add_argument("--kind", action="append", help="only rows of this kind")
    score = parser.add_mutually_exclusive_group()
    score.add_argument("--exact", action="store_true")
    score.add_argument("--non-exact", action="store_true")
    parser.add_argument("--summary", action="store_true", help="counts per family and kind")
    parser.add_argument("--json", action="store_true")
    parser.add_argument("--limit", type=int, default=0)
    args = parser.parse_args(argv)
    for family in args.family:
        if family not in DETECTORS:
            parser.error(f"unknown family {family!r} (choose from {', '.join(FAMILIES)})")
    root = Path(common.HOMM3_DIR)
    functions = H.load(root, args.images)
    if args.unit:
        functions = [f for f in functions if f.units & set(args.unit)]
    if args.exact:
        functions = [f for f in functions if H._is_exact(f)]
    elif args.non_exact:
        functions = [f for f in functions if f.scores and not H._is_exact(f)]
    rows = scan(functions, args.family)
    if args.kind:
        rows = [r for r in rows if r[1].kind in args.kind]
    rows.sort(key=lambda r: (FAMILIES.index(r[1].family), r[1].kind, r[0].file, r[0].line))
    if args.summary:
        counts: dict = {}
        for function, hit in rows:
            key = (hit.family, hit.kind)
            counts.setdefault(key, [0, set()])
            counts[key][0] += 1
            counts[key][1].add(function.key)
        for (family, kind), (sites, funcs) in sorted(counts.items(),
                                                     key=lambda kv: FAMILIES.index(kv[0][0])):
            print(f"{family:11s} {kind:22s} {sites:5d} site(s) {len(funcs):5d} function(s)")
        return 0
    if args.limit:
        rows = rows[:args.limit]
    if args.json:
        print(json.dumps([{"family": h.family, "kind": h.kind, "text": h.text,
                           "function": f.name, "file": f.file, "line": f.line,
                           "va": f"0x{f.va:08x}" if f.va else None,
                           "dc": f"0x{f.dc:x}" if f.dc else None,
                           "mac": f"0x{f.mac:x}" if f.mac else None,
                           "scores": f.scores} for f, h in rows], indent=1))
        return 0
    for function, hit in rows:
        va = f"0x{function.va:08x}" if function.va else "-"
        print(f"{hit.family}/{hit.kind}  {function.where}  {function.name}  {va}  "
              f"{H._score(function)}\n    {hit.text}")
    return 0


if __name__ == "__main__":
    sys.exit(main())

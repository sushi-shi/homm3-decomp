"""homm3 null-constants - null pointer constants and the spelling of zero.

The tree's convention (docs/cleanup/null-constants.md) is the era's MSVC
style: `NULL` where zero is a null pointer, `0`, `FALSE` or `'\\0'` where it is
a number, a Boolean or a character. MSVC's C++ `NULL` is `0`, so respelling
one as the other leaves every object identical. This module parses every
unit of the three images with libclang and lists each zero by what it
becomes:

  homm3 null-constants extract [--images KEYS] [--jobs N] [UNIT...]
        Refresh the cached sites (build/null-constants/<image>/, keyed by the
        unit's quoted-include closure and its clang arguments).

  homm3 null-constants census [--images KEYS] [--kind K[,K...]] [--files]
                              [--json] [--limit N]
        Counts per kind and image (per file with --files), or every site.

  homm3 null-constants apply [--kind zero-pointer] [--file PATH...] [--dry-run]
        Respell the sites of one kind in place, then list the functions whose
        banked CUR is below their MAX in some image (the respelling resets
        their MAX to CUR; objects stay identical).

Kinds:

  zero-pointer    `0` written in the source and converted to a pointer or
                  pointer-to-member implicitly (assignment, initialization,
                  comparison, return, argument, default argument, member
                  initializer, aggregate element) -> `NULL`
  zero-cast       `0` under an explicit pointer cast, `(T *)0` (reported only)
  null-integer    `NULL` where the target is not a pointer: an integer, a
                  `BOOL`, a `WPARAM`/`LPARAM`, an index -> `0` or `FALSE`
  null-char       `NULL` converted to a character type -> `'\\0'`
  null-pointer    `NULL` converted to a pointer (the convention; counted)
  zero-other      a pointer conversion of a zero spelled otherwise (`0L`,
                  `0x0`, `'\\0'`): reviewed by hand
  char-zero       `0` meeting a character (a terminator): counted, either
  char-nul        `'\\0'` meeting a character      spelling is fine
  zero-dependent  `0` in a template whose target depends on a template
                  parameter (reported only; `NULL` there is not a site)

A zero produced by another macro (`DC_ADDRESS`, `VA_COMPGEN`, a project
`#define`) is not a site: its spelling belongs to the macro. A zero written
as a macro argument is a site that names the macro; the fill value of the
memset-shaped `MEMSET`/`MEMSET_LOCAL` (include/Game/va.h) stays `0`, as memset's
int argument would. Vendor code and
the VC6/MFC/SDK header mirror are not scanned. Sites inside templates carry
`template` (dependent types may hide a conversion).
"""
from __future__ import annotations

import argparse
from collections import Counter, defaultdict
from concurrent.futures import ProcessPoolExecutor
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys

SITES_VERSION = 5
SITES_DIR = "build/null-constants"
UNITS = {"game": "config/units.toml", "h3maped": "config/units.h3maped.toml",
         "h3ccmped": "config/units.h3ccmped.toml"}
KINDS = ("zero-pointer", "zero-cast", "null-integer", "null-char", "null-pointer",
         "zero-other", "zero-dependent", "char-zero", "char-nul")

# memset-shaped project macros (include/Game/va.h): their `value` is memset's
# fill byte, an int, whatever the destination's element type.
FILL_MACROS = {"MEMSET", "MEMSET_LOCAL"}

_TOKEN = re.compile(rb"[A-Za-z_][A-Za-z0-9_]*|[0-9][A-Za-z0-9_]*|'(?:\\.|[^'\\])*'")
_ZERO_SPELLINGS = re.compile(r"^(0+[uUlL]*|0[xX]0+[uUlL]*|'\\0+'|'\\x0+')$")
# Plain `char` (signed or not by /J) and wchar_t: text. `signed char` and
# `unsigned char` (BYTE) are small integers.
_CHAR_TYPES = {"CHAR_S", "CHAR_U", "WCHAR"}


# --------------------------------------------------------------------------
# Pure classification (unit-tested without libclang)

def token_at(data: bytes, offset: int) -> str:
    """The source token starting at `offset` ('' past the end)."""
    if offset > 0 and (data[offset - 1:offset].isalnum() or data[offset - 1:offset] == b"_"):
        return ""                                    # inside another token
    match = _TOKEN.match(data, offset)
    return match.group(0).decode("latin-1") if match else ""


def classify(spelling: str, target: str) -> str | None:
    """Kind of a zero literal spelled `spelling` that meets `target`:
    'pointer' (implicit conversion), 'cast' (explicit pointer cast), 'char'
    (a character type), or anything else (a non-pointer)."""
    if target == "dependent":                      # a template's unresolved context
        return "zero-dependent" if spelling == "0" else None
    pointer = target in ("pointer", "cast")
    if spelling == "NULL":
        if pointer:
            return "null-pointer"
        return "null-char" if target == "char" else "null-integer"
    if target == "char" and spelling in ("0", "'\\0'"):
        return "char-zero" if spelling == "0" else "char-nul"   # either is fine
    if spelling == "0":
        if target == "pointer":
            return "zero-pointer"
        if target == "cast":
            return "zero-cast"
        return None
    if pointer and _ZERO_SPELLINGS.match(spelling):
        return "zero-other"
    return None


def respell(data: bytes, sites, old: str, new: str) -> tuple[bytes, list]:
    """Replace the token `old` at each site offset with `new` (last first);
    returns the new bytes and the offsets whose token was not `old`."""
    bad = []
    out = data
    for offset in sorted(set(sites), reverse=True):
        if token_at(out, offset) != old:
            bad.append(offset)
            continue
        out = out[:offset] + new.encode() + out[offset + len(old):]
    return out, sorted(bad)


def line_column(data: bytes, offset: int) -> tuple[int, int]:
    line = data.count(b"\n", 0, offset) + 1
    return line, offset - (data.rfind(b"\n", 0, offset) + 1) + 1


# --------------------------------------------------------------------------
# libclang scan

def _file_location(ci):
    """clang_getFileLocation: a macro argument's spelling, a macro body's
    expansion - where the token was written in a project file."""
    import ctypes
    lib = ctypes.CDLL(ci.conf.lib._name)    # private prototypes, not cindex's
    function = lib.clang_getFileLocation
    function.argtypes = [ci.SourceLocation, ctypes.POINTER(ctypes.c_void_p),
                         ctypes.POINTER(ctypes.c_uint), ctypes.POINTER(ctypes.c_uint),
                         ctypes.POINTER(ctypes.c_uint)]
    function.restype = None
    name_of = lib.clang_getFileName
    name_of.argtypes = [ctypes.c_void_p]
    name_of.restype = ci._CXString
    get_cstring = lib.clang_getCString
    get_cstring.argtypes, get_cstring.restype = [ci._CXString], ctypes.c_char_p

    def locate(location):
        handle = ctypes.c_void_p()
        line, column, offset = ctypes.c_uint(), ctypes.c_uint(), ctypes.c_uint()
        function(location, ctypes.byref(handle), ctypes.byref(line),
                 ctypes.byref(column), ctypes.byref(offset))
        if not handle.value:
            return None, 0
        text = name_of(handle)                 # _CXString disposes itself
        name = get_cstring(text)
        name = name.decode() if isinstance(name, bytes) else name
        return name, offset.value
    return locate


def scan_unit(ci, source: Path, arguments, root: Path, skip=()) -> dict:
    """Zero-literal sites of one translation unit's project files."""
    root = root.resolve()
    skip = tuple(Path(s).resolve() for s in skip)
    project: dict = {}
    contents: dict = {}

    def relative(name):
        if name not in project:
            path = Path(name).resolve()
            inside = path.is_relative_to(root) and not any(path.is_relative_to(s) for s in skip)
            project[name] = path.relative_to(root).as_posix() if inside else None
        return project[name]

    def text_of(path):
        if path not in contents:
            contents[path] = (root / path).read_bytes()
        return contents[path]

    K = ci.CursorKind
    T = ci.TypeKind
    locate = _file_location(ci)
    from homm3.core.clang import parse_source
    unit = parse_source(ci.Index.create(), source, list(arguments))
    errors = [str(d) for d in unit.diagnostics if d.severity >= ci.Diagnostic.Error]
    function_kinds = {K.FUNCTION_DECL, K.CXX_METHOD, K.CONSTRUCTOR, K.DESTRUCTOR,
                      K.CONVERSION_FUNCTION, K.FUNCTION_TEMPLATE}
    template_kinds = {K.FUNCTION_TEMPLATE, K.CLASS_TEMPLATE,
                      K.CLASS_TEMPLATE_PARTIAL_SPECIALIZATION}
    casts = {K.CSTYLE_CAST_EXPR, K.CXX_STATIC_CAST_EXPR, K.CXX_REINTERPRET_CAST_EXPR,
             K.CXX_FUNCTIONAL_CAST_EXPR, K.CXX_CONST_CAST_EXPR}
    pointer_kinds = {T.POINTER, T.MEMBERPOINTER, T.BLOCKPOINTER, T.NULLPTR}

    def target_of(cursor_type) -> str:
        canonical = cursor_type.get_canonical()
        if canonical.kind in pointer_kinds:
            return "pointer"
        if canonical.kind.name in _CHAR_TYPES:
            return "char"
        return canonical.kind.name.lower()

    integers = {T.BOOL, T.CHAR_U, T.UCHAR, T.CHAR16, T.CHAR32, T.USHORT, T.UINT, T.ULONG,
                T.ULONGLONG, T.CHAR_S, T.SCHAR, T.WCHAR, T.SHORT, T.INT, T.LONG, T.LONGLONG,
                T.ENUM, T.FLOAT, T.DOUBLE, T.LONGDOUBLE}

    def resolved(cursor_type) -> str:
        """target_of, or 'dependent' for a type a template leaves open."""
        canonical = cursor_type.get_canonical()
        if canonical.kind in pointer_kinds or canonical.kind in integers:
            return target_of(cursor_type)
        return "dependent"

    def context_target(literal, parent, outer, chain, function, in_template) -> str:
        """The target a bare literal meets where libclang shows no conversion:
        an aggregate element (the syntactic initializer list) or a dependent
        context inside a template."""
        if parent is None:
            return "int"
        kind = parent.kind
        if kind == K.INIT_LIST_EXPR:
            operand = chain[chain.index(parent) + 1] if chain[-1] != parent else literal
            children = list(parent.get_children())
            position = next((i for i, c in enumerate(children) if c == operand), 0)
            aggregate = parent.type.get_canonical()
            if aggregate.kind in (T.CONSTANTARRAY, T.INCOMPLETEARRAY):
                return target_of(aggregate.element_type)
            fields = [f for f in aggregate.get_fields()]
            if position < len(fields):
                return target_of(fields[position].type)
            return "int"
        if kind in (K.VAR_DECL, K.PARM_DECL, K.FIELD_DECL):
            return target_of(parent.type)
        if kind == K.RETURN_STMT and function is not None and function[2] is not None:
            return target_of(function[2])
        if kind in (K.BINARY_OPERATOR, K.COMPOUND_ASSIGNMENT_OPERATOR):
            for child in parent.get_children():
                if child != literal and child.type.kind != T.INVALID:
                    return resolved(child.type) if in_template else target_of(child.type)
            return "int"
        if kind == K.CONSTRUCTOR:                     # a member initializer
            member = None
            for child in parent.get_children():
                if child.kind == K.MEMBER_REF and \
                        child.extent.start.offset < literal.extent.start.offset:
                    member = child
            if member is not None:
                return resolved(member.type) if in_template else target_of(member.type)
        if in_template and kind in (K.CALL_EXPR, K.CONDITIONAL_OPERATOR, K.CONSTRUCTOR,
                                    K.UNEXPOSED_EXPR):
            return "dependent"
        if kind == K.MEMBER_REF:
            return target_of(parent.type)
        return "int"

    sites: dict = {}

    def record(literal, chain, function, in_template):
        path, offset = locate(literal.location)
        if path is None:
            return
        rel = relative(path)
        if rel is None:
            return
        spelling = token_at(text_of(rel), offset)
        # A token written as a macro argument: the macro named where it expands.
        macro = None
        expansion = literal.location
        if expansion.file is not None and (expansion.file.name != path
                                           or expansion.offset != offset):
            where = relative(expansion.file.name)
            macro = token_at(text_of(where), expansion.offset) if where else "?"
        if spelling != "NULL" and not spelling[:1].isdigit() and not spelling.startswith("'"):
            return                                   # another macro's zero
        # The conversion: the first non-parenthesis ancestor.
        parents = [c for c in chain if c.kind != K.PAREN_EXPR]
        # An unexposed node of the literal's own type or of none converts
        # nothing (a template's parenthesized initializer list).
        while parents and parents[-1].kind == K.UNEXPOSED_EXPR and \
                parents[-1].type.get_canonical().kind in (literal.type.get_canonical().kind,
                                                          T.INVALID):
            parents.pop()
        parent = parents[-1] if parents else None
        outer = parents[-2] if len(parents) > 1 else None
        typed = None
        if parent is not None and parent.kind == K.UNEXPOSED_EXPR and outer is not None \
                and outer.kind in casts:              # part of an explicit cast
            target = "cast" if target_of(parent.type) == "pointer" else target_of(outer.type)
            typed = outer.type.spelling
            context = outer
        elif parent is not None and parent.kind == K.UNEXPOSED_EXPR:
            target = target_of(parent.type)
            typed = parent.type.spelling
            context = outer
        elif parent is not None and parent.kind in casts:
            target = "cast" if target_of(parent.type) == "pointer" else target_of(parent.type)
            typed = parent.type.spelling
            context = parent
        else:                                         # no conversion node
            target = context_target(literal, parent, outer, chain, function, in_template)
            context = parent
        kind = classify(spelling, target)
        if kind is None:
            return
        role = context.kind.name.lower() if context is not None else "-"
        other = None
        if context is not None and context.kind in (K.BINARY_OPERATOR,
                                                    K.COMPOUND_ASSIGNMENT_OPERATOR):
            try:
                role = f"{role}:{context.binary_operator.name}"
            except Exception:
                pass
            position = next((i for i, c in enumerate(chain) if c == context), None)
            operand = chain[position + 1] if position is not None and \
                position + 1 < len(chain) else literal
            for child in context.get_children():
                if child != operand:
                    other = child.type.spelling
        elif context is not None and context.kind in (K.VAR_DECL, K.FIELD_DECL, K.PARM_DECL):
            other = context.type.spelling
        key = (rel, offset)
        if key not in sites:
            line, column = line_column(text_of(rel), offset)
            sites[key] = {"file": rel, "offset": offset, "line": line, "column": column,
                          "spelling": spelling, "kind": kind, "role": role,
                          "type": typed, "other": other, "template": in_template,
                          "macro": macro,
                          "function": function[0] if function else None,
                          "function_name": function[1] if function else None}

    limit = sys.getrecursionlimit()
    sys.setrecursionlimit(max(limit, 20000))

    def visit(child, chain, function, in_template):
        kind = child.kind
        if kind == K.INTEGER_LITERAL or kind == K.CHARACTER_LITERAL:
            record(child, chain, function, in_template)
            return
        if kind in function_kinds and child.is_definition():
            try:
                mangled = child.mangled_name or ""
            except Exception:
                mangled = ""
            try:
                result = child.type.get_result()     # function templates too
            except Exception:
                result = None
            function = (mangled, child.displayname, result)
        inner = chain + [child]
        in_template = in_template or kind in template_kinds
        if not in_template and kind in function_kinds:   # out-of-class member of a template
            owner = child.semantic_parent
            in_template = owner is not None and owner.kind in template_kinds
        for grandchild in child.get_children():
            visit(grandchild, inner, function, in_template)

    try:
        for top in unit.cursor.get_children():
            location = top.location
            if location.file is None or relative(location.file.name) is None:
                continue
            visit(top, [], None, False)
    finally:
        sys.setrecursionlimit(limit)
    rows = sorted(sites.values(), key=lambda r: (r["file"], r["offset"]))
    return {"errors": len(errors), "first_errors": errors[:5], "sites": rows}


# --------------------------------------------------------------------------
# Extraction driver (one child process per image, as helper_search)

_CI = None


def _worker(job):
    global _CI
    source, arguments, root, skip, out, mark = job
    if _CI is None:
        from homm3.analysis.access_facts import load_cindex
        _CI = load_cindex()
    try:
        facts = scan_unit(_CI, Path(source), arguments, Path(root), skip)
    except Exception as error:                      # a unit clang cannot open
        facts = {"errors": 1, "first_errors": [f"{type(error).__name__}: {error}"],
                 "sites": []}
    facts["fingerprint"] = mark
    facts["source"] = str(Path(source).relative_to(root))
    Path(out).parent.mkdir(parents=True, exist_ok=True)
    temporary = f"{out}.{os.getpid()}.tmp"
    with open(temporary, "w", encoding="utf-8") as handle:
        json.dump(facts, handle, separators=(",", ":"))
    os.replace(temporary, out)
    return facts["source"], facts["errors"], len(facts["sites"])


def sites_path(root: Path, image: str, source: str) -> Path:
    return root / SITES_DIR / image / (source.replace("/", "__") + ".json")


def _fingerprint(closure: str, arguments) -> str:
    text = f"{SITES_VERSION}\0{' '.join(map(str, arguments))}\0{closure}"
    return hashlib.sha256(text.encode()).hexdigest()


def extract_image(root: Path, image: str, jobs: int, only=()) -> dict:
    from homm3.analysis.enum_contexts import closure_hash, image_units
    from homm3.core.compiler_profile import Profiles
    from homm3.core.project import Project
    profiles = Profiles(Project(root))
    if profiles.mirror is None:
        sys.exit("VC6 header mirror unavailable; run a build first")
    skip = [str(profiles.mirror), str(root / "vendor"), str(root / "build")]
    cache: dict = {}
    hashes: dict = {}
    todo, fresh = [], 0
    for source in image_units(root, image):
        if only and Path(source).stem not in only:
            continue
        arguments = [*profiles.for_source(root / source), "-fsyntax-only", "-ferror-limit=0"]
        mark = _fingerprint(closure_hash(root, source, cache, hashes), arguments)
        out = sites_path(root, image, source)
        if out.is_file():
            try:
                if json.loads(out.read_text(encoding="utf-8")).get("fingerprint") == mark:
                    fresh += 1
                    continue
            except ValueError:
                pass
        todo.append((str(root / source), arguments, str(root), skip, str(out), mark))
    summary = {"image": image, "fresh": fresh, "parsed": 0, "errors": 0, "error units": []}
    if todo:
        with ProcessPoolExecutor(max_workers=max(1, jobs)) as pool:
            for source, errors, _count in pool.map(_worker, todo, chunksize=1):
                summary["parsed"] += 1
                summary["errors"] += errors
                if errors:
                    summary["error units"].append(f"{source} ({errors})")
    return summary


def extract(root: Path, jobs: int, images=None, only=()) -> int:
    from homm3.core import images as images_module
    status = 0
    for image in images or UNITS:
        environment = dict(os.environ)
        environment[images_module.IMAGE_ENV] = image
        command = [sys.executable, "-m", "homm3.analysis.null_constants", "extract",
                   "--image-run", image, "--jobs", str(jobs), *only]
        status |= subprocess.run(command, env=environment, cwd=root).returncode
    return status


# --------------------------------------------------------------------------
# Loading, scores and reports

def load(root: Path, images=None) -> list[dict]:
    """Every site, deduplicated across units and images; each carries the
    `images` and `units` that compile it."""
    merged: dict = {}
    for image in images or UNITS:
        directory = root / SITES_DIR / image
        if not directory.is_dir():
            continue
        for path in sorted(directory.glob("*.json")):
            data = json.loads(path.read_text(encoding="utf-8"))
            unit = Path(data.get("source", path.stem)).stem
            for row in data["sites"]:
                key = (row["file"], row["offset"])
                site = merged.get(key)
                if site is None:
                    site = dict(row, images=set(), units=set())
                    merged[key] = site
                elif row["kind"] != site["kind"] and row["kind"] not in site.get("also", ()):
                    site.setdefault("also", []).append(row["kind"])
                site["images"].add(image)
                site["units"].add(unit)
    return sorted(merged.values(), key=lambda s: (s["file"], s["offset"]))


def attach_scores(root: Path, sites: list[dict]) -> None:
    """`scores`: image -> (banked CUR, MAX) of each site's enclosing function."""
    from homm3.analysis.helper_search import ledger_key, load_ledger
    ledger = load_ledger(root)
    for site in sites:
        site["scores"] = {}
        mangled = site.get("function")
        if not mangled:
            continue
        for image in site["images"]:
            table = ledger.get(image, {})
            score = table.get(ledger_key(mangled)) or table.get(ledger_key(mangled).lower())
            if score:
                site["scores"][image] = (score[1], score[2])


# Kinds that are open debt: each is respelled (NULL, 0, FALSE) or reviewed.
OPEN_KINDS = ("zero-pointer", "zero-cast", "zero-other", "null-integer", "null-char")


def open_sites(root: Path) -> list[dict] | None:
    """The `homm3 debt` row: sites of the open kinds, minus the memset fill
    values of MEMSET/MEMSET_LOCAL; None when nothing is extracted."""
    if not (root / SITES_DIR).is_dir():
        return None
    return [s for s in load(root) if s["kind"] in OPEN_KINDS
            and s.get("macro") not in FILL_MACROS]


def below_max(site: dict) -> bool:
    return any(cur < mx for cur, mx in site.get("scores", {}).values())


def _where(site) -> str:
    return f"{site['file']}:{site['line']}:{site['column']}"


def cmd_census(root: Path, args) -> int:
    sites = load(root, args.images)
    if args.kind:
        sites = [s for s in sites if s["kind"] in args.kind]
    if args.file:
        sites = [s for s in sites if s["file"] in args.file]
    attach_scores(root, sites)
    if args.json:
        rows = sites[:args.limit] if args.limit else sites
        print(json.dumps([dict(s, images=sorted(s["images"]), units=sorted(s["units"]))
                          for s in rows], indent=1))
        return 0
    if args.sites:
        rows = sites[:args.limit] if args.limit else sites
        for site in rows:
            flags = " template" if site["template"] else ""
            flags += " below-max" if below_max(site) else ""
            flags += f" macro:{site['macro']}" if site.get("macro") else ""
            print(f"{site['kind']:13s} {_where(site)}  {site['role']}  "
                  f"{site.get('type') or site.get('other') or '-'}  "
                  f"[{','.join(sorted(site['images']))}]{flags}  {site.get('function_name') or '-'}")
        return 0
    by_kind = Counter()
    by_image = Counter()
    by_role = Counter()
    by_file = defaultdict(Counter)
    for site in sites:
        by_kind[site["kind"]] += 1
        for image in site["images"]:
            by_image[(site["kind"], image)] += 1
        by_role[(site["kind"], site["role"])] += 1
        by_file[site["file"]][site["kind"]] += 1
    images = list(args.images or UNITS)
    print(f"{'kind':14s} {'sites':>6s} " + " ".join(f"{i:>9s}" for i in images)
          + "  template below-max")
    for kind in KINDS:
        if not by_kind[kind]:
            continue
        group = [s for s in sites if s["kind"] == kind]
        print(f"{kind:14s} {by_kind[kind]:6d} "
              + " ".join(f"{by_image[(kind, i)]:9d}" for i in images)
              + f"  {sum(1 for s in group if s['template']):8d} "
              f"{sum(1 for s in group if below_max(s)):9d}")
    if args.roles:
        print()
        for (kind, role), count in sorted(by_role.items(), key=lambda kv: (kv[0][0], -kv[1])):
            print(f"{kind:14s} {role:40s} {count:6d}")
    if args.files:
        print()
        for path in sorted(by_file):
            counts = by_file[path]
            print(f"{path:60s} " + " ".join(f"{k}={counts[k]}" for k in KINDS if counts[k]))
    return 0


def cmd_apply(root: Path, args) -> int:
    kind = args.kind[0] if args.kind else "zero-pointer"
    replacements = {"zero-pointer": ("0", "NULL")}
    if kind not in replacements:
        sys.exit(f"apply respells only {', '.join(replacements)} (others by hand)")
    old, new = replacements[kind]
    sites = [s for s in load(root, args.images) if s["kind"] == kind and not s.get("also")]
    if args.file:
        sites = [s for s in sites if s["file"] in args.file]
    if not args.templates:
        sites = [s for s in sites if not s["template"]]
    kept = [s for s in sites if s.get("macro") in FILL_MACROS]
    sites = [s for s in sites if s.get("macro") not in FILL_MACROS]
    for site in kept:
        print(f"kept (memset fill value of {site['macro']}) {_where(site)}")
    attach_scores(root, sites)
    resets = [s for s in sites if below_max(s)]
    todo = sites
    by_file = defaultdict(list)
    for site in todo:
        by_file[site["file"]].append(site["offset"])
    changed = 0
    for path, offsets in sorted(by_file.items()):
        data = (root / path).read_bytes()
        out, bad = respell(data, offsets, old, new)
        for offset in bad:
            line, column = line_column(data, offset)
            print(f"[null-constants] stale site {path}:{line}:{column} (re-extract)",
                  file=sys.stderr)
        count = len(set(offsets)) - len(bad)
        changed += count
        print(f"{path}: {count} site(s)")
        if not args.dry_run and out != data:
            (root / path).write_bytes(out)
    for site in resets:
        scores = " ".join(f"{i}:{c:.1f}/{m:.1f}" for i, (c, m) in sorted(site["scores"].items()))
        print(f"MAX resets {_where(site)}  {site.get('function_name')}  {scores}")
    print(f"[null-constants] {changed} site(s) respelled{' (dry run)' if args.dry_run else ''}, "
          f"{len({s.get('function') for s in resets})} function(s) below MAX (MAX resets to CUR)")
    return 0


def main(argv=None) -> int:
    from homm3.core import common
    parser = argparse.ArgumentParser(prog="homm3 null-constants",
                                     description=__doc__.split("\n\n")[0])
    sub = parser.add_subparsers(dest="command")
    p = sub.add_parser("extract", help="refresh the cached sites")
    p.add_argument("--images", type=lambda s: s.split(","), default=None)
    p.add_argument("--jobs", type=int, default=4)
    p.add_argument("--image-run", metavar="IMAGE", help=argparse.SUPPRESS)
    p.add_argument("units", nargs="*")
    for name in ("census", "apply"):
        p = sub.add_parser(name)
        p.add_argument("--images", type=lambda s: s.split(","), default=None)
        p.add_argument("--kind", type=lambda s: s.split(","), default=None)
        p.add_argument("--file", action="append", help="only sites in this file")
        if name == "census":
            p.add_argument("--files", action="store_true", help="counts per file")
            p.add_argument("--roles", action="store_true", help="counts per context")
            p.add_argument("--sites", action="store_true", help="list every site")
            p.add_argument("--json", action="store_true")
            p.add_argument("--limit", type=int, default=0)
        else:
            p.add_argument("--templates", action="store_true", help="include template sites")
            p.add_argument("--dry-run", action="store_true")
    args = parser.parse_args(argv)
    root = Path(common.HOMM3_DIR)
    if getattr(args, "image_run", None):
        summary = extract_image(root, args.image_run, args.jobs, set(args.units))
        print(f"[null-constants] {summary['image']}: {summary['parsed']} unit(s) parsed, "
              f"{summary['fresh']} fresh, {summary['errors']} clang error(s)")
        for unit in summary["error units"][:12]:
            print(f"[null-constants]   {unit}")
        return 0
    if args.command == "extract":
        return extract(root, args.jobs, args.images, args.units)
    if args.command == "census":
        return cmd_census(root, args)
    if args.command == "apply":
        return cmd_apply(root, args)
    parser.print_help()
    return 2


if __name__ == "__main__":
    sys.exit(main())

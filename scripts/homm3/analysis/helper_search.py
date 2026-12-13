"""homm3 helper-search - find helper bodies written out by hand elsewhere.

A helper recovered in one function is often still pasted, field by field, in
another; and logic repeated across functions may be one helper nobody has
recovered yet. This module parses every unit of the three images with
libclang (bodies included), reduces each function body to a normalized tree
and searches it three ways:

  homm3 helper-search extract [--images KEYS] [--jobs N] [UNIT...]
        Refresh the cached trees (build/helper-search/<image>/, keyed by the
        unit's quoted-include closure and its clang arguments).

  homm3 helper-search helpers [--min-size N] [--helper SUBSTR] [--json] [--limit N]
        Direction 1. Each small helper body (a returned expression, a void
        statement list, an if/else return pair) becomes a pattern whose
        parameters and `this` object are metavariables; every expression
        subtree and statement run of every other function is unified with
        it. Rows rank matches by the pattern's concrete size and carry the
        caller's retail VA, ledger score, and the Mac and Dreamcast evidence
        (`--evidence`): a Mac call from the caller's paired body to the
        helper's paired body, a Dreamcast call, or a Dreamcast inline row
        attributed to the helper's definition.

  homm3 helper-search clusters [--min-size N] [--min-functions K] [--json]
        Direction 3. Statement subtrees and short statement runs whose
        canonical form (locals and parameters renamed by first use) recurs in
        K or more functions, maximal clusters first, minus those an existing
        helper already explains.

  homm3 helper-search dc-orphans [--max-size BYTES] [--json]
        Direction 2. Dreamcast procedures that no source DC_ADDRESS claims and
        that docs/reference/original-function-names.tsv does not place, with
        their Dreamcast callers mapped to source functions.

Normalization: implicit casts, explicit casts and parentheses vanish; named
enumerators fold to their values and integer literals to decimal; `a > b`
becomes `b < a`; member access spells its object (`p->m` is `(*p).m`, an
implicit or explicit `this` is `*this`); calls name their callee and carry
the object as the first operand; `+ * & | ^ == != && ||` unify in either
operand order. Trees are lists `[kind, attr, child...]`.

  homm3 helper-search deficits [--unit U] [--caller S] [--callee S] [--json]
        Callees a caller's Mac or Dreamcast body calls more often than our
        source does (constructors and destructors included: filter them by
        hand), minus deficits an outer source helper already represents.

Every row is a lead for review against Mac and Dreamcast, never proof by
itself: Dreamcast is an older build whose helpers can differ, and the
evidence counts calls per caller, not per site.
"""
from __future__ import annotations

import argparse
from collections import Counter, defaultdict
from concurrent.futures import ProcessPoolExecutor
from dataclasses import dataclass, field
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys
from typing import Any, Iterable, Iterator

from homm3.core.claim_macros import LOC_LINE_RE

TREES_VERSION = 5
TREES_DIR = "build/helper-search"
UNITS = {"game": "config/units.toml", "h3maped": "config/units.h3maped.toml",
         "h3ccmped": "config/units.h3ccmped.toml"}

# --------------------------------------------------------------------------
# Tree construction (libclang)

COMMUTATIVE = frozenset({"+", "*", "&", "|", "^", "==", "!=", "&&", "||"})
_BINARY = {
    "Mul": "*", "Div": "/", "Rem": "%", "Add": "+", "Sub": "-", "Shl": "<<",
    "Shr": ">>", "LT": "<", "GT": ">", "LE": "<=", "GE": ">=", "EQ": "==",
    "NE": "!=", "And": "&", "Xor": "^", "Or": "|", "LAnd": "&&", "LOr": "||",
    "Assign": "=", "MulAssign": "*=", "DivAssign": "/=", "RemAssign": "%=",
    "AddAssign": "+=", "SubAssign": "-=", "ShlAssign": "<<=", "ShrAssign": ">>=",
    "AndAssign": "&=", "XorAssign": "^=", "OrAssign": "|=", "Comma": ",",
    "PtrMemD": ".*", "PtrMemI": "->*",
}
_SWAPPED = {">": "<", ">=": "<="}
_PREFIX_OPS = ("++", "--", "-", "+", "!", "~", "*", "&")


def parse_int(text: str):
    text = text.rstrip("uUlL").replace("i64", "")
    try:
        if text[:2] in ("0x", "0X"):
            return int(text, 16)
        if len(text) > 1 and text[0] == "0" and text.isdigit():
            return int(text, 8)
        return int(text)
    except ValueError:
        return None


def simplify(node: list) -> list:
    """Fold `*&x` and `&*x`."""
    if len(node) == 3 and node[0] in ("*", "&"):
        child = node[2]
        if isinstance(child, list) and len(child) == 3 and child[0] == \
                ("&" if node[0] == "*" else "*"):
            return child[2]
    return node


def _evaluator(ci):
    """clang_Cursor_Evaluate as an integer reader (macro-expanded literals
    have no tokens of their own)."""
    import ctypes
    lib = ci.conf.lib
    try:
        evaluate = lib.clang_Cursor_Evaluate
        kind_of = lib.clang_EvalResult_getKind
        as_long = lib.clang_EvalResult_getAsLongLong
        dispose = lib.clang_EvalResult_dispose
    except AttributeError:
        return lambda cursor: None
    evaluate.argtypes, evaluate.restype = [ci.Cursor], ctypes.c_void_p
    kind_of.argtypes, kind_of.restype = [ctypes.c_void_p], ctypes.c_int
    as_long.argtypes, as_long.restype = [ctypes.c_void_p], ctypes.c_longlong
    dispose.argtypes, dispose.restype = [ctypes.c_void_p], None

    def read(cursor):
        result = evaluate(cursor)
        if not result:
            return None
        try:
            return as_long(result) if kind_of(result) == 1 else None   # CXEval_Int
        finally:
            dispose(result)
    return read


class Builder:
    """Converts libclang cursors of one translation unit into trees."""

    STRIP = None  # filled lazily with the cursor kinds that vanish

    def __init__(self, ci, relative):
        self.ci = ci
        self.relative = relative
        K = ci.CursorKind
        self.K = K
        self.transparent = {K.UNEXPOSED_EXPR, K.PAREN_EXPR}
        self.casts = {K.CSTYLE_CAST_EXPR, K.CXX_STATIC_CAST_EXPR,
                      K.CXX_REINTERPRET_CAST_EXPR, K.CXX_CONST_CAST_EXPR,
                      K.CXX_DYNAMIC_CAST_EXPR, K.CXX_FUNCTIONAL_CAST_EXPR}
        self.noise = {K.TYPE_REF, K.TEMPLATE_REF, K.NAMESPACE_REF, K.OVERLOADED_DECL_REF}
        self.params: dict[str, int] = {}
        self._qual: dict[Any, str] = {}
        self._evaluate = _evaluator(ci)

    # names ---------------------------------------------------------------
    def qualified(self, decl) -> str:
        key = decl.get_usr() or f"{decl.spelling}@{decl.location.line}"
        if key in self._qual:
            return self._qual[key]
        parts = [decl.spelling or "?"]
        parent = decl.semantic_parent
        K = self.K
        while parent is not None and parent.kind not in (K.TRANSLATION_UNIT,):
            if parent.kind in (K.NAMESPACE, K.CLASS_DECL, K.STRUCT_DECL, K.UNION_DECL,
                               K.CLASS_TEMPLATE, K.ENUM_DECL,
                               K.CLASS_TEMPLATE_PARTIAL_SPECIALIZATION):
                if parent.kind != K.ENUM_DECL:
                    parts.append(parent.spelling or "{anon}")
            else:
                break
            parent = parent.semantic_parent
        name = "::".join(reversed(parts))
        self._qual[key] = name
        return name

    def _children(self, cursor) -> list:
        return [c for c in cursor.get_children() if c.kind not in self.noise]

    def _unwrap(self, cursor):
        while cursor.kind in self.transparent:
            kids = self._children(cursor)
            if len(kids) != 1:
                break
            cursor = kids[0]
        return cursor

    def _tokens(self, cursor) -> list[str]:
        try:
            return [t.spelling for t in cursor.get_tokens()]
        except Exception:                       # tokens of a broken extent
            return []

    # objects ---------------------------------------------------------------
    def obj(self, base) -> list:
        """The object a member access or member call reads."""
        if base is None:
            return ["*", "", ["this", ""]]
        inner = self._unwrap(base)
        if inner.kind == self.K.CXX_THIS_EXPR:
            return ["*", "", ["this", ""]]
        tree = self.expr(base)
        pointer = base.type.get_canonical().kind == self.ci.TypeKind.POINTER
        return simplify(["*", "", tree]) if pointer else tree

    # expressions -------------------------------------------------------------
    def expr(self, cursor) -> list:
        K = self.K
        kind = cursor.kind
        if kind in self.transparent:
            kids = self._children(cursor)
            if len(kids) == 1:
                return self.expr(kids[0])
            if not kids:
                return ["?", cursor.spelling]
            return ["?", cursor.spelling, *[self.expr(k) for k in kids]]
        if kind in self.casts:
            kids = self._children(cursor)
            if kids:
                return self.expr(kids[-1])
            return ["?", "cast"]
        if kind == K.INTEGER_LITERAL:
            value = self._evaluate(cursor)
            if value is None:
                toks = self._tokens(cursor)
                value = parse_int(toks[0]) if toks else None
            return ["i", str(value) if value is not None else "?"]
        if kind == K.CHARACTER_LITERAL:
            toks = self._tokens(cursor)
            text = toks[0] if toks else "?"
            if len(text) == 3 and text[0] == "'" and text[2] == "'":
                return ["i", str(ord(text[1]))]
            return ["c", text]
        if kind == K.FLOATING_LITERAL:
            toks = self._tokens(cursor)
            return ["f", toks[0] if toks else "?"]
        if kind == K.STRING_LITERAL:
            return ["s", cursor.spelling]
        if kind == K.CXX_BOOL_LITERAL_EXPR:
            toks = self._tokens(cursor)
            return ["b", toks[0] if toks else "?"]
        if kind in (K.CXX_NULL_PTR_LITERAL_EXPR, K.GNU_NULL_EXPR):
            return ["i", "0"]
        if kind == K.CXX_THIS_EXPR:
            return ["this", ""]
        if kind == K.DECL_REF_EXPR:
            return self.decl_ref(cursor)
        if kind == K.MEMBER_REF_EXPR:
            ref = cursor.referenced
            kids = self._children(cursor)
            if ref is not None and ref.kind == K.VAR_DECL:          # static member
                return ["g", self.qualified(ref)]
            name = self.qualified(ref) if ref is not None else cursor.spelling
            return [".", name, self.obj(kids[0] if kids else None)]
        if kind == K.CALL_EXPR:
            return self.call(cursor)
        if kind in (K.BINARY_OPERATOR, K.COMPOUND_ASSIGNMENT_OPERATOR):
            kids = self._children(cursor)
            try:
                op = _BINARY.get(cursor.binary_operator.name, cursor.binary_operator.name)
            except Exception:
                op = "?op"
            if len(kids) != 2:
                return ["?", op, *[self.expr(k) for k in kids]]
            left, right = self.expr(kids[0]), self.expr(kids[1])
            if op in _SWAPPED:
                return [_SWAPPED[op], "", right, left]
            return [op, "", left, right]
        if kind == K.UNARY_OPERATOR:
            kids = self._children(cursor)
            if len(kids) != 1:
                return ["?", "unary", *[self.expr(k) for k in kids]]
            toks = self._tokens(cursor)
            child_start = kids[0].extent.start.offset
            prefix = cursor.extent.start.offset < child_start
            op = (toks[0] if prefix else "post" + toks[-1]) if toks else "?u"
            if op.startswith("post") and op not in ("post++", "post--"):
                op = "?u"
            return simplify([op, "", self.expr(kids[0])])
        if kind == K.ARRAY_SUBSCRIPT_EXPR:
            kids = self._children(cursor)
            return ["[]", "", *[self.expr(k) for k in kids]]
        if kind == K.CONDITIONAL_OPERATOR:
            return ["?:", "", *[self.expr(k) for k in self._children(cursor)]]
        if kind == K.CXX_UNARY_EXPR:
            return ["sizeof", " ".join(self._tokens(cursor))]
        if kind == K.CXX_NEW_EXPR:
            return ["new", cursor.type.get_pointee().spelling,
                    *[self.expr(k) for k in self._children(cursor)]]
        if kind == K.CXX_DELETE_EXPR:
            return ["delete", "", *[self.expr(k) for k in self._children(cursor)]]
        return [kind.name, cursor.spelling, *[self.expr(k) for k in self._children(cursor)]]

    def decl_ref(self, cursor) -> list:
        K = self.K
        ref = cursor.referenced
        if ref is None:
            return ["?", cursor.spelling]
        if ref.kind == K.ENUM_CONSTANT_DECL:
            return ["i", str(ref.enum_value)]
        if ref.kind == K.PARM_DECL:
            key = f"{ref.spelling}@{ref.location.offset}"
            if key in self.params:
                return ["p", str(self.params[key])]
            return ["l", ref.spelling]
        if ref.kind == K.VAR_DECL:
            parent = ref.semantic_parent
            local = parent is not None and parent.kind in (
                K.FUNCTION_DECL, K.CXX_METHOD, K.CONSTRUCTOR, K.DESTRUCTOR,
                K.FUNCTION_TEMPLATE, K.CONVERSION_FUNCTION)
            if local and ref.storage_class != self.ci.StorageClass.STATIC:
                return ["l", ref.spelling]
            return ["g", self.qualified(ref)]
        if ref.kind in (K.FUNCTION_DECL, K.CXX_METHOD, K.FUNCTION_TEMPLATE):
            return ["fn", self.qualified(ref)]
        return ["g", self.qualified(ref)]

    def call(self, cursor) -> list:
        K = self.K
        ref = cursor.referenced
        kids = self._children(cursor)
        if ref is None:
            return ["callp", "", *[self.expr(k) for k in kids]]
        name = self.qualified(ref)
        usr = ref.get_usr()
        if ref.kind == K.CONSTRUCTOR:
            return ["ctor", name, *[self.expr(k) for k in kids]]
        operands: list = []
        callee_seen = False
        for child in kids:
            inner = self._unwrap(child)
            if not callee_seen and inner.kind in (K.DECL_REF_EXPR, K.MEMBER_REF_EXPR) \
                    and inner.referenced is not None and inner.referenced.get_usr() == usr:
                callee_seen = True
                if inner.kind == K.MEMBER_REF_EXPR:
                    base = self._children(inner)
                    operands.insert(0, self.obj(base[0] if base else None))
                continue
            operands.append(self.expr(child))
        if not callee_seen and ref.kind == K.CXX_METHOD and not ref.is_static_method():
            operands.insert(0, self.obj(None))
        return ["call", name, *operands]

    # statements --------------------------------------------------------------
    def stmt(self, cursor) -> list:
        K = self.K
        kind = cursor.kind
        if kind == K.COMPOUND_STMT:
            out: list = ["{}", ""]
            for child in self._children(cursor):
                if child.kind == K.DECL_STMT:
                    out.extend(self.decls(child))
                else:
                    out.append(self.stmt(child))
            return out
        if kind == K.DECL_STMT:
            items = self.decls(cursor)
            return items[0] if len(items) == 1 else ["{}", "decls", *items]
        if kind == K.RETURN_STMT:
            return ["return", "", *[self.expr(k) for k in self._children(cursor)]]
        simple = {K.IF_STMT: "if", K.WHILE_STMT: "while", K.DO_STMT: "do",
                  K.FOR_STMT: "for", K.SWITCH_STMT: "switch", K.CASE_STMT: "case",
                  K.DEFAULT_STMT: "default", K.LABEL_STMT: "label"}
        if kind in simple:
            parts = []
            for child in self._children(cursor):
                if child.kind.is_statement() or child.kind == K.DECL_STMT:
                    parts.append(self.stmt(child))
                else:
                    parts.append(self.expr(child))
            return [simple[kind], cursor.spelling if kind == K.LABEL_STMT else "", *parts]
        if kind == K.BREAK_STMT:
            return ["break", ""]
        if kind == K.CONTINUE_STMT:
            return ["continue", ""]
        if kind == K.NULL_STMT:
            return [";", ""]
        if kind == K.GOTO_STMT:
            return ["goto", cursor.spelling]
        if kind.is_statement() and not kind.is_expression():
            return [kind.name, "", *[self.stmt(k) if k.kind.is_statement() and not
                                     k.kind.is_expression() else self.expr(k)
                                     for k in self._children(cursor)]]
        tree = self.expr(cursor)
        if tree[0] in ("post++", "++"):
            return ["inc", "", tree[2]]
        if tree[0] in ("post--", "--"):
            return ["dec", "", tree[2]]
        return tree

    def decls(self, cursor) -> list:
        K = self.K
        out = []
        for var in self._children(cursor):
            if var.kind != K.VAR_DECL:
                out.append([var.kind.name, var.spelling])
                continue
            inits = [k for k in self._children(var) if k.kind.is_expression()]
            node = ["decl", var.spelling]
            if var.storage_class == self.ci.StorageClass.STATIC:
                node = ["sdecl", var.spelling]
            if inits:
                init = self.expr(inits[-1])
                if not (init[0] == "ctor" and len(init) == 2):
                    node.append(init)
            out.append(node)
        return out

    # functions ---------------------------------------------------------------
    def function(self, cursor) -> dict | None:
        K = self.K
        body = None
        inits = []
        params = []
        pending_member = None
        for child in cursor.get_children():
            if child.kind == K.PARM_DECL:
                params.append(child)
            elif child.kind == K.COMPOUND_STMT:
                body = child
            elif child.kind == K.MEMBER_REF and cursor.kind == K.CONSTRUCTOR:
                pending_member = child
            elif cursor.kind == K.CONSTRUCTOR and child.kind.is_expression() \
                    and pending_member is not None:
                target = [".", self.qualified(pending_member.referenced)
                          if pending_member.referenced is not None
                          else pending_member.spelling, ["*", "", ["this", ""]]]
                value = self.expr(child)
                if not (value[0] == "ctor" and len(value) == 2):
                    inits.append(["=", "init", target, value])
                pending_member = None
        if body is None:
            return None
        self.params = {f"{p.spelling}@{p.location.offset}": i for i, p in enumerate(params)}
        tree = self.stmt(body)
        if inits:
            tree = ["{}", "", *inits, *tree[2:]]
        start, end = cursor.extent.start, cursor.extent.end
        parent = cursor.semantic_parent
        lexical = cursor.lexical_parent
        record_kinds = (K.CLASS_DECL, K.STRUCT_DECL, K.UNION_DECL, K.CLASS_TEMPLATE)
        try:
            mangled = cursor.mangled_name
        except Exception:
            mangled = ""
        return {
            "name": self.qualified(cursor),
            "display": cursor.displayname,
            "mangled": mangled or "",
            "file": self.relative(start.file.name),
            "line": start.line,
            "end": end.line,
            "kind": cursor.kind.name,
            "method": parent is not None and parent.kind in record_kinds,
            "static": cursor.kind == K.CXX_METHOD and cursor.is_static_method(),
            "in_class": lexical is not None and lexical.kind in record_kinds,
            "params": [p.spelling for p in params],
            "result": cursor.result_type.spelling,
            "body": tree,
        }


FUNCTION_KINDS_NAMES = ("FUNCTION_DECL", "CXX_METHOD", "CONSTRUCTOR", "DESTRUCTOR",
                        "FUNCTION_TEMPLATE", "CONVERSION_FUNCTION")


def scan_unit(ci, source: Path, arguments, root: Path, skip=()) -> dict:
    """Function trees of one translation unit's project definitions."""
    root = root.resolve()
    skip = tuple(Path(s).resolve() for s in skip)
    project: dict = {}

    def relative(name):
        if name not in project:
            path = Path(name).resolve()
            inside = path.is_relative_to(root) and not any(path.is_relative_to(s) for s in skip)
            project[name] = path.relative_to(root).as_posix() if inside else None
        return project[name]

    from homm3.core.clang import parse_source
    unit = parse_source(ci.Index.create(), source, list(arguments))
    errors = [str(d) for d in unit.diagnostics if d.severity >= ci.Diagnostic.Error]
    builder = Builder(ci, relative)
    K = ci.CursorKind
    functions = {getattr(K, n) for n in FUNCTION_KINDS_NAMES}
    containers = {K.NAMESPACE, K.CLASS_DECL, K.STRUCT_DECL, K.UNION_DECL, K.CLASS_TEMPLATE,
                  K.LINKAGE_SPEC, K.UNEXPOSED_DECL}
    records = []
    limit = sys.getrecursionlimit()
    sys.setrecursionlimit(max(limit, 20000))
    try:
        pending = list(unit.cursor.get_children())
        while pending:
            cursor = pending.pop()
            location = cursor.location
            if location.file is None or relative(location.file.name) is None:
                continue
            if cursor.kind in functions:
                if cursor.is_definition():
                    record = builder.function(cursor)
                    if record is not None and record["file"]:
                        records.append(record)
            elif cursor.kind in containers:
                pending.extend(cursor.get_children())
    finally:
        sys.setrecursionlimit(limit)
    records.sort(key=lambda r: (r["file"], r["line"]))
    return {"errors": len(errors), "first_errors": errors[:5], "functions": records}


# --------------------------------------------------------------------------
# Extraction driver (one child process per image, like enum_contexts)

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
                 "functions": []}
    facts["fingerprint"] = mark
    facts["source"] = str(Path(source).relative_to(root))
    Path(out).parent.mkdir(parents=True, exist_ok=True)
    temporary = f"{out}.{os.getpid()}.tmp"
    with open(temporary, "w", encoding="utf-8") as handle:
        json.dump(facts, handle, separators=(",", ":"))
    os.replace(temporary, out)
    return facts["source"], facts["errors"], len(facts["functions"])


def tree_path(root: Path, image: str, source: str) -> Path:
    return root / TREES_DIR / image / (source.replace("/", "__") + ".json")


def _fingerprint(closure: str, arguments) -> str:
    text = f"{TREES_VERSION}\0{' '.join(map(str, arguments))}\0{closure}"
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
        out = tree_path(root, image, source)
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
        command = [sys.executable, "-m", "homm3.analysis.helper_search", "extract",
                   "--image-run", image, "--jobs", str(jobs), *only]
        status |= subprocess.run(command, env=environment, cwd=root).returncode
    return status


# --------------------------------------------------------------------------
# Loading and annotations

_ANNOTATION = re.compile(r"^\s*(VA|DC_ADDRESS|MAC_ADDRESS)\(\s*(0x[0-9a-fA-F]+)")


@dataclass
class Function:
    name: str
    display: str
    mangled: str
    file: str
    line: int
    end: int
    kind: str
    method: bool
    static: bool
    in_class: bool
    params: list
    result: str
    body: Any
    images: set = field(default_factory=set)
    units: set = field(default_factory=set)
    va: int | None = None
    dc: int | None = None
    mac: int | None = None
    scores: dict = field(default_factory=dict)   # image -> (cur, max)

    @property
    def key(self) -> str:
        return f"{self.file}:{self.line}:{self.name}"

    @property
    def where(self) -> str:
        return f"{self.file}:{self.line}"


def freeze(node):
    """JSON lists -> nested tuples (hashable, shared)."""
    if isinstance(node, list):
        return tuple(freeze(n) for n in node)
    return node


def annotations(root: Path, path: str, line: int, cache: dict) -> dict:
    """VA/DC_ADDRESS/MAC_ADDRESS macros directly above a definition."""
    if path not in cache:
        try:
            cache[path] = (root / path).read_text(encoding="latin-1").splitlines()
        except OSError:
            cache[path] = []
    lines = cache[path]
    found: dict = {}
    # The address macros expand to declaration attributes, so a definition's
    # extent can start at its first macro line: read down, then up.
    index = line - 1
    while 0 <= index < len(lines):
        match = _ANNOTATION.match(lines[index].strip())
        if not match:
            if LOC_LINE_RE.match(lines[index]):  # line evidence inside the block
                index += 1
                continue
            break
        found.setdefault(match.group(1), int(match.group(2), 16))
        index += 1
    index = line - 2
    while 0 <= index < len(lines):
        text = lines[index].strip()
        match = _ANNOTATION.match(text)
        if match:
            found.setdefault(match.group(1), int(match.group(2), 16))
        elif not (text.startswith("//") or text.startswith("template")
                  or re.match(r"^[A-Z_][A-Z0-9_]*\(.*\)$", text) or LOC_LINE_RE.match(text)):
            break
        index -= 1
    return found


def load_ledger(root: Path) -> dict:
    """image -> mangled -> (unit, cur, max)."""
    out: dict = {}
    for image, name in (("game", "config/match_baseline.tsv"),
                        ("h3maped", "config/match_baseline.h3maped.tsv"),
                        ("h3ccmped", "config/match_baseline.h3ccmped.tsv")):
        rows: dict = {}
        path = root / name
        if path.is_file():
            for text in path.read_text().splitlines():
                if text.startswith("#") or not text.strip():
                    continue
                cols = text.split("\t")
                if len(cols) >= 4:
                    try:
                        rows[cols[1]] = (cols[0], float(cols[2]), float(cols[3]))
                    except ValueError:
                        continue
                    rows.setdefault(cols[1].lower(), rows[cols[1]])
                    if cols[1].startswith("??1"):       # destructors by class
                        rows.setdefault("dtor:" + cols[1][3:].split("@@")[0],
                                        rows[cols[1]])
        out[image] = rows
    return out


def ledger_key(mangled: str) -> str:
    """clang spells a destructor's complete-object variant (??_D); the ledger
    keeps the source destructor (??1); join them by class."""
    if mangled.startswith("??_D"):
        return "dtor:" + mangled[4:].split("@@")[0]
    return mangled


def load(root: Path, images=None) -> list[Function]:
    """Every project function definition, deduplicated across units/images."""
    by_key: dict[str, Function] = {}
    lines: dict = {}
    ledger = load_ledger(root)
    for image in images or UNITS:
        directory = root / TREES_DIR / image
        if not directory.is_dir():
            continue
        for path in sorted(directory.glob("*.json")):
            data = json.loads(path.read_text(encoding="utf-8"))
            unit = Path(data.get("source", path.stem)).stem
            for row in data["functions"]:
                key = f"{row['file']}:{row['line']}:{row['name']}"
                function = by_key.get(key)
                if function is None:
                    function = Function(**{k: row[k] for k in (
                        "name", "display", "mangled", "file", "line", "end", "kind",
                        "method", "static", "in_class", "params", "result")},
                        body=freeze(row["body"]))
                    marks = annotations(root, row["file"], row["line"], lines)
                    function.va = marks.get("VA")
                    function.dc = marks.get("DC_ADDRESS")
                    function.mac = marks.get("MAC_ADDRESS")
                    by_key[key] = function
                function.images.add(image)
                function.units.add(unit)
                table = ledger.get(image, {})
                score = table.get(ledger_key(row["mangled"])) \
                    or table.get(ledger_key(row["mangled"]).lower())
                if score:
                    function.scores[image] = (score[1], score[2])
    return list(by_key.values())


# --------------------------------------------------------------------------
# Patterns and unification

META = "$"


def concrete_size(node) -> int:
    if not isinstance(node, tuple):
        return 0
    if node[0] == META:
        return 0
    own = 0 if node[0] in ("{}", "this", "*") and node[1] in ("", "decls") else 1
    return own + sum(concrete_size(c) for c in node[2:])


def node_count(node) -> int:
    if not isinstance(node, tuple):
        return 0
    return 1 + sum(node_count(c) for c in node[2:])


SELF = (META, "S")
THIS_OBJ = ("*", "", ("this", ""))


def to_pattern(node, locals_seen: dict | None = None):
    """Replace parameters, the `this` object and locals with metavariables."""
    if locals_seen is None:
        locals_seen = {}
    if not isinstance(node, tuple):
        return node
    if node == THIS_OBJ:
        return SELF
    if node == ("this", ""):
        return ("&", "", SELF)
    if node[0] == "p":
        return (META, "P" + node[1])
    if node[0] == "l":
        return (META, "L" + node[1])
    if node[0] in ("decl", "sdecl"):
        return (node[0], "L" + node[1], *(to_pattern(c, locals_seen) for c in node[2:]))
    return node[:2] + tuple(to_pattern(c, locals_seen) for c in node[2:])


def unify(pattern, target, env: dict) -> dict | None:
    """Match `pattern` against `target`; return the extended bindings or None."""
    if pattern is target:
        return env
    if not isinstance(pattern, tuple):
        return env if pattern == target else None
    head = pattern[0]
    if head == META:
        name = pattern[1]
        if name in env:
            return env if env[name] == target else None
        if not isinstance(target, tuple):
            return None
        if name.startswith("L") and target[0] not in ("l", "p"):
            return None                       # a helper local binds a caller variable
        new = dict(env)
        new[name] = target
        return new
    if not isinstance(target, tuple):
        return None
    if head in ("decl", "sdecl"):
        if target[0] != head or len(target) != len(pattern):
            return None
        name = pattern[1]
        bound = ("l", target[1])
        if name.startswith("L"):
            if name in env and env[name] != bound:
                return None
            env = dict(env)
            env[name] = bound
        elif target[1] != name:
            return None
        for p, t in zip(pattern[2:], target[2:]):
            env = unify(p, t, env)
            if env is None:
                return None
        return env
    if head == "&" and len(pattern) == 3 and pattern[2] == SELF and target[0] != "&":
        return unify(SELF, simplify_tuple(("*", "", target)), env)
    if head != target[0] or pattern[1] != target[1] or len(pattern) != len(target):
        return None
    if head in COMMUTATIVE and len(pattern) == 4:
        first = unify(pattern[2], target[2], env)
        if first is not None:
            first = unify(pattern[3], target[3], first)
            if first is not None:
                return first
        second = unify(pattern[2], target[3], env)
        if second is not None:
            second = unify(pattern[3], target[2], second)
        return second
    for p, t in zip(pattern[2:], target[2:]):
        env = unify(p, t, env)
        if env is None:
            return None
    return env


def simplify_tuple(node):
    if len(node) == 3 and node[0] in ("*", "&") and isinstance(node[2], tuple) \
            and len(node[2]) == 3 and node[2][0] == ("&" if node[0] == "*" else "*"):
        return node[2][2]
    return node


@dataclass
class Pattern:
    helper: Function
    form: str          # expr | stmts | ternary | cond
    trees: tuple       # one tree (expr) or several statements (stmts)
    size: int


def _returns(node) -> bool:
    if not isinstance(node, tuple):
        return False
    if node[0] == "return":
        return True
    return any(_returns(c) for c in node[2:])


def helper_patterns(function: Function, max_statements: int = 6) -> list[Pattern]:
    """Patterns a helper's body supplies, or none for bodies too big to be one."""
    body = function.body
    if not isinstance(body, tuple) or body[0] != "{}":
        return []
    statements = body[2:]
    if not statements or len(statements) > max_statements:
        return []
    out: list[Pattern] = []
    pat = to_pattern
    if len(statements) == 1 and statements[0][0] == "return" and len(statements[0]) == 3:
        tree = pat(statements[0][2])
        out.append(Pattern(function, "expr", (tree,), concrete_size(tree)))
        return out
    # if (c) return a; [else] return b;  ->  c ? a : b, and its condition
    first = statements[0]
    if first[0] == "if" and len(statements) in (1, 2):
        then = first[3] if len(first) > 3 else None
        other = first[4] if len(first) > 4 else (statements[1] if len(statements) == 2 else None)

        def value(s):
            if isinstance(s, tuple) and s[0] == "{}" and len(s) == 3:
                s = s[2]
            if isinstance(s, tuple) and s[0] == "return" and len(s) == 3:
                return s[2]
            return None
        a, b = value(then), value(other)
        if a is not None and b is not None:
            cond = pat(first[2])
            if a == ("b", "true") and b == ("b", "false"):
                out.append(Pattern(function, "expr", (cond,), concrete_size(cond)))
            else:
                tree = ("?:", "", cond, pat(a), pat(b))
                out.append(Pattern(function, "ternary", (tree,), concrete_size(tree)))
                out.append(Pattern(function, "cond", (cond,), concrete_size(cond)))
            return out
    if not any(_returns(s) for s in statements):
        trees = tuple(pat(s) for s in statements)
        out.append(Pattern(function, "stmts", trees, sum(concrete_size(t) for t in trees)))
    return out


def root_key(node):
    if not isinstance(node, tuple) or node[0] == META:
        return None
    if node[0] in ("decl", "sdecl"):
        return (node[0], None)
    return (node[0], node[1])


@dataclass
class Site:
    function: Function
    node: Any                 # the matched subtree (expr) or the first statement
    parent: Any = None        # the compound for statement runs
    index: int = 0


class Index:
    """Every subtree of every function body, by root key."""

    def __init__(self, functions: Iterable[Function]):
        self.exprs: dict = defaultdict(list)
        self.stmts: dict = defaultdict(list)
        self.functions = list(functions)
        for function in self.functions:
            self._walk(function, function.body)

    def _walk(self, function, node):
        stack = [node]
        while stack:
            current = stack.pop()
            if not isinstance(current, tuple):
                continue
            key = root_key(current)
            if key is not None:
                self.exprs[key].append(Site(function, current))
            if current[0] == "{}":
                for i, child in enumerate(current[2:]):
                    k = root_key(child)
                    if k is not None:
                        self.stmts[k].append(Site(function, child, current, i))
            stack.extend(current[2:])


@dataclass
class Match:
    pattern: Pattern
    site: Site
    bindings: dict
    length: int = 1


def search(pattern: Pattern, index: Index) -> list[Match]:
    out = []
    helper = pattern.helper
    if pattern.form == "stmts":
        first = pattern.trees[0]
        for site in index.stmts.get(root_key(first), ()):
            if site.function is helper:
                continue
            siblings = site.parent[2:]
            if site.index + len(pattern.trees) > len(siblings):
                continue
            env: dict | None = {}
            for p, t in zip(pattern.trees, siblings[site.index:]):
                env = unify(p, t, env)
                if env is None:
                    break
            if env is not None:
                out.append(Match(pattern, site, env, len(pattern.trees)))
        return out
    tree = pattern.trees[0]
    key = root_key(tree)
    if key is None:
        return out
    for site in index.exprs.get(key, ()):
        if site.function is helper:
            continue
        env = unify(tree, site.node, {})
        if env is not None:
            out.append(Match(pattern, site, env))
    return out


def call_arity(node) -> int:
    """Argument count of a call node (a member call's object excluded)."""
    return len(node) - 2


def helper_arity(function: Function) -> int | None:
    """Operand count of calls to it; None for a variadic function."""
    if "..." in function.display:
        return None
    member = function.method and not function.static and function.kind != "CONSTRUCTOR"
    return len(function.params) + (1 if member else 0)


def count_calls(function: Function, helper: Function) -> int:
    """Calls to this overload (name and operand count; default arguments
    make an overload count as itself only when spelled in full)."""
    target, arity, count = helper.name, helper_arity(helper), 0
    stack = [function.body]
    while stack:
        node = stack.pop()
        if isinstance(node, tuple):
            if node[0] in ("call", "ctor") and node[1] == target \
                    and arity in (None, call_arity(node)):
                count += 1
            stack.extend(node[2:])
    return count


def calls_helper(function: Function, helper: Function) -> bool:
    target = helper.name
    stack = [function.body]
    while stack:
        node = stack.pop()
        if isinstance(node, tuple):
            if node[0] == "call" and node[1] == target:
                return True
            stack.extend(node[2:])
    return False


# --------------------------------------------------------------------------
# Rendering trees back to C-like text (reports only)

def render(node, depth: int = 0) -> str:
    if not isinstance(node, tuple):
        return str(node)
    head, attr, kids = node[0], node[1], node[2:]
    r = lambda n: render(n, depth + 1)  # noqa: E731
    if head == META:
        return "$" + attr
    if head in ("i", "f", "s", "c", "b", "fn"):
        return attr
    if head in ("l", "g"):
        return attr.split("::")[-1] if head == "g" else attr
    if head == "p":
        return f"arg{attr}"
    if head == "this":
        return "this"
    if head == ".":
        obj = kids[0]
        member = attr.split("::")[-1]
        if obj == THIS_OBJ:
            return member
        if isinstance(obj, tuple) and obj[0] == "*" and len(obj) == 3:
            return f"{r(obj[2])}->{member}"
        return f"{r(obj)}.{member}"
    if head == "call":
        short = attr.split("::")[-1]
        return f"{short}({', '.join(r(k) for k in kids)})"
    if head == "ctor":
        return f"{attr.split('::')[-1]}({', '.join(r(k) for k in kids)})"
    if head == "[]" and len(kids) == 2:
        return f"{r(kids[0])}[{r(kids[1])}]"
    if head == "?:" and len(kids) == 3:
        return f"({r(kids[0])} ? {r(kids[1])} : {r(kids[2])})"
    if head in ("inc", "dec"):
        return f"{r(kids[0])}{'++' if head == 'inc' else '--'}"
    if head in ("decl", "sdecl"):
        return f"auto {attr}" + (f" = {r(kids[0])}" if kids else "")
    if head == "return":
        return "return" + (f" {r(kids[0])}" if kids else "")
    if head == "{}":
        return "{ " + "; ".join(r(k) for k in kids) + " }"
    if head in ("if", "while", "for", "switch", "do"):
        return f"{head} ({r(kids[0]) if kids else ''}) " + " ".join(r(k) for k in kids[1:])
    if len(kids) == 2 and head not in ("?",) and not head.isupper():
        return f"({r(kids[0])} {head} {r(kids[1])})"
    if len(kids) == 1 and not head.isupper():
        return f"{head.replace('post', '')}{r(kids[0])}" if not head.startswith("post") \
            else f"{r(kids[0])}{head[4:]}"
    return f"{head}<{attr}>(" + ", ".join(r(k) for k in kids) + ")"


# --------------------------------------------------------------------------
# Native evidence

class Evidence:
    """Mac retail and Dreamcast call/inline facts about caller -> helper."""

    def __init__(self, root: Path):
        self.root = root
        self._mac = None
        self._dc = None
        self._dc_rows = None
        self._mac_failed = self._dc_failed = None
        self._memo: dict = {}

    def mac_targets(self, function: Function) -> set | None:
        key = ("mac", function.key)
        if key not in self._memo:
            self._memo[key] = self._mac_targets(function)
        return self._memo[key]

    def _mac_targets(self, function: Function) -> set | None:
        if function.mac is None or function.va is None:
            return None
        if self._mac is None and self._mac_failed is None:
            try:
                from homm3.analysis.dc_compare_calls import MacCalls
                self._mac = MacCalls(self.root)
            except Exception as error:      # Mac inputs unavailable
                self._mac_failed = str(error)
        if self._mac is None:
            return None
        from homm3.mac import calls
        from homm3.mac.relocations import Address
        claim = self._mac.pairs.get(function.va)
        if claim is None:
            return None
        view = calls.analyze(self._mac.pef.code(self._mac.section, claim.mac.offset,
                                                claim.mac.size),
                             Address(self._mac.section, claim.mac.offset),
                             self._mac.symbols, labels=self._mac.labels)
        out: Counter = Counter()
        for site in view["sites"]:
            target = site.get("target") or ""
            if target.startswith("mac:"):
                out[int(target.rsplit(":", 1)[1], 16)] += 1
        return out

    def _dc_corpus(self):
        if self._dc is None and self._dc_failed is None:
            try:
                from homm3.analysis import dreamcast
                self._dc = dreamcast.Corpus()
            except Exception as error:
                self._dc_failed = str(error)
        return self._dc

    def dc_facts(self, function: Function) -> dict | None:
        """{'calls': {dc offsets}, 'inline': {definition names}} of a DC proc."""
        key = ("dc", function.key)
        if key not in self._memo:
            self._memo[key] = self._dc_facts(function)
        return self._memo[key]

    def _dc_facts(self, function: Function) -> dict | None:
        if function.dc is None:
            return None
        corpus = self._dc_corpus()
        if corpus is None:
            return None
        from homm3.analysis import dreamcast
        rows = corpus.by_offset.get(function.dc)
        if not rows:
            return None
        row = rows[0]
        inline = set()
        expansions: Counter = Counter()
        try:
            clues = [c for c in dreamcast._inline_clue_rows(corpus, row)
                     if c["confidence"] == "positive"]
            for clue in clues:
                inline.update(clue["definitions"])
            # One expansion per group that enters at the lowest line the
            # function shows for that definition (a nested helper splits
            # its outer helper's rows into continuation groups).
            groups = dreamcast._inline_clue_groups(clues)
            entry: dict = {}
            for group in groups:
                if len(group["definitions"]) != 1:
                    continue
                name = group["definitions"][0]
                first = group["source_lines"][0]
                entry[name] = min(entry.get(name, first), first)
            for group in groups:
                if len(group["definitions"]) == 1 \
                        and group["source_lines"][0] == entry[group["definitions"][0]]:
                    expansions[group["definitions"][0]] += 1
        except Exception:
            pass
        calls: Counter = Counter()
        try:
            from homm3.analysis import dc_lines
            from homm3.core import inputs
            if self._dc_rows is None:
                self._dc_rows = (dc_lines.load_symbols(), inputs.read_dreamcast_exe())
            dump, data = self._dc_rows
            dossier = dreamcast.build_dossier(corpus, row, dump=dump, data=data)
            for statement in dossier.shape.statements:
                for call in statement.calls:
                    if call.target_function_address is not None:
                        calls[call.target_function_address] += 1
        except Exception:
            pass
        return {"calls": calls, "inline": inline, "expansions": expansions,
                "name": row["name"]}

    def dc_name(self, offset: int | None) -> str | None:
        if offset is None:
            return None
        corpus = self._dc_corpus()
        rows = corpus.by_offset.get(offset) if corpus else None
        return rows[0]["name"] if rows else None

    def verdict(self, caller: Function, helper: Function) -> list[str]:
        """Native calls from the caller's paired bodies to the helper's.

        `MAC-CALL+n` / `DC-CALL+n`: the native body calls the helper n times
        more than our source does, so a pasted site of ours is a native call
        (proof). `mac-call=` / `dc-call=`: the native calls are already
        represented by our calls, so the pasted site was in place there too.
        `DC-INLINE`: a Dreamcast line row of the caller is attributed to the
        helper's definition (an expanded helper). `*-flat`: no call."""
        notes = []
        ours = count_calls(caller, helper)
        targets = self.mac_targets(caller)
        if targets is not None:
            native = targets.get(helper.mac, 0) if helper.mac is not None else 0
            if helper.mac is None:
                notes.append("mac:helper-unpaired")
            elif native > ours:
                notes.append(f"MAC-CALL+{native - ours}")
            elif native:
                notes.append("mac-call=")
            else:
                notes.append("mac-flat")
        facts = self.dc_facts(caller)
        if facts is not None:
            short = helper.name.split("::")[-1]
            native = facts["calls"].get(helper.dc, 0) if helper.dc is not None else 0
            if native > ours:
                notes.append(f"DC-CALL+{native - ours}")
            elif native:
                notes.append("dc-call=")
            elif any(name.split("::")[-1].split("(")[0] == short for name in facts["inline"]):
                notes.append("DC-INLINE")
            else:
                notes.append("dc-flat")
        return notes


# --------------------------------------------------------------------------
# Commands

def _score(function: Function) -> str:
    if not function.scores:
        return "-"
    return " ".join(f"{img[:4]}:{cur:.1f}/{mx:.1f}" for img, (cur, mx) in
                    sorted(function.scores.items()))


def _is_exact(function: Function) -> bool:
    return any(mx >= 100.0 for _cur, mx in function.scores.values())


def find_helper_matches(functions: list[Function], *, min_size: int = 3,
                        helper_filter: str | None = None,
                        max_matches: int = 400) -> list[dict]:
    """Families of helpers sharing one pattern, with the sites that paste it.

    A function whose own body is the family's pattern is a member (a
    duplicate helper), not a caller; a site inside a member that covers less
    than its whole body is still reported."""
    index = Index(functions)
    families: dict = {}
    for helper in functions:
        if helper_filter and helper_filter not in helper.name:
            continue
        for pattern in helper_patterns(helper):
            if pattern.size < min_size or pattern.form == "cond" and pattern.size < min_size + 2:
                continue
            key = (pattern.form, pattern.trees)
            family = families.get(key)
            if family is None:
                families[key] = {"form": pattern.form, "size": pattern.size,
                                 "pattern": pattern, "helpers": [helper]}
            else:
                family["helpers"].append(helper)
    out = []
    for family in families.values():
        pattern = family["pattern"]
        members = {h.key for h in family["helpers"]}
        matches = search(pattern, index)
        if len(matches) > max_matches:
            continue
        sites, seen = [], set()
        for match in matches:
            caller = match.site.function
            marker = (caller.key, id(match.site.node), match.site.index)
            if marker in seen:
                continue
            seen.add(marker)
            body = caller.body
            whole = caller.key in members and (
                pattern.form == "stmts" and len(body) - 2 == match.length
                or pattern.form != "stmts")
            if whole:
                continue
            if pattern.form == "stmts":
                text = "; ".join(render(n) for n in match.site.parent[
                    2 + match.site.index:2 + match.site.index + match.length])
            else:
                text = render(match.site.node)
            sites.append({"caller": caller, "text": text,
                          "also_calls": any(calls_helper(caller, h) for h in family["helpers"]),
                          "bindings": {k: render(v) for k, v in match.bindings.items()}})
        if not sites:
            continue
        family["sites"] = sites
        out.append(family)
    out.sort(key=lambda f: (-f["size"], f["helpers"][0].name))
    return out


def _function_json(function: Function) -> dict:
    return {"name": function.name, "where": function.where,
            "va": f"0x{function.va:08x}" if function.va else None,
            "mac": f"0x{function.mac:x}" if function.mac is not None else None,
            "dc": f"0x{function.dc:x}" if function.dc is not None else None,
            "kind": function.kind, "in_class": function.in_class,
            "images": sorted(function.images), "units": sorted(function.units),
            "scores": {k: list(v) for k, v in function.scores.items()}}


def cmd_helpers(root: Path, args) -> int:
    functions = load(root, args.images)
    if not functions:
        sys.exit("no trees; run `homm3 helper-search extract` first")
    families = find_helper_matches(functions, min_size=args.min_size,
                                   helper_filter=args.helper, max_matches=args.max_matches)
    evidence = Evidence(root) if args.evidence or args.native else None
    out = []
    for family in families:
        sites = family["sites"]
        if args.caller:
            sites = [s for s in sites if args.caller in s["caller"].name]
        if args.unit:
            sites = [s for s in sites if set(args.unit) & s["caller"].units]
        if not sites:
            continue
        rows = []
        for site in sites:
            notes = []
            if evidence:
                for helper in family["helpers"]:
                    notes = evidence.verdict(site["caller"], helper)
                    if any(n[:3] in ("MAC", "DC-") for n in notes):
                        break
            if args.native and not any(n[:3] in ("MAC", "DC-") for n in notes):
                continue
            rows.append({**_function_json(site["caller"]), "text": site["text"],
                         "bindings": site["bindings"],
                         "calls_helper_elsewhere": site["also_calls"], "evidence": notes})
        if not rows:
            continue
        out.append({"form": family["form"], "size": family["size"],
                    "pattern": " ; ".join(render(t) for t in family["pattern"].trees),
                    "helpers": [_function_json(h) for h in family["helpers"]],
                    "sites": rows})
        if args.limit and len(out) >= args.limit:
            break
    if args.json:
        json.dump(out, sys.stdout, indent=1)
        print()
        return 0
    for item in out:
        names = ", ".join(f"{h['name']} ({h['where']}{' va ' + h['va'] if h['va'] else ''})"
                          for h in item["helpers"][:4])
        more = f" +{len(item['helpers']) - 4}" if len(item["helpers"]) > 4 else ""
        print(f"[{item['size']:>2} {item['form']:<7} x{len(item['sites'])}] {names}{more}")
        print(f"      = {item['pattern'][:200]}")
        for row in item["sites"][: args.sites]:
            scores = " ".join(f"{k[:4]}:{v[0]:.1f}/{v[1]:.1f}"
                              for k, v in sorted(row["scores"].items()))
            flags = (["calls-elsewhere"] if row["calls_helper_elsewhere"] else []) \
                + row["evidence"]
            print(f"      in {row['name']}  {row['where']}"
                  f"{' va ' + row['va'] if row['va'] else ''}  [{scores}]  {' '.join(flags)}")
        if len(item["sites"]) > args.sites:
            print(f"      ... {len(item['sites']) - args.sites} more")
    return 0


# Clusters ---------------------------------------------------------------------

def canonical(node, names: dict | None = None):
    """Rename locals and parameters by first use within the subtree."""
    if names is None:
        names = {}
    if not isinstance(node, tuple):
        return node
    if node[0] in ("l", "p"):
        key = node
        if key not in names:
            names[key] = ("v", str(len(names)))
        return names[key]
    if node[0] in ("decl", "sdecl"):
        key = ("l", node[1])
        if key not in names:
            names[key] = ("v", str(len(names)))
        return (node[0], names[key][1], *(canonical(c, names) for c in node[2:]))
    return node[:2] + tuple(canonical(c, names) for c in node[2:])


def find_clusters(functions: list[Function], *, min_size: int = 10, min_functions: int = 3,
                  window: int = 3) -> list[dict]:
    groups: dict = defaultdict(list)       # canonical -> [(function, node, parent_key)]

    def visit(function, node, parent_canon):
        if not isinstance(node, tuple):
            return
        size = concrete_size(node)
        canon = None
        if size >= min_size and node[0] != "{}":
            canon = canonical(node)
            groups[canon].append((function, node, parent_canon))
        if node[0] == "{}":
            kids = node[2:]
            for w in range(2, window + 1):
                for i in range(0, len(kids) - w + 1):
                    run = kids[i:i + w]
                    if sum(concrete_size(k) for k in run) >= min_size:
                        c = canonical(("{}", "run", *run))
                        groups[c].append((function, ("{}", "run", *run), canon))
        for child in node[2:]:
            visit(function, child, canon if canon is not None else parent_canon)

    for function in functions:
        visit(function, function.body, None)
    clusters = []
    for canon, sites in groups.items():
        owners = {s[0].key for s in sites}
        if len(owners) < min_functions:
            continue
        parents = {s[2] for s in sites}
        if len(parents) == 1 and None not in parents:
            parent = next(iter(parents))
            if len({s[0].key for s in groups.get(parent, ())}) >= len(owners):
                continue                      # always inside a bigger cluster
        clusters.append({"canon": canon, "size": concrete_size(canon), "sites": sites,
                         "functions": len(owners)})
    clusters.sort(key=lambda c: (-(c["size"] * c["functions"]), -c["size"]))
    return clusters


def cmd_clusters(root: Path, args) -> int:
    functions = load(root, args.images)
    clusters = find_clusters(functions, min_size=args.min_size,
                             min_functions=args.min_functions)
    # Drop clusters an existing helper explains: a helper pattern unifies the canon.
    patterns = [p for f in functions for p in helper_patterns(f) if p.size >= 3]
    by_key = defaultdict(list)
    for p in patterns:
        if p.form != "stmts":
            by_key[root_key(p.trees[0])].append(p)
    out = []
    for cluster in clusters:
        explained = None
        first = cluster["sites"][0][1]
        for p in by_key.get(root_key(first), ()):
            if unify(p.trees[0], first, {}) is not None:
                explained = p.helper.name
                break
        if explained and not args.all:
            continue
        out.append({"size": cluster["size"], "functions": cluster["functions"],
                    "text": render(first), "explained_by": explained,
                    "sites": [{"function": f.name, "where": f.where,
                               "va": f"0x{f.va:08x}" if f.va else None,
                               "images": sorted(f.images),
                               "scores": {k: list(v) for k, v in f.scores.items()}}
                              for f, _n, _p in cluster["sites"]]})
        if args.limit and len(out) >= args.limit:
            break
    if args.json:
        json.dump(out, sys.stdout, indent=1)
        print()
        return 0
    for item in out:
        print(f"[{item['size']:>3} x{item['functions']}] {item['text'][:200]}")
        for site in item["sites"][:8]:
            print(f"      {site['function']}  {site['where']}"
                  f"{' va ' + site['va'] if site['va'] else ''}")
        if len(item["sites"]) > 8:
            print(f"      ... {len(item['sites']) - 8} more")
    return 0


# Call deficits -----------------------------------------------------------------

def find_deficits(functions: list[Function], evidence: "Evidence", *,
                  unit: list | None = None, name: str | None = None) -> list[dict]:
    """Callees a caller's Mac or Dreamcast body calls more often than our
    source does. A call through a source helper that itself calls the callee
    counts as represented (an outer helper may replace the inner call)."""
    by_name: dict = defaultdict(list)
    by_mac: dict = {}
    by_dc: dict = {}
    by_id: dict = {}
    for function in functions:
        by_name[function.name].append(function)
        if function.mac is not None:
            by_mac.setdefault(function.mac, function)
        if function.dc is not None:
            by_dc.setdefault(function.dc, function)

    def source_calls(function: Function) -> Counter:
        out: Counter = Counter()
        stack = [function.body]
        while stack:
            node = stack.pop()
            if isinstance(node, tuple):
                if node[0] in ("call", "ctor"):
                    out[node[1]] += 1
                    out[(node[1], call_arity(node))] += 1
                stack.extend(node[2:])
        return out

    nested_cache: dict = {}

    def nested(callee_name: str) -> set:
        """Names a source function reaches through its own calls (2 levels)."""
        if callee_name not in nested_cache:
            reach: set = set()
            for f in by_name.get(callee_name, ()):
                first = {k for k in source_calls(f) if isinstance(k, str)}
                reach |= first
                for inner in first:
                    for g in by_name.get(inner, ()):
                        reach |= {k for k in source_calls(g) if isinstance(k, str)}
            nested_cache[callee_name] = reach
        return nested_cache[callee_name]

    rows = []
    for caller in functions:
        if unit and not set(unit) & caller.units:
            continue
        if name and name not in caller.name:
            continue
        if caller.mac is None and caller.dc is None:
            continue
        ours = source_calls(caller)
        reached: set = set()
        for callee_name in ours:
            if isinstance(callee_name, str):
                reached |= nested(callee_name)
        facts = evidence.dc_facts(caller) or {}
        inline_counts: Counter = Counter()
        for definition, count in (facts.get("expansions") or {}).items():
            for callee in by_name.get(definition.split("(")[0], ())[:1]:
                inline_counts[id(callee)] = count
                by_id[id(callee)] = callee
        for side, natives, table in (("mac", evidence.mac_targets(caller), by_mac),
                                     ("dc", facts.get("calls"), by_dc),
                                     ("dc-inline", inline_counts, by_id)):
            if not natives:
                continue
            for target, count in natives.items():
                callee = table.get(target)
                if callee is None or callee is caller:
                    continue
                arity = helper_arity(callee)
                have = ours.get(callee.name if arity is None else (callee.name, arity), 0)
                if count <= have:
                    continue
                rows.append({"caller": caller, "callee": callee, "side": side,
                             "native": count, "ours": have,
                             "nested": callee.name in reached})
    rows.sort(key=lambda r: (r["nested"], r["caller"].file, r["caller"].line,
                             r["callee"].name))
    return rows


def cmd_deficits(root: Path, args) -> int:
    functions = load(root, args.images)
    evidence = Evidence(root)
    rows = find_deficits(functions, evidence, unit=args.unit, name=args.caller)
    if not args.nested:
        rows = [r for r in rows if not r["nested"]]
    if args.callee:
        rows = [r for r in rows if args.callee in r["callee"].name]
    out = [{"caller": _function_json(r["caller"]), "callee": _function_json(r["callee"]),
            "side": r["side"], "native_calls": r["native"], "source_calls": r["ours"],
            "represented_by_nested_helper": r["nested"]} for r in rows]
    if args.json:
        json.dump(out, sys.stdout, indent=1)
        print()
        return 0
    for item in out:
        c, h = item["caller"], item["callee"]
        scores = " ".join(f"{k[:4]}:{v[0]:.1f}/{v[1]:.1f}" for k, v in sorted(c["scores"].items()))
        print(f"{item['side']:<3} {item['native_calls']}>{item['source_calls']}"
              f"{' nested' if item['represented_by_nested_helper'] else ''}  {h['name']}"
              f" ({h['where']}{', in-class' if h['in_class'] else ''})  <- {c['name']}"
              f" {c['where']}{' va ' + c['va'] if c['va'] else ''} [{scores}]")
    return 0


# Dreamcast orphans --------------------------------------------------------------

def cmd_dc_orphans(root: Path, args) -> int:
    from homm3.analysis import dreamcast
    corpus = dreamcast.Corpus()
    claimed = {c.dc_offset for c in corpus.claims} | {c.dc_offset for c in corpus.dc_only_claims}
    named = set()
    names_path = root / "docs/reference/original-function-names.tsv"
    if names_path.is_file():
        for text in names_path.read_text(errors="replace").splitlines():
            for token in text.split("\t"):
                if token.startswith("dc:0x") or token.startswith("0x"):
                    named.add(token)
    functions = load(root, args.images)
    by_dc = {f.dc: f for f in functions if f.dc is not None}
    callers: dict = defaultdict(set)
    if args.callers:
        from homm3.analysis import dc_lines
        from homm3.core import inputs
        dump, data = dc_lines.load_symbols(), inputs.read_dreamcast_exe()
        for f in functions:
            if f.dc is None:
                continue
            rows = corpus.by_offset.get(f.dc)
            if not rows:
                continue
            try:
                dossier = dreamcast.build_dossier(corpus, rows[0], dump=dump, data=data)
            except Exception:
                continue
            for statement in dossier.shape.statements:
                for call in statement.calls:
                    if call.target_function_address is not None:
                        callers[call.target_function_address].add(f.name)
    out = []
    for row in corpus.functions:
        offset = dreamcast._integer(row["offset"])
        size = dreamcast._integer(row["cb"])
        if offset in claimed or size > args.max_size:
            continue
        if args.module and args.module not in row["module"]:
            continue
        out.append({"dc": f"0x{offset:x}", "size": size, "name": row["name"],
                    "module": row["module"], "file": row["file"], "line": row["line"],
                    "callers": sorted(callers.get(offset, ()))})
    out.sort(key=lambda r: (r["module"], r["name"]))
    if args.json:
        json.dump(out, sys.stdout, indent=1)
        print()
        return 0
    for item in out:
        print(f"{item['dc']:>9} {item['size']:>5} {item['module']:<24} {item['name']}"
              f"  {item['file']}:{item['line']}")
        for caller in item["callers"][:6]:
            print(f"            <- {caller}")
    return 0


def main(argv=None) -> int:
    from homm3.core import common
    parser = argparse.ArgumentParser(prog="homm3 helper-search",
                                     description=__doc__.split("\n\n")[0])
    sub = parser.add_subparsers(dest="command")
    p = sub.add_parser("extract", help="refresh the cached function trees")
    p.add_argument("--images", type=lambda s: s.split(","), default=None)
    p.add_argument("--jobs", type=int, default=4)
    p.add_argument("--image-run", metavar="IMAGE", help=argparse.SUPPRESS)
    p.add_argument("units", nargs="*")
    p = sub.add_parser("helpers", help="hand-written copies of existing helper bodies")
    p.add_argument("--images", type=lambda s: s.split(","), default=None)
    p.add_argument("--min-size", type=int, default=3)
    p.add_argument("--max-matches", type=int, default=400,
                   help="skip patterns matching more sites than this (too generic)")
    p.add_argument("--helper", help="only helpers whose qualified name contains this")
    p.add_argument("--caller", help="only callers whose qualified name contains this")
    p.add_argument("--unit", action="append", help="only callers compiled in this unit")
    p.add_argument("--evidence", action="store_true", help="join Mac and Dreamcast calls")
    p.add_argument("--sites", type=int, default=8, help="sites printed per family")
    p.add_argument("--native", action="store_true",
                   help="only sites whose caller's Mac/Dreamcast body calls or expands the helper "
                        "(implies --evidence)")
    p.add_argument("--limit", type=int, default=0)
    p.add_argument("--json", action="store_true")
    p = sub.add_parser("clusters", help="repeated statement shapes with no helper")
    p.add_argument("--images", type=lambda s: s.split(","), default=None)
    p.add_argument("--min-size", type=int, default=10)
    p.add_argument("--min-functions", type=int, default=3)
    p.add_argument("--all", action="store_true", help="keep clusters a helper explains")
    p.add_argument("--limit", type=int, default=60)
    p.add_argument("--json", action="store_true")
    p = sub.add_parser("deficits", help="callees native bodies call more often than ours")
    p.add_argument("--images", type=lambda s: s.split(","), default=None)
    p.add_argument("--unit", action="append")
    p.add_argument("--caller")
    p.add_argument("--callee")
    p.add_argument("--nested", action="store_true",
                   help="keep deficits an outer source helper already represents")
    p.add_argument("--json", action="store_true")
    p = sub.add_parser("dc-orphans", help="Dreamcast procedures no source claims")
    p.add_argument("--images", type=lambda s: s.split(","), default=None)
    p.add_argument("--max-size", type=int, default=0x40)
    p.add_argument("--module")
    p.add_argument("--callers", action="store_true",
                   help="map Dreamcast callers to source functions (slow)")
    p.add_argument("--json", action="store_true")
    args = parser.parse_args(argv)
    root = Path(common.HOMM3_DIR)
    if getattr(args, "image_run", None):
        summary = extract_image(root, args.image_run, args.jobs, set(args.units))
        print(f"[helper-search] {summary['image']}: {summary['parsed']} unit(s) parsed, "
              f"{summary['fresh']} fresh, {summary['errors']} clang error(s)")
        for unit in summary["error units"][:12]:
            print(f"[helper-search]   {unit}")
        return 0
    if args.command == "extract":
        return extract(root, args.jobs, args.images, args.units)
    if args.command == "helpers":
        return cmd_helpers(root, args)
    if args.command == "clusters":
        return cmd_clusters(root, args)
    if args.command == "deficits":
        return cmd_deficits(root, args)
    if args.command == "dc-orphans":
        return cmd_dc_orphans(root, args)
    parser.print_help()
    return 2


if __name__ == "__main__":
    sys.exit(main())

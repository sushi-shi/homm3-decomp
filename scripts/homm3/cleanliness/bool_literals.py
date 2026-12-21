"""homm3 bool-literals - `bool` where the native builds say bool, `true`/`false` for it.

Two finding kinds, both read from libclang over every unit of the three images
(cached under build/bool-literals/<image>/, keyed by the unit's quoted-include
closure, its clang arguments and the native inventory):

  declare   a declaration whose native decorated name says `bool` while ours
            says another integer type. Dreamcast's MSVC names encode bool as
            `_N` and unsigned char as `E` (`?Draw@TSubWindow@@QAAX_NHH@Z` is
            `Draw(bool, int, int)`); the Loki editor's g++ 2.95 names and the
            HD Android port's Itanium names (homm3 hd) encode it as `b`
            (`h` is unsigned char). Dreamcast's CodeView display lowers
            bool to primitive 0x20, which reads as unsigned char: the decorated
            name decides. Parameters (both builds), returns and data (Dreamcast,
            whose names carry them) are compared; `--fix` retypes every
            redeclaration, the definition and the overriders of a virtual.
            The reverse (ours `bool`, native another integer) is reported as
            `declare-native` and never fixed.

  literal   `0`/`1`, or `FALSE`/`TRUE`, converted to C++ `bool`: a call or
            constructor argument, a default argument, a `bool` variable's or
            member's initializer, an assignment to one, an aggregate element,
            or a return from a `bool` function. `--fix` respells it `false` or
            `true`. Win32 `BOOL` is `int`: its `TRUE`/`FALSE` are not sites. A
            literal written as a macro argument, a template argument or inside
            a template is not a site (the spelling belongs to the macro, or the
            target is dependent). Conditions (`while (1)`) are not sites.

VC6 passes, stores and returns `bool` exactly as `unsigned char`, and `true` is
`1`: each rewrite leaves the objects identical unless the declaration was not
really bool (an `int` expression reaching the new parameter is normalized with
`!= 0`); build every unit a fix touches and revert a declaration whose callers
move. See docs/cleanup/bool-literals.md.

  homm3 bool-literals [--images KEYS] [--jobs N] [--kind K] [UNIT...]
  homm3 bool-literals --fix [...]       retype the declarations, re-extract,
                                        then respell the literals
"""
from __future__ import annotations

import argparse
from collections import defaultdict
from concurrent.futures import ProcessPoolExecutor
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys

VERSION = 7
CACHE = "build/bool-literals"
IMAGES = ("game", "h3maped", "h3ccmped")
DREAMCAST = "build/orig/dreamcast/H3.EXE"
LOKI = ("orig/editors/loki-1.0/h3maped.dynsym.tsv",)

REVIEWS = "config/reviews/bool-literals.tsv"
LITERALS = {"0": "false", "1": "true", "FALSE": "false", "TRUE": "true"}
_TOKEN = re.compile(rb"[A-Za-z_][A-Za-z0-9_]*|[0-9][A-Za-z0-9_]*")
_ACCESS = re.compile(r"^(?:(?:public|private|protected): )?(?:(?:static|virtual) )*")
_CONVENTIONS = (" __cdecl ", " __thiscall ", " __stdcall ", " __fastcall ")
_INTEGERS = {"char", "signed char", "unsigned char", "short", "unsigned short", "int",
             "unsigned int", "unsigned", "long", "unsigned long", "__int64",
             "unsigned __int64", "wchar_t", "short int", "long int", "unsigned short int",
             "unsigned long int", "long long", "unsigned long long"}
# Leading declaration specifiers that are not part of the declared type.
_SPECIFIERS = {"virtual", "static", "inline", "__inline", "__forceinline", "extern",
               "friend", "explicit", "register", "mutable"}


# --------------------------------------------------------------------------
# Native signatures (pure; unit-tested)

def split_top(text: str) -> list[str]:
    """`text` split at commas outside (), <> and []."""
    out, depth, start = [], 0, 0
    for i, ch in enumerate(text):
        if ch in "(<[":
            depth += 1
        elif ch in ")>]":
            depth -= 1
        elif ch == "," and depth == 0:
            out.append(text[start:i].strip())
            start = i + 1
    tail = text[start:].strip()
    if tail or out:
        out.append(tail)
    return out


def _closing_group(text: str) -> tuple[int, int] | None:
    """(open, close) of the parenthesized group ending the text (after any
    trailing cv-qualifiers), or None."""
    end = len(text.rstrip())
    while True:
        stripped = text[:end].rstrip()
        for suffix in (" const", " volatile", " __ptr64"):
            if stripped.endswith(suffix):
                end = len(stripped) - len(suffix)
                break
        else:
            break
    close = text.rfind(")", 0, end)
    if close < 0 or text[close + 1:end].strip():
        return None
    depth = 0
    for i in range(close, -1, -1):
        if text[i] == ")":
            depth += 1
        elif text[i] == "(":
            depth -= 1
            if depth == 0:
                return i, close
    return None


def _params(text: str) -> list[str]:
    params = split_top(text)
    return [] if params in ([], ["void"], [""]) else params


def parse_msvc(demangled: str) -> dict | None:
    """A Dreamcast symbol from its llvm-undname text: {kind, name, params,
    return} for a function, {kind, name, type} for data; None for what the
    sweep does not compare (templates, locals, thunks, special names)."""
    text = _ACCESS.sub("", demangled.strip())
    if not text or "`" in text or "<" in text or "operator" in text and "(" not in text:
        return None
    group = _closing_group(text)
    if group is None:                                 # data: "type name"
        if "(" in text:
            return None
        head, _, name = text.rpartition(" ")
        if not head or not re.fullmatch(r"[A-Za-z_]\w*(?:::[A-Za-z_]\w*)*", name):
            return None
        return {"kind": "data", "name": name, "type": head.strip()}
    open_, close = group
    head = text[:open_]
    for convention in _CONVENTIONS:
        if convention in " " + head:
            ret, _, name = (" " + head).partition(convention)
            ret = ret.strip() or None
            break
    else:
        return None
    if not re.fullmatch(r"[A-Za-z_~]\w*(?:::[A-Za-z_~]\w*)*(?:operator\W+)?|"
                        r"(?:[A-Za-z_]\w*::)*operator\s*\S+", name.strip()):
        return None
    return {"kind": "function", "name": name.strip(),
            "params": _params(text[open_ + 1:close]), "return": ret}


def parse_loki(demangled: str) -> dict | None:
    """A Loki h3maped symbol from its g++ 2.95 demangled text (no return type)."""
    text = demangled.strip()
    if "<" in text:
        return None
    group = _closing_group(text)
    if group is None:
        return None
    open_, close = group
    name = text[:open_].strip()
    if not re.fullmatch(r"(?:[A-Za-z_]\w*::)*(?:~?[A-Za-z_]\w*|operator\s*\S+)", name):
        return None
    return {"kind": "function", "name": name, "params": _params(text[open_ + 1:close]),
            "return": None}


def native_category(spelling: str) -> str:
    """Coarse category of a native type spelling; a single pointer or
    reference to bool or another integer is `pointer:bool`/`pointer:integer`."""
    text = spelling.strip()
    single = re.fullmatch(r"(.*?)\s*(?:\*|&)(?:\s*const)?", text)
    if single and "(" not in text and not re.search(r"[*&]", single.group(1)):
        pointee = native_category(single.group(1))
        return f"pointer:{pointee}" if pointee in ("bool", "integer") else "pointer"
    if text.endswith(("*", "&")) or "(" in text or "*" in text:
        return "pointer"
    text = re.sub(r"\b(?:const|volatile)\b", "", text).strip()
    text = re.sub(r"\s+", " ", text)
    if text == "bool":
        return "bool"
    if text in _INTEGERS or text.startswith("enum "):
        return "integer"
    if text in ("float", "double", "long double"):
        return "float"
    if text == "void":
        return "void"
    return "record"


def base_name(spelling: str) -> str:
    """The unqualified class name a pointer, reference or record type names
    ('' for builtin types): `class army const *` -> `army`."""
    text = re.sub(r"\b(?:const|volatile|class|struct|union|enum|__ptr64)\b|[*&]", " ",
                  spelling)
    words = text.split()
    if len(words) != 1:
        return ""
    return words[0].rsplit("::", 1)[-1]


def describe_param(category: str, spelling: str) -> tuple[str, str]:
    """(category, class name) of a native parameter, as compared."""
    return category, base_name(spelling) if category in ("pointer", "record") else ""


def compatible(native: list, ours: list) -> bool:
    """Whether two (category, class name) lists agree up to bool against
    another integer; class names are compared where both sides have one."""
    if len(native) != len(ours):
        return False
    for (a, a_name), (b, b_name) in zip(native, ours):
        if a != b and {a, b} not in ({"bool", "integer"},
                                     {"pointer:bool", "pointer:integer"}):
            return False
        if a_name and b_name and a_name != b_name:
            return False
    return True


def type_rewrite(text: str) -> str | None:
    """`text`, an integer type spelling, with its type words replaced by
    `bool` (cv-qualifiers kept); None when it is not a plain word spelling."""
    declarator = re.search(r"\s*[*&]\s*(?:const\s*)?$", text)
    if declarator:
        inner = type_rewrite(text[:declarator.start()])
        return inner + text[declarator.start():] if inner else None
    words = text.split()
    if not words or not all(re.fullmatch(r"[A-Za-z_]\w*", w) for w in words):
        return None
    cv = [w for w in words if w in ("const", "volatile")]
    rest = [w for w in words if w not in ("const", "volatile")]
    if not rest:
        return None
    lead = [w for w in words[:words.index(rest[0])]]
    tail = [w for w in words[words.index(rest[-1]) + 1:]]
    return " ".join(lead + ["bool"] + tail) if set(lead + tail) <= set(cv) else None


def token_at(data: bytes, offset: int) -> str:
    if offset > 0 and (data[offset - 1:offset].isalnum() or data[offset - 1:offset] == b"_"):
        return ""
    match = _TOKEN.match(data, offset)
    return match.group(0).decode("latin-1") if match else ""


def line_column(data: bytes, offset: int) -> tuple[int, int]:
    return (data.count(b"\n", 0, offset) + 1,
            offset - (data.rfind(b"\n", 0, offset) + 1) + 1)


# --------------------------------------------------------------------------
# Native inventory

def _dreamcast_names() -> list[str]:
    """The decorated (MSVC) names of the Dreamcast NB11 symbol records."""
    from homm3.core import inputs
    return sorted({name for name in inputs.dreamcast_symbols().names.values()
                   if name.startswith("?")})


def _undname(names: list[str]) -> list[str]:
    result = subprocess.run(["llvm-undname"], input="\n".join(names) + "\n",
                            capture_output=True, text=True, check=False)
    blocks = [b.split("\n") for b in result.stdout.strip("\n").split("\n\n")]
    table = {}
    for block in blocks:
        if len(block) >= 2 and not block[1].startswith("error:"):
            table[block[0]] = block[1]
    return [table.get(n, "") for n in names]


def _loki_path(root: Path) -> Path | None:
    from homm3.core import inputs
    return inputs.loki_dynsym(root)


def natives(root: Path) -> list[dict]:
    """Every compared native symbol (cached in build/bool-literals/natives.json)."""
    dreamcast = root / DREAMCAST
    loki = _loki_path(root)
    from homm3.analysis import hd_android
    hd = hd_android.locate(root)
    stamp = [VERSION]
    for path in (dreamcast, loki, hd):
        stamp.append([str(path), path.stat().st_size, int(path.stat().st_mtime)]
                     if path and path.is_file() else None)
    cache = root / CACHE / "natives.json"
    if cache.is_file():
        data = json.loads(cache.read_text(encoding="utf-8"))
        if data.get("stamp") == stamp:
            return data["symbols"]
    symbols = []
    if dreamcast.is_file():
        names = _dreamcast_names()
        for mangled, text in zip(names, _undname(names)):
            row = parse_msvc(text) if text else None
            if row:
                symbols.append(dict(row, source="dreamcast", mangled=mangled))
    else:
        print(f"[bool-literals] no {DREAMCAST}; Dreamcast names skipped", file=sys.stderr)
    if loki:
        for line in loki.read_text(encoding="utf-8", errors="replace").splitlines():
            parts = line.split("\t")
            if line.startswith("#") or len(parts) < 5 or parts[2] != "FUNC":
                continue
            row = parse_loki(parts[4])
            if row:
                symbols.append(dict(row, source="loki", mangled=parts[3]))
    else:
        print("[bool-literals] no Loki h3maped.dynsym.tsv; Loki names skipped",
              file=sys.stderr)
    if hd:
        # The game's own functions as the HD port kept them (no return types;
        # template instances and port/runtime symbols are not compared).
        for row in hd_android.rows(root):
            if row["origin"] != "game" or row["kind"] != "function":
                continue
            parsed = parse_loki(row["demangled"])
            if parsed:
                symbols.append(dict(parsed, source="hd", mangled=row["mangled"]))
    else:
        print("[bool-literals] no HD Android libhomm3.so; HD names skipped", file=sys.stderr)
    cache.parent.mkdir(parents=True, exist_ok=True)
    cache.write_text(json.dumps({"stamp": stamp, "symbols": symbols}), encoding="utf-8")
    return symbols


# --------------------------------------------------------------------------
# libclang scan

def _overridden(ci):
    """clang_getOverriddenCursors, which this cindex does not wrap."""
    import ctypes
    lib = ctypes.CDLL(ci.conf.lib._name)
    function = lib.clang_getOverriddenCursors
    function.argtypes = [ci.Cursor, ctypes.POINTER(ctypes.POINTER(ci.Cursor)),
                         ctypes.POINTER(ctypes.c_uint)]
    function.restype = None
    dispose = lib.clang_disposeOverriddenCursors
    dispose.argtypes = [ctypes.POINTER(ci.Cursor)]
    dispose.restype = None

    def overridden(cursor) -> list[str]:
        array = ctypes.POINTER(ci.Cursor)()
        count = ctypes.c_uint()
        function(cursor, ctypes.byref(array), ctypes.byref(count))
        usrs = [array[i].get_usr() for i in range(count.value)]
        if count.value:
            dispose(array)
        return usrs
    return overridden


class UnitText:
    """Project-relative paths, file bytes and declaration helpers shared by
    the libclang sweeps (files outside the root or under `skip` are None)."""

    def __init__(self, ci, root: Path, skip=()):
        self.ci = ci
        self.root = root.resolve()
        self.skip = tuple(Path(s).resolve() for s in skip)
        self.project: dict = {}
        self.contents: dict = {}
        from homm3.core.clang import file_location
        self._file_location = file_location(ci)
        K = ci.CursorKind
        self.scopes = {K.NAMESPACE, K.CLASS_DECL, K.STRUCT_DECL, K.UNION_DECL}

    def locate(self, location):
        """Return the physical path and byte offset used by the source sweeps."""
        return self._file_location(location)[:2]

    def relative(self, name):
        if name not in self.project:
            path = Path(name).resolve()
            inside = path.is_relative_to(self.root) and \
                not any(path.is_relative_to(s) for s in self.skip)
            self.project[name] = path.relative_to(self.root).as_posix() if inside else None
        return self.project[name]

    def text_of(self, path):
        if path not in self.contents:
            self.contents[path] = (self.root / path).read_bytes()
        return self.contents[path]

    def qualified(self, cursor) -> str | None:
        """`Scope::Name` through namespaces and classes; None inside a
        function, an anonymous scope or a template."""
        parts = [cursor.spelling]
        parent = cursor.semantic_parent
        while parent is not None and parent.kind != self.ci.CursorKind.TRANSLATION_UNIT:
            if parent.kind not in self.scopes or not parent.spelling:
                return None
            parts.append(parent.spelling)
            parent = parent.semantic_parent
        return "::".join(reversed(parts))

    def type_range(self, cursor, name_location):
        """(file, start, end, text) of the type written before the name."""
        start_file, start = self.locate(cursor.extent.start)
        name_file, end = self.locate(name_location)
        if start_file is None or start_file != name_file or end < start:
            return None
        rel = self.relative(start_file)
        if rel is None:
            return None
        data = self.text_of(rel)
        text = data[start:end].decode("latin-1")
        qualifier = re.search(r"(?:[A-Za-z_]\w*\s*::\s*)+$", text)
        if qualifier:
            text = text[:qualifier.start()]
        words = text.rstrip()
        stripped = words.lstrip()
        start += len(words) - len(stripped)
        while True:                                   # specifiers, claim macros
            head = re.match(r"([A-Za-z_]\w*)\s+", stripped)
            macro = re.match(r"[A-Z][A-Z0-9_]*\s*\([^()]*\)\s*|//[^\n]*\n\s*|"
                             r"/\*.*?\*/\s*", stripped, re.S)
            if macro:
                head = macro
            elif not head or head.group(1) not in _SPECIFIERS:
                break
            start += head.end()
            stripped = stripped[head.end():]
        return rel, start, start + len(stripped), stripped


def scan_unit(ci, source: Path, arguments, root: Path, names: frozenset, skip=()) -> dict:
    """Declarations named natively and bool literal sites of one unit."""
    unit_text = UnitText(ci, root, skip)
    relative, text_of = unit_text.relative, unit_text.text_of
    qualified, type_range = unit_text.qualified, unit_text.type_range
    K = ci.CursorKind
    T = ci.TypeKind
    locate = unit_text.locate
    overridden = _overridden(ci)
    from homm3.core.clang import parse_source
    unit = parse_source(ci.Index.create(), source, list(arguments))
    errors = [str(d) for d in unit.diagnostics if d.severity >= ci.Diagnostic.Error]
    function_kinds = {K.FUNCTION_DECL, K.CXX_METHOD, K.CONSTRUCTOR, K.DESTRUCTOR,
                      K.CONVERSION_FUNCTION}
    template_kinds = {K.FUNCTION_TEMPLATE, K.CLASS_TEMPLATE,
                      K.CLASS_TEMPLATE_PARTIAL_SPECIALIZATION}
    scopes = unit_text.scopes
    integers = {T.CHAR_U, T.UCHAR, T.USHORT, T.UINT, T.ULONG, T.ULONGLONG, T.CHAR_S,
                T.SCHAR, T.WCHAR, T.SHORT, T.INT, T.LONG, T.LONGLONG, T.ENUM}
    pointers = {T.POINTER, T.LVALUEREFERENCE, T.RVALUEREFERENCE, T.MEMBERPOINTER}

    def category(cursor_type) -> str:
        canonical = cursor_type.get_canonical()
        if canonical.kind == T.BOOL:
            return "bool"
        if canonical.kind in integers:
            return "integer"
        if canonical.kind in pointers:
            pointee = canonical.get_pointee().get_canonical()
            if pointee.kind == T.BOOL:
                return "pointer:bool"
            if pointee.kind in integers:
                return "pointer:integer"
            return "pointer"
        if canonical.kind in (T.FLOAT, T.DOUBLE, T.LONGDOUBLE):
            return "float"
        if canonical.kind == T.VOID:
            return "void"
        return "record"

    def class_name(cursor_type) -> str:
        canonical = cursor_type.get_canonical()
        while canonical.kind in pointers:
            canonical = canonical.get_pointee().get_canonical()
        if canonical.kind != T.RECORD:
            return ""
        return base_name(canonical.spelling.split("<", 1)[0])

    def width(cursor_type) -> int:
        """Size in bytes of the type, or of what a pointer/reference names."""
        canonical = cursor_type.get_canonical()
        if canonical.kind in pointers:
            canonical = canonical.get_pointee().get_canonical()
        try:
            return canonical.get_size()
        except Exception:
            return -1

    decls: dict = {}
    overrides: dict = {}

    def record_decl(cursor, kind):
        rel_file = cursor.location.file and relative(cursor.location.file.name)
        if rel_file is None:
            return
        name = qualified(cursor)
        virtual = kind == "function" and cursor.kind == K.CXX_METHOD and \
            cursor.is_virtual_method()
        if virtual:
            bases = overridden(cursor)
            if bases:
                overrides.setdefault(cursor.get_usr(), sorted(set(bases)))
        if name is None or (name not in names and not virtual):
            return
        if kind == "function":
            params = list(cursor.get_arguments())
            types = [category(p.type) for p in params]
            classes = [class_name(p.type) for p in params]
            widths = [width(p.type) for p in params]
            spans = []
            for param in params:
                where = param.location if param.spelling else param.extent.end
                spans.append(type_range(param, where))
            result = cursor.result_type
            ret = category(result) if cursor.kind not in (K.CONSTRUCTOR, K.DESTRUCTOR) \
                else None
            ret_span = type_range(cursor, cursor.location) if ret else None
            ret_width = width(result) if ret else None
        else:
            types, spans, classes, widths = [], [], [], []
            ret = category(cursor.type)
            ret_width = width(cursor.type)
            ret_span = type_range(cursor, cursor.location)
        scalar = ("bool", "integer", "pointer:bool", "pointer:integer")
        if not any(t in scalar for t in types + [ret]):
            return
        _, offset = locate(cursor.location)
        key = (rel_file, offset)
        decls.setdefault(key, {
            "name": name, "kind": kind, "usr": cursor.get_usr(), "virtual": virtual,
            "file": rel_file, "offset": offset,
            "line": line_column(text_of(rel_file), offset)[0],
            "params": types, "classes": classes, "widths": widths, "param_spans": spans,
            "return": ret, "return_width": ret_width, "return_span": ret_span,
            "definition": cursor.is_definition()})

    sites: dict = {}
    allowed = {K.CALL_EXPR, K.VAR_DECL, K.FIELD_DECL, K.PARM_DECL, K.RETURN_STMT,
               K.BINARY_OPERATOR, K.CONSTRUCTOR, K.INIT_LIST_EXPR}

    def record_literal(literal, chain, function):
        path, offset = locate(literal.location)
        if path is None:
            return
        rel = relative(path)
        if rel is None:
            return
        data = text_of(rel)
        spelling = token_at(data, offset)
        if spelling not in LITERALS:
            return
        expansion = literal.location
        if expansion.file is None or expansion.file.name != path or expansion.offset != offset:
            return                                    # a macro's argument or body
        parents = [c for c in chain if c.kind != K.PAREN_EXPR]
        if len(parents) < 2:
            return
        cast, context = parents[-1], parents[-2]
        if cast.kind != K.UNEXPOSED_EXPR or cast.type.get_canonical().kind != T.BOOL:
            return
        if context.kind == K.UNEXPOSED_EXPR and len(parents) > 2 and \
                context.type.get_canonical().kind == T.BOOL:
            context = parents[-3]                     # a copy/construct wrapper
        if context.kind not in allowed:
            return
        role = context.kind.name.lower()
        target = None
        if context.kind in (K.VAR_DECL, K.FIELD_DECL, K.PARM_DECL):
            target = qualified(context) or context.spelling
        if context.kind in (K.VAR_DECL, K.FIELD_DECL, K.PARM_DECL) and \
                context.type.get_canonical().kind != T.BOOL:
            return
        if context.kind == K.BINARY_OPERATOR:
            try:
                operator = context.binary_operator.name
            except Exception:
                operator = ""
            if operator != "Assign":
                return
            role = "assignment"
            left = next(iter(context.get_children()), None)
            if left is not None and left.referenced is not None:
                target = qualified(left.referenced) or left.referenced.spelling
        if context.kind == K.CALL_EXPR:
            children = list(context.get_children())
            if children and children[0] == cast:
                return                                # the callee itself
            role = "argument"
            if context.referenced is not None:
                target = qualified(context.referenced) or context.referenced.spelling
        if context.kind == K.CONSTRUCTOR:
            members = [c for c in context.get_children() if c.kind == K.MEMBER_REF
                       and c.extent.start.offset < literal.extent.start.offset]
            if members:
                target = qualified(members[-1].referenced) if members[-1].referenced \
                    else members[-1].spelling
        if context.kind == K.RETURN_STMT:
            if function is None or function[2] != "bool":
                return
            target = function[3]
        key = (rel, offset)
        if key not in sites:
            line, column = line_column(data, offset)
            sites[key] = {"file": rel, "offset": offset, "line": line, "column": column,
                          "spelling": spelling, "role": role, "target": target,
                          "function": function[1] if function else None}

    limit = sys.getrecursionlimit()
    sys.setrecursionlimit(max(limit, 20000))

    def visit(cursor, chain, function, in_template):
        kind = cursor.kind
        if kind == K.INTEGER_LITERAL:
            if not in_template:
                record_literal(cursor, chain, function)
            return
        if kind in template_kinds:
            in_template = True
        if not in_template and kind in function_kinds:
            owner = cursor.semantic_parent
            if owner is not None and owner.kind in template_kinds:
                in_template = True
        if not in_template and kind in function_kinds:
            record_decl(cursor, "function")
            if cursor.is_definition():
                ret = None
                if kind not in (K.CONSTRUCTOR, K.DESTRUCTOR):
                    ret = "bool" if cursor.result_type.get_canonical().kind == T.BOOL \
                        else "other"
                function = (cursor.get_usr(), cursor.displayname, ret, qualified(cursor))
        elif not in_template and kind == K.VAR_DECL and cursor.semantic_parent is not None \
                and cursor.semantic_parent.kind in scopes | {K.TRANSLATION_UNIT}:
            record_decl(cursor, "data")
        if kind in (K.TEMPLATE_REF, K.TYPE_REF):
            return
        inner = chain + [cursor]
        for child in cursor.get_children():
            visit(child, inner, function, in_template)

    try:
        for top in unit.cursor.get_children():
            location = top.location
            if location.file is None or relative(location.file.name) is None:
                continue
            visit(top, [], None, False)
    finally:
        sys.setrecursionlimit(limit)
    return {"errors": len(errors), "first_errors": errors[:5],
            "decls": sorted(decls.values(), key=lambda d: (d["file"], d["offset"])),
            "overrides": overrides,
            "sites": sorted(sites.values(), key=lambda s: (s["file"], s["offset"]))}


# --------------------------------------------------------------------------
# Extraction driver (one child process per image, as null_constants)

_CI = None


class Tool:
    """One libclang sweep over the images' units: its module (which defines
    ``scan_unit(ci, source, arguments, root, names, skip)`` and runs
    ``--image-run``), cache directory, cache version and the native names
    handed to every scan. bool-literals and enum-literals share the driver."""

    def __init__(self, label, module, cache, version, names):
        self.label, self.module, self.cache, self.version = label, module, cache, version
        self.names = names                            # root -> frozenset of names


def _bool_names(root: Path) -> frozenset:
    return frozenset(row["name"] for row in natives(root))


BOOL = Tool("bool-literals", "homm3.cleanliness.bool_literals", CACHE, VERSION, _bool_names)


def _worker(job):
    global _CI
    module, source, arguments, root, names, skip, out, mark = job
    if _CI is None:
        from homm3.analysis.access_facts import load_cindex
        _CI = load_cindex()
    import importlib
    scanner = importlib.import_module(module)
    try:
        facts = scanner.scan_unit(_CI, Path(source), arguments, Path(root), names, skip)
    except Exception as error:
        facts = {"errors": 1, "first_errors": [f"{type(error).__name__}: {error}"]}
    facts["fingerprint"] = mark
    facts["source"] = str(Path(source).relative_to(root))
    Path(out).parent.mkdir(parents=True, exist_ok=True)
    temporary = f"{out}.{os.getpid()}.tmp"
    with open(temporary, "w", encoding="utf-8") as handle:
        json.dump(facts, handle, separators=(",", ":"))
    os.replace(temporary, out)
    return facts["source"], facts["errors"]


def _cache_path(root: Path, image: str, source: str, cache: str = CACHE) -> Path:
    return root / cache / image / (source.replace("/", "__") + ".json")


def _fresh(path: Path, mark: str) -> bool:
    """Worker failures have a fingerprint too. Never reuse them as a successful parse."""
    try:
        cached = json.loads(path.read_text(encoding="utf-8"))
    except (OSError, ValueError):
        return False
    return isinstance(cached, dict) and cached.get("fingerprint") == mark and cached.get("errors") == 0


def extract_image(root: Path, image: str, jobs: int, only=(), tool: Tool = BOOL) -> dict:
    from homm3.analysis.enum_contexts import closure_hash, image_units
    from homm3.core.compiler_profile import Profiles
    from homm3.core.project import Project
    profiles = Profiles(Project(root))
    if profiles.mirror is None:
        sys.exit("VC6 header mirror unavailable; run a build first")
    skip = [str(profiles.mirror), str(root / "vendor"), str(root / "build")]
    # The include directory has a stable path when its VC6 compatibility
    # patches change. The project include closure cannot see those changes.
    mirror_stamp = (profiles.mirror / ".mirror-stamp").read_text()
    names = tool.names(root)
    names_hash = hashlib.sha256("\n".join(sorted(names)).encode()).hexdigest()
    cache: dict = {}
    hashes: dict = {}
    todo, fresh = [], 0
    for source in image_units(root, image):
        if only and Path(source).stem not in only:
            continue
        arguments = [*profiles.for_source(root / source), "-fsyntax-only", "-ferror-limit=0"]
        text = (f"{tool.version}\0{mirror_stamp}\0{names_hash}\0{' '.join(map(str, arguments))}\0"
                f"{closure_hash(root, source, cache, hashes)}")
        mark = hashlib.sha256(text.encode()).hexdigest()
        out = _cache_path(root, image, source, tool.cache)
        if _fresh(out, mark):
            fresh += 1
            continue
        todo.append((tool.module, str(root / source), arguments, str(root), names, skip,
                     str(out), mark))
    summary = {"image": image, "fresh": fresh, "parsed": 0, "error units": []}
    if todo:
        with ProcessPoolExecutor(max_workers=max(1, jobs)) as pool:
            for source, errors in pool.map(_worker, todo, chunksize=1):
                summary["parsed"] += 1
                if errors:
                    summary["error units"].append(f"{source} ({errors})")
    return summary


def extract(root: Path, jobs: int, images=None, only=(), tool: Tool = BOOL) -> int:
    """Refresh the cached units of the images, one child process per image
    (each selects its image through the environment)."""
    from homm3.core import images as images_module
    tool.names(root)                                  # build the native cache once, here
    status = 0
    for image in images or IMAGES:
        environment = dict(os.environ)
        environment[images_module.IMAGE_ENV] = image
        command = [sys.executable, "-m", tool.module,
                   "--image-run", image, "--jobs", str(jobs), *only]
        status |= subprocess.run(command, env=environment, cwd=root).returncode
    return status


def image_run(root: Path, image: str, jobs: int, only, tool: Tool = BOOL) -> int:
    """The body of a child's ``--image-run``."""
    summary = extract_image(root, image, jobs, set(only), tool)
    print(f"[{tool.label}] {summary['image']}: {summary['parsed']} unit(s) parsed, "
          f"{summary['fresh']} fresh", file=sys.stderr)
    for unit in summary["error units"][:12]:
        print(f"[{tool.label}]   clang errors: {unit}", file=sys.stderr)
    return 0


def cached_units(root: Path, cache: str, images=None):
    """(image, unit stem, facts) for every cached unit of the images."""
    for image in images or IMAGES:
        directory = root / cache / image
        if not directory.is_dir():
            continue
        for path in sorted(directory.glob("*.json")):
            data = json.loads(path.read_text(encoding="utf-8"))
            yield image, Path(data.get("source", path.stem)).stem, data


def load(root: Path, images=None) -> tuple[list, dict, list]:
    """(declarations, overrides, sites), merged over the cached units of the
    images; each declaration and site carries the (image, unit)s that see it."""
    decls: dict = {}
    overrides: dict = defaultdict(set)
    sites: dict = {}
    for image, unit, data in cached_units(root, CACHE, images):
        for row in data.get("decls", []):
            decls.setdefault((row["file"], row["offset"]), dict(row, units=set()))
            decls[(row["file"], row["offset"])]["units"].add((image, unit))
        for usr, bases in data.get("overrides", {}).items():
            overrides[usr].update(bases)
        for row in data.get("sites", []):
            sites.setdefault((row["file"], row["offset"]), dict(row, units=set()))
            sites[(row["file"], row["offset"])]["units"].add((image, unit))
    return (sorted(decls.values(), key=lambda d: (d["file"], d["offset"])), overrides,
            sorted(sites.values(), key=lambda s: (s["file"], s["offset"])))


# --------------------------------------------------------------------------
# Findings

def load_reviews(path: Path) -> set[tuple[str, str]]:
    """(qualified name, position) pairs config/reviews/bool-literals.tsv keeps
    as written; positions are 1-based parameter numbers or return/type."""
    if not path.is_file():
        return set()
    kept = set()
    for line in path.read_text(encoding="utf-8").splitlines():
        if not line.strip() or line.startswith("#") or line.startswith("name\t"):
            continue
        fields = line.split("\t")
        if len(fields) >= 3:
            kept.add((fields[0], fields[1]))
    return kept


def review_key(position) -> str:
    return position if position in ("return", "type") else str(position + 1)


def declaration_findings(decls: list[dict], symbols: list[dict], kept=frozenset()) -> list[dict]:
    """One row per (declaration group, position) whose native type disagrees
    about bool. Positions are parameter indices, or 'return'/'type'; a
    reviewed (name, position) in `kept` is not a finding."""
    by_name = defaultdict(list)
    for row in symbols:
        by_name[(row["name"], row["kind"])].append(row)
    groups = defaultdict(list)
    for decl in decls:
        groups[decl["usr"]].append(decl)
    out = []
    for usr, members in sorted(groups.items(), key=lambda kv: (kv[1][0]["file"],
                                                              kv[1][0]["offset"])):
        decl = members[0]
        candidates = by_name.get((decl["name"], decl["kind"]), [])
        if decl["kind"] == "function":
            ours = decl["params"]
            described = list(zip(ours, decl.get("classes") or [""] * len(ours)))
            matches = [c for c in candidates
                       if compatible([describe_param(native_category(t), t)
                                      for t in c["params"]], described)]
        else:
            ours = []
            matches = candidates
        if not matches:
            continue
        positions = list(range(len(ours))) + ["return" if decl["kind"] == "function"
                                              else "type"]
        for position in positions:
            if position in ("return", "type"):
                mine = decl["return"]
                natives_at = {native_category(c["return"] if position == "return"
                                              else c["type"])
                              for c in matches if (c.get("return") if position == "return"
                                                   else c.get("type"))}
            else:
                mine = ours[position]
                natives_at = {native_category(c["params"][position]) for c in matches}
            if len(natives_at) != 1 or mine is None:
                continue
            if (decl["name"], review_key(position)) in kept:
                continue
            native = natives_at.pop()
            if (native, mine) in (("bool", "integer"), ("pointer:bool", "pointer:integer")):
                spans = [span for member in members for span in _spans(member, position)
                         if span]
                if any(re.search(r"\bBOOL\b", span[3]) for span in spans):
                    continue                          # Win32/MFC BOOL is the API's int
                size = (decl.get("return_width") if position in ("return", "type")
                        else (decl.get("widths") or [None] * len(ours))[position])
                # A byte is bool lowered; a wider integer is a Windows change of
                # the interface (Complete widened DC's bool magicTerrain to a
                # terrain id): reported, never retyped.
                kind = "declare" if size == 1 else "declare-wide"
            elif (native, mine) in (("integer", "bool"), ("pointer:integer", "pointer:bool")):
                kind = "declare-native"
            else:
                continue
            evidence = sorted({f"{c['source']}:{c['mangled']}" for c in matches})
            out.append({"kind": kind, "usr": usr, "name": decl["name"],
                        "position": position, "members": members, "evidence": evidence})
    return out


def _spans(decl: dict, position) -> list:
    if position in ("return", "type"):
        return [decl["return_span"]]
    spans = decl["param_spans"]
    return [spans[position]] if position < len(spans) else [None]


def declaration_edits(finding: dict, decls: list[dict], overrides: dict) -> list:
    """(file, start, end, old, new) for a declare finding: every member of
    its group and, for a virtual, the related overriders and bases."""
    usrs = {finding["usr"]}
    if any(m["virtual"] for m in finding["members"]):
        changed = True
        while changed:                                # bases and overriders, closed
            changed = False
            for usr, bases in overrides.items():
                if usr in usrs and not set(bases) <= usrs:
                    usrs |= set(bases)
                    changed = True
                if set(bases) & usrs and usr not in usrs:
                    usrs.add(usr)
                    changed = True
    edits = []
    for decl in decls:
        if decl["usr"] not in usrs:
            continue
        for span in _spans(decl, finding["position"]):
            if span is None:
                edits.append((decl["file"], decl["offset"], None, None, None))
                continue
            path, start, end, text = span
            new = type_rewrite(text)
            edits.append((path, start, end, text, new))
    return sorted(set(edits), key=lambda e: (e[0], e[1]))


def describe(finding: dict) -> str:
    first = min(finding["members"], key=lambda d: (not d.get("definition"), d["file"]))
    place = f"{first['file']}:{first['line']}"
    where = finding["position"]
    what = "return" if where == "return" else "type" if where == "type" else f"parameter {where + 1}"
    verdict = "is not bool natively" if finding["kind"] == "declare-native" \
        else "is bool natively"
    spans = [s for s in _spans(first, where) if s]
    if spans:
        verdict = f"is `{spans[0][3]}` here, " + verdict
    return (f"{place}: {finding['kind']}: {finding['name']} {what} {verdict} "
            f"({', '.join(finding['evidence'][:2])})")


def apply_edits(root: Path, edits: list) -> tuple[int, list[str]]:
    """Apply (file, start, end, old, new) edits last first; returns the count
    and the problems (stale offsets, spellings the rewrite does not handle)."""
    problems, applied = [], 0
    by_file = defaultdict(list)
    for edit in edits:
        by_file[edit[0]].append(edit)
    for path, items in sorted(by_file.items()):
        data = (root / path).read_bytes()
        out = data
        for _path, start, end, old, new in sorted(set(items), key=lambda e: -e[1]):
            if old is None or new is None:
                line = line_column(data, start)[0]
                problems.append(f"{path}:{line}: type spelling not rewritable "
                                f"({old!r}); edit by hand")
                continue
            if out[start:end].decode("latin-1") != old:
                problems.append(f"{path}:{line_column(data, start)[0]}: stale (re-extract)")
                continue
            out = out[:start] + new.encode() + out[end:]
            applied += 1
        if out != data:
            (root / path).write_bytes(out)
    return applied, problems


def respell_sites(root: Path, sites: list[dict]) -> tuple[int, list[str]]:
    problems, changed = [], 0
    by_file = defaultdict(list)
    for site in sites:
        by_file[site["file"]].append(site)
    for path, items in sorted(by_file.items()):
        data = (root / path).read_bytes()
        out = data
        for site in sorted(items, key=lambda s: -s["offset"]):
            offset, old = site["offset"], site["spelling"]
            if token_at(out, offset) != old:
                problems.append(f"{path}:{site['line']}:{site['column']}: stale (re-extract)")
                continue
            out = out[:offset] + LITERALS[old].encode() + out[offset + len(old):]
            changed += 1
        if out != data:
            (root / path).write_bytes(out)
    return changed, problems


def report(root: Path, images=None, kinds=None, quiet=False, names=()):
    symbols = natives(root)
    decls, overrides, sites = load(root, images)
    findings = declaration_findings(decls, symbols, load_reviews(root / REVIEWS))
    if names:
        findings = [f for f in findings if f["name"] in names]
        sites = [s for s in sites if s.get("target") in names]
    rows = []
    if not kinds or "declare" in kinds:
        for finding in findings:
            rows.append(describe(finding))
    if not kinds or "literal" in kinds:
        for site in sites:
            rows.append(f"{site['file']}:{site['line']}:{site['column']}: literal: "
                        f"{site['spelling']} -> {LITERALS[site['spelling']]} "
                        f"({site['role']}{' of ' + site['target'] if site.get('target') else ''}"
                        f"{', in ' + site['function'] if site['function'] else ''})")
    if not quiet:
        for row in rows:
            print(row)
    return findings, decls, overrides, sites, rows


REVIEW_KINDS = (": declare-native: ", ": declare-wide: ")


def gated(rows: list[str]) -> list[str]:
    """The finding rows that fail the command: not the review-only kinds."""
    return [row for row in rows if not any(kind in row for kind in REVIEW_KINDS)]


def main(argv=None) -> int:
    from homm3.core import common
    ap = argparse.ArgumentParser(prog="homm3 bool-literals",
                                 description=__doc__.split("\n\n")[0])
    ap.add_argument("--fix", action="store_true",
                    help="retype the declarations, re-extract, respell the literals")
    ap.add_argument("--images", type=lambda s: s.split(","), default=None)
    ap.add_argument("--kind", choices=("declare", "literal"), action="append")
    ap.add_argument("--jobs", type=int, default=8)
    ap.add_argument("--name", action="append", default=[],
                    help="only this qualified name's declarations and the literals "
                         "that reach it (a callee, variable, member or function)")
    ap.add_argument("--no-extract", action="store_true", help="report the cache as it is")
    ap.add_argument("--image-run", metavar="IMAGE", help=argparse.SUPPRESS)
    ap.add_argument("units", nargs="*", help="only these units (stems)")
    args = ap.parse_args(argv)
    root = Path(common.HOMM3_DIR)
    if args.image_run:
        return image_run(root, args.image_run, args.jobs, args.units)
    if not args.no_extract:
        extract(root, args.jobs, args.images, args.units)
    findings, decls, overrides, sites, rows = report(root, args.images, args.kind,
                                                     quiet=args.fix, names=args.name)
    if args.fix:
        kinds = args.kind or ("declare", "literal")
        if "declare" in kinds:
            edits = []
            for finding in findings:
                if finding["kind"] == "declare":
                    edits += declaration_edits(finding, decls, overrides)
            applied, problems = apply_edits(root, edits)
            for problem in problems:
                print(f"[bool-literals] {problem}", file=sys.stderr)
            print(f"[bool-literals] retyped {applied} declaration spelling(s)")
            if applied:
                extract(root, args.jobs, args.images, args.units)
                sites = report(root, args.images, ["literal"], quiet=True,
                               names=args.name)[3]
        if "literal" in kinds:
            changed, problems = respell_sites(root, sites)
            for problem in problems:
                print(f"[bool-literals] {problem}", file=sys.stderr)
            print(f"[bool-literals] respelled {changed} literal(s)")
        if not args.no_extract:
            extract(root, args.jobs, args.images, args.units)
        findings, decls, overrides, sites, rows = report(root, args.images, args.kind,
                                                         names=args.name)
    declare = sum(f["kind"] == "declare" for f in findings)
    reverse = sum(f["kind"] == "declare-native" for f in findings)
    wide = sum(f["kind"] == "declare-wide" for f in findings)
    print(f"bool literals: {declare} declaration(s) bool natively, {len(sites)} literal "
          f"site(s); review: {wide} wider than a byte here, {reverse} bool only here")
    return 1 if gated(rows) else 0


if __name__ == "__main__":
    sys.exit(main())

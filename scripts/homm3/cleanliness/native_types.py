"""homm3 native-types - declarations take the types the native symbols record.

The native builds record the type of nearly every declaration: Dreamcast
`H3.EXE`'s CodeView types each procedure's parameters and return (also every
method a class declares, inline ones included), each class data member, each
global and file static, and each named parameter and local of a procedure;
its MSVC decorated names repeat the signatures of the public functions and
data. The Loki editor's g++ 2.95 names carry the parameter types of the
editor's functions, and the HD Android port's Itanium names (homm3 hd)
those of the game's functions. Dreamcast is the older RoE build: its type is the
original's unless Complete's retail contradicts it.

libclang reads every unit of the three images (the bool-literals/enum-literals
driver, cached under build/native-types/<image>/) and compares each of our
declarations that meets a native one, layer by layer:

  integer     another integer type: `int`/`long` (`H`/`J`), signedness,
              `char`/`signed char`/`unsigned char`, `short`, `__int64`
  float       `float`/`double`
  const       a `const`/`volatile` layer differs (pointee constness, a
              `const` member or global; the top level of a by-value
              parameter or return is not part of a signature and is ignored)
  indirection pointer against reference, a different number of layers, or
              an array against a pointer
  pointee     a pointer or reference to another type (Dreamcast's `void*`
              file handles against Complete's `TAbstractFile*`)
  record      another class/struct type
  category    an integer against a pointer or a record, and the like

Positions where either side is `bool` belong to `homm3 bool-literals`, and
where either side is an enum to `homm3 enum-literals`; their cv and
indirection layers are still compared here. Typedef names are compared
through their underlying types (CodeView keeps the underlying type).

Matching: functions by qualified name and arity (and coarse parameter
categories when overloaded; positions where the native candidates disagree
are skipped); members by class and name (exact, the reviewed rename table
docs/reference/original-member-names.tsv, or the scope/Hungarian folding when
unique); globals by name (also docs/reference/original-names.tsv); locals by
procedure and name. Game declarations meet Dreamcast and HD, editor declarations
Loki.

`--fix` rewrites `const` findings and the `integer`/`float` findings that keep
the storage size (`int`/`long`, `char`/`signed char`; `--width` adds the rest),
(the object's own `const` is left to review: adding it needs the
declaration to take its initializer, removing it changes a namespace-scope
object's linkage), whose written type
is plain words, `*`, `&` and cv-qualifiers (a typedef name or a template is
left to hand review), in every redeclaration, the definition and, for a
virtual, its overriders and bases. A retyped function changes its mangled
name: build every unit that sees it in every image and refresh the owning
units' targets with `homm3 delink --unit`. A retype that moves a function's
bytes or drops a score means Complete changed the type: revert it and record
it beside the declaration.

  homm3 native-types [--images KEYS] [--kind K ...] [--name NAME ...] [--native SRC]
                     [--summary] [--no-extract] [UNIT ...]
  homm3 native-types --fix [...]
"""
from __future__ import annotations

import argparse
from collections import Counter, defaultdict
import csv
import json
from pathlib import Path
import re
import sys

from homm3.cleanliness import bool_literals as bl

VERSION = 1
NATIVE_VERSION = 4
CACHE = "build/native-types"
KINDS = ("integer", "float", "const", "indirection", "pointee", "record", "category")
FIXABLE = ("integer", "float", "const")

INTEGERS = {"char", "signed char", "unsigned char", "short", "unsigned short", "int",
            "unsigned int", "long", "unsigned long", "__int64", "unsigned __int64",
            "wchar_t"}
FLOATS = {"float", "double", "long double"}
SIZES = {"char": 1, "signed char": 1, "unsigned char": 1, "short": 2, "unsigned short": 2,
         "wchar_t": 2, "int": 4, "unsigned int": 4, "long": 4, "unsigned long": 4,
         "__int64": 8, "unsigned __int64": 8, "float": 4, "double": 8, "long double": 8}


def same_width(native: dict, ours: dict) -> bool:
    """A base change that keeps the storage size (int/long, char/signed char)."""
    a, b = SIZES.get(native["base"]), SIZES.get(ours["base"])
    return a is not None and a == b


# --------------------------------------------------------------------------
# Type shapes (pure; unit-tested)
#
# A shape is {"base", "kind", "cv": [set per layer, base first], "ind":
# [indirection per layer above the base: "*", "&" or "[N]"]}.

def canonical_builtin(words: list[str]) -> str | None:
    """`unsigned` -> `unsigned int`, `long int` -> `long`, `signed short` ->
    `short`; None when the words are not one builtin type."""
    w = [x for x in words if x not in ("const", "volatile")]
    if not w:
        return None
    counts = Counter(w)
    unsigned = counts.pop("unsigned", 0)
    signed = counts.pop("signed", 0)
    if unsigned and signed:
        return None
    rest = sorted(counts.elements())
    key = " ".join(rest)
    table = {"": "int", "int": "int", "char": "char", "short": "short",
             "int short": "short", "long": "long", "int long": "long",
             "long long": "__int64", "__int64": "__int64", "bool": "bool",
             "float": "float", "double": "double", "double long": "long double",
             "void": "void", "wchar_t": "wchar_t", "__wchar_t": "wchar_t"}
    base = table.get(key)
    if base is None:
        return None
    if base in ("bool", "float", "double", "long double", "void", "wchar_t"):
        return base if not (unsigned or signed) else None
    if base == "char":
        return "unsigned char" if unsigned else "signed char" if signed else "char"
    return f"unsigned {base}" if unsigned else base


def kind_of(base: str, enum: bool = False) -> str:
    if enum:
        return "enum"
    if base == "bool":
        return "bool"
    if base in INTEGERS:
        return "int"
    if base in FLOATS:
        return "float"
    if base == "void":
        return "void"
    return "record"


def _tokens(text: str) -> list[str] | None:
    out, i = [], 0
    while i < len(text):
        c = text[i]
        if c.isspace():
            i += 1
        elif c in "*&":
            out.append(c)
            i += 1
        elif c == "[":
            j = text.find("]", i)
            if j < 0:
                return None
            out.append(text[i:j + 1].replace(" ", ""))
            i = j + 1
        elif c == "<":
            depth, j = 0, i
            while j < len(text):
                depth += {"<": 1, ">": -1}.get(text[j], 0)
                j += 1
                if depth == 0:
                    break
            if out and out[-1] not in ("*", "&"):
                out[-1] += text[i:j].replace(" ", "")
            else:
                return None
            i = j
        elif c.isalnum() or c in "_:":
            j = i
            while j < len(text) and (text[j].isalnum() or text[j] in "_:"):
                j += 1
            out.append(text[i:j])
            i = j
        else:
            return None                               # function types and the like
    return out


def parse_spelling(text: str, enum_names=()) -> dict | None:
    """A shape from an undname/g++/clang spelling (`class army const *`,
    `char const *`, `unsigned char`, `enum TArtifact`, `char [255]`)."""
    tokens = _tokens(text.replace("__ptr64", "").replace("__unaligned", ""))
    if not tokens:
        return None
    enum = False
    base_words, cv, ind = [], [set()], []
    for token in tokens:
        if token in ("class", "struct", "union"):
            continue
        if token == "enum":
            enum = True
            continue
        if token in ("const", "volatile"):
            cv[-1].add(token)
        elif token in ("*", "&") or token.startswith("["):
            if not base_words:
                return None
            ind.append(token)
            cv.append(set())
        elif ind:
            return None                               # a word after a declarator
        else:
            base_words.append(token)
    if not base_words:
        return None
    builtin = canonical_builtin(base_words)
    if builtin is None and len(base_words) != 1:
        return None
    base = builtin or base_words[0]
    # Arrays bind tighter than the qualifiers written before the base.
    return {"base": base, "kind": kind_of(base, enum or base in enum_names),
            "cv": [sorted(s) for s in cv], "ind": ind}


def record_key(base: str) -> str:
    """Compare class names by their unqualified, case/underscore-folded name;
    library templates by their outer name."""
    outer = base.split("<", 1)[0]
    return outer.rsplit("::", 1)[-1].replace("_", "").casefold()


def normalized(shape: dict) -> dict:
    """An array's qualifiers belong to its element (`const int[4]`)."""
    cv = [set(c) for c in shape["cv"]]
    for layer in range(len(shape["ind"]), 0, -1):
        if shape["ind"][layer - 1].startswith("["):
            cv[layer - 1] |= cv[layer]
            cv[layer] = set()
    return dict(shape, cv=[sorted(c) for c in cv])


def differences(native: dict, ours: dict, *, signature: bool) -> list[tuple[str, str]]:
    """[(kind, detail)] between a native and our shape (empty when equal).

    For a signature position the outermost cv layer is ignored."""
    native, ours = normalized(native), normalized(ours)
    out = []
    nat = [i[0] for i in native["ind"]]
    our = [i[0] for i in ours["ind"]]
    if nat != our:                                    # array extents: dreamcast layout
        if True:
            out.append(("indirection", f"{''.join(native['ind']) or 'value'} vs "
                                       f"{''.join(ours['ind']) or 'value'}"))
            return out
    nk, ok = native["kind"], ours["kind"]
    if "bool" in (nk, ok) or "enum" in (nk, ok):
        pass                                          # bool-literals / enum-literals
    elif native["ind"] and not native["ind"][0].startswith("[") and \
            (nk != ok or (nk == "record" and record_key(native["base"]) != record_key(ours["base"])
                          and not native["base"].startswith("std::"))):
        out.append(("pointee", f"{native['base']} vs {ours['base']}"))
    elif nk != ok:
        out.append(("category", f"{native['base']} vs {ours['base']}"))
    elif nk == "int" and native["base"] != ours["base"]:
        out.append(("integer", f"{native['base']} vs {ours['base']}"))
    elif nk == "float" and native["base"] != ours["base"]:
        out.append(("float", f"{native['base']} vs {ours['base']}"))
    elif nk == "record" and record_key(native["base"]) != record_key(ours["base"]) \
            and not native["base"].startswith("std::"):
        out.append(("record", f"{native['base']} vs {ours['base']}"))
    layers = len(native["cv"])
    for layer in range(layers):
        if signature and layer == layers - 1:
            continue
        if set(native["cv"][layer]) != set(ours["cv"][layer]):
            out.append(("const", f"layer {layer}: {' '.join(native['cv'][layer]) or '-'} vs "
                                 f"{' '.join(ours['cv'][layer]) or '-'}"))
    return out


def render(shape: dict, star_space: bool) -> str:
    """Project spelling of a shape: `const char*`, `long&`, `army* const`."""
    text = ("const " if "const" in shape["cv"][0] else "") + \
        ("volatile " if "volatile" in shape["cv"][0] else "") + shape["base"]
    for layer, token in enumerate(shape["ind"], 1):
        text += (" " if star_space else "") + token
        for q in ("const", "volatile"):
            if q in shape["cv"][layer]:
                text += " " + q
    return text


def rewrite(written: str, ours: dict, native: dict, signature: bool) -> str | None:
    """`written` (our declaration's type text) retyped to the native base and
    cv layers, or None when the spelling is not plain words and declarators
    or names something other than a builtin we can respell."""
    stripped = written.rstrip()
    trailing = written[len(stripped):]
    tokens = _tokens(stripped)
    if not tokens or any(t.startswith("[") or "<" in t for t in tokens):
        return None
    words = [t for t in tokens if t not in ("*", "&", "const", "volatile")]
    target = dict(native)
    target["cv"] = [list(c) for c in native["cv"]]
    if ours["kind"] in ("bool", "enum") or native["kind"] in ("bool", "enum"):
        target["base"], target["kind"] = ours["base"], ours["kind"]
        base_text = " ".join(words)
    elif native["base"] != ours["base"]:
        if canonical_builtin(words) is None:
            return None                               # a typedef name: review by hand
        base_text = native["base"]
    else:
        base_text = " ".join(words)
    if signature:                                     # keep our own top-level cv
        target["cv"][-1] = list(ours["cv"][-1])
    target["base"] = base_text
    # Array declarators follow the name: the written type holds the element
    # and any pointer layers outside it.
    arrays = [i for i, token in enumerate(target["ind"]) if token.startswith("[")]
    if arrays:
        if arrays != list(range(len(arrays))):
            return None                               # pointer to array and the like
        element = list(target["cv"][0])
        for layer in range(1, len(arrays) + 1):
            element += target["cv"][layer]
        target["cv"] = [sorted(set(element))] + target["cv"][len(arrays) + 1:]
        target["ind"] = target["ind"][len(arrays):]
    star_space = bool(re.search(r"\s[*&]", stripped))
    return render(target, star_space) + trailing


# --------------------------------------------------------------------------
# Native facts

def _cv_shape(types, index: int, enum_names=()) -> dict | None:
    cv, ind = [set()], []
    layers = []
    seen = 0
    while seen < 32:
        seen += 1
        item = types.get(index)
        kind = item["kind"]
        if kind == "modifier":
            cv[-1].update(item["qualifiers"])
            index = item["target"]
            continue
        if kind == "pointer":
            if item.get("mode") in (2, 3):
                return None                           # pointer to member
            layers.append(("&" if item.get("mode") == 1 else "*", cv[-1]))
            cv[-1] = set()
            cv[-1].update(q for q in item.get("qualifiers", ()) if q in ("const", "volatile"))
            layers[-1] = (layers[-1][0], set(cv[-1]) | layers[-1][1])
            cv[-1] = set()
            index = item["target"]
            continue
        if kind == "array":
            size = types.size(item["target"])
            count = item["size"] // size if size else ""
            layers.append((f"[{count}]", cv[-1]))
            cv[-1] = set()
            index = item["target"]
            continue
        break
    item = types.get(index)
    kind = item["kind"]
    if kind == "primitive":
        base = item["name"]
        base = {"HRESULT": "long"}.get(base, base)
    elif kind in ("class", "struct", "union", "enum"):
        base = item.get("name", "")
    else:
        return None
    if not base or base.startswith("cv_type_"):
        return None
    # layers were collected outermost first: the base is innermost.
    base_cv = cv[-1]
    ordered = list(reversed(layers))
    return {"base": base, "kind": kind_of(base, kind == "enum"),
            "cv": [sorted(base_cv)] + [sorted(q) for _token, q in ordered],
            "ind": [token for token, _q in ordered]}


def _signature(types, index: int) -> dict | None:
    item = types.get(index)
    if item.get("kind") != "function":
        return None
    arguments = types.get(item["arguments"]).get("types", [])
    params = [_cv_shape(types, t) for t in arguments if t]
    returns = _cv_shape(types, item["returns"]) if item["returns"] else None
    return {"params": params, "return": returns, "variadic": 0 in arguments}


def _member_aliases(root: Path) -> dict:
    path = root / "docs/reference/original-member-names.tsv"
    out = defaultdict(dict)
    if path.exists():
        rows = (l for l in path.read_text().splitlines() if l and not l.startswith("#"))
        for row in csv.DictReader(rows, delimiter="\t"):
            out[row["class"]][row["current_member"]] = row["dreamcast_member"]
    return out


def _data_aliases(root: Path) -> dict:
    path = root / "docs/reference/original-names.tsv"
    out = {}
    if path.exists():
        rows = (l for l in path.read_text().splitlines() if l and not l.startswith("#"))
        for row in csv.DictReader(rows, delimiter="\t"):
            out[row["current_name"]] = row["dreamcast_name"]
    return out


def lowered_bool(functions: dict, natives: list) -> None:
    """Retype CodeView `unsigned char` positions to `bool` where a Dreamcast
    decorated name of the same function and arity has `_N` there (in place)."""
    publics = defaultdict(list)
    for row in natives:
        if row["kind"] == "function" and row["source"] == "dreamcast":
            publics[row["name"]].append(row)

    def is_bool(text):
        shape = parse_spelling(text) if text else None
        return bool(shape) and shape["base"] == "bool" and not shape["ind"]

    def lowered(shape):
        return bool(shape) and shape["base"] == "unsigned char" and not shape["ind"]

    for name, signatures in functions.items():
        for sig in signatures:
            if sig.get("source") != "dreamcast-cv":
                continue
            for row in publics.get(name, ()):
                if len(row["params"]) != len(sig["params"]):
                    continue
                for i, text in enumerate(row["params"]):
                    if lowered(sig["params"][i]) and is_bool(text):
                        sig["params"][i] = dict(sig["params"][i], base="bool", kind="bool")
                if lowered(sig["return"]) and is_bool(row.get("return")):
                    sig["return"] = dict(sig["return"], base="bool", kind="bool")


def _native_build(root: Path) -> dict:
    from homm3.core import inputs
    from homm3.core.nb11_types import Types
    symbols = inputs.dreamcast_symbols()
    types = Types.from_symbols(symbols)
    functions = defaultdict(list)                     # name -> [signature]

    def add(name, sig, source):
        if not sig or "<" in name or "`" in name:
            return
        sig = dict(sig, source=source)
        if sig not in functions[name]:
            functions[name].append(sig)

    members = defaultdict(dict)
    for index in symbols.type_records:
        item = types.get(index)
        if item.get("kind") not in ("class", "struct", "union") or item.get("forward"):
            continue
        owner = item.get("name", "")
        if not owner or "<" in owner or owner.startswith("cv_type_"):
            continue
        for field in types.fields(item.get("fields", 0)):
            if field["kind"] in ("member", "static_member"):
                shape = _cv_shape(types, field["type"])
                if shape:
                    members[owner].setdefault(field["name"], shape)
            elif field["kind"] == "method":
                add(f"{owner}::{field['name']}", _signature(types, field["type"]),
                    "dreamcast-cv")
    locals_ = defaultdict(dict)
    for procedure in symbols.procedures.values():
        add(procedure.name, _signature(types, procedure.type_index), "dreamcast-cv")
        if "<" in procedure.name:
            continue
        for variable in procedure.variables:
            if variable.kind == "local":
                shape = _cv_shape(types, variable.type_index)
                if shape is None:
                    continue
                table = locals_[procedure.name]
                # Same-named locals of different types (separate scopes, or
                # several emissions of one name) name no single type.
                if table.setdefault(variable.name, shape) != shape:
                    table[variable.name] = None
    globals_ = {}
    procedures = {(p.module, p.record_offset): p for p in symbols.procedures.values()}
    for module, rows in symbols.module_info.items():
        for row in rows:
            if row.get("kind") not in ("global", "static") or row["name"].startswith("$"):
                continue
            shape = _cv_shape(types, row["type_index"])
            if not shape:
                continue
            owner = row.get("procedure")
            if owner is None:
                globals_.setdefault(row["name"], shape)
            else:
                procedure = procedures.get((module, owner))
                if procedure is not None and "<" not in procedure.name:
                    locals_[procedure.name].setdefault(row["name"], shape)
    # Dreamcast's CodeView lowers `bool` to T_UCHAR (0x20); its decorated
    # names keep `_N`. A position whose public symbol says bool is bool.
    lowered_bool(functions, bl.natives(root))
    # Decorated names: signatures of public functions without a CodeView type.
    for row in bl.natives(root):
        name = row["name"]
        if row["kind"] != "function":
            continue
        params = [parse_spelling(p) for p in row["params"]]
        ret = parse_spelling(row["return"]) if row.get("return") else None
        source = row["source"] if row["source"] in ("loki", "hd") else "dreamcast-name"
        if row["source"] in ("loki", "hd") or not functions.get(name):
            if all(p is not None for p in params):
                add(name, {"params": params, "return": ret, "variadic": False}, source)
    return {"functions": dict(functions), "members": dict(members),
            "globals": globals_,
            "locals": {name: {k: v for k, v in table.items() if v is not None}
                       for name, table in locals_.items()}}


def native_index(root: Path) -> dict:
    dreamcast = root / bl.DREAMCAST
    stamp = [NATIVE_VERSION, dreamcast.stat().st_size if dreamcast.is_file() else None]
    cache = root / CACHE / "natives.json"
    if cache.is_file():
        data = json.loads(cache.read_text(encoding="utf-8"))
        if data.get("stamp") == stamp:
            return data["index"]
    index = _native_build(root)
    cache.parent.mkdir(parents=True, exist_ok=True)
    cache.write_text(json.dumps({"stamp": stamp, "index": index}), encoding="utf-8")
    return index


def native_names(root: Path) -> frozenset:
    index = native_index(root)
    return frozenset([f"F:{n}" for n in index["functions"]] +
                     [f"C:{n}" for n in index["members"]] +
                     [f"G:{n}" for n in index["globals"]] +
                     [f"L:{n}" for n in index["locals"]])


TOOL = bl.Tool("native-types", "homm3.cleanliness.native_types", CACHE, VERSION, native_names)


# --------------------------------------------------------------------------
# libclang scan

def scan_unit(ci, source: Path, arguments, root: Path, names: frozenset, skip=()) -> dict:
    text = bl.UnitText(ci, root, skip)
    K, T = ci.CursorKind, ci.TypeKind
    locate = text.locate
    overridden = bl._overridden(ci)
    from homm3.core.clang import parse_source
    unit = parse_source(ci.Index.create(), source, list(arguments))
    errors = [str(d) for d in unit.diagnostics if d.severity >= ci.Diagnostic.Error]
    function_kinds = {K.FUNCTION_DECL, K.CXX_METHOD, K.CONSTRUCTOR, K.DESTRUCTOR,
                      K.CONVERSION_FUNCTION}
    template_kinds = {K.FUNCTION_TEMPLATE, K.CLASS_TEMPLATE,
                      K.CLASS_TEMPLATE_PARTIAL_SPECIALIZATION}
    record_kinds = {K.CLASS_DECL, K.STRUCT_DECL, K.UNION_DECL}
    builtins = {T.CHAR_S: "char", T.CHAR_U: "char", T.SCHAR: "signed char",
                T.UCHAR: "unsigned char", T.SHORT: "short", T.USHORT: "unsigned short",
                T.INT: "int", T.UINT: "unsigned int", T.LONG: "long",
                T.ULONG: "unsigned long", T.LONGLONG: "__int64",
                T.ULONGLONG: "unsigned __int64", T.WCHAR: "wchar_t", T.BOOL: "bool",
                T.FLOAT: "float", T.DOUBLE: "double", T.LONGDOUBLE: "long double",
                T.VOID: "void"}

    def shape(cursor_type) -> dict | None:
        layers = []
        current = cursor_type.get_canonical()
        for _ in range(32):
            cv = set()
            if current.is_const_qualified():
                cv.add("const")
            if current.is_volatile_qualified():
                cv.add("volatile")
            if current.kind in (T.POINTER, T.LVALUEREFERENCE):
                layers.append(("*" if current.kind == T.POINTER else "&", cv))
                current = current.get_pointee().get_canonical()
                continue
            if current.kind in (T.CONSTANTARRAY, T.INCOMPLETEARRAY):
                count = current.element_count if current.kind == T.CONSTANTARRAY else ""
                layers.append((f"[{count}]", cv))
                current = current.element_type.get_canonical()
                continue
            break
        cv = set()
        if current.is_const_qualified():
            cv.add("const")
        if current.is_volatile_qualified():
            cv.add("volatile")
        if current.kind in builtins:
            base, enum = builtins[current.kind], False
        elif current.kind in (T.RECORD, T.ENUM):
            declaration = current.get_declaration()
            base = text.qualified(declaration) or declaration.spelling
            enum = current.kind == T.ENUM
            if not base:
                return None
        else:
            return None
        ordered = list(reversed(layers))
        # Array qualifiers are the element's: move them to the base.
        return {"base": base, "kind": kind_of(base, enum),
                "cv": [sorted(cv)] + [sorted(q) for _t, q in ordered],
                "ind": [t for t, _q in ordered]}

    def coarse(cursor_type) -> str:
        s = shape(cursor_type)
        if s is None:
            return "other"
        if s["ind"]:
            return "pointer"
        return {"bool": "int", "enum": "int"}.get(s["kind"], s["kind"])

    decls: dict = {}
    overrides: dict = {}

    def place(cursor):
        rel = cursor.location.file and text.relative(cursor.location.file.name)
        if rel is None:
            return None
        _file, offset = locate(cursor.location)
        return rel, offset

    def add(cursor, row):
        where = place(cursor)
        if where is None:
            return
        rel, offset = where
        row.update(file=rel, offset=offset,
                   line=bl.line_column(text.text_of(rel), offset)[0],
                   usr=cursor.get_usr(), definition=cursor.is_definition())
        decls.setdefault(f"{rel}:{offset}", row)

    def record_function(cursor):
        name = text.qualified(cursor)
        virtual = cursor.kind == K.CXX_METHOD and cursor.is_virtual_method()
        if virtual:
            bases = overridden(cursor)
            if bases:
                overrides.setdefault(cursor.get_usr(), sorted(set(bases)))
        if name is None or f"F:{name}" not in names:
            return
        params = list(cursor.get_arguments())
        row = {"kind": "function", "name": name, "virtual": virtual,
               "params": [shape(p.type) for p in params],
               "coarse": [coarse(p.type) for p in params],
               "param_spans": [text.type_range(p, p.location if p.spelling else p.extent.end)
                               for p in params]}
        if cursor.kind not in (K.CONSTRUCTOR, K.DESTRUCTOR):
            row["return"] = shape(cursor.result_type)
            row["return_span"] = text.type_range(cursor, cursor.location)
        add(cursor, row)

    def record_variable(cursor, function):
        parent = cursor.semantic_parent
        if cursor.kind == K.FIELD_DECL or (cursor.kind == K.VAR_DECL and parent is not None
                                            and parent.kind in record_kinds):
            owner = text.qualified(parent) if parent is not None else None
            if owner is None or f"C:{owner}" not in names:
                return
            row = {"kind": "member", "name": owner, "member": cursor.spelling}
        elif cursor.kind == K.VAR_DECL and parent is not None and \
                parent.kind in (K.TRANSLATION_UNIT, K.NAMESPACE):
            name = text.qualified(cursor)
            if name is None:
                return
            row = {"kind": "global", "name": name}
        elif cursor.kind == K.VAR_DECL and function is not None:
            if f"L:{function}" not in names:
                return
            row = {"kind": "local", "name": function, "member": cursor.spelling}
        else:
            return
        row["type"] = shape(cursor.type)
        row["type_span"] = text.type_range(cursor, cursor.location)
        if row["type"] is not None:
            add(cursor, row)

    limit = sys.getrecursionlimit()
    sys.setrecursionlimit(max(limit, 20000))

    def visit(cursor, function, in_template):
        kind = cursor.kind
        if kind in template_kinds:
            in_template = True
        if not in_template and kind in function_kinds:
            owner = cursor.semantic_parent
            if owner is not None and owner.kind in template_kinds:
                in_template = True
        if in_template:
            return
        if kind in function_kinds:
            record_function(cursor)
            if cursor.is_definition():
                function = text.qualified(cursor)
        elif kind in (K.VAR_DECL, K.FIELD_DECL):
            record_variable(cursor, function)
        if kind in (K.TEMPLATE_REF, K.TYPE_REF, K.CALL_EXPR):
            return
        for child in cursor.get_children():
            visit(child, function, in_template)

    try:
        for top in unit.cursor.get_children():
            if top.location.file is None or text.relative(top.location.file.name) is None:
                continue
            visit(top, None, False)
    finally:
        sys.setrecursionlimit(limit)
    return {"errors": len(errors), "first_errors": errors[:5],
            "decls": sorted(decls.values(), key=lambda d: (d["file"], d["offset"])),
            "overrides": overrides}


# --------------------------------------------------------------------------
# Findings

def load(root: Path, images=None) -> tuple[list, dict]:
    decls: dict = {}
    overrides: dict = defaultdict(set)
    for image, unit, data in bl.cached_units(root, CACHE, images):
        for row in data.get("decls", []):
            key = (row["file"], row["offset"])
            decls.setdefault(key, dict(row, units=set()))["units"].add((image, unit))
        for usr, bases in data.get("overrides", {}).items():
            overrides[usr].update(bases)
    return sorted(decls.values(), key=lambda d: (d["file"], d["offset"])), overrides


def _coarse_native(shape) -> str:
    if shape is None:
        return "other"
    if shape["ind"]:
        return "pointer"
    return {"bool": "int", "enum": "int"}.get(shape["kind"], shape["kind"])


def _fold(name: str) -> str:
    from homm3.analysis.dc_statics import data_key
    return data_key(name)


def _lookup(table: dict, name: str, aliases: dict | None = None):
    if name in table:
        return table[name]
    if aliases and aliases.get(name) in table:
        return table[aliases[name]]
    folded = [v for k, v in table.items() if _fold(k) == _fold(name)]
    return folded[0] if len(folded) == 1 else None


def findings(decls: list, index: dict, root: Path, only: str | None = None) -> list[dict]:
    member_aliases = _member_aliases(root)
    data_aliases = _data_aliases(root)
    out = []
    for decl in decls:
        images = {image for image, _unit in decl["units"]}
        sources = set()
        if "game" in images:
            sources |= {"dreamcast-cv", "dreamcast-name", "hd"}
        if images - {"game"}:
            sources.add("loki")
        if only:
            sources &= {"dreamcast": {"dreamcast-cv", "dreamcast-name"},
                        "loki": {"loki"}, "hd": {"hd"}}[only]
        positions = []                                # (position, native, ours, span, signature)
        if decl["kind"] == "function":
            sigs = [s for s in index["functions"].get(decl["name"], [])
                    if s["source"] in sources and not s.get("variadic")
                    and len(s["params"]) == len(decl["params"])]
            # An overload or a changed signature is another function.
            sigs = [s for s in sigs if all(
                a == b or "other" in (a, b) for a, b in
                zip([_coarse_native(p) for p in s["params"]], decl["coarse"]))]
            if not sigs:
                continue
            for i, ours in enumerate(decl["params"]):
                natives = {json.dumps(s["params"][i], sort_keys=True) for s in sigs}
                if len(natives) == 1 and ours is not None:
                    native = json.loads(natives.pop())
                    if native is not None:
                        positions.append((i, native, ours, decl["param_spans"][i], True))
            if decl.get("return") is not None:
                natives = {json.dumps(s["return"], sort_keys=True) for s in sigs
                           if s["source"] not in ("loki", "hd")}
                if len(natives) == 1:
                    native = json.loads(natives.pop())
                    if native is not None:
                        positions.append(("return", native, decl["return"],
                                          decl.get("return_span"), True))
        else:
            if "game" not in images or only in ("loki", "hd"):
                continue
            if decl["kind"] == "member":
                owner = decl["name"]
                table = index["members"].get(owner, {})
                native = _lookup(table, decl["member"], member_aliases.get(owner))
            elif decl["kind"] == "global":
                native = _lookup(index["globals"], decl["name"], data_aliases)
            else:
                native = _lookup(index["locals"].get(decl["name"], {}), decl["member"])
            if native is None:
                continue
            positions.append(("type", native, decl["type"], decl.get("type_span"), False))
        for position, native, ours, span, signature in positions:
            for kind, detail in differences(native, ours, signature=signature):
                out.append({"kind": kind, "detail": detail, "decl": decl,
                            "position": position, "native": native, "ours": ours,
                            "span": span, "signature": signature})
    return out


def describe(finding: dict) -> str:
    decl = finding["decl"]
    where = finding["position"]
    what = ("return" if where == "return" else "type" if where == "type"
            else f"parameter {where + 1}")
    subject = decl["name"] + (f"::{decl['member']}" if decl.get("member") else "")
    written = finding["span"][3] if finding["span"] else "?"
    return (f"{decl['file']}:{decl['line']}: {finding['kind']}: {decl['kind']} {subject} "
            f"{what} `{written.strip()}`: native {render(finding['native'], False)} "
            f"({finding['detail']})")


def edits_for(finding: dict, decls: list, overrides: dict) -> list:
    """(file, start, end, old, new) for one fixable finding, across the
    declaration's redeclarations and its virtual relatives."""
    decl = finding["decl"]
    usrs = {decl["usr"]}
    if decl.get("virtual"):
        changed = True
        while changed:
            changed = False
            for usr, bases in overrides.items():
                if usr in usrs and not set(bases) <= usrs:
                    usrs |= set(bases)
                    changed = True
                if set(bases) & usrs and usr not in usrs:
                    usrs.add(usr)
                    changed = True
    out = []
    for other in decls:
        if other["usr"] != decl["usr"] and other["usr"] not in usrs:
            continue
        if other["kind"] != decl["kind"]:
            continue
        position = finding["position"]
        if position == "return":
            span, ours = other.get("return_span"), other.get("return")
        elif position == "type":
            span, ours = other.get("type_span"), other.get("type")
        else:
            spans = other.get("param_spans", [])
            span = spans[position] if position < len(spans) else None
            ours = other["params"][position] if position < len(other["params"]) else None
        if span is None or ours is None:
            out.append((other["file"], other["offset"], None, None, None))
            continue
        path, start, end, text = span
        out.append((path, start, end, text,
                    rewrite(text, ours, finding["native"], finding["signature"])))
    return sorted(set(out), key=lambda e: (e[0], e[1]))


def summary(rows: list) -> str:
    counts = Counter((f["kind"], f["decl"]["kind"]) for f in rows)
    lines = ["native types: findings per kind and declaration kind"]
    for kind in KINDS:
        per = {d: counts[(kind, d)] for d in ("function", "member", "global", "local")}
        total = sum(per.values())
        if total:
            lines.append(f"  {kind:<12} {total:>5}  " +
                         ", ".join(f"{d} {n}" for d, n in per.items() if n))
    return "\n".join(lines)


def main(argv=None) -> int:
    from homm3.core import common
    ap = argparse.ArgumentParser(prog="homm3 native-types",
                                 description=__doc__.split("\n\n")[0])
    ap.add_argument("--fix", action="store_true",
                    help="retype integer/float/const findings with plain spellings")
    ap.add_argument("--width", action="store_true",
                    help="with --fix: also integer retypes that change the storage size "
                         "(a member's offsets, a parameter's conversions)")
    ap.add_argument("--images", type=lambda s: s.split(","), default=None)
    ap.add_argument("--kind", choices=KINDS, action="append")
    ap.add_argument("--decl", choices=("function", "member", "global", "local"),
                    action="append", help="only these declaration kinds")
    ap.add_argument("--name", action="append", default=[],
                    help="only this qualified function, class, global or procedure")
    ap.add_argument("--file", action="append", default=[],
                    help="only declarations in this repository file")
    ap.add_argument("--native", choices=("dreamcast", "loki", "hd"),
                    help="compare against this native source alone")
    ap.add_argument("--summary", action="store_true", help="counts only")
    ap.add_argument("--jobs", type=int, default=8)
    ap.add_argument("--no-extract", action="store_true", help="report the cache as it is")
    ap.add_argument("--image-run", metavar="IMAGE", help=argparse.SUPPRESS)
    ap.add_argument("units", nargs="*", help="only these units (stems)")
    args = ap.parse_args(argv)
    root = Path(common.HOMM3_DIR)
    if args.image_run:
        return bl.image_run(root, args.image_run, args.jobs, args.units, TOOL)
    if not args.no_extract:
        bl.extract(root, args.jobs, args.images, args.units, TOOL)
    index = native_index(root)
    decls, overrides = load(root, args.images)
    rows = findings(decls, index, root, args.native)
    if args.kind:
        rows = [f for f in rows if f["kind"] in args.kind]
    if args.decl:
        rows = [f for f in rows if f["decl"]["kind"] in args.decl]
    if args.name:
        rows = [f for f in rows if f["decl"]["name"] in args.name]
    if args.file:
        rows = [f for f in rows if f["decl"]["file"] in args.file]
    if args.fix:
        edits = []
        for finding in rows:
            if finding["kind"] == "integer" and not args.width and \
                    not same_width(finding["native"], finding["ours"]):
                continue
            if finding["kind"] == "const" and not finding["signature"] and \
                    finding["detail"].startswith(f"layer {len(finding['native']['ind'])}:"):
                # The object's own const: adding one needs its initializer,
                # removing one changes a namespace-scope object's linkage.
                continue
            if finding["kind"] in FIXABLE:
                edits += edits_for(finding, decls, overrides)
        # One rewrite per span: several findings may touch the same text.
        merged = {}
        for edit in edits:
            merged.setdefault((edit[0], edit[1]), edit)
        applied, problems = bl.apply_edits(root, list(merged.values()))
        for problem in problems:
            print(f"[native-types] {problem}", file=sys.stderr)
        print(f"[native-types] retyped {applied} declaration spelling(s)")
        return 0
    if not args.summary:
        for finding in rows:
            print(describe(finding))
    print(summary(rows))
    return 1 if rows else 0


if __name__ == "__main__":
    sys.exit(main())

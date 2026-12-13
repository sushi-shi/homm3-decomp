"""homm3 enum-literals - enumerators where Dreamcast types a position as an enum.

A bare integer is an enumerator in hiding when the original source typed its
position as an enum. Dreamcast `H3.EXE`'s CodeView says where: the parameter
and return types of every procedure and of every method a class declares
(inline ones included), the types of class data members, globals, and the
parameters and locals of each procedure. Its enum records (type stream and
S_CONSTANT) give the enumerators' original names.

libclang reads every unit of the three images (cached under
build/enum-literals/<image>/, keyed like bool-literals) and finds integer
literals in these positions:

  arg      argument N of a call or construction of a function whose native
           parameter N is enum E
  default  the default argument of such a parameter
  store    assigned (`=`, `|=`, `&=`, `^=`) to, or initializing, a member,
           global, local or parameter natively typed E; a constructor's member
           initializer; a struct field's element of a brace initializer
  cmp      compared (`==`, `!=`) with one
  limit    ordered (`<`, `>=` ...) against one; `0` and `-1` there are sign
           tests, not sites
  mask     `x & VALUE` / `x | VALUE` with one, for a flag enum only (`& 7`
           on another enum is bit packing, not a site)
  return   returned from a function natively returning E
  case     a `case` label of a switch over an expression natively typed E

Not sites: a literal written in a macro's argument or body, anything in a
template, a position whose native type is not an enum (even where our own
declaration is one: native evidence only), and subscripts: Dreamcast's
LF_ARRAY records index every array by `short`, so no table is natively
indexed by an enum.

Our functions, members and variables meet the native ones by qualified name
(functions also by arity and parameter categories; members by name, else by
name modulo m_/s_/g_ and Hungarian prefixes, case and underscores, when that
is unique in the class; locals by the same rule within the procedure).

Each site's value is looked up in **our** enum for E: the tree's enum of the
same qualified name, else the one (in the same class, for a nested native
enum) that spells the most of E's native enumerator names. Complete moved
some values (window widget IDs): our declaration decides the value, the
native record only identifies the enum. Among equal-valued enumerators the
one native E also spells with that value wins, else the only one.

  fix        one enumerator has the value (or, for a flag enum, an exact OR of
             disjoint single-bit enumerators), it is visible in every unit
             that compiles the site, and the position accepts it (an `int`,
             or our own declaration of that same enum)
  no-value   no enumerator of our enum has the value
  no-enum    the tree declares no enum for E
  hidden     the enum is not visible in some unit that compiles the site
  conflict   our position is typed as another C++ enum, or an OR would reach
             an enum-typed position
  ambiguous  several enumerators have the value and native names none of them
             (a count-named alias such as `kNumSiegeWeaponTypes` yields to the
             other name, except as a bound)
  count      the only enumerator with the value is a count (`kNumArtifacts`)
             and the position is not a bound
  loop       a `for` statement's start, or the start value of a local counter
             stepped by `++`, `+= n` or `x = x + n`: an iteration start, left
             to review
  zero       `x = E(0)`, an explicit cast of zero stored: a reset to no
             particular member though the first enumerator was there, left to
             review

`--fix` writes the enumerator, qualified as its scope requires at the site
(`widget::BITMAP_BORDER` outside widget and its derived classes), and
replaces a cast to that enum together with its literal. It never touches a
literal that is not a `fix` row.

`declare` rows list our declarations of natively enum-typed parameters,
returns, members and globals that are another integer type here; with
`--fix --kind declare` the parameters and returns whose Dreamcast decorated
name agrees (`W4E@@`) are retyped. A retype changes the mangled name: build
every includer and refresh targets with `homm3 delink --unit`.

  homm3 enum-literals [--images KEYS] [--enum E ...] [--exclude-enum E ...]
                      [--kind K] [--status S] [--summary] [UNIT...]
  homm3 enum-literals --fix [...]
See docs/cleanup/enum-literals.md.
"""
from __future__ import annotations

import argparse
from collections import Counter, defaultdict
import hashlib
import json
from pathlib import Path
import re
import sys

from homm3.cleanliness import bool_literals as bl

VERSION = 7
CACHE = "build/enum-literals"
DREAMCAST = bl.DREAMCAST
IMAGES = bl.IMAGES

_HUNGARIAN = re.compile(r"^(?:b|by|c|ch|dw|e|f|i|l|n|p|s|sz|u|ul|us|w|a|pp)(?=[A-Z])")


# --------------------------------------------------------------------------
# Pure helpers (unit-tested)

def literal_value(text: str) -> int | None:
    """The value of a C integer literal token (`0x800`, `10L`, `017`)."""
    body = text.rstrip("uUlL")
    if body.startswith(("0x", "0X")):
        return int(body, 16) if re.fullmatch(r"0[xX][0-9A-Fa-f]+", body) else None
    if re.fullmatch(r"0[0-7]*", body):
        return int(body, 8) if len(body) > 1 else 0
    return int(body) if re.fullmatch(r"[1-9][0-9]*", body) else None


def normal_name(name: str) -> str:
    """A member or variable name modulo the project's m_/s_/g_ scope prefixes,
    a Hungarian type prefix, case and underscores."""
    text = re.sub(r"^(?:_m_|m_|s_|g_|_)", "", name)
    text = _HUNGARIAN.sub("", text)
    return text.replace("_", "").lower()


def lookup_name(table: dict, name: str):
    """table[name], else the one entry whose normal_name equals name's."""
    if name in table:
        return table[name]
    wanted = normal_name(name)
    hits = [key for key in table if normal_name(key) == wanted]
    return table[hits[0]] if len(hits) == 1 else None


def is_flag_enum(members) -> bool:
    """Most nonzero values are single bits (and there are at least three)."""
    values = {v for _n, v in members if v > 0}
    bits = [v for v in values if v & (v - 1) == 0]
    return len(bits) >= 3 and len(bits) * 3 >= len(values) * 2


def decompose(value: int, members) -> list[str] | None:
    """Names of disjoint single-bit enumerators whose OR is exactly value
    (highest bit first), or None."""
    if value <= 0:
        return None
    by_bit = {}
    for name, v in members:
        if v > 0 and v & (v - 1) == 0:
            by_bit.setdefault(v, name)
    out, rest = [], value
    for bit in sorted(by_bit, reverse=True):
        if rest & bit:
            out.append(by_bit[bit])
            rest &= ~bit
    return out if rest == 0 and len(out) > 1 else None


_COUNT = re.compile(r"^(?:k?Num|NUM_|MAX_|kMax|const_num)|(?:_COUNT|Count|_NUM|_MAX)$")


def is_count(name: str) -> bool:
    """An enumerator named as a count or bound (`kNumArtifacts`, `TILE_DIR_COUNT`)."""
    return bool(_COUNT.search(name))


def choose(value: int, members, native_members, bound=False) -> tuple[str, list[str]]:
    """(status, names) for value in our enum members [(name, value)]:
    ('fix', [name]) / ('ambiguous', names) / ('no-value', []) / ('count', [name]).
    Among equal values the one the native enum spells with that value wins,
    else the only one that is not a count; a count names a value only as a
    bound (an ordered comparison)."""
    names = [n for n, v in members if v == value]
    if len(names) > 1:
        native = [n for n in names if native_members.get(n) == value]
        plain = [n for n in names if not is_count(n)]
        if len(native) == 1:
            names = native
        elif len(plain) == 1 and not bound:
            names = plain
        elif bound and len(names) - len(plain) == 1:
            names = [n for n in names if is_count(n)]
        else:
            return "ambiguous", names
    if not names:
        return "no-value", []
    if is_count(names[0]) and not bound:
        return "count", names
    return "fix", names


_ID_NAME = re.compile(r"^(?:[a-z]{0,2})?(?:id|ID|Id)$|[a-z](?:ID|Id)$")
#: Calls whose first argument is a widget id even where Dreamcast keeps no
#: parameter name (methods declared but not emitted).
WIDGET_CALL = re.compile(r"^(?:Show|Hide|Get|Draw|Enable|Disable|Find|Set|Update|Select|"
                         r"Remove|Delete|Refresh)\w*Widget\w*$|^GetWidget$")
#: The message field that carries a clicked widget's id (Dreamcast `codeY`).
ID_FIELD = ["field", "message", "codeY"]


#: An id parameter that bounds a range (`DrawWindow(update, iLowID, iHighID)`).
_BOUND = re.compile(r"(?i)low|high|first|last|min|max|start|end|begin")
#: An enumerator that names a range end.
_END_NAME = re.compile(r"FIRST|LAST|BEGIN|END|MIN|MAX")


def is_id_name(name: str) -> bool:
    """A Dreamcast parameter name for a widget id: `id`, `iID`, `widgetID`."""
    return bool(_ID_NAME.search(name))


def spelling(name: str, scope: str, context: list[str]) -> str:
    """The enumerator as written at a site whose enclosing classes, their
    bases and enclosing namespaces are `context`: bare inside its scope."""
    if not scope or scope in context:
        return name
    return f"{scope}::{name}"


# --------------------------------------------------------------------------
# Native index (Dreamcast CodeView)

def _native_build() -> dict:
    from homm3.core import inputs
    from homm3.core.nb11_types import Types
    symbols = inputs.dreamcast_symbols()
    types = Types.from_symbols(symbols)

    def strip(index):
        item = types.get(index)
        while item["kind"] == "modifier":
            index = item["target"]
            item = types.get(index)
        return item

    def describe(index) -> list:
        """[category, enum name or None]; arrays describe their element."""
        if not index:
            return ["void", None]
        item = strip(index)
        kind = item["kind"]
        if kind == "enum":
            return ["integer", item["name"]]
        if kind == "primitive":
            name = item["name"]
            if name == "void":
                return ["void", None]
            if name in ("float", "double", "long double"):
                return ["float", None]
            return ["integer", None]
        if kind == "pointer":
            return ["pointer", None]
        if kind == "array":
            element = describe(item["target"])
            return ["array", element[1]]
        if kind in ("class", "struct", "union"):
            return ["record", None]
        return ["other", None]

    def stored(index) -> str | None:
        """The enum a variable or member of this type holds: `E`, `E[]` for
        an array of E (only an element access is E-typed), else None."""
        kind, enum = describe(index)
        return f"{enum}[]" if enum and kind == "array" else enum

    def signature(index) -> dict | None:
        item = types.get(index)
        if item["kind"] != "function":
            return None
        arguments = types.get(item["arguments"]).get("types", [])
        variadic = 0 in arguments
        params = [describe(t) for t in arguments if t]
        return {"params": params, "return": describe(item["returns"]),
                "variadic": variadic}

    enums: dict = {}
    for index in symbols.type_records:
        item = types.get(index)
        if item["kind"] != "enum" or item["forward"]:
            continue
        members = [[f["name"], f["value"]] for f in types.fields(item["fields"])
                   if f["kind"] == "enumerator"]
        if len(members) > len(enums.get(item["name"], [])):
            enums[item["name"]] = members
    functions: dict = defaultdict(list)
    members: dict = defaultdict(dict)

    def add_function(name, sig):
        if sig and "<" not in name and sig not in functions[name]:
            functions[name].append(sig)

    for index in symbols.type_records:
        item = types.get(index)
        if item["kind"] not in ("class", "struct", "union") or item["forward"]:
            continue
        owner = item.get("name", "")
        if not owner or "<" in owner or owner.startswith("cv_type_"):
            continue
        for field in types.fields(item["fields"]):
            if field["kind"] in ("member", "static_member"):
                members[owner].setdefault(field["name"], stored(field["type"]))
            elif field["kind"] == "method":
                add_function(f"{owner}::{field['name']}", signature(field["type"]))
    variables: dict = defaultdict(list)
    ids: dict = defaultdict(list)
    for procedure in symbols.procedures.values():
        sig = signature(procedure.type_index)
        add_function(procedure.name, sig)
        params = [v.name for v in procedure.variables
                  if v.kind == "param" and v.name not in ("this", "__$ReturnUdt")]
        if sig and len(params) == len(sig["params"]) and "<" not in procedure.name:
            positions = [i for i, name in enumerate(params) if is_id_name(name)]
            entry = {"arity": len(params), "positions": positions,
                     "bounds": [i for i in positions if _BOUND.search(params[i])],
                     "params": [p[0] for p in sig["params"]]}
            if positions and entry not in ids[procedure.name]:
                ids[procedure.name].append(entry)
        named = {}
        for variable in procedure.variables:
            if variable.name in ("this", "__$ReturnUdt"):
                continue
            named.setdefault(variable.name, stored(variable.type_index))
        for row in symbols.module_info.get(procedure.module, []):
            if row.get("kind") == "static" and row.get("procedure") == procedure.record_offset:
                named.setdefault(row["name"], stored(row["type_index"]))
        if any(named.values()) and sig:
            entry = {"arity": len(sig["params"]), "vars": named}
            if entry not in variables[procedure.name]:
                variables[procedure.name].append(entry)
    globals_: dict = {}
    for rows in symbols.module_info.values():
        for row in rows:
            if row.get("kind") in ("global", "static") and row.get("procedure") is None:
                enum = stored(row["type_index"])
                if enum:
                    globals_.setdefault(row["name"], enum)
    return {"enums": enums,
            "functions": {k: v for k, v in functions.items()
                          if any(p[1] for s in v for p in s["params"]) or
                          any(s["return"][1] for s in v)},
            "members": {k: v for k, v in members.items() if any(v.values())},
            "variables": dict(variables), "globals": globals_, "ids": dict(ids)}


def native_index(root: Path) -> dict:
    """The native enum facts (cached in build/enum-literals/natives.json)."""
    dreamcast = root / DREAMCAST
    stamp = [VERSION, str(dreamcast), dreamcast.stat().st_size if dreamcast.is_file() else None,
             int(dreamcast.stat().st_mtime) if dreamcast.is_file() else None]
    cache = root / CACHE / "natives.json"
    if cache.is_file():
        data = json.loads(cache.read_text(encoding="utf-8"))
        if data.get("stamp") == stamp:
            return data["index"]
    index = _native_build()
    cache.parent.mkdir(parents=True, exist_ok=True)
    cache.write_text(json.dumps({"stamp": stamp, "index": index}), encoding="utf-8")
    return index


def native_names(root: Path) -> frozenset:
    """The scan's filter: F:function, C:class, G:global, L:procedure."""
    index = native_index(root)
    return frozenset([f"F:{n}" for n in index["functions"]] +
                     [f"C:{n}" for n in index["members"]] +
                     [f"G:{n}" for n in index["globals"]] +
                     [f"L:{n}" for n in index["variables"]] +
                     [f"I:{n}" for n in index.get("ids", {})])


TOOL = bl.Tool("enum-literals", "homm3.cleanliness.enum_literals", CACHE, VERSION,
               native_names)


def _compatible(native: list, ours: list) -> bool:
    if len(native) != len(ours):
        return False
    for (category, _enum), mine in zip(native, ours):
        theirs = "pointer" if category == "array" else category
        if theirs != mine and not (theirs == "integer" and mine == "integer"):
            return False
    return True


def _held(enum: str | None, element: bool) -> str | None:
    """A stored native type seen through our access: an array's element is
    its enum only through a subscript, a scalar's only without one."""
    if not enum:
        return None
    if enum.endswith("[]"):
        return enum[:-2] if element else None
    return None if element else enum


def native_enum(index: dict, target: list) -> str | None:
    """The native enum typing a site's target, or None (no evidence or the
    candidates disagree). A field, global or local target ending in "[]" is
    an element of that array."""
    kind = target[0]
    element = target[-1] == "[]"
    if kind in ("param", "return"):
        name, arity, categories = target[1], target[2], target[3]
        sigs = [s for s in index["functions"].get(name, [])
                if _compatible(s["params"], categories)
                or (s["variadic"] and len(s["params"]) <= arity)]
        if kind == "param":
            position = target[4]
            found = {s["params"][position][1] for s in sigs if position < len(s["params"])}
        else:
            found = {s["return"][1] for s in sigs}
        return found.pop() if len(found) == 1 else None
    if kind == "field":
        table = index["members"].get(target[1])
        return _held(lookup_name(table, target[2]), element) if table else None
    if kind == "global":
        return _held(index["globals"].get(target[1]), element)
    if kind == "local":
        name, arity, _categories, variable = target[1], target[2], target[3], target[4]
        found = {_held(lookup_name(entry["vars"], variable), element)
                 for entry in index["variables"].get(name, []) if entry["arity"] == arity}
        return found.pop() if len(found) == 1 else None
    return None


# --------------------------------------------------------------------------
# libclang scan

def scan_unit(ci, source: Path, arguments, root: Path, names: frozenset, skip=()) -> dict:
    """Our enums, the literal sites whose position may be natively enum-typed,
    and our declarations of the natively enum-typed names, for one unit."""
    text = bl.UnitText(ci, root, skip)
    K = ci.CursorKind
    T = ci.TypeKind
    locate = text.locate
    from homm3.core.clang import parse_source
    unit = parse_source(ci.Index.create(), source, list(arguments))
    errors = [str(d) for d in unit.diagnostics if d.severity >= ci.Diagnostic.Error]
    function_kinds = {K.FUNCTION_DECL, K.CXX_METHOD, K.CONSTRUCTOR, K.DESTRUCTOR,
                      K.CONVERSION_FUNCTION}
    template_kinds = {K.FUNCTION_TEMPLATE, K.CLASS_TEMPLATE,
                      K.CLASS_TEMPLATE_PARTIAL_SPECIALIZATION}
    record_kinds = {K.CLASS_DECL, K.STRUCT_DECL, K.UNION_DECL}
    integers = {T.CHAR_U, T.UCHAR, T.USHORT, T.UINT, T.ULONG, T.ULONGLONG, T.CHAR_S,
                T.SCHAR, T.WCHAR, T.SHORT, T.INT, T.LONG, T.LONGLONG, T.ENUM, T.BOOL}
    pointers = {T.POINTER, T.LVALUEREFERENCE, T.RVALUEREFERENCE, T.MEMBERPOINTER,
                T.CONSTANTARRAY, T.INCOMPLETEARRAY}
    casts = {K.CSTYLE_CAST_EXPR, K.CXX_STATIC_CAST_EXPR, K.CXX_FUNCTIONAL_CAST_EXPR}

    def category(cursor_type) -> str:
        canonical = cursor_type.get_canonical()
        if canonical.kind in integers:
            return "integer"
        if canonical.kind in pointers:
            return "pointer"
        if canonical.kind in (T.FLOAT, T.DOUBLE, T.LONGDOUBLE):
            return "float"
        if canonical.kind == T.VOID:
            return "void"
        return "record"

    enums: dict = {}

    def enum_key(declaration) -> str | None:
        definition = declaration.get_definition() or declaration
        path, offset = locate(definition.location)
        rel = path and text.relative(path)
        if rel is None:
            return None
        key = f"{rel}:{offset}"
        if key not in enums:
            parent = definition.semantic_parent
            scope = text.qualified(parent) if parent is not None and \
                parent.kind in text.scopes else ""
            name = definition.spelling if not definition.is_anonymous() else ""
            enums[key] = {
                "key": key, "file": rel,
                "line": bl.line_column(text.text_of(rel), offset)[0],
                "name": f"{scope}::{name}" if scope and name else name,
                "scope": scope or "",
                "members": [[c.spelling, c.enum_value] for c in definition.get_children()
                            if c.kind == K.ENUM_CONSTANT_DECL]}
        return key

    def ours(cursor_type) -> dict:
        canonical = cursor_type.get_canonical()
        if canonical.kind == T.ENUM:
            return {"kind": "enum", "enum": enum_key(canonical.get_declaration())}
        return {"kind": category(cursor_type), "enum": None}

    def function_key(function) -> list | None:
        name = text.qualified(function)
        if name is None or "operator" in function.spelling:
            return None
        params = [category(p.type) for p in function.get_arguments()]
        return [name, len(params), params]

    contexts: dict = {}

    def context_of(function) -> list:
        """Enclosing classes and namespaces of a function, and the classes'
        bases, transitively (where an unqualified enumerator resolves)."""
        usr = function.get_usr()
        if usr in contexts:
            return contexts[usr]
        out, seen = [], set()

        def bases(record):
            definition = record.get_definition()
            if definition is None:
                return
            for child in definition.get_children():
                if child.kind == K.CXX_BASE_SPECIFIER:
                    base = child.type.get_canonical().get_declaration()
                    name = text.qualified(base) if base is not None else None
                    if name and name not in seen:
                        seen.add(name)
                        out.append(name)
                        bases(base)

        parent = function.semantic_parent
        while parent is not None and parent.kind != K.TRANSLATION_UNIT:
            name = text.qualified(parent)
            if name and name not in seen:
                seen.add(name)
                out.append(name)
            if parent.kind in record_kinds:
                bases(parent)
            parent = parent.semantic_parent
        contexts[usr] = out
        return out

    def peel(expr):
        while expr is not None and expr.kind in (K.UNEXPOSED_EXPR, K.PAREN_EXPR):
            children = list(expr.get_children())
            if len(children) != 1:
                break
            expr = children[0]
        return expr

    def target_of(expr) -> tuple[list | None, dict | None]:
        """(target, our type) of the declaration an operand names."""
        expr = peel(expr)
        while expr is not None and expr.kind in casts:
            children = [c for c in expr.get_children() if c.kind != K.TYPE_REF]
            expr = peel(children[-1]) if children else None
        if expr is None:
            return None, None
        if expr.kind == K.ARRAY_SUBSCRIPT_EXPR:
            children = list(expr.get_children())
            target, _ = target_of(children[0]) if children else (None, None)
            if target and target[0] in ("field", "global", "local") and target[-1] != "[]":
                target = target + ["[]"]              # an element of that array
            return target, ours(expr.type)
        if expr.kind in (K.DECL_REF_EXPR, K.MEMBER_REF_EXPR):
            ref = expr.referenced
            return (declaration_target(ref) if ref is not None else None), ours(expr.type)
        if expr.kind == K.CALL_EXPR:
            ref = expr.referenced
            if ref is not None and ref.kind in function_kinds:
                key = function_key(ref)
                return (["return", *key] if key else None), ours(expr.type)
        return None, None

    def declaration_target(ref) -> list | None:
        parent = ref.semantic_parent
        if ref.kind == K.FIELD_DECL or (ref.kind == K.VAR_DECL and parent is not None
                                         and parent.kind in record_kinds):
            owner = text.qualified(parent)
            return ["field", owner, ref.spelling] if owner else None
        if ref.kind == K.VAR_DECL and parent is not None and \
                parent.kind in (K.TRANSLATION_UNIT, K.NAMESPACE):
            name = text.qualified(ref)
            return ["global", name] if name else None
        if ref.kind == K.VAR_DECL and parent is not None and parent.kind in function_kinds:
            key = function_key(parent)
            return ["local", *key, ref.spelling] if key else None
        if ref.kind == K.PARM_DECL and parent is not None and parent.kind in function_kinds:
            key = function_key(parent)
            arguments = list(parent.get_arguments())
            position = next((i for i, p in enumerate(arguments)
                             if p.spelling and p.spelling == ref.spelling), None)
            return ["param", *key, position] if key and position is not None else None
        if ref.kind in function_kinds:
            key = function_key(ref)
            return ["return", *key] if key else None
        return None

    def wanted(target) -> bool:
        if not target:
            return False
        kind = target[0]
        if kind == "param":
            return f"F:{target[1]}" in names or f"I:{target[1]}" in names or \
                bool(WIDGET_CALL.match(target[1].rsplit("::", 1)[-1]))
        if kind == "return":
            return f"F:{target[1]}" in names
        if target == ID_FIELD:
            return True
        if kind == "field":
            return f"C:{target[1]}" in names
        if kind == "global":
            return f"G:{target[1]}" in names
        if kind == "local":
            return f"L:{target[1]}" in names
        return False

    def literal(expr):
        """(literal token offset, token, value, start, end, cast enum key) of an
        integer literal operand, possibly negated, parenthesized or cast."""
        node = peel(expr)
        cast_key, outer = None, None
        while node is not None and node.kind in casts:
            if outer is None:
                outer = node
                canonical = node.type.get_canonical()
                if canonical.kind == T.ENUM:
                    cast_key = enum_key(canonical.get_declaration())
            children = [c for c in node.get_children() if c.kind != K.TYPE_REF]
            node = peel(children[-1]) if len(children) == 1 else None
        negative = None
        if node is not None and node.kind == K.UNARY_OPERATOR:
            tokens = list(node.get_tokens())
            children = list(node.get_children())
            if tokens and tokens[0].spelling == "-" and len(children) == 1:
                negative = node
                node = peel(children[0])
        if node is None or node.kind != K.INTEGER_LITERAL:
            return None
        path, offset = locate(node.location)
        rel = path and text.relative(path)
        if rel is None:
            return None
        where = node.location
        if where.file is None or where.file.name != path or where.offset != offset:
            return None                               # a macro's argument or body
        data = text.text_of(rel)
        token = bl.token_at(data, offset)
        value = literal_value(token)
        if value is None:
            return None
        if negative is not None:
            value = -value
        first = outer if cast_key else (negative or node)
        first_path, start = locate(first.extent.start)
        if first_path != path:
            return None
        end = offset + len(token)
        if cast_key:
            last_path, end = locate(outer.extent.end)
            if last_path != path:
                return None
        return rel, offset, token, value, start, end, cast_key

    sites: dict = {}

    def record(expr, role, target, our_type, function, variable=None):
        if not wanted(target):
            return
        found = literal(expr)
        if found is None:
            return
        rel, offset, token, value, start, end, cast_key = found
        key = (rel, offset)
        if key in sites:
            return
        data = text.text_of(rel)
        line, column = bl.line_column(data, offset)
        sites[key] = {
            "file": rel, "offset": offset, "line": line, "column": column,
            "token": token, "value": value, "start": start, "end": end,
            "old": data[start:end].decode("latin-1"), "cast": cast_key,
            "role": role, "target": target, "ours": our_type, "variable": variable,
            "context": context_of(function) if function is not None else [],
            "owner": text.qualified(function.semantic_parent)
            if function is not None and function.semantic_parent is not None
            and function.semantic_parent.kind in record_kinds else None,
            "function": text.qualified(function) if function is not None else None}

    decls: dict = {}

    def record_decl(cursor, kind):
        rel = cursor.location.file and text.relative(cursor.location.file.name)
        if rel is None:
            return
        if kind == "function":
            key = function_key(cursor)
            if key is None or f"F:{key[0]}" not in names:
                return
            params = list(cursor.get_arguments())
            types = [ours(p.type) for p in params]
            spans = [text.type_range(p, p.location if p.spelling else p.extent.end)
                     for p in params]
            special = cursor.kind in (K.CONSTRUCTOR, K.DESTRUCTOR)
            ret = None if special else ours(cursor.result_type)
            ret_span = None if special else text.type_range(cursor, cursor.location)
            name, entry = key[0], {"target": key}
        else:
            target = declaration_target(cursor)
            if not wanted(target) or target[0] == "local":
                return
            types, spans = [], []
            ret = ours(cursor.type)
            ret_span = text.type_range(cursor, cursor.location)
            name, entry = ".".join(map(str, target[1:])), {"target": target}
        _path, offset = locate(cursor.location)
        decls.setdefault((rel, offset), dict(
            entry, kind=kind, name=name, usr=cursor.get_usr(), file=rel, offset=offset,
            line=bl.line_column(text.text_of(rel), offset)[0], params=types,
            param_spans=spans, ret=ret, return_span=ret_span,
            definition=cursor.is_definition()))

    limit = sys.getrecursionlimit()
    sys.setrecursionlimit(max(limit, 20000))
    assign = {"Assign", "OrAssign", "AndAssign", "XorAssign"}
    compare = {"EQ", "NE"}
    limits = {"LT", "GT", "LE", "GE"}
    masks = {"And", "Or"}
    stepped: set = set()

    def visit(cursor, function, switch, in_template):
        kind = cursor.kind
        if kind in template_kinds:
            in_template = True
        if not in_template and kind in function_kinds:
            owner = cursor.semantic_parent
            if owner is not None and owner.kind in template_kinds:
                in_template = True
        if in_template:
            return                                    # dependent: not a site
        if kind == K.ENUM_DECL and cursor.is_definition():
            enum_key(cursor)
        if kind in function_kinds:
            record_decl(cursor, "function")
            if cursor.is_definition():
                function = cursor
        elif kind == K.FIELD_DECL or (kind == K.VAR_DECL and cursor.semantic_parent is not None
                                      and cursor.semantic_parent.kind != K.FUNCTION_DECL
                                      and cursor.semantic_parent.kind not in function_kinds):
            record_decl(cursor, "data")
            if function is None and kind == K.VAR_DECL and \
                    cursor.semantic_parent.kind in record_kinds:
                function = cursor                     # a static member's initializer
                                                      # looks names up in its class
        children = list(cursor.get_children())
        if kind == K.CALL_EXPR:
            ref = cursor.referenced
            if ref is not None and ref.kind in function_kinds:
                key = function_key(ref)
                params = list(ref.get_arguments())
                if key:
                    for position, argument in enumerate(cursor.get_arguments()):
                        our_type = ours(params[position].type) if position < len(params) \
                            else None
                        record(argument, "arg", ["param", *key, position], our_type, function)
        elif kind in (K.BINARY_OPERATOR, K.COMPOUND_ASSIGNMENT_OPERATOR) and len(children) == 2:
            try:
                operator = cursor.binary_operator.name
            except Exception:
                operator = ""
            role = "store" if operator in assign else "cmp" if operator in compare \
                else "limit" if operator in limits else "mask" if operator in masks else None
            if operator == "Assign":
                left, right = peel(children[0]), peel(children[1])
                while right is not None and right.kind in casts:
                    inner = [c for c in right.get_children() if c.kind != K.TYPE_REF]
                    right = peel(inner[-1]) if inner else None
                if left is not None and left.kind == K.DECL_REF_EXPR and right is not None \
                        and right.kind == K.BINARY_OPERATOR and left.referenced is not None:
                    usr = left.referenced.get_usr()
                    if any(peel(c) is not None and peel(c).kind == K.DECL_REF_EXPR and
                           peel(c).referenced is not None and
                           peel(c).referenced.get_usr() == usr for c in right.get_children()):
                        stepped.add(usr)                  # x = x + 1
            if operator in ("AddAssign", "SubAssign"):
                ref = peel(children[0])
                if ref is not None and ref.kind == K.DECL_REF_EXPR and ref.referenced is not None:
                    stepped.add(ref.referenced.get_usr())
            if role:
                for mine, other in ((children[1], children[0]), (children[0], children[1])):
                    if role == "store" and mine is children[0]:
                        continue
                    target, our_type = target_of(other)
                    named = peel(other)
                    variable = named.referenced.get_usr() if named is not None and \
                        named.kind == K.DECL_REF_EXPR and named.referenced is not None else None
                    record(mine, role, target, our_type, function, variable)
        elif kind == K.VAR_DECL and children:
            target = declaration_target(cursor)
            record(children[-1], "store", target, ours(cursor.type), function,
                   cursor.get_usr())
        elif kind == K.PARM_DECL and children:
            parent = cursor.semantic_parent
            if parent is not None and parent.kind in function_kinds:
                target = declaration_target(cursor)
                record(children[-1], "default", target, ours(cursor.type), function)
        elif kind == K.UNARY_OPERATOR and len(children) == 1:
            ref = peel(children[0])
            tokens = [t.spelling for t in cursor.get_tokens()]
            if ref is not None and ref.kind == K.DECL_REF_EXPR and ref.referenced is not None \
                    and tokens and (tokens[0] in ("++", "--") or tokens[-1] in ("++", "--")):
                stepped.add(ref.referenced.get_usr())
        elif kind == K.RETURN_STMT and children and function is not None:
            key = function_key(function)
            if key:
                record(children[0], "return", ["return", *key], ours(function.result_type),
                       function)
        elif kind == K.CASE_STMT and children and switch is not None:
            record(children[0], "case", switch[0], switch[1], function)
        elif kind == K.CONSTRUCTOR:
            pending = None
            for child in children:
                if child.kind == K.MEMBER_REF and child.referenced is not None:
                    pending = child.referenced
                elif pending is not None:
                    target = declaration_target(pending)
                    record(child, "store", target, ours(pending.type), cursor)
                    pending = None
        elif kind == K.INIT_LIST_EXPR:
            canonical = cursor.type.get_canonical()
            if canonical.kind == T.RECORD:
                record_decl_cursor = canonical.get_declaration()
                fields = [c for c in record_decl_cursor.get_children()
                          if c.kind == K.FIELD_DECL]
                for field, element in zip(fields, children):
                    record(element, "store", declaration_target(field), ours(field.type),
                           function)
        if kind == K.SWITCH_STMT:
            condition = next((c for c in children if c.kind != K.VAR_DECL), None)
            body = children[-1] if children else None
            if condition is not None:
                target, our_type = target_of(condition)
                inner = (target, our_type) if target else None
                for child in children:
                    visit(child, function, inner if child is body else switch, in_template)
                return
        if kind == K.FOR_STMT:
            semicolon = None
            depth = 0
            for token in cursor.get_tokens():
                if token.spelling == "(":
                    depth += 1
                elif token.spelling == ")":
                    depth -= 1
                elif token.spelling == ";" and depth == 1:
                    semicolon = token.extent.start.offset
                    break
            for child in children:
                before = set(sites)
                visit(child, function, switch, in_template)
                if semicolon is not None and child.extent.end.offset <= semicolon:
                    for key in set(sites) - before:
                        if sites[key]["role"] == "store":
                            sites[key]["role"] = "loop"   # a for statement's start
            return
        if kind in (K.TEMPLATE_REF, K.TYPE_REF):
            return
        for child in children:
            visit(child, function, switch, in_template)

    try:
        for top in unit.cursor.get_children():
            location = top.location
            if location.file is None or text.relative(location.file.name) is None:
                continue
            visit(top, None, None, False)
    finally:
        sys.setrecursionlimit(limit)
    for site in sites.values():
        if site["role"] == "store" and site["variable"] in stepped:
            site["role"] = "loop"                     # the start of a stepped counter
    return {"errors": len(errors), "first_errors": errors[:5],
            "enums": sorted(enums),
            "enum_table": [enums[k] for k in sorted(enums)],
            "decls": sorted(decls.values(), key=lambda d: (d["file"], d["offset"])),
            "sites": sorted(sites.values(), key=lambda s: (s["file"], s["offset"]))}


# --------------------------------------------------------------------------
# Merge and resolve

def load(root: Path, images=None) -> tuple[dict, dict, list, list]:
    """(enums by key, unit -> visible enum keys, decls, sites); decls and
    sites carry the (image, unit)s that compile them."""
    table: dict = {}
    visible: dict = {}
    decls: dict = {}
    sites: dict = {}
    for image, unit, data in bl.cached_units(root, CACHE, images):
        for row in data.get("enum_table", []):
            table.setdefault(row["key"], row)
        visible[(image, unit)] = set(data.get("enums", []))
        for row in data.get("decls", []):
            decls.setdefault((row["file"], row["offset"]), dict(row, units=set()))
            decls[(row["file"], row["offset"])]["units"].add((image, unit))
        for row in data.get("sites", []):
            sites.setdefault((row["file"], row["offset"]), dict(row, units=set()))
            sites[(row["file"], row["offset"])]["units"].add((image, unit))
    return (table, visible, sorted(decls.values(), key=lambda d: (d["file"], d["offset"])),
            sorted(sites.values(), key=lambda s: (s["file"], s["offset"])))


def tree_enums(table: dict, native: dict) -> dict:
    """Native enum name -> our enum key: the same qualified name, else the
    block (in the same class, for a nested native enum) spelling the most
    native enumerator names (ties: none)."""
    by_name = defaultdict(list)
    for key, row in table.items():
        if row["name"]:
            by_name[row["name"]].append(key)
    out = {}
    for name, members in native.items():
        if len(by_name.get(name, [])) == 1:
            out[name] = by_name[name][0]
            continue
        names = {n for n, _v in members}
        owner = name.rsplit("::", 1)[0] if "::" in name else None
        scored = []
        for key, row in table.items():
            if owner is not None and row["scope"] != owner:
                continue
            same = sum(1 for n, _v in row["members"] if n in names)
            if same:
                scored.append((same, key))
        scored.sort(reverse=True)
        if scored and (len(scored) == 1 or scored[0][0] > scored[1][0]):
            out[name] = scored[0][1]
    return out


def resolve(sites: list, table: dict, visible: dict, native: dict) -> list:
    """Each natively enum-typed site with its enum, status and rewrite."""
    mapping = tree_enums(table, native["enums"])
    out = []
    id_enums = defaultdict(list)
    for name in native["enums"]:
        if "::" in name and re.search(r"WidgetIDs$", name):
            id_enums[name.rsplit("::", 1)[0]].append(name)
    for site in sites:
        enum = native_enum(native, site["target"])
        if not enum:
            row = resolve_id(site, table, visible, native, mapping, id_enums)
            if row:
                out.append(row)
            continue
        if site["role"] == "limit" and site["value"] in (0, -1):
            continue                                  # a sign test, not a value
        key = mapping.get(enum)
        if site["role"] == "mask" and (key is None or not is_flag_enum(table[key]["members"])):
            continue                                  # bit packing, not flags
        row = dict(site, enum=enum, our_enum=key, names=[], new=None)
        out.append(row)
        if key is None:
            row["status"] = "no-enum"
            hint = [n for n, v in native["enums"].get(enum, []) if v == site["value"]]
            row["names"] = hint
            continue
        block = table[key]
        status, names = choose(site["value"], block["members"],
                               dict(map(tuple, native["enums"].get(enum, []))),
                               bound=site["role"] == "limit")
        if site["role"] == "loop" and status in ("fix", "ambiguous", "count"):
            row["names"], row["status"] = names, "loop"   # a counter's start, not a value
            continue
        if site.get("cast") and site["value"] == 0 and site["role"] == "store" and \
                status in ("fix", "ambiguous"):
            row["names"], row["status"] = names, "zero"   # `E(0)`: no particular member
            continue
        flag = False
        if status == "no-value" and is_flag_enum(block["members"]):
            parts = decompose(site["value"], block["members"])
            if parts:
                status, names, flag = "fix", parts, True
        row["names"] = names
        if status != "fix":
            row["status"] = status
            continue
        if any(key not in visible.get(unit, set()) for unit in site["units"]):
            row["status"] = "hidden"
            continue
        mine = site.get("ours") or {}
        if (mine.get("kind") == "enum" and (mine.get("enum") != key or flag)) or \
                (site.get("cast") and site["cast"] != key):
            row["status"] = "conflict"
            continue
        words = [spelling(n, block["scope"], site["context"]) for n in names]
        row["new"] = " | ".join(words)
        if flag and site["role"] in ("cmp", "limit", "mask"):
            row["new"] = f"({row['new']})"            # `|` binds looser than `==`
        row["status"] = "fix"
    return out


def id_position(site: dict, native: dict) -> str | None:
    """'id' for a widget id position (an argument to a Dreamcast parameter
    named as an id, the first argument of a ShowWidget/GetWidget-style call,
    a compare or case on message::codeY), 'bound' for an id parameter that
    bounds a range (`iLowID`, `iHighID`), else None."""
    target = site["target"]
    if target == ID_FIELD:
        return "id" if site["role"] in ("cmp", "case") else None
    if target[0] != "param" or site["role"] != "arg":
        return None
    name, arity, position = target[1], target[2], target[4]
    for entry in native.get("ids", {}).get(name, []):
        if position not in entry["positions"]:
            continue
        # Complete dropped or added trailing parameters (bitmapBorder's
        # `focusable`): the parameters up to the id must agree.
        theirs = entry.get("params")
        same = entry["arity"] == arity or (
            theirs is not None and position < arity and
            _compatible([[c, None] for c in theirs[:position + 1]], target[3][:position + 1]))
        if same:
            return "bound" if position in entry.get("bounds", []) else "id"
    if position == 0 and WIDGET_CALL.match(name.rsplit("::", 1)[-1]):
        return "id"
    return None


def resolve_id(site, table, visible, native, mapping, id_enums) -> dict | None:
    """The widget-id tier: a literal in an id position inside a member of a
    class whose Dreamcast record nests a *WidgetIDs enum, named from our
    enum(s) for it when exactly one enumerator has the value."""
    owner = site.get("owner")
    position = id_position(site, native) if owner in id_enums else None
    if not owner or not position:
        return None
    if site["value"] < 0:
        return None
    enums = id_enums[owner]
    keys = [mapping[e] for e in enums if e in mapping]
    row = dict(site, enum=" + ".join(enums), our_enum=keys[0] if keys else None,
               names=[], new=None, tier="id")
    if not keys:
        row["status"] = "id-no-enum"
        return row
    hits = [(name, key) for key in keys for name, value in table[key]["members"]
            if value == site["value"]]
    row["names"] = [name for name, _key in hits]
    if not hits:
        row["status"] = "id-no-value"
        return row
    if len(hits) > 1:
        row["status"] = "id-ambiguous"
        return row
    name, key = hits[0]
    if position == "bound" and not _END_NAME.search(name):
        row["status"] = "id-range"                # a range end named by coincidence
        return row
    mine = site.get("ours") or {}
    if any(key not in visible.get(unit, set()) for unit in site["units"]):
        row["status"] = "id-hidden"
    elif (mine.get("kind") == "enum" and mine.get("enum") != key) or \
            (site.get("cast") and site["cast"] != key):
        row["status"] = "id-conflict"
    else:
        row["status"] = "id-fix"
        row["our_enum"] = key
        row["new"] = spelling(name, table[key]["scope"], site["context"])
    return row


def declaration_findings(decls: list, table: dict, native: dict) -> list:
    """Our declarations whose position Dreamcast types as an enum while ours
    is another integer type (`declare`), or another of our enums
    (`declare-other`)."""
    mapping = tree_enums(table, native["enums"])
    groups = defaultdict(list)
    for decl in decls:
        groups[decl["usr"]].append(decl)
    out = []
    for usr, members in groups.items():
        decl = members[0]
        target = decl["target"]
        if decl["kind"] == "function":
            positions = [("param", i) for i in range(len(decl["params"]))]
            if decl["ret"] is not None:
                positions.append(("return", None))
        else:
            positions = [("type", None)]
        for what, position in positions:
            if what == "param":
                enum = native_enum(native, ["param", *target, position])
                mine = decl["params"][position]
            elif what == "return":
                enum = native_enum(native, ["return", *target])
                mine = decl["ret"]
            else:
                enum = native_enum(native, target)
                mine = decl["ret"]
            if not enum or mine is None:
                continue
            if mine["kind"] == "integer":
                kind = "declare"
            elif mine["kind"] == "enum" and mine["enum"] != mapping.get(enum):
                kind = "declare-other"
            else:
                continue
            out.append({"kind": kind, "usr": usr, "name": decl["name"], "what": what,
                        "position": position, "enum": enum, "our_enum": mapping.get(enum),
                        "members": members})
    return out


def _span(decl, what, position):
    if what == "param":
        spans = decl["param_spans"]
        return spans[position] if position < len(spans) else None
    return decl["return_span"]


def describe_decl(finding: dict) -> str:
    first = min(finding["members"], key=lambda d: (not d.get("definition"), d["file"]))
    where = {"param": f"parameter {(finding['position'] or 0) + 1}", "return": "return",
             "type": "type"}[finding["what"]]
    span = _span(first, finding["what"], finding["position"])
    here = f"`{span[3]}`" if span else "?"
    return (f"{first['file']}:{first['line']}: {finding['kind']}: {finding['name']} {where} "
            f"is {here} here, enum {finding['enum']} natively")


def describe_site(row: dict) -> str:
    target = row["target"]
    what = {"param": lambda t: f"{t[1]} param {t[4] + 1}", "return": lambda t: f"{t[1]} return",
            "field": lambda t: f"{t[1]}::{t[2]}", "global": lambda t: t[1],
            "local": lambda t: f"{t[1]} local {t[4]}"}[target[0]](target)
    result = row["new"] or "/".join(row["names"]) or "-"
    return (f"{row['file']}:{row['line']}:{row['column']}: {row['status']}: {row['old']} -> "
            f"{result} ({row['enum']}; {row['role']} {what})")


# --------------------------------------------------------------------------
# Rewrites

_MARKER = re.compile(rb"\s*/\* HOMM3_ENUM_CAST_REVISION_BOUNDARY \*/")


def rewrite_sites(root: Path, rows: list) -> tuple[int, list[str]]:
    problems, changed = [], 0
    by_file = defaultdict(list)
    for row in rows:
        by_file[row["file"]].append(row)
    for path, items in sorted(by_file.items()):
        data = (root / path).read_bytes()
        out = data
        for row in sorted(items, key=lambda r: -r["start"]):
            start, end = row["start"], row["end"]
            if out[start:end].decode("latin-1") != row["old"]:
                problems.append(f"{path}:{row['line']}:{row['column']}: stale (re-extract)")
                continue
            if row.get("cast"):
                marker = _MARKER.match(out, end)
                if marker:
                    end = marker.end()            # the admission dies with its cast
            out = out[:start] + row["new"].encode() + out[end:]
            changed += 1
        if out != data:
            (root / path).write_bytes(out)
    return changed, problems


def retype_edits(finding: dict, decls: list, table: dict, symbols: list) -> list:
    """(file, start, end, old, new) for a parameter or return declare finding
    whose Dreamcast decorated name spells the same enum; [] otherwise."""
    if finding["kind"] != "declare" or finding["what"] not in ("param", "return") \
            or finding["our_enum"] is None:
        return []
    tail = finding["enum"]
    agree = False
    for row in symbols:
        if row["source"] != "dreamcast" or row["kind"] != "function" or \
                row["name"] != finding["name"]:
            continue
        spelled = row["params"][finding["position"]] if finding["what"] == "param" and \
            finding["position"] < len(row["params"]) else row.get("return") \
            if finding["what"] == "return" else None
        if spelled and re.fullmatch(rf"(?:const )?enum {re.escape(tail)}(?: const)?",
                                    spelled.strip()):
            agree = True
    if not agree:
        return []
    block = table[finding["our_enum"]]
    edits = []
    for decl in decls:
        if decl["usr"] != finding["usr"]:
            continue
        span = _span(decl, finding["what"], finding["position"])
        if span is None:
            edits.append((decl["file"], decl["offset"], None, None, None))
            continue
        path, start, end, old = span
        words = old.split()
        if not words or not all(re.fullmatch(r"[A-Za-z_]\w*", w) for w in words):
            edits.append((path, start, end, old, None))
            continue
        cv = [w for w in words if w in ("const", "volatile")]
        name = block["name"].rsplit("::", 1)[-1]
        scope = block["scope"]
        owner = decl["target"][0].rsplit("::", 1)[0] if "::" in decl["target"][0] else ""
        spelled = name if not scope or scope == owner else f"{scope}::{name}"
        edits.append((path, start, end, old, " ".join(cv + [spelled])))
    return edits


# --------------------------------------------------------------------------
# Report

def report(root: Path, images=None, *, enums=(), exclude=(), units=()):
    native = native_index(root)
    table, visible, decls, sites = load(root, images)
    if units:
        sites = [s for s in sites if any(u in units for _i, u in s["units"])]
        decls = [d for d in decls if any(u in units for _i, u in d["units"])]
    rows = resolve(sites, table, visible, native)
    findings = declaration_findings(decls, table, native)
    if enums:
        rows = [r for r in rows if r["enum"] in enums]
        findings = [f for f in findings if f["enum"] in enums]
    if exclude:
        rows = [r for r in rows if r["enum"] not in exclude]
        findings = [f for f in findings if f["enum"] not in exclude]
    return native, table, decls, rows, findings


def summary(rows: list, findings: list) -> str:
    out = []
    statuses = ("fix", "no-value", "no-enum", "hidden", "conflict", "ambiguous", "count",
                "loop", "zero", "id-fix", "id-no-value", "id-ambiguous", "id-no-enum", "id-hidden",
                "id-conflict", "id-range")
    per_enum = defaultdict(Counter)
    per_image = defaultdict(Counter)
    for row in rows:
        per_enum[row["enum"]][row["status"]] += 1
        for image in sorted({i for i, _u in row["units"]}):
            per_image[image][row["status"]] += 1
    declared = Counter(f["enum"] for f in findings if f["kind"] == "declare")
    other = Counter(f["enum"] for f in findings if f["kind"] == "declare-other")
    out.append("enum\tsites\t" + "\t".join(statuses) + "\tdeclare\tdeclare-other")
    for enum in sorted(set(per_enum) | set(declared) | set(other),
                       key=lambda e: (-sum(per_enum[e].values()), e)):
        counts = per_enum[enum]
        out.append(f"{enum}\t{sum(counts.values())}\t" +
                   "\t".join(str(counts[s]) for s in statuses) +
                   f"\t{declared[enum]}\t{other[enum]}")
    total = Counter(row["status"] for row in rows)
    out.append(f"TOTAL\t{len(rows)}\t" + "\t".join(str(total[s]) for s in statuses) +
               f"\t{sum(declared.values())}\t{sum(other.values())}")
    out.append("")
    out.append("image\tsites\t" + "\t".join(statuses))
    for image in IMAGES:
        counts = per_image.get(image, Counter())
        out.append(f"{image}\t{sum(counts.values())}\t" +
                   "\t".join(str(counts[s]) for s in statuses))
    return "\n".join(out)


def main(argv=None) -> int:
    from homm3.core import common
    ap = argparse.ArgumentParser(prog="homm3 enum-literals",
                                 description=__doc__.split("\n\n")[0])
    ap.add_argument("--fix", action="store_true",
                    help="rewrite the fix rows (with --kind declare: retype too)")
    ap.add_argument("--images", type=lambda s: s.split(","), default=None)
    ap.add_argument("--kind", choices=("declare", "literal"), action="append")
    ap.add_argument("--status", action="append", default=[],
                    help="only literal rows of this status (fix, no-value, ...)")
    ap.add_argument("--enum", action="append", default=[],
                    help="only this native enum (Dreamcast spelling, e.g. TSkillMastery)")
    ap.add_argument("--exclude-enum", action="append", default=[])
    ap.add_argument("--tier", choices=("type", "id"), default=None,
                    help="only natively typed rows (type) or the widget-id tier (id); "
                         "--fix rewrites the type tier unless --tier id is given")
    ap.add_argument("--owner", action="append", default=[],
                    help="only sites inside this class's members (a window)")
    ap.add_argument("--summary", action="store_true", help="counts per enum and image")
    ap.add_argument("--json", action="store_true")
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
    kinds = args.kind or ("declare", "literal")
    native, table, decls, rows, findings = report(
        root, args.images, enums=set(args.enum), exclude=set(args.exclude_enum),
        units=set(args.units))
    if args.fix:
        if "declare" in (args.kind or ()):
            edits = []
            symbols = bl.natives(root)
            for finding in findings:
                edits += retype_edits(finding, decls, table, symbols)
            applied, problems = bl.apply_edits(root, edits)
            for problem in problems:
                print(f"[enum-literals] {problem}", file=sys.stderr)
            print(f"[enum-literals] retyped {applied} declaration spelling(s)")
        if "literal" in kinds:
            wanted = "id-fix" if args.tier == "id" else "fix"
            chosen = [r for r in rows if r["status"] == wanted and
                      (not args.owner or r.get("owner") in args.owner)]
            changed, problems = rewrite_sites(root, chosen)
            for problem in problems:
                print(f"[enum-literals] {problem}", file=sys.stderr)
            print(f"[enum-literals] rewrote {changed} literal(s)")
        if not args.no_extract:
            bl.extract(root, args.jobs, args.images, args.units, TOOL)
        native, table, decls, rows, findings = report(
            root, args.images, enums=set(args.enum), exclude=set(args.exclude_enum),
            units=set(args.units))
    if args.tier:
        rows = [r for r in rows if (r.get("tier") == "id") == (args.tier == "id")]
    if args.owner:
        rows = [r for r in rows if r.get("owner") in args.owner]
    if args.status:
        rows = [r for r in rows if r["status"] in args.status]
    if args.json:
        print(json.dumps({"sites": [dict(r, units=sorted(map(list, r["units"])))
                                    for r in rows],
                          "declarations": [{k: v for k, v in f.items() if k != "members"}
                                           | {"at": describe_decl(f)} for f in findings]},
                         indent=1))
        return 0
    if args.summary:
        print(summary(rows, findings))
        return 0
    if "declare" in kinds:
        for finding in findings:
            print(describe_decl(finding))
    if "literal" in kinds:
        for row in rows:
            print(describe_site(row))
    status = Counter(r["status"] for r in rows)
    print(f"enum literals: {len(rows)} site(s) ({status['fix']} natively typed and fixable, "
          f"{status['id-fix']} widget ids), "
          f"{sum(f['kind'] == 'declare' for f in findings)} declaration(s) integer here")
    return 1 if rows or findings else 0


if __name__ == "__main__":
    sys.exit(main())

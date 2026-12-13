"""homm3 bool-candidates - byte declarations that are `bool` without a decorated name.

`homm3 bool-literals` retypes what a native decorated name proves `bool`.
Data members, locals, file statics and the parameters and returns of
functions without a native name carry no such name, and Dreamcast's
CodeView cannot help: it lowers `bool` to primitive 0x20 (`unsigned char`)
and never records 0x30 for a member, local or parameter. This sweep reads
every unit of the three images with libclang (the bool-literals driver,
cached under build/bool-candidates/<image>/), records each one-byte integer
declaration (`unsigned char`, `char`, `signed char`, `BYTE`), every value
written to it and every use of its value, and sorts them into tiers:

  proof     the value meets a natively proven `bool` directly: it is passed
            to a parameter, or returned from a function, whose Dreamcast
            (`_N`) or Loki (`b`) decorated name says `bool`, or it is
            assigned from such a parameter or from a call of such a function
            (`m_x = value;` in a setter whose name carries `_N`/`b`,
            `return m_x;` in an `_N` getter).

  strong    every write is `0`/`1`/`true`/`false`, a comparison, a logical
            result or another bool-typed value, and every read is a truth test
            (a condition, `!`, `&&`, `||`, `== 0`/`!= 0`) or flows into a
            `bool`; copies between candidates count when both sides qualify.
            Never arithmetic, indexing, a compound assignment, an address or
            reference, or a store into a wider integer. A hypothesis: build
            its users before retyping.

A declaration config/reviews/bool-candidates.tsv keeps as a byte (name as
printed, and the measured reason) is excluded like one a native source
types otherwise: a decorated name with another type at the position
(parameters and returns: `E`, `H`, a `void` return; globals: a byte), or a
CodeView member/local typed `char`/`signed char`/a wider integer (only 0x20
can be a lowered bool). A proof whose other uses conflict is reported with
the conflicts and is not fixed.

`--fix` retypes the selected tier's declarations (every redeclaration; a
declaration statement shared with another declarator is left for a hand
edit), then respells the literals that now meet a `bool` (bool-literals'
literal pass). Build every unit that sees a retyped declaration in every
image; a retyped parameter or return changes a decorated name (`homm3
delink --unit`). See docs/cleanup/bool-literals.md.

  homm3 bool-candidates [--images KEYS] [--tier T] [--name N] [--json] [UNIT...]
  homm3 bool-candidates --fix --tier proof|strong [--name N ...] [UNIT...]
"""
from __future__ import annotations

import argparse
from collections import defaultdict
import json
from pathlib import Path
import re
import sys

from homm3.cleanliness import bool_literals as bl

VERSION = 4
CACHE = "build/bool-candidates"
REVIEWS = "config/reviews/bool-candidates.tsv"
TIERS = ("proof", "strong")

# Event kinds. A write's value, or a read's use.
GOOD = {"literal", "bool-value", "truth", "from-node", "to-node", "compare-node",
        "override", "neutral"}
EDGES = {"from-node", "to-node", "compare-node", "override"}
PROOFS = {"from-call", "from-param", "to-call", "to-return"}
BYTE_NATIVE = {"unsigned char", "char", "signed char"}


# --------------------------------------------------------------------------
# Pure evaluation (unit-tested)

def native_positions(symbols: list[dict]) -> tuple[dict, dict, dict]:
    """(bool, other, data) from the bool-literals native inventory: bool and
    other map (qualified name, arity) to the parameter indices and `return`
    natively typed bool, or another type (a byte, `int`, `void`...); data
    maps a global's name to its native category ('bool', 'byte' or 'other')."""
    bools, bytes_ = defaultdict(set), defaultdict(set)
    data = {}

    def byte(text):
        return re.sub(r"\b(?:const|volatile)\b", "", text or "").split() and \
            " ".join(re.sub(r"\b(?:const|volatile)\b", "", text).split()) in BYTE_NATIVE

    for row in symbols:
        if row["kind"] == "data":
            category = bl.native_category(row["type"])
            data[row["name"]] = "bool" if category == "bool" else \
                "byte" if byte(row["type"]) else "other"
            continue
        key = (row["name"], len(row["params"]))
        for i, text in enumerate(row["params"]):
            if bl.native_category(text) == "bool":
                bools[key].add(i)
            else:
                bytes_[key].add(i)
        if row.get("return"):
            if bl.native_category(row["return"]) == "bool":
                bools[key].add("return")
            else:
                bytes_[key].add("return")
    return dict(bools), dict(bytes_), data


def proven(event: dict, bools: dict) -> bool:
    """Whether a proof-shaped event meets a natively bool position."""
    if event["kind"] not in PROOFS or not event.get("function"):
        return False
    key = (event["function"], event["arity"])
    position = "return" if event["kind"] in ("from-call", "to-return") else event["index"]
    return position in bools.get(key, ())


def counter_evidence(node: dict, bytes_: dict, data: dict, cv: dict,
                     bools: dict | None = None) -> str | None:
    """Why a native source settles the declaration elsewhere, or None."""
    bools = bools or {}
    kind = node["kind"]
    if kind in ("param", "return"):
        position = "return" if kind == "return" else node["index"]
        key = (node["function"], node["arity"])
        if position in bytes_.get(key, ()):
            return f"decorated name types {node['function']} {position} other than bool"
        if position in bools.get(key, ()):
            return (f"decorated name types {node['function']} {position} as bool: "
                    f"bool-literals decides it (a reviewed byte)")
    if kind == "global" and data.get(node["name"]) == "byte":
        return f"decorated name types {node['name']} as a byte"
    if kind == "global" and data.get(node["name"]) == "bool":
        return f"decorated name types {node['name']} as bool: bool-literals decides it"
    shape = cv.get(node["key"])
    if shape is not None and (shape["ind"] or shape["base"] not in ("unsigned char", "bool")):
        return f"CodeView types it `{shape['base']}{''.join(shape['ind'])}`"
    return None


def evaluate(nodes: dict, events: dict, bools: dict, counters: dict) -> dict:
    """{key: {tier, proofs, blockers, writes, reads}}; tier is 'proof',
    'proof-conflict', 'strong', 'unused' (never read, only zeroed), 'excluded'
    or None (rejected).

    Strong is the greatest set of candidates with no blocking event whose
    edges (copies and comparisons between candidates) stay inside the set."""
    result = {}
    alive = set()
    for key in nodes:
        rows = events.get(key, [])
        blockers = [e for e in rows if e["kind"] not in GOOD and e["kind"] not in PROOFS]
        proofs = [e for e in rows if proven(e, bools)]
        # A proof-shaped event against a non-native position is a plain bool flow.
        writes = sum(1 for e in rows if e["role"] == "write")
        reads = sum(1 for e in rows if e["role"] == "read")
        result[key] = {"tier": None, "proofs": proofs, "blockers": blockers,
                       "writes": writes, "reads": reads,
                       "counter": counters.get(key)}
        if not blockers and key not in counters:
            alive.add(key)
    changed = True
    while changed:
        changed = False
        for key in sorted(alive):
            if any(e["kind"] in EDGES and e.get("other") not in alive
                   for e in events.get(key, [])):
                alive.discard(key)
                result[key]["blockers"] = result[key]["blockers"] + [
                    dict(e, kind=f"{e['kind']}:rejected") for e in events.get(key, [])
                    if e["kind"] in EDGES and e.get("other") not in alive]
                changed = True
    for key, row in result.items():
        if row["counter"]:
            row["tier"] = "excluded"
        elif row["proofs"]:
            row["tier"] = "proof" if key in alive else "proof-conflict"
        elif key in alive:
            # Only zeroed and never read: nothing says what it holds.
            telling = row["reads"] or any(
                e["role"] == "write" and not (e["kind"] == "literal" and e.get("value") == 0)
                for e in events.get(key, []))
            row["tier"] = "strong" if telling else "unused"
    return result


# --------------------------------------------------------------------------
# libclang scan

def _literal_value(cursor) -> int | None:
    token = next(iter(cursor.get_tokens()), None)
    if token is None:
        return None
    text = token.spelling
    if text in ("TRUE", "FALSE", "true", "false"):
        return 1 if text in ("TRUE", "true") else 0
    try:
        return int(text.rstrip("uUlL"), 0)
    except ValueError:
        return None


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
    byte_kinds = {T.UCHAR, T.CHAR_U, T.CHAR_S, T.SCHAR}
    transparent = {K.UNEXPOSED_EXPR, K.PAREN_EXPR}
    casts = {K.CSTYLE_CAST_EXPR, K.CXX_FUNCTIONAL_CAST_EXPR, K.CXX_STATIC_CAST_EXPR}
    # An expression statement's value is discarded (a call's result unused).
    discarded = {K.COMPOUND_STMT, K.IF_STMT, K.FOR_STMT, K.WHILE_STMT, K.DO_STMT,
                 K.CASE_STMT, K.DEFAULT_STMT, K.LABEL_STMT}
    nodes: dict = {}
    events: dict = {}

    def same(a, b) -> bool:
        """Cursor identity by kind and extent: clang_equalCursors also
        compares the parent a traversal recorded, which differs between
        get_children() and get_arguments()."""
        return a.kind == b.kind and a.extent.start.offset == b.extent.start.offset and \
            a.extent.end.offset == b.extent.end.offset

    def is_byte(cursor_type) -> bool:
        return cursor_type.get_canonical().kind in byte_kinds

    def is_bool(cursor_type) -> bool:
        return cursor_type.get_canonical().kind == T.BOOL

    def where(cursor):
        path, offset = locate(cursor.location)
        if path is None:
            return None
        rel = text.relative(path)
        if rel is None:
            return None
        return rel, offset, bl.line_column(text.text_of(rel), offset)[0]

    def in_template(cursor) -> bool:
        parent = cursor.semantic_parent
        while parent is not None and parent.kind != K.TRANSLATION_UNIT:
            if parent.kind in template_kinds:
                return True
            parent = parent.semantic_parent
        return False

    def param_index(param) -> tuple | None:
        function = param.semantic_parent
        if function is None or function.kind not in function_kinds:
            return None
        for i, other in enumerate(function.get_arguments()):
            if same(other, param):
                return function, i
        return None

    def function_usr(function) -> str:
        """A function's identity across redeclarations: a file-static's USR
        names the file of the declaration it is taken from."""
        return (function.canonical or function).get_usr()

    def key_of(decl) -> str | None:
        """The node key of a declaration, or None when it is no candidate."""
        if decl is None:
            return None
        if decl.kind in function_kinds:
            return f"R:{function_usr(decl)}" if decl.kind not in (K.CONSTRUCTOR, K.DESTRUCTOR) \
                and is_byte(decl.result_type) else None
        if not is_byte(decl.type):
            return None
        if decl.kind == K.FIELD_DECL:
            return None if decl.is_bitfield() else f"F:{decl.get_usr()}"
        if decl.kind == K.VAR_DECL:
            parent = decl.semantic_parent
            if parent is not None and parent.kind in function_kinds:
                place = where(decl)
                return f"L:{place[0]}:{place[1]}" if place else None
            return f"G:{decl.get_usr()}"
        if decl.kind == K.PARM_DECL:
            found = param_index(decl)
            if found is None:
                return None
            return f"P:{function_usr(found[0])}#{found[1]}"
        return None

    def add_node(key, decl, kind, name, extra=None, span_cursor=None):
        place = where(decl)
        if place is None or in_template(decl if kind != "param" else decl.semantic_parent):
            return
        span = text.type_range(span_cursor or decl, (span_cursor or decl).location)
        node = nodes.setdefault(key, dict(
            key=key, kind=kind, name=name, file=place[0], line=place[2],
            type=(decl.result_type if kind == "return" else decl.type).spelling,
            spans=[], **(extra or {})))
        if span and list(span) not in node["spans"]:
            node["spans"].append(list(span))
        if decl.is_definition() or kind in ("field", "local"):
            node.update(file=place[0], line=place[2])

    def declare(cursor):
        kind = cursor.kind
        if kind in function_kinds:
            key = key_of(cursor)
            name = text.qualified(cursor)
            arity = len(list(cursor.get_arguments()))
            if key and name:
                add_node(key, cursor, "return", name,
                         {"function": name, "arity": arity})
            if kind == K.CXX_METHOD and cursor.is_virtual_method():
                link_overrides(cursor)
            for i, param in enumerate(cursor.get_arguments()):
                if not is_byte(param.type) or name is None:
                    continue
                pkey = f"P:{function_usr(cursor)}#{i}"
                add_node(pkey, param, "param", f"{name}({param.spelling or '#' + str(i + 1)})",
                         {"function": name, "arity": arity, "index": i})
                defaults = [c for c in param.get_children() if c.kind.is_expression()]
                if defaults:
                    record_write(pkey, defaults[-1], param)
        elif kind == K.FIELD_DECL:
            key = key_of(cursor)
            owner = text.qualified(cursor.semantic_parent)
            if key and owner:
                add_node(key, cursor, "field", f"{owner}::{cursor.spelling}",
                         {"owner": owner, "member": cursor.spelling})
        elif kind == K.VAR_DECL:
            key = key_of(cursor)
            if key is None:
                return
            parent = cursor.semantic_parent
            if key.startswith("L:"):
                function = text.qualified(parent)
                add_node(key, cursor, "local", f"{function}::{cursor.spelling}",
                         {"function": function, "member": cursor.spelling})
            elif parent is not None and parent.kind in record_kinds:
                owner = text.qualified(parent)
                add_node(key, cursor, "global", f"{owner}::{cursor.spelling}",
                         {"owner": owner, "member": cursor.spelling})
            else:
                add_node(key, cursor, "global", text.qualified(cursor) or cursor.spelling)
            children = [c for c in cursor.get_children() if c.kind.is_expression()]
            if children:
                record_write(key, children[-1], cursor)

    def link_overrides(method):
        """A virtual's byte return and parameters are retyped with its bases'."""
        usr = function_usr(method)
        params = list(method.get_arguments())
        for base in overridden(method):
            pairs = [(f"R:{usr}", f"R:{base}")] if key_of(method) else []
            pairs += [(f"P:{usr}#{i}", f"P:{base}#{i}") for i, p in enumerate(params)
                      if is_byte(p.type)]
            for mine, theirs in pairs:
                event(mine, "link", "override", method, other=theirs)
                event(theirs, "link", "override", method, other=mine)

    def event(key, role, kind, at, **detail):
        place = where(at)
        if place is None:
            return
        row = dict(role=role, kind=kind, file=place[0], line=place[2], offset=place[1],
                   **detail)
        bucket = events.setdefault(key, [])
        if row not in bucket:
            bucket.append(row)

    def peel(cursor, explicit=False):
        while True:
            if cursor.kind in transparent or (explicit and cursor.kind in casts):
                inner = [c for c in cursor.get_children() if c.kind.is_expression()]
                if len(inner) != 1:
                    return cursor
                cursor = inner[0]
                continue
            return cursor

    def aggregate(init_list) -> list[tuple]:
        """(field, element) pairs of a braced aggregate initializer."""
        canonical = init_list.type.get_canonical()
        if canonical.kind != T.RECORD:
            return []
        fields = [c for c in canonical.get_declaration().get_children()
                  if c.kind == K.FIELD_DECL]
        elements = [c for c in init_list.get_children() if c.kind.is_expression()]
        return list(zip(fields, elements))

    def callee_of(call):
        ref = call.referenced
        if ref is None or ref.kind not in function_kinds:
            return None, None
        return ref, text.qualified(ref)

    def values(expr) -> list[tuple]:
        """[(kind, detail)] of a value written to a candidate."""
        inner = peel(expr, explicit=True)
        kind = inner.kind
        if not list(inner.get_children()) and not list(inner.get_tokens()):
            return [("literal", {"value": 0})]       # value-initialized: `m_x()`
        if kind in (K.INTEGER_LITERAL, K.CXX_BOOL_LITERAL_EXPR):
            value = _literal_value(inner)
            return [("literal", {"value": value})] if value in (0, 1) else \
                [("value", {"value": value})]
        if kind == K.CONDITIONAL_OPERATOR:
            arms = [c for c in inner.get_children() if c.kind.is_expression()]
            if len(arms) == 3:
                return values(arms[1]) + values(arms[2])
        if kind in (K.DECL_REF_EXPR, K.MEMBER_REF_EXPR):
            other = key_of(inner.referenced)
            if other:
                return [("from-node", {"other": other})]
        if kind == K.CALL_EXPR:
            ref, name = callee_of(inner)
            other = key_of(ref) if ref is not None else None
            if other:
                return [("from-node", {"other": other})]
            if is_bool(inner.type) and name:
                return [("from-call", {"function": name,
                                       "arity": len(list(ref.get_arguments()))})]
        if is_bool(inner.type):
            if kind == K.DECL_REF_EXPR and inner.referenced is not None and \
                    inner.referenced.kind == K.PARM_DECL:
                found = param_index(inner.referenced)
                if found is not None:
                    name = text.qualified(found[0])
                    if name:
                        return [("from-param", {"function": name, "index": found[1],
                                                "arity": len(list(found[0].get_arguments()))})]
            return [("bool-value", {})]
        snippet = " ".join(t.spelling for t in list(inner.get_tokens())[:8])
        return [("int-value", {"expr": snippet, "type": inner.type.spelling})]

    def record_write(key, expr, at):
        for kind, detail in values(expr):
            event(key, "write", kind, expr if where(expr) else at, **detail)

    def binary(cursor):
        try:
            return cursor.binary_operator.name
        except Exception:
            return ""

    def unary(cursor, child):
        tokens = [t.spelling for t in cursor.get_tokens()]
        if not tokens:
            return "?"
        prefix = cursor.extent.start.offset < child.extent.start.offset
        return tokens[0] if prefix else "post" + tokens[-1]

    def classify_read(chain, position, key, ref):
        """Record the use of the value at chain[position]."""
        top_index = position
        while top_index > 0 and chain[top_index - 1].kind in transparent:
            top_index -= 1
        top = chain[top_index]
        context = chain[top_index - 1] if top_index > 0 else None
        if context is None:
            return
        ckind = context.kind
        children = [c for c in context.get_children()]
        if ckind == K.BINARY_OPERATOR and binary(context) == "Assign" and children and \
                same(children[0], top):
            return                                    # the write itself
        if ckind == K.COMPOUND_ASSIGNMENT_OPERATOR and children and same(children[0], top):
            event(key, "write", "compound", ref, op=binary(context))
            return
        if ckind == K.UNARY_OPERATOR:
            op = unary(context, top)
            if op in ("++", "--", "post++", "post--"):
                event(key, "write", "increment", ref, op=op)
            elif op == "&":
                event(key, "read", "address", ref)
            elif op == "!":
                event(key, "read", "truth", ref, how="!")
            else:
                event(key, "read", "arithmetic", ref, op=op)
            return
        if ckind == K.CONDITIONAL_OPERATOR:
            arms = [c for c in children if c.kind.is_expression()]
            if len(arms) == 3 and not same(arms[0], top):
                classify_read(chain, top_index - 1, key, ref)   # the result carries it
                return
        if ckind == K.CXX_UNARY_EXPR:
            event(key, "read", "neutral", ref, how="sizeof")
            return
        if ckind in discarded and not is_bool(top.type):
            event(key, "read", "neutral", ref, how="discarded")
            return
        if ckind in casts and context.type.get_canonical().kind == T.VOID:
            event(key, "read", "neutral", ref, how="void cast")
            return
        if is_bool(top.type):
            row = {"how": ckind.name.lower()}
            if ckind == K.CALL_EXPR:
                callee, name = callee_of(context)
                arguments = list(context.get_arguments())
                for i, argument in enumerate(arguments):
                    if same(argument, top) and name:
                        event(key, "read", "to-call", ref, function=name, index=i,
                              arity=len(list(callee.get_arguments())))
                        return
            if ckind == K.RETURN_STMT and chain_function[0] is not None:
                name, arity = chain_function[0]
                event(key, "read", "to-return", ref, function=name, arity=arity)
                return
            event(key, "read", "truth", ref, **row)
            return
        if ckind in casts:
            if is_byte(context.type):
                classify_read(chain, top_index - 1, key, ref)
            elif is_bool(context.type):
                event(key, "read", "truth", ref, how="cast")
            else:
                event(key, "read", "cast", ref, type=context.type.spelling)
            return
        if ckind == K.BINARY_OPERATOR:
            op = binary(context)
            if op in ("EQ", "NE"):
                other = [c for c in children if not same(c, top)]
                other = peel(other[0], explicit=True) if other else None
                if other is not None and other.kind in (K.INTEGER_LITERAL,
                                                        K.CXX_BOOL_LITERAL_EXPR) and \
                        _literal_value(other) in (0, 1):
                    event(key, "read", "truth", ref, how=f"{op} {_literal_value(other)}")
                    return
                if other is not None and other.kind in (K.DECL_REF_EXPR, K.MEMBER_REF_EXPR):
                    target = key_of(other.referenced)
                    if target:
                        event(key, "read", "compare-node", ref, other=target)
                        return
                if other is not None and is_bool(other.type):
                    event(key, "read", "truth", ref, how=f"{op} bool")
                    return
                event(key, "read", "compare", ref, op=op)
                return
            if op == "Assign" and len(children) == 2 and same(children[1], top):
                left = peel(children[0])
                target = key_of(left.referenced) if left.kind in (
                    K.DECL_REF_EXPR, K.MEMBER_REF_EXPR) else None
                if target:
                    event(key, "read", "to-node", ref, other=target)
                else:
                    event(key, "read", "store", ref, type=children[0].type.spelling)
                return
            event(key, "read", "arithmetic", ref, op=op)
            return
        if ckind == K.VAR_DECL:
            target = key_of(context)
            if target:
                event(key, "read", "to-node", ref, other=target)
            else:
                event(key, "read", "store", ref, type=context.type.spelling)
            return
        if ckind == K.CALL_EXPR:
            callee, name = callee_of(context)
            arguments = list(context.get_arguments())
            for i, argument in enumerate(arguments):
                if not same(argument, top):
                    continue
                if callee is not None:
                    params = list(callee.get_arguments())
                    if i < len(params):
                        ptype = params[i].type.get_canonical()
                        if ptype.kind in (T.LVALUEREFERENCE, T.POINTER):
                            event(key, "read", "address", ref, function=name, index=i)
                            return
                        target = f"P:{function_usr(callee)}#{i}" if is_byte(params[i].type) \
                            else None
                        if target:
                            event(key, "read", "to-node", ref, other=target)
                            return
                event(key, "read", "argument", ref, function=name, index=i,
                      type=top.type.spelling)
                return
            event(key, "read", "other", ref, context="call")
            return
        if ckind == K.RETURN_STMT:
            if chain_function[1]:
                event(key, "read", "to-node", ref, other=chain_function[1])
            else:
                event(key, "read", "return", ref)
            return
        if ckind == K.ARRAY_SUBSCRIPT_EXPR:
            event(key, "read", "index", ref)
            return
        if ckind == K.INIT_LIST_EXPR:
            for field, element in aggregate(context):
                if same(element, top):
                    target = key_of(field)
                    if target:
                        event(key, "read", "to-node", ref, other=target)
                        return
            event(key, "read", "store", ref, type="aggregate element")
            return
        if ckind == K.SWITCH_STMT:
            event(key, "read", "switch", ref)
            return
        if ckind == K.CONSTRUCTOR:
            members = [c for c in children if c.kind == K.MEMBER_REF
                       and c.extent.start.offset < top.extent.start.offset]
            target = key_of(members[-1].referenced) if members else None
            if target:
                event(key, "read", "to-node", ref, other=target)
            else:
                event(key, "read", "store", ref, type="member initializer")
            return
        event(key, "read", "other", ref, context=ckind.name.lower())

    chain_function = [None, None]                     # (name, arity), return node key

    def constructor_inits(cursor):
        children = list(cursor.get_children())
        for i, child in enumerate(children):
            if child.kind != K.MEMBER_REF:
                continue
            key = key_of(child.referenced)
            if not key:
                continue
            following = children[i + 1] if i + 1 < len(children) else None
            if following is None or not following.kind.is_expression():
                event(key, "write", "literal", child, value=0)
            else:
                record_write(key, following, child)

    limit = sys.getrecursionlimit()
    sys.setrecursionlimit(max(limit, 20000))

    def visit(cursor, chain, templated):
        kind = cursor.kind
        if kind in template_kinds:
            templated = True
        if not templated and kind in function_kinds:
            owner = cursor.semantic_parent
            if owner is not None and owner.kind in template_kinds:
                templated = True
        if templated:
            return
        saved = list(chain_function)
        if kind in function_kinds or kind in (K.FIELD_DECL, K.VAR_DECL):
            declare(cursor)
        if kind in function_kinds and cursor.is_definition():
            name = text.qualified(cursor)
            chain_function[0] = (name, len(list(cursor.get_arguments()))) \
                if name and kind not in (K.CONSTRUCTOR, K.DESTRUCTOR) and \
                is_bool(cursor.result_type) else None
            chain_function[1] = key_of(cursor)
            if kind == K.CONSTRUCTOR:
                constructor_inits(cursor)
        elif kind == K.INIT_LIST_EXPR:
            for field, element in aggregate(cursor):
                key = key_of(field)
                if key:
                    record_write(key, element, cursor)
        elif kind == K.RETURN_STMT and chain_function[1]:
            values_of = [c for c in cursor.get_children() if c.kind.is_expression()]
            if values_of:
                record_write(chain_function[1], values_of[0], cursor)
        elif kind == K.BINARY_OPERATOR and binary(cursor) == "Assign":
            children = list(cursor.get_children())
            if len(children) == 2:
                left = peel(children[0])
                if left.kind in (K.DECL_REF_EXPR, K.MEMBER_REF_EXPR):
                    key = key_of(left.referenced)
                    if key:
                        record_write(key, children[1], cursor)
        elif kind == K.CALL_EXPR:
            callee, _name = callee_of(cursor)
            key = key_of(callee) if callee is not None else None
            if key and chain:
                full = chain + [cursor]
                classify_read(full, len(full) - 1, key, cursor)
            if callee is not None:
                params = list(callee.get_arguments())
                for i, argument in enumerate(cursor.get_arguments()):
                    if i < len(params) and is_byte(params[i].type) and \
                            params[i].type.get_canonical().kind not in (T.LVALUEREFERENCE,):
                        record_write(f"P:{function_usr(callee)}#{i}", argument, cursor)
        elif kind in (K.DECL_REF_EXPR, K.MEMBER_REF_EXPR) and chain and \
                cursor.referenced is not None and cursor.referenced.kind not in function_kinds:
            key = key_of(cursor.referenced)
            if key:
                full = chain + [cursor]
                classify_read(full, len(full) - 1, key, cursor)
        if kind not in (K.TEMPLATE_REF, K.TYPE_REF):
            inner = chain + [cursor]
            for child in cursor.get_children():
                visit(child, inner, templated)
        chain_function[:] = saved

    try:
        for top in unit.cursor.get_children():
            if top.location.file is None or text.relative(top.location.file.name) is None:
                continue
            visit(top, [], False)
    finally:
        sys.setrecursionlimit(limit)
    return {"errors": len(errors), "first_errors": errors[:5],
            "nodes": sorted(nodes.values(), key=lambda n: (n["file"], n["line"], n["key"])),
            "events": {key: sorted(rows, key=lambda r: (r["file"], r["offset"], r["kind"]))
                       for key, rows in sorted(events.items())}}


def _names(root: Path) -> frozenset:
    return frozenset({f"bool-candidates-{VERSION}"})


TOOL = bl.Tool("bool-candidates", "homm3.cleanliness.bool_candidates", CACHE, VERSION, _names)


# --------------------------------------------------------------------------
# Report

def load(root: Path, images=None) -> tuple[dict, dict]:
    """(nodes, events) merged over the cached units; each node carries the
    images that see it."""
    nodes: dict = {}
    events: dict = defaultdict(list)
    seen: dict = defaultdict(set)
    for image, _unit, data in bl.cached_units(root, CACHE, images):
        for node in data.get("nodes", []):
            row = nodes.setdefault(node["key"], dict(node, images=set(), spans=[]))
            row["images"].add(image)
            for span in node["spans"]:
                if span not in row["spans"]:
                    row["spans"].append(span)
        for key, rows in data.get("events", {}).items():
            for row in rows:
                mark = (row["file"], row["offset"], row["kind"], row["role"],
                        row.get("other"))
                if mark not in seen[key]:
                    seen[key].add(mark)
                    events[key].append(row)
    return nodes, dict(events)


def codeview_types(root: Path, nodes: dict) -> dict:
    """{node key: Dreamcast CodeView shape} for members and locals (game)."""
    from homm3.cleanliness import native_types as nt
    index = nt.native_index(root)
    member_aliases = nt._member_aliases(root)
    out = {}
    for key, node in nodes.items():
        if "game" not in node["images"]:
            continue
        if node["kind"] == "field" or (node["kind"] == "global" and node.get("owner")):
            table = index["members"].get(node["owner"], {})
            shape = nt._lookup(table, node["member"], member_aliases.get(node["owner"]))
        elif node["kind"] == "local":
            shape = nt._lookup(index["locals"].get(node["function"] or "", {}), node["member"])
        else:
            continue
        if shape is not None:
            out[key] = shape
    return out


def load_reviews(path: Path) -> dict:
    """{declaration name: reason} config/reviews/bool-candidates.tsv keeps as
    a byte: a measured retail disagreement."""
    if not path.is_file():
        return {}
    kept = {}
    for line in path.read_text(encoding="utf-8").splitlines():
        if not line.strip() or line.startswith("#") or line.startswith("name\t"):
            continue
        fields = line.split("\t")
        if len(fields) >= 2:
            kept[fields[0]] = fields[1]
    return kept


def classify(root: Path, images=None):
    nodes, events = load(root, images)
    kept = load_reviews(root / REVIEWS)
    bools, bytes_, data = native_positions(bl.natives(root))
    cv = codeview_types(root, nodes)
    counters = {}
    for key, node in nodes.items():
        reason = counter_evidence(node, bytes_, data, cv, bools)
        if node["name"] in kept:
            reason = f"reviewed byte: {kept[node['name']]}"
        if reason:
            counters[key] = reason
    return nodes, events, evaluate(nodes, events, bools, counters), cv


def _where(event: dict) -> str:
    return f"{event['file']}:{event['line']}"


def _event_text(event: dict) -> str:
    detail = {k: v for k, v in event.items()
              if k not in ("role", "kind", "file", "line", "offset")}
    extra = ",".join(f"{k}={v}" for k, v in detail.items())
    return f"{event['kind']}({extra})@{_where(event)}" if extra else \
        f"{event['kind']}@{_where(event)}"


def describe(node: dict, row: dict, cv: dict) -> str:
    images = ",".join(sorted(node["images"]))
    native = cv.get(node["key"])
    head = (f"{node['file']}:{node['line']}: {row['tier']}: {node['kind']} {node['name']} "
            f"`{node['type']}` [{images}] writes={row['writes']} reads={row['reads']}")
    if native is not None:
        head += f" cv={native['base']}"
    parts = [head]
    for proof in row["proofs"][:3]:
        parts.append(f"    proof: {_event_text(proof)}")
    for blocker in row["blockers"][:4]:
        parts.append(f"    conflict: {_event_text(blocker)}")
    if row["counter"]:
        parts.append(f"    native: {row['counter']}")
    return "\n".join(parts)


def units_using(root: Path, keys: set[str], images=None) -> dict:
    """{image: unit stems} whose scan declares one of the keys in a source
    file or sees a write or use of one."""
    out = defaultdict(set)
    for image, unit, data in bl.cached_units(root, CACHE, images):
        if any(key in keys for key in data.get("events", {})) or any(
                node["key"] in keys and not node["file"].endswith(".h")
                for node in data.get("nodes", [])):
            out[image].add(unit)
    return dict(out)


def fix_edits(nodes: dict, selected: set[str]) -> tuple[list, list[str]]:
    """(edits, problems) retyping the selected nodes' type spans."""
    owners = defaultdict(set)
    statements = defaultdict(set)                     # declarators sharing one type
    for key, node in nodes.items():
        for span in node["spans"]:
            owners[tuple(span[:3])].add(key)
        if node.get("kind") in ("field", "local", "global"):
            statements[(node["file"], node["line"])].add(key)
    edits, problems = [], []
    for key in sorted(selected):
        node = nodes[key]
        others = statements.get((node["file"], node["line"]), set()) - selected
        if node.get("kind") in ("field", "local", "global") and others:
            problems.append(f"{node['file']}:{node['line']}: {node['name']}: declared with "
                            f"{', '.join(nodes[o]['name'] for o in sorted(others))}; "
                            f"edit by hand")
            continue
        if not node["spans"]:
            problems.append(f"{node['file']}:{node['line']}: {node['name']}: no type span")
        for path, start, end, written in node["spans"]:
            others = owners[(path, start, end)] - selected
            if others:
                problems.append(f"{path}: {node['name']}: declaration shared with "
                                f"{', '.join(nodes[o]['name'] for o in sorted(others))}; "
                                f"edit by hand")
                continue
            edits.append((path, start, end, written, bl.type_rewrite(written)))
    return sorted(set(edits), key=lambda e: (e[0], e[1])), problems


_TRAILING = re.compile(r"^(.*?\S)(\s{2,})(//.*)$")


def keep_comment_column(old: str, new: str) -> str:
    """`new` with its trailing `//` comment moved back to `old`'s column
    when `old` aligned it (a wider gap than two spaces): a shorter type
    leaves the aligned comment where it was."""
    before, after = _TRAILING.match(old), _TRAILING.match(new)
    if not before or not after or len(before.group(2)) <= 2:
        return new
    column = len(before.group(1)) + len(before.group(2))
    code = after.group(1)
    if len(code) + 2 > column:
        return new
    return code + " " * (column - len(code)) + after.group(3)


def keep_continuations(old: list[str], new: list[str], number: int) -> None:
    """Re-indent, in place, the lines continuing an open parenthesis of
    edited line `number` that were aligned one past it in `old`: a shorter
    return type moves the parenthesis left."""
    before, after = old[number].find("("), new[number].find("(")
    if before < 0 or after < 0 or before == after:
        return
    depth = old[number].count("(") - old[number].count(")")
    following = number + 1
    while depth > 0 and following < len(new):
        line = new[following]
        indent = len(line) - len(line.lstrip(" "))
        if indent == before + 1 and line.strip():
            new[following] = " " * (after + 1) + line.lstrip(" ")
        depth += line.count("(") - line.count(")")
        following += 1


def realign(root: Path, edits: list, originals: dict) -> None:
    """Restore the comment column of every line an edit shortened, and the
    alignment of a parameter list continued under its parenthesis."""
    lines = defaultdict(set)
    for path, start, _end, _old, _new in edits:
        lines[path].add(originals[path][:start].count(b"\n"))
    for path, numbers in lines.items():
        old = originals[path].decode("latin-1").split("\n")
        text = (root / path).read_bytes().decode("latin-1").split("\n")
        if len(old) != len(text):
            continue
        for number in sorted(numbers):
            text[number] = keep_comment_column(old[number], text[number])
            keep_continuations(old, text, number)
        (root / path).write_bytes("\n".join(text).encode("latin-1"))


def main(argv=None) -> int:
    from homm3.core import common
    ap = argparse.ArgumentParser(prog="homm3 bool-candidates",
                                 description=__doc__.split("\n\n")[0])
    ap.add_argument("--images", type=lambda s: s.split(","), default=None)
    ap.add_argument("--tier", choices=TIERS + ("proof-conflict", "unused", "excluded"),
                    action="append")
    ap.add_argument("--name", action="append", default=[],
                    help="only declarations whose name contains this text")
    ap.add_argument("--kind", choices=("field", "global", "local", "param", "return"),
                    action="append")
    ap.add_argument("--json", action="store_true")
    ap.add_argument("--units-of", action="store_true",
                    help="print, per image, the units that declare or use the selection "
                         "(the units to build after a fix)")
    ap.add_argument("--fix", action="store_true",
                    help="retype the selected tier (proof or strong) and respell literals")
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
    nodes, events, results, cv = classify(root, args.images)
    tiers = args.tier or list(TIERS) + ["proof-conflict"]
    chosen = [k for k, r in results.items() if r["tier"] in tiers
              and (not args.name or any(n in nodes[k]["name"] for n in args.name))
              and (not args.kind or nodes[k]["kind"] in args.kind)]
    chosen.sort(key=lambda k: (results[k]["tier"], nodes[k]["file"], nodes[k]["line"]))
    if args.fix:
        if not args.tier or set(args.tier) - set(TIERS):
            sys.exit("--fix needs --tier proof or --tier strong")
        selected = set(chosen)
        while True:                                   # a virtual's family moves together
            more = {e["other"] for key in selected for e in events.get(key, [])
                    if e["kind"] == "override" and e["other"] in nodes} - selected
            if not more:
                break
            selected |= more
        edits, problems = fix_edits(nodes, selected)
        originals = {path: (root / path).read_bytes() for path in {e[0] for e in edits}}
        applied, more = bl.apply_edits(root, edits)
        realign(root, edits, originals)
        for problem in problems + more:
            print(f"[bool-candidates] {problem}", file=sys.stderr)
        print(f"[bool-candidates] retyped {applied} declaration spelling(s)")
        if applied:
            bl.extract(root, args.jobs, args.images, args.units)
            sites = bl.report(root, args.images, ["literal"], quiet=True)[3]
            changed, more = bl.respell_sites(root, sites)
            for problem in more:
                print(f"[bool-candidates] {problem}", file=sys.stderr)
            print(f"[bool-candidates] respelled {changed} literal(s)")
        return 0
    if args.units_of:
        for image, units in sorted(units_using(root, set(chosen), args.images).items()):
            print(f"{image}: {' '.join(sorted(units))}")
        return 0
    if args.json:
        print(json.dumps([dict(nodes[k], images=sorted(nodes[k]["images"]),
                               **{"tier": results[k]["tier"], "proofs": results[k]["proofs"],
                                  "blockers": results[k]["blockers"],
                                  "writes": results[k]["writes"],
                                  "reads": results[k]["reads"],
                                  "events": events.get(k, [])})
                          for k in chosen], indent=1, default=sorted))
    else:
        for key in chosen:
            print(describe(nodes[key], results[key], cv))
    counts = defaultdict(lambda: defaultdict(int))
    for key, row in results.items():
        for image in nodes[key]["images"]:
            counts[row["tier"] or "rejected"][image] += 1
    print("bool candidates (per image): " + "; ".join(
        f"{tier} " + ",".join(f"{image}={n}" for image, n in sorted(per.items()))
        for tier, per in sorted(counts.items())), file=sys.stderr)
    return 0


if __name__ == "__main__":
    sys.exit(main())

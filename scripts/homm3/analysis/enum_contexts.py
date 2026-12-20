"""Type-resolved use contexts for the enum census (libclang).

The census's own scan (``homm3.analysis.enum_census``) is lexical: it names
a context by the last identifier of the other operand, so ``m_flags`` of one
class is every variable called ``m_flags``. This module parses every unit of
every image with libclang, function bodies included, and names a context by
the *declaration* the enumerator meets:

  F:<usr>        a field or a global (``TSpellTraits::m_flags``)
  L:<usr>        a local variable that stands for nothing else
  P:<usr>#N      parameter N of a function (declaration and definition agree)
  R:<usr>        a function's return value

Each reference carries a *role*, how the value met that declaration:

  switch   a ``case`` label of a switch over it
  cmp      tested for equality with it
  limit    ordered against it (``<``, ``>=`` ...)
  store    assigned or or-ed into it, or its initializer
  mask     ``it & VALUE``
  arg      passed as that parameter (also a default argument)
  return   returned from that function
  index    subscript of that array
  bound    ordered against, or stored into, a local that subscripts that
           array inside the same loop or ``if`` statement
  extent   the declared length of that array
  init     a brace initializer: the struct field of that column, else the
           table variable
  arith    added to, subtracted from or scaled with it
  alias    used to define another enumerator, with no destination key
  other    none of the above; no declaration

``index``, ``bound`` and ``extent`` name a dimension of an array. The first
subscript's key ends in ``[]``, the second's in ``[][]`` and so on.
``arith`` relates two quantities without making them one
(the key ends in ``+``). Every other role names the quantity itself, so two
enums that meet one key under those roles feed the same field, parameter or
return value.

A local variable takes the identity of the first field, global, parameter
or call result it is initialized or assigned from, until it is assigned
from a different one; such references are marked ``via`` the local. A
local that stands only for itself is a context for equality tests, stores
and switches; an ordering test against it (a loop counter's bound) names
no quantity. Parameters and results of functions declared outside the
project (the C library, MFC) are transports and name none either.

The value map also records integral local constants and object macros.
Their references stay separate from the block census, whose file-scope
constant keys cannot distinguish same-named locals.

Parsing uses each unit's manifest profile (``core.compiler_profile``) and
the VC6 header mirror. clang is a name oracle here, as everywhere in this
project: nothing is compiled, and a unit clang reads with errors still
contributes what it could parse (the error count is kept in the facts).

Facts are cached per unit in ignored ``build/gen/enums/resolved/<image>/``
and keyed by the unit's source, its quoted-include closure and its
arguments. ``homm3 enums --resolve`` refreshes them; the census reads them
when they exist and says when they are stale.
"""
from __future__ import annotations

from collections import defaultdict
from concurrent.futures import ProcessPoolExecutor
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys

FACTS_VERSION = 16
FACTS_DIR = "build/gen/enums/resolved"
#: Roles whose key is the array's index domain.
INDEX_ROLES = frozenset({"index", "bound", "extent"})
#: Roles under which the value *is* the declaration's quantity.
IDENTITY_ROLES = frozenset({"switch", "cmp", "limit", "store", "mask", "arg", "return",
                            "init"})
LITERAL_ROLES = IDENTITY_ROLES | INDEX_ROLES


def pair_key(role: str, key: str) -> str:
    """The key two feeders must share to be evidence of one domain."""
    if not key:
        return ""
    if role in INDEX_ROLES:
        return key + "[]"
    if role == "arith":
        return key + "+"
    return key


class Scanner:
    """Walks one translation unit and collects resolved references."""

    def __init__(self, ci, is_project_file, relative):
        from homm3.analysis.helper_search import _evaluator
        from homm3.core.clang import file_location
        self.evaluate = _evaluator(ci)
        self.file_location = file_location(ci)
        self.definitions = defaultdict(set)
        self.macros = {}
        self.expansions = {}
        self.ci = ci
        self.is_project_file = is_project_file
        self.relative = relative
        K = ci.CursorKind
        self.transparent = frozenset({
            K.UNEXPOSED_EXPR, K.PAREN_EXPR, K.CSTYLE_CAST_EXPR, K.CXX_STATIC_CAST_EXPR,
            K.CXX_FUNCTIONAL_CAST_EXPR, K.CXX_REINTERPRET_CAST_EXPR, K.CXX_CONST_CAST_EXPR})
        self.functions = frozenset({
            K.FUNCTION_DECL, K.CXX_METHOD, K.CONSTRUCTOR, K.DESTRUCTOR,
            K.FUNCTION_TEMPLATE, K.CONVERSION_FUNCTION})
        self.scopes = frozenset({
            K.CLASS_DECL, K.STRUCT_DECL, K.UNION_DECL, K.CLASS_TEMPLATE, K.NAMESPACE,
            K.ENUM_DECL, K.CLASS_TEMPLATE_PARTIAL_SPECIALIZATION})
        B = ci.BinaryOperator
        self.equality = frozenset({B.EQ, B.NE})
        self.ordering = frozenset({B.LT, B.GT, B.LE, B.GE})
        K_ = ci.CursorKind
        self.guards = frozenset({K_.FOR_STMT, K_.WHILE_STMT, K_.DO_STMT, K_.IF_STMT})
        self.assign = frozenset({B.Assign, B.AndAssign, B.XorAssign, B.OrAssign})
        self.joining = frozenset({B.Or, B.Xor})
        self.arithmetic = frozenset({
            B.Add, B.Sub, B.Mul, B.Div, B.Rem, B.Shl, B.Shr, B.AddAssign, B.SubAssign,
            B.MulAssign, B.DivAssign, B.RemAssign, B.ShlAssign, B.ShrAssign})
        T = ci.TypeKind
        self.arrays = frozenset({T.CONSTANTARRAY, T.INCOMPLETEARRAY, T.VARIABLEARRAY,
                                 T.DEPENDENTSIZEDARRAY})
        self.integral = frozenset({
            T.BOOL, T.CHAR_U, T.UCHAR, T.USHORT, T.UINT, T.ULONG, T.ULONGLONG, T.CHAR_S,
            T.SCHAR, T.WCHAR, T.SHORT, T.INT, T.LONG, T.LONGLONG, T.ENUM})
        self.displays: dict = {}       # key -> display
        self.refs: list = []
        self.literals: list = []
        self.aliases: dict = {}        # local usr -> (value key, array key) or None when mixed
        self.subscripts: dict = defaultdict(list)   # local key -> [(array key, file, offset)]
        self._local_refs: list = []    # (ref, file, start offset, end offset)
        self._limit_keys: dict = {}
        self._local_literals: list = []

    # -- names ---------------------------------------------------------

    def qualified(self, cursor) -> str:
        parts = [cursor.spelling or "<anonymous>"]
        node = cursor.semantic_parent
        while node is not None and node.kind != self.ci.CursorKind.TRANSLATION_UNIT:
            if node.kind in self.scopes or node.kind in self.functions:
                if node.spelling and not node.is_anonymous():
                    parts.append(node.spelling)
            node = node.semantic_parent
        return "::".join(reversed(parts))

    def _note(self, key, display):
        self.displays.setdefault(key, display)
        return key

    def declaration(self, decl, follow_alias=True):
        """(key, via-local name) of a field, variable or parameter."""
        K = self.ci.CursorKind
        kind = decl.kind
        if kind == K.FIELD_DECL:
            return self._note("F:" + decl.get_usr(), self.qualified(decl)), ""
        if kind == K.PARM_DECL:
            function = decl.semantic_parent
            if function is None or function.kind not in self.functions:
                return "", ""
            for number, parameter in enumerate(function.get_arguments()):
                if parameter == decl:
                    return self.parameter(function, number), ""
            return "", ""
        if kind == K.VAR_DECL:
            parent = decl.semantic_parent
            usr = decl.get_usr()
            if parent is not None and parent.kind in self.functions and not _is_static(decl):
                if follow_alias and self.aliases.get(usr):
                    return self.aliases[usr][0], decl.spelling
                return self._note("L:" + usr, self.qualified(decl)), ""
            return self._note("F:" + usr, self.qualified(decl)), ""
        return "", ""

    def parameter(self, function, number) -> str:
        """Parameter `number` of a function, named as its first declaration
        names it (a definition may spell it differently)."""
        key = f"P:{function.get_usr()}#{number}"
        if key not in self.displays:
            name = _parameter_name(function.canonical, number) or _parameter_name(function, number)
            self.displays[key] = (f"{self.qualified(function)}"
                                  f"(#{number}{' ' + name if name else ''})")
        return key

    def result(self, function) -> str:
        return self._note("R:" + function.get_usr(), self.qualified(function) + "()")

    # -- expressions ---------------------------------------------------

    def identity(self, expr, depth=0):
        """(key, via) of the declaration an expression reads or writes."""
        K = self.ci.CursorKind
        while depth < 40:
            depth += 1
            kind = expr.kind
            if kind in self.transparent or kind == K.UNARY_OPERATOR:
                children = list(expr.get_children())
                if not children:
                    return "", ""
                expr = children[-1]
            elif kind == K.MEMBER_REF_EXPR:
                ref = expr.referenced
                if ref is None or ref.kind != K.FIELD_DECL:
                    return "", ""
                return self.declaration(ref)
            elif kind == K.DECL_REF_EXPR:
                ref = expr.referenced
                if ref is None:
                    return "", ""
                return self.declaration(ref)
            elif kind == K.CALL_EXPR:
                ref = expr.referenced
                if ref is None or ref.kind not in self.functions or ref.kind == K.CONSTRUCTOR:
                    return "", ""
                if not self._ours(ref):
                    return "", ""
                if ref.spelling in ("operator[]", "operator*", "operator->"):
                    arguments = list(expr.get_arguments())
                    if not arguments:
                        return "", ""
                    expr = arguments[0]
                    continue
                return self.result(ref), ""
            elif kind == K.ARRAY_SUBSCRIPT_EXPR:
                children = list(expr.get_children())
                if not children:
                    return "", ""
                expr = children[0]
            elif kind in (K.BINARY_OPERATOR, K.COMPOUND_ASSIGNMENT_OPERATOR):
                if expr.binary_operator in self.arithmetic:
                    return "", ""  # field + 1 == N does not compare field with N
                for child in expr.get_children():
                    found = self.identity(child, depth)
                    if found[0]:
                        return found
                return "", ""
            else:
                return "", ""
        return "", ""

    def _dimension(self, key, depth):
        # pair_key appends the brackets for the subscript being examined.
        if not key or depth <= 0:
            return key
        suffix = "[]" * depth
        return self._note(key + suffix, self.displays[key] + suffix)

    def _array_identity(self, expr):
        """Which dimension does the next subscript select? A value read
        from a[i][j] still belongs to a, regardless of the index keys."""
        K = self.ci.CursorKind
        depth = 0
        while True:
            if expr.kind == K.ARRAY_SUBSCRIPT_EXPR:
                depth += 1
                expr = next(expr.get_children(), None)
                if expr is None:
                    return "", ""
            elif expr.kind in self.transparent or expr.kind == K.UNARY_OPERATOR:
                if expr.kind == K.UNARY_OPERATOR:
                    token = next(expr.get_tokens(), None)
                    # Both a[i] and &a[i][0] point into the same row.
                    if token and token.spelling == "&":
                        depth -= 1
                    elif token and token.spelling == "*":
                        depth += 1
                inner = list(expr.get_children())
                if not inner:
                    return "", ""
                expr = inner[-1]
            else:
                break
        key, via = self.identity(expr)
        if via and expr.kind == K.DECL_REF_EXPR:
            key = self.aliases[expr.referenced.get_usr()][1]
        return self._dimension(key, depth), via

    def _extent(self, decl, children, index, key):
        """Identify the dimension of a bound in a declarator. libclang
        visits bounds from the innermost out, even for a macro spelling
        all the brackets at one location. An omitted first bound has no
        child. Stop at a typedef, whose own bounds are declared elsewhere."""
        T = self.ci.TypeKind
        t = decl.type
        axes = []
        while t.kind in self.arrays or t.kind in (T.POINTER, T.LVALUEREFERENCE):
            if t.kind in self.arrays:
                axes.append(t.kind)
                t = t.get_array_element_type()
            else:
                if t.kind == T.POINTER:
                    axes.append(T.POINTER)
                t = t.get_pointee()
        if not axes:
            return ""
        bounds = [n for n, kind in enumerate(axes)
                  if kind in self.arrays and kind != T.INCOMPLETEARRAY]
        previous = sum(c.kind.is_expression() and c.location.offset >= decl.location.offset
                       for c in children[:index])
        if previous >= len(bounds):
            return ""  # e.g. a parameter's default argument
        return self._dimension(key, bounds[-1 - previous])

    def _ours(self, decl) -> bool:
        """Whether a function is declared in a project file."""
        location = decl.location.file
        return location is not None and self.is_project_file(location.name)

    def _function_of(self, frames):
        for cursor, _, _ in reversed(frames):
            if cursor.kind in self.functions:
                return cursor
        return None

    def context(self, frames):
        """(role, key, via) for the value whose ancestors are `frames`:
        (cursor, children, index of the child on the path), root first."""
        K = self.ci.CursorKind
        B = self.ci.BinaryOperator
        through_list = False
        at = len(frames) - 1
        while at >= 0:
            parent, children, index = frames[at]
            kind = parent.kind
            if kind in self.transparent or kind == K.UNARY_OPERATOR:
                at -= 1
                continue
            if kind == K.CONDITIONAL_OPERATOR:
                if index == 0:
                    return "other", "", ""
                at -= 1
                continue
            if kind in (K.BINARY_OPERATOR, K.COMPOUND_ASSIGNMENT_OPERATOR):
                operator = parent.binary_operator
                other = children[1 - index] if len(children) == 2 else None
                if other is None:
                    return "other", "", ""
                if operator in self.equality:
                    key, via = self.identity(other)
                    return ("cmp", key, via) if key else ("other", "", "")
                if operator in self.ordering:
                    key, via = self.identity(other)
                    return ("limit", key, via) if key else ("other", "", "")
                if operator in self.assign:
                    if index != 1:
                        return "other", "", ""
                    key, via = self.identity(other)
                    return ("store", key, via) if key else ("other", "", "")
                if operator == B.And:
                    key, via = self.identity(other)
                    if key:
                        return "mask", key, via
                    at -= 1
                    continue
                if operator in self.joining:
                    at -= 1
                    continue
                if operator in self.arithmetic:
                    key, via = self.identity(other)
                    # In dialog[eVCNone + 1] neither operand alone is
                    # an index, even when both operands are constants.
                    return ("arith", key, via) if key else ("other", "", "")
                return "other", "", ""
            if kind == K.CASE_STMT:
                if index != 0:
                    return "other", "", ""
                for cursor, kids, _ in reversed(frames[:at]):
                    if cursor.kind == K.SWITCH_STMT:
                        for kid in kids[:-1]:
                            if kid.kind.is_expression():
                                key, via = self.identity(kid)
                                return ("switch", key, via) if key else ("other", "", "")
                        break
                return "other", "", ""
            if kind == K.CALL_EXPR:
                callee = parent.referenced
                if callee is None or callee.kind not in self.functions or not self._ours(callee):
                    return "other", "", ""
                number = _argument_index(parent, children[index])
                if number is not None:
                    return "arg", self.parameter(callee, number), ""
                return "other", "", ""
            if kind == K.RETURN_STMT:
                function = self._function_of(frames[:at])
                return ("return", self.result(function), "") if function else ("other", "", "")
            if kind == K.ARRAY_SUBSCRIPT_EXPR:
                if index != 1:
                    return "other", "", ""
                key, via = self._array_identity(children[0])
                return ("index", key, via) if key else ("other", "", "")
            if kind == K.INIT_LIST_EXPR:
                record = parent.type.get_canonical()
                if record.kind == self.ci.TypeKind.RECORD:
                    fields = list(record.get_fields())
                    if index < len(fields):
                        return "init", self.declaration(fields[index])[0], ""
                through_list = True
                at -= 1
                continue
            if kind in (K.VAR_DECL, K.FIELD_DECL, K.PARM_DECL):
                # In Bits<N> flags[M], N belongs to the element type.
                # An inherited default argument can precede this entire
                # declaration or live in a different file.
                if parent.extent.start <= children[index].location < parent.location:
                    return "other", "", ""
                key, _ = self.declaration(parent, follow_alias=False)
                if through_list:
                    return "init", key, ""
                extent = self._extent(parent, children, index, key)
                if extent:
                    return "extent", extent, ""
                if kind == K.VAR_DECL:
                    return "store", key, ""
                if kind == K.PARM_DECL and key:
                    return "arg", key, ""
                return "other", "", ""
            if kind == K.CONSTRUCTOR:
                if index and children[index - 1].kind == K.MEMBER_REF:
                    field = children[index - 1].referenced
                    if field is not None and field.kind == K.FIELD_DECL:
                        return "store", self.declaration(field)[0], ""
                return "other", "", ""
            if kind == K.ENUM_CONSTANT_DECL:
                return "alias", "", ""     # visible in the value map only
            return "other", "", ""
        return "other", "", ""

    # -- the walk ------------------------------------------------------

    def _place(self, cursor):
        loc = cursor.location
        if loc.file is None:
            return None
        name = loc.file.name
        if (name, loc.offset) in self.expansions:
            path, _, line, column = self.file_location(loc)
            if path:
                return self.relative(path), line, column
        return self.relative(name), loc.line, loc.column

    def _record(self, target, cursor, frames, macro_value=None):
        place = self._place(cursor)
        if place is None or place[0] is None:
            return
        role, key, via = self.context(frames)
        if not role:
            return
        function = self._function_of(frames)
        ref = [*target[:4], *place, role, key, via,
               self.qualified(function) if function else "", target[4], macro_value]
        if key.startswith("L:") and role in ("limit", "store"):
            self._local_refs.append((ref, *self._guard(frames)))
            if role == "limit":
                self._limit_keys[id(ref)] = key
                ref[8] = ""                     # a counter's bound names no quantity
        self.refs.append(ref)

    def _definition(self, cursor, kind, value, scope):
        place = self._place(cursor)
        if place and place[0]:
            path, line, col = place
            target = (kind, path, line, cursor.spelling, col, scope)
            if value is not None:
                self.definitions[target].add(value)
            return target

    def _constant(self, cursor):
        if not self._integral_const(cursor):
            return
        value = self.evaluate(cursor)
        if value is not None:
            scope = self.qualified(cursor).rpartition("::")[0]
            self._definition(cursor, "const", value, scope)

    def _macro(self, cursor):
        tokens = [t for t in cursor.get_tokens() if t.kind != self.ci.TokenKind.COMMENT]
        if len(tokens) < 2:
            return
        first = tokens[1]
        if first.spelling == "(" and first.extent.start.offset == tokens[0].extent.end.offset:
            return  # function-like
        # A macro such as "#define PAIR 3, 5" supplies two arguments.
        # Neither has the value of the whole macro. Keep commas in calls.
        depth = 0
        for token in tokens[1:]:
            if token.spelling in ("(", "[", "{"):
                depth += 1
            elif token.spelling in (")", "]", "}"):
                depth -= 1
            elif token.spelling == "," and not depth:
                return
        # Record plain integer macros even when the unit never expands them.
        # At a use Clang can also evaluate expressions and aliases.
        number = _parse_literal(first.spelling) if len(tokens) == 2 else None
        target = self._definition(cursor, "define", number, "")
        if target:
            self.macros[cursor] = target

    def probe_macros(self, source, arguments, raw):
        """Ask Clang about unused object macros, including compound expressions.

        Probe each definition's own body so a later #undef or redefinition
        cannot substitute another macro with the same spelling. A type,
        string or floating-point expression has no integral enum value.
        """
        from homm3.core.clang import parse_source

        probes = {}
        for macro, target in self.macros.items():
            if self.definitions[target]:
                continue
            body = [t.spelling for t in macro.get_tokens() if t.kind != self.ci.TokenKind.COMMENT][1:]
            if any(t in ("#", "##", "{", "}", ";") or '"' in t for t in body):
                continue
            name = f"__homm3_macro_{len(probes)}"
            probes[name] = target, f"enum {{ {name} = ({' '.join(body)}) }};\n"
        if not probes:
            return
        data = (raw if raw is not None else source.read_bytes()) + b"\n"
        start = data.count(b"\n") + 1
        data += "".join(expr for _, expr in probes.values()).encode()
        ci = self.ci
        unit = parse_source(ci.Index.create(), source, list(arguments),
                            unsaved_files=[(str(source), data)])
        bad = {d.location.line for d in unit.diagnostics if d.severity >= ci.Diagnostic.Error}
        for decl in unit.cursor.get_children():
            if decl.kind != ci.CursorKind.ENUM_DECL or decl.location.line < start:
                continue
            if decl.location.line in bad:
                continue
            for item in decl.get_children():
                if item.kind == ci.CursorKind.ENUM_CONSTANT_DECL and item.spelling in probes:
                    self.definitions[probes[item.spelling][0]].add(item.enum_value)

    def _expanded_macro(self, cursor):
        loc = cursor.location
        if not loc.file:
            return None
        macro = self.expansions.get((loc.file.name, loc.offset))
        if not macro:
            return None
        end = cursor.extent.end
        if not macro[0] or end.offset != macro[1]:
            # MAKEINTRESOURCE(MENU) collapses the inner expansion's range
            # onto MAKEINTRESOURCE. Both physical endpoints must identify
            # MENU itself. WRAP(MENU + 1) must still visit both operands.
            if end.offset != loc.offset:
                return None
            key = self.file_location(loc)[:2]
            macro = self.expansions.get(key)
            if not macro or not macro[0] or self.file_location(end)[:2] != key:
                return None
        return macro[0]

    def _expansion(self, cursor, frames):
        target = self._expanded_macro(cursor)
        if not target:
            return False
        # Clang gives each argument of Point(-1, -1, -1) the expansion
        # location of the whole object. When the outer expression has
        # no integer value, do not retry with its individual operands.
        for parent, _, _ in reversed(frames):
            if parent.kind != self.ci.CursorKind.UNEXPOSED_EXPR:
                if self._expanded_macro(parent) == target:
                    return False
                break
        value = self.evaluate(cursor)
        if value is None:
            return False
        # #define ALIAS OTHER can expand to different values on either
        # side of a redefinition of OTHER in the same translation unit.
        self.definitions[target].add(value)
        self._record(target, cursor, frames, macro_value=value)
        return True

    def _guard(self, frames):
        """(file, start, end) of the innermost loop or `if` around a value."""
        for cursor, _, _ in reversed(frames):
            if cursor.kind in self.guards:
                extent = cursor.extent
                name = extent.start.file.name if extent.start.file else ""
                return name, extent.start.offset, extent.end.offset
        return "", 0, 0

    def _literal(self, cursor, frames):
        role, key, via = self.context(frames)
        if role not in LITERAL_ROLES or not key:
            return
        if key.startswith("L:") and role != "limit":
            return
        place = self._place(cursor)
        if place is None or place[0] is None:
            return
        token = next(cursor.get_tokens(), None)
        if token is None:
            return
        loc = token.location
        if (not loc.file or
                (self.relative(loc.file.name), loc.line, loc.column) != place):
            return  # macro spelling, not a literal at this source column
        value = _parse_literal(token.spelling)
        if value is None:
            return
        parent = frames[-1][0]
        if parent.kind == self.ci.CursorKind.UNARY_OPERATOR:
            sign = next(parent.get_tokens(), None)
            if sign is not None and sign.spelling == "-":
                value = -value
        if key.startswith("L:"):
            self._local_literals.append(([value, *place, role, key, via], *self._guard(frames)))
        else:
            self.literals.append([value, *place, role, key, via])

    def _assignment(self, cursor, children):
        """A local takes the identity of what it is first assigned from."""
        K = self.ci.CursorKind
        if cursor.kind == K.VAR_DECL:
            parent = cursor.semantic_parent
            if (parent is None or parent.kind not in self.functions or _is_static(cursor)
                    or not children or not children[-1].kind.is_expression()
                    or cursor.type.kind in self.arrays):
                return
            target, source = cursor, children[-1]
        elif (cursor.kind == K.BINARY_OPERATOR and len(children) == 2
              and cursor.binary_operator == self.ci.BinaryOperator.Assign):
            left = children[0]
            while left.kind in self.transparent:
                inner = list(left.get_children())
                if not inner:
                    return
                left = inner[-1]
            if left.kind != K.DECL_REF_EXPR or left.referenced is None:
                return
            target, source = left.referenced, children[1]
            parent = target.semantic_parent
            if (target.kind != K.VAR_DECL or parent is None
                    or parent.kind not in self.functions or _is_static(target)):
                return
        else:
            return
        key, _ = self.identity(source)
        if not key or key.startswith("L:"):
            return
        T = self.ci.TypeKind
        array = key
        if target.type.kind in (T.POINTER, T.LVALUEREFERENCE):
            array, _ = self._array_identity(source)
        alias = key, array
        usr = target.get_usr()
        if usr not in self.aliases:
            self.aliases[usr] = alias
        elif self.aliases[usr] != alias:
            self.aliases[usr] = None           # reused for another quantity

    def _subscript(self, cursor, children):
        """Remember which arrays a plain local subscripts."""
        K = self.ci.CursorKind
        if len(children) != 2:
            return
        index = children[1]
        while index.kind in self.transparent:
            inner = list(index.get_children())
            if not inner:
                return
            index = inner[-1]
        if index.kind != K.DECL_REF_EXPR or index.referenced is None:
            return
        key, _ = self.declaration(index.referenced, follow_alias=False)
        if not key.startswith("L:"):
            return
        array, _ = self._array_identity(children[0])
        if array:
            start = cursor.extent.start
            self.subscripts[key].append((array, start.file.name if start.file else "",
                                         start.offset))

    def walk(self, cursor, frames):
        K = self.ci.CursorKind
        kind = cursor.kind
        if kind == K.MACRO_DEFINITION:
            self._macro(cursor)
            return
        if kind == K.MACRO_INSTANTIATION:
            # A wrapper from an SDK header can contain a project macro.
            target = self.macros.get(cursor.referenced)
            loc = cursor.location
            self.expansions[loc.file.name, loc.offset] = target, cursor.extent.end.offset
            return
        if self.expansions and frames and kind != K.UNEXPOSED_EXPR and kind.is_expression():
            if self._expansion(cursor, frames):
                return
        if kind == K.VAR_DECL:
            self._constant(cursor)
        if kind == K.DECL_REF_EXPR:
            ref = cursor.referenced
            if ref is not None and frames:
                if ref.kind == K.ENUM_CONSTANT_DECL:
                    self._target("enum", ref, cursor, frames)
                elif ref.kind == K.VAR_DECL and self._integral_const(ref):
                    local = ref.semantic_parent.kind in self.functions
                    self._target("local" if local else "const", ref.get_definition() or ref,
                                 cursor, frames)
        elif kind == K.INTEGER_LITERAL:
            if frames:
                self._literal(cursor, frames)
            return
        children = list(cursor.get_children())
        if kind == K.ENUM_DECL:
            members = [child for child in children if child.kind == K.ENUM_CONSTANT_DECL]
            if members:
                scope = self.qualified(cursor)
                if cursor.is_anonymous() or not cursor.spelling:
                    prefix = self.qualified(members[0]).rpartition("::")[0]
                    scope = (prefix + "::" if prefix else "") + f"<{members[0].spelling}>"
                for member in members:
                    self._definition(member, "enum", member.enum_value, scope)
        if kind in (K.VAR_DECL, K.BINARY_OPERATOR):
            self._assignment(cursor, children)
        elif kind == K.ARRAY_SUBSCRIPT_EXPR:
            self._subscript(cursor, children)
        for index, child in enumerate(children):
            frames.append((cursor, children, index))
            self.walk(child, frames)
            frames.pop()

    def _integral_const(self, decl) -> bool:
        declared = decl.type
        if not declared.is_const_qualified():
            return False
        if declared.get_canonical().kind not in self.integral:
            return False
        return decl.semantic_parent is not None

    def _target(self, what, decl, cursor, frames):
        # A declaration can itself be a macro argument. Use the same
        # token as _definition so the value map can join by column.
        place = self._place(decl)
        if place is None or place[0] is None:
            return
        path, line, column = place
        self._record([what, path, line, decl.spelling, column], cursor, frames)

    def scan(self, unit):
        """Walk every top-level declaration that lives in a project file."""
        for cursor in unit.cursor.get_children():
            location = cursor.location.file
            if location is None or not self.is_project_file(location.name):
                continue
            self.walk(cursor, [])
        self._bounds()

    def _bounds(self):
        """A value ordered against, or stored into, a subscripting local
        bounds the index domain of the arrays that local subscripts inside
        the same loop or `if` statement."""
        def arrays(key, name, start, end):
            found = []
            for array, where, offset in self.subscripts.get(key, ()):
                if where == name and start <= offset < end and array not in found:
                    found.append(array)
            return found[:6]

        for ref, name, start, end in self._local_refs:
            key = ref[8] or self._local_key(ref)
            local = self.displays.get(key, "").rsplit("::", 1)[-1]
            for array in arrays(key, name, start, end):
                self.refs.append([*ref[:7], "bound", array, local, *ref[10:]])
        for literal, name, start, end in self._local_literals:
            key = literal[5]
            local = self.displays.get(key, "").rsplit("::", 1)[-1]
            for array in arrays(key, name, start, end):
                self.literals.append([*literal[:4], "bound", array, local])

    def _local_key(self, ref):
        return self._limit_keys.get(id(ref), "")


def _is_static(decl) -> bool:
    try:
        return decl.storage_class.name == "STATIC"
    except Exception:
        return False


def _argument_index(call, child) -> int | None:
    # In a local initializer libclang can record different parents for the
    # same expression in get_children() and get_arguments(). Cursor equality
    # includes that parent. Macro arguments may also share an expansion
    # range, so require a unique match to the expression within this call.
    matches = []
    for number, argument in enumerate(call.get_arguments()):
        if argument == child:
            return number
        if (argument.hash == child.hash and argument.kind == child.kind
                and argument.extent == child.extent):
            matches.append(number)
    return matches[0] if len(matches) == 1 else None


def _parameter_name(function, number) -> str:
    for index, parameter in enumerate(function.get_arguments()):
        if index == number:
            return parameter.spelling
    return ""


def _parse_literal(text: str):
    text = text.rstrip("uUlL").replace("i64", "")
    try:
        if text[:2] in ("0x", "0X"):
            return int(text, 16)
        if len(text) > 1 and text[0] == "0" and text.isdigit():
            return int(text, 8)
        return int(text)
    except ValueError:
        return None


# --------------------------------------------------------------------------
# Units


def staged_headers(root: Path, image: str) -> dict:
    """Quoted headers the matching build puts beside an image's source."""
    from homm3 import manifest
    from homm3.analysis import enum_census
    from homm3.core import images, retail_source

    if not (root / images.path(retail_source.HEADER_TABLE, image)).is_file():
        return {}
    units = manifest.load(root / enum_census.UNITS[image])["unit"]
    presented = retail_source.presentations(root, units, image)
    result = {}
    for unit in units:
        source = unit["source"]
        if source.startswith("vendor/") or not (root / source).is_file():
            continue
        path = presented[unit["unit"]].source
        headers = retail_source.headers_beside(root, path, image)
        if headers:
            quoted = set(enum_census._INCLUDE.findall((root / source).read_text("latin-1")))
            result[source] = {name.rsplit("\\", 1)[-1]: header for name, header in headers
                              if name.rsplit("\\", 1)[-1] in quoted}
    return result


def _parse(ci, source, arguments, root, beside):
    from homm3.core.clang import parse_source, vc6_source

    def parse(data):
        overlay = [(str(source), data)] if data is not None else []
        return parse_source(ci.Index.create(), source, list(arguments), unsaved_files=overlay,
                            options=ci.TranslationUnit.PARSE_DETAILED_PROCESSING_RECORD)

    raw = None
    if beside:
        # Qualify just the staged include. Putting the whole directory
        # first would also shadow unrelated headers with the same basename.
        raw = source.read_bytes()
        for name, path in beside.items():
            pattern = rb'(?m)^([ \t]*#[ \t]*include[ \t]*")' + re.escape(name.encode()) + b'"'
            raw = re.sub(pattern, lambda m: m[1] + os.fsencode(root / path) + b'"', raw)
    unit = parse(raw)
    if adjusted := vc6_source(ci, unit, source, raw):
        data, edits = adjusted
        unit = parse(data)
        original = raw if raw is not None else source.read_bytes()
        return unit, [(line, start - original.rfind(b"\n", 0, start), len(prefix))
                      for start, prefix, line, _ in edits], data
    return unit, (), raw


def scan_unit(ci, source: Path, arguments, root: Path, skip=(), beside=None) -> dict:
    """Facts of one translation unit: references, literals, displays."""
    root = root.resolve()
    skip = tuple(Path(s).resolve() for s in skip)
    project: dict = {}

    def relative(name):
        if name not in project:
            path = Path(name).resolve()
            inside = path.is_relative_to(root) and not any(path.is_relative_to(s) for s in skip)
            project[name] = path.relative_to(root).as_posix() if inside else None
        return project[name]

    unit, edits, data = _parse(ci, source, arguments, root, beside)
    errors = [str(d) for d in unit.diagnostics if d.severity >= ci.Diagnostic.Error]
    scanner = Scanner(ci, lambda name: relative(name) is not None, relative)
    limit = sys.getrecursionlimit()
    sys.setrecursionlimit(max(limit, 20000))
    try:
        scanner.scan(unit)
        scanner.probe_macros(source, arguments, data)
    finally:
        sys.setrecursionlimit(limit)
    if edits:
        # The VC6 compatibility insertions add columns, never newlines.
        # A rewrite needs the original column of each reference.
        main = source.relative_to(root).as_posix()
        for line, column, size in edits:
            for rows, i in ((scanner.refs, 4), (scanner.literals, 1)):
                for row in rows:
                    if row[i] == main and row[i + 1] == line and row[i + 2] >= column:
                        row[i + 2] = max(column, row[i + 2] - size)
    used = {ref[8] for ref in scanner.refs} | {lit[5] for lit in scanner.literals}
    return {"errors": len(errors), "first_errors": errors[:5],
            "definitions": [[*target, value] for target, values in scanner.definitions.items()
                            for value in sorted(values)],
            "refs": scanner.refs, "literals": scanner.literals,
            "displays": {key: text for key, text in scanner.displays.items() if key in used}}


_CI = None


def _worker(job):
    global _CI
    source, arguments, root, skip, out, fingerprint, closure, beside = job
    if _CI is None:
        from homm3.analysis.access_facts import load_cindex
        _CI = load_cindex()
    try:
        facts = scan_unit(_CI, Path(source), arguments, Path(root), skip, beside)
    except Exception as error:                      # a unit clang cannot open
        facts = {"errors": 1, "first_errors": [f"{type(error).__name__}: {error}"],
                 "refs": [], "literals": [], "displays": {}}
    facts["fingerprint"] = fingerprint
    facts["version"] = FACTS_VERSION
    facts["closure"] = closure
    facts["source"] = str(Path(source).relative_to(root))
    Path(out).parent.mkdir(parents=True, exist_ok=True)
    temporary = f"{out}.{os.getpid()}.tmp"
    with open(temporary, "w", encoding="utf-8") as handle:
        json.dump(facts, handle, separators=(",", ":"))
    os.replace(temporary, out)
    return facts["source"], facts["errors"], len(facts["refs"]), len(facts["literals"])


def closure_hash(root: Path, source: str, cache: dict, hashes: dict, beside=None,
                 *, includes=None) -> str:
    """Hash of the unit's source and everything it includes by quoted name."""
    from homm3.analysis import enum_census
    digest = hashlib.sha256()
    files = enum_census.include_closure(root, source, cache, includes)
    for spelling, header in sorted((beside or {}).items()):
        digest.update(f"{spelling}={header}\0".encode())
        files.update(enum_census.include_closure(root, header, cache, includes))
    for name in sorted(files):
        if name not in hashes:
            path = root / name
            hashes[name] = hashlib.sha256(path.read_bytes()).digest() if path.is_file() else b""
        digest.update(name.encode() + b"\0" + hashes[name])
    return digest.hexdigest()


def fingerprint(closure: str, arguments) -> str:
    text = f"{FACTS_VERSION}\0{' '.join(map(str, arguments))}\0{closure}"
    return hashlib.sha256(text.encode()).hexdigest()


def fact_path(root: Path, image: str, source: str) -> Path:
    return root / FACTS_DIR / image / (source.replace("/", "__") + ".json")


def image_units(root: Path, image: str) -> list:
    """The image's own (non-vendor) unit sources, as the census counts them."""
    import tomllib
    from homm3.analysis import enum_census
    manifest = root / enum_census.UNITS[image]
    if not manifest.is_file():
        return []
    return [unit["source"] for unit in tomllib.loads(manifest.read_text()).get("unit", [])
            if not unit.get("source", "").startswith("vendor/")
            and (root / unit["source"]).is_file()]


def resolve_image(root: Path, image: str, jobs: int, only=()) -> dict:
    """Refresh the selected image's facts (``$HOMM3_IMAGE`` must be `image`)."""
    from homm3.analysis import enum_census
    from homm3.core import clang
    from homm3.core.compiler_profile import Profiles
    from homm3.core.project import Project
    profiles = Profiles(Project(root))
    if profiles.mirror is None:
        sys.exit("VC6 header mirror unavailable; run a build first")
    skip = [str(profiles.mirror), str(root / "vendor"), str(root / "build")]
    cache: dict = {}
    hashes: dict = {}
    jobs_list, fresh = [], 0
    staged = staged_headers(root, image)
    includes = enum_census.tree_includes(root)
    for source in image_units(root, image):
        if only and Path(source).stem not in only:
            continue
        arguments = [*profiles.for_source(root / source), "-fsyntax-only", "-ferror-limit=0"]
        beside = staged.get(source)
        closure = closure_hash(root, source, cache, hashes, beside, includes=includes)
        mark = fingerprint(closure, arguments)
        out = fact_path(root, image, source)
        if out.is_file():
            try:
                if json.loads(out.read_text(encoding="utf-8")).get("fingerprint") == mark:
                    fresh += 1
                    continue
            except ValueError:
                pass
        jobs_list.append((str(root / source), arguments, str(root), skip, str(out), mark,
                          closure, beside))
    summary = {"image": image, "fresh": fresh, "parsed": 0, "errors": 0, "error units": []}
    if jobs_list:
        with ProcessPoolExecutor(max_workers=max(1, jobs)) as pool:
            for source, errors, refs, literals in pool.map(_worker, jobs_list, chunksize=1):
                summary["parsed"] += 1
                summary["errors"] += errors
                if errors:
                    summary["error units"].append(f"{source} ({errors})")
    return summary


def resolve(root: Path, jobs: int, images=None, only=()) -> int:
    """Refresh every image's facts, one child process per image."""
    from homm3.analysis import enum_census
    from homm3.core import images as images_module
    status = 0
    for image in images or enum_census.UNITS:
        environment = dict(os.environ)
        environment[images_module.IMAGE_ENV] = image
        command = [sys.executable, "-m", "homm3.analysis.enum_contexts", "--image-run", image,
                   "--jobs", str(jobs), *only]
        status |= subprocess.run(command, env=environment, cwd=root).returncode
    return status


# --------------------------------------------------------------------------
# Reading


class Facts:
    """Every image's resolved references, deduplicated by place."""

    def __init__(self):
        self.displays: dict = {}
        self.refs: dict = {}        # (what, path, line, name, rpath, rline, rcol, role, key) -> ref
        self.literals: dict = {}
        self.units = 0
        self.stale: list = []
        self.missing: list = []
        self.errors = 0

    def __bool__(self):
        return self.units > 0

    def add(self, data: dict) -> None:
        """Merge one unit's facts (the output of `scan_unit`)."""
        self.units += 1
        self.errors += data.get("errors", 0)
        self.displays.update(data["displays"])
        for ref in data["refs"]:
            if ref[0] in ("local", "define") or ref[7] == "alias":
                continue
            self.refs.setdefault(tuple(ref[:9]), ref)
        for literal in data["literals"]:
            self.literals.setdefault(tuple(literal[:6]), literal)

    def display(self, key: str) -> str:
        suffix = ""
        while key and key[-1] in "+]" and key not in self.displays:
            cut = 2 if key.endswith("[]") else 1
            suffix = key[-cut:] + suffix
            key = key[:-cut]
        return self.displays.get(key, key) + suffix


def fact_files(root: Path, check_fresh: bool = True):
    """Every required unit, its fact file and current source closure."""
    from homm3.analysis import enum_census
    cache: dict = {}
    hashes: dict = {}
    includes = enum_census.tree_includes(root) if check_fresh else None
    for image in enum_census.UNITS:
        staged = staged_headers(root, image) if check_fresh else {}
        for source in image_units(root, image):
            path = fact_path(root, image, source)
            closure = None
            if check_fresh:
                closure = closure_hash(root, source, cache, hashes, staged.get(source),
                                       includes=includes)
            yield image, source, path, closure


def load(root: Path, check_fresh: bool = True, *, values=None) -> Facts:
    """Read the cached facts. A unit whose sources changed since it was
    parsed is listed in ``stale`` (its facts are still read)."""
    facts = Facts()
    for image, source, path, closure in fact_files(root, check_fresh):
        if not path.is_file():
            facts.missing.append(f"{image}:{source}")
            continue
        data = json.loads(path.read_text(encoding="utf-8"))
        stale = check_fresh and (data.get("version") != FACTS_VERSION or
                                 data.get("closure") != closure)
        if stale:
            facts.stale.append(f"{image}:{source}")
        facts.add(data)
        if values is not None and not stale:
            values.add(data, image)
    return facts


class Joined:
    """The facts attributed to the census's blocks and constants.

    A *feeder* is a block key, or ``const <path>:<name>`` for an integral
    constant. ``feeders[pair key][feeder]`` counts roles; ``places`` keeps
    where (``file:line``).
    """

    def __init__(self, facts: Facts):
        self.facts = facts
        self.feeders: dict = defaultdict(lambda: defaultdict(lambda: defaultdict(int)))
        self.places: dict = defaultdict(list)            # (pair key, feeder) -> [place]
        self.by_feeder: dict = defaultdict(lambda: defaultdict(int))   # feeder -> (role, pair) -> n
        self.members: dict = defaultdict(set)            # (pair key, feeder) -> member names
        self.literals: dict = defaultdict(lambda: defaultdict(list))   # pair key -> value -> [(place, role)]
        self.unmapped = 0
        self.references = 0

    def context_blocks(self, pair: str, block_keys) -> list:
        return [feeder for feeder in self.feeders.get(pair, ()) if feeder in block_keys]


def const_feeder(path: str, name: str) -> str:
    return f"const {path}:{name}"


def join(blocks, facts: Facts) -> Joined:
    """Attribute every resolved reference to its census block."""
    joined = Joined(facts)
    by_member = defaultdict(list)
    for block in blocks:
        for name, _ in block.members:
            by_member[(block.path, name)].append(block)
    for ref in facts.refs.values():
        what, path, line, name, rpath, rline, _, role, key, via = ref[:10]
        if what == "enum":
            candidates = [b for b in by_member.get((path, name), ()) if b.line <= line]
            if not candidates:
                joined.unmapped += 1
                continue
            feeder = max(candidates, key=lambda b: b.line).key
        else:
            feeder = const_feeder(path, name)
        joined.references += 1
        pair = pair_key(role, key)
        joined.by_feeder[feeder][(role, pair)] += 1
        if not pair:
            continue
        joined.feeders[pair][feeder][role] += 1
        joined.places[(pair, feeder)].append(f"{rpath}:{rline}")
        joined.members[(pair, feeder)].add(name)
    for literal in facts.literals.values():
        value, rpath, rline, _, role, key = literal[:6]
        pair = pair_key(role, key)
        if pair:
            joined.literals[pair][value].append((f"{rpath}:{rline}", role))
    return joined


def is_evidence(pair: str) -> bool:
    """Whether sharing this key says two feeders are one quantity: not an
    arithmetic relation."""
    return bool(pair) and not pair.endswith("+")


def main(argv=None) -> int:
    import argparse
    from homm3.core import common
    parser = argparse.ArgumentParser(prog="homm3.analysis.enum_contexts")
    parser.add_argument("--image-run", metavar="IMAGE")
    parser.add_argument("--jobs", type=int, default=max(1, (os.cpu_count() or 2) // 2))
    parser.add_argument("units", nargs="*")
    args = parser.parse_args(argv)
    root = Path(common.HOMM3_DIR)
    if not args.image_run:
        return resolve(root, args.jobs, only=args.units)
    summary = resolve_image(root, args.image_run, args.jobs, set(args.units))
    print(f"[enums] {summary['image']}: {summary['parsed']} unit(s) parsed, "
          f"{summary['fresh']} fresh, {summary['errors']} clang error(s)")
    for unit in summary["error units"][:12]:
        print(f"[enums]   {unit}")
    return 0


if __name__ == "__main__":
    sys.exit(main())

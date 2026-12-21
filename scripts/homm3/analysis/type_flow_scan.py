"""Declaration identities, value transfers and uses in the game translation units.

Use the enum census's MSVC view, including its staged headers and VC6 loop
scope repair. Unlike the census we keep locals as separate declarations.
An array subscript reads the array's element and uses the subscript as an
index. Only the former can copy the element's domain to another declaration.
"""
from __future__ import annotations

from concurrent.futures import ProcessPoolExecutor
import hashlib
from itertools import product
import os
from pathlib import Path
import sys
from typing import NamedTuple

from homm3.analysis import enum_census, enum_contexts
from homm3.core import content_cache


class Decl(NamedTuple):
    name: str
    kind: str
    type: str
    canonical: str
    scalar: str           # element category, or "" for nonintegral storage
    bits: int             # width of a single element, including bit fields
    path: str
    line: int
    column: int
    arity: int = -1
    bounds: tuple[str, ...] = ()
    enum_name: str = ""
    value: int | None = None  # integer constant, including negative sentinels
    signature: str = ""
    arguments: str = ""
    enum_base: str = ""   # underlying signedness is distinct from enum identity

    def names(self):
        yield self.name
        if self.enum_name:
            yield f"enum {self.enum_name}"
        if self.kind in ("parameter", "result"):
            if self.kind == "parameter":
                function, number = self.name.rsplit("#", 1)
                suffix = "#" + number
            else:
                function, suffix = self.name[:-2], ""
            yield f"{function}/{self.arity}{suffix or '()'}"
            if self.arguments:
                # The display name omits the method qualifier. Both cell
                # overloads have the same three arguments.
                cv = " const" if self.signature.endswith(" const") else ""
                yield f"{function}{self.arguments}{cv}{suffix}"

    def order(self):
        # A definition can size an array whose extern declaration omits it.
        return "[]" in self.canonical, self.value is None, self.path, self.line, self.column, self


class Cast(NamedTuple):
    spelling: str
    scalar: str
    bits: int
    enum_name: str
    enum_base: str


class Edge(NamedTuple):
    source: str
    target: str
    role: str
    cast: tuple[Cast, ...]
    path: str
    line: int
    column: int
    scope: str = "<global>"
    dimension: int = 0
    byte_count: int = -1  # constant read/write size, or unknown
    scope_type: str = ""
    operator: str = ""
    right_cast: tuple[Cast, ...] = ()
    right_line: int = 0
    right_column: int = 0
    index_limit: int = -1  # exclusive array bound, or unknown


COPY = frozenset({"init", "assign", "argument", "return"})


def fits(value, scalar, bits):
    if scalar == "bool":
        return value in (0, 1)
    if scalar == "unsigned":
        return 0 <= value < 1 << bits
    return -(1 << (bits - 1)) <= value < 1 << (bits - 1)


class Scanner(enum_contexts.Scanner):
    def __init__(self, ci, root, source, edits):
        project = {}

        def relative(name):
            if name not in project:
                path = Path(name).resolve()
                project[name] = None
                if path.is_relative_to(root):
                    rel = path.relative_to(root)
                    if rel.parts[0] in ("src", "include"):
                        project[name] = rel.as_posix()
            return project[name]

        super().__init__(ci, lambda name: relative(name) is not None, relative)
        self.location_prefix = f" at {root}{os.sep}"
        self.source = source.relative_to(root).as_posix()
        self.edits = edits
        self.decls = {}
        self.edges = set()
        self.uses = set()
        self.blocked = set()
        self.keys = {}
        self.expanded = {}
        self.macro_literals = {}
        self.scope = "<global>"
        self.scope_type = ""
        self.scope_types = set()
        B = ci.BinaryOperator
        self.comparisons = {B.EQ: "==", B.NE: "!=", B.LT: "<", B.GT: ">", B.LE: "<=", B.GE: ">="}
        self.bitwise = {B.And: "&", B.Or: "|", B.Xor: "^",
                        B.AndAssign: "&=", B.OrAssign: "|=", B.XorAssign: "^="}
        self.arrays_seen = set()
        self.array_bounds = set()
        self.mutable_refs = set()
        self.output_addresses = set()
        self.addressed = set()
        self.unevaluated = False
        self.signatures = {}
        # cindex exposes BinaryOperator but lacks CXUnaryOperatorKind.
        # Use the opcode so that ++, -- and & also work inside macros.
        self.unary = ci.conf.lib.clang_getCursorUnaryOperatorKind
        self.unary.argtypes = [ci.Cursor]
        K = ci.CursorKind
        self.references = {K.DECL_REF_EXPR, K.MEMBER_REF_EXPR}
        self.unwrap = {K.UNEXPOSED_EXPR, K.PAREN_EXPR}
        self.casts = self.transparent - self.unwrap
        self.variables = {K.VAR_DECL, K.FIELD_DECL, K.PARM_DECL, K.ENUM_CONSTANT_DECL}
        T = ci.TypeKind
        self.unsigned = {T.CHAR_U, T.UCHAR, T.USHORT, T.UINT, T.ULONG, T.ULONGLONG}

    def place(self, cursor):
        name, _, line, column = self.file_location(cursor.location)
        path = self.relative(name) if name else None
        if path == self.source:
            for row, start, size in self.edits:
                if line == row and column >= start:
                    column = max(start, column - size)
        return (path, line, column) if path else None

    def relative_spelling(self, text):
        """Anonymous record spellings embed a file name even in signatures."""
        return text.replace(self.location_prefix, " at ")

    def shape(self, t, decl=None):
        T = self.ci.TypeKind
        canonical = element = t.get_canonical()
        if element.kind == T.LVALUEREFERENCE:
            element = element.get_pointee()
        while element.kind in self.arrays:
            element = element.element_type
        width = decl.get_bitfield_width() if decl and decl.is_bitfield() else None
        suffix = f":{width}" if width is not None else ""
        scalar, bits, enum, base = "", 0, "", ""
        if element.kind in self.integral:
            if element.kind == T.ENUM:
                scalar = "enum"
                declaration = element.get_declaration()
                enum = self.qualified(declaration)
                underlying = declaration.enum_type.get_canonical().kind
                if underlying in self.integral:
                    base = "unsigned" if underlying in self.unsigned else "signed"
            elif element.kind == T.BOOL:
                scalar = "bool"
            elif element.kind in self.unsigned:
                scalar = "unsigned"
            else:
                scalar = "signed"
            bits = width if width is not None else 8 * element.get_size()
        spelling = self.relative_spelling(t.spelling)
        storage = self.relative_spelling(canonical.spelling)
        if scalar == "enum" and "(unnamed enum at " in enum:
            # Clang's spelling embeds an absolute path and source line. The
            # enumerator already has a qualified name and declaration ID.
            spelling = storage = f"enum:{bits}"
            enum = ""
        return dict(type=spelling + suffix, canonical=storage + suffix,
                    scalar=scalar, bits=bits, enum_name=enum, enum_base=base)

    def usr(self, decl, place):
        # Clang qualifies internal symbols and locals by basename alone.
        # A static function declared in a header keeps the header's USR
        # even when its definition and callers are in a different file.
        canonical = decl.canonical
        usr = canonical.get_usr()
        if usr.startswith("c:@"):
            return usr
        path = (self.place(canonical) or place)[0]
        if usr.startswith("c:" + path.rsplit("/", 1)[-1] + "@"):
            return path + "@" + usr
        return usr

    def mutable(self, t):
        return (t.kind == self.ci.TypeKind.LVALUEREFERENCE
                and not t.get_pointee().is_const_qualified())

    def node(self, decl):
        """Join redeclarations by USR. Parameter names can differ across TUs."""
        if decl is None:
            return ""
        if decl in self.keys:
            return self.keys[decl]
        self.keys[decl] = ""
        K = self.ci.CursorKind
        if decl.kind not in self.variables and decl.kind not in self.functions:
            return ""
        place = self.place(decl)
        if not place:
            return ""
        parent = decl.semantic_parent
        t = decl.type
        arity = -1
        if decl.kind == K.PARM_DECL:
            if parent is None or parent.kind not in self.functions:
                return ""
            parameters = list(parent.get_arguments())
            arity = len(parameters)
            number = next((i for i, p in enumerate(parameters) if p == decl), None)
            if number is None:
                return ""
            key = f"P:{self.usr(parent, place)}#{number}"
            name, kind = f"{self.qualified(parent)}#{number}", "parameter"
        elif decl.kind in self.functions:
            t = decl.result_type
            if t.kind in (self.ci.TypeKind.VOID, self.ci.TypeKind.INVALID):
                return ""
            key = "R:" + self.usr(decl, place)
            name, kind = self.qualified(decl) + "()", "result"
            arity = len(list(decl.get_arguments()))
        else:
            if not decl.spelling or not decl.get_usr():
                return ""
            name = self.qualified(decl)
            if decl.kind == K.ENUM_CONSTANT_DECL:
                kind = "enumerator"
            elif decl.kind == K.FIELD_DECL:
                kind = "field"
            elif parent and parent.kind in self.functions:
                kind = "local"
            else:
                kind = "global"
            key = self.usr(decl, place)
        canonical = t.get_canonical()
        if key not in self.decls or (decl.kind == K.VAR_DECL and canonical.is_const_qualified()
                                     and self.decls[key].value is None and decl.is_definition()):
            value = decl.enum_value if kind == "enumerator" else None
            if (decl.kind == K.VAR_DECL and canonical.kind in self.integral
                    and canonical.is_const_qualified() and not canonical.is_volatile_qualified()):
                value = self.integer_value(decl)
            function = parent if kind == "parameter" else decl
            signature = arguments = ""
            if kind in ("parameter", "result"):
                if function not in self.signatures:
                    self.signatures[function] = (
                        self.relative_spelling(function.type.get_canonical().spelling),
                        self.relative_spelling(function.displayname.removeprefix(function.spelling)))
                signature, arguments = self.signatures[function]
            self.decls[key] = Decl(name, kind, path=place[0], line=place[1], column=place[2],
                                   arity=arity, value=value, signature=signature, arguments=arguments,
                                   **self.shape(t, decl))
            if self.mutable(canonical):
                self.mutable_refs.add(key)
                self.blocked.add(key)
            if (kind in ("parameter", "result") and function.kind == K.CXX_METHOD
                    and function.is_virtual_method()):
                # The static callee does not identify a virtual override.
                self.blocked.add(key)
        self.keys[decl] = key
        return key

    def external(self, decl):
        """A library member can supply a typed value, e.g. vector::size().

        Never join callers as writers to a library parameter, or follow its
        implementation. Keep the template specialization in the identity.
        """
        K = self.ci.CursorKind
        if not decl or not decl.get_usr():
            return ""
        if decl.kind in self.functions:
            t, suffix = decl.result_type, "()"
        elif decl.kind == K.FIELD_DECL:
            t, suffix = decl.type, ""
        else:
            return ""
        key = "X:" + decl.canonical.get_usr()
        if key not in self.decls:
            shape = self.shape(t, decl)
            if not shape["scalar"]:
                return ""
            self.decls[key] = Decl(self.qualified(decl) + suffix, "external",
                                   path="<external>", line=0, column=0, **shape)
        return key

    def peel(self, expr, casts=(), comparison=False):
        """Casts belong to each arm of a nested conditional.

        For comparisons retain implicit conversions to unsigned as well.
        Clang wraps an explicit static_cast in the same implicit conversion,
        so record the target only once.
        """
        while expr.kind in self.transparent:
            children = [c for c in expr.get_children() if c.kind.is_expression()]
            if len(children) != 1:
                break
            explicit = expr.kind in self.casts
            if explicit or (comparison and expr.kind == self.ci.CursorKind.UNEXPOSED_EXPR
                            and expr.type.get_canonical().kind in self.unsigned
                            and children[0].type.get_canonical().kind in self.integral - self.unsigned):
                shape = self.shape(expr.type)
                spelling = shape["type"]
                if spelling != shape["canonical"]:
                    spelling += f" ({shape['canonical']})"
                cast = Cast(spelling, shape["scalar"], shape["bits"], shape["enum_name"], shape["enum_base"])
                if explicit or not casts or casts[0] != cast:
                    if not explicit:
                        cast = cast._replace(spelling=cast.spelling + " (implicit)")
                    casts = (cast, *casts)
            expr = children[0]
        return expr, casts

    def peel_value(self, expr, casts=(), comparison=False):
        # A built-in assignment yields its destination after conversion.
        # A comma expression yields the right operand. The normal traversal
        # still visits both operands for their own writes.
        B = self.ci.BinaryOperator
        expr, casts = self.peel(expr, casts, comparison)
        while expr.kind == self.ci.CursorKind.BINARY_OPERATOR:
            op = expr.binary_operator
            if op not in (B.Assign, B.Comma):
                break
            left, right = expr.get_children()
            expr, casts = self.peel(left if op == B.Assign else right, casts, comparison)
        return expr, casts

    def subscript(self, children):
        # C++ accepts both p[i] and i[p].
        left, right = children
        if left.type.get_canonical().kind in self.integral:
            return right, left
        return left, right

    def choices(self, expr, casts=(), comparison=False):
        """A conditional selects a value or lvalue, preserving each arm's casts."""
        expr, casts = self.peel_value(expr, casts, comparison)
        if expr.kind == self.ci.CursorKind.CONDITIONAL_OPERATOR:
            for arm in list(expr.get_children())[1:]:
                yield from self.choices(arm, casts, comparison)
        else:
            yield expr, casts

    def address_of(self, expr):
        """Only taking the address of the subscript itself allows one past.

        For &(a[N] = x), the store still has to access an element.
        """
        K = self.ci.CursorKind
        expr, casts = self.peel(expr)
        if casts:
            return
        if expr.kind == K.ARRAY_SUBSCRIPT_EXPR:
            _, index = self.subscript(list(expr.get_children()))
            self.addressed.update(arm for arm, _ in self.choices(index))
        elif expr.kind == K.CONDITIONAL_OPERATOR:
            for arm in list(expr.get_children())[1:]:
                self.address_of(arm)
        elif expr.kind == K.BINARY_OPERATOR and expr.binary_operator == self.ci.BinaryOperator.Comma:
            self.address_of(list(expr.get_children())[1])

    def array_limit(self, base):
        """Check the array before pointer decay, at this subscript only."""
        t = base.type.get_canonical()
        if self.unevaluated or t.kind != self.ci.TypeKind.CONSTANTARRAY:
            return -1
        # T a[N] as a parameter is a pointer. T (&a)[N] is an array reference.
        K = self.ci.CursorKind
        if base.kind == K.DECL_REF_EXPR and (decl := base.referenced) and decl.kind == K.PARM_DECL:
            if decl.type.get_canonical().kind in self.arrays:
                return -1
        return t.element_count

    def index(self, base, index, dimension=0, limit=-1):
        """Walk each possible row to its declaration. (*a)[i] is a[0][i]."""
        K = self.ci.CursorKind
        base, casts = self.peel_value(base)
        if casts:
            return  # the cast can reinterpret the underlying storage
        if not dimension:
            limit = self.array_limit(base)
        if base.kind == K.ARRAY_SUBSCRIPT_EXPR:
            nested, _ = self.subscript(list(base.get_children()))
            self.index(nested, index, dimension + 1, limit)
        elif base.kind == K.UNARY_OPERATOR and self.unary(base) == 6:  # Deref
            self.index(next(base.get_children()), index, dimension + 1, limit)
        elif base.kind == K.CONDITIONAL_OPERATOR:
            for arm in list(base.get_children())[1:]:
                self.index(arm, index, dimension, limit)
        else:
            self.transfer(index, self.direct(base), "index", dimension, index_limit=limit)

    def macro(self, definition):
        """Only a single integer token stands for the entire expansion.

        For example, neither literal in (MAX_INDEX + 1) can supply the
        type or value of the macro as a whole. Still name it in bounds.
        """
        if definition not in self.macro_literals:
            path, line, column = self.place(definition)
            key = f"M:{path}:{line}:{column}:{definition.spelling}"
            tokens = [t for t in definition.get_tokens() if t.kind != self.ci.TokenKind.COMMENT]
            literal = len(tokens) == 2 and enum_contexts._parse_literal(tokens[1].spelling) is not None
            self.macro_literals[definition] = key, literal
        return self.macro_literals[definition]

    def integer_value(self, expr):
        number = self.evaluate(expr)
        # clang_EvalResult_getAsLongLong reads the high bit of a ULL as sign.
        if number is not None and number < 0 and expr.type.get_canonical().kind in self.unsigned:
            number += 1 << (8 * expr.type.get_size())
        return number

    def literal(self, expr, definition=None):
        place = self.place(expr)
        if not place or place not in self.expanded:
            return ""
        definition = definition or self.expanded[place]
        key, literal = self.macro(definition)
        if not literal:
            return ""
        if key not in self.decls or not self.decls[key].scalar:
            path, line, column = self.place(definition)
            self.decls[key] = Decl(definition.spelling, "macro", path=path, line=line, column=column,
                                   value=self.integer_value(expr), **self.shape(expr.type))
        self.uses.add((key, *place))
        return key

    def direct(self, expr, read=False):
        """One value, without treating a computation's operands as copies."""
        K, T = self.ci.CursorKind, self.ci.TypeKind
        expr, _ = self.peel(expr)
        if expr.kind == K.INTEGER_LITERAL:
            return self.literal(expr)
        if expr.kind in self.references or expr.kind == K.CALL_EXPR:
            ref = expr.referenced
            if not ref or (expr.kind == K.CALL_EXPR) != (ref.kind in self.functions):
                return ""  # indirect call, or the function itself
            if (ref.spelling == "operator[]" and ref.kind == K.CXX_METHOD
                    and self.qualified(ref.semantic_parent) == "std::vector"
                    and ref.result_type.get_canonical().kind == T.LVALUEREFERENCE):
                # Raw saves take &list[0]. A shared operator[] result would
                # merge unrelated vectors, including their read buffers.
                args = list(expr.get_arguments())
                if len(args) == 2:
                    base = args[0]
                else:  # list.operator[](i)
                    base = next(next(expr.get_children()).get_children(), None)
                if base and (key := self.direct(base)):
                    element = base.type.get_canonical().get_template_argument_type(0)
                    if element.kind != T.INVALID:
                        return self.element(key, element, expr)
            return self.node(ref) or (self.external(ref) if read else "")
        if expr.kind == K.ARRAY_SUBSCRIPT_EXPR or (expr.kind == K.UNARY_OPERATOR and self.unary(expr) == 6):
            keys = set(self.cells(expr, read))
            return keys.pop() if len(keys) == 1 else ""
        return ""

    def cells(self, expr, read=False):
        """Trace arrays and pointers, including (condition ? a : b)[i][j]."""
        K, T = self.ci.CursorKind, self.ci.TypeKind
        if expr.kind == K.ARRAY_SUBSCRIPT_EXPR:
            base, _ = self.subscript(list(expr.get_children()))
        elif expr.kind == K.UNARY_OPERATOR and self.unary(expr) == 6:  # Deref
            base = next(expr.get_children())
        else:
            yield self.direct(expr, read)
            return
        for arm, casts in self.choices(base):
            if casts:
                # The cast can reinterpret the underlying storage. Keep
                # the unknown writer alongside any other, known arm.
                yield ""
                continue
            for key in self.cells(arm, read):
                if key and arm.type.get_canonical().kind == T.POINTER:
                    key = self.element(key, expr.type, expr)
                yield key

    def element(self, key, t, expr):
        # A pointer itself is never an integer input. Only its element
        # participates, e.g. an unsigned short read through GetMapExtraPtr().
        element = "E:" + key
        if element not in self.decls:
            node = self.decls[key]
            self.decls[element] = Decl(node.name + "[]", "element", path=node.path,
                                       line=node.line, column=node.column, **self.shape(t))
        if place := self.place(expr):
            self.uses.add((element, *place))
        return element

    def block_lvalue(self, expr):
        """A mutable alias or update can write any selected lvalue."""
        for arm, _ in self.choices(expr):
            self.blocked.update(self.cells(arm))

    def assignment(self, left, right):
        destinations = [(key, casts) for arm, casts in self.choices(left) for key in self.cells(arm)]
        for target, casts in destinations:
            if casts or len(destinations) > 1:
                self.blocked.add(target)
            self.transfer(right, target, "assign", right_cast=casts)

    def transfer(self, value, target, role, dimension=0, casts=(), right_cast=(), index_limit=-1):
        if not target:
            return
        K = self.ci.CursorKind
        if target in self.mutable_refs and role in ("init", "argument", "return"):
            self.block_lvalue(value)
        value, casts = self.peel_value(value, casts)
        if value.kind == K.CONDITIONAL_OPERATOR:
            for arm in list(value.get_children())[1:]:
                self.transfer(arm, target, role, dimension, casts, right_cast, index_limit)
            return
        if value.kind == K.INIT_LIST_EXPR:
            t = value.type.get_canonical()
            if t.kind in self.arrays:
                self.aggregate(t, target, list(value.get_children()))
            elif t.kind in self.integral:
                for item in value.get_children():
                    self.transfer(item, target, role, dimension, casts, right_cast, index_limit)
            return
        if index_limit >= 0 and value in self.addressed and self.integer_value(value) == index_limit:
            index_limit = -1
        place = self.place(value)
        for source in self.cells(value, read=True):
            if role in COPY and not (source and place):
                # Unknown writers and all literals still block inference.
                self.blocked.add(target)
            if not source and place and not casts and not right_cast and not self.unevaluated:
                dst = self.decls[target]
                if role in COPY and dst.scalar in ("signed", "unsigned") and dst.bits > 0:
                    source = self.literal_node(value, place, storage=dst)
                elif index_limit >= 0:
                    source = self.literal_node(value, place, index_limit=index_limit)
            if source and place:
                self.edges.add(Edge(source, target, role, casts, *place, self.scope, dimension,
                                    scope_type=self.scope_type, right_cast=right_cast, index_limit=index_limit))
                if self.decls[source].kind == "external":
                    self.uses.add((source, *place))

    def aggregate(self, t, target, children):
        """Consume subobjects in order, even when the source elides braces.

        For { int a[2]; int b; } both {x,y,z} and {{x,y},z} put z in b.
        Clang exposes the written children, including each explicit brace.
        """
        K, T = self.ci.CursorKind, self.ci.TypeKind
        pending = list(reversed(children))
        chars = (T.CHAR_S, T.CHAR_U, T.SCHAR, T.UCHAR, T.WCHAR, T.CHAR16, T.CHAR32)

        def consume(item_type, key):
            item = pending[-1]
            if item.kind != K.INIT_LIST_EXPR:
                if item_type.kind in self.arrays:
                    # A string fills one character row, never a table of
                    # rows or pointers, even when the braces are omitted.
                    if (item_type.element_type.kind not in chars
                            or self.peel(item)[0].kind != K.STRING_LITERAL):
                        fill(item_type, key)
                        return
                if (item_type.kind == T.RECORD
                        and item.type.get_canonical().get_declaration() != item_type.get_declaration()):
                    fill(item_type, key)
                    return
            # Explicitly braced records have their own INIT_LIST_EXPR visit.
            self.transfer(pending.pop(), key, "init")

        def fill(container, key):
            if container.kind in self.arrays:
                count = container.element_count
                element = container.element_type
                for _ in range(count if count >= 0 else len(pending)):
                    if not pending:
                        break
                    before = len(pending)
                    consume(element, key)
                    if len(pending) == before:
                        break
            else:
                union = container.get_declaration().kind == K.UNION_DECL
                for field in container.get_fields():
                    if not pending:
                        break
                    if field.is_bitfield() and not field.spelling:
                        continue
                    consume(field.type.get_canonical(), self.node(field))
                    if union:
                        break
        fill(t, target)

    def literal_node(self, expr, place, storage=None, index_limit=-1):
        """Retain literals for comparisons or an evident range violation."""
        K = self.ci.CursorKind
        operand = expr
        if expr.kind == K.UNARY_OPERATOR and self.unary(expr) in (7, 8):  # + or -
            operand, _ = self.peel(next(expr.get_children()))
        if operand.kind not in (K.INTEGER_LITERAL, K.CHARACTER_LITERAL, K.CXX_BOOL_LITERAL_EXPR):
            return ""
        number = self.integer_value(expr)
        if number is None or (storage and fits(number, storage.scalar, storage.bits)):
            return ""
        if 0 <= number < index_limit:
            return ""
        shape = self.shape(expr.type)
        path, line, column = place
        key = f"L:{path}:{line}:{column}:{shape['canonical']}:{number}"
        self.decls[key] = Decl(str(number), "literal", path=path, line=line, column=column,
                               value=number, **shape)
        return key

    def pair_operands(self, left, right, role, operator):
        """Check domains on both sides without treating either one as a copy."""
        def operands(expr):
            for arm, casts in self.choices(expr, comparison=True):
                if place := self.place(arm):
                    for key in self.cells(arm, read=True):
                        if key and self.decls[key].kind == "external":
                            self.uses.add((key, *place))
                        yield key, arm, casts, place

        for (src, a, casts, place), (dst, b, other, end) in product(operands(left), operands(right)):
            if role == "compare" and (casts or other):
                src = src or self.literal_node(a, place)
                dst = dst or self.literal_node(b, end)
            if src and dst:
                self.edges.add(Edge(src, dst, role, casts, *place, self.scope,
                                    scope_type=self.scope_type, operator=operator, right_cast=other,
                                    right_line=end[1], right_column=end[2]))

    def file_buffer(self, callee, param, buffer, size, addressed=False):
        """Recover the declaration under TAbstractFile's erased void pointer."""
        address, _ = self.peel_value(buffer)
        K = self.ci.CursorKind
        if address.kind == K.CONDITIONAL_OPERATOR:
            for arm in list(address.get_children())[1:]:
                self.file_buffer(callee, param, arm, size, addressed)
            return
        if address.kind == K.UNARY_OPERATOR and self.unary(address) == 5:
            # Only this use of '&' is a known, read-only file transfer.
            # Another escape of the same declaration still blocks inference.
            if callee.spelling == "write" and param.type.get_canonical().spelling == "const void *":
                self.output_addresses.add(address)
            self.file_buffer(callee, param, next(address.get_children()), size, True)
            return
        place = self.place(address)
        endpoint = self.node(param)
        if not (place and endpoint):
            return
        t = address.type.get_canonical()
        count = self.evaluate(size)
        for key in self.cells(address):
            if not key:
                continue
            if not addressed and t.kind == self.ci.TypeKind.POINTER:
                key = self.element(key, t.get_pointee(), address)
            source, target = key, endpoint
            if callee.spelling == "read":
                source, target = endpoint, key
                self.blocked.add(key)
            self.edges.add(Edge(source, target, callee.spelling, (), *place, scope=self.scope,
                                byte_count=count if count is not None else -1, scope_type=self.scope_type))

    def arguments(self, call, children):
        K, T, B = self.ci.CursorKind, self.ci.TypeKind, self.ci.BinaryOperator
        callee = call.referenced
        args = list(call.get_arguments())
        target = children[0] if children else None
        first_is_arg = bool(args) and target == args[0]
        # In get()(arg), Clang can report get as the callee of both
        # calls. Only the inner call takes get's declared arguments.
        if (target and not first_is_arg and target.kind in (K.CALL_EXPR, K.UNEXPOSED_EXPR)
                and self.peel(target)[0].kind == K.CALL_EXPR):
            callee = None
        if not callee or callee.kind not in self.functions:
            # A function pointer can still have a known reference parameter.
            if target:
                t = target.type.get_canonical()
                if t.kind == T.UNEXPOSED:
                    # A bound member function has no exposed prototype.
                    # Its .* or ->* right operand carries the member pointer.
                    expr, _ = self.peel(target)
                    if expr.kind == K.BINARY_OPERATOR and expr.binary_operator in (B.PtrMemD, B.PtrMemI):
                        t = list(expr.get_children())[1].type.get_canonical()
                if t.kind in (T.POINTER, T.MEMBERPOINTER):
                    t = t.get_pointee()
                if t.kind == T.FUNCTIONPROTO:
                    for arg, param in zip(args, t.argument_types()):
                        if self.mutable(param):
                            self.block_lvalue(arg)
            return
        params = list(callee.get_arguments())
        if (callee.kind == K.CXX_METHOD and callee.spelling in ("read", "write")
                and len(args) == len(params) == 2
                and params[0].type.get_canonical().spelling in ("void *", "const void *")
                and params[1].type.get_canonical().spelling == "unsigned int"):
            self.file_buffer(callee, params[0], args[0], args[1])
        # Only the implicit w(x) form includes w in its arguments.
        # Variadic operators can have extra arguments in either form.
        if first_is_arg and callee.kind == K.CXX_METHOD and callee.spelling.startswith("operator"):
            args = args[1:]
        for arg, param in zip(args, params):
            if not arg.location.file:  # the declaration owns the default
                continue
            key = self.node(param)
            if not key and self.mutable(param.type.get_canonical()):
                self.block_lvalue(arg)
            self.transfer(arg, key, "argument")

    def extent(self, expr, target, expansion=None):
        """Include all dependencies of a bound such as MAX_ARMIES + 1."""
        place = self.place(expr)
        macro = self.expanded.get(place)
        if (macro and place != expansion
                and (expr.kind == self.ci.CursorKind.INTEGER_LITERAL or not self.macro(macro)[1])):
            path, line, column = self.place(macro)
            key, _ = self.macro(macro)
            if key not in self.decls:
                self.decls[key] = Decl(macro.spelling, "macro", "", "", "", 0, path, line, column)
            self.edges.add(Edge(key, target, "extent", (), *place, scope=self.scope))
            self.uses.add((key, *place))
            yield macro.spelling
            # A larger expression can start at the macro's location. Keep
            # named arguments and following operands at their own locations.
            expansion = place
        # Clang records only the outer expansion of e.g. [WIDTH][HEIGHT].
        # Look up just the spelling token of each nested numeric literal.
        if macro and expr.kind == self.ci.CursorKind.INTEGER_LITERAL and not self.macro(macro)[1]:
            point = self.ci.SourceRange.from_locations(expr.location, expr.location)
            token = next(expr.translation_unit.get_tokens(extent=point), None)
            owner = token.cursor if token else None
            if (owner and owner.kind == self.ci.CursorKind.MACRO_DEFINITION
                    and owner != macro and self.place(owner) and (key := self.literal(expr, owner))):
                self.edges.add(Edge(key, target, "extent", (), *place, scope=self.scope))
                yield owner.spelling
        # A name written in the macro body shares its expansion site.
        if expr.kind in self.references:
            key = self.node(expr.referenced)
            if key and place:
                self.edges.add(Edge(key, target, "extent", (), *place, scope=self.scope))
                yield self.decls[key].name
        else:
            for child in expr.get_children():
                yield from self.extent(child, target, expansion)

    def bounds(self, cursor, children, key):
        """Keep one slot per integral template argument and array extent."""
        T = self.ci.TypeKind
        K = self.ci.CursorKind
        declared = cursor.underlying_typedef_type if cursor.kind == K.TYPEDEF_DECL else cursor.type
        if declared.kind == T.LVALUEREFERENCE:
            declared = declared.get_pointee()
        arguments, sizes = [], []
        rank = 0
        while declared.kind in self.arrays:
            rank += 1
            declared = declared.element_type
        # Clang visits template arguments in order and dimensions inside-out.
        # A macro may give them all the same expansion offset as the name.
        # For that tie, count written non-type arguments on the element type.
        non_types = sum(declared.get_template_argument_type(i).kind == T.INVALID
                        for i in range(declared.get_num_template_arguments()))
        for child in children:
            if not child.kind.is_expression() or child.type.get_canonical().kind not in self.integral:
                continue
            if (child.location.offset < cursor.location.offset
                    or (child.location.offset == cursor.location.offset and len(arguments) < non_types)):
                slots = arguments
            elif len(sizes) < rank:
                slots = sizes
            else:
                continue
            slots.append("+".join(self.extent(child, key)) or "literal")
        sizes.reverse()
        # Only the first array extent can be omitted. Clang may have
        # completed the type from a preceding declaration or initializer.
        if len(sizes) < rank:
            sizes.insert(0, "literal" if cursor.is_definition() else "[]")
        # A typedef carries its own dimensions and the source of each
        # bound. Row grid[ROWS] where Row is int[COLS] has both axes.
        if declared.get_canonical().kind in self.arrays:
            alias = declared.get_declaration()
            if alias.kind == K.TYPEDEF_DECL:
                sizes.extend(self.bounds(alias, list(alias.get_children()), key))
        return tuple(arguments + sizes)

    def visit(self, cursor, function=None, callee=None):
        K, B = self.ci.CursorKind, self.ci.BinaryOperator
        kind = cursor.kind
        enclosing = self.scope, self.scope_type, self.unevaluated
        self.unevaluated |= kind == K.CXX_UNARY_EXPR
        if kind in self.functions:
            function = cursor
            self.scope = self.qualified(cursor)
            self.scope_type = self.relative_spelling(cursor.type.get_canonical().spelling)
            # An empty void overload can have no parameter, result or edge.
            self.scope_types.add((self.scope, self.scope_type))
            self.node(cursor)
        if kind == K.INTEGER_LITERAL:
            self.literal(cursor)
        children = list(cursor.get_children())
        if kind in self.references or kind == K.CALL_EXPR:
            ref = cursor.referenced
            key = self.node(ref)
            if key and (place := self.place(cursor)):
                self.uses.add((key, *place))
            if kind == K.CALL_EXPR:
                self.arguments(cursor, children)
            elif ref and ref.kind in self.functions and ref != callee:
                # The function is taken as a value. Direct calls no longer
                # account for every writer of its parameters.
                self.blocked.update(self.node(p) for p in ref.get_arguments())
        if kind in self.variables:
            key = self.node(cursor)
            t = cursor.type.get_canonical()
            array = t.get_pointee() if t.kind == self.ci.TypeKind.LVALUEREFERENCE else t
            if key and (array.kind in self.arrays or (array.kind == self.ci.TypeKind.RECORD
                                                      and array.get_num_template_arguments() > 0)):
                names = self.bounds(cursor, children, key)
                original = self.decls[key]
                path, line, column = self.place(cursor)
                current = original._replace(path=path, line=line, column=column,
                                            bounds=names, **self.shape(cursor.type, cursor))
                if key not in self.arrays_seen or current.order() < original.order():
                    self.decls[key] = current
                self.arrays_seen.add(key)
                self.array_bounds.add((key, current.path, current.line, current.bounds, current.canonical))
            if key and array.kind in self.arrays:
                if children and children[-1].kind == K.INIT_LIST_EXPR:
                    self.transfer(children[-1], key, "init")
            elif (key and kind in (K.VAR_DECL, K.PARM_DECL) and children
                  and children[-1].kind.is_expression()):
                self.transfer(children[-1], key, "init")
        elif kind == K.RETURN_STMT and function and children:
            self.transfer(children[0], self.node(function), "return")
        elif kind == K.CONSTRUCTOR:
            for field, init in zip(children, children[1:]):
                if field.kind == K.MEMBER_REF and init.kind.is_expression():
                    self.transfer(init, self.node(field.referenced), "init")
        elif kind == K.INIT_LIST_EXPR:
            record = cursor.type.get_canonical()
            if record.kind == self.ci.TypeKind.RECORD:
                self.aggregate(record, "", children)
        elif kind == K.BINARY_OPERATOR and len(children) == 2:
            op = cursor.binary_operator
            if op == B.Assign:
                self.assignment(children[0], children[1])
            elif op in self.comparisons:
                # Preserve source order and both explicit conversions. Neither
                # side is a writer, even if a loop tests an index and a bound.
                self.pair_operands(children[0], children[1], "compare", self.comparisons[op])
            elif op in self.bitwise:
                self.pair_operands(children[0], children[1], "bitwise", self.bitwise[op])
        elif kind == K.ARRAY_SUBSCRIPT_EXPR and len(children) == 2:
            self.index(*self.subscript(children))
        elif kind == K.COMPOUND_ASSIGNMENT_OPERATOR and children:
            self.block_lvalue(children[0])
            if cursor.binary_operator in self.bitwise:
                self.pair_operands(children[0], children[1], "bitwise", self.bitwise[cursor.binary_operator])
        elif kind == K.UNARY_OPERATOR and children:
            op = self.unary(cursor)
            if op == 5:  # address-of
                self.address_of(children[0])
            if cursor not in self.output_addresses and op <= 5:
                self.block_lvalue(children[0])
        callee_index = 0
        if kind == K.CALL_EXPR:
            callee = cursor.referenced
            if callee and callee.spelling.startswith("operator"):
                # In w[i] the first child is w. Only the operator reference
                # itself is exempt from the address-escape check above.
                args = set(cursor.get_arguments())
                callee_index = next((i for i, child in enumerate(children)
                                     if child not in args and child.referenced == callee), -1)
        elif kind not in self.unwrap:
            callee = None
        for i, child in enumerate(children):
            self.visit(child, function, callee if i == callee_index else None)
        self.scope, self.scope_type, self.unevaluated = enclosing


def scan_unit(ci, source, arguments, root, beside=None):
    unit, edits, _ = enum_contexts._parse(ci, source, arguments, root, beside)
    errors = [str(d) for d in unit.diagnostics if d.severity >= ci.Diagnostic.Error]
    scanner = Scanner(ci, root, source, edits)
    limit = sys.getrecursionlimit()
    sys.setrecursionlimit(max(limit, 20000))
    try:
        for cursor in unit.cursor.get_children():
            if cursor.kind == ci.CursorKind.MACRO_INSTANTIATION and scanner._ours(cursor):
                macro = cursor.referenced
                if macro and scanner.place(macro):
                    scanner.expanded[scanner.place(cursor)] = macro
            elif cursor.kind.is_declaration() and scanner._ours(cursor):
                scanner.visit(cursor)
    finally:
        sys.setrecursionlimit(limit)
    dependencies = set()
    for inclusion in unit.get_includes():
        path = Path(os.path.normpath(inclusion.include.name))
        if path.is_relative_to(root):
            rel = path.relative_to(root)
            if rel.parts[0] in ("src", "include", "vendor"):
                dependencies.add(rel.as_posix())
    return {"decls": scanner.decls, "edges": scanner.edges, "uses": scanner.uses,
            "scope_types": scanner.scope_types,
            "array_bounds": scanner.array_bounds, "includes": sorted(dependencies),
            "blocked": scanner.blocked - {""}, "errors": errors}


_CI = None


def _worker(job):
    global _CI
    from homm3.analysis.access_facts import load_cindex
    root, source, arguments, beside = job
    if _CI is None:
        _CI = load_cindex()
    return scan_unit(_CI, root / source, arguments, root, beside)


def dependency_key(root, paths, hashes):
    """Clang can find angle-bracket or macro includes outside the quoted closure."""
    digest = hashlib.sha256()
    for name in paths:
        if name not in hashes:
            path = root / name
            hashes[name] = hashlib.sha256(path.read_bytes()).digest() if path.is_file() else b""
        digest.update(name.encode() + b"\0" + hashes[name])
    return digest.hexdigest()


def project_names_key(root):
    """A new header may shadow a cached angle-bracket or macro include."""
    names = []
    for tree in ("src", "include", "vendor"):
        for directory, _, files in os.walk(root / tree):
            relative = Path(directory).relative_to(root)
            names.extend((relative / name).as_posix() for name in files)
    return content_cache.content_key(*sorted(names))


def extract(root: Path, image: str, jobs: int, only=(), refresh=False):
    """Generate or reuse per-unit facts, excluding vendor implementations."""
    from homm3.analysis.access_facts import find_libclang
    from homm3.analysis import helper_search
    from homm3.core import clang
    from homm3.core.compiler_profile import Profiles
    from homm3.core.project import Project
    profiles = Profiles(Project(root))
    if profiles.mirror is None:
        raise ValueError("VC6 header mirror unavailable; stage the toolchain first")
    units = {u["unit"]: u["source"] for u in profiles.data["unit"]
             if u["source"].startswith("src/")}
    if unknown := set(only) - units.keys():
        raise ValueError(f"unknown {image} units: {', '.join(sorted(unknown))}")
    staged = enum_contexts.staged_headers(root, image)
    includes = enum_census.manifest_includes(profiles.data)
    files, hashes = {}, {}
    version = content_cache.content_key(Path(__file__), Path(clang.__file__), Path(helper_search.__file__),
                                        Path(enum_contexts.__file__), Path(enum_census.__file__),
                                        profiles.mirror / ".mirror-stamp", find_libclang() or "",
                                        project_names_key(root))
    pending = []
    for name, source in units.items():
        if only and name not in only:
            continue
        args = [*profiles.for_source(root / source), "-fsyntax-only", "-ferror-limit=0"]
        beside = staged.get(source)
        closure = enum_contexts.closure_hash(root, source, files, hashes, beside,
                                             includes=includes)
        key = content_cache.content_key(version, closure, *args)
        cache = "type-flow-" + name
        saved = {} if refresh else content_cache.load(cache, root)
        if (saved.get("key") == key and "facts" in saved
                and saved.get("deps") == dependency_key(root, saved["facts"]["includes"], hashes)):
            yield source, saved["facts"]
        else:
            pending.append(((root, source, args, beside), key, cache))
    if pending:
        with ProcessPoolExecutor(max_workers=jobs) as pool:
            results = pool.map(_worker, (job for job, _, _ in pending))
            for ((_, source, _, _), key, cache), facts in zip(pending, results):
                if not facts["errors"]:
                    deps = dependency_key(root, facts["includes"], hashes)
                    content_cache.store(cache, {"key": key, "deps": deps, "facts": facts}, root)
                yield source, facts

"""What Clang's syntax tree says about the numbers and names of the C++ sources.

One JSON file of facts for each compiled unit, kept under build/names/facts
until the unit, a header it includes, or this file changes:

  numbers      every integer literal, with the place where its value goes
  names        every use of an enumerator or integral constant, likewise
  flows        every value that goes from one declaration to another
  enums        every enum with its members
  constants    every integral constant with its value

A place is what a value meets: it is compared with it, stored in it, passed to
it, returned from it, or subscripts it. It is named by the declaration behind
it, never by the spelling at the site, so that `side`, `self.currControl` and
a parameter keep apart what they are.
"""
from __future__ import annotations

import ctypes
import hashlib
import json
import os
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path
import re
import shlex
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
BUILD = ROOT / "build/linux"
CACHE = ROOT / "build/names/facts"
NUMBER = re.compile(rb"(?:0[xX][0-9a-fA-F]+|[0-9]+)(?:[uUlL]*|i64|ui64)(?![\w.])")

MACRO = re.compile(rb"[ \t]*#[ \t]*define[ \t]+(\w+)(\(?)")

COMPARE = {"EQ": "cmp", "NE": "cmp", "LT": "limit", "GT": "limit", "LE": "limit", "GE": "limit"}
MASK = {"And", "Or", "Xor"}
STORE = {"Assign"}
MASK_STORE = {"AndAssign", "OrAssign", "XorAssign"}


def value_of(text: str) -> int:
    body = re.sub(r"(?:u?i64|[uUlL]+)$", "", text) if not text.lower().startswith("0x") else re.sub(r"(?:ui64|i64|[uUlL]+)$", "", text)
    if body.lower().startswith("0x"):
        return int(body, 16)
    return int(body, 8) if len(body) > 1 and body.startswith("0") else int(body)


def system_folders(compiler: str) -> list[str]:
    """The compiler's own search path, which its wrapper adds and libclang lacks."""
    said = subprocess.run([compiler, "-E", "-v", "-x", "c++", "/dev/null"], capture_output=True, check=True, text=True).stderr
    listed = said.split("#include <...> search starts here:")[1].split("End of search list.")[0]
    return [part for line in listed.splitlines() if line.strip() for part in ("-isystem", line.strip())]


def commands() -> dict[str, list[str]]:
    """The compiler's arguments for each source, from the Linux build."""
    listed = BUILD / "compile_commands.json"
    if not listed.exists():
        sys.exit("era/names reads the Linux build: run `nix run .#linux` first")
    out, folders = {}, {}
    for row in json.loads(listed.read_text()):
        source = Path(row["file"]).resolve()
        if source.suffix != ".cpp" or not source.is_relative_to(ROOT) or str(source.relative_to(ROOT)) in out:
            continue
        compiler, *arguments = shlex.split(row["command"])
        if compiler not in folders:
            folders[compiler] = system_folders(compiler)
        kept = []
        for argument in arguments:
            if kept and kept[-1] == "-o":
                kept.pop()
            elif argument not in ("-c", "-Werror") and not argument.endswith(source.name):
                kept.append(argument)
        out[str(source.relative_to(ROOT))] = [*kept, *folders[compiler]]
    return out


# ------------------------------------------------------------------ the tree

class Unit:
    """Reads one unit. Sources outside src/, include/ and era/ (the libraries)
    give no sites, only what the game's own code refers to."""

    def __init__(self, ci, tu):
        self.ci, self.tu, self.K = ci, tu, ci.CursorKind
        self.files, self.data, self.paths = {}, {}, {}
        self.numbers, self.names, self.flows = {}, {}, {}
        self.enums, self.constants, self.seen = {}, {}, {}
        self.function = ""
        K = self.K
        self.through = {K.PAREN_EXPR, K.UNEXPOSED_EXPR}
        self.casts = {K.CSTYLE_CAST_EXPR, K.CXX_STATIC_CAST_EXPR, K.CXX_FUNCTIONAL_CAST_EXPR,
                      K.CXX_REINTERPRET_CAST_EXPR, K.CXX_CONST_CAST_EXPR}

    # -- where things are

    def file(self, path):
        if path not in self.paths:
            try:
                relative = str(Path(path).resolve().relative_to(ROOT))
            except ValueError:
                relative = None
            if relative and not relative.startswith(("src/", "include/", "build/linux/Era/generated/", "era/")):
                relative = None
            self.paths[path] = relative
        return self.paths[path]

    def text(self, path):
        if path not in self.data:
            self.data[path] = Path(path).read_bytes()
        return self.data[path]

    def place(self, cursor):
        """(file, offset, line) of the text of an expression, also inside the
        arguments of a macro. None outside the game's sources."""
        location = cursor.extent.start
        library = self.ci.conf.lib
        name, line, column, offset = self.ci.c_object_p(), ctypes.c_uint(), ctypes.c_uint(), ctypes.c_uint()
        library.clang_getSpellingLocation(location, ctypes.byref(name), ctypes.byref(line),
                                          ctypes.byref(column), ctypes.byref(offset))
        if not name:
            return None
        key = ctypes.cast(name, ctypes.c_void_p).value
        path = self.files.get(key)
        if path is None:
            path = self.files[key] = self.ci.File(name).name
        relative = self.file(path)
        return (relative, offset.value, line.value, path) if relative else None

    def macro(self, where):
        """The name of the macro whose body holds this place, and whether it
        is a plain name for a number."""
        data = self.text(where[3])
        begin = data.rfind(b"\n", 0, where[1]) + 1
        while begin > 1 and data[:begin - 1].rstrip(b"\r").endswith(b"\\"):
            begin = data.rfind(b"\n", 0, begin - 1) + 1
        found = MACRO.match(data, begin)
        return (found[1].decode(), not found[2]) if found else (None, False)

    # -- what a declaration is called

    def qualified(self, cursor):
        parts, K = [cursor.spelling], self.K
        parent = cursor.semantic_parent
        while parent is not None and parent.kind != K.TRANSLATION_UNIT:
            if parent.spelling and parent.kind not in (K.LINKAGE_SPEC, K.ENUM_DECL) and "(" not in parent.spelling:
                parts.append(parent.spelling)
            parent = parent.semantic_parent
        return "::".join(reversed(parts))

    def enum_of(self, kind):
        """The USR of the enum behind a type, also behind a reference."""
        kind = kind.get_canonical()
        if kind.kind in (self.ci.TypeKind.LVALUEREFERENCE, self.ci.TypeKind.RVALUEREFERENCE):
            kind = kind.get_pointee().get_canonical()
        if kind.kind != self.ci.TypeKind.ENUM:
            return None
        declaration = kind.get_declaration()
        self.declare(declaration)
        return declaration.get_usr()

    def element(self, kind):
        kind = kind.get_canonical()
        T = self.ci.TypeKind
        while kind.kind in (T.CONSTANTARRAY, T.INCOMPLETEARRAY, T.POINTER, T.LVALUEREFERENCE):
            kind = kind.get_array_element_type() if kind.kind in (T.CONSTANTARRAY, T.INCOMPLETEARRAY) else kind.get_pointee()
            kind = kind.get_canonical()
        return kind

    def term(self, cursor, kind, suffix=""):
        """[usr, name, type, enum, file, line]: a declaration that holds a value."""
        key = cursor.get_usr() + suffix
        if key not in self.seen:
            where = self.place(cursor)
            enum = self.enum_of(kind)
            name = self.qualified(cursor) + suffix
            if cursor.kind in (self.K.VAR_DECL, self.K.PARM_DECL) and "::" not in name and self.function:
                pass
            self.seen[key] = [name, kind.spelling, enum, where[0] if where else None, where[2] if where else 0,
                              str(cursor.kind).split(".")[1]]
        return key

    def declare(self, cursor):
        key = cursor.get_usr()
        if key in self.enums:
            return
        where = self.place(cursor)
        self.enums[key] = row = {"name": self.qualified(cursor) if cursor.spelling and "(" not in cursor.spelling else "",
                                 "scope": self.qualified(cursor.semantic_parent)
                                 if cursor.semantic_parent.kind != self.K.TRANSLATION_UNIT else "",
                                 "file": where[0] if where else None, "line": where[2] if where else 0, "members": []}
        for member in cursor.get_children():
            if member.kind == self.K.ENUM_CONSTANT_DECL:
                at = self.place(member)
                row["members"].append([member.spelling, member.enum_value, at[2] if at else 0])

    def constant(self, cursor):
        """An integral constant: `const int kX = 5;`, also of a class."""
        kind = cursor.type
        if not kind.is_const_qualified() or kind.get_canonical().kind.name not in (
                "INT", "UINT", "SHORT", "USHORT", "LONG", "ULONG", "CHAR_S", "SCHAR", "UCHAR", "ENUM", "LONGLONG", "ULONGLONG"):
            return False
        parent = cursor.semantic_parent
        if parent.kind not in (self.K.TRANSLATION_UNIT, self.K.NAMESPACE, self.K.CLASS_DECL, self.K.STRUCT_DECL):
            return False
        key = cursor.get_usr()
        if key not in self.constants:
            library, where = self.ci.conf.lib, self.place(cursor)
            result = library.clang_Cursor_Evaluate(cursor)
            value = None
            if result:
                if library.clang_EvalResult_getKind(result) == 1:
                    value = library.clang_EvalResult_getAsInt(result)
                library.clang_EvalResult_dispose(result)
            self.constants[key] = {"name": self.qualified(cursor), "value": value, "file": where[0] if where else None,
                                   "line": where[2] if where else 0, "enum": self.enum_of(kind)}
        return self.constants[key]["value"] is not None

    # -- what an expression is

    def bare(self, cursor):
        """Without parentheses and conversions that nobody wrote."""
        while cursor.kind in self.through:
            children = list(cursor.get_children())
            if len(children) != 1:
                break
            cursor = children[0]
        return cursor

    def negative(self, cursor):
        """The sign or complement written before a literal, or None."""
        if cursor.kind != self.K.UNARY_OPERATOR:
            return None
        where = self.place(cursor)
        return self.text(where[3])[where[1]:where[1] + 1].decode() if where else None

    def cast_value(self, cursor):
        children = [child for child in cursor.get_children() if child.kind.is_expression()]
        return children[-1] if children else None

    def terms(self, cursor, depth=0):
        """The declarations whose value an expression is."""
        K, cursor = self.K, self.bare(cursor)
        kind = cursor.kind
        if depth > 12:
            return []
        if kind in (K.DECL_REF_EXPR, K.MEMBER_REF_EXPR):
            target = cursor.referenced
            if target is None or target.kind in (K.ENUM_CONSTANT_DECL, K.FUNCTION_DECL, K.CXX_METHOD):
                return []
            return [self.term(target, target.type)]
        if kind == K.CALL_EXPR:
            target = cursor.referenced
            if target is None:
                return []
            if target.spelling in ("max", "min", "clamp", "abs"):
                return [t for a in cursor.get_arguments() for t in self.terms(a, depth + 1)]
            if target.spelling == "operator[]":
                arguments = list(cursor.get_arguments())
                inner = self.terms(arguments[0], depth + 1) if arguments else []
                return [self.derived(t, "[]", cursor.type) for t in inner]
            if target.kind in (K.CONSTRUCTOR, K.VAR_DECL, K.FIELD_DECL, K.PARM_DECL):
                return []
            return [self.term(target, target.result_type)]
        if kind == K.ARRAY_SUBSCRIPT_EXPR:
            array = next(cursor.get_children())
            return [self.derived(t, "[]", cursor.type) for t in self.terms(array, depth + 1)]
        if kind in self.casts:
            inner = self.cast_value(cursor)
            return self.terms(inner, depth + 1) if inner is not None else []
        if kind == K.CONDITIONAL_OPERATOR:
            children = list(cursor.get_children())
            return self.terms(children[1], depth + 1) + self.terms(children[2], depth + 1)
        if kind == K.UNARY_OPERATOR:
            if self.negative(cursor) == "*":
                return [self.derived(t, "[]", cursor.type) for t in self.terms(next(cursor.get_children()), depth + 1)]
            return []
        if kind == K.BINARY_OPERATOR and cursor.binary_operator.name in STORE:
            return self.terms(next(cursor.get_children()), depth + 1)
        return []

    def derived(self, key, suffix, kind):
        """The elements or the subscript of an array."""
        new = key + suffix
        if new not in self.seen:
            base = self.seen[key]
            self.seen[new] = [base[0] + suffix, kind.spelling if kind else "", self.enum_of(kind) if kind else None, *base[3:]]
        return new

    def cast_enum(self, cursor):
        """The enum that an operand is, through casts that keep it one."""
        return self.enum_of(self.bare(cursor).type)

    # -- the walk

    def meet(self, kind, target, extra=None):
        return {"kind": kind, "to": self.terms(target), "enum": self.cast_enum(target), **(extra or {})}

    def record(self, table, cursor, where, row, context):
        key = f"{where[0]}:{where[1]}"
        row = {**row, "line": where[2], "in": self.function, "kind": "sizeof" if self.measured else context["kind"],
               "to": context.get("to", []),
               "enum": context.get("enum")}
        if context.get("cast"):
            row["cast"] = context["cast"]
        table.setdefault(key, row)

    def visit(self, cursor, context):
        K, kind = self.K, cursor.kind
        if kind in self.through:
            children = list(cursor.get_children())
            if len(children) == 1:
                return self.visit(children[0], context)
        if kind == K.INTEGER_LITERAL or (kind == K.UNARY_OPERATOR and self.sign(cursor)):
            return self.number(cursor, context)
        if kind == K.CXX_BOOL_LITERAL_EXPR or kind == K.STRING_LITERAL:
            return
        if kind in (K.DECL_REF_EXPR, K.MEMBER_REF_EXPR):
            self.reference(cursor, context)
        elif kind in self.casts:
            enum = self.enum_of(cursor.type)
            inner = self.cast_value(cursor)
            if inner is not None:
                self.flow(cursor, context)
                return self.visit(inner, {**context, "cast": enum or context.get("cast")})
        elif kind == K.CONDITIONAL_OPERATOR:
            test, yes, no = list(cursor.get_children())[:3]
            self.visit(test, OTHER)
            self.visit(yes, context)
            return self.visit(no, context)
        elif kind == K.BINARY_OPERATOR:
            return self.binary(cursor, context)
        elif kind == K.COMPOUND_ASSIGNMENT_OPERATOR:
            left, right = list(cursor.get_children())
            operator = cursor.binary_operator.name
            self.visit(left, OTHER)
            return self.visit(right, self.meet("mask" if operator in MASK_STORE else "sum", left))
        elif kind == K.CALL_EXPR:
            return self.call(cursor, context)
        elif kind == K.ARRAY_SUBSCRIPT_EXPR:
            array, index = list(cursor.get_children())
            self.flow(cursor, context)
            self.visit(array, OTHER)
            return self.visit(index, {"kind": self.subscript(cursor, context),
                                      "to": [self.derived(t, "[#]", None) for t in self.terms(array)]})
        elif kind == K.UNARY_OPERATOR and self.negative(cursor) == "&":
            return self.visit(next(cursor.get_children()), {**context, "kind": "address", "enum": None})
        elif kind == K.RETURN_STMT:
            for child in cursor.get_children():
                self.visit(child, self.returns)
            return
        elif kind == K.SWITCH_STMT:
            children = list(cursor.get_children())
            before, self.switch = self.switch, self.meet("case", children[-2])
            for child in children:
                self.visit(child, OTHER)
            self.switch = before
            return
        elif kind == K.CASE_STMT:
            children = list(cursor.get_children())
            self.visit(children[0], self.switch)
            for child in children[1:]:
                self.visit(child, OTHER)
            return
        elif kind == K.FOR_STMT:
            return self.loop(cursor)
        elif kind == K.INIT_LIST_EXPR:
            return self.initializers(cursor, context)
        elif kind == K.ENUM_DECL:
            self.declare(cursor)
            return
        elif kind == K.CXX_UNARY_EXPR:
            # sizeof: nothing in it is ever used as a number.
            before, self.measured = self.measured, True
            for child in cursor.get_children():
                self.visit(child, OTHER)
            self.measured = before
            return
        elif kind == K.CXX_NEW_EXPR:
            for child in cursor.get_children():
                self.visit(child, {"kind": "size"} if self.bare(child).kind == K.INTEGER_LITERAL else OTHER)
            return
        for child in cursor.get_children():
            self.visit(child, OTHER)

    def sign(self, cursor):
        if self.negative(cursor) not in ("-", "~", "+"):
            return False
        child = next(cursor.get_children(), None)
        return child is not None and self.bare(child).kind == self.K.INTEGER_LITERAL

    def number(self, cursor, context):
        where, sign, literal = self.place(cursor), "", cursor
        if cursor.kind == self.K.UNARY_OPERATOR:
            sign = self.negative(cursor)
            literal = self.bare(next(cursor.get_children()))
        inner = self.place(literal)
        if not where or not inner:
            return
        found = NUMBER.match(self.text(inner[3]), inner[1])
        if not found:
            return
        value = value_of(found.group().decode())
        value = -value if sign == "-" else ~value if sign == "~" else value
        name, plain = self.macro(where)
        if name and plain:
            key = "#" + name
            self.constants[key] = {"name": name, "value": value, "file": where[0], "line": where[2], "enum": None}
            use = cursor.location
            path = self.file(use.file.name) if use.file else None
            if path:
                self.record(self.names, cursor, (path, use.offset, use.line),
                            {"of": key, "name": name, "value": value}, context)
            return
        self.record(self.numbers, cursor, where, {"text": self.text(where[3])[where[1]:found.end()].decode(), "value": value,
                                                  "at": inner[1]}, context)

    def reference(self, cursor, context):
        target = cursor.referenced
        if target is None:
            return
        if target.kind == self.K.ENUM_CONSTANT_DECL:
            parent = target.semantic_parent
            self.declare(parent)
            where = self.place(cursor)
            if where:
                self.record(self.names, cursor, where, {"of": parent.get_usr(), "name": target.spelling,
                                                        "value": target.enum_value}, context)
            return
        if target.kind == self.K.VAR_DECL and self.constant(target):
            where = self.place(cursor)
            if where:
                row = self.constants[target.get_usr()]
                self.record(self.names, cursor, where, {"of": target.get_usr(), "name": target.spelling,
                                                        "value": row["value"]}, context)
            return
        self.flow(cursor, context)

    def flow(self, cursor, context):
        if context["kind"] in ("cmp", "limit", "store", "arg", "return", "case", "index") and context.get("to"):
            for source in self.terms(cursor):
                for target in context["to"]:
                    if source != target:
                        self.flows.setdefault(f"{source}\t{target}\t{context['kind']}", 1)

    def binary(self, cursor, context):
        K = self.K
        left, right = list(cursor.get_children())
        operator = cursor.binary_operator.name
        if operator in COMPARE:
            kind = COMPARE[operator]
            for a, b in ((left, right), (right, left)):
                inner = self.bare(b)
                if inner.kind == K.BINARY_OPERATOR and inner.binary_operator.name == "And" and \
                        self.bare(a).kind == K.INTEGER_LITERAL:
                    self.visit(a, self.meet("flag", next(inner.get_children())))
                    return self.visit(b, OTHER)
            self.visit(left, self.meet(kind, right))
            self.visit(right, self.meet(kind, left))
        elif operator in STORE:
            self.visit(left, OTHER)
            self.visit(right, self.meet("letter" if self.letter(left.type) and self.bare(left).kind in (
                K.ARRAY_SUBSCRIPT_EXPR, K.UNARY_OPERATOR, K.CALL_EXPR) else "store", left))
        elif operator == "Comma":
            self.visit(left, OTHER)
            self.visit(right, context)
        elif operator in ("LAnd", "LOr"):
            self.visit(left, OTHER)
            self.visit(right, OTHER)
        else:
            kind = "mask" if operator in MASK else "shift" if operator in ("Shl", "Shr") else "sum"
            self.visit(left, self.meet(kind, right))
            self.visit(right, self.meet(kind, left))

    def call(self, cursor, context):
        K, target = self.K, cursor.referenced
        self.flow(cursor, context)
        arguments = list(cursor.get_arguments())
        parameters = []
        if target is not None and target.kind in (K.FUNCTION_DECL, K.CXX_METHOD, K.CONSTRUCTOR, K.CONVERSION_FUNCTION,
                                                 K.FUNCTION_TEMPLATE):
            parameters = list(target.get_arguments())
        name = target.spelling if target is not None else ""
        held = {argument.hash for argument in arguments}
        for child in cursor.get_children():
            if child.hash not in held:
                self.visit(child, OTHER)
        if name in ("max", "min", "clamp"):
            for i, argument in enumerate(arguments):
                others = [t for j, other in enumerate(arguments) if j != i for t in self.terms(other)]
                self.visit(argument, {"kind": "limit", "to": others + context.get("to", []), "enum": None})
            return
        if name in ("operator==", "operator!=", "operator<", "operator>", "operator<=", "operator>=") and len(arguments) == 2:
            kind = "cmp" if name[8:] in ("==", "!=") else "limit"
            self.visit(arguments[0], self.meet(kind, arguments[1]))
            self.visit(arguments[1], self.meet(kind, arguments[0]))
            return
        if name == "operator[]" and len(arguments) == 2:
            self.visit(arguments[0], OTHER)
            self.visit(arguments[1], {"kind": self.subscript(cursor, context),
                                      "to": [self.derived(t, "[#]", None) for t in self.terms(arguments[0])]})
            return
        for i, argument in enumerate(arguments):
            if argument is None or argument.kind.is_invalid():
                continue
            if i < len(parameters):
                parameter = parameters[i]
                key = f"{target.canonical.get_usr()}#{i}"
                if key not in self.seen:
                    where = self.place(target)
                    self.seen[key] = [f"{self.qualified(target)}({parameter.spelling or i})", parameter.type.spelling,
                                      self.enum_of(parameter.type), where[0] if where else None, where[2] if where else 0, "ARG"]
                # The body calls the same thing by the name of its parameter.
                if target.is_definition() or target.get_definition():
                    own = list((target.get_definition() or target).get_arguments())
                    if i < len(own):
                        self.flows.setdefault(f"{key}\t{self.term(own[i], own[i].type)}\targ", 1)
                self.visit(argument, {"kind": "arg", "to": [key], "enum": self.enum_of(parameter.type)})
            else:
                key = (target.canonical.get_usr() if target is not None else "?") + f"#{i}"
                self.seen.setdefault(key, [f"{name or '?'}({i})", "", None, None, 0, "ARG"])
                self.visit(argument, {"kind": "arg", "to": [key], "enum": None})

    def subscript(self, cursor, context):
        """`letter` in a text, `address` where the elements begin, else `index`."""
        if self.letter(cursor.type):
            return "letter"
        return "address" if context["kind"] == "address" else "index"

    def letter(self, kind):
        return kind.get_canonical().kind.name in ("CHAR_S", "SCHAR", "UCHAR", "CHAR_U", "LVALUEREFERENCE") and \
            "char" in kind.get_canonical().spelling and "std::" not in kind.get_canonical().spelling

    def loop(self, cursor):
        """`for (int i = 0; ...)`: where it begins is marked apart."""
        children = list(cursor.get_children())
        for i, child in enumerate(children):
            before, self.beginning = self.beginning, i == 0 and i < len(children) - 1
            self.visit(child, OTHER)
            self.beginning = before

    def initializers(self, cursor, context):
        kind = cursor.type.get_canonical()
        children = list(cursor.get_children())
        T = self.ci.TypeKind
        written = [child for child in children if self.place(child)]
        while len(written) == 1 and self.bare(written[0]).kind == self.K.INIT_LIST_EXPR:
            written = [child for child in self.bare(written[0]).get_children() if self.place(child)]
        if len(written) == 1 and self.bare(written[0]).kind == self.K.INTEGER_LITERAL and kind.kind in (
                T.RECORD, T.CONSTANTARRAY):
            # `= {0}`: a record or table of zeros.
            return self.visit(written[0], {**context, "kind": "zeros", "enum": None})
        if kind.kind == T.RECORD:
            fields = list(kind.get_fields())
            for i, child in enumerate(children):
                if i < len(fields):
                    self.visit(child, {"kind": "store", "to": [self.term(fields[i], fields[i].type)],
                                       "enum": self.enum_of(fields[i].type)})
                else:
                    self.visit(child, OTHER)
        elif kind.kind in (T.CONSTANTARRAY, T.INCOMPLETEARRAY):
            element = kind.get_array_element_type()
            inner = {**context, "kind": "table", "to": [self.derived(t, "[]", element) for t in context.get("to", [])],
                     "enum": self.enum_of(element)}
            for child in children:
                self.visit(child, inner)
        else:
            for child in children:
                self.visit(child, context)

    def variable(self, cursor):
        K = self.K
        self.constant(cursor)
        key = self.term(cursor, cursor.type)
        begin = self.beginning
        for child in cursor.get_children():
            if child.kind.is_expression():
                size = cursor.type.kind in (self.ci.TypeKind.CONSTANTARRAY,) and self.bare(child).kind == K.INTEGER_LITERAL
                self.visit(child, {"kind": "size" if size else "begin" if begin else "store", "to": [key],
                                   "enum": self.enum_of(cursor.type)})
            else:
                self.visit(child, OTHER)

    def declarations(self, cursor):
        K, kind = self.K, cursor.kind
        if kind in (K.FUNCTION_DECL, K.CXX_METHOD, K.CONSTRUCTOR, K.DESTRUCTOR, K.CONVERSION_FUNCTION, K.FUNCTION_TEMPLATE):
            before = self.function, self.returns
            self.function = self.qualified(cursor)
            self.returns = {"kind": "return", "to": [self.term(cursor, cursor.result_type)],
                            "enum": self.enum_of(cursor.result_type)}
            member = None
            for i, child in enumerate(cursor.get_children()):
                if child.kind == K.PARM_DECL:
                    self.term(child, child.type)
                    for inner in child.get_children():
                        if inner.kind.is_expression():
                            self.visit(inner, {"kind": "store", "to": [self.term(child, child.type)],
                                               "enum": self.enum_of(child.type)})
                elif child.kind == K.MEMBER_REF:
                    member = child.referenced
                elif child.kind.is_expression() and member is not None:
                    self.visit(child, {"kind": "store", "to": [self.term(member, member.type)],
                                       "enum": self.enum_of(member.type)})
                    member = None
                else:
                    self.visit(child, OTHER)
            self.function, self.returns = before
            return True
        if kind == K.VAR_DECL:
            self.variable(cursor)
            return True
        if kind == K.FIELD_DECL:
            key = self.term(cursor, cursor.type)
            for child in cursor.get_children():
                if child.kind.is_expression():
                    bits = cursor.is_bitfield() and self.bare(child).kind == K.INTEGER_LITERAL
                    self.visit(child, {"kind": "size" if bits or "[" in cursor.type.spelling else "store", "to": [key],
                                       "enum": self.enum_of(cursor.type)})
            return True
        return False

    def read(self):
        self.switch = self.returns = OTHER
        self.beginning = self.measured = False
        K = self.K
        plain = self.visit

        def visit(cursor, context):
            if cursor.kind.is_declaration() and cursor.kind != K.ENUM_DECL and self.declarations(cursor):
                return
            plain(cursor, context)

        self.visit = visit
        for cursor in self.tu.cursor.get_children():
            path = cursor.location.file
            if path is None or not self.file(path.name):
                continue
            self.visit(cursor, OTHER)
        return {"numbers": self.numbers, "names": self.names, "flows": sorted(self.flows), "enums": self.enums,
                "constants": self.constants, "terms": self.seen}


OTHER = {"kind": "other", "to": [], "enum": None}


# ------------------------------------------------------------------ units

def library():
    import clang.cindex as ci
    if not ci.Config.loaded:
        ci.Config.set_library_path(os.environ.get("LIBCLANG_PATH") or sys.exit("LIBCLANG_PATH is not set: use `nix develop .#era`"))
    lib = ci.conf.lib
    lib.clang_getSpellingLocation.argtypes = [ci.SourceLocation, ctypes.POINTER(ci.c_object_p)] + [ctypes.POINTER(ctypes.c_uint)] * 3
    lib.clang_getSpellingLocation.restype = None
    lib.clang_Cursor_Evaluate.argtypes, lib.clang_Cursor_Evaluate.restype = [ci.Cursor], ctypes.c_void_p
    lib.clang_EvalResult_getKind.argtypes = [ctypes.c_void_p]
    lib.clang_EvalResult_getAsInt.argtypes = [ctypes.c_void_p]
    lib.clang_EvalResult_dispose.argtypes = [ctypes.c_void_p]
    return ci


def digest(path):
    try:
        return hashlib.sha1((ROOT / path).read_bytes()).hexdigest()
    except OSError:
        return ""


def extract(job):
    source, arguments, setting = job
    target = CACHE / f"{source.replace('/', '+')}.{setting}.json"
    arguments = [a.replace("HOMM3_FIX_BUGS=0", f"HOMM3_FIX_BUGS={setting}") for a in arguments]
    mark = hashlib.sha1((" ".join(arguments) + digest(Path(__file__).relative_to(ROOT))).encode()).hexdigest()
    if target.exists():
        old = json.loads(target.read_text())
        if old["mark"] == mark and all(digest(path) == value for path, value in old["files"].items()):
            return source, None
    sys.setrecursionlimit(20000)
    ci = library()
    tu = ci.Index.create().parse(str(ROOT / source), args=arguments)
    errors = [str(d) for d in tu.diagnostics if d.severity >= ci.Diagnostic.Error]
    if errors:
        return source, errors[:5]
    files = {source: digest(source)}
    for include in tu.get_includes():
        try:
            path = str(Path(include.include.name).resolve().relative_to(ROOT))
        except ValueError:
            continue
        files[path] = digest(path)
    facts = Unit(ci, tu).read()
    target.parent.mkdir(parents=True, exist_ok=True)
    target.write_text(json.dumps({"mark": mark, "files": files, **facts}, separators=(",", ":")))
    return source, None


def refresh(jobs=8):
    """Facts for every unit, with the optional bug fixes off, and also with
    them on where a unit has some."""
    work = []
    for source, arguments in commands().items():
        if source.startswith(("tests/", "src/ResourceManager/clang_vc6")):
            continue
        work.append((source, arguments, 0))
        if b"HOMM3_FIX_BUGS" in (ROOT / source).read_bytes():
            work.append((source, arguments, 1))
    failed = []
    with ProcessPoolExecutor(jobs) as pool:
        for source, errors in pool.map(extract, work, chunksize=2):
            if errors:
                failed.append((source, errors))
    if failed:
        sys.exit("\n".join(f"{source}: {error}" for source, errors in failed for error in errors))
    return [CACHE / f"{source.replace('/', '+')}.{setting}.json" for source, _, setting in work]


def load(jobs=8):
    """The facts of all units as one table each."""
    out = {key: {} for key in ("numbers", "names", "enums", "constants", "terms", "flows")}
    for path in refresh(jobs):
        facts = json.loads(path.read_text())
        for key in ("numbers", "names", "enums", "constants", "terms"):
            table = out[key]
            for name, row in facts[key].items():
                table.setdefault(name, row)
        for flow in facts["flows"]:
            out["flows"][flow] = 1
    return out


if __name__ == "__main__":
    result = extract((sys.argv[1], commands()[sys.argv[1]], 0))
    print(result)

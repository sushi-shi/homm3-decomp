"""homm3 default-args - forwarding overloads that were default arguments.

`heroWindowManager::UpdateScreen()` stood in the tree as an in-class overload
forwarding to `UpdateScreen(0, 0, 800, 600)`. Retail has one function whose
four parameters carry default arguments (docs/vc6/inliner.md, "A forwarding
overload is not a default argument"). The two spellings are one program and
different bytes: the overload is an inline callee with its own cost and its
own call site in VC6's inline budget, the default arguments add nothing but
the constants at the call. This module parses every unit of the three images
with libclang and lists the places where the same question is open:

  homm3 default-args extract [--images KEYS] [--jobs N] [UNIT...]
        Refresh the cached facts (build/default-args/<image>/, keyed by the
        unit's quoted-include closure and its clang arguments): every
        function declaration with its parameters and default arguments, the
        forwarding shape of each one-call body, and every call site with the
        constants it writes.

  homm3 default-args forwarders [--all] [--name S] [--json] [--limit N]
        Kind a. A function whose body is one call to an overload of its own
        name, passing its parameters through in order and constants for the
        rest. Graded by native evidence:
          A  a native build declares only the long signature (Dreamcast's
             CodeView method list, Loki's g++ symbols): default arguments
          B  no native build names the short form and retail has no body
          C  a native build declares both forms: needs the reason it differs
          D  retail (a VA claim) or Mac (a MAC_ADDRESS claim) has the short
             form's body: an overload (shown with --all)

  homm3 default-args uniform [--min-sites N] [--name S] [--json] [--limit N]
        Kind b. Functions every one of whose call sites, in every image,
        writes the same constant for a trailing parameter. Rows with an
        overload of the same name or with a default the callers spell out
        come first; without either the declaration changes no byte.

  homm3 default-args reverse [--name S] [--json]
        Kind c. Functions declared with default arguments where a native
        build declares both the long signature and a shorter one the
        defaults cover: two overloads there.

  homm3 default-args missing [--kind overload|signature] [--source S] [--json]
        Kind c, widened. Signatures a native build declares for a name the
        tree declares, which none of the tree's overloads accepts (default
        arguments counted; a parameter is compared as an address or a
        value). `overload`: the native build has more overloads than the
        tree, usually an inline one Dreamcast never emitted (`no body`):
        the tree's callers then write its body out, or nothing calls it.
        `signature`: as many or fewer, so a parameter list changed.

  homm3 default-args wrappers [--unproven] [--name S] [--json] [--limit N]
        Kind d. One-call bodies that are not default arguments in disguise:
        a wrapper that reorders or drops its parameters or puts a constant
        ahead of one, a call to another name with constants, a constructor
        that forwards to an initializer with constants. `--unproven` keeps
        those no address claim, virtual slot or native symbol names.

Evidence columns. `dc-methods` are the signatures of that name in the
Dreamcast class's CodeView method list (declared methods, emitted or not);
`dc-bodies` the emitted Dreamcast procedures; `loki` the Loki map editor's
g++ symbols (emitted functions only: an inline overload leaves none). Every
row is a lead: Dreamcast and Loki are older builds, and a native build that
names only the long form says the short one was not a separate declaration
there, not what Complete's source held. The retail comparison under VC6 is
the verdict.
"""
from __future__ import annotations

import argparse
from collections import defaultdict
from concurrent.futures import ProcessPoolExecutor
from dataclasses import dataclass, field
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys

from homm3.core.claim_macros import LOC_LINE_RE

FACTS_VERSION = 5
FACTS_DIR = "build/default-args"
UNITS = {"game": "config/units.toml", "h3maped": "config/units.h3maped.toml",
         "h3ccmped": "config/units.h3ccmped.toml"}
LOKI_SYMBOLS = ("orig/editors/loki-1.0/h3maped.dynsym.tsv",)

FUNCTION_KINDS = ("FUNCTION_DECL", "CXX_METHOD", "CONSTRUCTOR", "DESTRUCTOR",
                  "FUNCTION_TEMPLATE", "CONVERSION_FUNCTION")


# --------------------------------------------------------------------------
# libclang scan

class Scanner:
    """Declarations, forwarding bodies and call sites of one translation unit."""

    def __init__(self, ci, relative):
        from homm3.analysis.helper_search import Builder, _evaluator
        self.ci = ci
        self.relative = relative
        self.K = K = ci.CursorKind
        self.names = Builder(ci, relative)
        self.evaluate = _evaluator(ci)
        self.transparent = {K.UNEXPOSED_EXPR, K.PAREN_EXPR}
        self.casts = {K.CSTYLE_CAST_EXPR, K.CXX_STATIC_CAST_EXPR,
                      K.CXX_REINTERPRET_CAST_EXPR, K.CXX_CONST_CAST_EXPR,
                      K.CXX_FUNCTIONAL_CAST_EXPR}
        self.noise = {K.TYPE_REF, K.TEMPLATE_REF, K.NAMESPACE_REF, K.OVERLOADED_DECL_REF}
        self.functions = {getattr(K, name) for name in FUNCTION_KINDS}
        self.records = {K.CLASS_DECL, K.STRUCT_DECL, K.UNION_DECL, K.CLASS_TEMPLATE,
                        K.CLASS_TEMPLATE_PARTIAL_SPECIALIZATION}
        self.literals = {K.INTEGER_LITERAL, K.CHARACTER_LITERAL, K.CXX_BOOL_LITERAL_EXPR,
                         K.CXX_NULL_PTR_LITERAL_EXPR, K.GNU_NULL_EXPR}
        try:
            self._inlined = ci.conf.lib.clang_Cursor_isFunctionInlined
        except AttributeError:
            self._inlined = None
        self.declarations: list = []
        self.calls: list = []

    # expressions ---------------------------------------------------------
    def _kids(self, cursor) -> list:
        return [c for c in cursor.get_children() if c.kind not in self.noise]

    def unwrap(self, cursor, casts: bool = False):
        skip = self.transparent | self.casts if casts else self.transparent
        while cursor.kind in skip:
            kids = self._kids(cursor)
            if len(kids) != 1:
                break
            cursor = kids[0]
        return cursor

    def text(self, cursor) -> str:
        try:
            tokens = [t.spelling for t in cursor.get_tokens()]
        except Exception:
            return ""
        out = ""
        for token in tokens:
            if out and (out[-1].isalnum() or out[-1] == "_") \
                    and (token[0].isalnum() or token[0] == "_"):
                out += " "
            out += token
        return out

    def _pure(self, cursor, depth: int = 0) -> bool:
        """No variable, call or member read below: a constant expression."""
        K = self.K
        if depth > 12:
            return False
        kind = cursor.kind
        if kind in self.literals:
            return True
        if kind == K.DECL_REF_EXPR:
            ref = cursor.referenced
            return ref is not None and ref.kind == K.ENUM_CONSTANT_DECL
        if kind in self.transparent or kind in self.casts or kind in (
                K.UNARY_OPERATOR, K.BINARY_OPERATOR, K.CXX_UNARY_EXPR):
            kids = self._kids(cursor)
            if kind == K.CXX_UNARY_EXPR:                    # sizeof
                return True
            return bool(kids) and all(self._pure(k, depth + 1) for k in kids)
        return False

    def constant(self, cursor):
        """[kind, value, text] of a constant argument, or None.

        `i` integers (enumerators, Booleans, characters and null included),
        `f` floating literals, `s` string literals."""
        K = self.K
        inner = self.unwrap(cursor, casts=True)
        if inner.kind == K.FLOATING_LITERAL:
            return ["f", self.text(inner), self.text(cursor)]
        if inner.kind == K.UNARY_OPERATOR:
            kids = self._kids(inner)
            if len(kids) == 1 and self.unwrap(kids[0], casts=True).kind == K.FLOATING_LITERAL:
                return ["f", self.text(inner), self.text(cursor)]
        if inner.kind == K.STRING_LITERAL:
            return ["s", inner.spelling, self.text(cursor)]
        if inner.kind in (K.CXX_NULL_PTR_LITERAL_EXPR, K.GNU_NULL_EXPR):
            return ["i", 0, self.text(cursor) or "NULL"]
        if not self._pure(cursor):
            return None
        value = self.evaluate(cursor)
        if value is None:
            value = self.evaluate(inner)
        if value is None and inner.kind == K.DECL_REF_EXPR and inner.referenced is not None:
            value = inner.referenced.enum_value
        if value is None:
            return None
        return ["i", int(value), self.text(cursor)]

    # declarations --------------------------------------------------------
    def declaration(self, cursor) -> dict | None:
        K = self.K
        start = cursor.extent.start
        if start.file is None:
            return None
        path = self.relative(start.file.name)
        if path is None:
            return None
        params = []
        body = None
        initializers = 0
        for child in cursor.get_children():
            if child.kind == K.PARM_DECL:
                default = None
                written = self._default_offset(child)
                for sub in child.get_children():
                    if written is not None and sub.kind.is_expression() \
                            and sub.extent.start.offset > written:
                        default = self.constant(sub) or ["x", None, self.text(sub)]
                params.append({"name": child.spelling, "type": child.type.spelling,
                               "default": default,
                               "key": f"{child.spelling}@{child.location.offset}"})
            elif child.kind == K.COMPOUND_STMT:
                body = child
            elif child.kind == K.MEMBER_REF or (cursor.kind == K.CONSTRUCTOR
                                                 and child.kind.is_expression()):
                initializers += 1
        semantic = cursor.semantic_parent
        lexical = cursor.lexical_parent
        try:
            mangled = cursor.mangled_name or ""
        except Exception:
            mangled = ""
        inline = False
        if self._inlined is not None:
            try:
                inline = bool(self._inlined(cursor))
            except Exception:
                inline = False
        row = {
            "usr": cursor.get_usr(),
            "name": self.names.qualified(cursor),
            "display": cursor.displayname,
            "mangled": mangled,
            "kind": cursor.kind.name,
            "file": path,
            "line": start.line,
            "definition": bool(cursor.is_definition()),
            "method": semantic is not None and semantic.kind in self.records,
            "in_class": lexical is not None and lexical.kind in self.records,
            "inline": inline,
            "static": cursor.kind == K.CXX_METHOD and cursor.is_static_method(),
            "virtual": cursor.kind in (K.CXX_METHOD, K.DESTRUCTOR)
            and cursor.is_virtual_method(),
            "const": cursor.kind == K.CXX_METHOD and cursor.is_const_method(),
            "variadic": cursor.type.kind == self.ci.TypeKind.FUNCTIONPROTO
            and cursor.type.is_function_variadic(),
            "result": cursor.result_type.spelling,
            "params": [{k: p[k] for k in ("name", "type", "default")} for p in params],
        }
        if body is not None:
            keys = {p["key"]: index for index, p in enumerate(params)}
            row["forward"] = self.forward(body, keys) if not initializers else None
            for child in cursor.get_children():         # body and initializers
                if child.kind != K.PARM_DECL:
                    self.walk_calls(child, row["usr"])
        return row

    @staticmethod
    def _default_offset(parameter) -> int | None:
        """Offset of the `=` that starts a parameter's default argument. An
        array bound or a template argument in the parameter's type is an
        expression child too, so the `=` decides."""
        depth = 0
        try:
            tokens = list(parameter.get_tokens())
        except Exception:
            return None
        for token in tokens:
            text = token.spelling
            if text in ("(", "[", "<"):
                depth += 1
            elif text in (")", "]", ">"):
                depth -= 1
            elif text == ">>":
                depth -= 2
            elif text == "=" and depth == 0:
                return token.extent.start.offset
        return None

    def argument(self, cursor, keys: dict) -> list:
        """`["p", index]`, `["c", kind, value, text]`, `["this"]`, `["x", text]`."""
        K = self.K
        inner = self.unwrap(cursor)
        if inner.kind == K.DECL_REF_EXPR and inner.referenced is not None \
                and inner.referenced.kind == K.PARM_DECL:
            ref = inner.referenced
            key = f"{ref.spelling}@{ref.location.offset}"
            if key in keys:
                return ["p", keys[key]]
        if inner.kind == K.CXX_THIS_EXPR:
            return ["this"]
        constant = self.constant(cursor)
        if constant is not None:
            return ["c", *constant]
        return ["x", self.text(cursor)[:60]]

    def _call_parts(self, call):
        """(callee declaration, object cursor or None, written arguments)."""
        K = self.K
        ref = call.referenced
        usr = ref.get_usr()
        receiver = None
        arguments = []
        seen = ref.kind == K.CONSTRUCTOR
        for child in self._kids(call):
            inner = self.unwrap(child)
            if not seen and inner.kind in (K.DECL_REF_EXPR, K.MEMBER_REF_EXPR) \
                    and inner.referenced is not None and inner.referenced.get_usr() == usr:
                seen = True
                if inner.kind == K.MEMBER_REF_EXPR:
                    base = self._kids(inner)
                    receiver = base[0] if base else None
                continue
            if self._written(call, child):
                arguments.append(child)
        return ref, receiver, arguments

    @staticmethod
    def _written(call, argument) -> bool:
        """libclang lists a defaulted argument as a child of the call with the
        default expression's own location (or none): not a written argument."""
        outer, inner = call.extent, argument.extent
        if inner.start.file is None or outer.start.file is None:
            return False
        return inner.start.file.name == outer.start.file.name \
            and outer.start.offset <= inner.start.offset <= outer.end.offset \
            and inner.end.offset <= outer.end.offset

    def forward(self, body, keys: dict) -> dict | None:
        """The one call a body consists of, or None."""
        K = self.K
        statements = [c for c in self._kids(body) if c.kind != K.NULL_STMT]
        if len(statements) != 1:
            return None
        statement = statements[0]
        returns = statement.kind == K.RETURN_STMT
        if returns:
            kids = self._kids(statement)
            if len(kids) != 1:
                return None
            statement = kids[0]
        call = self.unwrap(statement)
        cast = False
        if call.kind in self.casts:
            cast = True
            call = self.unwrap(call, casts=True)
        if call.kind != K.CALL_EXPR or call.referenced is None:
            return None
        ref, receiver, arguments = self._call_parts(call)
        if receiver is None:
            target = "self"
        elif self.unwrap(receiver).kind == K.CXX_THIS_EXPR:
            target = "self"
        else:
            target = self.text(receiver)[:60] or "?"
        return {"usr": ref.get_usr(), "name": self.names.qualified(ref),
                "kind": ref.kind.name, "returns": returns, "cast": cast,
                "object": target,
                "args": [self.argument(a, keys) for a in arguments]}

    def walk_calls(self, root, caller: str) -> None:
        K = self.K
        pending = [root]
        while pending:
            cursor = pending.pop()
            if cursor.kind == K.CALL_EXPR and cursor.referenced is not None:
                ref = cursor.referenced
                where = ref.location
                if where.file is not None and self.relative(where.file.name) is not None \
                        and ref.kind in self.functions:
                    _ref, _receiver, arguments = self._call_parts(cursor)
                    start = cursor.extent.start
                    path = self.relative(start.file.name) if start.file is not None else None
                    if path is not None:
                        self.calls.append({
                            "callee": ref.get_usr(), "caller": caller, "file": path,
                            "line": start.line, "offset": start.offset,
                            "args": [self.constant(a) for a in arguments]})
            pending.extend(cursor.get_children())

    def scan(self, unit) -> None:
        K = self.K
        containers = self.records | {K.NAMESPACE, K.LINKAGE_SPEC, K.UNEXPOSED_DECL}
        pending = list(unit.cursor.get_children())
        while pending:
            cursor = pending.pop()
            location = cursor.location
            if location.file is None or self.relative(location.file.name) is None:
                continue
            if cursor.kind in self.functions:
                row = self.declaration(cursor)
                if row is not None:
                    self.declarations.append(row)
            elif cursor.kind in containers:
                pending.extend(cursor.get_children())
            elif cursor.kind in (K.VAR_DECL, K.FIELD_DECL):
                self.walk_calls(cursor, "")


def scan_unit(ci, source: Path, arguments, root: Path, skip=()) -> dict:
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
    scanner = Scanner(ci, relative)
    limit = sys.getrecursionlimit()
    sys.setrecursionlimit(max(limit, 20000))
    try:
        scanner.scan(unit)
    finally:
        sys.setrecursionlimit(limit)
    return {"errors": len(errors), "first_errors": errors[:5],
            "declarations": scanner.declarations, "calls": scanner.calls}


# --------------------------------------------------------------------------
# Extraction driver (one child process per image, like helper-search)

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
                 "declarations": [], "calls": []}
    facts["fingerprint"] = mark
    facts["source"] = str(Path(source).relative_to(root))
    Path(out).parent.mkdir(parents=True, exist_ok=True)
    temporary = f"{out}.{os.getpid()}.tmp"
    with open(temporary, "w", encoding="utf-8") as handle:
        json.dump(facts, handle, separators=(",", ":"))
    os.replace(temporary, out)
    return facts["source"], facts["errors"], len(facts["calls"])


def facts_path(root: Path, image: str, source: str) -> Path:
    return root / FACTS_DIR / image / (source.replace("/", "__") + ".json")


def _fingerprint(closure: str, arguments) -> str:
    text = f"{FACTS_VERSION}\0{' '.join(map(str, arguments))}\0{closure}"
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
        out = facts_path(root, image, source)
        if out.is_file():
            try:
                with open(out, encoding="utf-8") as handle:
                    head = handle.read(4096)
                if f'"fingerprint":"{mark}"' in head or \
                        json.loads(out.read_text(encoding="utf-8")).get("fingerprint") == mark:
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
        command = [sys.executable, "-m", "homm3.analysis.default_args", "extract",
                   "--image-run", image, "--jobs", str(jobs), *only]
        status |= subprocess.run(command, env=environment, cwd=root).returncode
    return status


# --------------------------------------------------------------------------
# Model

@dataclass
class Function:
    usr: str
    name: str
    display: str = ""
    mangled: str = ""
    kind: str = "FUNCTION_DECL"
    result: str = "void"
    params: list = field(default_factory=list)       # [{"name", "type"}]
    defaults: dict = field(default_factory=dict)     # index -> [kind, value, text]
    declared: tuple | None = None                    # (file, line) of a declaration
    defined: tuple | None = None                     # (file, line) of the definition
    method: bool = False
    in_class: bool = False                           # defined inside its class
    inline: bool = False
    static: bool = False
    virtual: bool = False
    const: bool = False
    variadic: bool = False
    forward: dict | None = None
    images: set = field(default_factory=set)
    va: int | None = None
    dc: int | None = None
    mac: int | None = None

    @property
    def where(self) -> str:
        place = self.defined or self.declared
        return f"{place[0]}:{place[1]}" if place else "?"

    @property
    def arity(self) -> int:
        return len(self.params)

    @property
    def first_default(self) -> int:
        """Index of the first defaulted parameter (arity when none)."""
        return min(self.defaults, default=self.arity)


@dataclass
class Site:
    callee: str
    caller: str
    file: str
    line: int
    args: list                                       # [kind, value, text] | None each
    images: set = field(default_factory=set)
    units: set = field(default_factory=set)

    @property
    def where(self) -> str:
        return f"{self.file}:{self.line}"


@dataclass
class Model:
    functions: dict = field(default_factory=dict)    # usr -> Function
    sites: dict = field(default_factory=lambda: defaultdict(list))  # callee usr -> [Site]

    def overloads(self, function: Function) -> list:
        return [other for other in self.by_name().get(function.name, ())
                if other.usr != function.usr]

    def by_name(self) -> dict:
        if not hasattr(self, "_by_name"):
            table = defaultdict(list)
            for function in self.functions.values():
                table[function.name].append(function)
            self._by_name = table
        return self._by_name

    def add_declaration(self, row: dict, image: str = "game") -> Function:
        function = self.functions.get(row["usr"])
        if function is None:
            function = Function(usr=row["usr"], name=row["name"])
            self.functions[row["usr"]] = function
            self.__dict__.pop("_by_name", None)
        function.images.add(image)
        for name in ("display", "mangled", "kind", "result"):
            if row.get(name):
                setattr(function, name, row[name])
        for name in ("method", "static", "virtual", "const", "variadic"):
            if row.get(name):
                setattr(function, name, True)
        params = row.get("params", [])
        if len(params) >= len(function.params):
            named = [{"name": p.get("name") or (function.params[i]["name"]
                                                 if i < len(function.params) else ""),
                      "type": p.get("type", "")} for i, p in enumerate(params)]
            function.params = named
        for index, param in enumerate(params):
            if param.get("default") is not None:
                function.defaults[index] = param["default"]
        place = (row.get("file", "?"), row.get("line", 0))
        if row.get("definition"):
            function.defined = place
            function.in_class = bool(row.get("in_class"))
            function.inline = bool(row.get("inline")) or function.in_class
            function.forward = row.get("forward")
        elif function.declared is None:
            function.declared = place
        return function

    def add_call(self, row: dict, image: str = "game", unit: str = "") -> None:
        bucket = self.sites[row["callee"]]
        key = (row["file"], row.get("offset", row["line"]))
        index = self.__dict__.setdefault("_site_keys", {})
        site = index.get((row["callee"], key))
        if site is None:
            site = Site(row["callee"], row.get("caller", ""), row["file"], row["line"],
                        row["args"])
            index[(row["callee"], key)] = site
            bucket.append(site)
        site.images.add(image)
        if unit:
            site.units.add(unit)


_CLAIM = re.compile(r"^(VA|DC_ADDRESS|MAC_ADDRESS)(?:\(|_AT\(\s*\w+\s*,)\s*(0x[0-9a-fA-F]+)")
_MACRO_LINE = re.compile(r"^[A-Z_][A-Z0-9_]*\(.*\)$")


def claims(lines: list[str], line: int) -> dict:
    """Address claims on the definition that starts at `line` (1-based).

    The claim macros expand to attributes, so the definition's extent can
    start at its first macro line or just below the last one. `VA_AT(image,
    ...)` (a shared unit's body in another image) counts as a retail body."""
    found: dict = {}

    def take(text: str) -> bool:
        match = _CLAIM.match(text)
        if match:
            found.setdefault(match.group(1), int(match.group(2), 16))
        return bool(match)

    index = line - 1
    while 0 <= index < len(lines) and (take(lines[index].strip())
                                       or LOC_LINE_RE.match(lines[index])):
        index += 1  # DC_LOC(line, size) is evidence inside the block, not a claim
    index = line - 2
    while 0 <= index < len(lines):
        text = lines[index].strip()
        if not (take(text) or text.startswith("//") or text.startswith("template")
                or _MACRO_LINE.match(text) or LOC_LINE_RE.match(text)):
            break
        index -= 1
    return found


def load(root: Path, images=None) -> Model:
    model = Model()
    for image in images or UNITS:
        directory = root / FACTS_DIR / image
        if not directory.is_dir():
            continue
        for path in sorted(directory.glob("*.json")):
            data = json.loads(path.read_text(encoding="utf-8"))
            unit = Path(data.get("source", path.stem)).stem
            for row in data["declarations"]:
                model.add_declaration(row, image)
            for row in data["calls"]:
                model.add_call(row, image, unit)
    lines: dict = {}
    for function in model.functions.values():
        if function.defined is None:
            continue
        path = function.defined[0]
        if path not in lines:
            try:
                lines[path] = (root / path).read_text(encoding="latin-1").splitlines()
            except OSError:
                lines[path] = []
        marks = claims(lines[path], function.defined[1])
        function.va = marks.get("VA")
        function.dc = marks.get("DC_ADDRESS")
        function.mac = marks.get("MAC_ADDRESS")
    return model


# --------------------------------------------------------------------------
# Kind a and d: forwarding bodies

def constant_text(constant) -> str:
    """Source spelling of a `[kind, value, text]` constant."""
    if constant is None:
        return "?"
    return constant[2] if len(constant) > 2 and constant[2] else str(constant[1])


def classify_forward(function: Function, callee: Function | None) -> dict | None:
    """How a one-call body relates to its callee.

    `kind`: `overload` (the callee has the function's own name), `rename`
    (another name, parameters passed through unchanged), `constants`
    (another name, constants added), `constructor` (a constructor calling an
    initializer), `delegate` (a call on another object).
    `shape`: `trailing` when the function's parameters are the callee's
    leading parameters in order and every other argument is a constant: only
    that shape is a default argument list. Otherwise `leading-constant`,
    `reordered`, `dropped` or `computed`.
    `convertible`: an overload of trailing shape whose qualifiers agree.
    """
    forward = function.forward
    if not forward:
        return None
    args = forward["args"]
    passed = [a[1] for a in args if a[0] == "p"]
    constants = [(index, a[1:]) for index, a in enumerate(args) if a[0] == "c"]
    computed = [a for a in args if a[0] in ("x", "this")]
    if computed:
        shape = "computed"
    elif len(set(passed)) < len(passed) or sorted(passed) != passed:
        shape = "reordered"
    elif len(passed) < function.arity:
        shape = "dropped"
    elif passed != list(range(len(passed))) or \
            [a[0] for a in args[:len(passed)]] != ["p"] * len(passed):
        shape = "leading-constant"
    else:
        shape = "trailing"
    same_name = forward["name"] == function.name and forward["usr"] != function.usr
    if forward["object"] != "self":
        kind = "delegate"
    elif same_name:
        kind = "overload"
    elif function.kind == "CONSTRUCTOR":
        kind = "constructor"
    elif constants or shape != "trailing":
        kind = "constants"
    else:
        kind = "rename"
    blockers = []
    if kind == "overload" and shape == "trailing":
        if not constants:
            blockers.append("no constant argument")
        if forward.get("cast"):
            blockers.append("result is cast")
        if callee is not None:
            if callee.result != function.result:
                blockers.append(f"result {function.result} vs {callee.result}")
            if callee.static != function.static:
                blockers.append("static differs")
            if callee.const != function.const:
                blockers.append("const differs")
            if function.virtual or callee.virtual:
                blockers.append("virtual")
            if len(args) < callee.first_default:
                blockers.append("callee arguments missing")
            for index in range(len(passed)):
                if index < callee.arity and index < function.arity and \
                        callee.params[index]["type"] != function.params[index]["type"]:
                    blockers.append(f"parameter {index} type differs")
                    break
    return {"kind": kind, "shape": shape, "constants": constants,
            "convertible": kind == "overload" and shape == "trailing" and not blockers,
            "blockers": blockers}


def default_declaration(function: Function, callee: Function) -> str:
    """The callee's parameter list with the forwarder's constants as defaults."""
    forward = function.forward
    parts = []
    for index, param in enumerate(callee.params):
        text = f"{param['type']} {param['name']}".strip()
        if index < len(forward["args"]) and forward["args"][index][0] == "c":
            text += f" = {constant_text(forward['args'][index][1:])}"
        elif index in callee.defaults:
            text += f" = {constant_text(callee.defaults[index])}"
        parts.append(text)
    return f"{callee.result} {callee.name.split('::')[-1]}({', '.join(parts)})"


# --------------------------------------------------------------------------
# Native evidence

def split_parameters(text: str) -> list[str]:
    """Top-level comma split of a parameter list's inside."""
    text = text.strip()
    if text in ("", "void"):
        return []
    out, depth, start = [], 0, 0
    for index, char in enumerate(text):
        if char in "(<[":
            depth += 1
        elif char in ")>]":
            depth -= 1
        elif char == "," and depth == 0:
            out.append(text[start:index].strip())
            start = index + 1
    out.append(text[start:].strip())
    return out


def demangled_signature(demangled: str) -> tuple[str, list[str]] | None:
    """`A::f(int, char const *)` -> ("A::f", ["int", "char const *"])."""
    if "(" not in demangled or not demangled.endswith(")") and ") const" not in demangled:
        return None
    depth = 0
    close = demangled.rfind(")")
    for index in range(close, -1, -1):
        char = demangled[index]
        if char == ")":
            depth += 1
        elif char == "(":
            depth -= 1
            if depth == 0:
                name = demangled[:index].strip()
                if " " in name and "operator" not in name:
                    name = name.rsplit(" ", 1)[-1]
                return name, split_parameters(demangled[index + 1:close])
    return None


def name_key(name: str) -> str:
    return name.replace(" ", "").casefold()


class Native:
    """Overload sets the native builds name."""

    def __init__(self, dc_methods=None, dc_bodies=None, loki=None, dc_names=None):
        self.dc_methods = dc_methods or {}    # key -> [[parameter types]]
        self.dc_bodies = dc_bodies or {}      # key -> [(offset, [parameter names], size)]
        self.loki = loki or {}                # key -> [[parameter types]]
        self.dc_names = dc_names or {}        # dc offset -> qualified name

    @classmethod
    def read(cls, root: Path) -> "Native":
        native = cls()
        try:
            from homm3.core import inputs
            from homm3.core.nb11_types import Types
            symbols = inputs.dreamcast_symbols()
            types = Types.from_symbols(symbols)
        except (SystemExit, Exception) as error:
            print(f"[default-args] Dreamcast symbols unavailable: {error}", file=sys.stderr)
        else:
            for offset, proc in symbols.procedures.items():
                names = [v.name for v in proc.variables if v.kind == "param" and v.name != "this"]
                native.dc_bodies.setdefault(name_key(proc.name), []).append(
                    (offset, names, proc.size))
                native.dc_names[offset] = proc.name
            for index in list(types.records):
                item = types.get(index)
                if item.get("kind") not in ("class", "struct", "union") or item.get("forward"):
                    continue
                owner = item.get("name")
                if not owner:
                    continue
                for entry in types.fields(item.get("fields", 0)):
                    if entry.get("kind") != "method" or not entry.get("name"):
                        continue
                    method = types.get(entry.get("type", 0))
                    arguments = types.get(method.get("arguments", 0)).get("types")
                    if arguments is None:
                        continue
                    signature = [types.declaration(t) if t else "..." for t in arguments]
                    bucket = native.dc_methods.setdefault(
                        name_key(f"{owner}::{entry['name']}"), [])
                    if signature not in bucket:
                        bucket.append(signature)
        from homm3.core import inputs
        for candidate in (*(root / p for p in LOKI_SYMBOLS), inputs.loki_dynsym(root)):
            if candidate is not None and candidate.is_file():
                native.loki = read_loki(candidate.read_text(errors="replace"))
                break
        return native

    def of(self, function: Function, *siblings: Function) -> dict:
        """Signatures the native builds name for the function's name.

        A sibling's Dreamcast claim supplies the Dreamcast spelling when the
        project's name differs from it."""
        keys = [name_key(function.name)]
        for claimed in (function, *siblings):
            original = self.dc_names.get(claimed.dc) if claimed.dc is not None else None
            if original and name_key(original) not in keys:
                keys.append(name_key(original))
        methods, bodies, loki = [], [], []
        for key in keys:
            for signature in self.dc_methods.get(key, ()):
                if signature not in methods:
                    methods.append(signature)
            for body in self.dc_bodies.get(key, ()):
                if body not in bodies:
                    bodies.append(body)
            for signature in self.loki.get(key, ()):
                if signature not in loki:
                    loki.append(signature)
        return {"dc_methods": methods, "dc_bodies": bodies, "loki": loki}


def read_loki(text: str) -> dict:
    table: dict = {}
    for line in text.splitlines():
        if line.startswith("#"):
            continue
        parts = line.split("\t")
        if len(parts) < 5 or parts[2] != "FUNC":
            continue
        parsed = demangled_signature(parts[4])
        if parsed is None:
            continue
        bucket = table.setdefault(name_key(parsed[0]), [])
        if parsed[1] not in bucket:
            bucket.append(parsed[1])
    return table


def arities(signatures) -> set[int]:
    return {len(s[1]) if isinstance(s, tuple) else len(s) for s in signatures}


def grade(short: int, long: int, facts: dict, *, retail_body: bool, mac_body: bool) -> tuple:
    """(grade, notes) of a forwarding overload of `short` parameters calling
    the `long` one, from the native overload sets."""
    notes = []
    grade_ = "B"
    declared_long_only = declared_both = False
    for label, signatures in (("dc-methods", facts["dc_methods"]), ("loki", facts["loki"])):
        if not signatures:
            continue
        have = arities(signatures)
        if long in have and short not in have:
            notes.append(f"{label}: long only")
            declared_long_only = True
        elif long in have and short in have:
            notes.append(f"{label}: both")
            declared_both = True
        elif short in have:
            notes.append(f"{label}: short only")
            declared_both = True
        else:
            notes.append(f"{label}: other arities {sorted(have)}")
    bodies = arities([(o, names) for o, names, _size in facts["dc_bodies"]])
    if facts["dc_bodies"]:
        if short in bodies:
            notes.append("dc-body: short")
            declared_both = True
        elif long in bodies:
            notes.append("dc-body: long only")
    if not notes:
        notes.append("no native symbol")
    if declared_both:
        grade_ = "C"
    elif declared_long_only:
        grade_ = "A"
    if retail_body:
        notes.append("RETAIL BODY")
        grade_ = "D"
    elif mac_body:
        notes.append("MAC BODY")
        grade_ = "D"
    return grade_, notes


# --------------------------------------------------------------------------
# Scores

class Scores:
    def __init__(self, root: Path | None):
        self.ledger = {}
        if root is not None:
            from homm3.analysis.helper_search import load_ledger
            self.ledger = load_ledger(root)

    def of(self, function: Function | None) -> dict:
        from homm3.analysis.helper_search import ledger_key
        out = {}
        if function is None or not function.mangled:
            return out
        key = ledger_key(function.mangled)
        for image, table in self.ledger.items():
            row = table.get(key) or table.get(key.lower())
            if row:
                out[image] = (row[1], row[2])
        return out

    def non_exact(self, model: Model, sites) -> list[str]:
        seen, out = set(), []
        for site in sites:
            caller = model.functions.get(site.caller)
            if caller is None or caller.usr in seen:
                continue
            seen.add(caller.usr)
            scores = self.of(caller)
            low = [f"{image} {mx:.2f}" for image, (_cur, mx) in sorted(scores.items())
                   if mx < 100.0]
            if low:
                out.append(f"{caller.name} ({', '.join(low)})")
        return out


# --------------------------------------------------------------------------
# Reports

def find_forwarders(model: Model, native: Native | None = None,
                    scores: Scores | None = None) -> list[dict]:
    rows = []
    for function in model.functions.values():
        if not function.forward:
            continue
        callee = model.functions.get(function.forward["usr"])
        shape = classify_forward(function, callee)
        if shape is None:
            continue
        sites = model.sites.get(function.usr, [])
        row = {"function": function, "callee": callee, **shape, "sites": sites,
               "grade": "", "notes": [], "facts": None, "non_exact": []}
        if shape["kind"] == "overload" and callee is not None:
            long_sites = model.sites.get(callee.usr, [])
            wanted = {index: tuple(value[:2]) for index, value in shape["constants"]}
            spelled = [s for s in long_sites if s.caller != function.usr and all(
                index < len(s.args) and s.args[index] is not None
                and tuple(s.args[index][:2]) == value for index, value in wanted.items())]
            row["long_sites"] = [s for s in long_sites if s.caller != function.usr]
            row["spelled_out"] = spelled if wanted else []
            if native is not None:
                facts = native.of(function, callee)
                row["facts"] = facts
                row["grade"], row["notes"] = grade(
                    function.arity, callee.arity, facts,
                    retail_body=function.va is not None, mac_body=function.mac is not None)
            if scores is not None:
                row["non_exact"] = scores.non_exact(model, sites)
        rows.append(row)
    return rows


def uniform_trailing(function: Function, sites: list) -> dict | None:
    """Trailing parameters for which every site writes (or defaults to) one
    constant. `explicit` counts the sites that write the last such argument."""
    if function.variadic or not sites or not function.arity:
        return None
    constants = []
    index = function.arity - 1
    while index >= 0:
        values = set()
        explicit = 0
        for site in sites:
            if index < len(site.args):
                argument = site.args[index]
                if argument is None:
                    values = None
                    break
                values.add(tuple(argument[:2]))
                explicit += 1
            else:
                default = function.defaults.get(index)
                if default is None or default[0] == "x":
                    values = None
                    break
                values.add(tuple(default[:2]))
        if not values or len(values) != 1:
            break
        if not explicit:                    # every site already uses the default
            index -= 1
            constants.append(None)
            continue
        sample = next(s.args[index] for s in sites if index < len(s.args))
        constants.append({"index": index, "value": sample, "explicit": explicit,
                          "default": function.defaults.get(index)})
        index -= 1
    while constants and constants[-1] is None:
        constants.pop()
    found = [c for c in constants if c is not None]
    if not found:
        return None
    return {"constants": list(reversed(found)), "sites": len(sites)}


def find_uniform(model: Model, min_sites: int = 3) -> list[dict]:
    rows = []
    for usr, sites in model.sites.items():
        function = model.functions.get(usr)
        if function is None or len(sites) < min_sites:
            continue
        if "operator" in function.name.split("::")[-1]:
            continue
        found = uniform_trailing(function, sites)
        if found is None:
            continue
        overloads = model.overloads(function)
        spelled_default = [c for c in found["constants"] if c["default"] is not None]
        if spelled_default and len(spelled_default) == len(found["constants"]):
            kind = "default spelled out"
        elif overloads:
            kind = "has overloads"
        else:
            kind = "no overload"
        rows.append({"function": function, "kind": kind, "overloads": overloads, **found})
    order = {"has overloads": 0, "default spelled out": 1, "no overload": 2}
    rows.sort(key=lambda r: (order[r["kind"]], -r["sites"] * len(r["constants"]),
                             r["function"].name))
    return rows


def find_reverse(model: Model, native: Native) -> list[dict]:
    rows = []
    for function in model.functions.values():
        if not function.defaults:
            continue
        facts = native.of(function)
        notes = []
        low, high = function.first_default, function.arity
        for label, signatures in (("dc-methods", facts["dc_methods"]),
                                  ("loki", facts["loki"]),
                                  ("dc-bodies", [(o, n) for o, n, _s in facts["dc_bodies"]])):
            have = arities(signatures)
            shorter = sorted(a for a in have if low <= a < high)
            if high in have and shorter:
                notes.append(f"{label}: {high} and {shorter}")
            elif shorter and label != "dc-bodies":
                notes.append(f"{label}: {shorter} without {high}")
        if notes:
            rows.append({"function": function, "notes": notes, "facts": facts,
                         "sites": model.sites.get(function.usr, [])})
    rows.sort(key=lambda r: r["function"].name)
    return rows


def indirection(spelling: str) -> bool:
    """Whether a parameter type is a pointer, a reference or an array."""
    return any(mark in spelling for mark in "*&[")


def accepts(function: Function, signature: list[str]) -> bool:
    """Whether a call of a native signature's shape reaches the function:
    its parameter count lies between the function's required and total
    counts, and each parameter is an address or a value as ours is. Type
    names are not compared: Dreamcast spells `bool` as `unsigned char` and
    an enumeration the tree widened as `int`."""
    count = len(signature)
    if not function.first_default <= count <= function.arity:
        return count > function.arity and function.variadic
    return all(indirection(native) == indirection(function.params[index]["type"])
               for index, native in enumerate(signature) if native != "...")


def find_missing(model: Model, native: Native, constructors: bool = False) -> list[dict]:
    """Kind c, widened: signatures a native build declares for a name the
    tree declares, with a parameter count none of the tree's overloads
    accepts (default arguments counted). `kind` is `overload` when the
    native build has more overloads than the tree, `signature` when it has
    as many or fewer (one of them changed its parameters)."""
    rows = []
    for name, overloads in model.by_name().items():
        parts = name.split("::")
        if "operator" in parts[-1]:
            continue
        constructor = len(parts) > 1 and parts[-1].split("<")[0].lstrip("~") == parts[-2]
        if constructor and not constructors:
            continue            # implicit copies and g++'s variants swamp these
        facts = native.of(overloads[0], *overloads[1:])
        for label, signatures in (("dc-methods", facts["dc_methods"]), ("loki", facts["loki"])):
            if not signatures:
                continue
            absent = [s for s in signatures
                      if not any(accepts(function, s) for function in overloads)]
            if not absent:
                continue
            rows.append({
                "name": name, "source": label, "absent": absent, "native": signatures,
                "ours": overloads, "facts": facts,
                "kind": "overload" if len(signatures) > len(overloads) else "signature"})
    rows.sort(key=lambda r: (r["kind"], r["source"], r["name"]))
    return rows


def _signatures(facts: dict | None) -> list[str]:
    if not facts:
        return []
    out = []
    for signature in facts["dc_methods"]:
        out.append(f"dc-method ({', '.join(signature)})")
    for offset, names, size in facts["dc_bodies"]:
        out.append(f"dc-body {offset:#x} ({', '.join(names)}) {size:#x} bytes")
    for signature in facts["loki"]:
        out.append(f"loki ({', '.join(signature)})")
    return out


def _images(sites) -> str:
    counts: dict = defaultdict(int)
    for site in sites:
        for image in site.images:
            counts[image] += 1
    return ", ".join(f"{image} {count}" for image, count in sorted(counts.items())) or "none"


def _call_text(function: Function) -> str:
    forward = function.forward
    parts = []
    for argument in forward["args"]:
        if argument[0] == "p":
            index = argument[1]
            parts.append(function.params[index]["name"] or f"p{index}"
                         if index < function.arity else f"p{index}")
        elif argument[0] == "c":
            parts.append(constant_text(argument[1:]))
        elif argument[0] == "this":
            parts.append("this")
        else:
            parts.append(argument[1] or "?")
    target = "" if forward["object"] == "self" else forward["object"] + "."
    return f"{target}{forward['name'].split('::')[-1]}({', '.join(parts)})"


def _function_json(function: Function | None) -> dict | None:
    if function is None:
        return None
    return {"name": function.name, "display": function.display, "where": function.where,
            "va": function.va, "dc": function.dc, "mac": function.mac,
            "inline": function.inline, "images": sorted(function.images)}


def cmd_forwarders(root: Path, args) -> int:
    model = load(root, args.images)
    native = Native.read(root)
    rows = [r for r in find_forwarders(model, native, Scores(root))
            if r["kind"] == "overload" and r["shape"] == "trailing" and r["constants"]]
    if args.name:
        rows = [r for r in rows if args.name.casefold() in r["function"].name.casefold()]
    if not args.all:
        rows = [r for r in rows if r["grade"] != "D"]
    rows.sort(key=lambda r: (r["grade"], not r["convertible"], -len(r["sites"]),
                             r["function"].name))
    if args.limit:
        rows = rows[:args.limit]
    if args.json:
        print(json.dumps([{
            "grade": r["grade"], "convertible": r["convertible"], "blockers": r["blockers"],
            "function": _function_json(r["function"]), "callee": _function_json(r["callee"]),
            "call": _call_text(r["function"]), "notes": r["notes"],
            "native": _signatures(r["facts"]), "sites": [s.where for s in r["sites"]],
            "spelled_out": [s.where for s in r["spelled_out"]],
            "long_sites": len(r["long_sites"]), "non_exact": r["non_exact"],
        } for r in rows], indent=1))
        return 0
    counts: dict = defaultdict(int)
    for row in rows:
        counts[row["grade"]] += 1
    print(f"[default-args] {len(rows)} forwarding overload(s): "
          + ", ".join(f"{g} {n}" for g, n in sorted(counts.items())))
    for row in rows:
        function, callee = row["function"], row["callee"]
        state = "" if row["convertible"] else f"  [blocked: {'; '.join(row['blockers'])}]"
        print(f"\n{row['grade']}  {function.name}({', '.join(p['type'] for p in function.params)})"
              f"  {function.where}{state}")
        print(f"     -> {_call_text(function)}"
              f"{'' if function.inline else '   (not inline)'}")
        print(f"     as defaults: {default_declaration(function, callee)}")
        print(f"     callers: short {len(row['sites'])} ({_images(row['sites'])}); long "
              f"{len(row['long_sites'])}, {len(row['spelled_out'])} spelling out the constants")
        print(f"     native: {'; '.join(row['notes'])}")
        for text in _signatures(row["facts"]):
            print(f"       {text}")
        claims = [f"{label} {value:#x}" for label, value in
                  (("VA", function.va), ("DC", function.dc), ("MAC", function.mac))
                  if value is not None]
        if claims:
            print(f"     claims on the short form: {', '.join(claims)}")
        if row["non_exact"]:
            shown = row["non_exact"][:args.sites]
            more = len(row["non_exact"]) - len(shown)
            print(f"     non-exact callers: {'; '.join(shown)}"
                  f"{f'; +{more} more' if more > 0 else ''}")
    return 0


def native_proof(function: Function, facts: dict | None) -> list[str]:
    """What names the function outside this tree: claims on its definition
    and native symbols of its qualified name."""
    proof = [label for label, value in (("VA", function.va), ("DC", function.dc),
                                        ("MAC", function.mac)) if value is not None]
    if function.virtual:
        proof.append("virtual")
    if facts:
        proof += [label for label, key in (("dc-method", "dc_methods"),
                                           ("dc-body", "dc_bodies"), ("loki", "loki"))
                  if facts[key]]
    return proof


def find_wrappers(model: Model, native: Native | None = None) -> list[dict]:
    """Kind d: one-call bodies with constants or reshaped arguments that are
    not a trailing-constant overload."""
    rows = []
    for row in find_forwarders(model, None, None):
        if row["kind"] in ("rename", "delegate") or row["shape"] == "computed":
            continue
        if row["kind"] == "overload" and row["shape"] == "trailing":
            continue
        if not row["constants"] and row["shape"] == "trailing":
            continue
        function = row["function"]
        row["proof"] = native_proof(function, native.of(function) if native else None)
        rows.append(row)
    rows.sort(key=lambda r: (bool(r["proof"]), not r["function"].inline, r["kind"],
                             r["shape"], -len(r["sites"]), r["function"].name))
    return rows


def cmd_wrappers(root: Path, args) -> int:
    model = load(root, args.images)
    rows = find_wrappers(model, Native.read(root))
    if args.name:
        rows = [r for r in rows if args.name.casefold() in r["function"].name.casefold()]
    if args.unproven:
        rows = [r for r in rows if not r["proof"]]
    if args.limit:
        rows = rows[:args.limit]
    if args.json:
        print(json.dumps([{
            "kind": r["kind"], "shape": r["shape"], "function": _function_json(r["function"]),
            "call": _call_text(r["function"]), "sites": len(r["sites"]), "proof": r["proof"],
        } for r in rows], indent=1))
        return 0
    unproven = sum(1 for r in rows if not r["proof"])
    print(f"[default-args] {len(rows)} one-call wrapper(s) with constants or reshaped "
          f"arguments; {unproven} named by no claim and no native symbol")
    for row in rows:
        function = row["function"]
        print(f"{row['kind']:<12} {row['shape']:<17} {len(row['sites']):>4} site(s)  "
              f"{'inline ' if function.inline else 'ordinary '}"
              f"{function.name}({', '.join(p['type'] for p in function.params)})"
              f" -> {_call_text(function)}  {function.where}"
              f"  [{', '.join(row['proof']) or 'unproven'}]")
    return 0


def cmd_uniform(root: Path, args) -> int:
    model = load(root, args.images)
    rows = find_uniform(model, args.min_sites)
    if args.name:
        rows = [r for r in rows if args.name.casefold() in r["function"].name.casefold()]
    if args.kind:
        rows = [r for r in rows if r["kind"] == args.kind]
    if args.limit:
        rows = rows[:args.limit]
    if args.json:
        print(json.dumps([{
            "kind": r["kind"], "function": _function_json(r["function"]), "sites": r["sites"],
            "constants": [{"index": c["index"], "value": constant_text(c["value"]),
                           "explicit": c["explicit"],
                           "default": constant_text(c["default"]) if c["default"] else None}
                          for c in r["constants"]],
            "overloads": [o.display for o in r["overloads"]],
        } for r in rows], indent=1))
        return 0
    counts: dict = defaultdict(int)
    for row in rows:
        counts[row["kind"]] += 1
    print(f"[default-args] {len(rows)} function(s) with uniform trailing constants: "
          + ", ".join(f"{k} {n}" for k, n in sorted(counts.items())))
    for row in rows:
        function = row["function"]
        constants = ", ".join(
            f"{function.params[c['index']]['name'] or c['index']}={constant_text(c['value'])}"
            f"{' (default; ' + str(c['explicit']) + ' explicit)' if c['default'] else ''}"
            for c in row["constants"])
        print(f"{row['kind']:<20} {row['sites']:>4} site(s)  "
              f"{function.name}({', '.join(p['type'] for p in function.params)})"
              f"  {constants}  {function.where}")
        for other in row["overloads"][:4]:
            print(f"{'':<20}        overload {other.display}  {other.where}")
    return 0


def cmd_reverse(root: Path, args) -> int:
    model = load(root, args.images)
    native = Native.read(root)
    rows = find_reverse(model, native)
    if args.name:
        rows = [r for r in rows if args.name.casefold() in r["function"].name.casefold()]
    if args.json:
        print(json.dumps([{
            "function": _function_json(r["function"]), "notes": r["notes"],
            "native": _signatures(r["facts"]), "sites": len(r["sites"]),
        } for r in rows], indent=1))
        return 0
    print(f"[default-args] {len(rows)} defaulted function(s) whose native overload set "
          "has the shorter signature too")
    for row in rows:
        function = row["function"]
        parts = []
        for index, param in enumerate(function.params):
            text = f"{param['type']} {param['name']}".strip()
            if index in function.defaults:
                text += f" = {constant_text(function.defaults[index])}"
            parts.append(text)
        print(f"\n{function.name}({', '.join(parts)})  {function.where}  "
              f"{len(row['sites'])} site(s)")
        print(f"     {'; '.join(row['notes'])}")
        for text in _signatures(row["facts"]):
            print(f"       {text}")
    return 0


def cmd_missing(root: Path, args) -> int:
    model = load(root, args.images)
    native = Native.read(root)
    rows = find_missing(model, native, args.constructors)
    if args.name:
        rows = [r for r in rows if args.name.casefold() in r["name"].casefold()]
    if args.kind:
        rows = [r for r in rows if r["kind"] == args.kind]
    if args.source:
        rows = [r for r in rows if r["source"] == args.source]
    if args.json:
        print(json.dumps([{
            "kind": r["kind"], "name": r["name"], "source": r["source"],
            "absent": [f"({', '.join(s)})" for s in r["absent"]],
            "native": [f"({', '.join(s)})" for s in r["native"]],
            "ours": [{"display": f.display, "where": f.where,
                      "defaults": f.arity - f.first_default} for f in r["ours"]],
        } for r in rows], indent=1))
        return 0
    counts: dict = defaultdict(int)
    for row in rows:
        counts[(row["kind"], row["source"])] += 1
    print(f"[default-args] {len(rows)} name(s) with a native signature the tree does not "
          "accept: " + ", ".join(f"{k} {s} {n}" for (k, s), n in sorted(counts.items())))
    for row in rows:
        print(f"\n{row['kind']:<10} {row['name']}  ({row['source']})")
        for signature in row["native"]:
            mark = "ABSENT" if signature in row["absent"] else "      "
            emitted = ""
            if row["source"] == "dc-methods":
                bodies = [f"{offset:#x}" for offset, names, _size in row["facts"]["dc_bodies"]
                          if len(names) == len(signature)]
                emitted = f"  body {', '.join(bodies)}" if bodies else "  no body"
            print(f"     {mark} native ({', '.join(signature)}){emitted}")
        for function in row["ours"]:
            defaults = function.arity - function.first_default
            print(f"            ours   {function.display}"
                  f"{f' [{defaults} default(s)]' if defaults else ''}  {function.where}")
    return 0


def main(argv=None) -> int:
    from homm3.core import common
    parser = argparse.ArgumentParser(prog="homm3 default-args",
                                     description=__doc__.split("\n\n")[0])
    sub = parser.add_subparsers(dest="command")
    images = lambda s: s.split(",")                         # noqa: E731
    p = sub.add_parser("extract", help="refresh the cached declarations and call sites")
    p.add_argument("--images", type=images, default=None)
    p.add_argument("--jobs", type=int, default=4)
    p.add_argument("--image-run", metavar="IMAGE", help=argparse.SUPPRESS)
    p.add_argument("units", nargs="*")
    p = sub.add_parser("forwarders", help="overloads forwarding to their own name with constants")
    p.add_argument("--images", type=images, default=None)
    p.add_argument("--all", action="store_true", help="keep overloads retail or Mac has a body for")
    p.add_argument("--name", help="only functions whose qualified name contains this")
    p.add_argument("--sites", type=int, default=6, help="non-exact callers printed per row")
    p.add_argument("--limit", type=int, default=0)
    p.add_argument("--json", action="store_true")
    p = sub.add_parser("uniform", help="trailing parameters every caller gives one constant")
    p.add_argument("--images", type=images, default=None)
    p.add_argument("--min-sites", type=int, default=3)
    p.add_argument("--kind", choices=("has overloads", "default spelled out", "no overload"))
    p.add_argument("--name")
    p.add_argument("--limit", type=int, default=0)
    p.add_argument("--json", action="store_true")
    p = sub.add_parser("reverse", help="default arguments where a native build has two overloads")
    p.add_argument("--images", type=images, default=None)
    p.add_argument("--name")
    p.add_argument("--json", action="store_true")
    p = sub.add_parser("missing", help="native signatures the tree's overloads do not accept")
    p.add_argument("--images", type=images, default=None)
    p.add_argument("--name")
    p.add_argument("--kind", choices=("overload", "signature"))
    p.add_argument("--source", choices=("dc-methods", "loki"))
    p.add_argument("--constructors", action="store_true",
                   help="keep constructors (implicit copies make most of them noise)")
    p.add_argument("--json", action="store_true")
    p = sub.add_parser("wrappers", help="one-call bodies that reshape arguments or add constants")
    p.add_argument("--images", type=images, default=None)
    p.add_argument("--name")
    p.add_argument("--unproven", action="store_true",
                   help="only wrappers no claim and no native symbol names")
    p.add_argument("--limit", type=int, default=0)
    p.add_argument("--json", action="store_true")
    args = parser.parse_args(argv)
    root = Path(common.HOMM3_DIR)
    if getattr(args, "image_run", None):
        summary = extract_image(root, args.image_run, args.jobs, set(args.units))
        print(f"[default-args] {summary['image']}: {summary['parsed']} unit(s) parsed, "
              f"{summary['fresh']} fresh, {summary['errors']} clang error(s)")
        for unit in summary["error units"][:12]:
            print(f"[default-args]   {unit}")
        return 0
    if args.command == "extract":
        return extract(root, args.jobs, args.images, args.units)
    if args.command == "forwarders":
        return cmd_forwarders(root, args)
    if args.command == "uniform":
        return cmd_uniform(root, args)
    if args.command == "reverse":
        return cmd_reverse(root, args)
    if args.command == "missing":
        return cmd_missing(root, args)
    if args.command == "wrappers":
        return cmd_wrappers(root, args)
    parser.print_help()
    return 2


if __name__ == "__main__":
    sys.exit(main())

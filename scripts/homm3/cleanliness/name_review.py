"""Review the names declared by the game sources and their included headers.

The inventory is generated. A review names a declaration in that inventory,
records its evidence and expires when the reviewed code changes. A similar
spelling, an existing convention or an unqualified token hit never counts
as a review.
"""
from __future__ import annotations

import argparse
from bisect import bisect_left, bisect_right
from collections import Counter, defaultdict
import csv
import ctypes
from dataclasses import dataclass
import hashlib
import json
from pathlib import Path
import re
import sys
import tomllib

from homm3.cleanliness import bool_literals as bl

CACHE = "build/name-review/cache"
VERSION = 4
TOOL = bl.Tool("name-review", "homm3.cleanliness.name_review", CACHE, VERSION, lambda root: frozenset())


def _skipped(ci, unit, files):
    """Inactive preprocessor branches in the actual game compiler profile."""
    class Ranges(ctypes.Structure):
        _fields_ = [("count", ctypes.c_uint), ("ranges", ctypes.POINTER(ci.SourceRange))]

    lib = ctypes.CDLL(ci.conf.lib._name)
    read = lib.clang_getAllSkippedRanges
    read.argtypes = [ci.TranslationUnit]
    read.restype = ctypes.POINTER(Ranges)
    release = lib.clang_disposeSourceRangeList
    release.argtypes = [ctypes.POINTER(Ranges)]
    release.restype = None
    ptr = read(unit)
    result = defaultdict(list)
    if ptr:
        try:
            for i in range(ptr.contents.count):
                span = ptr.contents.ranges[i]
                loc = span.start
                if loc.file and (path := files.relative(loc.file.name)):
                    result[path].append((loc.line, span.end.line))
        finally:
            release(ptr)
    return dict(result)


def _tidy(name):
    """Clang prints absolute paths and line numbers for unnamed records."""
    return re.sub(r"\(((?:unnamed|anonymous)[^()]*?) at [^()]+:\d+:\d+\)", r"(\1)", name)


def _vc6_source(ci, unit, source):
    """Model VC6 loop scope and null pointer comparisons for the name AST.

    Use a real local declaration in the same compound statement, only when
    Clang diagnosed a later use of that name. Restrict the rewrite to scalar
    counters with a zero initializer. No body, type or identifier is invented.
    """
    K = ci.CursorKind
    missing = defaultdict(list)
    nulls = []
    for d in unit.diagnostics:
        loc = d.location
        if d.severity < ci.Diagnostic.Error or not loc.file or loc.file.name != str(source):
            continue
        if "undeclared identifier '" in d.spelling or "' does not refer to a value" in d.spelling:
            missing[d.spelling.split("'")[1]].append(loc.offset)
        elif d.spelling.startswith("ordered comparison between pointer and zero"):
            nulls.extend(d.ranges)
    if not missing and not nulls:
        return None

    raw = source.read_bytes()
    buf = bytearray(raw)
    edits = []
    for span in nulls:
        offset = span.start.offset
        if raw[offset:span.end.offset] == b"0":
            # Make the implicit null pointer conversion explicit. The original
            # pointer and every name in the condition remain in the expression.
            edits.append((offset, b"(void*)", span.start.line, "null pointer comparison"))

    def counter(child, end):
        loop = child.extent.start
        decl = next(child.get_children(), None)
        if not decl or decl.kind != K.DECL_STMT:
            return
        stop = decl.extent.end.offset - 1
        match = re.fullmatch(rb"for \((?:unsigned )?int (\w+) = 0;", raw[loop.offset:stop + 1])
        if not match:
            return
        name = match[1].decode("ascii")
        if any(child.extent.end.offset <= pos < end for pos in missing.get(name, ())):
            # Leave the declaration at its original byte offset, blank "for ("
            # and resume the loop before the first semicolon.
            buf[loop.offset:loop.offset + 5] = b"     "
            edits.append((stop, b";for(", loop.line, "loop counter " + name))

    def visit(cursor):
        start, end = cursor.extent.start.offset, cursor.extent.end.offset
        if not any(start <= pos < end for positions in missing.values() for pos in positions):
            return
        for child in cursor.get_children():
            if cursor.kind == K.COMPOUND_STMT and child.kind == K.FOR_STMT:
                counter(child, end)
            visit(child)

    if missing:
        for top in unit.cursor.get_children():
            loc = top.location
            if loc.file and loc.file.name == str(source) and top.kind.is_declaration():
                visit(top)

    if not edits:
        return None
    for offset, prefix, _, _ in sorted(edits, reverse=True):
        buf[offset:offset] = prefix
    return bytes(buf), sorted(edits)


def scan_unit(ci, source, arguments, root, names, skip=()):
    """One unit for the shared manifest, include-closure and cache driver."""
    from homm3.core.clang import parse_source

    # Parse template bodies even where no specialization is instantiated.
    def parse(**options):
        return parse_source(ci.Index.create(), source, [*arguments, "-fno-delayed-template-parsing"],
                            options=ci.TranslationUnit.PARSE_DETAILED_PROCESSING_RECORD, **options)

    unit = parse()
    edits = ()
    if adjusted := _vc6_source(ci, unit, source):
        data, edits = adjusted
        unit = parse(unsaved_files=[(str(source), data)])
    main = source.relative_to(root).as_posix()

    def original(path, pos):
        """Translate the AST offset back across insertions in the in-memory file."""
        if path == main:
            for start, prefix, _, _ in edits:
                if pos < start:
                    break
                pos = max(start, pos - len(prefix))
        return pos

    errors = [str(d).replace(str(root) + "/", "") for d in unit.diagnostics if d.severity >= ci.Diagnostic.Error]
    files = bl.UnitText(ci, root, skip)
    paths = {main}
    for inc in unit.get_includes():
        if inc.include and (path := files.relative(inc.include.name)):
            paths.add(path)
    K = ci.CursorKind
    functions = {K.FUNCTION_DECL, K.CXX_METHOD, K.CONSTRUCTOR, K.DESTRUCTOR,
                 K.CONVERSION_FUNCTION, K.FUNCTION_TEMPLATE}
    records = {K.CLASS_DECL, K.STRUCT_DECL, K.UNION_DECL, K.CLASS_TEMPLATE,
               K.CLASS_TEMPLATE_PARTIAL_SPECIALIZATION}
    kinds = {K.TYPEDEF_DECL: "typedef", K.TYPE_ALIAS_DECL: "typedef",
             K.ENUM_DECL: "enum", K.ENUM_CONSTANT_DECL: "enumerator",
             K.FIELD_DECL: "field", K.PARM_DECL: "parameter", K.NAMESPACE: "namespace",
             K.NAMESPACE_ALIAS: "namespace-alias", K.TEMPLATE_TYPE_PARAMETER: "template-parameter",
             K.TEMPLATE_NON_TYPE_PARAMETER: "template-parameter",
             K.TEMPLATE_TEMPLATE_PARAMETER: "template-parameter", K.LABEL_STMT: "label",
             K.USING_DECLARATION: "using", K.MACRO_DEFINITION: "macro"}
    refs = {K.DECL_REF_EXPR, K.MEMBER_REF_EXPR, K.TYPE_REF, K.NAMESPACE_REF, K.TEMPLATE_REF}
    facts = {}
    references = set()
    unnamed = Counter()

    def location(cursor):
        loc = cursor.location
        if loc.file and (path := files.relative(loc.file.name)):
            return path, original(path, loc.offset)
        return None

    def owner(cursor):
        parts = []
        p = cursor.semantic_parent
        while p and p.kind != K.TRANSLATION_UNIT:
            if p.kind in records or p.kind in (K.NAMESPACE, K.ENUM_DECL):
                word = p.spelling
                if word and not word.startswith("("):
                    parts.append(word)
            p = p.semantic_parent
        return "::".join(reversed(parts))

    def visit(cursor, function=None, context=None, slot=-1):
        key = cursor.kind
        if key in refs:
            if here := location(cursor):
                decl = cursor.referenced
                if decl and decl.kind not in (K.PARM_DECL, K.LABEL_STMT) and (target := location(decl)):
                    references.add((*target, *here))
        if key in (K.MACRO_INSTANTIATION, K.INCLUSION_DIRECTIVE):
            return
        if key.is_declaration() or key in (K.MACRO_DEFINITION, K.LABEL_STMT):
            here = location(cursor)
            if here is None:
                return
            path, offset = here
            paths.add(path)
            name = cursor.spelling
            start = original(path, cursor.extent.start.offset)
            end = original(path, cursor.extent.end.offset)
            stage = "definition" if cursor.is_definition() else "declaration"
            notation = ""
            kind = kinds.get(key)
            scope = function[0] if function else owner(cursor)
            if key in functions:
                kind = "function"
                notation = _tidy(cursor.type.spelling)
                qual = "::".join(filter(None, (scope, name)))
                function = (qual, notation, stage)
                context = (start, end)
            elif key in records:
                kind = "record"
            elif key == K.VAR_DECL:
                if function:
                    kind = "local-static" if cursor.storage_class == ci.StorageClass.STATIC else "local"
                elif cursor.semantic_parent and cursor.semantic_parent.kind in records:
                    kind = "static-field"
                else:
                    kind = "global"
            elif key == K.MACRO_DEFINITION:
                stage = "definition"
            if not kind and name and key not in (K.USING_DIRECTIVE, K.FRIEND_DECL):
                errors.append(f"{path}:{cursor.location.line}: unhandled {key.name} {name}")
            if kind:
                if not name or name.startswith("("):
                    unnamed[path, kind] += 1
                else:
                    if kind == "parameter" and function:
                        stage = function[2]
                    if kind != "function":
                        notation = _tidy(cursor.type.spelling)
                    raw = files.text_of(path)
                    spelled = raw[offset:offset + len(name)] == name.encode()
                    if key in (K.CONSTRUCTOR, K.DESTRUCTOR):
                        name = name.partition("<")[0]
                        spelled = raw[offset:offset + len(name)] == name.encode()
                    if not spelled and key not in (K.CONSTRUCTOR, K.DESTRUCTOR, K.CONVERSION_FUNCTION):
                        actual, pos = files.locate(cursor.location)
                        pos = original(path, pos)
                        if actual and files.relative(actual) == path and raw[pos:pos + len(name)] == name.encode():
                            offset, spelled = pos, True
                    outer = function[1] if function and key not in functions else ""
                    a, b = context if function else (start, end)
                    row = (path, offset, kind, scope, name, stage, notation, outer,
                           slot if kind == "parameter" else -1, a, b, spelled,
                           cursor.enum_value if key == K.ENUM_CONSTANT_DECL else None)
                    identity = row[:3] + (name,)
                    if identity in facts and facts[identity] != row:
                        errors.append(f"{path}:{cursor.location.line}: conflicting cursors for {name}")
                    facts[identity] = row
            if key == K.MACRO_DEFINITION:
                return
        n = 0
        for child in cursor.get_children():
            visit(child, function, context, n)
            if child.kind == K.PARM_DECL:
                n += 1

    for top in unit.cursor.get_children():
        if top.kind not in (K.MACRO_INSTANTIATION, K.INCLUSION_DIRECTIVE) and location(top):
            visit(top)
    return {"errors": len(errors), "first_errors": errors, "files": sorted(paths),
            "extensions": [(line, reason) for _, _, line, reason in edits],
            "decls": sorted(facts.values()), "refs": sorted(references),
            "unnamed": [(p, k, v) for (p, k), v in sorted(unnamed.items())],
            "skipped": _skipped(ci, unit, files)}


@dataclass(frozen=True)
class Declaration:
    path: str
    offset: int
    kind: str
    scope: str
    name: str
    stage: str
    signature: str
    enclosing_type: str
    slot: int
    start: int
    end: int
    spelled: bool
    value: int | None = None

    @property
    def qualified(self):
        return "::".join(filter(None, (self.scope, self.name)))

    @property
    def language(self):
        return self.kind == "function" and (
            bool(re.match(r"~|operator\b", self.name)) or
            bool(self.scope and self.name.partition("<")[0] == self.scope.rsplit("::", 1)[-1]))

    @property
    def key(self):
        # Offsets and source line numbers are locations only. A declaration
        # and a definition, or two overloads, have independent identities.
        return (self.path, self.kind, self.stage, self.qualified,
                self.signature, self.enclosing_type, self.slot)

    @property
    def locator(self):
        return f"{self.path} {self.kind} {self.qualified} ({self.stage})"


def digest(value):
    return hashlib.sha256(json.dumps(value, separators=(",", ":")).encode()).hexdigest()[:20]


def identities(declarations):
    counts = Counter()
    seen = set()
    for d in sorted(declarations, key=lambda x: (x.path, x.offset, x.key)):
        counts[d.key] += 1
        identifier = digest((*d.key, counts[d.key]))
        if identifier in seen:
            raise ValueError(f"review identity collision at {d.locator}")
        seen.add(identifier)
        yield identifier, d


def _macros(path, text, active):
    """Also expose inactive definitions and the formal names in #define."""
    from homm3.retail_labels.source import mask_lexical_noise
    masked = mask_lexical_noise(text)
    for match in re.finditer(r"^[ \t]*#[ \t]*define[ \t]+([a-zA-Z_]\w*)", masked, re.M):
        start, name = match.start(1), match[1]
        end = masked.find("\n", match.end())
        while end >= 0 and masked[max(0, end - 2):end].endswith(("\\", "\\\r")):
            end = masked.find("\n", end + 1)
        if end < 0:
            end = len(text)
        stage = "definition" if start in active else "inactive"
        yield Declaration(path, start, "macro", "", name, stage, "", "", -1, match.start(), end, True)
        if masked.startswith("(", match.end()):
            stop = masked.find(")", match.end(), end)
            if stop >= 0:
                for n, arg in enumerate(re.compile(r"[a-zA-Z_]\w*").finditer(masked, match.end(), stop)):
                    yield Declaration(path, arg.start(), "macro-parameter", name, arg[0],
                                      stage, "", "", n, match.start(), end, True)


class Inventory:
    def __init__(self):
        self.decls = set()
        self.units = defaultdict(set)
        self.refs = defaultdict(set)
        self.inactive = {}
        self.errors = []
        self.extensions = []
        self.unnamed = Counter()
        self.texts = {}
        self.starts = {}
        self.digests = {}
        self.boundaries = {}
        self.definitions = defaultdict(list)
        self.aliases = defaultdict(list)
        self.variants = []

    def add(self, data):
        unit = data["source"]
        self.extensions.extend((unit, line, why) for line, why in data.get("extensions", ()))
        for reason in data["first_errors"]:
            kind = "vc6-header" if reason.startswith("build/gen/msvc-include/") else "clang"
            self.errors.append((unit, kind, reason))
        if "decls" not in data:
            return
        for path in data["files"]:
            self.units[path].add(unit)
            skipped = {line for a, b in data["skipped"].get(path, ()) for line in range(a, b + 1)}
            self.inactive.setdefault(path, skipped).intersection_update(skipped)
        for path, kind, n in data["unnamed"]:
            self.unnamed[path, kind] = max(n, self.unnamed[path, kind])
        for path, pos, usage, offset in data["refs"]:
            self.refs[path, pos].add((usage, offset))
        self.decls.update(Declaration(*r) for r in data["decls"])

    def finish(self, root):
        from homm3.retail_labels.source import mask_lexical_noise

        for path in self.units:
            # One character per byte, so libclang's byte offsets remain valid.
            self.texts[path] = text = (root / path).read_bytes().decode("latin-1")
            self.starts[path] = [0] + [m.end() for m in re.finditer("\n", text)]
            self.boundaries[path] = [m.end() for m in re.finditer(r"[;{}]", mask_lexical_noise(text))]
        groups = defaultdict(list)
        macros = defaultdict(set)
        for d in self.decls:
            if d.kind == "macro":
                macros[d.path].add(d.offset)
            else:
                groups[d.path, d.offset, d.kind, d.name].append(d)
        self.decls.clear()
        for key, group in groups.items():
            # Clang sometimes attaches inferred noexcept to the same destructor
            # only after instantiation. Do not duplicate its spelling.
            if len(group) > 1:
                forms = {(d.key[:4], d.signature.removesuffix(" noexcept"),
                          d.enclosing_type.removesuffix(" noexcept"), d.slot, d.start, d.end, d.value)
                         for d in group}
                reason = f"{key[3]} at byte {key[1]} has {len(group)} forms"
                if len(forms) == 1:
                    self.variants.append((key[0], "implicit-noexcept", reason))
                    group = [min(group, key=lambda x: x.key)]
                else:
                    self.errors.append((key[0], "conditional", reason))
            self.decls.update(group)
            for d in group:
                if d.kind == "function" and d.stage == "definition":
                    self.definitions[d.qualified, d.signature].append(d)
                if d.kind in ("function", "record", "enum", "global", "static-field"):
                    self.aliases[d.kind, d.qualified, d.signature].append(d)
                if not d.spelled and not d.language:
                    self.errors.append((d.path, "generated", f"unresolved spelling at byte {d.offset}: {d.name}"))
        for path, text in self.texts.items():
            active = macros[path]
            for d in _macros(path, text, active):
                self.decls.add(d)
                if d.kind == "macro":
                    active.discard(d.offset)
            for offset in sorted(active):
                self.errors.append((path, "macro", f"unparsed active definition at byte {offset}"))

    def line(self, path, offset):
        return bisect_right(self.starts[path], offset)

    def span(self, path, start, end):
        from homm3.core.cpp_tokens import fingerprint
        key = path, start, end
        if key not in self.digests:
            self.digests[key] = fingerprint(self.texts[path][start:end])
        return self.digests[key]

    def implementations(self, d):
        if d.kind == "function":
            if d.stage == "definition":
                return [d]
            return self.definitions[d.qualified, d.signature]
        if d.kind in ("local", "local-static", "parameter"):
            definitions = self.definitions[d.scope, d.enclosing_type]
            if d.stage == "definition":
                return [f for f in definitions if (f.path, f.start) == (d.path, d.start)]
            return definitions
        return ()

    def fingerprint(self, d):
        # A local depends on its enclosing routine. A declaration depends
        # on the matching implementation too. For nonlocals, include the
        # statements which reference this declaration, ignoring whitespace
        # and comments. Never hash a source location or the whole file.
        bodies = {self.span(d.path, d.start, d.end)}
        for f in self.implementations(d):
            bodies.add(self.span(f.path, f.start, f.end))
        uses = []
        if d.kind in ("field", "static-field", "global", "enumerator", "function",
                      "record", "enum", "typedef"):
            family = self.aliases.get((d.kind, d.qualified, d.signature), [d])
            for decl in family:
                if decl.stage == "definition":
                    bodies.add(self.span(decl.path, decl.start, decl.end))
                for path, offset in self.refs[decl.path, decl.offset]:
                    ends = self.boundaries[path]
                    i = bisect_right(ends, offset)
                    lower = ends[i - 1] if i else 0
                    upper = ends[i] if i < len(ends) else len(self.texts[path])
                    uses.append((path, self.span(path, lower, upper)))
        if d.value is not None:
            bodies.add(f"enumerator={d.value}")
        return digest((sorted(bodies), sorted(uses)))


@dataclass(frozen=True)
class LocalRecord:
    procedure: int
    name: str
    signature: str


def local_records(symbols, types):
    """Keep local types for distinguishing same-name roles in a paired body."""
    for offset, proc in symbols.procedures.items():
        for var in proc.variables:
            if var.kind == "local":
                yield LocalRecord(offset, var.name, types.declaration(var.type_index))


def conflicting_local_type(signature, native):
    # The CodeView unsigned byte can be a lowered bool. This exception
    # concerns spelling evidence only and cannot establish the Windows type.
    authored = signature.removeprefix("const ")
    original = native.removeprefix("const ")
    if authored == original or (authored, original) == ("bool", "unsigned char"):
        return False
    if ("[" in authored) != ("[" in original):
        return True
    # Don't attempt general type equivalence across SDK typedefs and template
    # aliases. A built-in scalar in our source has no such ambiguity.
    return authored in {
        "bool", "char", "signed char", "unsigned char", "short", "unsigned short",
        "int", "unsigned int", "long", "unsigned long", "float", "double",
    }


@dataclass(frozen=True)
class NestedConstant:
    scope: str
    name: str
    value: int
    owner: int
    enum: int


def nested_constants(symbols, types):
    """Keep distinct unnamed enums even when CodeView repeats __unnamed."""
    for index in sorted(symbols.type_records):
        owner = types.get(index)
        if owner.get("kind") not in ("class", "struct", "union") or owner.get("forward"):
            continue
        for field in types.fields(owner.get("fields", 0)):
            if field["kind"] != "nested_type" or field["name"] != "__unnamed":
                continue
            nested = types.get(field["type"])
            if nested.get("kind") == "enum":
                for item in types.fields(nested.get("fields", 0)):
                    if item["kind"] == "enumerator":
                        yield NestedConstant(owner["name"], item["name"], item["value"],
                                             index, field["type"])


def native_sources(root):
    """Reuse the pinned readers. Never use our compiled object spelling."""
    from homm3.analysis import class_keys, native_census as nc, od_build
    from homm3.core import inputs
    from homm3.core.nb11_types import Types

    sources = {}
    symbols = inputs.dreamcast_symbols()
    types = Types.from_symbols(symbols)
    sources["dreamcast"] = nc.dreamcast_inventory(symbols, types)
    sources["dreamcast-nested"] = list(nested_constants(symbols, types))
    sources["dreamcast-local-records"] = list(local_records(symbols, types))
    loki = inputs.loki_dynsym(root)
    sources["loki"] = nc.loki_inventory(loki) if loki else []
    sources["mac"] = nc.mac_inventory(root)
    sources["hd"] = [s for s in nc.hd_inventory(root) if s.module == "game"]
    sources["hdwin"] = [s for s in nc.hdwin_inventory(root) if s.module in ("game", "editor")]

    def records(source, names):
        out = []
        for qualified in sorted(names):
            scope, _, word = qualified.rpartition("::")
            out.append(nc.Native(source, "class", scope, word))
        sources[source] = out

    records("complete", class_keys.rtti_keys(inputs.read_verified(inputs.GAME, inputs.GAME.destination)))
    records("sod-chs", class_keys.rtti_keys(od_build.read_od_image(root, as_linked=False))
            if od_build.locate(root) else {})
    for binary in class_keys.LOKI_BINARIES:
        sources["loki-" + Path(binary).name] = []
    for path in class_keys.loki_paths():
        key = "loki-" + path.name
        data = path.read_bytes()
        records(key, class_keys.loki_keys(data))
        # The stripped game keeps a few qualified signatures as strings.
        for qualified in sorted(set(re.findall(
                rb"\0([A-Za-z_]\w*(?:::[A-Za-z_]\w*)+)\(\)(?=\0)", data))):
            scope, _, word = qualified.decode().rpartition("::")
            sources[key].append(nc.Native(key, "procedure", scope, word))
    return symbols.procedures, sources


def _role(item):
    if item.kind == "member":
        return {"static_member": "static-field", "nested_type": "typedef"}.get(item.detail, "field")
    if item.kind == "data":
        if item.detail == "local_static":
            return "local-static"
        return "static-field" if item.scope else "global"
    if item.kind in ("procedure", "method"):
        return "function"
    return "record" if item.kind == "class" else item.kind


def _citation(item):
    extra = f" {item.dc_offset:#x}" if item.dc_offset is not None else ""
    if item.source == "dreamcast" and item.module:
        extra += " " + item.module
    if item.kind in ("member", "enumerator", "data") and item.source == "dreamcast":
        extra += " " + item.detail
    return f"{item.source} {item.kind}{extra}"


class Evidence:
    """Identify exact spelling evidence independently of inference decisions."""

    def __init__(self, inventory, procedures, items):
        from homm3.analysis import dc_claims, native_census as nc

        self.key = nc.semantic_key
        self.inventory = inventory
        self.native = defaultdict(list)
        self.nested = defaultdict(list)
        self.local_records = defaultdict(set)
        self.pairs = defaultdict(list)
        self.lexical = Counter()
        self.owners = defaultdict(set)
        self.procedures = procedures
        for item in items:
            if isinstance(item, LocalRecord):
                self.local_records[item.procedure, item.name].add(item.signature)
            elif isinstance(item, NestedConstant):
                self.nested[item.scope, item.name].append(item)
            elif not item.local:
                self.native[_role(item), item.scope, self.key(item.name)].append(item)
        by_file = {path: dc_claims.claims(text) for path, text in inventory.texts.items()}
        for d in inventory.decls:
            self.lexical[d.path, d.start, d.kind, d.name] += 1
            if d.stage == "definition" and d.kind in ("function", "record", "global"):
                self.owners[d.kind, d.qualified].add(d.path)
            if d.kind == "function" and d.stage == "definition":
                for claim in by_file[d.path]:
                    if d.start <= claim.start < d.offset:
                        if claim.offset in procedures:
                            self.pairs[d].append(claim.offset)
                        else:
                            inventory.errors.append((d.path, "dc-claim",
                                                     f"{d.qualified} missing DC {claim.offset:#x}"))

    def _paired(self, d):
        implementations = self.inventory.implementations(d)
        if len(implementations) == 1:
            return self.pairs.get(implementations[0], ())
        return ()

    def _variables(self, d, offsets):
        exact, leads = set(), set()
        for offset in offsets:
            proc = self.procedures[offset]
            anchor = f"dreamcast {offset:#x} {proc.name}"
            if d.kind == "parameter":
                params = [v.name for v in proc.variables if v.kind == "param" and v.name not in ("this", "__$ReturnUdt")]
                if 0 <= d.slot < len(params):
                    name = params[d.slot]
                    msg = f"{anchor} parameter {d.slot + 1} {name}"
                    (exact if d.name == name else leads).add(msg)
            else:
                locals_ = [v.name for v in proc.variables if v.kind == "local"]
                unique = self.lexical[d.path, d.start, d.kind, d.name] == 1 and locals_.count(d.name) == 1
                # A request pointer and its reply can both be called "msg"
                # after dropping prefixes. A second native local matching
                # our record type makes a conflicting exact token ambiguous.
                original = self.local_records.get((offset, d.name), ())
                if unique and original and d.signature not in original:
                    if all(conflicting_local_type(d.signature, t) for t in original):
                        leads.add(f"{anchor} local {d.name} has type {', '.join(sorted(original))}")
                        unique = False
                    for other in locals_:
                        if d.signature in self.local_records.get((offset, other), ()):
                            leads.add(f"{anchor} local {other} has type {d.signature}")
                            unique = False
                for name in locals_:
                    if self.key(name) == self.key(d.name):
                        msg = f"{anchor} local {name}"
                        (exact if unique and name == d.name else leads).add(msg)
        return exact, leads

    def classify(self, d):
        """Return proof class, citations and separate leads for human inspection."""
        if d.kind.startswith("macro"):
            if d.path == "include/Game/va.h":
                return "support", "reconstruction annotations and compatibility macros", ""
            if d.kind == "macro" and d.name.startswith("HOMM3_") and re.search(
                    r"#\s*ifndef\s+" + d.name + r"\s*$", self.inventory.texts[d.path][:d.start]):
                return "support", "project include guard", ""
        if d.stage == "inactive":
            return "inactive", "no active definition in game profiles", ""
        if d.language:
            return "language", "C++ constructor, destructor or operator spelling", ""
        if not d.spelled:
            return "unresolved", "", "cannot locate an explicit declaration token"

        exact, leads = set(), set()
        offsets = self._paired(d)
        if d.kind in ("parameter", "local"):
            exact, leads = self._variables(d, offsets)
        elif d.kind == "function" and offsets:
            for offset in offsets:
                name = self.procedures[offset].name
                target = exact if name == d.qualified else leads
                target.add(f"dreamcast {offset:#x} {name}")

        if d.kind == "enumerator" and d.scope and "(unnamed enum)" in d.signature:
            for item in self.nested.get((d.scope, d.name), ()):
                where = f"dreamcast type {item.owner} enum {item.enum} {d.qualified} = {item.value}"
                (exact if d.value == item.value else leads).add(where)
        if d.kind not in ("parameter", "local"):
            for item in self.native.get((d.kind, d.scope, self.key(d.name)), ()):
                citation = _citation(item) + " " + "::".join(filter(None, (item.scope, item.name)))
                matches = item.name == d.name
                if item.source == "dreamcast" and item.module and d.kind in ("global", "local-static", "function"):
                    modules = {Path(p).stem.lower() for p in self.inventory.units[d.path]}
                    matches &= Path(item.module).stem.lower() in modules
                if not d.scope and d.kind in ("global", "function", "record"):
                    matches &= len(self.owners[d.kind, d.qualified]) <= 1
                if d.kind == "function" and offsets and item.source == "dreamcast":
                    matches &= item.dc_offset in offsets or item.kind == "method"
                if d.kind == "local-static":
                    matches &= any(self.procedures[o].name == d.scope for o in offsets)
                    matches &= self.lexical[d.path, d.start, d.kind, d.name] == 1
                if d.kind == "enumerator" and not d.scope:
                    matches = False
                (exact if matches else leads).add(citation)

        status = "attested" if exact else "candidate" if leads else "pending"
        return status, " | ".join(sorted(exact)), " | ".join(sorted(leads))


REVIEW = "config/reviews/name-review.tsv"
HEADER = ("id", "fingerprint", "locator", "decision", "evidence", "rationale")
DIRECT = frozenset(("attested", "support", "language", "inactive"))
DECISIONS = frozenset(("native", "keep", "nh3api", "rename", "unresolved"))
# A reviewed spelling that no native record supplies: our inference from the
# declaration's role, or the spelling of the NH3API modding headers.
INFERRED = frozenset(("keep", "nh3api"))
SETTLE = re.compile(r"Settled by: ([^|]*)")


def manifest(root):
    """Use the game manifest even in a checkout with other images."""
    from homm3.analysis.enum_census import UNITS, include_closure, manifest_includes
    data = tomllib.loads((root / UNITS["game"]).read_text())
    sources, excluded, quoted, gaps = set(), set(), set(), []
    cache = {}
    for unit in data["unit"]:
        source = unit["source"]
        if source.startswith("vendor/"):
            excluded.add(source)
        elif source in sources:
            gaps.append((source, "manifest", "duplicate source"))
        elif not (root / source).is_file():
            gaps.append((source, "manifest", "missing source"))
        else:
            sources.add(source)
            quoted.update(include_closure(root, source, cache, manifest_includes(data)))
    return sources, excluded, quoted, gaps


def extract(root, jobs):
    sources, excluded, quoted, gaps = manifest(root)
    summary = bl.extract_image(root, "game", jobs, tool=TOOL)
    print(f"game: {summary['parsed']} parsed, {summary['fresh']} cached, {len(excluded)} vendor units excluded")
    inventory = Inventory()
    inventory.errors.extend(gaps)
    for source in sorted(sources):
        path = bl._cache_path(root, "game", source, CACHE)
        if not path.is_file():
            inventory.errors.append((source, "cache", "missing unit"))
            continue
        data = json.loads(path.read_text())
        if data.get("source") != source or "decls" not in data:
            inventory.errors.append((source, "cache", "incomplete unit: " + str(data.get("first_errors"))))
            continue
        inventory.add(data)
    for path in sorted(quoted - inventory.units.keys()):
        inventory.errors.append((path, "coverage", "quoted include absent from active parses"))
    for path in sorted(inventory.units.keys() - quoted):
        inventory.errors.append((path, "coverage", "active file outside the quoted include cache key"))
    inventory.finish(root)
    return inventory, excluded


def _read(path):
    with path.open(newline="") as stream:
        yield from csv.DictReader((line for line in stream if not line.startswith("#")), delimiter="\t")


def prior_reviews(root):
    """Pointers for rechecking previous work. No old row closes a new one."""
    out = defaultdict(list)
    functions = root / "docs/matching/function-name-review.tsv"
    if functions.is_file():
        for r in _read(functions):
            if r["decision"] != "superseded":
                key = "function", r["source"], r["reviewed_name"]
                out[key].append(f"function-name-review.tsv #{r['id']} {r['decision']}")
    globals_ = root / "config/reviews/global-names.tsv"
    if globals_.is_file():
        for r in _read(globals_):
            if r.get("evidence"):
                out["global", "", r["name"]].append(f"global-names.tsv {r['status']}")
    return out


class Reviews:
    def __init__(self, path):
        self.rows = {}
        self.errors = []
        self.visited = set()
        duplicates = set()
        with path.open(newline="") as f:
            reader = csv.reader((line for line in f if not line.startswith("#")), delimiter="\t")
            if tuple(next(reader, ())) != HEADER:
                raise ValueError(f"{path}: expected tab-separated header {HEADER!r}")
            for n, row in enumerate(reader, 2):
                if len(row) != len(HEADER) or not all(v.strip() for v in row):
                    self.errors.append((path.name, "malformed", f"row {n} needs all {len(HEADER)} fields"))
                    continue
                identifier, mark, locator, verdict, evidence, rationale = row
                if identifier in self.rows:
                    duplicates.add(identifier)
                    self.errors.append((identifier, "duplicate", locator))
                if verdict not in DECISIONS:
                    self.errors.append((identifier, "invalid", f"{locator}: {verdict}"))
                    continue
                self.rows[identifier] = (mark, locator, verdict, evidence, rationale)
        for key in duplicates:
            self.rows.pop(key, None)

    def check(self, identifier, d, mark, proof):
        if identifier in self.rows:
            self.visited.add(identifier)
            old, locator, verdict, evidence, rationale = self.rows[identifier]
            if old != mark or locator != d.locator:
                self.errors.append((identifier, "changed", d.locator))
            elif proof in ("support", "language", "inactive"):
                self.errors.append((identifier, "excluded", d.locator))
            else:
                return verdict, evidence, rationale
        return "", "", ""

    def gaps(self):
        stale = [(i, "stale", self.rows[i][1]) for i in sorted(self.rows.keys() - self.visited)]
        return self.errors + stale


def generated(inventory):
    """Project claim labels and owner references are outside the C++ name count."""
    from homm3.retail_labels import source as claims
    heads = {"VA_COMPGEN": claims.VA_COMPGEN_HEAD_RE, "VA_COMPGEN_AT": claims.VA_COMPGEN_AT_HEAD_RE,
             "MAC_COMPGEN_ADDRESS": re.compile(r"(?m)^[ \t]*MAC_COMPGEN_ADDRESS\s*\("),
             "DATA_COMPGEN": claims.DATA_COMPGEN_HEAD_RE,
             "DATA_COMPGEN_GUARD": claims.DATA_COMPGEN_GUARD_HEAD_RE}
    for path, text in sorted(inventory.texts.items()):
        if "COMPGEN" not in text or path == "include/Game/va.h":
            continue
        masked = claims.mask_lexical_noise(text)
        for tag, head in heads.items():
            for start, end, args, _ in claims.macro_invocations(masked, head):
                line = inventory.line(path, start)
                if end is None or len(args) < 3:
                    inventory.errors.append((path, "claim", f"line {line}: malformed {tag}"))
                    continue
                yield path, line, tag, args[1] if tag.startswith("DATA_") else args[-1]


def inactive(inventory):
    """Offsets omitted by every actual including unit. No inferred declarations."""
    for path, lines in sorted(inventory.inactive.items()):
        text = inventory.texts[path].splitlines()
        start = prev = None
        for line in sorted(lines):
            if start is not None and line != prev + 1:
                yield path, start, prev, text[start - 1].strip()
                start = None
            if start is None:
                start = line
            prev = line
        if start is not None:
            yield path, start, prev, text[start - 1].strip()


def _write(path, header, rows):
    with path.open("w", newline="") as f:
        writer = csv.writer(f, delimiter="\t", lineterminator="\n")
        writer.writerow(header)
        writer.writerows(rows)


def report(root, inventory, sources, procedures, excluded, reviews):
    folder = root / "build/name-review"
    folder.mkdir(parents=True, exist_ok=True)
    evidence = Evidence(inventory, procedures, (s for group in sources.values() for s in group))
    prior = prior_reviews(root)
    names = []
    pending = []
    inferred = []
    decided = Counter()
    counts = defaultdict(Counter)
    roles = defaultdict(Counter)
    for identifier, d in identities(inventory.decls):
        proof, citations, leads = evidence.classify(d)
        mark = inventory.fingerprint(d)
        decision, reason, rationale = reviews.check(identifier, d, mark, proof)
        if decision:
            status = "reviewed" if decision == "native" or decision in INFERRED else "open"
        else:
            status = "attested" if proof == "attested" else "excluded" if proof in DIRECT else "open"
        if status == "open":
            pending.append((identifier, mark, d.locator, decision, reason, rationale))
        line = inventory.line(d.path, d.offset)
        column = d.offset - inventory.starts[d.path][line - 1] + 1
        if status == "open" or decision in INFERRED:
            # Every spelling no native record supplies, with what would settle
            # an open one. An undecided row has no decision yet.
            settle = SETTLE.search(f"{reason} | {rationale}")
            inferred.append((identifier, d.locator, d.path, line, d.kind, status,
                             decision or "undecided", settle[1].strip() if settle else "",
                             reason, rationale))
            decided[decision or "undecided"] += 1
            if decision == "unresolved" and not settle:
                decided["unsettled"] += 1
        pointers = prior.get((d.kind, "" if d.kind == "global" else d.path, d.qualified), ())
        names.append((identifier, mark, d.locator, d.path, line, column, d.kind, d.name, d.scope,
                      d.stage, d.signature, d.enclosing_type, d.slot, d.value, proof, citations, leads,
                      " | ".join(pointers), status, decision, reason, rationale))
        for group in (counts[d.path], roles[d.kind]):
            group.update({"total", proof, status})
    _write(folder / "names.tsv",
           (*HEADER[:3], "path", "line", "column", "kind", "name", "scope", "stage",
            "signature", "enclosing_type", "slot", "value", "proof", "citations", "leads",
            "previous", "status", *HEADER[3:]), names)
    _write(folder / "open.tsv", HEADER, pending)
    _write(folder / "inferred.tsv", ("id", "locator", "path", "line", "kind", "status", "decision",
                                     "settled_by", "evidence", "rationale"), inferred)
    _write(folder / "generated.tsv", ("path", "line", "macro", "label_or_owner"), generated(inventory))
    _write(folder / "inactive.tsv", ("path", "start", "end", "directive"), inactive(inventory))
    _write(folder / "unnamed.tsv", ("path", "kind", "max_per_unit"),
           ((p, k, v) for (p, k), v in sorted(inventory.unnamed.items())))
    _write(folder / "variants.tsv", ("path", "kind", "detail"), sorted(inventory.variants))
    _write(folder / "sources.tsv", ("source", "records"),
           ((s, len(items)) for s, items in sorted(sources.items())))
    for source, items in sources.items():
        if not items:
            inventory.errors.append((source, "evidence", "unavailable native input"))
    fields = ("total", "attested", "candidate", "pending", "unresolved", "language",
              "support", "inactive", "reviewed", "open")
    _write(folder / "kinds.tsv", ("kind", *fields),
           ((kind, *(roles[kind][k] for k in fields)) for kind in sorted(roles)))
    _write(folder / "files.tsv", ("path", "role", "units", "skipped_lines", *fields),
           ((p, "vendor" if p in excluded else "unit" if p in inventory.units[p] else "header",
             len(inventory.units.get(p, ())), len(inventory.inactive.get(p, ())),
             *(counts[p][k] for k in fields)) for p in sorted(inventory.units.keys() | excluded)))
    _write(folder / "extensions.tsv", ("path", "line", "extension"), sorted(inventory.extensions))
    invalid = reviews.gaps()
    _write(folder / "gaps.tsv", ("path_or_id", "kind", "detail"), sorted(inventory.errors + invalid))
    total = sum(roles.values(), Counter())
    total.update({"inferred-" + k: v for k, v in decided.items()})
    return total, invalid


def main(argv=None):
    from homm3.core import common
    parser = argparse.ArgumentParser(prog="homm3 name-review", description=__doc__.split("\n\n")[0])
    parser.add_argument("--jobs", type=int, default=2, help="parallel game translation units (default 2)")
    parser.add_argument("--check", action="store_true", help="require no open names or coverage gaps")
    args = parser.parse_args(argv)
    if common.IMAGE != "game":
        parser.error("this review follows the game manifest")
    root = Path(common.HOMM3_DIR)
    reviews = Reviews(root / REVIEW)
    inventory, excluded = extract(root, args.jobs)
    procedures, sources = native_sources(root)
    counts, invalid = report(root, inventory, sources, procedures, excluded, reviews)
    print(f"{len(inventory.units)} project files, {counts['total']} declaration spellings: "
          f"{counts['attested']} attested, {counts['candidate']} candidates, {counts['pending']} pending, "
          f"{counts['unresolved']} unresolved, {counts['language']} C++-defined, "
          f"{counts['support']} support, {counts['inactive']} inactive")
    print(f"{counts['reviewed']} manually reviewed, {counts['open']} open, "
          f"{len(inventory.errors)} coverage gaps, {len(invalid)} invalid decisions. "
          "Reports in build/name-review/")
    inferred = {k: counts["inferred-" + k] for k in ("keep", "nh3api", "unresolved", "rename", "undecided")}
    print(f"{sum(inferred.values())} spellings without a native source (inferred.tsv): "
          + ", ".join(f"{v} {k}" for k, v in inferred.items())
          + f"; {counts['inferred-unsettled']} unresolved without 'Settled by:'")
    if invalid:
        for ident, kind, message in invalid[:10]:
            print(f"{ident} {kind}: {message}", file=sys.stderr)
        return 1
    return int(args.check and bool(counts["open"] or inventory.errors))


if __name__ == "__main__":
    raise SystemExit(main())

"""Review positive Dreamcast source facts against the authored C++ AST.

This is a source review, not a comparison of SH4 and /Z7 structure. Clang
supplies declarations and written calls; VC6/retail still decides codegen.
Unmatched or ambiguous facts stay visible. No statements are synthesized,
counts equalized, source edited, or matching scores changed by this module.
"""
from __future__ import annotations

from collections import Counter, defaultdict, OrderedDict
import csv
from dataclasses import dataclass
import hashlib
import json
from pathlib import Path
import re
import subprocess
from typing import Any

from homm3.build import compilation_database
from homm3.core import clang, common
from homm3.core.project import Project
from homm3.vc6 import _source

SCHEMA = "homm3.source-facts.v1"
DEFAULT_SUPPRESSIONS = common.HOMM3_DIR / "config/source/dreamcast-audit-suppressions.tsv"
SUPPRESSION_COLUMNS = ("module", "dc_offset", "finding_id", "confidence", "reason")
CAUTION = (
    "Review leads from positive Dreamcast records, not retail-source verdicts. "
    "Zero findings means no disagreement in the checked facts, not complete "
    "source recovery. Coverage gaps and intentional platform differences "
    "must remain visible. Validate every adopted change with VC6 and retail."
)


class SuppressionError(ValueError):
    pass


@dataclass(frozen=True)
class Suppression:
    confidence: int
    reason: str


def load_suppressions(path: Path) -> dict[tuple[str, int, str], Suppression]:
    """Load reviewed cross-version exceptions; exact function identity is mandatory."""
    try:
        stream = path.open(newline="", encoding="utf-8")
    except OSError as exc:
        raise SuppressionError(f"cannot read audit suppressions {path}: {exc}") from exc
    with stream:
        reader = csv.DictReader(stream, delimiter="\t")
        if tuple(reader.fieldnames or ()) != SUPPRESSION_COLUMNS:
            raise SuppressionError(
                f"{path}: expected TSV header {' '.join(SUPPRESSION_COLUMNS)}")
        result = {}
        for line, row in enumerate(reader, 2):
            module = row["module"].strip()
            finding_id = row["finding_id"].strip()
            reason = row["reason"].strip()
            try:
                dc_offset = int(row["dc_offset"], 0)
            except ValueError as exc:
                raise SuppressionError(
                    f"{path}:{line}: invalid Dreamcast offset {row['dc_offset']!r}") from exc
            try:
                confidence = int(row["confidence"])
            except ValueError as exc:
                raise SuppressionError(
                    f"{path}:{line}: confidence must be an integer from 1 through 10") from exc
            if not module.endswith(".obj"):
                raise SuppressionError(f"{path}:{line}: module must end in .obj")
            if not re.fullmatch(r"[0-9a-f]{12}", finding_id):
                raise SuppressionError(f"{path}:{line}: finding_id must be 12 lowercase hex digits")
            if not 1 <= confidence <= 10:
                raise SuppressionError(
                    f"{path}:{line}: confidence must be an integer from 1 through 10")
            if not reason:
                raise SuppressionError(f"{path}:{line}: suppression reason is required")
            key = (module, dc_offset, finding_id)
            if key in result:
                raise SuppressionError(f"{path}:{line}: duplicate suppression key {key}")
            result[key] = Suppression(confidence, reason)
    return result


def apply_suppressions(results: list[dict],
                       suppressions: dict[tuple[str, int, str], Suppression]
                       ) -> list[tuple[str, int, str]]:
    """Move matching findings aside and return stale entries in selected functions.

    Only a function the audit compared (it carries the candidate's
    source_sha256) can show a suppression stale: one whose definition Clang
    could not locate or parse reports a coverage gap, not the finding's fix.
    """
    selected = {(row["module"], row["dc_offset"]) for row in results
                if "source_sha256" in row}
    applicable = {key for key in suppressions if key[:2] in selected}
    matched = set()
    for row in results:
        retained, suppressed = [], []
        for finding in row["findings"]:
            key = (row["module"], row["dc_offset"], finding["id"])
            if key not in suppressions:
                retained.append(finding)
                continue
            item = dict(finding)
            suppression = suppressions[key]
            item["suppression_confidence"] = suppression.confidence
            item["suppression_reason"] = suppression.reason
            suppressed.append(item)
            matched.add(key)
        row["findings"] = retained
        row["suppressed_findings"] = suppressed
    return sorted(applicable - matched)


def name_key(name: str) -> str:
    """Project case/underscore normalization; never drop type/ref syntax."""
    return name.replace("_", "").replace(" ", "").casefold()


def helper_key(name: str) -> str:
    """Recognize VC6's standard selector spelling without merging wrappers."""
    # Dreamcast names C-linkage zlib/runtime callees with their stdcall
    # argument-size decoration (gzread@12); the source spelling has none.
    key = re.sub(r"@\d+$", "", name_key(name).removeprefix("::"))
    # Clang's (anonymous namespace) is Dreamcast's `anonymous namespace'.
    key = key.replace("(anonymousnamespace)::", "`anonymousnamespace'::")
    return {"std::cppmin": "std::min", "std::cppmax": "std::max"}.get(key, key)


@dataclass(frozen=True)
class TypeFacts:
    base: str
    qualifiers: tuple[tuple[str, ...], ...]
    indirections: tuple[str, ...]
    arrays: tuple[str, ...]


def type_facts(text: str) -> TypeFacts | None:
    """Read cv/ref layers, refusing declarators we cannot interpret reliably.

    const T* and T* const differ; const T& and T const& agree. Template
    arguments remain part of the base type and are not flattened away.
    Function/member-pointer declarators require a richer type tree.
    """
    text = re.sub(r"\b(class|struct|enum)\s+", "", text).strip()
    text = text.replace("(anonymous namespace)", "`anonymous namespace'")
    if not text or "(" in text or ")" in text or "::*" in text.replace(" ", ""):
        return None
    arrays = []
    while m := re.search(r"\[([^][]*)\]\s*$", text):
        arrays.insert(0, re.sub(r"\s+", "", m[1]))
        text = text[:m.start()].rstrip()
    tokens = re.findall(r"&&|::|\w+|[^\s]", text)
    layers: list[list[str]] = [[]]
    pointers = []
    depth = 0
    for token in tokens:
        if token == "<":
            depth += 1
        elif token == ">":
            depth -= 1
            if depth < 0:
                return None
        if depth == 0 and token in ("*", "&", "&&"):
            pointers.append(token)
            layers.append([])
        else:
            layers[-1].append(token)
    if depth:
        return None
    qualifiers = []
    base = []
    for index, layer in enumerate(layers):
        cv = []
        nested = 0
        for token in layer:
            if token == "<":
                nested += 1
            if token == ">":
                nested -= 1
            if nested == 0 and token in ("const", "volatile"):
                cv.append(token)
            elif index == 0:
                base.append(token)
            else:
                return None
        qualifiers.append(tuple(sorted(cv)))
    if not base:
        return None
    return TypeFacts(" ".join(base), tuple(qualifiers), tuple(pointers), tuple(arrays))


def _base_type_key(text: str, aliases=None) -> str:
    """Expand known standard defaults without erasing explicit arguments.

    Clang can desugar std::string to basic_string<char>, while CodeView
    spells out all three template arguments. Keep nondefault traits and
    allocators distinct, including in nested template arguments.
    """
    key = name_key(text).removeprefix("::")
    if key in {"int64", "longlong"}:
        return "longlong"
    key = (aliases or {}).get(key, key)
    if key == "std::string":
        return "std::basicstring<char,std::chartraits<char>,std::allocator<char>>"
    head, opening, tail = key.partition("<")
    if not opening or not tail.endswith(">"):
        return key
    arguments = []
    depth = start = 0
    body = tail[:-1]
    for index, token in enumerate(body):
        if token == "<":
            depth += 1
        elif token == ">":
            depth -= 1
        elif token == "," and depth == 0:
            arguments.append(body[start:index])
            start = index + 1
        if depth < 0:
            return key
    if depth or not body[start:]:
        return key
    arguments.append(body[start:])
    arguments = [_base_type_key(arg, aliases) for arg in arguments]
    if head == "std::basicstring":
        if len(arguments) == 1:
            arguments.append("std::chartraits<" + arguments[0] + ">")
        if len(arguments) == 2:
            arguments.append("std::allocator<" + arguments[0] + ">")
    elif head == "std::vector" and len(arguments) == 1:
        arguments.append("std::allocator<" + arguments[0] + ">")
    return head + "<" + ",".join(arguments) + ">"


def type_differences(expected: str, actual: str, *, aliases=None) -> tuple[list[str], list[str]]:
    aliases = {name_key(k): name_key(v) for k, v in (aliases or {}).items()}
    left, right = type_facts(expected), type_facts(actual)
    if left is None or right is None:
        return [], ["type declarator is outside the supported cv/ref grammar"]
    differences = []
    if left.qualifiers != right.qualifiers:
        differences.append("qualifiers")
    if left.indirections != right.indirections:
        differences.append("reference/pointer")
    # Extents and base types are reviewed too, but distinguished from cv/ref.
    if _base_type_key(left.base, aliases) != _base_type_key(right.base, aliases):
        differences.append("base-type")
    if left.arrays != right.arrays:
        differences.append("array-extent")
    return differences, []


def json_documents(text: str) -> list[dict]:
    """Clang's filtered AST dump contains adjacent JSON documents."""
    decoder = json.JSONDecoder()
    rows = []
    at = 0
    while at < len(text):
        while at < len(text) and text[at].isspace():
            at += 1
        if at == len(text):
            break
        row, at = decoder.raw_decode(text, at)
        rows.append(row)
    return rows


def _loc(node: dict, key: str = "loc") -> dict:
    value = node.get(key, {})
    return value.get("expansionLoc", value)


def _begin(node: dict) -> dict:
    value = node.get("range", {}).get("begin", {})
    return value.get("expansionLoc", value)


def _line(source: str, offset: int) -> int:
    return source.count("\n", 0, offset) + 1


_SCALARS = frozenset({"bool", "char", "signed char", "unsigned char", "short",
                      "unsigned short", "int", "unsigned int", "long", "unsigned long",
                      "float", "double", "long double", "__int64", "unsigned __int64",
                      "wchar_t", "void"})


def _extent(node: dict) -> dict:
    """End-exclusive file offsets of a node; `macro` marks expansion-only text."""
    span = node.get("range", {})
    begin, end = span.get("begin", {}), span.get("end", {})
    macro = any("spellingLoc" in item or "expansionLoc" in item for item in (begin, end))
    begin, end = begin.get("expansionLoc", begin), end.get("expansionLoc", end)
    return {"begin": begin.get("offset"),
            "end": None if end.get("offset") is None else end["offset"] + end.get("tokLen", 0),
            "macro": macro}


def _type(node: dict) -> str:
    value = node.get("type", {})
    return value.get("desugaredQualType", value.get("qualType", ""))


def _unwrap(node: dict) -> dict:
    while node.get("kind") in ("ImplicitCastExpr", "ParenExpr", "ExprWithCleanups") \
            and len(node.get("inner", [])) == 1:
        node = node["inner"][0]
    return node


def _receiver(text: str) -> str | None:
    facts = type_facts(text)
    return facts.base if facts else None


def _call_name(node: dict, source: str, scope: str | None = None) -> str | None:
    inner = node.get("inner", [])
    if node.get("kind") in ("CXXConstructExpr", "CXXTemporaryObjectExpr"):
        owner = _receiver(_type(node))
        return owner + "::" + owner.rsplit("::", 1)[-1] if owner else None
    if not inner:
        return None
    head = _unwrap(inner[0])
    if head.get("kind") == "MemberExpr":
        receiver = head.get("inner", [])
        owner = _receiver(_type(receiver[0])) if receiver else None
        return owner + "::" + head["name"] if owner else None
    if head.get("kind") == "DeclRefExpr":
        declaration = head.get("referencedDecl", {})
        name = declaration.get("name")
        begin = _begin(head).get("offset")
        end = head.get("range", {}).get("end", {})
        end = end.get("expansionLoc", end)
        written = source[begin:end.get("offset", 0) + end.get("tokLen", 0)] if begin is not None else ""
        qualified = re.fullmatch(r"([\w:]+)(?:<[\s\S]*>)?", written)
        if qualified and "::" in qualified[1]:
            # Template arguments identify an overload, not a different named
            # helper group. Preserve the written namespace for explicit calls.
            return qualified[1]
        if declaration.get("kind") == "CXXMethodDecl" and node.get("kind") == "CallExpr":
            # A plain call to a method names a static member. Clang's range
            # can start after a written qualifier; otherwise the enclosing
            # class owns it. Its first inner argument is not a receiver.
            before = re.search(r"([A-Za-z_][\w:]*)::\s*$", source[max(0, begin - 200):begin]) \
                if begin is not None else None
            if before and name:
                return before[1] + "::" + name
            return scope + "::" + name if scope and name else None
        if declaration.get("kind") in ("CXXMethodDecl", "CXXConversionDecl"):
            owner = _receiver(_type(inner[1])) if len(inner) > 1 else None
            return owner + "::" + name if owner and name else None
        if declaration.get("kind") == "FunctionDecl":
            # An unresolved namespace stays a correlation, not an overload ID.
            return name
    return None


def semantic_name_key(name: str) -> str:
    """Fold the documented scope/Hungarian convention, not arbitrary renames.

    Callers must retain exact-name priority and reject ambiguous fallbacks.
    This is for value names; class/type spelling uses name_key unchanged.
    """
    name = re.sub(r"^[msg]_", "", name)
    name = re.sub(r"^(?:psz|sz|dw|lp|b|c|d|f|i|n|p|s|u|w)(?=[A-Z])", "", name)
    return name_key(name)


def _aliases(source: str, node: dict) -> list[str]:
    """Use owning comments, never invent a second name ledger."""
    at = _begin(node).get("offset", _loc(node).get("offset", 0))
    preceding = source[:at].splitlines()
    found = []
    for line in reversed(preceding[-5:]):
        if not line.strip():
            continue
        # An access label may separate the owning annotation from its member.
        if re.fullmatch(r"\s*(public|protected|private)\s*:\s*", line):
            continue
        if not line.lstrip().startswith("//"):
            break
        match = re.search(r"Before normalization(?:\s*\([^)]*\))?:\s*(.*?)\.\s*$", line)
        if match:
            found.extend(part.strip() for part in match[1].split(","))
    return found


def extract_function(documents: list[dict], mangled: str, path: Path,
                     source: str) -> dict:
    matches = []
    for node in documents:
        if node.get("mangledName") != mangled or node.get("isImplicit"):
            continue
        if not any(child.get("kind") == "CompoundStmt" for child in node.get("inner", [])):
            continue
        file = _loc(node).get("file")
        if file and Path(file).resolve() == path.resolve():
            matches.append(node)
    if len(matches) != 1:
        raise ValueError(f"expected one authored definition of {mangled}, found {len(matches)}")
    root = matches[0]
    function_type = _type(root)
    signature = re.fullmatch(r"([^()]*)\([^()]*\)(.*)", function_type)
    result: dict[str, Any] = {
        "name": root.get("name"), "mangled": mangled,
        "path": str(path), "line": _line(source, _loc(root).get("offset", 0)),
        "function_type": function_type, "parameters": [], "locals": [],
        "calls": [], "automatic_objects": [], "gaps": [],
    }
    if signature:
        if root["kind"] not in ("CXXConstructorDecl", "CXXDestructorDecl"):
            result["return"] = signature[1].strip()
        result["method_cv"] = sorted(re.findall(r"\b(?:const|volatile)\b", signature[2]))
    else:
        result["gaps"].append("function return/member qualifiers use an unsupported declarator")
    result["extent"] = _extent(root)
    # Declaration, initializer and use extents let a caller rewrite a
    # disposable source copy (or respell a name); the audit comparison never
    # reads them.
    locals_by_id: dict[str, dict] = {}
    for child in root.get("inner", []):
        if child.get("kind") == "ParmVarDecl":
            parameter = {"name": child.get("name", ""),
                "type": _type(child), "line": _line(source, _loc(child).get("offset", 0)),
                "offset": _loc(child).get("offset"), "aliases": _aliases(source, child),
                "uses": []}
            result["parameters"].append(parameter)
            if child.get("id"):
                locals_by_id[child["id"]] = parameter
            # A by-value class parameter is destroyed on the callee's exit.
            typ = type_facts(_type(child))
            if typ and not typ.indirections and not typ.arrays and typ.base not in _SCALARS:
                result["automatic_objects"].append({"type": typ.base,
                    "line": _line(source, _loc(child).get("offset", 0))})

    try:
        decoded = _source.demangle(mangled)
    except ValueError:
        decoded = None
    scope = "::".join(reversed(decoded.scope)) if decoded and decoded.scope else None
    temporaries: dict[tuple[int, str], dict] = {}
    result["temporaries"] = []

    def visit(node: dict, statement: int | None = None, parent: dict | None = None,
              position: int = 0) -> None:
        kind = node.get("kind")
        if node.get("isInvalid") or kind == "RecoveryExpr":
            raise ValueError("selected function contains invalid/recovered AST nodes")
        offset = _begin(node).get("offset")
        if kind in ("LambdaExpr", "CXXRecordDecl", "FunctionDecl", "CXXMethodDecl"):
            result["gaps"].append("nested callable/type body excluded from caller facts")
            return
        if kind == "CXXDefaultArgExpr":
            return  # supplied by a declaration, not written at this call site
        if kind == "VarDecl":
            local = {"name": node.get("name", ""),
                "type": _type(node), "line": _line(source, _loc(node).get("offset", 0)),
                "offset": _loc(node).get("offset"), "aliases": _aliases(source, node)}
            sole = parent is not None and parent.get("kind") == "DeclStmt" \
                and len(parent.get("inner", [])) == 1
            initializer = node.get("inner", [])
            local.update(
                storage_class=node.get("storageClass"),
                declaration=_extent(parent) if sole else None,
                initializer=(_extent(initializer[-1])
                             if node.get("init") == "c" and initializer else None),
                uses=[])
            result["locals"].append(local)
            if node.get("id"):
                locals_by_id[node["id"]] = local
            typ = type_facts(_type(node))
            if typ and not typ.indirections and node.get("storageClass") not in ("static", "extern") \
                    and not node.get("tls"):
                result["automatic_objects"].append({"type": typ.base,
                    "line": _line(source, _loc(node).get("offset", 0))})
        if kind == "DeclRefExpr":
            local = locals_by_id.get(node.get("referencedDecl", {}).get("id"))
            if local is not None:
                parent_kind = (parent or {}).get("kind")
                modifies = (
                    (parent_kind == "CompoundAssignOperator" and position == 0)
                    or (parent_kind == "BinaryOperator" and position == 0
                        and parent.get("opcode") == "=")
                    or (parent_kind == "UnaryOperator"
                        and parent.get("opcode") in ("++", "--", "&")))
                local["uses"].append({**_extent(node), "modifies": modifies})
        if kind == "CXXBindTemporaryExpr" and node.get("dtor"):
            typ = type_facts(_type(node))
            if typ:
                result["automatic_objects"].append({"type": typ.base,
                    "line": _line(source, offset or 0)})
        if kind in ("MaterializeTemporaryExpr", "CXXBindTemporaryExpr", "CXXTemporaryObjectExpr"):
            typ = type_facts(_type(node))
            if typ and offset is not None and not typ.indirections \
                    and re.match(r"[A-Za-z_][\w:<>, ]*$", typ.base) \
                    and typ.base not in _SCALARS \
                    and (offset, typ.base) not in temporaries:
                temporaries[(offset, typ.base)] = {
                    "type": typ.base, "line": _line(source, offset), "offset": offset,
                    "destructor": False}
                result["temporaries"].append(temporaries[(offset, typ.base)])
            if typ and (offset, typ.base) in temporaries and kind == "CXXBindTemporaryExpr":
                temporaries[(offset, typ.base)]["destructor"] = True
        if kind == "CXXDeleteExpr" and node.get("inner") and offset is not None:
            # A delete-expression names the deleting destructor Dreamcast
            # calls; Clang has no CallExpr for it.
            typ = type_facts(_type(_unwrap(node["inner"][0])))
            if typ and len(typ.indirections) == 1 and typ.base not in _SCALARS:
                form = "vector" if node.get("isArray") else "scalar"
                result["calls"].append({"name": f"{typ.base}::`{form} deleting destructor'",
                    "offset": offset, "line": _line(source, offset), "statement": statement})
        if kind == "CXXConstructExpr" and offset is not None:
            typ = type_facts(_type(node))
            if typ and typ.arrays and not typ.indirections:
                # An array of class objects is constructed through the
                # compiler's element loop, which Dreamcast names.
                result["calls"].append({"name": "`vector constructor iterator'",
                    "offset": offset, "line": _line(source, offset), "statement": statement})
        if kind in ("CallExpr", "CXXMemberCallExpr", "CXXOperatorCallExpr", "CXXConstructExpr", "CXXTemporaryObjectExpr"):
            name = _call_name(node, source, scope)
            if name and offset is not None:
                call = {"name": name, "offset": offset,
                        "line": _line(source, offset), "statement": statement}
                if kind == "CXXConstructExpr":
                    arguments = node.get("inner", [])
                    own = type_facts(_type(node))
                    other = type_facts(_type(arguments[0])) if len(arguments) == 1 else None
                    # An authored copy/move construction is not a written
                    # helper call; flag it so call inventories can skip it.
                    call["copy"] = bool(own and other and own.base == other.base)
                result["calls"].append(call)
            else:
                result["gaps"].append(f"unresolved authored call at line {_line(source, offset or 0)}")
        for index, child in enumerate(node.get("inner", [])):
            child_statement = _begin(child).get("offset") if kind == "CompoundStmt" else statement
            visit(child, child_statement, node, index)

    for child in root.get("inner", []):
        if child.get("kind") in ("CompoundStmt", "CXXCtorInitializer"):
            visit(child)
    result["calls"].sort(key=lambda row: row["offset"])
    result["gaps"] = sorted(set(result["gaps"]))
    bodies = [child for child in root.get("inner", []) if child.get("kind") == "CompoundStmt"]
    result["layout"] = body_layout(bodies[-1], source)
    return result


_CALL_KINDS = frozenset({"CallExpr", "CXXMemberCallExpr", "CXXOperatorCallExpr",
                         "CXXConstructExpr", "CXXTemporaryObjectExpr"})
_SKIPPED_BODIES = frozenset({"LambdaExpr", "CXXRecordDecl", "FunctionDecl", "CXXMethodDecl"})
# A label line emits nothing itself; its statement records its own line.
_LABELS = frozenset({"CaseStmt", "DefaultStmt", "LabelStmt"})


def _end_offset(node: dict) -> int | None:
    end = node.get("range", {}).get("end", {})
    end = end.get("expansionLoc", end)
    return end.get("offset")


def _line_statements(node: dict) -> list[dict]:
    """Children of *node* that begin their own source statement.

    A braced child is a lexical block; an unbraced if/else/loop/case body
    is a statement on its own line. Conditions stay with their statement.
    """
    kind = node.get("kind")
    inner = [child for child in node.get("inner", []) if child]
    if kind == "CompoundStmt":
        return inner
    if not inner:
        return []
    if kind == "IfStmt":
        return inner[-2:] if node.get("hasElse") and len(inner) >= 3 else inner[-1:]
    if kind in ("WhileStmt", "ForStmt", "SwitchStmt", "CaseStmt", "DefaultStmt", "LabelStmt"):
        return inner[-1:]
    if kind == "DoStmt":
        return inner[:1]
    return []


_CONTROL = frozenset({"IfStmt", "ForStmt", "WhileStmt", "DoStmt", "SwitchStmt"})
# Dreamcast's S_BLOCK32 records give if/switch substatements their own scope
# (statement, substatement, block) but loop bodies none (statement, block).
_SELECTION = frozenset({"IfStmt", "SwitchStmt"})


def body_layout(body: dict, source: str) -> dict:
    """Statement lines, C++ scopes and call/declaration owners of a body.

    Line numbers are physical lines of *source*. `statements` holds the
    first line of every statement (compound children and unbraced bodies),
    the opening brace (prolog) and closing brace (epilog). `scopes` follows
    the scope model of Dreamcast's S_BLOCK32 records in source order: a
    selection/iteration statement is a scope (`statement`), each if/switch
    substatement is an implicit scope (`substatement`; loop bodies have
    none) and every braced block is a scope (`block`). `calls`
    maps a call's offset to the first line of its enclosing statement, and
    `declarations` a declaration's offset to its innermost scope (None = the
    function block).
    """
    begin, end = _begin(body).get("offset"), _end_offset(body)
    layout: dict[str, Any] = {
        "begin_line": _line(source, begin or 0),
        "end_line": _line(source, end if end is not None else begin or 0),
        "statements": [], "scopes": [], "calls": {}, "declarations": {}}
    statements = {layout["begin_line"]: "prolog", layout["end_line"]: "epilog"}

    def enter(node: dict, parent: int | None, kind: str, owner: str) -> int | None:
        start, finish = _begin(node).get("offset"), _end_offset(node)
        if start is None or finish is None:
            return parent
        layout["scopes"].append({"begin_line": _line(source, start), "end_line": _line(source, finish),
                                 "parent": parent, "kind": kind, "owner": owner})
        return len(layout["scopes"]) - 1

    def visit(node: dict, statement: int, scope: int | None) -> None:
        kind = node.get("kind")
        if kind in _SKIPPED_BODIES:
            return
        offset = _begin(node).get("offset")
        if kind in _CALL_KINDS and offset is not None:
            layout["calls"][offset] = statement
        if kind in _CONTROL:
            scope = enter(node, scope, "statement", kind)
        if kind == "VarDecl":
            at = _loc(node).get("offset")
            if at is not None:
                layout["declarations"][at] = scope
        heads = {id(child) for child in _line_statements(node)}
        condition = None
        if kind == "DoStmt" and len(node.get("inner", [])) > 1:
            at = _begin(node["inner"][-1]).get("offset")
            if at is not None:
                condition = node["inner"][-1]
                statements.setdefault(_line(source, at), "DoStmt")
        for child in node.get("inner", []):
            if not child:
                continue
            child_statement, child_scope = statement, scope
            if child is condition:
                child_statement = _line(source, _begin(child)["offset"])
            elif id(child) in heads:
                if kind in _SELECTION:
                    child_scope = enter(child, child_scope, "substatement", kind)
                start = _begin(child).get("offset")
                if child.get("kind") == "CompoundStmt":
                    child_scope = enter(child, child_scope, "block", kind)
                elif start is not None and child.get("kind") not in _LABELS:
                    child_statement = _line(source, start)
                    statements.setdefault(child_statement, child.get("kind", ""))
            visit(child, child_statement, child_scope)

    visit(body, layout["begin_line"], None)
    layout["statements"] = [{"line": line, "kind": kind} for line, kind in sorted(statements.items())]
    return layout


def parse_candidate(path: Path, mangled: str, root: Path = common.HOMM3_DIR) -> dict:
    return CandidateParser(root)(path, mangled)


class CandidateParser:
    """Compiler commands and filtered ASTs for one audit invocation only."""
    def __init__(self, root: Path = common.HOMM3_DIR, *, batch=False, project=None):
        self.project = project or Project(root)
        self.root, self.batch = self.project.root, batch
        self.commands = None
        self.dumps = OrderedDict()
        self.sources = {}
        self.includers = None

    def __call__(self, path: Path, mangled: str, translation_unit: Path | None = None,
                 *, module: str | None = None) -> dict:
        """*translation_unit* compiles a definition that lives in a header;
        without one, a header is parsed through translation_unit_for()."""
        display_path = path
        path = path.resolve()
        unit = self._compiling_unit(path, translation_unit, module)
        commands = self._unit_commands(unit)
        names = _source.source_names(mangled)
        if not names:
            raise ValueError("compiler-generated or unsupported source identity")
        selector = names[0]
        decoded = _source.demangle(mangled)
        if (self.batch and decoded.scope and not decoded.note
                and all(re.fullmatch(r'[A-Za-z_]\w*', part) for part in decoded.scope)):
            # The trailing :: selects members, not an unrestricted class/TU
            # dump. Clang emits independently located declaration documents.
            selector = '::'.join(reversed(decoded.scope)) + '::'
        indexed, returncode, diagnostics = self._dump(unit, commands, selector)
        source, digest = self._source(path)
        candidate = extract_function(indexed.get(mangled, []), mangled, display_path, source)
        if returncode:
            candidate['gaps'].append('Clang reported TU errors; selected definition was recovered, '
                                     'but the audit is incomplete:\n' + diagnostics)
        candidate['source_sha256'] = digest
        return candidate

    def _compiling_unit(self, path: Path, translation_unit: Path | None, module: str | None) -> Path:
        self._load_commands()
        if path in self.commands:
            return path
        if translation_unit is not None:
            return translation_unit.resolve()
        return self.translation_unit_for(path, module) or path

    def translation_unit_for(self, header: Path, module: str | None = None) -> Path | None:
        """A manifest unit whose include closure reaches *header*: the one
        named like the Dreamcast *module* that emitted the body when it
        includes the header, else the first such unit by path, preferring
        units of the header's own tree (include/Game/x.h -> src/Game). A
        header has no profile of its own; any including unit supplies one."""
        from homm3.core.cc_wrap import scan_header_deps
        self._load_commands()
        if self.includers is None:
            self.includers, cache = defaultdict(list), {}
            for unit in sorted(self.commands):
                if len(self.commands[unit]) != 1:
                    continue
                for dependency in scan_header_deps(unit, *self.project.includes, cache=cache):
                    self.includers[Path(dependency)].append(unit)
        units = self.includers.get(header.resolve(), [])
        if module:
            stem = module.lower().removesuffix(".obj")
            named = [unit for unit in units if unit.stem.lower() == stem]
            if named:
                return named[0]
        tree = header.resolve().parent.name
        own = [unit for unit in units if unit.parent.name == tree]
        return (own or units or [None])[0]

    def _load_commands(self):
        if self.commands is None:
            compiler, mirror = clang.clang_bin(), clang.mirror(self.root, self.project.toolchain)
            if not compiler or not mirror:
                raise ValueError("Clang or the VC6 header mirror is unavailable")
            includes = [mirror, *(clang.lowercase_include(path, self.root)
                                  for path in self.project.includes)]
            self.commands = {}
            for row in compilation_database.commands(self.project.manifest,
                    self.root, compiler, includes):
                self.commands.setdefault(Path(row['file']).resolve(), []).append(row)

    def _unit_commands(self, unit: Path) -> list[dict]:
        self._load_commands()
        commands = self.commands.get(unit, [])
        if len(commands) != 1:
            raise ValueError(f"expected one compiler profile for {unit}, found {len(commands)}")
        return commands

    def _dump(self, unit: Path, commands: list[dict], selector: str):
        key = (unit, selector)
        if key not in self.dumps:
            args = [arg for arg in commands[0]['arguments'] if arg != '/c']
            args[-1:-1] = ['-fsyntax-only', '-ferror-limit=0', '-Xclang', '-ast-dump=json',
                           '-Xclang', '-ast-dump-filter=' + selector]
            completed = subprocess.run(args, cwd=self.root, text=True, capture_output=True, timeout=120)
            documents = json_documents(completed.stdout)
            indexed = {}
            for document in documents:
                indexed.setdefault(document.get('mangledName'), []).append(document)
            self.dumps[key] = (indexed, completed.returncode, completed.stderr[-3000:])
            if len(self.dumps) > 8:
                self.dumps.popitem(last=False)
        self.dumps.move_to_end(key)
        return self.dumps[key]

    def _source(self, path: Path) -> tuple[str, str]:
        if path not in self.sources:
            data = path.read_bytes()
            # Clang offsets count bytes: one character per byte keeps every
            # offset and slice aligned past non-ASCII comment text.
            self.sources[path] = (data.decode("latin-1"), hashlib.sha256(data).hexdigest())
        return self.sources[path]

    def locate(self, path: Path, claim_line: int, *, module: str | None = None) -> str:
        """Mangled name of the definition a DC_ADDRESS claim at *claim_line*
        annotates: the first authored body after the claim's annotation block."""
        path = path.resolve()
        source, _ = self._source(path)
        name = definition_name(source, claim_line)
        if not name:
            raise ValueError(f"no definition follows the DC_ADDRESS claim at line {claim_line}")
        unit = self._compiling_unit(path, None, module)
        indexed, _, _ = self._dump(unit, self._unit_commands(unit), name)
        best = None
        for mangled, documents in indexed.items():
            for node in documents:
                if not mangled or node.get("isImplicit"):
                    continue
                if not any(child.get("kind") == "CompoundStmt" for child in node.get("inner", [])):
                    continue
                file = _loc(node).get("file")
                if file and Path(file).resolve() != path:
                    continue
                line = _line(source, _loc(node).get("offset", 0))
                if line > claim_line and (best is None or line < best[0]):
                    best = (line, mangled)
        if best is None or best[0] > claim_line + DEFINITION_WINDOW:
            raise ValueError(f"no authored definition of {name} follows the DC_ADDRESS claim "
                             f"at line {claim_line}")
        return best[1]


# A claim annotates the definition right below it: allow the other claim
# macros, comments and a wrapped declarator between them.
DEFINITION_WINDOW = 12
_CLAIM_LINE = re.compile(r"\s*(?://|/\*|\*|[A-Z][A-Z0-9_]*\(|#|$)")


def definition_name(source: str, claim_line: int) -> str | None:
    """The qualified function name declared after the claim at *claim_line*
    (1-based), skipping annotation macros and comments."""
    lines = source.split("\n")
    for text in lines[claim_line:claim_line + DEFINITION_WINDOW]:
        if _CLAIM_LINE.match(text):
            continue
        match = re.search(r"((?:[A-Za-z_]\w*::)*~?[A-Za-z_]\w*)\s*\(", text)
        if match:
            return match.group(1)
    return None


def compare_facts(expected: dict, candidate: dict, *, aliases=None) -> dict:
    """Facts use source names/types/line anchors, never machine-code counts."""
    findings = []
    gaps = list(expected.get("gaps", [])) + list(candidate.get("gaps", []))
    checked = Counter()

    def finding(kind: str, subject: str, dc: Any, cpp: Any, identity_cpp: Any = None,
                **where) -> None:
        # identity_cpp replaces candidate facts that move with unrelated
        # edits (line numbers) so a reviewed suppression keeps its key.
        identity = json.dumps([kind, subject, dc, cpp if identity_cpp is None else identity_cpp],
                              sort_keys=True)
        findings.append({"id": hashlib.sha256(identity.encode()).hexdigest()[:12],
            "kind": kind, "subject": subject, "dreamcast": dc, "candidate": cpp, **where})

    def compare_type(dc: dict, cpp: dict, role: str) -> None:
        differences, unsupported = type_differences(dc["type"], cpp["type"], aliases=aliases)
        subject = role + " " + (dc.get("name") or "<unnamed>")
        if unsupported:
            gaps.append(subject + ": " + "; ".join(unsupported))
            return
        checked[role + " types"] += 1
        if differences:
            finding("type", subject, dc["type"], cpp["type"],
                    aspects=differences, candidate_line=cpp.get("line"))

    def spelling(dc: dict, cpp: dict, role: str) -> None:
        # Folding and `Before normalization` aliases only correlate names: a
        # proven original spelling wins over case, underscores and
        # Hungarian/scope prefixes. A positional parameter of an unrelated
        # name is left alone (another variable or a deliberate project name
        # needs review, not a respelling).
        if not dc.get("name") or not cpp.get("name"):
            return
        checked[role + " spellings"] += 1
        correlated = (semantic_name_key(dc["name"]) == semantic_name_key(cpp["name"])
                      or dc["name"] in cpp.get("aliases", ()))
        if dc["name"] != cpp["name"] and correlated:
            finding("spelling", role + " " + dc["name"], dc["name"], cpp["name"],
                    candidate_line=cpp.get("line"))

    if "return" in expected:
        if "return" in candidate:
            compare_type({"name": "", "type": expected["return"]},
                         {"type": candidate["return"]}, "return")
        else:
            gaps.append("candidate return type unavailable")
    if "method_cv" in expected:
        if "method_cv" in candidate:
            checked["member qualifiers"] += 1
            if expected["method_cv"] != candidate["method_cv"]:
                finding("member-qualifiers", "this", expected["method_cv"], candidate["method_cv"])
        else:
            gaps.append("candidate member qualifiers unavailable")
    dc_params = [row for row in expected.get("parameters", [])
                 if row["name"] not in ("this", "__$ReturnUdt")]
    cpp_params = candidate.get("parameters", [])
    if len(dc_params) == len(cpp_params):
        for dc, cpp in zip(dc_params, cpp_params):
            compare_type(dc, cpp, "parameter")
            spelling(dc, cpp, "parameter")
        left = [name_key(row["name"]) for row in dc_params]
        right = [name_key(row["name"]) for row in cpp_params]
        if len(set(left)) == len(left) and set(left) == set(right) and left != right:
            finding("parameter-order", "named parameters", [row["name"] for row in dc_params],
                    [row["name"] for row in cpp_params])
    else:
        gaps.append(f"parameter inventory differs ({len(dc_params)} recorded, {len(cpp_params)} authored); "
                    "optimized-out/hidden parameters or a platform ABI difference need review")
    # Prefer names/legacy aliases, then the documented naming convention.
    local_index = defaultdict(list)
    for row in candidate.get("locals", []):
        # An explicit owning alias takes precedence over coincidental spelling:
        # DC's player/iThisPlayer can otherwise join the wrong C++ local.
        names = row.get("aliases") or [row["name"]]
        for key in {name_key(name) for name in names}:
            local_index[key].append(row)
    dc_counts = Counter(name_key(row["name"]) for row in expected.get("locals", []))
    semantic_counts = Counter(semantic_name_key(row["name"])
                              for row in expected.get("locals", []))
    for row in expected.get("locals", []):
        matches = local_index[name_key(row["name"])]
        count = dc_counts[name_key(row["name"])]
        if not matches:
            key = semantic_name_key(row["name"])
            matches = [cpp for cpp in candidate.get("locals", [])
                       if not cpp.get("aliases") and semantic_name_key(cpp["name"]) == key]
            count = semantic_counts[key]
        if len(matches) != 1 or count != 1:
            gaps.append(f"local {row['name']}: " + ("no named/annotated C++ counterpart" if not matches
                        else "ambiguous shadowed name; scope correlation required"))
        else:
            compare_type(row, matches[0], "local")
            spelling(row, matches[0], "local")
    # Source call order is checked only for unique named anchors on distinct
    # source lines/statements. Do not compare argument evaluation order,
    # repeated loop calls, or SH4 scheduling/address order.
    enclosing = None
    try:
        decoded = _source.demangle(candidate.get("mangled", ""))
        if decoded and decoded.scope:
            enclosing = helper_key("::".join(reversed(decoded.scope)))
    except ValueError:
        pass
    dc_calls = defaultdict(list)
    for row in expected.get("calls", []):
        dc_calls[helper_key(row["name"])].append(row)
    cpp_calls = defaultdict(list)
    for row in candidate.get("calls", []):
        cpp_calls[helper_key(row["name"])].append(row)
    anchors = []
    for key, rows in dc_calls.items():
        # The two public selectors have unambiguous source names. Other STL
        # groups still need correlation of port-specific implementation types.
        if (key.startswith("std::") and key not in ("std::min", "std::max")) \
                or rows[0]["name"].startswith(("_", "?", "<")):
            continue
        checked["named helper groups"] += 1
        actual = cpp_calls.get(key, [])
        if not actual and "::" in key and key.rsplit("::", 1)[0] == enclosing:
            # An unqualified call from inside the callee's own namespace or
            # class names it without the qualifier Dreamcast records.
            actual = cpp_calls.get(key.rsplit("::", 1)[1], [])
        # A source object lifetime owns its destructor even though Clang does
        # not emit an authored CallExpr at scope exit. Do not invent an order
        # anchor from the declaration's location or count heap pointers here.
        if not actual and "::~" in key:
            owner = key.rsplit("::~", 1)[0]
            if any(name_key(obj["type"]) == owner for obj in candidate.get("automatic_objects", [])):
                checked["automatic destructor boundaries"] += 1
                continue
        if not actual:
            finding("helper", rows[0]["name"],
                    [{"file": row.get("file"), "line": row["line"]} for row in rows],
                    "no corresponding authored call; inspect expansion or platform boundary")
        elif len(rows) == 1 and len(actual) == 1:
            anchors.append((rows[0], actual[0]))
    for index, (left_dc, left_cpp) in enumerate(anchors):
        for right_dc, right_cpp in anchors[index + 1:]:
            if left_dc.get("file") != right_dc.get("file") or left_dc["line"] == right_dc["line"]:
                continue
            if left_cpp.get("statement") is None or right_cpp.get("statement") is None \
                    or left_cpp["statement"] == right_cpp["statement"]:
                continue
            checked["source-order pairs"] += 1
            if (left_dc["line"] < right_dc["line"]) != (left_cpp["offset"] < right_cpp["offset"]):
                finding("source-order", left_dc["name"] + " / " + right_dc["name"],
                        [left_dc["line"], right_dc["line"]], [left_cpp["line"], right_cpp["line"]],
                        identity_cpp="reversed")
    return {"findings": findings, "coverage_gaps": sorted(set(gaps)), "checked": dict(checked)}


def expected_facts(dossier, procedure, types) -> dict:
    shape = dossier.shape
    owner_file = shape.source_file.replace("\\", "/").rsplit("/", 1)[-1].casefold()
    calls = []
    for statement in shape.statements:
        if statement.source_file.replace("\\", "/").rsplit("/", 1)[-1].casefold() != owner_file:
            continue
        for call in statement.calls:
            if call.name:
                calls.append({"name": call.name, "file": statement.source_file,
                              "line": statement.source_line})
    result = {"parameters": [], "locals": [row.to_dict() for row in shape.locals],
              "calls": calls, "gaps": []}
    if shape.line_map and shape.line_map.bodyless:
        result["gaps"].append("Dreamcast has a minimal/bodyless procedure; implementation source facts unavailable")
    function = types.get(procedure.type_index)
    if function["kind"] != "function":
        result["gaps"].append("formal Dreamcast signature unavailable; parameter inventory is only a lower bound")
        return result
    arguments = types.get(function["arguments"]).get("types")
    if arguments is None:
        result["gaps"].append("formal Dreamcast argument list unavailable")
        return result
    parameters = [v for v in procedure.variables if v.kind == "param" and v.name not in ("this", "__$ReturnUdt")]
    complete_names = len(parameters) == sum(t != 0 for t in arguments)
    if not complete_names:
        result["gaps"].append("partial Dreamcast parameter names; named parameter order unchecked")
    for index, typ in enumerate(arguments):
        if typ == 0:
            result["gaps"].append("variadic signature boundary requires review")
            continue
        result["parameters"].append({"name": parameters[index].name if complete_names else "",
                                     "type": types.declaration(typ)})
    owner = types.get(function.get("owner", 0)).get("name", "").rsplit("::", 1)[-1]
    method = procedure.name.rsplit("::", 1)[-1]
    if function["returns"] and not (owner and method in (owner, "~" + owner)):
        result["return"] = types.declaration(function["returns"])
    this_type = function.get("this")
    if this_type:
        facts = type_facts(types.declaration(this_type))
        if facts:
            result["method_cv"] = list(facts.qualifiers[0])
        else:
            result["gaps"].append("Dreamcast member qualifiers unavailable")
    return result


def audit(corpus, row: dict, *, dump=None, data=None, type_table=None, candidate_parser=None, aliases=None) -> dict:
    from homm3.analysis import dc_lines, dreamcast
    from homm3.core.nb11_types import Types
    if dump is None:
        dump = dc_lines.load_symbols()
    if type_table is None:
        type_table = Types.from_symbols(dump)
    dossier = dreamcast.build_dossier(corpus, row, dump=dump, data=data, type_table=type_table)
    output = {"function": dossier.shape.name, "module": dossier.shape.module,
        "dc_offset": dossier.shape.address, "findings": [], "coverage_gaps": [], "checked": {}}
    claims = {(item["va"], item["path"]) for item in dossier.retail_source_claims}
    dc_only = {(claim.path, claim.line) for claim in getattr(corpus, "dc_only_by_key", {}).get(
        (dossier.shape.module, dossier.shape.address), ())}
    parser = candidate_parser or CandidateParser(common.HOMM3_DIR)
    if not claims and len(dc_only) == 1:
        # A body claimed by DC_ADDRESS alone has no retail symbol: find the
        # definition that follows the claim and audit it under its own name.
        relative, line = next(iter(dc_only))
        output.update(retail_va=None, source=relative, claim="DC_ADDRESS")
        try:
            module = dossier.shape.module
            mangled = parser.locate(common.HOMM3_DIR / relative, line, module=module)
            candidate = parser(common.HOMM3_DIR / relative, mangled, module=module)
        except (ValueError, OSError, subprocess.SubprocessError, json.JSONDecodeError) as exc:
            output["coverage_gaps"] = [str(exc)]
            return output
        output.update(compare_facts(expected_facts(dossier, dump.procedures[dossier.shape.address], type_table), candidate, aliases=aliases))
        output["source_sha256"] = candidate["source_sha256"]
        return output
    if len(claims) != 1:
        found = len(claims) + (len(dc_only) if not claims else 0)
        output["coverage_gaps"] = [f"expected one source claim, found {found}"]
        return output
    va, relative = next(iter(claims))
    output.update(retail_va=va, source=relative)
    mangled = corpus._retail_name(va - common.IMAGE_BASE)
    if not mangled:
        # Without a built retail inventory (a fresh worktree), the claim's
        # own position still names the definition, as for DC_ADDRESS-only bodies.
        lines = sorted(item["line"] for item in dossier.retail_source_claims
                       if (item["va"], item["path"]) == (va, relative) and item.get("line"))
        try:
            mangled = parser.locate(common.HOMM3_DIR / relative, lines[0],
                                    module=dossier.shape.module) if lines else None
        except (ValueError, OSError, subprocess.SubprocessError, json.JSONDecodeError):
            mangled = None
    if not mangled:
        output["coverage_gaps"] = ["retail/source symbol binding unavailable; run homm3 build"]
        return output
    try:
        candidate = parser(common.HOMM3_DIR / relative, mangled, module=dossier.shape.module)
    except (ValueError, OSError, subprocess.SubprocessError, json.JSONDecodeError) as exc:
        output["coverage_gaps"] = [str(exc)]
        return output
    output.update(compare_facts(expected_facts(dossier, dump.procedures[dossier.shape.address], type_table), candidate, aliases=aliases))
    output["source_sha256"] = candidate["source_sha256"]
    return output


# `dreamcast audit` exit codes. Coverage gaps used to share 2 with real
# errors, so every gap read as a failed command.
AUDIT_CLEAN, AUDIT_FINDINGS, AUDIT_ERROR, AUDIT_GAPS, AUDIT_FINDINGS_AND_GAPS = range(5)


def audit_exit_code(findings: int, gaps: int, stale_suppressions: int) -> int:
    """0 clean, 1 review findings, 2 error (input, or stale suppressions to
    remove), 3 coverage gaps only, 4 review findings and coverage gaps."""
    if stale_suppressions:
        return AUDIT_ERROR
    if gaps:
        return AUDIT_FINDINGS_AND_GAPS if findings else AUDIT_GAPS
    return AUDIT_FINDINGS if findings else AUDIT_CLEAN


def run(corpus, rows: list[dict], *, as_json: bool = False,
        suppression_path: Path | None = None) -> int:
    from homm3.analysis import dc_lines
    from homm3.core import inputs
    from homm3.core.nb11_types import Types
    dump, data = dc_lines.load_symbols(), inputs.read_dreamcast_exe()
    types = Types.from_symbols(dump)
    project = Project(common.HOMM3_DIR)
    aliases = project.aliases("dreamcast")
    parser = CandidateParser(project.root, batch=len(rows) > 1, project=project)
    results = [audit(corpus, row, dump=dump, data=data, type_table=types,
                     candidate_parser=parser, aliases=aliases) for row in rows]
    stale_suppressions = []
    if suppression_path is not None:
        stale_suppressions = apply_suppressions(results, load_suppressions(suppression_path))
    total_findings = sum(len(row["findings"]) for row in results)
    total_suppressed = sum(len(row.get("suppressed_findings", [])) for row in results)
    total_gaps = sum(len(row["coverage_gaps"]) for row in results)
    payload = {"schema": SCHEMA, "caution": CAUTION, "functions": results,
               "summary": {"functions": len(results), "findings": total_findings,
                           "suppressed_findings": total_suppressed,
                           "stale_suppressions": len(stale_suppressions),
                           "coverage_gaps": total_gaps}}
    if suppression_path is not None:
        payload["suppressions"] = {"path": str(suppression_path),
                                   "stale": [{"module": module,
                                              "dc_offset": dc_offset,
                                              "finding_id": finding_id}
                                             for module, dc_offset, finding_id in stale_suppressions]}
    if as_json:
        print(json.dumps(payload, indent=2, sort_keys=True))
    else:
        print("SOURCE FACT REVIEW — " + CAUTION)
        for row in results:
            print(f"\n{row['function']} [{row['module']} dc:{row['dc_offset']:#x}]")
            if row.get("source"):
                print("  C++: " + row["source"])
            for item in row["findings"]:
                aspects = " (" + ", ".join(item["aspects"]) + ")" if item.get("aspects") else ""
                print(f"  REVIEW {item['id']} {item['kind']}{aspects}: {item['subject']}")
                print(f"    DC:  {item['dreamcast']}")
                print(f"    C++: {item['candidate']}")
            for gap in row["coverage_gaps"]:
                print("  UNCHECKED: " + gap)
            print("  checked: " + (", ".join(f"{key}={value}" for key, value in row["checked"].items()) or "none"))
        print(f"\n{len(results)} function(s), {total_findings} review finding(s), "
              f"{total_suppressed} suppressed finding(s), {total_gaps} coverage gap(s)")
        for module, dc_offset, finding_id in stale_suppressions:
            print(f"  STALE SUPPRESSION: {module} dc:{dc_offset:#x} {finding_id}")
    return audit_exit_code(total_findings, total_gaps, len(stale_suppressions))

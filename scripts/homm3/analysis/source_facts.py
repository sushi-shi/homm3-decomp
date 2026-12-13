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


_TRANSPARENT = frozenset({"ImplicitCastExpr", "ParenExpr", "CStyleCastExpr",
                          "CXXStaticCastExpr", "CXXFunctionalCastExpr",
                          "MaterializeTemporaryExpr", "ConstantExpr",
                          "ExprWithCleanups", "CXXBindTemporaryExpr"})


def _argument_type(node: dict) -> str:
    """The parameter type an argument initializes: a glvalue binds a reference."""
    category = node.get("valueCategory")
    suffix = " &" if category == "lvalue" else " &&" if category == "xvalue" else ""
    return _type(node) + suffix


def _constant(node: dict, locals_by_id: dict) -> dict | None:
    """A literal or global argument value; None for a variable expression.

    Literals and globals are comparable with Dreamcast's argument registers.
    Other constant expressions (enumerators, sizeof, folded arithmetic) are
    opaque: constant, but with no value to compare.
    """
    while node.get("kind") in _TRANSPARENT and len(node.get("inner", [])) == 1:
        node = node["inner"][0]
    kind = node.get("kind")
    if kind in ("IntegerLiteral", "CharacterLiteral"):
        return {"kind": "immediate", "value": int(node.get("value", 0))}
    if kind == "CXXBoolLiteralExpr":
        return {"kind": "immediate", "value": int(bool(node.get("value")))}
    if kind in ("CXXNullPtrLiteralExpr", "GNUNullExpr"):
        return {"kind": "immediate", "value": 0}
    if kind == "UnaryOperator" and node.get("opcode") == "-":
        inner = _constant(node["inner"][0], locals_by_id)
        if inner and inner["kind"] == "immediate":
            return {"kind": "immediate", "value": -inner["value"]}
        return inner and {"kind": "opaque"}
    if kind == "DeclRefExpr":
        declaration = node.get("referencedDecl", {})
        if declaration.get("kind") == "VarDecl" and declaration.get("id") not in locals_by_id:
            return {"kind": "global", "name": declaration.get("name", "")}
        if declaration.get("kind") in ("EnumConstantDecl", "NonTypeTemplateParmDecl"):
            return {"kind": "opaque"}
        return None
    if kind == "UnaryOperator" and node.get("opcode") == "&":
        inner = _constant(node["inner"][0], locals_by_id)
        if inner and inner["kind"] == "global":
            return {"kind": "address", "name": inner["name"]}
        return None
    if kind in ("UnaryExprOrTypeTraitExpr", "StringLiteral", "FloatingLiteral"):
        return {"kind": "opaque"}
    if kind in ("BinaryOperator", "UnaryOperator", "ConditionalOperator") and node.get("inner"):
        parts = [_constant(child, locals_by_id) for child in node["inner"]]
        return {"kind": "opaque"} if all(part is not None for part in parts) else None
    return None


def _call_signature(node: dict, locals_by_id: dict) -> dict:
    """The overload a call resolves to, read from its converted arguments.

    Clang converts each argument to its parameter's type, so the outermost
    argument node carries that type (desugared); a glvalue argument binds a
    reference parameter. The implicit object argument is excluded.
    """
    kind = node.get("kind")
    inner = node.get("inner", [])
    member = kind in ("CXXMemberCallExpr", "CXXConstructExpr", "CXXTemporaryObjectExpr")
    if kind in ("CXXConstructExpr", "CXXTemporaryObjectExpr"):
        arguments = inner
    elif kind == "CXXOperatorCallExpr" and inner \
            and _unwrap(inner[0]).get("referencedDecl", {}).get("kind") == "CXXMethodDecl":
        member, arguments = True, inner[2:]
    else:
        arguments = inner[1:]
    result = None
    if kind not in ("CXXConstructExpr", "CXXTemporaryObjectExpr"):
        result = _argument_type(node)
    callee = _unwrap(inner[0]).get("referencedDecl", {}) if inner and not member else {}
    if kind == "CXXOperatorCallExpr" and inner:
        callee = _unwrap(inner[0]).get("referencedDecl", {})
    head = _unwrap(inner[0]) if inner else {}
    template = head.get("foundReferencedDecl", {}).get("kind") == "FunctionTemplateDecl"
    return {"member": member, "result": result, "template": template,
            "callee_type": callee.get("type", {}).get("qualType"),
            "arguments": [{"type": _argument_type(argument),
                           "constant": _constant(argument, locals_by_id)}
                          for argument in arguments]}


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
        "calls": [], "automatic_objects": [], "casts": [], "gaps": [],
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
        if kind in ("CXXStaticCastExpr", "CStyleCastExpr", "CXXFunctionalCastExpr") \
                and node.get("inner") and offset is not None:
            operand = _unwrap(node["inner"][0])
            declaration = operand.get("referencedDecl", {})
            if operand.get("kind") == "DeclRefExpr" \
                    and declaration.get("kind") in ("VarDecl", "ParmVarDecl"):
                result["casts"].append({"variable": declaration.get("name", ""),
                    "local": declaration.get("id") in locals_by_id
                    or declaration.get("kind") == "ParmVarDecl",
                    "target": _type(node), "declared": _type(operand),
                    "line": _line(source, offset)})
            elif operand.get("kind") == "MemberExpr" and operand.get("inner"):
                owner = _receiver(_type(operand["inner"][0]))
                if owner and operand.get("name"):
                    result["casts"].append({"variable": operand["name"], "owner": owner,
                        "local": False, "target": _type(node), "declared": _type(operand),
                        "line": _line(source, offset)})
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
                        "line": _line(source, offset), "statement": statement,
                        **_call_signature(node, locals_by_id)}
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
                           '-Xclang', '-ast-dump-filter=' + selector, '--']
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
    # A cast of a local or parameter to the type Dreamcast records for that
    # very variable compensates for the authored declaration's type.
    grouped: dict[tuple, dict] = {}
    dc_variables = defaultdict(list)
    for row in [*dc_params, *expected.get("locals", [])]:
        if row.get("name"):
            dc_variables[name_key(row["name"])].append(row)
            dc_variables["~" + semantic_name_key(row["name"])].append(row)
    authored = defaultdict(list)
    for row in [*cpp_params, *candidate.get("locals", [])]:
        for name in row.get("aliases") or [row["name"]]:
            authored[name_key(name)].append(row)
    fields = expected.get("fields", {})
    for cast in candidate.get("casts", []):
        if cast.get("owner"):
            # A member: Dreamcast's class record types the field.
            native = fields.get((cast["owner"], cast["variable"]))
            if native is None:
                continue
            checked["member casts"] += 1
            if _casts_to_native(native, cast, aliases):
                key = ("cast-declaration", f"member {cast['owner']}::{cast['variable']}", native,
                       json.dumps({"declared": cast["declared"], "cast": cast["target"]}, sort_keys=True))
                grouped.setdefault(key, {"candidate_lines": []})["candidate_lines"].append(cast["line"])
            continue
        if not cast.get("local"):
            continue
        rows = authored.get(name_key(cast["variable"]), [])
        aliases_of = rows[0].get("aliases") if len(rows) == 1 else None
        names = aliases_of or [cast["variable"]]
        matches = [row for name in names for row in dc_variables.get(name_key(name), [])] \
            or [row for name in names for row in dc_variables.get("~" + semantic_name_key(name), [])]
        if len(matches) != 1:
            continue
        native = matches[0]["type"]
        checked["variable casts"] += 1
        if _casts_to_native(native, cast, aliases):
            key = ("cast-declaration", "variable " + cast["variable"], native,
                   json.dumps({"declared": cast["declared"], "cast": cast["target"]}, sort_keys=True))
            grouped.setdefault(key, {"candidate_lines": []})["candidate_lines"].append(cast["line"])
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
    # Hoisted-register callees inform overloads and argument registers only.
    register_calls = defaultdict(list)
    for row in expected.get("register_calls", []):
        register_calls[helper_key(row["name"])].append(row)
    cpp_calls = defaultdict(list)
    for row in candidate.get("calls", []):
        cpp_calls[helper_key(row["name"])].append(row)
    anchors = []
    overloads = grouped
    groups = {key: dc_calls.get(key, []) + register_calls.get(key, [])
              for key in set(dc_calls) | set(register_calls)}
    for family in _SELECTOR_FAMILIES:
        # DC's int `max` wrapper written as `cppMax<long>`, or DC's
        # std::max<long> written as the int wrapper, is an overload choice
        # within one selector family: each call must resolve to a selector
        # overload DC calls under any of the family's names.
        if any(key in groups for key in family):
            groups[family] = [row for key in family for row in groups.pop(key, [])]
    for key in sorted(groups, key=str):
        rows = groups[key]
        family = key if isinstance(key, tuple) else None
        library = not family and key.startswith("std::") and key not in ("std::min", "std::max")
        if family:
            resolved = [row for name in family for row in cpp_calls.get(name, [])]
        else:
            resolved = cpp_calls.get(key, [])
        if not resolved and not family and "::" in key and key.rsplit("::", 1)[0] == enclosing:
            resolved = cpp_calls.get(key.rsplit("::", 1)[1], [])
        if resolved:
            # Port-specific library overloads stay a kind of their own. A
            # reserved DC spelling (`_cpp_max`) still names its overload.
            _compare_overloads("library-overload" if library else "helper-overload",
                               rows, resolved, overloads, checked, aliases)
            if not library:
                _compare_argument_order(rows, resolved, overloads, checked)
    for key, rows in dc_calls.items():
        library = key.startswith("std::") and key not in ("std::min", "std::max")
        # The two public selectors have unambiguous source names. Other STL
        # groups still need correlation of port-specific implementation types.
        if library or rows[0]["name"].startswith(("_", "?", "<")):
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
    for (kind, subject, dc, cpp), where in overloads.items():
        if kind in ("argument-order", "cast-declaration"):
            cpp = json.loads(cpp)
        if kind == "argument-order":
            dc = json.loads(dc)
        finding(kind, subject, dc, cpp, **where)
    return {"findings": findings, "coverage_gaps": sorted(set(gaps)), "checked": dict(checked)}


def _casts_to_native(native: str, cast: dict, aliases=None) -> bool:
    """The cast's target is the variable's CodeView type while the authored
    declaration differs. A value's top-level cv (a member read through a
    const object) is no difference; CodeView's unsigned char may be bool."""
    differences = _parameter_differences(native, cast["declared"], codeview=True, aliases=aliases)
    same = _parameter_differences(native, cast["target"], codeview=True, aliases=aliases)
    return bool(differences) and same == []


_SELECTOR_FAMILIES = (("max", "cppmax", "std::max"), ("min", "cppmin", "std::min"))


def _parameter_differences(expected: str, actual: str, *, codeview: bool,
                           aliases=None) -> list[str] | None:
    """cv/ref/base differences between one DC parameter and a converted
    argument. A by-value parameter's top-level qualifier is not part of the
    argument's type; CodeView's lowered bool reads as unsigned char."""
    left, right = type_facts(expected), type_facts(actual)
    if left is None or right is None:
        return None
    aliases = {name_key(k): name_key(v) for k, v in (aliases or {}).items()}
    left_cv, right_cv = list(left.qualifiers), list(right.qualifiers)
    if not left.indirections or left.indirections[-1] == "*":
        left_cv[-1] = ()
    if not right.indirections or right.indirections[-1] == "*":
        right_cv[-1] = ()
    differences = []
    if left_cv != right_cv:
        differences.append("qualifiers")
    if left.indirections != right.indirections:
        differences.append("reference/pointer")
    bases = {_base_type_key(left.base, aliases), _base_type_key(right.base, aliases)}
    if len(bases) > 1 and not (codeview and bases == {"unsignedchar", "bool"}):
        differences.append("base-type")
    if left.arrays != right.arrays:
        differences.append("array-extent")
    return differences


def _render_signature(result: str | None, parameters: list[str], variadic: bool = False) -> str:
    listed = ", ".join([*parameters, *(["..."] if variadic else [])])
    return f"{result + ' ' if result else ''}({listed})"


def _signature_differences(signature: dict, call: dict, aliases=None) -> list[str] | None:
    """Aspects in which a call's resolved overload differs from DC's callee;
    None when the comparison is unsupported for this call."""
    if "arguments" not in call or signature.get("member") is None:
        return None
    if signature["member"] != call.get("member") and signature.get("source") == "decorated":
        # A static member against an implicit object (or the reverse) is
        # not an overload comparison this audit can make reliably.
        return None
    codeview = signature.get("source") == "codeview"
    expected, actual = signature["parameters"], call["arguments"]
    if len(actual) < len(expected) or (len(actual) > len(expected) and not signature["variadic"]):
        # A different parameter count is the callee's own declaration
        # difference (an older or extended interface), reviewed with that
        # callee's parameter inventory, not an overload choice here.
        return None
    aspects = []
    for index, (left, right) in enumerate(zip(expected, actual)):
        differences = _parameter_differences(left, right["type"], codeview=codeview, aliases=aliases)
        if differences:
            aspects.append(f"parameter {index + 1}: " + "/".join(differences))
    if signature.get("return") and call.get("result"):
        left = signature["return"]
        right = call["result"]
        # A by-value class result is a prvalue of its type; references read
        # as glvalues. Compare the return the same way as a parameter.
        differences = _parameter_differences(left, right, codeview=codeview, aliases=aliases)
        if differences:
            aspects.append("return: " + "/".join(differences))
    return aspects


def _compare_overloads(kind: str, dc_rows: list[dict], cpp_rows: list[dict],
                       overloads: dict, checked: Counter, aliases=None) -> None:
    """A call must resolve to an overload Dreamcast calls under that name:
    int `max(int, int)` is not `max<long>`, nor `cppMax<long>` int's
    `_cpp_max`. Calls DC inlined leave no record and are not compared."""
    signatures = {}
    for row in dc_rows:
        signature = row.get("signature")
        if signature:
            text = _render_signature(signature["return"], signature["parameters"], signature["variadic"])
            signatures.setdefault(text, signature)
    if not signatures:
        return
    # An overload choice needs a set to choose from: a template, a name
    # Dreamcast emits several bodies for, or several callee types here.
    # Otherwise the difference is the callee's own declaration.
    overloaded = len(signatures) > 1 or any(row.get("overloaded") for row in signatures.values()) \
        or len({row.get("callee_type") for row in cpp_rows if row.get("callee_type")}) > 1
    for call in cpp_rows:
        if call.get("copy"):
            continue
        results = [(text, _signature_differences(signature, call, aliases))
                   for text, signature in signatures.items()]
        results = [(text, aspects) for text, aspects in results if aspects is not None]
        if not results:
            continue
        checked[kind.replace("-overload", "") + " call overloads"] += 1
        if any(not aspects for _text, aspects in results):
            continue
        dc_text = " | ".join(sorted(text for text, _aspects in results))
        cpp_text = _render_signature(call.get("result"), [arg["type"] for arg in call["arguments"]])
        reported = kind
        subject = dc_rows[0]["name"]
        if any(helper_key(call["name"]) in family for family in _SELECTOR_FAMILIES):
            overloaded = True  # the selector family is one overload set
            subject = call["name"]
        if kind == "helper-overload" and not (overloaded or call.get("template")):
            reported = "callee-signature"
        key = (reported, subject, dc_text, cpp_text)
        entry = overloads.setdefault(key, {"aspects": sorted({a for _t, aspects in results for a in aspects}),
                                           "candidate_lines": []})
        entry["candidate_lines"].append(call["line"])


_UNPASSED = ("float", "double", "longdouble", "int64", "longlong", "unsignedint64")


def _register_matches(dc: dict | None, cpp: dict | None) -> bool:
    if not dc or not cpp or dc["kind"] != cpp["kind"]:
        return False
    if dc["kind"] == "immediate":
        return (dc["value"] - cpp["value"]) % (1 << 32) == 0
    left = helper_key(dc.get("name", "")).rsplit("::", 1)[-1]
    return left == helper_key(cpp.get("name", "")).rsplit("::", 1)[-1]


def _render_argument(value: dict | None) -> str:
    if not value:
        return "?"
    if value["kind"] == "immediate":
        return str(value["value"])
    if value["kind"] == "opaque":
        return "<constant>"
    return ("&" if value["kind"] == "address" else "") + value.get("name", "")


def _register_positions(signature: dict) -> tuple[int, list[int]] | None:
    """The first argument register and the parameters passed in r4..r7."""
    result = type_facts(signature["return"] or "void")
    if result is None or (not result.indirections and result.base not in _SCALARS):
        return None  # a hidden result buffer moves the argument registers
    first = 5 if signature["member"] else 4
    positions = []
    for index, parameter in enumerate(signature["parameters"]):
        facts = type_facts(parameter)
        # Floating, 64-bit and by-value class arguments leave r4..r7.
        if facts is None or first + index > 7 or (not facts.indirections and (
                _base_type_key(facts.base) in _UNPASSED
                or (facts.base not in _SCALARS and not parameter.startswith("enum ")))):
            break
        positions.append(index)
    return first, positions


def _compare_argument_order(dc_rows: list[dict], cpp_rows: list[dict],
                            overloads: dict, checked: Counter) -> None:
    """A constant DC passes in one argument register and the source passes
    in another position (`min(MAP_WIDTH, x)` written `min(x, MAP_WIDTH)`).

    SH4 passes the first four integer arguments in r4..r7 (after `this`).
    Only registers whose value is provable in the call's block count. DC and
    source calls are not paired one to one (DC may expand some copies): a DC
    constant is satisfied by any source call of the group passing it (or an
    enumerator) in the same position, and reported only where source calls
    pass it in a position whose DC register is not a proven constant, with a
    variable expression in its DC position.
    """
    cpp_rows = [row for row in cpp_rows if not row.get("copy") and len(row.get("arguments", [])) >= 2]
    for dc in sorted(dc_rows, key=lambda row: (row["line"], row.get("site") or 0)):
        signature, registers = dc.get("signature"), dc.get("registers")
        if not signature or not registers:
            continue
        layout = _register_positions(signature)
        if layout is None or len(layout[1]) < 2:
            continue
        first, positions = layout
        dc_values = {index: registers.get(first + index) for index in positions}
        if not any(dc_values.values()):
            continue
        calls = [row for row in cpp_rows if len(row["arguments"]) >= len(positions)]
        if not calls:
            continue
        checked["argument registers"] += 1
        for index, value in dc_values.items():
            # An enumerator or folded constant there may well be this value.
            if value is None or any(_register_matches(value, row["arguments"][index]["constant"])
                                    or (row["arguments"][index]["constant"] or {}).get("kind") == "opaque"
                                    for row in calls):
                continue
            offenders = [row for row in calls if row["arguments"][index]["constant"] is None
                         and any(_register_matches(value, row["arguments"][other]["constant"])
                                 and dc_values[other] is None  # a swap, not two values
                                 for other in positions if other != index)]
            if not offenders:
                continue
            key = ("argument-order", dc["name"],
                   json.dumps([_render_argument(dc_values[i]) for i in positions]),
                   json.dumps([_render_argument(offenders[0]["arguments"][i]["constant"])
                               for i in positions]))
            entry = overloads.setdefault(key, {"candidate_lines": []})
            entry["candidate_lines"] = sorted(set(entry["candidate_lines"]) | {row["line"] for row in offenders})


_CALLING_CONVENTION = re.compile(
    r"\s*\b__(?:cdecl|thiscall|stdcall|fastcall|clrcall|vectorcall|pascal|shcall)\b\s*")


def _split_parameters(text: str) -> list[str]:
    parts, depth, start = [], 0, 0
    for index, char in enumerate(text):
        if char in "<(":
            depth += 1
        elif char in ">)":
            depth -= 1
        elif char == "," and depth == 0:
            parts.append(text[start:index].strip())
            start = index + 1
    tail = text[start:].strip()
    if tail:
        parts.append(tail)
    return parts


def parse_signature(text: str) -> dict | None:
    """Return and parameter types of a demangled or CodeView declaration.

    Accepts llvm-undname's `public: static int __cdecl S::g(int)` and the
    CodeView rendering `int __shcall (int, int) const`. A function-pointer
    declarator in the return type is unsupported (None).
    """
    text = text.strip()
    access = re.match(r"(public|protected|private): ", text)
    text = text[access.end():] if access else text
    modifiers = re.match(r"(?:(?:virtual|static) )+", text)
    static = bool(modifiers and "static" in modifiers[0])
    text = text[modifiers.end():] if modifiers else text
    convention = _CALLING_CONVENTION.search(text)
    if not convention:
        return None
    result = text[:convention.start()].strip() or None
    rest = text[convention.end():]
    open_at = rest.find("(")
    # The parameter list closes at its balanced parenthesis; `operator()`
    # keeps its own pair before it.
    if rest[:open_at].endswith("operator"):
        open_at = rest.find("(", open_at + 2)
    if open_at < 0:
        return None
    depth = 0
    for index in range(open_at, len(rest)):
        depth += {"(": 1, ")": -1}.get(rest[index], 0)
        if depth == 0:
            break
    else:
        return None
    parameters = _split_parameters(rest[open_at + 1:index])
    if parameters == ["void"]:
        parameters = []
    variadic = bool(parameters) and parameters[-1] == "..."
    if variadic:
        parameters.pop()
    return {"return": result, "parameters": parameters, "variadic": variadic,
            "member": bool(access) and not static}


class CalleeSignatures:
    """Dreamcast callee overloads: the public decoration when one survives
    (native `_N` bool, `H` int, `J` long), else the CodeView procedure type,
    whose byte-sized Boolean lowers to unsigned char."""

    def __init__(self, dump, types):
        from homm3.core import undname
        self.dump, self.types, self.undname = dump, types, undname
        self.demangled: dict[str, str | None] = {}

    def prime(self, targets) -> None:
        wanted = [self.dump.names[t] for t in targets
                  if t in self.dump.names and self.dump.names[t].startswith("?")
                  and self.dump.names[t] not in self.demangled]
        if wanted:
            found = self.undname.demangle(wanted)
            for name in wanted:
                self.demangled[name] = found.get(name)

    def __call__(self, target: int | None) -> dict | None:
        if target is None:
            return None
        name = self.dump.names.get(target, "")
        self.prime([target])
        text = self.demangled.get(name) if name.startswith("?") else None
        if text:
            signature = parse_signature(text)
            if signature:
                return {**signature, "source": "decorated", "symbol": name}
        procedure = self.dump.procedures.get(target - self.dump.layout.base(1))
        if procedure is None or not procedure.type_index:
            return None
        function = self.types.get(procedure.type_index)
        if function.get("kind") != "function":
            return None
        signature = parse_signature(self.types.declaration(procedure.type_index))
        if not signature:
            return None
        signature["member"] = bool(function.get("this"))
        return {**signature, "source": "codeview", "symbol": name or procedure.name}

    def overloaded(self, target: int | None) -> bool:
        """Whether Dreamcast emits more than one decorated body under the
        callee's qualified name (int and double `min`, `_cpp_max`...)."""
        if not hasattr(self, "_overloads"):
            self.prime(self.dump.names)
            counts = Counter()
            for name, text in self.demangled.items():
                qualified = self.undname.qualified(text) if text else None
                if qualified:
                    counts[helper_key(qualified)] += 1
            self._overloads = counts
        text = self.demangled.get(self.dump.names.get(target, ""))
        qualified = self.undname.qualified(text) if text else None
        return bool(qualified) and self._overloads[helper_key(qualified)] > 1

    def field_type(self, owner: str, field: str, aliases=None) -> str | None:
        """Dreamcast's declared type of *owner*'s data member *field*, by the
        project's naming convention; None when absent or ambiguous."""
        if not hasattr(self, "_classes"):
            self._classes = defaultdict(list)
            for index in self.types.records:
                record = self.types.get(index)
                if record.get("kind") in ("class", "struct", "union") and record.get("fields"):
                    self._classes[name_key(record.get("name", ""))].append(record["fields"])
            self._reverse = {name_key(v): name_key(k) for k, v in (aliases or {}).items()}
        key = name_key(owner)
        lists = self._classes.get(key) or self._classes.get(self._reverse.get(key, ""), [])
        found = set()
        for fields in lists:
            members = [entry for entry in self.types.fields(fields)
                       if entry.get("kind") == "member" and entry.get("type")]
            exact = [entry for entry in members if name_key(entry.get("name", "")) == name_key(field)]
            matches = exact or [entry for entry in members
                                if semantic_name_key(entry.get("name", "")) == semantic_name_key(field)]
            found.update(self.types.declaration(entry["type"]) for entry in matches)
        return found.pop() if len(found) == 1 else None

    def global_name(self, symbol: str) -> str:
        decoded = _source.demangle(symbol)
        if decoded.base and not decoded.note and not decoded.compgen:
            return "::".join([*reversed(decoded.scope), decoded.base])
        return symbol


def annotate_calls(expected: dict, signatures: CalleeSignatures,
                   sites: dict[int, dict] | None = None, *, statements=(), owner_file: str = "",
                   name_of=None) -> None:
    """Attach callee overloads and constant argument registers to DC calls.

    Calls whose callee only a hoisted register names (no `calls` row) join
    `register_calls` for the overload and argument comparisons; they never
    enter the helper-boundary or source-order checks, whose identities
    predate them.
    """
    calls = expected.get("calls", [])
    sites = sites or {}
    named = {row.get("site") for row in calls}
    extra = []
    for statement in statements:
        if statement.source_file.replace("\\", "/").rsplit("/", 1)[-1].casefold() != owner_file:
            continue
        for site in sorted(sites):
            if statement.address <= site < statement.address + statement.emitted_size \
                    and site not in named and sites[site].get("target") is not None:
                target = sites[site]["target"]
                name = (name_of or signatures.dump.names.get)(target)
                if name:
                    extra.append({"name": name, "file": statement.source_file,
                                  "line": statement.source_line, "site": site, "target": target})
    expected["register_calls"] = extra
    signatures.prime([row["target"] for row in [*calls, *extra] if row.get("target") is not None])
    for row in [*calls, *extra]:
        signature = signatures(row.get("target"))
        if signature:
            row["signature"] = {**signature, "overloaded": signatures.overloaded(row.get("target"))}
        if row.get("site") in sites:
            row["registers"] = {
                register: ({**value, "name": signatures.global_name(value["symbol"])}
                           if "symbol" in value else value)
                for register, value in sites[row["site"]]["registers"].items()}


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
                              "line": statement.source_line,
                              "site": call.site_address, "target": call.target_address})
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


def audit(corpus, row: dict, *, dump=None, data=None, type_table=None, candidate_parser=None, aliases=None,
          signatures=None) -> dict:
    from homm3.analysis import dc_lines, dreamcast
    from homm3.core.nb11_types import Types
    if dump is None:
        dump = dc_lines.load_symbols()
    if type_table is None:
        type_table = Types.from_symbols(dump)
    from homm3.analysis import dc_asm
    from homm3.core import inputs
    if data is None:
        data = inputs.read_dreamcast_exe()
    try:
        asm_view = dc_asm.build_view(row, dump, data)
        registers = dc_asm.call_arguments(asm_view, data, dump.names)
    except dc_asm.AsmError:
        asm_view, registers = None, None
    dossier = dreamcast.build_dossier(corpus, row, dump=dump, data=data, type_table=type_table,
                                      asm_view=asm_view)
    if signatures is None:
        signatures = CalleeSignatures(dump, type_table)

    def name_of(target: int) -> str | None:
        # The typed roster names a body as the dossier's named calls do.
        hits = getattr(corpus, "by_offset", {}).get(target - dump.layout.base(1), ())
        return hits[0]["name"] if len(hits) == 1 else dump.names.get(target)

    def expected(candidate: dict | None = None) -> dict:
        facts = expected_facts(dossier, dump.procedures[dossier.shape.address], type_table)
        owner = dossier.shape.source_file.replace("\\", "/").rsplit("/", 1)[-1].casefold()
        annotate_calls(facts, signatures, registers, statements=dossier.shape.statements,
                       owner_file=owner, name_of=name_of)
        facts["fields"] = {}
        for cast in (candidate or {}).get("casts", []):
            if cast.get("owner"):
                native = signatures.field_type(cast["owner"], cast["variable"], aliases)
                if native:
                    facts["fields"][(cast["owner"], cast["variable"])] = native
        return facts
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
        output.update(compare_facts(expected(candidate), candidate, aliases=aliases))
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
        try:
            candidate = parser(common.HOMM3_DIR / relative, mangled, module=dossier.shape.module)
        except ValueError as exc:
            # A built inventory older than an interface edit names the old
            # signature; the claim's own position still names the body.
            lines = sorted(item["line"] for item in dossier.retail_source_claims
                           if (item["va"], item["path"]) == (va, relative) and item.get("line"))
            if "found 0" not in str(exc) or not lines:
                raise
            mangled = parser.locate(common.HOMM3_DIR / relative, lines[0], module=dossier.shape.module)
            candidate = parser(common.HOMM3_DIR / relative, mangled, module=dossier.shape.module)
    except (ValueError, OSError, subprocess.SubprocessError, json.JSONDecodeError) as exc:
        output["coverage_gaps"] = [str(exc)]
        return output
    output.update(compare_facts(expected(candidate), candidate, aliases=aliases))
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
    signatures = CalleeSignatures(dump, types)
    results = [audit(corpus, row, dump=dump, data=data, type_table=types,
                     candidate_parser=parser, aliases=aliases, signatures=signatures)
               for row in rows]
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

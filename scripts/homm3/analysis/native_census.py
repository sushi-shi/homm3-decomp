#!/usr/bin/env python3
"""Native symbol census: which original symbols the source uses, and which not.

For every symbol the native builds name, decide whether the current C++ uses
it and how:

  claimed    a DC_ADDRESS claim pairs a source body with the Dreamcast procedure
  used       the exact original spelling appears in code (comments and strings
             masked; members and methods are looked up inside the class body)
  recorded   a docs/reference table records the name as deliberately not taken
  respelled  the source has the name modulo case, underscores and the project's
             m_/g_/s_ and Hungarian prefixes: a missed rename lead
  misplaced  a Dreamcast data symbol whose spelling the source uses, but not
             with Dreamcast's scope: a function-local static held by another
             function or at file scope, a file static that is not static, or
             a global defined in another unit than the compiland that holds
             it (sstModule contributions)
  comment    the spelling occurs only in comments (an evidence note, a lead)
  platform   SDK, runtime or vendored library spelling, not game source
  unused     nothing in the source names it

Native inventories:
  Dreamcast H3.EXE NB11 CodeView: procedures, data (globals, statics,
  function-local statics), classes, data members, methods (including inline
  ones never emitted), nested types, enumerations and enumerators (type stream
  and S_CONSTANT), typedefs (S_UDT naming another type) and source modules.
  Loki h3maped dynsym: functions and data (g++ 2.95 demangled).
  HD Android libhomm3.so dynsym (homm3.analysis.hd_android): the game's
  functions, globals and polymorphic classes as the 2015 port kept them;
  its port and runtime symbols count as platform.
  HD Windows RTTI (homm3.analysis.hd_windows): the class names of the VS2012
  game and map-editor builds; MFC, STL and DotEmu types count as platform.

Usage
-----
  python3 -m homm3.analysis.native_census [--out build/mining-m] [--calls]

--calls adds the Dreamcast call graph (cached in OUT/dc-calls.json) so that
unclaimed procedures list their Dreamcast callers and those callers' claims.
All of this is analysis output about another pressing: a name match is a
lead; renames still need the type and role to agree.
"""
from __future__ import annotations

import argparse
from collections import Counter, defaultdict
import csv
from dataclasses import dataclass, field
import json
from pathlib import Path
import re
import sys
from typing import Iterable

from homm3.core import common

ROOT = common.HOMM3_DIR
OUT = ROOT / "build/mining-m"
SOURCE_SUFFIXES = {".cpp", ".c", ".cxx", ".h", ".hpp", ".inl"}
IDENT = re.compile(r"[A-Za-z_][A-Za-z0-9_]*")
STATUSES = ("claimed", "used", "recorded", "respelled", "misplaced", "comment", "platform",
            "unused")
# Dreamcast compilands that are platform plumbing rather than game source.
PLATFORM_MODULES = re.compile(
    r"^(DC_|ResSw|adler32|compress|crc32|deflate|gzio|infblock|infcodes|inffast|"
    r"inflate|inftrees|infutil|trees|uncompr|zutil|(?:bink|smack|mss)(?:w?32)?\.|crt0dat|onexit|"
    r"pegwmain|.*\.dll$)", re.I)
# Compiler-generated, standard-library and toolkit spellings.
GENERATED = re.compile(r"^(?:\$|__|_[A-Z]|_init$|_fini$|`|std\b|gtk_|gdk_|g_[a-z]|GTK_|GDK_|G_[A-Z]|xml|html|glade_|"
                       r"on_|SDL_|png_|jpeg_|z_|inflate|deflate)|`|_GLOBAL_|@")
# Dreamcast data comes from game compilands only (PLATFORM_MODULES takes the
# rest) and library members have a library scope: only compiler and runtime
# spellings are generated there; the game's own `g_turnDuration`,
# `__inside__` and `CTimer::_IsRunning` are not GTK or reserved names.
DC_DATA_GENERATED = re.compile(r"^(?:\$|std\b|_exitflag$)|`|@")
VC_ANONYMOUS = "`anonymous namespace'"
ANONYMOUS = "{anonymous}"
UNNAMED = "__unnamed"  # CodeView's name for an unnamed struct, union or enum

# Loki demangler residue: template arguments and return types in scope names.
LOKI_NOISE = re.compile(r"[<>]")


def mask(text: str) -> str:
    from homm3.retail_labels.source import mask_lexical_noise
    return mask_lexical_noise(text)


def semantic_key(name: str) -> str:
    """Fold case, underscores, scope prefixes and a Hungarian type prefix."""
    name = re.sub(r"^[msg]_", "", name)
    name = re.sub(r"^(?:psz|sz|dw|lp|pa|pi|b|c|d|f|i|n|p|s|u|w|e|a|k)(?=[A-Z])", "", name)
    return name.replace("_", "").casefold()


def loose_key(name: str) -> str:
    """Case and underscores only (types, functions)."""
    return name.replace("_", "").casefold()


def last_component(name: str) -> str:
    depth, start = 0, 0
    for i, char in enumerate(name):
        if char == "<":
            depth += 1
        elif char == ">":
            depth = max(0, depth - 1)
        elif char == ":" and not depth and name[i:i + 2] == "::":
            start = i + 2
    return name[start:]


def scopes(name: str) -> list[str]:
    parts, depth, start = [], 0, 0
    for i, char in enumerate(name):
        if char == "<":
            depth += 1
        elif char == ">":
            depth = max(0, depth - 1)
        elif char == ":" and not depth and name[i:i + 2] == "::":
            parts.append(name[start:i])
            start = i + 2
    return [part for part in parts if part]


# --------------------------------------------------------------------------
# Source index

# An out-of-line nested definition (`class TGameMap::_TImpl {`) is indexed
# under its last component, like the census's own scope lookup.
_CLASS_HEAD = re.compile(r"\b(class|struct|union)\s+(?:__declspec\s*\([^)]*\)\s*)?"
                         r"((?:[A-Za-z_]\w*::)*[A-Za-z_]\w*)\s*(?::(?!:)[^{;()]*)?\{")
# A function definition, `name(...) [const] {` or `Class::name(...) [const] {`
# (statement heads such as `if (...) {` are indexed too and never looked up).
_FUNCTION_HEAD = re.compile(r"\b((?:[A-Za-z_]\w*::)?[A-Za-z_]\w*)\s*"
                            r"\([^;{}()]*(?:\([^;{}()]*\)[^;{}()]*)*\)\s*(?:const\s*)?\{")
_ENUM_HEAD = re.compile(r"\benum\s+([A-Za-z_]\w*)?\s*(?::\s*\w+\s*)?\{")


def _brace_body(text: str, open_at: int) -> str:
    depth = 0
    for i in range(open_at, len(text)):
        if text[i] == "{":
            depth += 1
        elif text[i] == "}":
            depth -= 1
            if not depth:
                return text[open_at + 1:i]
    return text[open_at + 1:]


@dataclass
class SourceIndex:
    code: dict[str, set[str]] = field(default_factory=lambda: defaultdict(set))
    comments: set[str] = field(default_factory=set)
    classes: dict[str, list[str]] = field(default_factory=lambda: defaultdict(list))
    class_files: dict[str, set[str]] = field(default_factory=lambda: defaultdict(set))
    enums: dict[str, list[str]] = field(default_factory=lambda: defaultdict(list))
    functions: dict[str, list[str]] = field(default_factory=lambda: defaultdict(list))
    files: set[str] = field(default_factory=set)
    by_semantic: dict[str, set[str]] = field(default_factory=lambda: defaultdict(set))
    by_loose: dict[str, set[str]] = field(default_factory=lambda: defaultdict(set))
    where: dict[str, set[str]] = field(default_factory=lambda: defaultdict(set))

    def add(self, path: str, text: str, image: str = "game") -> None:
        masked = mask(text)
        self.files.add(path)
        tokens = Counter(IDENT.findall(masked))
        for token in tokens:
            self.code[token].add(image)
            if len(self.where[token]) < 4:
                self.where[token].add(path)
        for token in set(IDENT.findall(text)) - set(tokens):
            self.comments.add(token)
        for match in _CLASS_HEAD.finditer(masked):
            body = _brace_body(masked, match.end() - 1)
            name = match[2].rsplit("::", 1)[-1]
            self.classes[name].append(body)
            self.class_files[name].add(path)
        for match in _FUNCTION_HEAD.finditer(masked):
            self.functions[match[1]].append(_brace_body(masked, match.end() - 1))
        for match in _ENUM_HEAD.finditer(masked):
            body = _brace_body(masked, match.end() - 1)
            names = [m.group(0) for m in re.finditer(r"(?:^|,)\s*([A-Za-z_]\w*)", body)]
            names = [n.strip(", \n\t") for n in names]
            self.enums[match[1] or "<anonymous>"].extend(names)

    def finish(self) -> "SourceIndex":
        for token in self.code:
            self.by_semantic[semantic_key(token)].add(token)
            self.by_loose[loose_key(token)].add(token)
        return self

    def function_tokens(self, qualified: str) -> set[str] | None:
        bodies = self.functions.get(qualified)
        if not bodies:
            return None
        return {token for body in bodies for token in IDENT.findall(body)}

    def body_tokens(self, cls: str) -> set[str] | None:
        bodies = self.classes.get(cls)
        if not bodies:
            return None
        return {token for body in bodies for token in IDENT.findall(body)}


def build_source_index(root: Path = ROOT) -> SourceIndex:
    from homm3.core import images
    index = SourceIndex()
    for base in ("src", "include"):
        for path in sorted((root / base).rglob("*")):
            if path.suffix.lower() in SOURCE_SUFFIXES and path.is_file():
                index.add(str(path.relative_to(root)), path.read_text(errors="replace"),
                          images.owner(path, root))
    return index.finish()


def platform_tokens(root: Path = ROOT) -> set[str]:
    dirs = [root / "vendor"]
    for toolchain in sorted(root.glob("build/homm3-toolchain-vc6-sp3/msvc")):
        dirs += [toolchain / "include", toolchain / "mfc" / "INCLUDE"]
    tokens: set[str] = set()
    for directory in dirs:
        if not directory.exists():
            continue
        for path in directory.rglob("*"):
            if path.is_file() and path.suffix.lower() in {".h", ".hpp", ".inl", ".c"}:
                tokens.update(IDENT.findall(path.read_text(errors="replace")))
    return tokens


# --------------------------------------------------------------------------
# Reference tables

def _tsv_rows(path: Path) -> list[dict[str, str]]:
    lines = [line for line in path.read_text().splitlines() if not line.startswith("#")]
    return list(csv.DictReader(lines, delimiter="\t"))


def recorded_names(root: Path = ROOT) -> dict[str, str]:
    """Native spellings the reference tables record, with their status.

    Bare names come from the dreamcast_name/dreamcast_member/loki_name columns;
    a `qualified` column (Scope::name or a free name, optionally prefixed
    `dreamcast:` or `loki:`) records one symbol exactly. The reviewed Dreamcast exclusions in config/source/dc_only.tsv
    count as qualified records of their procedures."""
    result: dict[str, str] = {}
    columns = ("dreamcast_name", "dreamcast_member", "loki_name")
    for path in sorted((root / "docs/reference").glob("*.tsv")):
        for row in _tsv_rows(path):
            status = row.get("status") or ""
            for column in columns:
                name = (row.get(column) or "").strip()
                if name:
                    result.setdefault(name, f"{path.name}: {status}")
            qualified = (row.get("qualified") or "").strip()
            if qualified:
                result.setdefault(QUALIFIED + qualified, f"{path.name}: {status}")
    exclusions = root / "config/source/dc_only.tsv"
    if exclusions.is_file():
        for row in _tsv_rows(exclusions):
            function = (row.get("function") or "").strip()
            if function:
                result.setdefault(QUALIFIED + "dreamcast:" + function, "dc_only.tsv: excluded")
    return result


QUALIFIED = "qualified:"


def recorded_status(item, recorded: dict[str, str]) -> str:
    """The record that covers this symbol, if any: an exact qualified record
    first, then a bare-name one (bare 'renamed' rows do not count)."""
    qualified = f"{item.scope}::{item.name}" if item.scope else item.name
    keys = [qualified]
    if item.kind in ("member", "method", "enumerator") and item.scope:
        keys.append(item.scope)  # a recorded class or enum covers its members
    for name in keys:
        for key in (QUALIFIED + name, QUALIFIED + f"{item.source}:{name}"):
            if key in recorded:
                return recorded[key]
    status = recorded.get(item.name, "")
    return "" if status.endswith(": renamed") else status


# --------------------------------------------------------------------------
# Native inventory

@dataclass
class Native:
    source: str          # dreamcast | loki
    kind: str            # procedure, data, class, member, method, nested_type,
                         # enum, enumerator, typedef, module
    scope: str
    name: str
    detail: str = ""
    module: str = ""
    dc_offset: int | None = None
    status: str = ""
    via: str = ""
    ours: str = ""
    local: bool = False  # a member of an unnamed record declared inside a procedure

    def row(self) -> list[str]:
        return [self.source, self.kind, self.scope, self.name, self.status, self.via,
                self.ours, self.module,
                "" if self.dc_offset is None else f"{self.dc_offset:#x}", self.detail]


ROW_COLUMNS = ["source", "kind", "scope", "name", "status", "via", "ours", "module",
               "dc_offset", "detail"]


def _udt_kinds():
    return {"class", "struct", "union"}


def dreamcast_inventory(symbols, types) -> list[Native]:
    items: list[Native] = []
    for offset, proc in sorted(symbols.procedures.items()):
        items.append(Native("dreamcast", "procedure", "::".join(scopes(proc.name)),
                            last_component(proc.name), detail=proc.name,
                            module=proc.module, dc_offset=offset))
    procedures = {(proc.module, proc.record_offset): proc
                  for proc in symbols.procedures.values()}
    procedure_names = {proc.name for proc in symbols.procedures.values()}
    seen_data: set[tuple] = set()
    enumerators: dict[tuple[str, str], Native] = {}
    for module, rows in symbols.module_info.items():
        for row in rows:
            if row["kind"] in ("global", "static"):
                owner = procedures.get((module, row["procedure"])) if row["procedure"] else None
                kind = "local_static" if owner else row["kind"]
                name = row["name"].replace(VC_ANONYMOUS, ANONYMOUS)
                origin = module
                if kind == "global":  # S_GDATA32 repeats in each referencing module
                    origin = defining_module(symbols, row["segment"], row["offset"]) or module
                # Resolving an imported global must not change the compiland
                # of the following statics. Each TU owns its private copies.
                key = (kind, name, owner.name if owner else "", "" if kind == "global" else origin)
                if key in seen_data:
                    continue
                seen_data.add(key)
                items.append(Native("dreamcast", "data",
                                    owner.name if owner else "", name,
                                    detail=kind, module=origin))
            elif row["kind"] == "constant":
                enum = types.get(row["type_index"]) if row["type_index"] >= 0x1000 else {}
                key = (enum.get("name", ""), row["name"])
                if key not in enumerators:
                    enumerators[key] = Native("dreamcast", "enumerator", key[0], row["name"],
                                              detail=f"= {row['value']} (S_CONSTANT)",
                                              module=module)
    typedefs: dict[str, Native] = {}
    for module, rows in symbols.module_info.items():
        for row in rows:
            if row["kind"] != "typedef" or row["name"] in typedefs:
                continue
            target = types.get(row["type_index"])
            if target.get("name") == row["name"]:
                continue
            spelled = target.get("name") or target.get("kind", "")
            typedefs[row["name"]] = Native("dreamcast", "typedef", "", row["name"],
                                           detail=f"-> {spelled}", module=module)
    classes: dict[str, int] = {}
    enums: dict[str, int] = {}
    for index in sorted(symbols.type_records):
        item = types.get(index)
        name = item.get("name")
        if not name or item.get("forward") or name.startswith("<"):
            continue
        if item["kind"] in _udt_kinds():
            classes.setdefault(name, index)
        elif item["kind"] == "enum":
            enums.setdefault(name, index)
    for name, index in sorted(classes.items()):
        item = types.get(index)
        items.append(Native("dreamcast", "class", "::".join(scopes(name)), last_component(name),
                            detail=f"{item['kind']} size {item.get('size')}"))
        seen: set[tuple[str, str]] = set()
        for entry in types.fields(item.get("fields", 0)):
            kind = entry["kind"]
            if kind not in ("member", "static_member", "method", "nested_type"):
                continue
            member = entry.get("name", "")
            key = (kind, member)
            if key in seen or not member:
                continue
            seen.add(key)
            detail = ""
            if kind == "member":
                detail = f"+{entry['offset']:#x}"
            elif kind == "method":
                detail = entry["property"]
            items.append(Native("dreamcast", "member" if kind != "method" else "method",
                                name, member, detail=(kind if kind != "member" else detail)
                                if kind != "method" else detail,
                                local=kind == "member" and name.endswith("::" + UNNAMED)
                                and name[:-len(UNNAMED) - 2] in procedure_names))
    for name, index in sorted(enums.items()):
        item = types.get(index)
        items.append(Native("dreamcast", "enum", "::".join(scopes(name)), last_component(name),
                            detail=f"{item.get('count')} enumerators"))
        for entry in types.fields(item.get("fields", 0)):
            if entry["kind"] == "enumerator":
                key = (name, entry["name"])
                enumerators.setdefault(key, Native("dreamcast", "enumerator", name,
                                                   entry["name"], detail=f"= {entry['value']}"))
    items.extend(enumerators.values())
    items.extend(typedefs.values())
    modules: dict[str, str] = {}
    for proc in symbols.procedures.values():
        modules.setdefault(proc.module, "")
    for module, sources in _module_sources(symbols).items():
        modules[module] = ";".join(sorted(sources))
    for module, sources in sorted(modules.items()):
        if module:
            items.append(Native("dreamcast", "module", "", module, detail=sources, module=module))
    return items


def defining_module(symbols, segment: int, offset: int) -> str:
    """The compiland whose sstModule contribution holds segment:offset."""
    for start_segment, start, size, module in symbols.contributions:
        if start_segment == segment and start <= offset < start + size:
            return module
    return ""


def _module_sources(symbols) -> dict[str, set[str]]:
    result: dict[str, set[str]] = defaultdict(set)
    for module, entries in symbols.source_lines.items():
        for source, _line, _address in entries:
            result[module].add(source.replace("\\", "/").rsplit("/", 1)[-1])
    return result


def mac_inventory(root: Path = ROOT) -> list[Native]:
    """Complete's Mac vtable RTTI class names (docs/reference/mac-rtti-classes.tsv)."""
    path = root / "docs/reference/mac-rtti-classes.tsv"
    if not path.is_file():
        return []
    items = []
    for row in _tsv_rows(path):
        name = (row.get("mac_class") or "").strip()
        if name:
            items.append(Native("mac", "class", "::".join(scopes(name)), last_component(name),
                                detail="RTTI type_info"))
    return items


def loki_inventory(path: Path) -> list[Native]:
    items: list[Native] = []
    seen: set[tuple[str, str]] = set()
    for line in path.read_text(errors="replace").splitlines():
        if line.startswith("#"):
            continue
        parts = line.split("\t")
        if len(parts) < 5 or parts[2] not in ("FUNC", "OBJECT"):
            continue
        mangled, demangled = parts[3], parts[4]
        if not re.search(r"__\w|^_?[A-Za-z]", mangled):
            continue
        qualified = demangled.split("(", 1)[0].strip()
        if " " in qualified and "operator" not in qualified:
            qualified = qualified.rsplit(" ", 1)[-1]
        key = (parts[2], qualified)
        if key in seen:
            continue
        seen.add(key)
        items.append(Native("loki", "procedure" if parts[2] == "FUNC" else "data",
                            "::".join(scopes(qualified)), last_component(qualified),
                            detail=demangled))
    return items


def hd_inventory(root: Path = ROOT) -> list[Native]:
    """The HD Android port's functions, data and polymorphic classes; the
    origin (game, port, runtime) rides in `module`."""
    from homm3.analysis import hd_android
    if hd_android.locate(root) is None and not (root / "build/hd-android/symbols.tsv").is_file():
        return []
    items: list[Native] = []
    seen: set[tuple[str, str]] = set()
    for row in hd_android.rows(root):
        kind = {"function": "procedure", "data": "data", "typeinfo": "class"}.get(row["kind"])
        if kind is None:
            continue
        qualified = row["qualified"]
        key = (kind, qualified)
        if key in seen:
            continue
        seen.add(key)
        detail = row["demangled"] + (" [weak]" if row["bind"] == "WEAK" else "")
        items.append(Native("hd", kind, "::".join(scopes(qualified)), last_component(qualified),
                            detail=detail, module=row["origin"]))
    return items


def hdwin_inventory(root: Path = ROOT) -> list[Native]:
    """The Windows HD Edition builds' RTTI classes (homm3.analysis.hd_windows):
    source `hdwin`, `module` the image (game, editor) or `library`."""
    from homm3.analysis import hd_windows
    if hd_windows.locate(root) is None:
        return []
    items: list[Native] = []
    for image in ("game", "editor"):
        for row in hd_windows.rows(image, root):
            name = row["name"].replace("`anonymous namespace'", ANONYMOUS)
            if "<" in name:
                continue
            items.append(Native("hdwin", "class", "::".join(scopes(name)), last_component(name),
                                detail=f"{row['key']} {image} RTTI",
                                module=image if row["origin"] == "source" else "library"))
    return items


# --------------------------------------------------------------------------
# Classification

_SPECIAL = re.compile(r"^(?:__|~|operator\b|`)")


def classify(item: Native, index: SourceIndex, *, claims: dict[int, list[str]],
             recorded: dict[str, str], platform: set[str]) -> None:
    name = item.name
    if item.kind == "module":
        stem = name.rsplit(".", 1)[0].casefold()
        ours = {Path(path).stem.casefold(): path for path in index.files
                if path.endswith((".cpp", ".c"))}
        if stem in ours:
            item.status, item.via, item.ours = "used", "file", ours[stem]
        elif PLATFORM_MODULES.match(name):
            item.status, item.via = "platform", "module"
        else:
            loose = {loose_key(Path(path).stem): path for path in index.files}
            hit = loose.get(loose_key(stem))
            item.status, item.ours = ("respelled", hit) if hit else ("unused", "")
        return
    if item.dc_offset is not None and item.dc_offset in claims:
        item.status, item.via, item.ours = "claimed", "DC_ADDRESS", claims[item.dc_offset][0]
        return
    if item.source in ("hd", "hdwin"):
        if item.module in ("port", "runtime", "library"):
            item.status, item.via = "platform", f"hd {item.module}"
            return
    elif item.module and PLATFORM_MODULES.match(item.module):
        item.status, item.via = "platform", "module"
        return
    spelling = (DC_DATA_GENERATED if item.source == "dreamcast" and item.kind in ("data", "member")
                else GENERATED)
    generated = spelling.search(name) or GENERATED.match(item.scope)
    if generated or (
            item.source in ("loki", "hd") and LOKI_NOISE.search(item.scope + name)):
        item.status, item.via = "platform", "generated/std/toolkit"
        return
    if item.kind == "class" and "<" in name:
        name = name.split("<", 1)[0]
    if item.kind == "data" and "::" in name:
        name = name.rsplit("::", 1)[1]  # a static data member's definition
    # A g++ anonymous-namespace procedure is a file-local free function: look
    # its name up as an unscoped one (our source may give it another linkage
    # or make it a member of the class Complete moved it into).
    free_scope = item.scope in ("", ANONYMOUS)
    scoped = item.kind in ("member", "method") or (item.kind == "procedure" and not free_scope)
    if item.local:
        # A function-local unnamed struct has no class head to find: its
        # members are looked up in the body of the function that declares
        # it, after any record.
        record = recorded_status(item, recorded)
        if record:
            item.status, item.via = "recorded", record
            return
        procedure = "::".join(scopes(item.scope)[-2:])
        body = index.function_tokens(procedure)
        if body is None:
            item.status, item.via = "unused", "function absent"
            return
        if name in body:
            item.status, item.via = "used", "function body"
            return
        folded = sorted(token for token in body if semantic_key(token) == semantic_key(name))
        item.status, item.via = ("respelled", "function body") if folded else ("unused", "not in function body")
        item.ours = ",".join(folded[:3])
        return
    owner = last_component(item.scope).split("<", 1)[0] if scoped else ""
    body = index.body_tokens(owner) if scoped else None
    if body is not None:
        if _SPECIAL.match(name) or name.split("<", 1)[0] == owner:
            item.status, item.via = "used", "class body (special member)"
            return
        if name in body:
            item.status, item.via = "used", "class body"
            return
        folded = sorted(token for token in body if semantic_key(token) == semantic_key(name))
        if folded:
            # A reviewed record (a different member that folds alike) wins.
            record = recorded_status(item, recorded)
            item.status, item.via, item.ours = ("recorded", record, "") if record else (
                "respelled", "class body", ",".join(folded[:3]))
            return
    elif scoped and owner not in index.code:
        item.via = "class absent"
    elif name in index.code:
        item.status, item.via = "used", "token"
        if item.kind == "class" and name not in index.classes:
            item.via = "token (no definition)"
        item.ours = ",".join(sorted(index.code[name]))
        return
    record = recorded_status(item, recorded)
    if record:
        item.status, item.via = "recorded", record
        return
    if (owner in platform if scoped else name in platform) or _SPECIAL.match(name):
        item.status, item.via = "platform", "SDK/vendor header"
        return
    key = loose_key(name) if item.kind in ("class", "enum", "typedef", "module") \
        else semantic_key(name)
    hits = (index.by_loose if item.kind in ("class", "enum", "typedef") else index.by_semantic).get(key)
    if hits and body is None and not item.via:
        item.status, item.via, item.ours = "respelled", "token", ",".join(sorted(hits)[:3])
        return
    if name in index.comments:
        item.status, item.via = "comment", item.via or "comment"
        return
    if body is not None:
        item.via = "not in class body"
    item.status = "unused"


def source_claims(root: Path = ROOT) -> dict[int, list[str]]:
    from homm3.analysis.dc_claims import claims
    result: dict[int, list[str]] = defaultdict(list)
    for base in ("src", "include"):
        for path in sorted((root / base).rglob("*")):
            if path.suffix.lower() in SOURCE_SUFFIXES and path.is_file():
                text = path.read_text(errors="replace")
                for claim in claims(text):
                    line = text.count("\n", 0, claim.start) + 1
                    result[claim.offset].append(f"{path.relative_to(root)}:{line}")
    return result


# --------------------------------------------------------------------------
# Data scope

# `homm3 dreamcast statics` verdicts that put the static where Dreamcast does
# (or where no source owner can be judged); the others are scope leads.
STATIC_AGREES = {"agree", "respelled", "compiler", "header", "library", "unclaimed", "recorded"}


def global_definitions(masked: str, names: set[str]) -> set[str]:
    """The names among `names` that a file-scope definition in this masked
    source defines: not `extern`, `static` or `typedef`, outside function
    bodies, `[DATA(..)] type [Scope::]name[...] (= | ; | , | {)`, a
    constructor call with a literal argument `name(20)`, or a
    reference/pointer to array `(&name)[...]`."""
    from homm3.analysis.dc_statics import function_depth
    present = {name for name in names if name in masked}
    if not present:
        return set()
    depth = function_depth(masked)
    found = set()
    for line in re.finditer(r"[^\n]+", masked):
        text = line.group(0)
        if depth[line.start()] or re.match(r"\s*(?:DATA\([^)]*\)\s*)?(?:extern|static|typedef|friend)\b",
                                            text):
            continue
        for name in present - found:
            if re.search(r"(?:\(\s*[&*]\s*|[\s*&])(?:\w+::)*" + re.escape(name)
                         + r"\s*\)?\s*(?:\[[^\]]*\]\s*)*(?:=|;|,|\{|$|\(\s*[-\d\"'])", text):
                found.add(name)
    return found


def data_scopes(items: list[Native], symbols, recorded: dict[str, str], corpus=None,
                root: Path = ROOT) -> None:
    """Demote used Dreamcast data whose scope or owner the source does not keep.

    File and function-local statics take `homm3 dreamcast statics`
    (dc_statics) verdicts; a global is misplaced when another unit's source
    defines it and its own compiland's source does not."""
    from homm3.analysis import dc_statics
    from homm3.analysis.dc_diff_locals import unit_sources
    data = [item for item in items if item.source == "dreamcast" and item.kind == "data"
            and item.status == "used"]
    if not data:
        return
    units = {unit.lower(): source for unit, source in unit_sources().items()
             if source.startswith(("src/", "vendor/"))}
    if corpus is None:
        from homm3.analysis.dreamcast import Corpus
        corpus = Corpus()
    verdicts = {(row["module"], row.get("procedure") or "", row["name"]): row
                for row in dc_statics.analyse(symbols, corpus, root, units)}
    globals_ = {item.name.rsplit("::", 1)[-1] for item in data if item.detail == "global"}
    defined: dict[str, set[str]] = defaultdict(set)
    for source in sorted(set(units.values())):
        path = root / source
        if source.startswith("src/") and path.is_file():
            for name in global_definitions(mask(path.read_text(errors="replace")), globals_):
                defined[name].add(source)
    for item in data:
        if item.detail == "global":
            name = item.name.rsplit("::", 1)[-1]
            own = units.get(item.module.lower().removesuffix(".obj"))
            elsewhere = sorted(defined.get(name, set()) - {own})
            if own in defined.get(name, ()) or not elsewhere:
                continue
            record = recorded_status(item, recorded)
            item.status, item.via, item.ours = ("recorded", record, "") if record else (
                "misplaced", "global defined elsewhere", ",".join(elsewhere[:3]))
            continue
        row = verdicts.get((item.module, item.scope, item.name))
        if row is not None and row["status"] == "recorded":
            item.status, item.via = "recorded", "dreamcast-unused.tsv (scope)"
        if row is None or row["status"] in STATIC_AGREES:
            continue
        where = row.get("line") and f"{row.get('path')}:{row['line']}"
        item.status, item.via = "misplaced", f"{row['scope']} static: {row['status']}"
        item.ours = where or ",".join(row.get("elsewhere") or row.get("authored") or [])


# --------------------------------------------------------------------------
# Dreamcast call graph

def dc_call_graph(symbols, data: bytes) -> dict[int, list[int]]:
    """Caller offset -> callee offsets (CFG-confirmed bsr/jsr targets)."""
    from homm3.analysis import dc_asm
    base = symbols.layout.base(1)
    graph: dict[int, list[int]] = {}
    for offset, proc in sorted(symbols.procedures.items()):
        row = {"offset": hex(offset), "cb": str(proc.size), "name": proc.name,
               "module": proc.module}
        try:
            view = dc_asm.build_view(row, symbols, data)
            events = dc_asm.control_events(view, data)
        except Exception:  # undecodable extents stay out of the graph
            continue
        graph[offset] = sorted({event["call_target_va"] - base for event in events.values()
                                if event.get("call_target_va") is not None
                                and event["call_target_va"] - base in symbols.procedures})
    return graph


def callers_of(graph: dict[int, list[int]]) -> dict[int, list[int]]:
    result: dict[int, list[int]] = defaultdict(list)
    for caller, callees in graph.items():
        for callee in callees:
            result[callee].append(caller)
    return result


# --------------------------------------------------------------------------
# Reports

def summary(items: Iterable[Native]) -> dict[tuple[str, str], Counter]:
    counts: dict[tuple[str, str], Counter] = defaultdict(Counter)
    for item in items:
        counts[(item.source, item.kind)][item.status] += 1
    return counts


def render_summary(counts) -> str:
    lines = ["| source | kind | total | " + " | ".join(STATUSES) + " |",
             "|---|---|---:|" + "---:|" * len(STATUSES)]
    for (source, kind), counter in sorted(counts.items()):
        lines.append(f"| {source} | {kind} | {sum(counter.values())} | "
                     + " | ".join(str(counter.get(s, 0)) for s in STATUSES) + " |")
    return "\n".join(lines)


def write_rows(path: Path, items: Iterable[Native]) -> None:
    with path.open("w", newline="") as stream:
        writer = csv.writer(stream, delimiter="\t", lineterminator="\n")
        writer.writerow(ROW_COLUMNS)
        for item in items:
            writer.writerow(item.row())


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--out", type=Path, default=OUT)
    parser.add_argument("--calls", action="store_true",
                        help="add Dreamcast callers of unclaimed procedures")
    parser.add_argument("--loki", type=Path,
                        default=ROOT.parent / "orig/editors/loki-1.0/h3maped.dynsym.tsv")
    args = parser.parse_args(argv)
    from homm3.core import inputs
    from homm3.core.nb11_types import Types
    symbols = inputs.dreamcast_symbols()
    types = Types.from_symbols(symbols)
    index = build_source_index()
    claims = source_claims()
    recorded = recorded_names()
    platform = platform_tokens()
    items = dreamcast_inventory(symbols, types)
    from homm3.core import inputs
    for candidate in (args.loki, inputs.loki_dynsym()):
        if candidate is not None and candidate.is_file():
            items.extend(loki_inventory(candidate))
            break
    items.extend(mac_inventory())
    items.extend(hd_inventory())
    items.extend(hdwin_inventory())
    for item in items:
        classify(item, index, claims=claims, recorded=recorded, platform=platform)
    data_scopes(items, symbols, recorded)
    args.out.mkdir(parents=True, exist_ok=True)
    write_rows(args.out / "census.tsv", items)
    for status in ("unused", "respelled", "misplaced", "comment"):
        write_rows(args.out / f"{status}.tsv", (i for i in items if i.status == status))
    counts = summary(items)
    (args.out / "summary.md").write_text(render_summary(counts) + "\n")
    print(render_summary(counts))
    if args.calls:
        cache = args.out / "dc-calls.json"
        if cache.is_file():
            graph = {int(k): v for k, v in json.loads(cache.read_text()).items()}
        else:
            graph = dc_call_graph(symbols, inputs.read_dreamcast_exe())
            cache.write_text(json.dumps(graph))
        callers = callers_of(graph)
        with (args.out / "unclaimed-procedures.tsv").open("w") as stream:
            stream.write("dc_offset\tmodule\tname\tstatus\tvia\tsize\tdc_callers\tclaimed_callers\n")
            for item in items:
                if item.kind != "procedure" or item.source != "dreamcast" \
                        or item.status in ("claimed", "platform"):
                    continue
                proc = symbols.procedures[item.dc_offset]
                who = callers.get(item.dc_offset, [])
                named = [symbols.procedures[c].name for c in who]
                claimed = [f"{symbols.procedures[c].name}@{claims[c][0]}" for c in who if c in claims]
                stream.write(f"{item.dc_offset:#x}\t{item.module}\t{item.detail}\t{item.status}\t"
                             f"{item.via}\t{proc.size}\t{';'.join(named)}\t{';'.join(claimed)}\n")
    return 0


if __name__ == "__main__":
    sys.exit(main())

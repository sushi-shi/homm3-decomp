#!/usr/bin/env python3
"""Dreamcast source-shape navigation and export (`homm3 dreamcast`).

The Dreamcast executable is an older RoE pressing built for WinCE/SH4.  Its
NB11 CodeView stream preserves names, source lines, lexical blocks and a
lower-bound local inventory that retail Complete's optimized, stripped x86
image does not.  This command joins those records into one function dossier.

Subcommands
-----------
  show [SELECTOR ... | --module MODULE ... | --all] [--json]
        Function identity, signature/retail bridges, parameters and locals,
        lexical scopes, and a statement-ordered call/branch listing.

        SELECTOR is one of:
          0x00403ee0                 retail VA (or 0x3ee0 retail RVA)
          dc:0x1190 / dc:1190        Dreamcast .text offset (always hex)
          adventuremapwindow.obj:0x1190
          TAdventureMapWindow::ClearBottomView
          ?ClearBottomView@TAdventureMapWindow@@QAEXXZ   (retail name)

        A retail address without a claim or bridge is matched BY NAME when
        its retail symbol demangles to a Dreamcast procedure (a correlation,
        noted on stderr); a short number that is no bridged retail RVA is
        read as a Dreamcast offset (noted). An offset inside a procedure
        body snaps to its owner (noted). One identity naming several
        procedures (a bridge to two, an overloaded name) renders every
        match under a banner; a substring naming several is listed.

  lines [SELECTOR ... | --module MODULE ... | --all] [--json]
        Numbered source-line outlines, observed spans and all internal gaps.
        Repeated attributions and foreign-source rows remain visible. Empty
        lines and total function length are unknown without original source.
        This is DC-only evidence for hypotheses, never an MSVC shape comparison.

  asm SELECTOR [--blocks] [--no-breakpoints] [--json]
        SH4 assembly labelled with CodeView breakpoint/source rows. --blocks
        adds inferred CFG predecessor/successor headers; lexical S_BLOCK32
        scopes remain separately labelled.

  find TEXT [--module MODULE] [--limit N] [--json]
        Search the complete Dreamcast procedure roster.  Exact names are not
        required; boundaries, module, source location and any retail bridge
        are shown.

  gaps [SELECTOR] [--minimum N|--exact N] [--retail-only] [--limit N] [--json]
        Reconstruct Vostok-style leading source-line gaps: the procedure-frame
        line is known, the first body line is known, and absent line numbers
        between them are zero-emission source candidates.  With no selector,
        rank the whole corpus by leading-gap size.

  inline-clues [SELECTOR] [--module MODULE] [--limit N] [--json]
        Report source-file switches and jumps into earlier named source
        functions that occur inside a Dreamcast procedure's extent.  These
        are positive inline-expansion residues left by the SH compiler.  An
        absent clue never proves that a call was retained.

  stats [--json]
        Corpus coverage and bridge counts.

  audit [SELECTOR ... | --module MODULE | --all] [--json]
        Review named C++ declarations, cv/ref types, helper boundaries and
        reliable source-call order against positive Dreamcast facts. Reports
        coverage gaps separately; never compares SH4 and x86 structure.

  diff-locals [SELECTOR ... | --unit U | --module M | --all] [--non-exact]
              [--limit N] [--probe [--jobs N]] [--json]
        For each Dreamcast-paired retail function, ranked by its ledger score:
        locals and destructor-carrying temporaries our C++ declares that the
        Dreamcast inventory lacks and the reverse (Hungarian/scope prefixes
        normalised), and callees our source calls that Dreamcast does not and
        the reverse, with Dreamcast inline traces for calls it expanded.
        --probe substitutes each removable extra local into its uses in a
        disposable TU copy, compiles and scores it like `build --fast`, and
        reports the delta; nothing in the tree, report or ledger changes.

  compare-calls [SELECTOR | --unit U | --module M | --all] [--limit N] [--json]
        For functions with both Dreamcast and Mac claims: the game callees
        one native build calls and the other does not, per function and in
        aggregate, by normalised name (mangling, case and underscores
        ignored; library, runtime and new/delete excluded). A Mac-only
        callee shows Dreamcast's inline-clue trace when Dreamcast expanded it.

  structure [--module MODULE ...] [--output PATH] [--asm]
        Generate C++ browsing stubs and JSON with signatures, typed locals,
        lexical scope trees, source rows, inline evidence and SH4 control flow.
        Defaults to all modules under build/dreamcast/structure/.

  records [--modules] [--json]
        Every subsection, symbol record, type leaf and field-list subleaf
        present in the NB11 stream, with its count and the reader that
        consumes it (or `unread`). --modules lists the compilands with their
        section contributions, line-table source files and compiler record.

  includes [UNIT ...] [--json]
        Each Dreamcast module's line-table headers (a lower bound on its
        include set) against clang's include closure for the same game unit.

  layout [--class NAME ...] [--unit U ...] [--json]
        Complete class records against the authored ones: size, member
        offsets (shift-attributed), bit-fields, bases, user-declared special
        members (compgenx) and each class's own vtable slots.

  statics [--status S ...] [--json]
        Function-local and file statics (S_LDATA32) against the claimed
        owning function or the unit's file scope (lexical).

  compare-structure [SELECTOR ... | --unit U | --module M | --all]
                    [--non-exact] [--limit N] [--output PATH]
        For each Dreamcast-paired retail function, write <fn>.dc.cpp and
        <fn>.ours.cpp with one normalized section layout (signature,
        parameters, locals, temporaries, scopes, relative source lines,
        calls per line and per callee, control-flow counts) so `diff -u`
        lines them up, plus <fn>.summary and an index sorted by MAX.
        --non-exact keeps ledger MAX < 100. Default build/dreamcast/compare/.

All results are ANALYSIS OUTPUT about another pressing.  A Dreamcast address,
line or call is never retail address/byte evidence; retail promotion still
requires corroboration from the pinned Complete executable.

rc: 0 = rendered, 1 = answered-NO (nothing in the corpus matches the
selector, an empty `find`), 2 = error (bad selector syntax, missing corpus).
`audit` instead returns 0 for no findings/gaps, 1 for review findings,
2 for input errors or stale suppressions, 3 for coverage gaps only and 4 for
review findings plus coverage gaps; zero does not certify source recovery.
Every invocation appends one line to build/homm3_dreamcast.log.
"""
from __future__ import annotations

import argparse
from bisect import bisect_right
import contextlib
import csv
import json
import re
import shlex
import sys
from collections import Counter, defaultdict
from dataclasses import dataclass
from pathlib import Path
from typing import Any, Iterable, TextIO

from homm3.analysis import dc_asm, dc_lines, dc_srclines, dc_source_layout, debug_shape
from homm3.core import common, inputs, undname
from homm3.core.images import path as _image_path


SRC_DIR = common.HOMM3_DIR / "src"
RETAIL_NAMES = common.HOMM3_DIR / _image_path("build/gen/symbol_names.csv")
LOG = common.HOMM3_DIR / "build/homm3_dreamcast.log"
MAX_RENDERED_MATCHES = 8

AUTHORITY = "Dreamcast RoE/WinCE reference; analysis output, not retail evidence"
GAP_CAUTION = (
    "A missing line-program row can be a blank, comment, declaration, brace, "
    "preprocessor-only line, or compiled-out statement (including an assert); "
    "it is a candidate, never assert proof."
)
INLINE_CAUTION = (
    "A reported row is positive compiler attribution inside the caller; an "
    "unreported helper may still have been inlined because NB11 has no "
    "explicit inline-site records and optimized code need not retain a "
    "distinct source row."
)


class DreamcastError(ValueError):
    pass


class NoMatch(DreamcastError):
    """The selector names nothing in the corpus: an ANSWER (rc 1), not a
    broken invocation (rc 2) - scripts and the usage log can tell them
    apart, as with `homm3 sema`."""


def _note(message: str) -> None:
    """A resolution note on stderr - stdout stays the rendered answer
    (and valid JSON under --json)."""
    print(f"[homm3 dreamcast] {message}", file=sys.stderr)


def _dc_offset(selector: str) -> int:
    """`dc:0x1190` and `dc:1190` are the same Dreamcast .text offset -
    always hex, because the asm listing prints addresses without 0x."""
    text = selector.split(":", 1)[1].strip()
    if text[:2].lower() == "0x":
        text = text[2:]
    if not re.fullmatch(r"[0-9a-fA-F]+", text):
        raise DreamcastError(f"{selector}: invalid DC offset (hex expected)")
    return int(text, 16)


@dataclass(frozen=True)
class Claim:
    va: int | None  # None: a DC_ADDRESS claim with no retail VA (an inlined body)
    module: str
    dc_offset: int
    path: str
    line: int


@dataclass(frozen=True)
class DreamcastDossier:
    """Dreamcast-specific evidence wrapped around the neutral debug IR."""

    shape: debug_shape.DebugFunctionShape
    signatures: tuple[str, ...]
    retail_bridges: tuple[dict[str, Any], ...]
    retail_source_claims: tuple[dict[str, Any], ...]

    def to_dict(self) -> dict[str, Any]:
        return {
            "authority": AUTHORITY,
            "gap_caution": GAP_CAUTION,
            "debug_shape": self.shape.to_dict(),
            "signatures": list(self.signatures),
            "retail_bridges": list(self.retail_bridges),
            "retail_source_claims": list(self.retail_source_claims),
        }


def _integer(value: str | int) -> int:
    return value if isinstance(value, int) else int(value, 0)


def _basename(path: str) -> str:
    return path.rsplit("\\", 1)[-1].rsplit("/", 1)[-1]


def _source_claims(src_dir: Path = SRC_DIR, *, functions=None,
                   dc_only: list[Claim] | None = None) -> list[Claim]:
    """Retail-bound DC_ADDRESS claims. A *dc_only* list also collects the
    claims with no retail VA: bodies retail only expands into callers."""
    claims: list[Claim] = []
    if functions is None:
        from homm3.analysis.dc_extract import corpus_rows
        functions = corpus_rows()[0]
    modules = {_integer(row['offset']): row['module'] for row in functions}
    from homm3.core import images
    paths = [p for base in (src_dir, src_dir.parent / 'include',
                            *(src_dir.parent / tree for tree in images.RECONSTRUCTED))
             if base.is_dir() for p in base.rglob('*')
             if p.suffix.lower() in {'.cpp', '.c', '.cxx', '.h', '.hpp', '.inl'}
             and not images.foreign(p, src_dir.parent)]
    for path in sorted(paths):
        text = path.read_text(errors="replace")
        for claim in dc_srclines.source_claims(text):
            if claim.va is None:
                module = modules.get(claim.offset)
                if dc_only is not None and module is not None:
                    dc_only.append(Claim(
                        va=None, module=module, dc_offset=claim.offset,
                        path=str(path.relative_to(src_dir.parent)),
                        line=text.count("\n", 0, claim.start) + 1))
                continue
            module = modules.get(claim.offset)
            if module is None:
                raise DreamcastError(f'{path}: DC_ADDRESS {claim.offset:#x} has no debug procedure')
            claims.append(Claim(
                va=claim.va, module=module,
                dc_offset=claim.offset,
                path=str(path.relative_to(src_dir.parent)),
                line=text.count("\n", 0, claim.start) + 1))
    return claims


class Corpus:
    """Embedded-symbol indexes. Optional rows keep selector tests hermetic."""

    def __init__(self, *, functions: list[dict[str, str]] | None = None,
                 variables: list[dict[str, str]] | None = None,
                 bridges: list[dict[str, str]] | None = None,
                 claims: list[Claim] | None = None,
                 dc_only_claims: list[Claim] | None = None,
                 retail_names: dict[int, str] | None = None):
        if functions is None or variables is None:
            from homm3.analysis.dc_extract import corpus_rows
            embedded_functions, embedded_variables = corpus_rows()
        self.functions = embedded_functions if functions is None else functions
        self.variables = embedded_variables if variables is None else variables
        self.bridges = [] if bridges is None else bridges
        if claims is None:
            scanned: list[Claim] = []
            self.claims = _source_claims(functions=self.functions, dc_only=scanned)
            if dc_only_claims is None:
                dc_only_claims = scanned
        else:
            self.claims = claims
        self.dc_only_claims = [] if dc_only_claims is None else dc_only_claims
        self._retail_names = retail_names  # rva -> mangled name; lazy

        self.by_key: dict[tuple[str, int], dict[str, str]] = {}
        self.by_offset: dict[int, list[dict[str, str]]] = defaultdict(list)
        self.by_name: dict[str, list[dict[str, str]]] = defaultdict(list)
        for row in self.functions:
            key = (row["module"], _integer(row["offset"]))
            self.by_key[key] = row
            self.by_offset[key[1]].append(row)
            self.by_name[row["name"]].append(row)
        self._starts = sorted(self.by_offset)

        # A foreign-file line row inside a procedure can be joined back to
        # the helper definition that supplied it.  Template instantiations
        # legitimately share one source boundary, hence the set of names.
        source_definitions: dict[str, dict[int, set[str]]] = defaultdict(
            lambda: defaultdict(set))
        for row in self.functions:
            source = row["file"].replace("/", "\\").lower()
            source_definitions[source][_integer(row["line"])].add(row["name"])
        self.source_definitions = {
            source: {line: tuple(sorted(names))
                     for line, names in by_line.items()}
            for source, by_line in source_definitions.items()
        }
        self.source_definition_lines = {
            source: tuple(sorted(by_line))
            for source, by_line in self.source_definitions.items()
        }

        self.variables_by_key: dict[tuple[str, str], list[dict[str, str]]] = \
            defaultdict(list)
        for row in self.variables:
            self.variables_by_key[(row["module"], row["proc"])].append(row)

        self.bridges_by_key: dict[tuple[str, int], list[dict[str, str]]] = \
            defaultdict(list)
        self.bridges_by_rva: dict[int, list[dict[str, str]]] = defaultdict(list)
        for row in self.bridges:
            key = (row["dc_module"], _integer(row["dc_offset"]))
            self.bridges_by_key[key].append(row)
            self.bridges_by_rva[_integer(row["rva"])].append(row)

        self.claims_by_key: dict[tuple[str, int], list[Claim]] = defaultdict(list)
        self.claims_by_va: dict[int, list[Claim]] = defaultdict(list)
        for claim in self.claims:
            self.claims_by_key[(claim.module, claim.dc_offset)].append(claim)
            self.claims_by_va[claim.va].append(claim)
        # Bodies claimed by DC_ADDRESS alone; the audit reviews them as
        # well, since their calls reach every retail caller that expands them.
        self.dc_only_by_key: dict[tuple[str, int], list[Claim]] = defaultdict(list)
        for claim in self.dc_only_claims:
            self.dc_only_by_key[(claim.module, claim.dc_offset)].append(claim)

        # NB11's SRCLINES table is flat per compiland.  A previous procedure's
        # closing-brace row can therefore sit exactly at the next procedure's
        # address.  Keep source-local predecessor identity so the line-gap view
        # can reject that borrowed boundary instead of reporting a giant gap.
        self.previous_by_key: dict[tuple[str, int], dict[str, str]] = {}
        by_source: dict[tuple[str, str], list[dict[str, str]]] = defaultdict(list)
        for function in self.functions:
            source = function["file"].replace("/", "\\").lower()
            by_source[(function["module"], source)].append(function)
        for functions in by_source.values():
            functions.sort(key=lambda item: _integer(item["offset"]))
            for previous, current in zip(functions, functions[1:]):
                self.previous_by_key[self.key(current)] = previous

    @staticmethod
    def key(row: dict[str, str]) -> tuple[str, int]:
        return row["module"], _integer(row["offset"])

    def _one(self, selector: str, rows: Iterable[dict[str, str]]) \
            -> dict[str, str]:
        unique = {self.key(row): row for row in rows}
        if not unique:
            raise DreamcastError(f"{selector}: no Dreamcast procedure matches")
        if len(unique) != 1:
            shown = sorted(unique.values(), key=lambda r: (r["module"],
                                                            _integer(r["offset"])))
            detail = ", ".join(
                f"{r['module']}:{r['offset']} {r['name']}" for r in shown[:8])
            more = f" (+{len(shown) - 8} more)" if len(shown) > 8 else ""
            raise DreamcastError(f"{selector}: ambiguous: {detail}{more}")
        return next(iter(unique.values()))

    # --- selector resolution ---------------------------------------------------

    def owner_rows(self, off: int) -> list[dict[str, str]]:
        """Roster rows whose [offset, offset+cb) covers *off* (a body
        offset pasted from a listing snaps to its procedure)."""
        k = bisect_right(self._starts, off) - 1
        if k < 0:
            return []
        start = self._starts[k]
        return [row for row in self.by_offset[start]
                if start <= off < start + _integer(row["cb"])]

    def _retail_name(self, rva: int) -> str | None:
        """The retail inventory name at *rva* (build/gen/symbol_names.csv),
        loaded once on first use; None without an inventory."""
        if self._retail_names is None:
            names: dict[int, str] = {}
            if RETAIL_NAMES.is_file():
                with RETAIL_NAMES.open(newline="") as fh:
                    rows = (ln for ln in fh if not ln.startswith("#"))
                    for row in csv.DictReader(rows):
                        if row.get("kind") == "func":
                            try:
                                names[int(row["rva"], 16)] = row["name"]
                            except ValueError:
                                continue
            self._retail_names = names
        return self._retail_names.get(rva)

    def _named(self, name: str) -> list[dict[str, str]]:
        exact = self.by_name.get(name)
        if exact:
            return list(exact)
        return [row for candidate, rows in self.by_name.items()
                if candidate.lower() == name.lower() for row in rows]

    def _snapped(self, selector: str, off: int,
                 owners: list[dict[str, str]]) -> list[dict[str, str]]:
        owner = owners[0]
        _note(f"{selector} is +0x{off - _integer(owner['offset']):x} into "
              f"{owner['module']}:{owner['offset']} {owner['name']} - "
              "using the owner")
        return owners

    def _dc_rows(self, selector: str, off: int) -> list[dict[str, str]]:
        rows = self.by_offset.get(off)
        if rows:
            return list(rows)
        owners = self.owner_rows(off)
        if owners:
            return self._snapped(selector, off, owners)
        raise NoMatch(f"{selector}: no Dreamcast procedure matches")

    def _retail_rows(self, selector: str, value: int) -> list[dict[str, str]]:
        """Retail VA/RVA: source claim or bridge first; then (short
        numbers only) an exact Dreamcast procedure start; then the retail
        symbol's demangled name in the corpus; then a Dreamcast body
        offset. Every fallback says so on stderr."""
        short = value < common.IMAGE_BASE
        va = value + common.IMAGE_BASE if short else value
        rva = va - common.IMAGE_BASE
        rows: list[dict[str, str]] = []
        for claim in self.claims_by_va.get(va, ()):
            row = self.by_key.get((claim.module, claim.dc_offset))
            if row is not None:
                rows.append(row)
        for bridge in self.bridges_by_rva.get(rva, ()):
            row = self.by_key.get((bridge["dc_module"],
                                   _integer(bridge["dc_offset"])))
            if row is not None:
                rows.append(row)
        if rows:
            return rows
        if short and self.by_offset.get(value):
            _note(f"{selector}: no retail claim or bridge for rva 0x{rva:x}; "
                  f"resolved as the Dreamcast offset dc:0x{value:x}")
            return list(self.by_offset[value])
        name = self._retail_name(rva)
        qualified = undname.qualified_names([name]).get(name) if name else None
        if qualified:
            rows = self._named(qualified)
            if rows:
                _note(f"{selector} {name}: no retail/DC bridge; matched the "
                      f"Dreamcast procedure {qualified} BY NAME - a "
                      "correlation, not a bridge")
                return rows
        if short:
            owners = self.owner_rows(value)
            if owners:
                _note(f"{selector}: no retail claim or bridge for rva "
                      f"0x{rva:x}; read as a Dreamcast offset")
                return self._snapped(f"dc:0x{value:x}", value, owners)
        about = ""
        if name:
            about = f" ({name}" + (f" = {qualified}" if qualified else "") + ")"
        raise NoMatch(
            f"{selector}{about}: no source claim, retail/DC bridge, or "
            "same-named Dreamcast procedure; use dc:0xOFF for a Dreamcast "
            "offset")

    def _name_rows(self, selector: str) -> list[dict[str, str]]:
        name = selector
        if name.startswith("?"):
            qualified = undname.qualified_names([name]).get(name)
            if not qualified:
                raise DreamcastError(
                    f"{selector}: not a decodable MSVC name"
                    + ("" if undname.available() else
                       " (llvm-undname is not on PATH)"))
            _note(f"{selector} -> {qualified}")
            name = qualified
        name = undname.strip_signature(name)
        rows = self._named(name)
        if rows:
            return rows
        needle = name.lower()
        rows = [row for row in self.functions if needle in row["name"].lower()]
        if not rows:
            raise NoMatch(f"{selector}: no Dreamcast procedure matches")
        return [self._one(selector, rows)]  # a substring must be unique

    def resolve_all(self, selector: str) -> list[dict[str, str]]:
        """Every roster row a selector names: retail address, explicit DC
        offset (`dc:0x1190` or `dc:1190`, always hex), module:offset, a
        Dreamcast name, or a retail mangled name. Several rows mean one
        identity with several procedures (a retail address bridged to two
        Dreamcast procedures, an exact name with overloads); a substring
        matching several names is still an error that lists them."""
        selector = selector.strip()
        if selector.lower().startswith("dc:"):
            return self._dc_rows(selector, _dc_offset(selector))
        module_match = re.fullmatch(r"([^:]+\.obj):(?:0[xX])?([0-9a-fA-F]+)",
                                    selector)
        if module_match:
            module, off = module_match.group(1), int(module_match.group(2), 16)
            row = self.by_key.get((module, off))
            if row is not None:
                return [row]
            owners = [r for r in self.owner_rows(off) if r["module"] == module]
            if owners:
                return self._snapped(selector, off, owners)
            raise NoMatch(f"{selector}: no Dreamcast roster row")
        if re.fullmatch(r"0[xX][0-9a-fA-F]+", selector):
            return self._retail_rows(selector, int(selector, 16))
        return self._name_rows(selector)

    def resolve(self, selector: str) -> dict[str, str]:
        """Exactly one roster row; several are an explicit ambiguity."""
        return self._one(selector, self.resolve_all(selector))

    def find(self, pattern: str, module: str | None = None) \
            -> list[dict[str, str]]:
        needle = pattern.lower()
        if module and not module.endswith(".obj"):
            module += ".obj"
        rows = [row for row in self.functions
                if needle in row["name"].lower()
                and (module is None or row["module"] == module)]
        return sorted(rows, key=lambda r: (r["module"], _integer(r["offset"]),
                                           r["name"]))

    def source_definition(self, source: str, line: int) \
            -> tuple[int, tuple[str, ...]] | None:
        """Return the nearest function boundary at or before ``source:line``.

        The roster gives definition starts, not closing lines, so this names
        the likely owner of an already-positive inline residue; it never
        creates the residue by itself.
        """
        key = source.replace("/", "\\").lower()
        lines = self.source_definition_lines.get(key, ())
        position = bisect_right(lines, line) - 1
        if position < 0:
            return None
        boundary = lines[position]
        return boundary, self.source_definitions[key][boundary]


def _top_level_scopes(name: str) -> list[str]:
    parts: list[str] = []
    depth = start = index = 0
    while index < len(name):
        char = name[index]
        if char == "<":
            depth += 1
        elif char == ">" and depth:
            depth -= 1
        elif char == ":" and index + 1 < len(name) \
                and name[index + 1] == ":" and depth == 0:
            parts.append(name[start:index])
            start = index + 2
            index += 1
        index += 1
    parts.append(name[start:])
    return parts


def _call_kind(name: str | None, size: int | None) -> str | None:
    if not name:
        return None
    if name.startswith("??0"):
        return "constructor"
    if name.startswith(("??1", "??_E", "??_G")):
        return "destructor"
    scopes = _top_level_scopes(name)
    if scopes[-1].startswith("~"):
        return "destructor"
    if len(scopes) >= 2:
        owner = scopes[-2].split("<", 1)[0]
        method = scopes[-1].split("<", 1)[0]
        if method == owner:
            return "constructor"
    if size is not None and size <= 16:
        return "tiny-helper"
    return "call"


def _retail_bridges(corpus: Corpus, key: tuple[str, int]) -> list[dict[str, Any]]:
    out = []
    for row in corpus.bridges_by_key.get(key, ()):
        rva = _integer(row["rva"])
        out.append({
            "va": common.IMAGE_BASE + rva,
            "rva": rva,
            "size": _integer(row["size"]),
            "role": row["role"],
            "name": row["name"],
            "signature": row["signature"],
            "source": row["source"],
        })
    return out


def build_dossier(corpus: Corpus, row: dict[str, str], *, dump=None, data=None,
                  asm_view=None, type_table=None) -> DreamcastDossier:
    off, cb = _integer(row["offset"]), _integer(row["cb"])
    key = corpus.key(row)
    if dump is None:
        dump = dc_lines.load_symbols()
    proc = dc_lines.find_proc(dump, off)
    if proc is None:
        raise DreamcastError(f"dc {off:#x}: no S_GPROC32/S_LPROC32 record")
    proc_name, proc_cb, _raw_locals, blocks = proc
    if proc_cb != cb or proc_name != row["name"]:
        raise DreamcastError(
            f"dc {off:#x}: CSV/NB11 disagreement ({row['name']} {cb} B vs "
            f"{proc_name} {proc_cb} B)")

    if data is None:
        data = inputs.read_dreamcast_exe()
    symbols = dc_lines.symbol_map(dump)
    statements = dc_lines.line_table(dump, off, cb)
    line_shape = _source_line_shape(
        row, module_rows=dump.source_lines.get(row["module"], ()),
        previous_row=corpus.previous_by_key.get(key))
    bounds = [addr for addr, _line, _file in statements] + [off + cb]
    try:
        if asm_view is None:
            asm_view = dc_asm.build_view(row, dump, data)
    except dc_asm.AsmError as exc:
        raise DreamcastError(str(exc)) from exc
    control = dc_asm.control_events(asm_view, data)

    statement_rows: list[debug_shape.DebugStatement] = []
    for index, (addr, line, source) in enumerate(statements):
        end = bounds[index + 1]
        statement_events = [(site, event)
                            for site, event in sorted(control.items())
                            if addr <= site < end]
        calls = [(site, event["call_target_va"])
                 for site, event in statement_events
                 if "call_target_va" in event]
        branches = sum(event.get("conditional_branch", False)
                       for _site, event in statement_events)
        rendered_calls: list[debug_shape.DebugCall] = []
        for site, target in calls:
            name = symbols.get(target) if target is not None else None
            dc_target = None
            target_row = None
            if target is not None and dump.layout.base(1) <= target:
                candidate = target - dump.layout.base(1)
                hits = corpus.by_offset.get(candidate, ())
                if len(hits) == 1:
                    dc_target, target_row = candidate, hits[0]
                    # S_GPROC32 carries the human procedure name while a
                    # colliding S_PUB32 record may carry only its decoration.
                    # Prefer the typed roster identity for helper/RAII reads.
                    name = target_row["name"]
            target_size = _integer(target_row["cb"]) if target_row else None
            rendered_calls.append(debug_shape.DebugCall(
                site_address=site,
                target_address=target,
                target_function_address=dc_target,
                target_emitted_size=target_size,
                name=name,
                classification=_call_kind(name, target_size),
            ))
        statement_rows.append(debug_shape.DebugStatement(
            address=addr,
            emitted_size=end - addr,
            source_file=source,
            source_line=line,
            branch_count=branches,
            scope_opens=sum(1 for start, _size in blocks if start == addr),
            scope_closes=sum(1 for start, size in blocks
                             if start + size == addr),
            calls=tuple(rendered_calls),
        ))

    from homm3.core.nb11_types import Types
    type_table = type_table if type_table is not None else Types.from_symbols(dump)
    procedure = dump.procedures[off]
    variables = procedure.variables
    def variable(item) -> debug_shape.DebugVariable:
        return debug_shape.DebugVariable(
            name=item.name, type_name=type_table.declaration(item.type_index),
            storage=item.storage)

    depths = {procedure.record_offset: -1}
    scopes = []
    for scope in procedure.lexical_scopes:
        depth = depths.get(scope.parent, -1) + 1
        depths[scope.record_offset] = depth
        scopes.append(debug_shape.DebugScope(scope.address, scope.address + scope.size, depth))

    line_map = debug_shape.DebugLineMap(
        procedure_line=line_shape["procedure_line"],
        procedure_line_reliable=line_shape["procedure_line_reliable"],
        bodyless=line_shape["bodyless"],
        first_body_line=line_shape["first_body_line"],
        first_body_address=line_shape["first_body_address"],
        previous_body_last_line=line_shape["previous_body_last_line"],
        borrowed_boundary_line=line_shape["borrowed_boundary_line"],
        gaps=tuple(debug_shape.DebugSourceGap(
            after_line=item["after_line"],
            before_line=item["before_line"],
            first_missing_line=item["first_missing_line"],
            last_missing_line=item["last_missing_line"],
            leading=item["leading"],
        ) for item in line_shape["gaps"]),
        source_layout=line_shape["source_layout"],
    )

    shape = debug_shape.DebugFunctionShape(
        producer="CodeView NB11",
        target="Dreamcast WinCE SH4",
        address_space="Dreamcast .text offset",
        name=row["name"],
        module=row["module"],
        linkage=row["kind"],
        address=off,
        emitted_size=cb,
        source_file=row["file"],
        boundary_line=_integer(row["line"]),
        debug_start=_integer(row["debug_start"]),
        debug_end=_integer(row["debug_end"]),
        line_map=line_map,
        parameters=tuple(variable(item) for item in variables
                         if item.kind == "param"),
        locals=tuple(variable(item) for item in variables
                     if item.kind != "param"),
        scopes=tuple(scopes),
        statements=tuple(statement_rows),
    )
    bridges = tuple(_retail_bridges(corpus, key))
    claims = tuple({"va": claim.va, "path": claim.path, "line": claim.line}
                   for claim in corpus.claims_by_key.get(key, ()))
    return DreamcastDossier(
        shape=shape,
        signatures=(type_table.procedure_signature(procedure),),
        retail_bridges=bridges,
        retail_source_claims=claims,
    )


def _hex(value: int | None, width: int = 0) -> str:
    if value is None:
        return "<indirect>"
    return f"0x{value:0{width}x}" if width else f"{value:#x}"


def render_dossier(dossier: DreamcastDossier,
                   out: TextIO = sys.stdout) -> None:
    shape = dossier.shape
    print("DREAMCAST REFERENCE — ANALYSIS OUTPUT, NOT RETAIL EVIDENCE", file=out)
    print(file=out)
    print(shape.name, file=out)
    print(f"  module       {shape.module} ({shape.linkage})", file=out)
    print(f"  source       {shape.source_file}:{shape.boundary_line} (boundary row)",
          file=out)
    print(f"  dc text      {_hex(shape.address, 8)}..{_hex(shape.end_address, 8)} "
          f"({shape.emitted_size} B SH4)", file=out)
    print(f"  debug body   +{_hex(shape.debug_start)}..+{_hex(shape.debug_end)}",
          file=out)
    for signature in dossier.signatures:
        print(f"  signature    {signature}", file=out)

    print("\nRetail bridge(s) — correlation only:", file=out)
    if not dossier.retail_bridges and not dossier.retail_source_claims:
        print("  none", file=out)
    for bridge in dossier.retail_bridges:
        print(f"  VA {_hex(bridge['va'], 8)}  RVA {_hex(bridge['rva'], 8)}  "
              f"{bridge['size']} B  role={bridge['role']}", file=out)
    for claim in dossier.retail_source_claims:
        print(f"  source claim {_hex(claim['va'], 8)}  "
              f"{claim['path']}:{claim['line']}", file=out)

    for title, rows in (("Parameters", shape.parameters),
                        ("Locals", shape.locals)):
        print(f"\n{title} ({len(rows)}; CodeView lower bound):", file=out)
        if not rows:
            print("  none recorded", file=out)
        for item in rows:
            storage = item.storage or "-"
            print(f"  {storage:>9}  {item.type_name:<20}  {item.name}",
                  file=out)

    print(f"\nLexical scopes ({len(shape.scopes)}):", file=out)
    if not shape.scopes:
        print("  none recorded", file=out)
    for scope in shape.scopes:
        print(f"  {_hex(scope.start, 8)}..{_hex(scope.end, 8)}  "
              f"{scope.emitted_size} B  depth={scope.depth}", file=out)

    line_map = shape.line_map
    assert line_map is not None
    print("\nSource-line gaps (zero-emission candidates):", file=out)
    if line_map.bodyless:
        print("  minimal 4-byte SH4 body; no body-line inference", file=out)
    elif not line_map.procedure_line_reliable:
        print(f"  unavailable: boundary line {shape.boundary_line} is coherent "
              "with the preceding procedure's closing row", file=out)
    elif line_map.first_body_line is None:
        print("  first body line unavailable", file=out)
    else:
        missing = line_map.leading_gap_lines
        assert line_map.procedure_line is not None
        span = _line_span(line_map.procedure_line + 1,
                          line_map.first_body_line - 1)
        detail = f"; absent {span}" if missing else ""
        print(f"  leading: frame line {line_map.procedure_line} -> first body line "
              f"{line_map.first_body_line}: {missing} absent line(s){detail}",
              file=out)
    print(f"  {GAP_CAUTION}", file=out)
    if line_map.source_layout is not None:
        print("\n" + dc_source_layout.render(line_map.source_layout), file=out)

    print(f"\nStatements ({len(shape.statements)} line/address rows):", file=out)
    for statement in shape.statements:
        marks = " {" * statement.scope_opens + " }" * statement.scope_closes
        branch = f" br={statement.branch_count}" \
            if statement.branch_count else ""
        print(f"  {_basename(statement.source_file)}:{statement.source_line:<5} "
              f"dc {_hex(statement.address, 8)} {statement.emitted_size:>4} B"
              f"{branch}{marks}", file=out)
        for call in statement.calls:
            name = call.name or _hex(call.target_address)
            details = []
            if call.classification and call.classification != "call":
                details.append(call.classification)
            if call.target_function_address is not None:
                details.append(f"dc {_hex(call.target_function_address)}")
            if call.target_emitted_size is not None:
                details.append(f"{call.target_emitted_size} B")
            suffix = f"  [{', '.join(details)}]" if details else ""
            print(f"      -> {name}{suffix}", file=out)

    summary = shape.summary()
    print("\nSummary:", file=out)
    print(f"  source rows={summary['statement_rows']}  "
          f"branches={summary['conditional_branches']}  calls={summary['calls']}  "
          f"unique callees={summary['unique_named_callees']}", file=out)
    print(f"  ctors={summary['constructor_calls']}  dtors={summary['destructor_calls']}  "
          f"tiny-helper calls={summary['tiny_helper_calls']}", file=out)
    print("\nCaution: DC source is older and platform-specific. Promote a source fact "
          "only after retail x86 corroboration.", file=out)


def _mapped_vas(corpus: Corpus, row: dict[str, str]) -> list[int]:
    key = corpus.key(row)
    values = {common.IMAGE_BASE + _integer(item["rva"])
              for item in corpus.bridges_by_key.get(key, ())}
    values.update(claim.va for claim in corpus.claims_by_key.get(key, ()))
    return sorted(values)


def _source_key(path: str) -> str:
    return path.replace("/", "\\").lower()


def _inline_clue_rows(
        corpus: Corpus,
        row: dict[str, str],
        module_rows: Iterable[tuple[str, int, int]] | None = None,
) -> list[dict[str, Any]]:
    """Recover positive/probable inline residue from rows inside one proc.

    The linked NB11 line table is flat per compiland, but S_GPROC32 supplies
    an exact procedure extent.  A row from another source file inside that
    extent is therefore code attributed to an expanded foreign definition,
    not the out-of-line callee (whose rows live in its own extent).  A row in
    the owning file that predates the procedure boundary is the same signal
    for a helper defined earlier in the translation unit.
    """
    off, end = _integer(row["offset"]), _integer(row["offset"]) + _integer(
        row["cb"])
    if module_rows is None:
        module_rows = dc_srclines._load_srclines().get(row["module"], ())
    records = sorted({(address, line, source)
                      for source, line, address in module_rows
                      if off <= address < end})
    if not records:
        return []
    owner = _source_key(row["file"])
    boundary = _integer(row["line"])
    clues: list[dict[str, Any]] = []
    for index, (address, line, source) in enumerate(records):
        foreign = _source_key(source) != owner
        earlier = not foreign and line < boundary
        if not foreign and not earlier:
            continue
        definition = corpus.source_definition(source, line)
        definition_line = definition[0] if definition else None
        definitions = definition[1] if definition else ()
        # Foreign-file attribution is intrinsically positive.  A same-source
        # back-jump is equally positive when the roster names a different
        # earlier procedure; otherwise retain it as a probable clue.
        positive = foreign or bool(
            definition and row["name"] not in definitions
            and definition_line is not None and definition_line < boundary)
        next_address = records[index + 1][0] if index + 1 < len(records) else end
        clues.append({
            "line_program_index": index,
            "kind": "foreign-source" if foreign else "earlier-source-function",
            "confidence": "positive" if positive else "probable",
            "address": address,
            "emitted_size": max(0, next_address - address),
            "source": source,
            "line": line,
            "definition_line": definition_line,
            "definitions": list(definitions),
        })
    return clues


def _enrich_inline_clues(clues: list[dict[str, Any]],
                         dossier: DreamcastDossier) -> list[dict[str, Any]]:
    by_location: dict[tuple[int, str, int], list[debug_shape.DebugStatement]] = \
        defaultdict(list)
    for statement in dossier.shape.statements:
        by_location[(statement.address, _source_key(statement.source_file),
                     statement.source_line)].append(statement)
    out = []
    for clue in clues:
        enriched = dict(clue)
        key = (clue["address"], _source_key(clue["source"]), clue["line"])
        matches = by_location.get(key, ())
        statement = matches[0] if matches else None
        if statement is not None:
            enriched.update({
                "branch_count": statement.branch_count,
                "scope_opens": statement.scope_opens,
                "scope_closes": statement.scope_closes,
                "calls": [call.name or _hex(call.target_address)
                          for call in statement.calls],
            })
        out.append(enriched)
    return out


def _inline_clue_groups(clues: list[dict[str, Any]]) -> list[dict[str, Any]]:
    groups: list[dict[str, Any]] = []
    previous_index = None
    previous_key = None
    for clue in clues:
        key = (clue["kind"], clue["confidence"], _source_key(clue["source"]),
               clue["definition_line"], tuple(clue["definitions"]))
        adjacent = previous_index is not None \
            and clue["line_program_index"] == previous_index + 1
        if not groups or not adjacent or key != previous_key:
            groups.append({
                "kind": clue["kind"], "confidence": clue["confidence"],
                "source": clue["source"],
                "definition_line": clue["definition_line"],
                "definitions": clue["definitions"], "statements": [],
            })
        groups[-1]["statements"].append(clue)
        previous_index, previous_key = clue["line_program_index"], key
    for group in groups:
        statements = group["statements"]
        group.update({
            "address": statements[0]["address"],
            "end_address": max(item["address"] + item["emitted_size"]
                               for item in statements),
            "emitted_size": sum(item["emitted_size"] for item in statements),
            "statement_rows": len(statements),
            "source_lines": [item["line"] for item in statements],
            "branch_count": sum(item.get("branch_count", 0)
                                for item in statements),
            "scope_opens": sum(item.get("scope_opens", 0)
                               for item in statements),
            "scope_closes": sum(item.get("scope_closes", 0)
                                for item in statements),
            "calls": [call for item in statements
                      for call in item.get("calls", [])],
        })
    return groups


def _inline_clue_payload(corpus: Corpus, row: dict[str, str], *,
                         detailed: bool = False) -> dict[str, Any]:
    clues = _inline_clue_rows(corpus, row)
    if detailed and clues:
        clues = _enrich_inline_clues(clues, build_dossier(corpus, row))
    groups = _inline_clue_groups(clues)
    return {
        "name": row["name"], "module": row["module"],
        "dc_offset": _integer(row["offset"]), "dc_size": _integer(row["cb"]),
        "source": row["file"], "boundary_line": _integer(row["line"]),
        "retail_vas": _mapped_vas(corpus, row),
        "foreign_source_rows": sum(item["kind"] == "foreign-source"
                                   for item in clues),
        "earlier_source_rows": sum(item["kind"] == "earlier-source-function"
                                   for item in clues),
        "groups": groups,
    }


def _short_definitions(group: dict[str, Any], limit: int = 3) -> str:
    names = group["definitions"]
    if not names:
        return "unresolved source definition"
    shown = ", ".join(names[:limit])
    if len(names) > limit:
        shown += f" (+{len(names) - limit} overload/instantiation(s))"
    return shown


def _render_inline_clues(payload: dict[str, Any], *, selected: bool,
                         out: TextIO = sys.stdout) -> None:
    print("DREAMCAST INLINE CLUES — ANALYSIS OUTPUT, NOT RETAIL EVIDENCE",
          file=out)
    print(INLINE_CAUTION, file=out)
    print("QFE 8511 /O1 controls: explicit/implicit inline leaves, branches, "
          "nested helpers and a helper with a surviving local retain inlinee "
          "line/scope records; the probed plain static helper and inline loop "
          "remained calls.", file=out)
    summary = payload["summary"]
    shown = f", showing {summary['shown']}" \
        if summary["shown"] != summary["functions"] else ""
    print(f"\n{summary['functions']} function(s){shown}: "
          f"foreign-file={summary['foreign_source_functions']}, "
          f"earlier-same-file={summary['earlier_source_functions']}", file=out)
    if not payload["functions"]:
        print("no inline line-table residue found", file=out)
        return
    for function in payload["functions"]:
        retail = ",".join(_hex(va, 8) for va in function["retail_vas"]) or "-"
        print(f"\n{function['module']}:{_hex(function['dc_offset'])}  "
              f"{function['dc_size']} B  retail={retail}", file=out)
        print(f"  {function['name']}  "
              f"({_basename(function['source'])}:{function['boundary_line']})",
              file=out)
        if not selected:
            helpers = []
            for group in function["groups"]:
                label = (group["definitions"][0] if group["definitions"]
                         else _basename(group["source"]))
                if label not in helpers:
                    helpers.append(label)
            shown_helpers = ", ".join(helpers[:8])
            if len(helpers) > 8:
                shown_helpers += f" (+{len(helpers) - 8} more)"
            print(f"  inline rows: foreign={function['foreign_source_rows']} "
                  f"earlier-same-file={function['earlier_source_rows']}; "
                  f"helpers={shown_helpers}", file=out)
            continue
        for group in function["groups"]:
            definition_line = group["definition_line"]
            location = _basename(group["source"])
            if definition_line is not None:
                location += f":{definition_line}"
            lines = ",".join(str(line) for line in group["source_lines"][:12])
            if len(group["source_lines"]) > 12:
                lines += f",...(+{len(group['source_lines']) - 12})"
            print(f"  [{group['confidence']} {group['kind']}] "
                  f"{_short_definitions(group)}", file=out)
            print(f"    {location}; rows={group['statement_rows']} "
                  f"lines={lines}; dc {_hex(group['address'])}.."
                  f"{_hex(group['end_address'])}; {group['emitted_size']} B",
                  file=out)
            if selected:
                details = []
                if group["branch_count"]:
                    details.append(f"branches={group['branch_count']}")
                if group["scope_opens"] or group["scope_closes"]:
                    details.append(
                        f"scopes=+{group['scope_opens']}/-{group['scope_closes']}")
                if group["calls"]:
                    details.append("calls=" + ", ".join(group["calls"]))
                if details:
                    print("    " + "  ".join(details), file=out)
                for statement in group["statements"]:
                    marks = " {" * statement.get("scope_opens", 0) \
                        + " }" * statement.get("scope_closes", 0)
                    branch = f" br={statement.get('branch_count', 0)}" \
                        if statement.get("branch_count", 0) else ""
                    print(f"      {statement['line']:>5}  "
                          f"dc {_hex(statement['address'], 8)}  "
                          f"{statement['emitted_size']:>4} B{branch}{marks}",
                          file=out)
                    for call in statement.get("calls", []):
                        print(f"             -> {call}", file=out)


def _line_span(first: int, last: int) -> str:
    if first == last:
        return str(first)
    return f"{first}..{last}"


def _source_line_shape(
        row: dict[str, str],
        module_rows: Iterable[tuple[str, int, int]] | None = None,
        previous_row: dict[str, str] | None = None,
) -> dict[str, Any]:
    """Recover source-line holes using the same frame/body idea as Vostok.

    The first CodeView line at the procedure boundary is the procedure-frame
    row.  The next lexical source line represented inside the procedure is the
    first body row.  Missing integers between the two are source lines for which
    the optimized compiland emitted no line-program row.

    This is deliberately source-only evidence.  It cannot distinguish an empty
    line, comment, declaration, brace, preprocessor line, or folded statement.
    A four-byte SH4 body is just ``rts; nop`` and is treated as body-less rather
    than turning its closing-frame line into a giant false leading gap.
    """
    off, cb = _integer(row["offset"]), _integer(row["cb"])
    boundary_line = _integer(row["line"]) if row.get("line") else None
    if module_rows is None:
        module_rows = dc_srclines._load_srclines().get(row["module"], ())
    module_rows = list(module_rows)
    source = _source_key(row["file"])
    records = [(line, addr) for filename, line, addr in module_rows
               if source == _source_key(filename) and off <= addr < off + cb]
    records.sort(key=lambda item: item[1])

    # Preserve distinct (line,address) rows: two rows on one source line can be
    # the frame and a one-line body, while exact duplicate dump rows add nothing.
    seen: set[tuple[int, int]] = set()
    unique_records = []
    for item in records:
        if item not in seen:
            seen.add(item)
            unique_records.append(item)
    records = unique_records
    if boundary_line is None and records:
        boundary_line = records[0][0]

    line_counts = Counter(line for line, _addr in records)
    lexical_lines = sorted({line for line, _addr in records
                            if boundary_line is None or line >= boundary_line})
    bodyless = cb == 4
    first_body_line: int | None = None
    first_body_address: int | None = None
    if not bodyless and boundary_line is not None:
        if line_counts[boundary_line] > 1:
            first_body_line = boundary_line
        else:
            first_body_line = next(
                (line for line in lexical_lines if line > boundary_line), None)
        if first_body_line is not None:
            first_body_address = next(
                (addr for line, addr in records if line == first_body_line), None)

    previous_last_line = None
    boundary_borrowed = False
    previous_end = None
    if previous_row is not None:
        previous_end = (_integer(previous_row["offset"])
                        + _integer(previous_row["cb"]))
    if (previous_row is not None and boundary_line is not None
            and first_body_line is not None and first_body_line > boundary_line
            and line_counts[boundary_line] == 1
            # SH4 procedures are four-byte aligned, so the preceding closing
            # row can land after its two-byte pad at the next aligned entry.
            and previous_end is not None and 0 <= off - previous_end <= 2):
        previous_off = _integer(previous_row["offset"])
        previous_lines = [line for filename, line, addr in module_rows
                          if source == _source_key(filename)
                          and previous_off <= addr < previous_end]
        if previous_lines:
            previous_last_line = max(previous_lines)
            distance_to_previous = abs(boundary_line - previous_last_line)
            distance_to_body = first_body_line - boundary_line
            boundary_borrowed = distance_to_previous < distance_to_body

    procedure_line = None if boundary_borrowed else boundary_line
    if boundary_borrowed:
        lexical_lines = [line for line in lexical_lines if line > boundary_line]

    gaps = []
    for before, after in zip(lexical_lines, lexical_lines[1:]):
        missing = after - before - 1
        if missing > 0:
            gaps.append({
                "after_line": before,
                "before_line": after,
                "missing_lines": missing,
                "first_missing_line": before + 1,
                "last_missing_line": after - 1,
                "leading": procedure_line is not None and before == procedure_line,
            })

    leading_gap = None
    if procedure_line is not None and first_body_line is not None:
        leading_gap = max(0, first_body_line - procedure_line - 1)
    return {
        "source": row["file"],
        "boundary_line": boundary_line,
        "procedure_line": procedure_line,
        "procedure_line_reliable": procedure_line is not None,
        "borrowed_boundary_line": boundary_borrowed,
        "previous_body_last_line": previous_last_line,
        "procedure_address": off,
        "first_body_line": first_body_line,
        "first_body_address": first_body_address,
        "leading_gap_lines": leading_gap,
        "bodyless": bodyless,
        "gaps": gaps,
        "source_layout": dc_source_layout.recover(
            [(filename, line, addr) for filename, line, addr in module_rows
             if off <= addr < off + cb],
            source=row["file"], boundary_line=boundary_line,
            boundary_reliable=procedure_line is not None, bodyless=bodyless),
        "caution": GAP_CAUTION,
    }


def _gap_payload(corpus: Corpus, row: dict[str, str], *, module_rows=None) -> dict[str, Any]:
    shape = _source_line_shape(
        row, module_rows=module_rows,
        previous_row=corpus.previous_by_key.get(corpus.key(row)))
    return {
        "name": row["name"],
        "module": row["module"],
        "dc_offset": _integer(row["offset"]),
        "dc_size": _integer(row["cb"]),
        "retail_vas": _mapped_vas(corpus, row),
        **shape,
    }


def _line_payloads(corpus: Corpus, rows: list[dict[str, str]]) -> list[dict[str, Any]]:
    """Avoid scanning an entire compiland for each corpus function."""
    module_rows = dc_srclines._load_srclines()
    indexes = {module: dc_source_layout.LineIndex(module_rows.get(module, ()))
               for module in {row["module"] for row in rows}}
    payloads = []
    for row in rows:
        off = _integer(row["offset"])
        previous = corpus.previous_by_key.get(corpus.key(row))
        start = _integer(previous["offset"]) if previous else off
        records = indexes[row["module"]].window(start, off + _integer(row["cb"]))
        payloads.append(_gap_payload(corpus, row, module_rows=records))
    return payloads


def _render_gaps(rows: list[dict[str, Any]], *, selected: bool,
                 out: TextIO = sys.stdout) -> None:
    print("DREAMCAST LEADING SOURCE-LINE GAPS — ANALYSIS OUTPUT, NOT RETAIL EVIDENCE",
          file=out)
    print(GAP_CAUTION, file=out)
    if not rows:
        print("no qualifying leading gaps", file=out)
        return
    for row in rows:
        gap = row["leading_gap_lines"]
        gap_text = "unavailable" if gap is None else str(gap)
        retail = ",".join(_hex(va, 8) for va in row["retail_vas"]) or "-"
        print(f"\n{gap_text:>11} absent  {row['module']}:{_hex(row['dc_offset'])}  "
              f"retail={retail}", file=out)
        print(f"  {row['name']}", file=out)
        if row["bodyless"]:
            print(f"  {_basename(row['source'])}:{row['boundary_line']}  "
                  "minimal 4-byte SH4 body", file=out)
        elif not row["procedure_line_reliable"]:
            print(f"  {_basename(row['source'])}: boundary {row['boundary_line']} "
                  f"borrowed from preceding body ending near "
                  f"{row['previous_body_last_line']}; leading gap unavailable",
                  file=out)
        elif row["first_body_line"] is None:
            print(f"  {_basename(row['source'])}:{row['boundary_line']}  "
                  "first body line unavailable", file=out)
        else:
            first = row["procedure_line"] + 1
            last = row["first_body_line"] - 1
            span = f"; absent {_line_span(first, last)}" if gap else ""
            print(f"  {_basename(row['source'])}: frame {row['procedure_line']} -> "
                  f"body {row['first_body_line']}{span}", file=out)
        if selected and row["gaps"]:
            print("  all source-line gaps:", file=out)
            for item in row["gaps"]:
                tag = " leading" if item["leading"] else ""
                span = _line_span(item["first_missing_line"],
                                  item["last_missing_line"])
                print(f"    {span} ({item['missing_lines']} line(s)){tag}", file=out)


def _find_payload(corpus: Corpus, rows: list[dict[str, str]]) -> list[dict[str, Any]]:
    return [{
        "name": row["name"], "module": row["module"],
        "dc_offset": _integer(row["offset"]), "dc_size": _integer(row["cb"]),
        "source": row["file"], "line": _integer(row["line"]),
        "retail_vas": _mapped_vas(corpus, row),
    } for row in rows]


def _render_find(rows: list[dict[str, Any]], out: TextIO = sys.stdout) -> None:
    print("Dreamcast CodeView corpus — analysis output, not retail evidence",
          file=out)
    if not rows:
        print("no Dreamcast procedure names matched", file=out)
        return
    for row in rows:
        retail = ",".join(_hex(va, 8) for va in row["retail_vas"]) or "-"
        print(f"{_hex(row['dc_offset'], 8)} {row['dc_size']:>6} B  "
              f"{row['module']:<30} retail={retail}", file=out)
        print(f"  {row['name']}  ({_basename(row['source'])}:{row['line']})", file=out)


def _stats(corpus: Corpus) -> dict[str, Any]:
    sizes = [_integer(row["cb"]) for row in corpus.functions]
    keys_with_bridge = set(corpus.bridges_by_key)
    keys_with_claim = set(corpus.claims_by_key)
    return {
        "authority": AUTHORITY,
        "functions": len(corpus.functions),
        "modules": len({row["module"] for row in corpus.functions}),
        "parameters": sum(row["kind"] == "param" for row in corpus.variables),
        "locals": sum(row["kind"] != "param" for row in corpus.variables),
        "functions_with_recorded_locals": len({(row["module"], row["proc"])
                                               for row in corpus.variables
                                               if row["kind"] != "param"}),
        "retail_bridge_rows": len(corpus.bridges),
        "functions_with_retail_bridge": len(keys_with_bridge),
        "functions_with_source_claim": len(keys_with_claim),
        "four_byte_functions": sum(size == 4 for size in sizes),
        "bridge_roles": dict(sorted(Counter(row["role"]
                                            for row in corpus.bridges).items())),
    }


def _render_stats(stats: dict[str, Any], out: TextIO = sys.stdout) -> None:
    print(stats["authority"], file=out)
    print(f"  functions                    {stats['functions']}", file=out)
    print(f"  modules                      {stats['modules']}", file=out)
    print(f"  parameters                   {stats['parameters']}", file=out)
    print(f"  locals                       {stats['locals']}", file=out)
    print(f"  functions with locals        {stats['functions_with_recorded_locals']}",
          file=out)
    print(f"  four-byte functions          {stats['four_byte_functions']}", file=out)
    print(f"  retail bridge rows           {stats['retail_bridge_rows']}", file=out)
    print(f"  functions with bridge        {stats['functions_with_retail_bridge']}",
          file=out)
    print(f"  functions with source claim  {stats['functions_with_source_claim']}",
          file=out)
    print("  bridge roles                 " + ", ".join(
        f"{name}={count}" for name, count in stats["bridge_roles"].items()), file=out)


def _build_parser() -> argparse.ArgumentParser:
    ap = argparse.ArgumentParser(
        prog="homm3 dreamcast", description=__doc__,
        formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="command", required=True)

    for command, help_text in (("show", "joined source-shape dossier"),
                               ("lines", "DC source-line spans, gaps and numbered outlines")):
        view = sub.add_parser(command, help=help_text)
        view.add_argument("selectors", nargs="*", metavar="SELECTOR",
                          help="retail VA/RVA, dc:OFF, module:OFF, or name; repeatable")
        scope = view.add_mutually_exclusive_group()
        scope.add_argument("--module", action="append", dest="modules", metavar="MODULE",
                           help="module[.obj]; repeatable, filters selectors if supplied")
        scope.add_argument("--all", action="store_true", help="explicitly select the full corpus")
        view.add_argument("--json", action="store_true", help="machine-readable output")

    asm = sub.add_parser("asm", help="breakpoint-labelled SH4 assembly / CFG")
    asm.add_argument("selectors", nargs="+", metavar="SELECTOR",
                     help="retail VA/RVA, dc:OFF, module:OFF, or name; repeatable")
    asm.add_argument("--blocks", action="store_true",
                     help="show inferred CFG predecessor/successor headers")
    asm.add_argument("--no-breakpoints", action="store_true",
                     help="suppress CodeView source-line labels")
    asm.add_argument("--json", action="store_true", help="machine-readable output")
    asm.add_argument("--range", metavar="START:END",
                     help="end-exclusive SH4 function-local offset range")
    asm.add_argument("--inline-clues", action="store_true",
                     help="append the function's positive inline evidence")

    find = sub.add_parser("find", help="search Dreamcast procedure names")
    find.add_argument("text", help="case-insensitive name substring")
    find.add_argument("--module", help="restrict to one module[.obj]")
    find.add_argument("--limit", type=int, default=50,
                      help="maximum rows (default 50; 0 = all)")
    find.add_argument("--json", action="store_true", help="machine-readable output")

    gaps = sub.add_parser("gaps", help="Vostok-style leading source-line gaps")
    gaps.add_argument("selector", nargs="?",
                      help="optional retail VA/RVA, dc:OFF, module:OFF, or name")
    gap_filter = gaps.add_mutually_exclusive_group()
    gap_filter.add_argument(
        "--minimum", type=int, default=1,
        help="minimum absent leading lines in corpus mode (default 1)")
    gap_filter.add_argument(
        "--exact", type=int,
        help="require exactly N absent leading lines in corpus mode")
    gaps.add_argument("--retail-only", action="store_true",
                      help="only procedures carrying a retail bridge or claim")
    gaps.add_argument("--limit", type=int, default=50,
                      help="maximum corpus rows (default 50; 0 = all)")
    gaps.add_argument("--json", action="store_true", help="machine-readable output")

    inline_clues = sub.add_parser(
        "inline-clues", help="positive source-line residue of SH inline expansion")
    inline_clues.add_argument(
        "selectors", nargs="*", metavar="SELECTOR",
        help="optional retail VA/RVA, dc:OFF, module:OFF, or name; repeatable")
    inline_clues.add_argument("--module", help="restrict corpus mode to module[.obj]")
    inline_clues.add_argument("--limit", type=int, default=50,
                              help="maximum corpus rows (default 50; 0 = all)")
    inline_clues.add_argument("--json", action="store_true",
                              help="machine-readable output")

    stats = sub.add_parser("stats", help="corpus and retail-bridge coverage")
    stats.add_argument("--json", action="store_true", help="machine-readable output")
    audit = sub.add_parser(
        "audit", help="review typed source facts against authored C++",
        epilog="exit status: 0 no findings or gaps; 1 review findings; "
               "2 input error or stale suppressions; 3 coverage gaps only; "
               "4 review findings and coverage gaps. 0 does not certify "
               "source recovery.")
    audit.add_argument("selectors", nargs="*", help="retail/DC selectors, as for show")
    audit.add_argument("--module", help="review source-claimed functions in one module[.obj]")
    audit.add_argument("--all", action="store_true", help="review all source-claimed Dreamcast counterparts")
    audit.add_argument("--json", action="store_true", help="machine-readable review and coverage")
    suppression_group = audit.add_mutually_exclusive_group()
    suppression_group.add_argument(
        "--suppressions", type=Path,
        default=common.HOMM3_DIR / "config/source/dreamcast-audit-suppressions.tsv",
        help="reviewed finding suppressions TSV (default config/source/dreamcast-audit-suppressions.tsv)")
    suppression_group.add_argument(
        "--no-suppressions", action="store_const", dest="suppressions", const=None,
        help="show the raw audit without reviewed suppressions")
    from homm3.analysis import dc_diff_locals
    dc_diff_locals.add_parser(sub)
    from homm3.analysis import dc_compare_calls
    dc_compare_calls.add_parser(sub)
    from homm3.analysis import dc_compare_structure
    dc_compare_structure.add_parser(sub)
    from homm3.analysis import dc_records
    dc_records.add_parser(sub)
    from homm3.analysis import dc_includes
    dc_includes.add_parser(sub)
    from homm3.analysis import dc_layout
    dc_layout.add_parser(sub)
    from homm3.analysis import dc_statics
    dc_statics.add_parser(sub)
    structure = sub.add_parser("structure", help="export annotated C++ stubs and debug records")
    structure.add_argument("--module", action="append", dest="modules", metavar="MODULE",
                           help="module[.obj] to export; repeatable (default all)")
    structure.add_argument("--output", type=Path,
                           default=common.HOMM3_DIR / "build/dreamcast/structure",
                           help="generated tree directory (default build/dreamcast/structure)")
    structure.add_argument("--asm", action="store_true", help="include decoded SH4 instructions")
    return ap


# One process may answer several commands over the same source tree
# (`homm3 evidence`); `shared_corpus()` lets those dispatches reuse one index.
_shared_corpus: "Corpus | None" = None


@contextlib.contextmanager
def shared_corpus():
    """Reuse one Corpus across in-process dispatches; sources must not change."""
    global _shared_corpus
    previous = _shared_corpus
    try:
        _shared_corpus = previous or Corpus()
    except (DreamcastError, inputs.InputError, OSError, ValueError):
        pass  # each dispatch reports the same failure in its own output
    try:
        yield _shared_corpus
    finally:
        _shared_corpus = previous


def _log(rc: int, argv: list[str], **metadata) -> None:
    from homm3.core import usage
    usage.append(LOG, shlex.join(["homm3", "dreamcast", *argv]), rc, **metadata)


def _matches(corpus: Corpus, selector: str) -> list[dict[str, str]]:
    """The rows `show`/`asm` render: one, or every procedure one identity
    names, capped so an accidental wide selector still gets a listing."""
    rows = corpus.resolve_all(selector)
    if len(rows) > MAX_RENDERED_MATCHES:
        return [corpus._one(selector, rows)]  # raises the listing
    return rows


def _batch_matches(corpus: Corpus, args) -> list[dict[str, str]]:
    """Resolve explicit selections without silently truncating a module/corpus."""
    if not args.selectors and not args.modules and not args.all:
        raise DreamcastError("supply a SELECTOR, --module MODULE, or --all")
    if args.selectors and args.all:
        raise DreamcastError("--all cannot be combined with selectors")
    rows = ([row for selector in args.selectors for row in _matches(corpus, selector)]
            if args.selectors else corpus.functions)
    if args.modules:
        modules = {name.lower().removesuffix(".obj") for name in args.modules}
        known = {row["module"].lower().removesuffix(".obj") for row in corpus.functions}
        if modules - known:
            raise NoMatch("unknown module(s): " + ", ".join(sorted(modules - known)))
        rows = [row for row in rows if row["module"].lower().removesuffix(".obj") in modules]
    unique = {corpus.key(row): row for row in rows}
    if not unique:
        raise NoMatch("no functions in the requested selection")
    return list(unique.values())


def _match_banner(index: int, rows: list[dict[str, str]]) -> None:
    if len(rows) > 1:
        row = rows[index]
        print(f"==== match {index + 1} of {len(rows)}: {row['module']}:"
              f"{row['offset']} {row['name']} ====")


COMMANDS = ("show", "lines", "asm", "find", "gaps", "inline-clues", "stats", "structure",
            "audit", "diff-locals", "compare-calls", "compare-structure", "records", "includes", "layout", "statics")

# Wrong-namespace guesses the usage log recorded under `homm3 dreamcast`,
# each with its real home.
ELSEWHERE = {
    "init": "homm3 init", "build": "homm3 build", "status": "homm3 status",
    "clean": "homm3 distclean (`homm3 clean` exports the clean source tree)",
    "distclean": "homm3 distclean", "verify": "homm3 build (the gates run there)",
    "type": "homm3 dreamcast show SELECTOR (parameters and locals carry "
            "their types)",
    "raw": "homm3 dreamcast asm SELECTOR --no-breakpoints",
    "disasm": "homm3 dreamcast asm", "diff": "homm3 sema diff",
    "xref": "homm3 sema xref", "rva": "homm3 sema rva",
}


def _redirect(argv: list[str]) -> None:
    if not argv or argv[0].startswith("-") or argv[0] in COMMANDS:
        return
    hint = ELSEWHERE.get(argv[0])
    raise DreamcastError(
        f"'{argv[0]}' is not a homm3 dreamcast command ({', '.join(COMMANDS)})"
        + (f" - you want `{hint}`" if hint else ""))


def _dispatch(argv: list[str]) -> int:
    argv = list(sys.argv[1:] if argv is None else argv)
    parser = _build_parser()
    rc = 0
    try:
        _redirect(argv)
        args = parser.parse_args(argv)
        corpus = _shared_corpus or Corpus()
        if args.command == "audit":
            from homm3.analysis import source_facts
            if sum((bool(args.selectors), bool(args.module), args.all)) != 1:
                raise DreamcastError("audit needs selectors, --module, or --all (exactly one)")
            if args.selectors:
                rows = [row for selector in args.selectors for row in _matches(corpus, selector)]
            else:
                module = args.module.removesuffix(".obj") + ".obj" if args.module else None
                rows = [row for key, row in corpus.by_key.items()
                        if (corpus.claims_by_key.get(key) or corpus.dc_only_by_key.get(key))
                        and (module is None or key[0] == module)]
            rows = list({corpus.key(row): row for row in rows}.values())
            if not rows:
                raise NoMatch("audit selection has no source-claimed Dreamcast functions")
            try:
                rc = source_facts.run(corpus, rows, as_json=args.json,
                                      suppression_path=args.suppressions)
            except source_facts.SuppressionError as exc:
                raise DreamcastError(str(exc)) from exc
        elif args.command == "statics":
            from homm3.analysis import dc_statics
            rc = dc_statics.run(corpus, args)
        elif args.command == "layout":
            from homm3.analysis import dc_layout
            rc = dc_layout.run(args)
        elif args.command == "includes":
            from homm3.analysis import dc_includes
            rc = dc_includes.run(args)
        elif args.command == "records":
            from homm3.analysis import dc_records
            rc = dc_records.run(args)
        elif args.command == "diff-locals":
            from homm3.analysis import dc_diff_locals
            rc = dc_diff_locals.run(corpus, args)
        elif args.command == "compare-structure":
            from homm3.analysis import dc_compare_structure
            try:
                rc = dc_compare_structure.run(corpus, args)
            except (OSError, dc_asm.AsmError) as exc:
                raise DreamcastError(str(exc)) from exc
        elif args.command == "compare-calls":
            from homm3.analysis import dc_compare_calls
            if args.limit < 0:
                raise DreamcastError("--limit must be >= 0")
            rc = dc_compare_calls.run(corpus, args)
        elif args.command == "structure":
            from homm3.analysis import dc_structure
            try:
                index = dc_structure.export(corpus, modules=args.modules,
                                            output=args.output, assembly=args.asm)
            except (OSError, dc_asm.AsmError) as exc:
                raise DreamcastError(str(exc)) from exc
            summary = index["summary"]
            print(f"[homm3 dreamcast] structure: {summary['functions']} functions, "
                  f"{summary['scopes']} scopes, {summary['locals']} locals, "
                  f"{summary['inline_functions']} functions with inline clues")
            print(f"[homm3 dreamcast] {args.output.resolve() / 'README.md'}")
        elif args.command == "lines":
            rows = _batch_matches(corpus, args)
            payloads = _line_payloads(corpus, rows)
            if args.json:
                json.dump({"schema": "homm3.dreamcast-lines.v1",
                           "authority": AUTHORITY, "functions": payloads},
                          sys.stdout, indent=2, sort_keys=True)
                print()
            else:
                print(AUTHORITY)
                for payload in payloads:
                    print(f"\n{payload['module']}:dc:0x{payload['dc_offset']:08x} {payload['name']}")
                    print(dc_source_layout.render(payload["source_layout"], rows=True))
        elif args.command == "show":
            rows = _batch_matches(corpus, args)
            dump = dc_lines.load_symbols()
            data = inputs.read_dreamcast_exe()
            from homm3.core.nb11_types import Types
            types = Types.from_symbols(dump)
            dossiers = [build_dossier(corpus, row, dump=dump, data=data, type_table=types)
                        for row in rows]
            if args.json:
                payload = (dossiers[0].to_dict() if len(dossiers) == 1 else
                           {"authority": AUTHORITY, "selector": " ".join(args.selectors),
                            "matches": [d.to_dict() for d in dossiers]})
                json.dump(payload, sys.stdout, indent=2, sort_keys=True)
                print()
            else:
                for index, (row, dossier) in enumerate(zip(rows, dossiers)):
                    _match_banner(index, rows)
                    render_dossier(dossier)
        elif args.command == "asm":
            rows = list({corpus.key(row): row for selector in args.selectors
                         for row in _matches(corpus, selector)}.values())
            dump = dc_lines.load_symbols()
            data = inputs.read_dreamcast_exe()
            views = []
            for row in rows:
                try:
                    view = dc_asm.build_view(row, dump, data)
                    if args.range:
                        events = dc_asm.control_events(view, data)
                        for block in view["blocks"]:
                            for ins in block["instructions"]:
                                ins.update(events.get(ins["address"], {}))
                        view = dc_asm.slice_view(view, args.range)
                    if args.inline_clues:
                        view["inline_clues"] = _inline_clue_payload(corpus, row, detailed=True)
                        view["inline_clues_scope"] = "whole function"
                    views.append(view)
                except dc_asm.AsmError as exc:
                    raise DreamcastError(str(exc)) from exc
            if args.json:
                payload = (views[0] if len(views) == 1 else
                           {"authority": AUTHORITY, "selector": " ".join(args.selectors),
                            "matches": views})
                json.dump(payload, sys.stdout, indent=2, sort_keys=True)
                print()
            else:
                for index, view in enumerate(views):
                    _match_banner(index, rows)
                    dc_asm.render(view, data, dc_lines.symbol_map(dump),
                                  blocks=args.blocks,
                                  breakpoints=not args.no_breakpoints,
                                  out=sys.stdout)
                    if args.inline_clues:
                        clue = view["inline_clues"]
                        found = bool(clue["groups"])
                        _render_inline_clues({
                            "summary": {"functions": int(found), "shown": int(found),
                                        "foreign_source_functions": int(clue["foreign_source_rows"] > 0),
                                        "earlier_source_functions": int(clue["earlier_source_rows"] > 0)},
                            "functions": [clue] if found else [],
                        }, selected=True, out=sys.stdout)
        elif args.command == "find":
            rows = corpus.find(args.text, args.module)
            if args.limit < 0:
                raise DreamcastError("--limit must be >= 0")
            if not rows:
                rc = 1  # answered: nothing is named like that
            if args.limit:
                rows = rows[:args.limit]
            payload = _find_payload(corpus, rows)
            if args.json:
                json.dump({"authority": AUTHORITY, "matches": payload},
                          sys.stdout, indent=2, sort_keys=True)
                print()
            else:
                _render_find(payload)
        elif args.command == "gaps":
            if args.minimum < 0:
                raise DreamcastError("--minimum must be >= 0")
            if args.exact is not None and args.exact < 0:
                raise DreamcastError("--exact must be >= 0")
            if args.limit < 0:
                raise DreamcastError("--limit must be >= 0")
            if args.selector:
                rows = [_gap_payload(corpus, corpus.resolve(args.selector))]
            else:
                rows = [_gap_payload(corpus, row) for row in corpus.functions]
                rows = [row for row in rows
                        if row["leading_gap_lines"] is not None
                        and ((args.exact is not None
                              and row["leading_gap_lines"] == args.exact)
                             or (args.exact is None
                                 and row["leading_gap_lines"] >= args.minimum))
                        and (not args.retail_only or row["retail_vas"])]
                rows.sort(key=lambda row: (-row["leading_gap_lines"],
                                           row["module"], row["dc_offset"]))
                if args.limit:
                    rows = rows[:args.limit]
            payload = {
                "authority": AUTHORITY,
                "caution": GAP_CAUTION,
                "selected": bool(args.selector),
                "candidates": rows,
            }
            if args.json:
                json.dump(payload, sys.stdout, indent=2, sort_keys=True)
                print()
            else:
                _render_gaps(rows, selected=bool(args.selector))
        elif args.command == "inline-clues":
            if args.limit < 0:
                raise DreamcastError("--limit must be >= 0")
            if args.selectors:
                selected_rows = {}
                for selector in args.selectors:
                    row = corpus.resolve(selector)
                    selected_rows.setdefault(corpus.key(row), row)
                functions = [_inline_clue_payload(corpus, row, detailed=True)
                             for row in selected_rows.values()]
                functions = [row for row in functions if row["groups"]]
            else:
                module = args.module
                if module and not module.endswith(".obj"):
                    module += ".obj"
                candidates = [row for row in corpus.functions
                              if module is None or row["module"] == module]
                functions = [_inline_clue_payload(corpus, row)
                             for row in candidates]
                functions = [row for row in functions if row["groups"]]
                functions.sort(key=lambda row: (
                    -(row["foreign_source_rows"] + row["earlier_source_rows"]),
                    row["module"], row["dc_offset"]))
            total = len(functions)
            summary = {
                "functions": total,
                "foreign_source_functions": sum(
                    row["foreign_source_rows"] > 0 for row in functions),
                "earlier_source_functions": sum(
                    row["earlier_source_rows"] > 0 for row in functions),
                "foreign_source_rows": sum(
                    row["foreign_source_rows"] for row in functions),
                "earlier_source_rows": sum(
                    row["earlier_source_rows"] for row in functions),
            }
            if not args.selectors and args.limit:
                functions = functions[:args.limit]
            summary["shown"] = len(functions)
            payload = {
                "authority": AUTHORITY,
                "caution": INLINE_CAUTION,
                "selected": bool(args.selectors),
                "summary": summary,
                "functions": functions,
            }
            if args.json:
                json.dump(payload, sys.stdout, indent=2, sort_keys=True)
                print()
            else:
                _render_inline_clues(payload, selected=bool(args.selectors))
        else:
            payload = _stats(corpus)
            if args.json:
                json.dump(payload, sys.stdout, indent=2, sort_keys=True)
                print()
            else:
                _render_stats(payload)
    except NoMatch as exc:
        print(f"[homm3 dreamcast] no match: {exc}", file=sys.stderr)
        rc = 1
    except (DreamcastError, inputs.InputError) as exc:
        print(f"[homm3 dreamcast] ERROR: {exc}", file=sys.stderr)
        rc = 2
    return rc


def main(argv: list[str] | None = None) -> int:
    from homm3.core.usage import run_logged
    argv = list(sys.argv[1:] if argv is None else argv)
    # Audit coverage gaps (3, 4) are answers, not failed commands.
    return run_logged(_dispatch, argv, lambda rc, **meta: _log(rc, argv, **meta),
                      difference_codes=(3, 4))


if __name__ == "__main__":
    sys.exit(main())

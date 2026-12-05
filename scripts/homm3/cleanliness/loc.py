"""Dreamcast source-line claims (`homm3 loc`).

Every claim block with a `DC_ADDRESS(offset, size)` ends with `DC_LOC(line,
size)`, the last line directly above the definition: the Dreamcast
procedure's position and extent in its owning source file, read from the
embedded NB11 line program (include/Game/va.h defines both):

    line   the procedure's boundary line: the first line row at its address
           (the corpus `line` column; `homm3 dreamcast lines` boundary_line)
    size   the last line the owning source records inside the procedure,
           minus `line`, plus one (`last_recorded_line - boundary_line + 1`)

It is an observed span, not the function's exact length (closing braces and
trailing lines are not recorded; docs/matching/dc-line-tables.md). A trailing
comment names the owning Dreamcast file when its name differs from the file
the claim is in (`DC_LOC(70, 1)  // terrain.h`). DC_ADDRESS claims of one block
with the same position (template emissions) share one DC_LOC; distinct
positions give one DC_LOC each, in DC_ADDRESS order.

    homm3 loc              report missing, stale or misplaced DC_LOC lines and
                           path comments the macro now carries; exit 1 on any
    homm3 loc --write      write them: insert or update every DC_LOC and convert
                           the `// E:\\gamedcs\\file.cpp:N[..M]` and
                           `// Original: name; file.cpp:N` comments
    homm3 loc --gaps       Dreamcast source-line ranges no procedure covers,
                           largest first, with neighbours, our position and
                           candidates from the other natives (a lead only)

`run_gate()` is one of the build's source-evidence gates (homm3.build.build).
"""
from __future__ import annotations

import argparse
import bisect
import json
import re
import sys
from collections import Counter, defaultdict
from dataclasses import dataclass, field
from pathlib import Path

from homm3.core.claim_macros import CLAIM_LINE_RE, LOC_LINE_RE


@dataclass(frozen=True)
class Span:
    """One Dreamcast procedure's position in its owning source file."""
    offset: int
    module: str
    name: str
    source: str          # the NB11 path, e.g. E:\gamedcs\misc.cpp
    line: int
    size: int
    #: distinct owning-source lines recorded inside the procedure, >= line
    recorded: tuple[int, ...] = field(default=(), compare=False)
    #: a 4-byte SH4 body (`rts; nop`): the Dreamcast build kept only an empty
    #: stub here, so the span covers the braces, not the Windows body
    stub: bool = False

    @property
    def gaps(self) -> list[tuple[int, int]]:
        """Unrecorded (first, last) line runs between recorded lines."""
        return [(a + 1, b - 1) for a, b in zip(self.recorded, self.recorded[1:]) if b > a + 1]

    @property
    def last(self) -> int:
        return self.line + self.size - 1

    @property
    def file(self) -> str:
        return source_name(self.source)


def source_name(path: str) -> str:
    """`E:\\gamedcs\\h3\\x.cpp` -> `h3/x.cpp`; `..\\stlport\\x.h` -> `stlport/x.h`;
    any other path -> its basename."""
    norm = path.replace("\\", "/")
    lower = norm.lower()
    if "/gamedcs/" in lower:
        return norm[lower.index("/gamedcs/") + len("/gamedcs/"):]
    if "../" in norm:
        return norm.rsplit("../", 1)[1]
    return norm.rsplit("/", 1)[-1]


def basename(path: str) -> str:
    return path.replace("\\", "/").rsplit("/", 1)[-1].lower()


def dc_spans(symbols=None, rows=None) -> dict[int, Span]:
    """dc offset -> Span for every Dreamcast procedure with owning-source rows."""
    from homm3.core import inputs
    if symbols is None:
        symbols = inputs.dreamcast_symbols()
    if rows is None:
        from homm3.analysis.dc_extract import FUNCTION_COLUMNS, function_rows
        rows = [dict(zip(FUNCTION_COLUMNS, map(str, row))) for row in function_rows(symbols)]
    by_module: dict[str, tuple[list[int], list[tuple[int, str, int]]]] = {}
    for module, records in symbols.source_lines.items():
        ordered = sorted(((addr, filename.replace("/", "\\").lower(), line)
                          for filename, line, addr in records))
        by_module[module] = ([addr for addr, _f, _l in ordered], ordered)
    spans: dict[int, Span] = {}
    for row in rows:
        offset, extent = int(row["offset"], 0), int(row["cb"], 0)
        source = row["file"].replace("/", "\\").lower()
        addrs, ordered = by_module.get(row["module"], ([], []))
        low, high = bisect.bisect_left(addrs, offset), bisect.bisect_left(addrs, offset + extent)
        lines = [line for _addr, filename, line in ordered[low:high] if filename == source]
        if not lines:
            continue
        first = int(row["line"]) if row.get("line") else lines[0]
        last = max(max(lines), first)
        spans.setdefault(offset, Span(offset, row["module"], row["name"], row["file"],
                                      first, last - first + 1,
                                      tuple(sorted({x for x in lines if x >= first})),
                                      stub=extent == 4))
    return spans


def loc_text(span: Span, path: str) -> str:
    text = f"DC_LOC({span.line}, {span.size})"
    notes = []
    if basename(span.source) != basename(path):
        notes.append(span.file)
    if span.stub:
        notes.append("DC stub")
    if notes:
        text += "  // " + ", ".join(notes)
    return text


# --------------------------------------------------------------------------
# Claim blocks

_DC = re.compile(r"^(\s*)DC_ADDRESS\s*\(\s*(0[xX][0-9a-fA-F]+)\s*,\s*(0[xX][0-9a-fA-F]+|\d+)\s*\)")
_COMMENT = re.compile(r"^\s*//")
_PATH = (r"(?:DC\s+)?[A-Za-z]:\\gamedcs\\(?P<file>[^\s:;,]+?\.(?:cpp|h|c|inl))"
         r":(?P<first>\d+)(?:(?:\.\.|-)(?P<last>\d+))?")
#: `// E:\gamedcs\file.cpp:N[..M]` with whatever follows it.
_PATH_COMMENT = re.compile(r"^(?P<indent>\s*)//\s*" + _PATH + r"(?P<rest>.*)$")
#: `// Original: name; file.cpp:N` (or `,` before the position).
_ORIGINAL_COMMENT = re.compile(
    r"^(?P<indent>\s*)//\s*Original:\s*(?P<name>[^;,]+?)\s*[;,]\s*"
    r"(?:DC\s+)?(?:[A-Za-z]:\\gamedcs\\)?(?P<file>[\w./\\]+?\.(?:cpp|h|c|inl))"
    r":(?P<first>\d+)(?:(?:\.\.|-)(?P<last>\d+))?(?P<rest>.*)$")
#: What may follow a removed position for the rest of the line to stand alone.
_SEPARATOR = re.compile(r"^(?:\.|:|;|,|\s+-|\s+--)?\s+(?=\S)|^\s+(?=[A-Z])")
#: Prose that continues a sentence whose subject was the position.
_CONTINUATION = re.compile(r"^(?:and|or|but|which|where|while|so|then|with)\b")
_NAME = re.compile(r"^[A-Za-z_~][\w:~<>]*$")


@dataclass
class Report:
    findings: list[str] = field(default_factory=list)
    inserted: int = 0
    updated: int = 0
    removed: int = 0
    claims: int = 0
    #: (form, outcome) -> comment lines. form: `path` (`// E:\\gamedcs\\f:N`),
    #: `original` (`// Original: X; f:N` on a claim), `declaration` (the same on
    #: an unclaimed member, local or datum). outcome: `removed` (the line said
    #: nothing else), `trimmed` (prose kept), `renamed` (`// Original: X.` kept,
    #: X differs from ours), `left` (prose that cannot be separated, or a
    #: position that is not DC_LOC's).
    comments: Counter = field(default_factory=Counter)
    kept_lines: list[str] = field(default_factory=list)

    def add(self, other: "Report") -> None:
        for name in ("inserted", "updated", "removed", "claims"):
            setattr(self, name, getattr(self, name) + getattr(other, name))
        self.comments += other.comments
        self.findings += other.findings
        self.kept_lines += other.kept_lines


def _scopes(masked: str) -> list[tuple[int, int, str]]:
    """(open, close, name) of every class/struct/union/namespace brace."""
    out, stack, last = [], [], 0
    for index, char in enumerate(masked):
        if char == "{":
            header = masked[last:index]
            match = re.search(r"\b(?:class|struct|union|namespace)\s+"
                              r"(?:__declspec\s*\([^)]*\)\s*)?([A-Za-z_]\w*)[^;{}()]*$", header)
            stack.append((index, match.group(1) if match else ""))
            last = index + 1
        elif char == "}":
            if stack:
                start, name = stack.pop()
                if name:
                    out.append((start, index, name))
            last = index + 1
        elif char == ";":
            last = index + 1
    return out


def _qualifier(scopes, offset: int) -> str:
    return "::".join(name for start, end, name in sorted(scopes) if start < offset < end)


def _declared_name(lines: list[str], index: int) -> tuple[str, bool]:
    """(name, is_function) of the declaration starting at lines[index]."""
    text = ""
    for line in lines[index:index + 6]:
        stripped = line.strip()
        if stripped.startswith("template") and not text:
            continue
        text += " " + stripped
        if re.search(r"[;{(]", stripped):
            break
    text = re.sub(r"//.*", "", text)
    head = re.split(r"[;{=\[]", text, maxsplit=1)[0]
    if "(" in head:
        before = head.split("(", 1)[0].rstrip()
        operator = re.search(r"((?:[A-Za-z_]\w*::)*operator\s*\S+)$", before)
        if operator:
            return re.sub(r"\s+", "", operator.group(1)), True
        match = re.search(r"((?:[A-Za-z_]\w*(?:<[^<>]*>)?::)*~?[A-Za-z_]\w*)$", before)
        if match and not re.fullmatch(r"[A-Z_][A-Z0-9_]*", match.group(1)):
            return match.group(1), True
        # `int (Foo::*member)(...)`-like declarators are left alone.
    match = re.search(r"([A-Za-z_]\w*)\s*$", head)
    return (match.group(1) if match else ""), False


def _same_name(original: str, ours: str) -> bool:
    original, ours = original.replace(" ", ""), ours.replace(" ", "")
    return bool(ours) and (original == ours or ours.endswith("::" + original))


def _convert(line: str, spans: list[Span], ours: str | None, report: Report,
             where: str) -> list[str]:
    """The replacement lines for one comment line ([line] when unchanged).

    With `spans` (a claim block's positions) the comment's position must be
    one of theirs; without, the line is a declaration's and only drops the
    position."""
    original = _ORIGINAL_COMMENT.match(line)
    match = original or _PATH_COMMENT.match(line)
    if not match:
        return [line]
    form = "path" if not original else "original" if spans else "declaration"

    def left() -> list[str]:
        report.comments[form, "left"] += 1
        report.kept_lines.append(f"{where}: {line.strip()}")
        return [line]
    span = next((s for s in spans if basename(s.source) == basename(match["file"])), None)
    if spans and (span is None or int(match["first"]) != span.line):
        return left()
    rest = match["rest"]
    if rest.strip() in ("", "."):
        prose = ""
    else:
        separator = _SEPARATOR.match(rest)
        if not separator:
            return left()
        prose = rest[separator.end():].strip()
        if _CONTINUATION.match(prose):
            return left()   # the position is the sentence's subject
    indent = match["indent"]
    if original:
        name = match["name"].strip()
        if not (_NAME.match(name) and ours is not None and _same_name(name, ours)):
            report.comments[form, "renamed"] += 1
            return [f"{indent}// Original: {name}." + (f" {prose}" if prose else "")]
    if prose:
        report.comments[form, "trimmed"] += 1
        return [f"{indent}// {prose}"]
    report.comments[form, "removed"] += 1
    return []


def rewrite(text: str, path: str, spans: dict[int, Span]) -> tuple[str, Report]:
    """`text` with every DC_LOC line regenerated and position comments converted."""
    from homm3.retail_labels.source import mask_lexical_noise
    report = Report()
    lines = text.split("\n")
    masked_lines = mask_lexical_noise(text).split("\n")
    is_dc = [bool(_DC.match(m)) for m in masked_lines]
    is_loc = [bool(LOC_LINE_RE.match(m)) for m in masked_lines]
    is_claim = [bool(CLAIM_LINE_RE.match(m)) for m in masked_lines]
    offsets_scopes = None

    # 1. Position comments attached to a claim block, or to a declaration.
    replacement: dict[int, list[str]] = {}
    handled: set[int] = set()
    index = 0
    starts = [0]
    for line in lines:
        starts.append(starts[-1] + len(line) + 1)
    while index < len(lines):
        if not is_dc[index]:
            index += 1
            continue
        top = index
        while top > 0 and (is_claim[top - 1] or _COMMENT.match(lines[top - 1])):
            top -= 1
        bottom = index
        while bottom + 1 < len(lines) and (is_claim[bottom + 1] or _COMMENT.match(lines[bottom + 1])):
            bottom += 1
        block_spans = [spans[int(_DC.match(masked_lines[i])[2], 16)] for i in range(top, bottom + 1)
                       if is_dc[i] and int(_DC.match(masked_lines[i])[2], 16) in spans]
        ours = None
        if bottom + 1 < len(lines):
            name, _function = _declared_name(lines, bottom + 1)
            if offsets_scopes is None:
                offsets_scopes = _scopes(mask_lexical_noise(text))
            qualifier = _qualifier(offsets_scopes, starts[bottom + 1])
            ours = f"{qualifier}::{name}" if qualifier and name else name
        for i in range(top, bottom + 1):
            if _COMMENT.match(lines[i]) and block_spans:
                handled.add(i)
                new = _convert(lines[i], block_spans, ours, report, f"{path}:{i + 1}")
                if new != [lines[i]]:
                    replacement[i] = new
        index = bottom + 1
    # Declarations with no claim block: an `Original: X; file:N` comment on a
    # member, local or datum loses the position and keeps a differing name.
    for i, line in enumerate(lines):
        if i in handled or not _ORIGINAL_COMMENT.match(line):
            continue
        follower = i + 1
        while follower < len(lines) and _COMMENT.match(lines[follower]):
            follower += 1
        if follower >= len(lines) or not lines[follower].strip() or is_claim[follower]:
            continue
        name, function = _declared_name(lines, follower)
        if function:
            continue  # an unclaimed function keeps its position for ownership
        new = _convert(line, [], name, report, f"{path}:{i + 1}")
        if new != [line]:
            replacement[i] = new

    # 2. DC_LOC lines: each claim block with a positioned DC_ADDRESS ends with
    # its DC_LOC lines (one per distinct position, in DC_ADDRESS order).
    count = len(lines)
    is_address = [is_claim[i] and not is_loc[i] for i in range(count)]
    expected: dict[int, list[str]] = {}       # block's last claim line -> DC_LOC lines
    owned: set[int] = set()                   # DC_LOC lines inside some block
    i = 0
    while i < count:
        if not is_address[i]:
            i += 1
            continue
        start = end = i
        j = i + 1
        while j < count and (is_address[j] or is_loc[j] or _COMMENT.match(lines[j])):
            if is_address[j]:
                end = j
            j += 1
        tail = end
        while tail + 1 < count and is_loc[tail + 1]:
            tail += 1
        indent = re.match(r"\s*", lines[end]).group()
        wanted: list[str] = []
        for k in range(start, end + 1):
            if not is_dc[k]:
                continue
            span = spans.get(int(_DC.match(masked_lines[k])[2], 16))
            if span is None:
                continue
            report.claims += 1
            text = indent + loc_text(span, path)
            if text not in wanted:
                wanted.append(text)
        present = [k for k in range(start, tail + 1) if is_loc[k]]
        owned.update(present)
        if wanted:
            expected[end] = wanted
        where = f"{path}:{end + 1}"
        if present != list(range(end + 1, end + 1 + len(present))):
            report.updated += 1
            report.findings.append(f"{where}: DC_LOC must be the claim block's last line")
        elif [lines[k] for k in present] != wanted:
            if not present:
                report.inserted += len(wanted)
                report.findings.append(f"{where}: claim block lacks "
                                       + ", ".join(f"`{w.strip()}`" for w in wanted))
            else:
                report.updated += 1
                report.findings.append(
                    f"{where}: " + ", ".join(f"`{lines[k].strip()}`" for k in present)
                    + " should be " + (", ".join(f"`{w.strip()}`" for w in wanted)
                                       or "removed (no Dreamcast position)"))
        i = tail + 1
    for k in range(count):
        if is_loc[k] and k not in owned:
            report.removed += 1
            report.findings.append(f"{path}:{k + 1}: `{lines[k].strip()}` is not in a "
                                   "DC_ADDRESS claim block")
    out: list[str] = []
    for i, line in enumerate(lines):
        if is_loc[i]:
            continue
        out.extend(replacement.get(i, [line]))
        out.extend(expected.get(i, ()))
    for i, new in sorted(replacement.items()):
        report.findings.append(f"{path}:{i + 1}: comment repeats DC_LOC: {lines[i].strip()}")
    return "\n".join(out), report


def source_files(root: Path) -> list[Path]:
    from homm3.cleanliness import claim_comments
    return claim_comments.source_files(root)


def run(root: Path, *, write: bool, spans: dict[int, Span] | None = None) -> Report:
    spans = dc_spans() if spans is None else spans
    total = Report()
    for path in source_files(root):
        text = path.read_text(encoding="utf-8", errors="surrogateescape")
        if "DC_ADDRESS" not in text and "DC_LOC" not in text and "Original:" not in text:
            continue
        relative = path.relative_to(root).as_posix()
        new, report = rewrite(text, relative, spans)
        total.add(report)
        if write and new != text:
            path.write_text(new, encoding="utf-8", errors="surrogateescape")
    return total


def run_gate() -> list[str]:
    """The build's source-evidence gate entry: every finding is fatal."""
    from homm3.core import common
    return run(Path(common.HOMM3_DIR), write=False).findings


# --------------------------------------------------------------------------
# Gaps

_MAC = re.compile(r"\bMAC_ADDRESS\s*\(\s*(0[xX][0-9a-fA-F]+)\s*,")
LOKI_DYNSYM = "orig/editors/loki-1.0/h3maped.dynsym.tsv"


@dataclass(frozen=True)
class Owner:
    """Our claim of a Dreamcast procedure."""
    path: str
    line: int              # the DC_ADDRESS line
    mac: int | None        # the block's MAC_ADDRESS offset


def source_owners(root: Path) -> dict[int, Owner]:
    """dc offset -> our claim (the first one, when a body is claimed twice)."""
    out: dict[int, Owner] = {}
    for path in source_files(root):
        text = path.read_text(errors="replace")
        if "DC_ADDRESS" not in text:
            continue
        lines = text.split("\n")
        relative = path.relative_to(root).as_posix()
        for index, line in enumerate(lines):
            match = _DC.match(line)
            if not match:
                continue
            mac = None
            for other in lines[max(0, index - 4):index + 6]:
                if (found := _MAC.search(other)) and CLAIM_LINE_RE.match(other):
                    mac = int(found[1], 16)
                    break
            out.setdefault(int(match[2], 16), Owner(relative, index + 1, mac))
    return out


@dataclass
class Gap:
    kind: str                       # "dc": no procedure; "unclaimed": no source of ours
    source: str
    first: int
    last: int
    before: Span | None
    after: Span | None
    ours: str = ""
    ours_line: int | None = None
    inside: list[Span] = field(default_factory=list)    # unclaimed procedures
    reviewed: dict[int, str] = field(default_factory=dict)   # offset -> dc_only reason
    inlined: list[str] = field(default_factory=list)    # gap rows inside procedures
    mac: list[str] = field(default_factory=list)
    loki: list[str] = field(default_factory=list)

    @property
    def lines(self) -> int:
        return self.last - self.first + 1

    @property
    def leading(self) -> bool:
        return self.before is None

    def to_dict(self) -> dict:
        def side(span):
            return None if span is None else {
                "name": span.name, "dc_offset": f"{span.offset:#x}",
                "line": span.line, "last": span.last}
        return {"kind": self.kind, "source": self.source, "first": self.first,
                "last": self.last, "lines": self.lines, "leading": self.leading,
                "before": side(self.before), "after": side(self.after),
                "ours": self.ours, "ours_line": self.ours_line,
                "unclaimed": [dict(side(s), reviewed=self.reviewed.get(s.offset, ""))
                              for s in self.inside],
                "inlined": self.inlined, "mac": self.mac, "loki": self.loki}


def _excluded(root: Path) -> dict[tuple[str, str, int], str]:
    """(file basename, function, line) -> reason of the reviewed dc_only
    exclusions: `generated` for dc_only_generated.tsv (compiler and library
    emissions), else the game-source review's reason (dc_only.tsv)."""
    import csv
    out = {}
    for path in sorted((root / "config" / "source").glob("dc_only*.tsv")):
        generated = "generated" in path.name
        with path.open() as stream:
            rows = [row for row in csv.reader(stream, delimiter="\t")
                    if row and not row[0].startswith("#")]
        for row in rows[1:]:
            if len(row) >= 3 and row[2].isdigit():
                key = (Path(row[0]).name.lower(), row[1], int(row[2]))
                out[key] = "generated" if generated else (row[3] if len(row) > 3 else "")
    return out


_MASKED: dict[Path, tuple[str, list[int]]] = {}


def _definition_end(path: Path, claim_line: int) -> int | None:
    """The line after the body the claim at `claim_line` annotates."""
    if path not in _MASKED:
        try:
            text = path.read_text(errors="replace")
        except OSError:
            return None
        from homm3.retail_labels.source import mask_lexical_noise
        masked = mask_lexical_noise(text)
        starts = [0]
        for line in masked.split("\n"):
            starts.append(starts[-1] + len(line) + 1)
        _MASKED[path] = (masked, starts)
    masked, starts = _MASKED[path]
    offset = starts[min(claim_line - 1, len(starts) - 1)]
    head = re.compile(r"[;{]")
    found = head.search(masked, offset)
    if found is None or found.group() == ";":
        return claim_line + 1
    depth = 0
    for index in range(found.start(), len(masked)):
        if masked[index] == "{":
            depth += 1
        elif masked[index] == "}":
            depth -= 1
            if depth == 0:
                return masked.count("\n", 0, index) + 2
    return None


def _loki_functions(root: Path) -> list[tuple[int, str]]:
    from homm3.analysis import native_census
    for candidate in (root.parent / LOKI_DYNSYM, native_census.ROOT.parent / LOKI_DYNSYM,
                      Path("/mnt/hdd/Projects/homm3") / LOKI_DYNSYM):
        if candidate.is_file():
            out = []
            for line in candidate.read_text(errors="replace").splitlines():
                parts = line.split("\t")
                if len(parts) >= 5 and parts[2] == "FUNC" and not line.startswith("#"):
                    out.append((int(parts[0], 16), parts[4].split("(", 1)[0].strip()))
            return sorted(out)
    return []


def _mac_functions(root: Path) -> tuple[list[int], set[int]]:
    """(every Mac function offset, offsets with a claim or library label)."""
    from homm3.mac import addresses, tables
    try:
        functions = sorted(tables.read_functions(root))
        claims, _windows, _problems = addresses.scan(root)
        named = {claim.offset for claim in claims}
        named |= {label.offset for label in tables.read_runtime(root)}
        named |= {stub.offset for stub in tables.read_glue(root)}
    except Exception:          # Mac inventory unavailable: no Mac leads
        return [], set()
    return functions, named


def _between(ordered: list[int], low: int, high: int, limit: int = 12) -> list[int] | None:
    first, last = bisect.bisect_right(ordered, low), bisect.bisect_left(ordered, high)
    if last - first > limit:
        return None
    return ordered[first:last]


def gaps(root: Path, *, modules: list[str] | None = None,
         spans: dict[int, Span] | None = None,
         owners: dict[int, Owner] | None = None, natives: bool = True,
         headers: bool = False, include_all: bool = False) -> list[Gap]:
    """Line ranges of each Dreamcast game source file that no procedure covers
    (`dc`), and runs of procedures no source of ours claims (`unclaimed`).

    A `dc` gap starts after the furthest line an earlier procedure reaches and
    ends before the next boundary line. Files outside E:\\gamedcs (STLport,
    CE runtime) and the vendored zlib are skipped, headers unless `headers`
    (their gaps are mostly class bodies whose inline members were never
    emitted). Gaps before a file's first procedure or right after a static
    initializer (`$E`, data definitions) are kept only with `include_all`.
    Reviewed dc_only exclusions and generated procedures are not `unclaimed`.
    """
    from homm3.core import inputs
    spans = dc_spans() if spans is None else spans
    owners = source_owners(root) if owners is None else owners
    excluded = _excluded(root)
    wanted = {m.lower().removesuffix(".obj") for m in modules or ()}
    by_source: dict[str, list[Span]] = defaultdict(list)
    for span in spans.values():
        lower = span.source.lower()
        if ("\\gamedcs\\" not in lower or "\\zlib113\\" in lower
                or _PLATFORM.match(Path(source_name(lower)).name)):
            continue   # STLport, CE runtime, zlib and Dreamcast platform files
        if headers or not lower.endswith((".h", ".hpp", ".inl")):
            by_source[lower].append(span)
    out: list[Gap] = []
    for source, items in by_source.items():
        stems = {s.module.lower().removesuffix(".obj") for s in items}
        stems.add(Path(source_name(source)).stem.lower())
        if wanted and not stems & wanted:
            continue
        name = source_name(items[0].source)
        # One entry per distinct position (template emissions repeat lines).
        ordered = sorted(items, key=lambda s: (s.line, s.last, s.offset not in owners))
        reach, previous = 0, None
        run: list[Span] = []
        claimed_positions = {(s.line, s.last) for s in items if s.offset in owners}

        def flush() -> None:
            if run:
                out.append(Gap("unclaimed", name, run[0].line, max(s.last for s in run),
                               None, None, inside=list(run)))
                run.clear()

        for span in ordered:
            if span.line > reach + 1:
                flush()   # an unclaimed run is contiguous source
                gap = Gap("dc", name, reach + 1, span.line - 1, previous, span)
                if include_all or not (gap.leading or _initializer(previous)):
                    out.append(gap)
            if (span.line, span.last) in claimed_positions:
                flush()
            elif not _initializer(span) and excluded.get(
                    (basename(span.source), span.name, span.line)) != "generated":
                run.append(span)
            if span.last > reach:
                reach, previous = span.last, span
        flush()
    # Neighbours of the unclaimed runs, from the file's claimed procedures.
    for gap in out:
        if gap.kind != "unclaimed":
            continue
        for span in gap.inside:
            reason = excluded.get((basename(span.source), span.name, span.line))
            if reason:
                gap.reviewed[span.offset] = reason
        claimed = [s for s in by_source[gap.inside[0].source.lower()] if s.offset in owners]
        before = [s for s in claimed if s.last < gap.first]
        after = [s for s in claimed if s.line > gap.last]
        gap.before = max(before, key=lambda s: s.last) if before else None
        gap.after = min(after, key=lambda s: s.line) if after else None
    for gap in out:
        sides = [(gap.before, True), (gap.after, False)]
        sides.sort(key=lambda item: item[0] is None or basename(
            owners.get(item[0].offset, Owner("", 0, None)).path) != basename(gap.source))
        for side, is_before in sides:
            if side is None or side.offset not in owners:
                continue
            owner = owners[side.offset]
            gap.ours = owner.path
            gap.ours_line = (_definition_end(root / owner.path, owner.line)
                             if is_before else owner.line)
            break
    if natives:
        _inline_rows(out, spans, inputs.dreamcast_symbols())
        _native_leads(root, out, owners)
    out.sort(key=lambda g: (g.leading and g.kind == "dc", -g.lines, g.source, g.first))
    return out


#: Dreamcast platform compilands (homm3.analysis.native_census PLATFORM_MODULES).
_PLATFORM = re.compile(r"^(?:dc_|ressw|ds_engine)", re.I)


def _initializer(span: Span | None) -> bool:
    """A compiler-generated procedure: a dynamic initializer (`$E`) or a
    backquoted helper; the source around it is data, not functions."""
    return span is not None and span.name.startswith(("$", "`"))


def _inline_rows(found: list[Gap], spans: dict[int, Span], symbols) -> None:
    """Line rows of a `dc` gap recorded inside some procedure: a helper defined
    in the gap and expanded into its callers."""
    starts = sorted(spans)
    wanted: dict[str, list[Gap]] = defaultdict(list)
    for gap in found:
        if gap.kind == "dc":
            wanted[gap.source.lower()].append(gap)
    hits: dict[int, dict[int, set[int]]] = defaultdict(lambda: defaultdict(set))
    for _module, records in symbols.source_lines.items():
        for filename, line, addr in records:
            for gap in wanted.get(source_name(filename).lower(), ()):
                if gap.first <= line <= gap.last:
                    index = bisect.bisect_right(starts, addr) - 1
                    if index >= 0:
                        hits[id(gap)][starts[index]].add(line)
    for gap in found:
        for offset, lines in sorted(hits.get(id(gap), {}).items(),
                                    key=lambda item: min(item[1])):
            gap.inlined.append(f"{spans[offset].name} (dc {offset:#x}) records lines "
                               f"{_ranges(sorted(lines))}")


def _ranges(lines: list[int]) -> str:
    out, start, prev = [], None, None
    for line in lines:
        if start is None:
            start = prev = line
        elif line == prev + 1:
            prev = line
        else:
            out.append(f"{start}" if start == prev else f"{start}..{prev}")
            start = prev = line
    if start is not None:
        out.append(f"{start}" if start == prev else f"{start}..{prev}")
    return ", ".join(out)


def _native_leads(root: Path, found: list[Gap], owners: dict[int, Owner]) -> None:
    """Unclaimed Mac bodies and Loki functions between the gap's neighbours."""
    mac_functions, mac_named = _mac_functions(root)
    loki = _loki_functions(root)
    loki_by_name: dict[str, list[int]] = defaultdict(list)
    for addr, name in loki:
        loki_by_name[name].append(addr)
    loki_addrs = [addr for addr, _name in loki]
    loki_names = dict(loki)
    named: set[str] | None = None
    for gap in found:
        before = owners.get(gap.before.offset) if gap.before else None
        after = owners.get(gap.after.offset) if gap.after else None
        if before and after and before.mac is not None and after.mac is not None \
                and before.mac < after.mac:
            inner = _between(mac_functions, before.mac, after.mac)
            if inner:
                gap.mac = [f"mac:{offset:#x}" for offset in inner if offset not in mac_named]
        if gap.before and gap.after:
            low, high = loki_by_name.get(gap.before.name), loki_by_name.get(gap.after.name)
            above = [h for h in high or () if low and h > min(low)]
            if low and above:
                inner = [addr for addr in _between(loki_addrs, min(low), min(above)) or ()
                         if loki_names[addr] not in (gap.before.name, gap.after.name)]
                if inner:
                    if named is None:
                        named = _identifiers(root)
                    gap.loki = [f"{loki_names[addr]} (loki {addr:#x}"
                                + ("" if loki_names[addr].rsplit("::", 1)[-1] in named
                                   else ", not named in our source") + ")"
                                for addr in inner]


def _identifiers(root: Path) -> set[str]:
    """Every identifier our sources spell (a cheap 'do we have it' test)."""
    out: set[str] = set()
    for path in source_files(root):
        out.update(re.findall(r"[A-Za-z_]\w*", path.read_text(errors="replace")))
    return out


def render_gaps(found: list[Gap], *, limit: int, out=sys.stdout) -> None:
    print("DREAMCAST SOURCE-LINE GAPS - leads, not proof: a gap can hold includes, "
          "globals, data, comments, #if blocks or code with no Dreamcast procedure.",
          file=out)
    for gap in found[:limit or None]:
        before = (f"{gap.before.name} ({gap.before.line}..{gap.before.last})"
                  if gap.before else "(start of file)")
        after = (f"{gap.after.name} ({gap.after.line}..{gap.after.last})"
                 if gap.after else "(end)")
        where = f"{gap.ours}:{gap.ours_line}" if gap.ours else "(no source of ours)"
        label = "no DC procedure" if gap.kind == "dc" else "unclaimed DC procedures"
        print(f"{gap.source}:{gap.first}..{gap.last}  {gap.lines} lines, {label}; "
              f"after {before}, before {after}; ours {where}", file=out)
        for span in gap.inside:
            reason = gap.reviewed.get(span.offset, "")
            note = f"; dc_only: {reason[:90]}{'...' if len(reason) > 90 else ''}" if reason else ""
            print(f"    unclaimed: {span.name} (dc {span.offset:#x}, {span.line}..{span.last})"
                  f"{note}", file=out)
        for row in gap.inlined:
            print(f"    inlined:   {row}", file=out)
        if gap.mac:
            print(f"    mac:       unclaimed bodies between the neighbours: "
                  f"{', '.join(gap.mac)}", file=out)
        if gap.loki:
            print(f"    loki:      {'; '.join(gap.loki)}", file=out)


# --------------------------------------------------------------------------
# Sizes

def statement_count(tree) -> int:
    """Statements in a helper-search body tree (homm3.analysis.helper_search):
    each statement of a block, plus those nested in control statements."""
    if not isinstance(tree, (list, tuple)) or not tree:
        return 0
    kind, children = tree[0], list(tree[2:])
    if kind == "{}":
        return sum(statement_count(child) for child in children)
    if kind == "if":
        return 1 + sum(statement_count(child) for child in children[1:])
    if kind in ("while", "for", "switch"):
        return 1 + (statement_count(children[-1]) if children else 0)
    if kind == "do":
        return 1 + (statement_count(children[0]) if children else 0)
    if kind in ("case", "default", "label"):
        return statement_count(children[-1]) if children else 0
    return 1


@dataclass
class Size:
    span: Span
    path: str
    line: int                 # our definition's first line
    lines: int                # our body: opening brace to closing brace
    statements: int
    ratio: float              # Dreamcast span / our body lines
    distance: float = 0.0     # |log(ratio / module median)|
    flag: str = ""

    def to_dict(self) -> dict:
        span = self.span
        return {"name": span.name, "module": span.module, "dc_offset": f"{span.offset:#x}",
                "dc_line": span.line, "dc_size": span.size, "dc_rows": len(span.recorded),
                "dc_gaps": [list(g) for g in span.gaps], "path": self.path,
                "line": self.line, "lines": self.lines, "statements": self.statements,
                "ratio": round(self.ratio, 3), "distance": round(self.distance, 3),
                "flag": self.flag}


def _body_lines(lines: list[str], start: int, end: int) -> int | None:
    """Lines from the body's opening brace to `end` (1-based, inclusive)."""
    for index in range(start - 1, min(end, len(lines))):
        if "{" in lines[index].split("//", 1)[0]:
            return end - index
    return None


def sizes(root: Path, *, modules: list[str] | None = None,
          spans: dict[int, Span] | None = None, functions=None) -> list[Size]:
    """Every DC_LOC function's Dreamcast span beside our body, ranked by how far
    its span/body ratio sits from its module's median."""
    import math
    import statistics
    from homm3.analysis import helper_search
    spans = dc_spans() if spans is None else spans
    if functions is None:
        functions = helper_search.load(root)
    wanted = {m.lower().removesuffix(".obj") for m in modules or ()}
    by_file: dict[str, list] = defaultdict(list)
    for function in functions:
        by_file[function.file].append(function)
    texts: dict[str, list[str]] = {}
    out: list[Size] = []
    seen: set[tuple[str, int]] = set()
    for path, candidates in by_file.items():
        try:
            lines = texts.setdefault(path, (root / path).read_text(errors="replace").split("\n"))
        except OSError:
            continue
        claims = [(i, int(m[2], 16)) for i, line in enumerate(lines) if (m := _DC.match(line))]
        for index, offset in claims:
            span = spans.get(offset)
            if span is None or (wanted and span.module.lower().removesuffix(".obj") not in wanted):
                continue
            bottom = index
            while bottom + 1 < len(lines) and (CLAIM_LINE_RE.match(lines[bottom + 1])
                                               or _COMMENT.match(lines[bottom + 1])):
                bottom += 1
            top = index
            while top > 0 and CLAIM_LINE_RE.match(lines[top - 1]):
                top -= 1
            match = [f for f in candidates if top + 1 <= f.line <= bottom + 4]
            if not match:
                continue
            function = min(match, key=lambda f: f.line)
            if (path, function.line) in seen:
                continue
            seen.add((path, function.line))
            body = _body_lines(lines, max(function.line, bottom + 2), function.end)
            if not body:
                continue
            out.append(Size(span, path, function.line, body, statement_count(function.body),
                            span.size / body))
    medians = {}
    for module in {size.span.module for size in out}:
        medians[module] = statistics.median(s.ratio for s in out if s.span.module == module)
    for size in out:
        median = medians[size.span.module] or 1.0
        size.distance = abs(math.log(size.ratio / median))
        expected = size.lines * median
        if size.ratio > 2 * median and size.span.size - expected >= 6:
            size.flag = "dc-longer"
        elif size.ratio < median / 2 and expected - size.span.size >= 6:
            size.flag = "dc-shorter"
    out.sort(key=lambda s: (-s.distance, s.path, s.line))
    return out


def render_sizes(found: list[Size], *, limit: int, flagged: bool, out=sys.stdout) -> None:
    print("DREAMCAST FUNCTION SIZES - observed spans against our bodies; a lead, not proof. "
          "dc-longer: missing statements, a helper Windows expands that Dreamcast called, "
          "RoE code Complete removed. dc-shorter: Windows code Dreamcast lacks, helpers "
          "pasted in.", file=out)
    print("flag        ratio  dc span(rows)  ours lines(stmts)  function  [dc gaps]", file=out)
    shown = [s for s in found if s.flag or not flagged]
    for size in shown[:limit or None]:
        span = size.span
        runs = sorted(span.gaps, key=lambda g: (g[0] - g[1], g[0]))
        gaps = ", ".join(f"{a}..{b}" if a != b else f"{a}" for a, b in sorted(runs[:4]))
        if len(runs) > 4:
            gaps = f"{len(runs)} runs, largest {gaps}"
        print(f"{size.flag or '-':10s} {size.ratio:6.2f}  {span.line}+{span.size} ({len(span.recorded)})"
              f"  {size.lines} ({size.statements})  {span.name}  {size.path}:{size.line}"
              + (f"  [gaps {gaps}]" if gaps else ""), file=out)


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(prog="homm3 loc", description=__doc__.split("\n\n")[0])
    ap.add_argument("--write", action="store_true",
                    help="insert or update every DC_LOC and convert position comments")
    ap.add_argument("--gaps", action="store_true",
                    help="list Dreamcast source-line ranges no procedure covers")
    ap.add_argument("--sizes", action="store_true",
                    help="compare each DC_LOC function's Dreamcast span with our body "
                         "(needs `homm3 helper-search extract` trees)")
    ap.add_argument("--flagged", action="store_true",
                    help="with --sizes: only dc-longer/dc-shorter rows")
    ap.add_argument("--module", action="append", default=[],
                    help="with --gaps/--sizes: only this Dreamcast module or source stem "
                         "(repeatable)")
    ap.add_argument("--limit", type=int, default=40, help="with --gaps: rows shown (0: all)")
    ap.add_argument("--leading", action="store_true",
                    help="with --gaps: include gaps before a file's first procedure "
                         "or after a static initializer (mostly includes and data)")
    ap.add_argument("--headers", action="store_true",
                    help="with --gaps: include header files (mostly class bodies)")
    ap.add_argument("--json", action="store_true", help="with --gaps: JSON output")
    ap.add_argument("--kept", action="store_true",
                    help="list the position comments left as written (prose that "
                         "cannot be separated, or a position that is not DC_LOC's)")
    ap.add_argument("--root", type=Path, default=None,
                    help="checkout to scan (default: this checkout)")
    args = ap.parse_args(argv)
    if args.root is None:
        from homm3.core import common
        args.root = Path(common.HOMM3_DIR)
    if args.sizes:
        found = sizes(args.root, modules=args.module)
        if not found:
            print("loc: no sizes; extract the libclang trees first with "
                  "`homm3 helper-search extract`", file=sys.stderr)
            return 1
        if args.json:
            json.dump([s.to_dict() for s in found[:args.limit or None]], sys.stdout, indent=1)
            print()
        else:
            render_sizes(found, limit=args.limit, flagged=args.flagged)
        return 0
    if args.gaps:
        found = gaps(args.root, modules=args.module, headers=args.headers,
                     include_all=args.leading)
        if args.json:
            shown = found
            json.dump([g.to_dict() for g in shown[:args.limit or None]], sys.stdout, indent=1)
            print()
        else:
            render_gaps(found, limit=args.limit)
        return 0
    report = run(args.root, write=args.write)
    if args.kept:
        for row in report.kept_lines:
            print(f"kept: {row}")
    if args.write:
        print(f"loc: {report.claims} DC_ADDRESS claim(s) with a position; "
              f"{report.inserted} DC_LOC inserted, {report.updated} updated, "
              f"{report.removed} removed")
        for (form, outcome), count in sorted(report.comments.items()):
            print(f"loc: {form} comments {outcome}: {count}")
        return 0
    for row in report.findings:
        print(row)
    print(f"loc: {len(report.findings)} finding(s)")
    return 1 if report.findings else 0


if __name__ == "__main__":
    sys.exit(main())

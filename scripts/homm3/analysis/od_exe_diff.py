"""homm3 odbuild exe-diff - the linked SoD candidate against the original.

    homm3 odbuild exe-diff [--candidate build/od-build/exe/Heroes3.candidate.exe]
                           [--limit 20] [--write-state]

Compares `homm3 odbuild link`'s candidate with the original Chinese SoD 3.1
disc executable (or the identical image recovered from the collection
copy via config/od_post_link_edits.tsv), as `homm3 verify exe-diff` and
`link-diff` compare Complete's:

  headers   the header fields and the Rich header;
  segments  every PE segment byte for byte at the same file offset
            (homm3.verify.link_diff.file_segments: headers, .text, .rdata,
            .data, .idata, .rsrc, .reloc, the whole file);
  ilt       the incremental jump table: its jump count, the first body
            behind it (against the original's and `homm3 odbuild layout`'s
            prediction), and how much of the original's jump order the
            candidate keeps (the longest common run of jump targets);
  code      each candidate code contribution with its original identity:
            a game function where the object model puts it (the map names
            publics only) through the /Od pairing (homm3 odbuild ours); the
            archive members and exception funclets behind the game objects,
            cut after each return or jump, by their masked bytes in order
            (`matched_pieces`). From these: breaks in code order (the
            candidate steps backwards in the original's order), original code
            no contribution covers (absent), candidate code with no identity
            (unplaced), and the bytes that differ inside identified pairs:
            instruction bytes, and address fields whose targets are placed
            elsewhere or not placed at all;
  data      the named data the pairing identifies (globals, vtables), the
            same way; string literals and runtime data have no anchor yet;
  imports   the import tables read semantically: DLL order, each DLL's
            names in IAT order, hints;
  resources the resource payloads (homm3.build.resources.compare).

Byte addresses compare through anchors (homm3.verify.exe_diff.Mapping): the
identified functions and data, the import slots and the jump slots, so a
call through the jump table or a reference to a placed global is equal when
it reaches the same thing. `--write-state` records the figures in
config/od_link_state.tsv, which `homm3 odbuild score --write-readme` renders.
"""
from __future__ import annotations

import argparse
import bisect
import datetime
import hashlib
from collections import Counter, defaultdict
from dataclasses import dataclass, field
from pathlib import Path

from homm3.analysis import od_build as ob, od_link, od_ours

ROOT = ob.ROOT
STATE = ROOT / "config/od_link_state.tsv"
DETAILS = ob.OUT / "exe/exe-diff.txt"
#: The original's incremental jump count and first game body
#: (docs/reference/od-structure.md, "Predicting the incremental game code layout").
ORIGINAL_JUMPS = 10_468
ORIGINAL_FIRST_BODY = 0x41A8F0
#: The original's first archive member, Victor's DLL entry point
#: (vendor/victor-4.11/viccore.c), behind the last game contribution.
ORIGINAL_LIBRARY_START = 0x732520

#: The README's remaining-work line, in the terms of Complete's
#: (homm3.verify.link_diff.REMAINING) plus the jump table.
REMAINING = (
    ("ilt-jumps", "incremental jumps {:,} off"),
    ("ilt-slots", "{:,} jumps out of the original's table order"),
    ("code-order", "{:,} breaks in code order"),
    ("code-absent", "{:,} bytes of original code not emitted"),
    ("code-unplaced", "{:,} bytes of code with no original counterpart"),
    ("code-differing", "{:,} differing bytes in placed code"),
    ("code-fields", "{:,} address fields in placed code reaching other targets"),
    ("data-differing", "{:,} differing bytes in placed data"),
    ("data-fields", "{:,} address fields in placed data reaching other targets"),
    ("headers", "{:,} differing header fields"),
    ("rich", "{:,} Rich header counts off"),
    ("imports", "{:,} import table differences"),
    ("rsrc", "{:,} differing resource payloads"),
    ("section-sizes", "section sizes {:,} bytes off in total"),
)


# ------------------------------------------------------------------ inputs ---

@dataclass
class Item:
    """One contribution of the candidate (code or named data)."""
    va: int
    end: int
    names: list[str]
    tag: str
    key: str | None = None          # pairing key (game) or None
    original: int | None = None     # the original's address
    original_end: int | None = None
    how: str = ""

    @property
    def unit(self) -> str:
        return self.tag.rsplit(":", 1)[-1].removesuffix(".obj").removesuffix(".OBJ")

    @property
    def library(self) -> str | None:
        return self.tag.split(":", 1)[0] if ":" in self.tag else None

    @property
    def size(self) -> int:
        return self.end - self.va


def unit_names(objects: Path) -> dict[str, tuple[set[str], dict[str, str]]]:
    """{unit: (its file-local names, {__cdecl name: /Gr name})}: what turns a
    symbol of the linked __cdecl object into its pairing key (od_ours.keyed)."""
    out = {}
    for path in sorted(Path(objects).glob("*.obj")):
        fs = ob.object_functions(path)
        listed = path.with_suffix(".names")
        names = (ob.convention_names(ob.object_symbols(path), listed.read_text().split("\n"))
                 if listed.is_file() else {})
        statics = {names.get(f.name, f.name) for f in fs.values() if f.static}
        out[path.stem] = (statics, names)
    return out


def pairing_key(unit: str, name: str, names: dict) -> str | None:
    """The od_ours key of `name` defined by game object `unit`."""
    from homm3.analysis.od_ours import keyed
    if unit not in names:
        return None
    statics, convention = names[unit]
    return keyed(unit, statics, convention.get(name, name))


def group(symbols, section_of) -> list[Item]:
    """Map symbols grouped by address within one section, each extending
    to the next address of the same section."""
    by_va: dict[int, list] = defaultdict(list)
    for s in symbols:
        by_va[s.va].append(s)
    starts = sorted(by_va)
    items = []
    for i, va in enumerate(starts):
        section = section_of(va)
        if section is None:
            continue
        nxt = starts[i + 1] if i + 1 < len(starts) else None
        limit = section[1] + max(section[2], section[4])
        end = nxt if nxt is not None and nxt <= limit else limit
        rows = by_va[va]
        items.append(Item(va, end, [r.name for r in rows], rows[0].tag))
    return items


def game_contributions(units, publics: dict[str, int], first: int
                       ) -> tuple[list[Item], int, int]:
    """Every kept game function of the candidate where LINK put it: the
    objects in link order, each one's functions in section order, the first
    copy of a shared COMDAT kept, each contribution taking its incremental
    span (od_build.incremental_span); a public the map names resets the
    running address to the map's. Returns the items and how many publics the
    model reached unaided out of those it met (the model's check)."""
    kept = set()
    cursor = first
    checked = agreed = 0
    items = []
    for unit in units:
        for f in unit.functions:
            if not f.static and f.name in kept:
                continue
            kept.add(f.name)
            if f.name in publics:
                checked += 1
                agreed += publics[f.name] == cursor
                cursor = publics[f.name]
            items.append(Item(cursor, cursor + f.size, [f.name], f"{unit.name}.obj", key=f.name))
            cursor += ob.incremental_span(f.size)
    return items, checked, agreed


def trimmed_end(pe, va: int, end: int) -> int:
    """`end` less the trailing INT3 fill of the incremental link."""
    at = pe.offset(va)
    if at is None:
        return end
    body = pe.data[at:at + end - va]
    cut = len(body)
    while cut and body[cut - 1] == 0xCC:
        cut -= 1
    return va + cut


def matched_runs(a: list, b: list) -> list[tuple[int, int]]:
    """An order-preserving matching of equal elements (patience diff): equal
    heads and tails first, then the elements unique on both sides anchor the
    rest through their longest increasing run, and each stretch between two
    anchors is matched the same way. A stretch without a unique element is
    matched greedily, each element taking the next equal one within a short
    window, so thousands of equal handler stubs stay linear."""
    out: list[tuple[int, int]] = []
    todo = [(0, len(a), 0, len(b))]
    while todo:
        alo, ahi, blo, bhi = todo.pop()
        while alo < ahi and blo < bhi and a[alo] == b[blo]:
            out.append((alo, blo))
            alo += 1
            blo += 1
        while alo < ahi and blo < bhi and a[ahi - 1] == b[bhi - 1]:
            ahi -= 1
            bhi -= 1
            out.append((ahi, bhi))
        if alo >= ahi or blo >= bhi:
            continue
        count_a = Counter(a[alo:ahi])
        count_b = Counter(b[blo:bhi])
        where_b = {b[j]: j for j in range(blo, bhi) if count_b[b[j]] == 1}
        pairs = [(i, where_b[a[i]]) for i in range(alo, ahi)
                 if count_a[a[i]] == 1 and a[i] in where_b]
        chosen = [pairs[k] for k in increasing([j for _i, j in pairs])]
        if not chosen:
            j = blo
            for i in range(alo, ahi):
                for k in range(j, min(bhi, j + 64)):
                    if b[k] == a[i]:
                        out.append((i, k))
                        j = k + 1
                        break
            continue
        last_a, last_b = alo, blo
        for i, j in chosen:
            todo.append((last_a, i, last_b, j))
            out.append((i, j))
            last_a, last_b = i + 1, j + 1
        todo.append((last_a, ahi, last_b, bhi))
    return sorted(out)


def matched_pieces(a: list, b: list) -> list[tuple[int, int]]:
    """`matched_runs`, then an element left over on each side whose value
    no other leftover shares pairs too: a block the link placed elsewhere
    keeps its identity and shows as an order break, not as absent code,
    while the many equal handler stubs stay unpaired rather than guessed."""
    pairs = matched_runs(a, b)
    used_a = {i for i, _j in pairs}
    used_b = {j for _i, j in pairs}
    left_a = Counter(a[i] for i in range(len(a)) if i not in used_a)
    left_b = {}
    count_b = Counter()
    for j in range(len(b)):
        if j not in used_b:
            left_b[b[j]] = j
            count_b[b[j]] += 1
    for i in range(len(a)):
        if i not in used_a and left_a[a[i]] == 1 and count_b.get(a[i]) == 1:
            pairs.append((i, left_b[a[i]]))
    return sorted(pairs)

def increasing(values: list[int]) -> list[int]:
    """Indexes of a longest strictly increasing subsequence of `values`."""
    tails: list[int] = []          # tails[i]: index ending the best run of length i + 1
    tail_values: list[int] = []
    back = [-1] * len(values)
    for k, v in enumerate(values):
        i = bisect.bisect_left(tail_values, v)
        if i > 0:
            back[k] = tails[i - 1]
        if i == len(tails):
            tails.append(k)
            tail_values.append(v)
        else:
            tails[i] = k
            tail_values[i] = v
    out = []
    k = tails[-1] if tails else -1
    while k >= 0:
        out.append(k)
        k = back[k]
    return out[::-1]


def order_breaks(pairs: list[tuple[int, int]]) -> list[int]:
    """Indexes where the original address steps backwards, the pairs taken
    in candidate order: each is one break in a run of the original's order."""
    ordered = [o for _c, o in sorted(pairs)]
    return [i for i in range(1, len(ordered)) if ordered[i] < ordered[i - 1]]


def ilt_slots(pe) -> list[tuple[int, int]]:
    """(slot VA, target VA) of an incremental jump table, in table order."""
    return sorted(ob.od_ilt(pe).items())


# ------------------------------------------------------------- comparison ---

@dataclass
class Report:
    counts: dict[str, int] = field(default_factory=dict)
    figures: dict[str, int] = field(default_factory=dict)       # file: rows
    headers: list = field(default_factory=list)
    rich: list[str] = field(default_factory=list)
    details: dict[str, list[str]] = field(default_factory=lambda: defaultdict(list))


def span_bytes(image, va: int, end: int) -> bytes:
    """The bytes of [va, end) in an exe_diff.Image (zero past the raw data)."""
    s = image.section_of(va)
    if s is None:
        return b""
    off = va - image.base - s.rva
    raw = image.data[s.raw + off:s.raw + min(end - va + off, s.rawsize)]
    return raw + bytes(max(0, end - va - len(raw)))


def compare_bytes(mapping, original, candidate, o: int, o_end: int, c: int, c_end: int,
                  o_relocs: set[int], c_relocs: set[int]) -> tuple[int, int]:
    """(differing instruction or data bytes, differing address fields) of a
    pair; a length difference counts as differing bytes. A differing byte
    inside a relocated field or a rel32 displacement compares the field's
    target through the anchors instead."""
    from homm3.verify.exe_diff import _translates
    a, b = span_bytes(original, o, o_end), span_bytes(candidate, c, c_end)
    n = min(len(a), len(b))
    differing = abs(len(a) - len(b))
    if a[:n] == b[:n]:
        return differing, 0
    fields = 0
    k = 0
    while k < n:
        if a[k] == b[k]:
            k += 1
            continue
        start = next((s for s in range(k, k - 4, -1) if c + s in c_relocs or o + s in o_relocs), None)
        if start is None:
            # a rel32 displacement: the same opcode stands before its four bytes
            start = next((s for s in range(k, max(k - 4, 0), -1)
                          if s >= 1 and b[s - 1] in (0xE8, 0xE9) and a[s - 1] == b[s - 1]), None)
        if start is not None and start >= 0 and start + 4 <= n:
            if a[start:start + 4] != b[start:start + 4] and \
                    not _translates(mapping, original, candidate, o + start, c + start):
                fields += 1
            k = start + 4
            continue
        differing += 1
        k += 1
    return differing, fields


def import_differences(original: bytes, candidate: bytes) -> tuple[int, list[str]]:
    from homm3.verify.link_diff import Pe, import_table
    a = import_table(Pe.read(original))
    b = import_table(Pe.read(candidate))
    rows = []
    order_a, order_b = [i.dll.lower() for i in a], [i.dll.lower() for i in b]
    if order_a != order_b:
        rows.append(f"DLL order: original {' '.join(i.dll for i in a)}; "
                    f"candidate {' '.join(i.dll for i in b)}")
    by_b = {i.dll.lower(): i for i in b}
    count = int(order_a != order_b)
    for imp in a:
        other = by_b.get(imp.dll.lower())
        if other is None:
            rows.append(f"{imp.dll}: not imported")
            count += len(imp.thunks)
            continue
        names_a = [t[0] for t in imp.thunks]
        names_b = [t[0] for t in other.thunks]
        missing = [n for n in names_a if n not in names_b]
        extra = [n for n in names_b if n not in names_a]
        hints_b = {t[0]: t[1] for t in other.thunks}
        hints = [n for n, h, _s in imp.thunks if n in hints_b and hints_b[n] != h]
        common = [n for n in names_a if n in names_b]
        order = [n for n in names_b if n in names_a] != common
        if imp.dll != other.dll:
            rows.append(f"{imp.dll}: spelled {other.dll}")
            count += 1
        for label, values in (("missing", missing), ("extra", extra), ("hint differs", hints)):
            if values:
                rows.append(f"{imp.dll}: {label} {len(values)}: {' '.join(map(str, values[:8]))}")
                count += len(values)
        if order:
            rows.append(f"{imp.dll}: IAT order differs")
            count += 1
    for imp in b:
        if imp.dll.lower() not in order_a:
            rows.append(f"{imp.dll}: imported only by the candidate ({len(imp.thunks)} names)")
            count += len(imp.thunks)
    return count, rows


def measure(candidate_path: Path, limit: int = 20) -> Report:
    from homm3.build import resources
    from homm3.verify import exe_diff, link_diff
    report = Report()
    original_bytes = ob.read_od_image()
    candidate_bytes = candidate_path.read_bytes()
    report.headers = exe_diff.header_diff(original_bytes, candidate_bytes)
    rich, report.rich = link_diff.rich_difference(original_bytes, candidate_bytes)
    report.counts["headers"] = sum(1 for name, _a, _b in report.headers
                                   if name not in ("file size", "header fill nonzero bytes"))
    report.counts["rich"] = rich
    today = int(datetime.date.today().strftime("%Y%m%d"))
    report.figures = link_diff.file_segments(link_diff.Pe.read(original_bytes),
                                             link_diff.Pe.read(candidate_bytes), today)
    sections_a = {s[0]: s for s in link_diff.Pe.read(original_bytes).sections}
    sections_b = {s[0]: s for s in link_diff.Pe.read(candidate_bytes).sections}
    report.counts["section-sizes"] = sum(
        abs(sections_a.get(n, (n, 0, 0, 0, 0))[i] - sections_b.get(n, (n, 0, 0, 0, 0))[i])
        for n in set(sections_a) | set(sections_b) for i in (2, 4))
    report.counts["imports"], report.details["imports"] = import_differences(
        original_bytes, candidate_bytes)
    problems = resources.compare(resources.retail_resources(candidate_bytes),
                                 resources.retail_resources(original_bytes))
    report.counts["rsrc"] = len(problems)
    report.details["resources"] = problems

    od = ob.od_image()                      # the original's functions (cached)
    pe_o, pe_c = ob.Pe.parse(original_bytes), ob.Pe.parse(candidate_bytes)
    relocs_o, relocs_c = ob.base_relocations(pe_o), ob.base_relocations(pe_c)
    report.counts["relocations"] = len(relocs_c)
    report.counts["original-relocations"] = len(relocs_o)
    symbols = link_diff.read_map(candidate_path.with_suffix(".map"))
    objects = ob.OUT / "obj"
    names = unit_names(objects)
    ours = ob._cached_ours(ROOT, od, objects, True)

    # --- the jump table
    slots_o, slots_c = ilt_slots(pe_o), ilt_slots(pe_c)
    report.counts["ilt-jumps"] = abs(len(slots_c) - len(slots_o))
    report.counts["candidate-jumps"] = len(slots_c)
    lo_c, _hi = pe_c.text()
    from homm3.analysis.od_layout import align, ilt_size
    first_c = align(lo_c + ilt_size(len(slots_c)))
    report.counts["first-body"] = first_c
    report.counts["original-first-body"] = ORIGINAL_FIRST_BODY
    predicted = _predicted_first_body()
    if predicted:
        report.counts["predicted-first-body"], report.counts["predicted-jumps"] = predicted

    # --- code identities: the game objects' functions where the object model
    # puts them (the map names publics only), the library members by bytes
    units = {u.name: u for u in od_ours.load_units(objects)}
    game, _libraries = od_link.manifest_units()
    order = [units[u["unit"]] for u in game if u["unit"] in units]
    publics = {}
    for s in symbols:
        if ":" not in s.tag:
            key = pairing_key(s.tag.removesuffix(".obj"), s.name, names)
            if key:
                publics.setdefault(key, s.va)
    code, checked, agreed = game_contributions(order, publics, first_c)
    report.counts["model-publics"], report.counts["model-agree"] = checked, agreed
    for item in code:
        item.end = trimmed_end(pe_c, item.va, item.end)
        if item.key in ours.od_of:
            item.original = ours.od_of[item.key]
            item.how = ours.method.get(item.key, "pair")
    library_start = min((s.va for s in symbols if ":" in s.tag and pe_c.text()[0] <= s.va
                         < pe_c.text()[1]), default=pe_c.text()[1])
    funclets = map_section(candidate_path.with_suffix(".map"), ".text$x")
    pieces_c = code_pieces(pe_c, relocs_c, library_start, pe_c.text()[1])
    pieces_o = code_pieces(pe_o, relocs_o, ORIGINAL_LIBRARY_START, pe_o.text()[1])
    publics_by_va = sorted(((s.va, s) for s in symbols if ":" in s.tag), key=lambda row: row[0])
    keys = [va for va, _s in publics_by_va]
    library_items = []
    for va, end, _body in pieces_c:
        if funclets and funclets[0] <= va < funclets[1]:
            name, tag = "(exception funclet)", ".text$x"
        else:
            i = bisect.bisect_right(keys, va) - 1
            name, tag = (publics_by_va[i][1].name, publics_by_va[i][1].tag) if i >= 0 \
                else (f"{va:#x}", "library:?")
        library_items.append(Item(va, end, [name], tag))
    matched = matched_pieces([hashlib.sha1(b).digest() for _v, _e, b in pieces_c],
                             [hashlib.sha1(b).digest() for _v, _e, b in pieces_o])
    covered_o = set()
    for i, j in matched:
        library_items[i].original, library_items[i].original_end = pieces_o[j][0], pieces_o[j][1]
        library_items[i].how = "bytes"
        covered_o.add(j)
    absent_library = [(pieces_o[j][0], pieces_o[j][1]) for j in range(len(pieces_o))
                      if j not in covered_o]
    for item in code:
        if item.original is not None:
            item.original_end = od.functions[item.original].end \
                if item.original in od.functions else item.original + item.size
    code += library_items

    placed = [item for item in code if item.original is not None]
    breaks = order_breaks([(item.va, item.original) for item in placed])
    report.counts["code-order"] = len(breaks)
    ordered = sorted(placed, key=lambda item: item.va)
    for i in breaks:
        before, after = ordered[i - 1], ordered[i]
        report.details["code-order"].append(
            f"{after.va:#x} {after.unit} {after.names[0]} (original {after.original:#x}) follows "
            f"{before.unit} {before.names[0]} (original {before.original:#x})")
    covered = {item.original for item in placed}
    absent = [(va, od.functions[va].end) for va in od.starts
              if ORIGINAL_FIRST_BODY <= va < ORIGINAL_LIBRARY_START and va not in covered]
    report.counts["code-absent-game"] = sum(end - va for va, end in absent)
    report.counts["code-absent-library"] = sum(end - va for va, end in absent_library)
    report.counts["code-absent"] = (report.counts["code-absent-game"]
                                    + report.counts["code-absent-library"])
    unplaced = [item for item in code if item.original is None and item.size > 0]
    report.counts["code-unplaced"] = sum(item.size for item in unplaced)
    by_unit = Counter()
    for item in unplaced:
        by_unit[item.library or item.unit] += item.size
    report.details["code-unplaced"] = [f"{unit}: {size:,} B" for unit, size in by_unit.most_common()]
    by_name = Counter()
    for item in unplaced:
        by_name[f"{item.library or item.unit} {item.names[0]}"] += item.size
    report.details["code-unplaced-names"] = [f"{name}: {size:,} B"
                                             for name, size in by_name.most_common()]
    report.details["code-absent"] = _absent_runs(absent, od, ours, 0)
    report.details["code-absent-library"] = _library_runs(absent_library, 0)

    # --- named data
    def data_section(pe):
        return lambda va: next((s for s in pe.sections if not s[5] & 0x20000000
                                and s[0] in (".rdata", ".data")
                                and s[1] <= va < s[1] + max(s[2], s[4])), None)
    data_items = group(symbols, data_section(pe_c))
    data_of = {}
    for va, key in ours.data.items():
        data_of.setdefault(key, va)
    for item in data_items:
        for name in item.names:
            key = pairing_key(item.unit, name, names) if item.library is None else name
            if key in data_of:
                item.original = data_of[key]
                break
    placed_data = [item for item in data_items if item.original is not None]

    # --- anchors: functions, data, import slots, jump slots
    anchors = {}
    for item in [*placed, *placed_data]:
        anchors.setdefault(item.original, item.va)
    by_name_o = defaultdict(list)
    for slot, name in pe_o.imports.items():
        by_name_o[name].append(slot)
    for slot, name in pe_c.imports.items():
        if len(by_name_o.get(name, ())) == 1:
            anchors.setdefault(by_name_o[name][0], slot)
    to_original = {item.va: item.original for item in placed}
    slots_by_target = defaultdict(list)
    for slot, target in slots_o:
        slots_by_target[target].append(slot)
    # the jumps in table order, each reaching its body's original address:
    # the longest common run says how much of the order agrees
    agree = len(matched_runs([to_original.get(t, ("candidate", t)) for _s, t in slots_c],
                             [t for _s, t in slots_o]))
    used = Counter()
    for slot_c, target_c in slots_c:
        target = to_original.get(target_c)
        candidates = slots_by_target.get(target, ())
        if used[target] < len(candidates):
            anchors.setdefault(candidates[used[target]], slot_c)
            used[target] += 1
    report.counts["ilt-slots"] = len(slots_o) - agree
    report.counts["ilt-same"] = agree
    original = exe_diff.Image.read(original_bytes)
    candidate = exe_diff.Image.read(candidate_bytes)
    mapping = exe_diff.Mapping(sorted(anchors.items()), original, candidate)

    differing = fields = 0
    worst = []
    for item in placed:
        d, f = compare_bytes(mapping, original, candidate, item.original, item.original_end,
                             item.va, item.end, relocs_o, relocs_c)
        differing += d
        fields += f
        if d:
            worst.append((d, item))
    report.counts["code-differing"] = differing
    report.counts["code-fields"] = fields
    worst.sort(key=lambda row: -row[0])
    report.details["code-differing"] = [
        f"{item.unit} {item.names[0]} original {item.original:#x}: {d:,} B"
        for d, item in worst]
    differing = fields = 0
    worst = []
    for item in placed_data:
        # a named item extends to the next public; the uninitialized tail compares as zeros
        size = min(item.size, 0x1000)
        d, f = compare_bytes(mapping, original, candidate, item.original, item.original + size,
                             item.va, item.va + size, relocs_o, relocs_c)
        differing += d
        fields += f
        if d:
            worst.append((d, item))
    report.counts["data-differing"] = differing
    report.counts["data-fields"] = fields
    worst.sort(key=lambda row: -row[0])
    report.details["data-differing"] = [
        f"{item.unit} {item.names[0]} original {item.original:#x}: {d:,} B" for d, item in worst]
    report.counts["code-placed"] = len(placed)
    report.counts["code-items"] = len(code)
    report.counts["data-placed"] = len(placed_data)
    report.counts["library-placed"] = sum(1 for item in library_items if item.original is not None)
    return report


def _absent_runs(absent, od, ours, limit) -> list[str]:
    """Runs of consecutive absent original functions, longest first, with
    the paired neighbours that bound them."""
    starts = od.starts
    index = {va: i for i, va in enumerate(starts)}
    runs = []
    current = None
    for va, end in absent:
        i = index[va]
        if current and index[current[1]] == i - 1:
            current[1] = va
            current[2] = end
            current[3] += end - va
            current[4] += 1
        else:
            current = [va, va, end, end - va, 1]
            runs.append(current)
    runs.sort(key=lambda run: -run[3])
    rows = []
    for start, _last, end, size, count in runs[:limit if limit > 0 else None]:
        i = index[start]
        left = ours.od_name.get(starts[i - 1], "-") if i else "-"
        rows.append(f"{start:#x}..{end:#x} {count} bodies {size:,} B after {left}")
    return rows


def map_section(path: Path, name: str) -> tuple[int, int] | None:
    """[start, end) VAs of a section contribution group the map lists
    (`0001:00390bc0 0001b7c6H .text$x  CODE`)."""
    import re
    base = None
    rows = {}
    for line in path.read_text(encoding="latin-1").splitlines():
        found = re.match(r"\s*Preferred load address is ([0-9a-f]+)", line)
        if found:
            base = int(found[1], 16)
        found = re.match(r"\s*([0-9a-f]{4}):([0-9a-f]{8}) ([0-9a-f]{8})H (\S+)", line)
        if found:
            rows[found[4]] = (int(found[1], 16), int(found[2], 16), int(found[3], 16))
        if "Publics by Value" in line:
            break
    if base is None or name not in rows:
        return None
    section, offset, size = rows[name]
    # sections start at 0x1000 and follow each other page-aligned; only the
    # code section (0001) is asked for
    start = base + 0x1000 * section + offset
    return start, start + size


def code_pieces(pe, relocs: set[int], lo: int, hi: int) -> list[tuple[int, int, bytes]]:
    """(start, end, masked bytes) of the code in [lo, hi), cut after every
    return and unconditional jump and at INT3 fill: library members and
    exception funclets carry no names or frames, and these cuts fall at the
    same places in two links of the same code. Relocated fields and call or
    jump displacements are zeroed."""
    import capstone
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    at = pe.offset(lo)
    data = pe.data[at:at + hi - lo]
    pieces = []
    k = 0
    while k < len(data):
        if data[k] == 0xCC:
            k += 1
            continue
        start = k
        body = bytearray()
        done = False
        while not done and k < len(data):
            decoded = False
            # a window, not the rest of the region: slicing it whole each time is quadratic
            for address, size, mnemonic, _ops in md.disasm_lite(data[k:k + 0x1000], lo + k):
                decoded = True
                raw = bytearray(data[address - lo:address - lo + size])
                for r in range(address - 3, address + size):
                    if r in relocs:
                        first = max(r, address) - address
                        last = min(r + 4 - address, size)
                        raw[first:last] = bytes(last - first)
                if mnemonic in ("call", "jmp") and size == 5 and raw[0] in (0xE8, 0xE9):
                    raw[1:5] = bytes(4)
                body += raw
                k = address - lo + size
                if mnemonic in ("ret", "retn", "jmp", "int3") or k >= len(data) or data[k] == 0xCC:
                    done = True
                    break
            if not decoded:
                done = True
        if k == start:          # undecodable byte
            k += 1
            body = bytearray(data[start:k])
        pieces.append((lo + start, lo + k, bytes(body)))
    return pieces


def _library_runs(absent: list[tuple[int, int]], limit: int) -> list[str]:
    """Runs of absent original library pieces (adjacent but for fill)."""
    runs = []
    for va, end in sorted(absent):
        if runs and va - runs[-1][1] < 16:
            runs[-1][1] = end
            runs[-1][2] += end - va
        else:
            runs.append([va, end, end - va])
    runs.sort(key=lambda run: -run[2])
    return [f"{va:#x}..{end:#x} library or funclet code {size:,} B"
            for va, end, size in runs[:limit if limit > 0 else None]]


def _predicted_first_body() -> tuple[int, int] | None:
    """(first body, object jumps) of `homm3 odbuild layout`'s last run."""
    path = ob.OUT / "layout.tsv"
    if not path.is_file():
        return None
    lines = path.read_text().splitlines()
    if len(lines) < 2:
        return None
    columns = lines[0].split("\t")
    jumps = 0
    first = None
    for line in lines[1:]:
        row = dict(zip(columns, line.split("\t")))
        if row["predicted"] == "-":
            continue
        if first is None:
            first = int(row["predicted"], 16)
        jumps += int(row["jumps"])
    return (first, jumps) if first is not None else None


# ------------------------------------------------------------------ output ---

def remaining_summary(counts: dict[str, int]) -> str:
    left = [text.format(counts[key]) for key, text in REMAINING if counts.get(key, 0)]
    if not left:
        return "identical to the original."
    return "not identical to the original yet. Left to fix: " + "; ".join(left) + "."


def render(report: Report, limit: int) -> list[str]:
    from homm3.verify import link_diff
    c = report.counts
    lines = [f"[odbuild exe-diff] {remaining_summary(c)}", ""]
    lines.append("header fields that differ (original -> candidate):" if report.headers
                 else "header fields: identical")
    lines += [f"  {name}: {_show(a)} -> {_show(b)}" for name, a, b in report.headers]
    lines += [f"  rich {row}" for row in report.rich]
    lines.append("")
    lines.append("segments, same file offset (identical / compared; raw size; virtual size):")
    for row in link_diff.file_figures(report.figures):
        share = 100.0 * row["same"] / row["bytes"] if row["bytes"] else 100.0
        vsize = (f"; vsize {row['vsize']:,} / {row['candidate-vsize']:,}" if "vsize" in row else "")
        lines.append(f"  {row['name']:8} {row['same']:>10,} / {row['bytes']:<10,} "
                     f"{share:6.2f}%  raw {row['size']:,} / {row['candidate']:,}{vsize}")
    lines.append("")
    predicted = ""
    if "predicted-first-body" in c:
        predicted = (f"; `odbuild layout` predicts {c['predicted-jumps']:,} jumps and "
                     f"{c['predicted-first-body']:#x}")
    lines.append(f"jump table: {c['candidate-jumps']:,} jumps (original {ORIGINAL_JUMPS:,}), "
                 f"first body {c['first-body']:#x} (original {ORIGINAL_FIRST_BODY:#x}"
                 f"{predicted}); {c['ilt-same']:,} of the original's jumps in its order")
    lines.append(f"code: {c['code-placed']:,} of {c['code-items']:,} contributions identified "
                 f"({c['library-placed']:,} library members by bytes); "
                 f"{c['code-order']:,} order breaks, {c['code-absent']:,} B absent, "
                 f"{c['code-unplaced']:,} B unplaced, {c['code-differing']:,} B differing, "
                 f"{c['code-fields']:,} address fields elsewhere")
    lines.append(f"data: {c['data-placed']:,} named items identified; "
                 f"{c['data-differing']:,} B differing, {c['data-fields']:,} address fields elsewhere")
    lines.append(f"relocations: {c['relocations']:,} (original {c['original-relocations']:,})")
    for kind in ("code-order", "code-absent", "code-absent-library", "code-unplaced",
                 "code-unplaced-names", "code-differing", "data-differing", "imports",
                 "resources"):
        rows = report.details.get(kind)
        if rows:
            lines.append("")
            lines.append(f"{kind}:")
            lines += [f"  {row}" for row in rows[:limit if limit > 0 else None]]
    return lines


def _show(value) -> str:
    return f"{value:#x}" if isinstance(value, int) else str(value)


STATE_HEADER = ("# The last `homm3 odbuild exe-diff --write-state` of the Chinese SoD\n"
                "# candidate (`homm3 odbuild link`) against the original: the remaining-work\n"
                "# counts and the `file:` rows (each PE segment at the same file offset,\n"
                "# `file:measured` the date) that `homm3 odbuild score --write-readme`\n"
                "# renders. Not a gate.\n"
                "region\tcount\n")


def write_state(report: Report, path: Path = STATE) -> None:
    rows = {**{key: report.counts.get(key, 0) for key, _text in REMAINING},
            **{key: report.counts[key] for key in ("candidate-jumps", "first-body", "ilt-same",
                                                   "code-placed", "code-items")
               if key in report.counts},
            **report.figures}
    path.write_text(STATE_HEADER + "".join(f"{k}\t{v}\n" for k, v in rows.items()))


def read_state(path: Path = STATE) -> dict[str, int]:
    from homm3.verify.link_diff import read_ceiling
    return read_ceiling(path)


def readme_lines(state: dict[str, int]) -> tuple[str, list[str]] | None:
    """(the README's whole-executable bullet, its segment table) from a
    recorded state (`--write-state`); None before the first measurement."""
    from homm3.match.status import _md_table
    from homm3.verify import link_diff
    figures = link_diff.file_figures(state)
    if not any(row["name"] == "file" for row in figures):
        return None
    measured = state.get(f"{link_diff.FILE_PREFIX}measured", 0)
    date = (f"{measured // 10000:04d}-{measured // 100 % 100:02d}-{measured % 100:02d}"
            if measured else "undated")
    bullet = (f"- Whole executable — {remaining_summary(state)} Last linked {date} "
              "(`homm3 odbuild link`, compared by `homm3 odbuild exe-diff`).")
    table = [["Segment", "Identical bytes", "Identical", "Raw size (original / ours)",
              "Virtual size (original / ours)"]]
    for row in figures:
        share = link_diff._pct_text(100.0 * row["same"] / row["bytes"]) if row["bytes"] else "-"

        def pair(a, b):
            return f"{a:,} / {b:,}" + ("" if a == b else " (differs)")
        table.append([f"`{row['name']}`" if row["name"] != "file" else "whole file",
                      f"{row['same']:,} / {row['bytes']:,}", share,
                      pair(row["size"], row["candidate"]),
                      pair(row["vsize"], row["candidate-vsize"]) if "vsize" in row else ""])
    note = ("The linked candidate against the original, each PE segment byte for byte at "
            "the same file offset (a size or position difference shifts every byte behind "
            "it), the original's no-CD edits reverted to LINK's bytes:")
    return bullet, [note, "", *_md_table(table, "lrrrr")]


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(prog="homm3 odbuild exe-diff", description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--candidate", type=Path, default=ob.OUT / "exe/Heroes3.candidate.exe")
    parser.add_argument("--limit", type=int, default=20, help="detail rows per kind (0: all)")
    parser.add_argument("--write-state", action="store_true",
                        help=f"record the figures in {STATE.relative_to(ROOT)}")
    args = parser.parse_args(argv)
    if not args.candidate.is_file() or not args.candidate.with_suffix(".map").is_file():
        parser.error(f"{args.candidate}: no candidate and map; run `homm3 odbuild link`")
    report = measure(args.candidate, args.limit)
    lines = render(report, args.limit)
    print("\n".join(lines))
    DETAILS.parent.mkdir(parents=True, exist_ok=True)
    DETAILS.write_text("\n".join(render(report, 0)) + "\n")
    print(f"\n[odbuild exe-diff] every detail row -> {DETAILS.relative_to(ROOT)}")
    if args.write_state:
        write_state(report)
        print(f"[odbuild exe-diff] -> {STATE.relative_to(ROOT)}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

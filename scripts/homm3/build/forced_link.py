"""homm3.build.forced_link - the forced link: our objects in retail's order.

    homm3 --image h3ccmped link --forced            # every kind of move
    homm3 --image h3ccmped link --forced text,fold  # only some kinds

The stock link (`homm3 link`) is LINK's own layout of the compiled objects
and stays the image's candidate. This step is a separate output that asks
how far LINK gets when it is told retail's order. It never writes a byte
LINK did not write from our objects:

* `text`, `data`: inside each of our objects (and of the members of the
  image's own archives), the section headers of each section name in
  `.text`/`.text$x` and in `.data`/`.rdata`/`.rdata$r`/`.xdata$x` are
  permuted into the order of their retail addresses, among the places that
  name already holds (homm3.build.layout_probe). An associative section
  stays behind its parent. Section bodies, relocations and symbols stay as
  compiled; LINK lays the sections of one name out in header order.
* `bss`: inside an object's plain `.bss` (which has no bytes), each symbol
  gets the offset its retail address implies relative to the object's
  lowest one, and the section's size reaches to where retail starts the
  next contribution (the alignment space that order needs).
* `fold`: for each /OPT:ICF group, the copy retail keeps is marked by its
  NumberOfLinenumbers, and LINK runs as the copy whose comparator breaks
  ties of its own key by that count (homm3.build.icf_order). The copy is
  read once, from the stock link: the member whose object surrounds the
  retail body that retail's references reach (homm3.verify.icf_survivors),
  or, for the toolchain libraries' members, the one that lies between
  retail's neighbours of the body (`placed_survivors`).
* `checksum`: which identical bodies LINK folds at all follows the
  checksums VC6 wrote, and VC6 adds to a section's checksum the new names
  of what it emits next, so the checksum follows the compiler's emission
  order, which the moves above do not recompute. Where LINK's fold groups
  differ from the bodies retail keeps, every member of the groups involved
  gets one checksum per retail body (`checksum_rows`); a body retail shares
  with a toolchain library member takes that member's checksum. A member
  that retail folds with a copy of another COMDAT selection (an inline and
  an out-of-line definition, which LINK never folds) cannot be stated and
  is listed: that is a source difference.

Every other input is read unchanged, and LINK still decides folding,
layout, padding and relocation. No byte of the output comes from the
retail executable.

The rows come from the placement link-diff makes of the previous link
(retail addresses by claim, placement, reference and layout), so the step
links a few rounds: the stock link, then each round's plan from the last
round's map and /VERBOSE log, until the plan stops changing. Each round
is kept in build/<image>/exe/forced/round<N>/; the plan is plan.tsv and
survivors.tsv there, and the last round is copied to
build/<image>/exe/forced/<image>.forced.exe. The step prints the bytes that
differ from the retail executable per section, after each round.
"""
from __future__ import annotations

import os
import shutil
import sys
from pathlib import Path

from homm3.core.cc_wrap import HOMM3_DIR
from homm3.core.images import path as _image_path

KINDS = ("text", "data", "bss", "fold", "checksum")
ROUNDS = 5


def _view(rsp: Path, folder: Path) -> Path:
    """`folder` holding (as links) every object the link's response file
    names: the copies of a forced round and the unchanged compiled ones."""
    if folder.is_dir():
        shutil.rmtree(folder)
    folder.mkdir(parents=True)
    for line in rsp.read_text().splitlines():
        entry = line.strip().strip('"')
        if entry.lower().endswith(".obj"):
            from homm3.verify.icf_survivors import _unwine
            source = Path(_unwine(entry)).resolve()
            (folder / source.name).symlink_to(source)
    return folder


def _fresh(exe: Path) -> bool:
    """True when the stock round's link is newer than the objects it read."""
    rsp = exe.with_suffix(".objs.rsp")
    if not (exe.is_file() and rsp.is_file() and exe.with_suffix(".link.log").is_file()):
        return False
    from homm3.verify.icf_survivors import _unwine
    from homm3.core.images import path as image_path
    objects = [Path(_unwine(line.strip().strip('"'))) for line in rsp.read_text().splitlines()
               if line.strip().strip('"').lower().endswith(".obj")]
    base = HOMM3_DIR / image_path("build/objdiff/base")
    newest = max([p.stat().st_mtime for p in objects if p.is_file()]
                 + [p.stat().st_mtime for p in base.glob("*.obj")])
    return exe.stat().st_mtime > newest


def placement(candidate: Path, objs_dir: Path):
    """link-diff's placement of `candidate` linked from `objs_dir`:
    (retail image, contributions, uninitialized slots), the passes of
    homm3.verify.link_diff.measure up to the `.bss` slots."""
    from homm3.build.link import retail_line
    from homm3.core import common
    from homm3.core.cc_wrap import msvc_dir
    from homm3.verify import link_diff as ld
    retail = common.load_image()[0].data
    expected = ld.Pe.read(ld.link_view(bytes(retail), ld.read_edits())[0])
    linked = ld.Pe.read(candidate.read_bytes())
    symbols = ld.read_map(candidate.with_suffix(".map"))
    line = retail_line()
    lib_dirs = [candidate.parent, *[HOMM3_DIR / f for f in (line.libpaths if line else ())],
                msvc_dir() / "lib"]
    identities = ld.Identities(lib_dirs)
    contribs = ld.contributions(symbols, identities, objs_dir, lib_dirs)
    ld.import_thunks(contribs, symbols, identities, linked)
    ld.place_candidate(contribs, linked)
    ld.pair_initializers(contribs, symbols, identities, expected, linked)
    ld.place_handlers(contribs, expected, linked)
    ld.place_cleanups(contribs, expected, linked)
    ld.propagate(contribs, expected, linked)
    ld.place_literals(contribs, expected, linked)
    while ld.place_referenced(contribs, expected, linked) \
            + ld.place_siblings(contribs, expected, linked, identities.runtime_libraries) \
            + ld.place_between(contribs, expected, linked):
        ld.propagate(contribs, expected, linked)
    ld.unpaired_initializers(contribs, symbols, identities, expected, linked)
    _n, _d, slots = ld.place_uninitialized(contribs, expected, linked, identities)
    return expected, contribs, slots


def _member(tag: str) -> str:
    """The object file of a map tag: `Campaign.obj`, or the member of one
    of the image's own archives (`Libraries:font.obj`)."""
    return tag.rsplit(":", 1)[-1]


def order_rows(contribs: dict, kinds: tuple[str, ...], originals: Path) -> list[str]:
    """`text` and `data` rows: in each object as compiled (in `originals`),
    the sections of one name in the order of their retail addresses, among
    the places they hold; a section without a retail address keeps its place.

        as compiled   [A][x][B][C]       retail   ..[A]..[C]..[B]..
        wanted        [A][x][C][B]       rows     x after A, C after x,
                                                  B after C
    Rows go to the objects whose order differs."""
    from homm3.build.layout_probe import SECTION_KINDS, section_symbols
    from homm3.compare.canonicalize import CoffObject
    from homm3.verify.link_diff import COMMON_TAG
    groups = tuple(name for kind in kinds if kind in SECTION_KINDS
                   for name in SECTION_KINDS[kind])
    retail: dict[str, dict[str, int]] = {}
    for (tag, index), c in contribs.items():
        if tag == COMMON_TAG or c.retail is None or c.obj is None \
                or not (originals / _member(tag)).is_file():
            continue
        label = section_symbols(c.obj, groups).get(index)
        if label:
            retail.setdefault(tag, {})[label] = c.retail
    rows = []
    for tag in sorted(retail):
        compiled = CoffObject((originals / _member(tag)).read_bytes())
        labels = section_symbols(compiled, groups)
        by_name: dict[str, list[int]] = {}
        for section in compiled.sections:
            if section.index in labels:
                by_name.setdefault(section.name, []).append(section.index)
        for members in by_name.values():
            placed = [k for k in members if labels[k] in retail[tag]]
            moved = iter(sorted(placed, key=lambda k: (retail[tag][labels[k]], k)))
            wanted = [next(moved) if labels[k] in retail[tag] else k for k in members]
            if wanted == members:
                continue
            unit = _member(tag).removesuffix(".obj")
            name = next(s.name for s in compiled.sections if s.index == members[0])
            kind = next(k for k in SECTION_KINDS if name in SECTION_KINDS[k])
            rows += [f"{unit}\t{kind}\t{labels[b]}\tafter\t{labels[a]}"
                     for a, b in zip(wanted, wanted[1:])]
    return rows


def bss_rows(slots, originals: Path) -> list[str]:
    """`bss` rows: the symbols of each object's plain `.bss` at the offsets
    their retail addresses give relative to the lowest of them, and the
    section as long as retail's gap to the next contribution, so that LINK
    puts that one where retail has it.

        compiled   [a......][b.][c..]|next      retail  [c..][a......][b.]..|next
        rows       c at 0, a at len(c), b at len(c) + len(a); size up to next
    An object with a symbol retail does not place keeps its layout."""
    from homm3.build.layout_probe import LNK_COMDAT
    from homm3.compare.canonicalize import CoffObject
    every: dict[int, list] = {}
    for slot in slots:
        every.setdefault(id(slot.owner), []).append(slot)
    order = sorted(every.values(), key=lambda group: group[0].owner.candidate)
    starts = [min((s.retail for s in group if s.retail is not None), default=None)
              for group in order]
    rows = []
    for k, group in enumerate(order):
        c = group[0].owner
        if c.obj is None or c.section.characteristics & LNK_COMDAT \
                or not (originals / _member(c.tag)).is_file():
            continue
        named = [s for s in group if s.name and any(
            sym.name == s.name and sym.section == c.section.index and sym.value == s.offset
            for sym in c.obj.symbols.values())]
        if not named or any(s.retail is None for s in named):
            continue
        base = min(s.retail for s in named)
        compiled = CoffObject((originals / _member(c.tag)).read_bytes())
        bss = next(x for x in compiled.sections if x.name == ".bss"
                   and not x.characteristics & LNK_COMDAT)
        offsets = {sym.name: sym.value for sym in compiled.symbols.values()
                   if sym.section == bss.index}
        if all(offsets.get(s.name) == s.retail - base for s in named):
            continue
        unit = _member(c.tag).removesuffix(".obj")
        rows += [f"{unit}\tbss\t{s.name}\tat\t{s.retail - base:#x}"
                 for s in sorted(named, key=lambda s: s.retail)]
        # where the next contribution starts in retail: the first later one
        # retail places, less what lies between them (unplaced contributions
        # keep their own sizes)
        later = next((j for j in range(k + 1, len(order)) if starts[j] is not None), None)
        following = None if later is None or k + 1 >= len(order) else \
            starts[later] - (order[later][0].owner.candidate - order[k + 1][0].owner.candidate)
        last = max(s.retail - base for s in named)
        if following is not None and following - base > last:
            size = following - base
        else:
            size = max(bss.raw_size, max(s.retail - base + s.size for s in named))
        if size != bss.raw_size:
            rows.append(f"{unit}\tbss\t.bss\tsize\t{size:#x}")
    return rows


def checksum_rows(contribs: dict, originals: Path) -> tuple[list[str], list[str]]:
    """`checksum` rows: for the code COMDATs whose fold groups in the linked
    candidate differ from the bodies retail keeps, one checksum per retail
    body, so that LINK folds exactly the members retail folds.

        candidate bodies   X = {a, b, c}      Y = {d}
        retail bodies      P = {a, b}         Q = {c, d}
        rows               a, b: ck(P)        c, d: ck(Q)
    A retail body that a toolchain library member holds keeps that member's
    checksum (the library is not ours to change). Returns (rows, notes); a
    retail body whose members have more than one COMDAT selection is a note."""
    import struct
    from homm3.build.layout_probe import LNK_COMDAT, section_symbols
    from homm3.build.link import game_objects
    from homm3.compare.canonicalize import SYMBOL_SIZE
    from homm3.verify.link_diff import COMMON_TAG
    ours = {name.lower() for name in game_objects()[1]}

    def record(c):
        """(selection, checksum) of a contribution's section."""
        for sym in c.obj.symbols.values():
            if sym.section == c.section.index and sym.storage_class == 3 and sym.aux_count \
                    and sym.name == c.section.name and sym.value == 0:
                _l, _r, _n, check, _num, selection = struct.unpack_from(
                    "<IHHIHB", c.obj.data, sym.offset + SYMBOL_SIZE)
                return selection, check
        return None, None

    code = [(key, c) for key, c in contribs.items()
            if key[0] != COMMON_TAG and c.obj is not None and c.code and not c.uninitialized
            and c.candidate is not None and c.retail is not None
            and c.section.characteristics & LNK_COMDAT]
    by_candidate: dict[int, list] = {}
    by_retail: dict[int, list] = {}
    for key, c in code:
        by_candidate.setdefault(c.candidate, []).append((key, c))
        by_retail.setdefault(c.retail, []).append((key, c))
    involved = {c.retail for _k, c in code
                if len({x.retail for _y, x in by_candidate[c.candidate]}) > 1
                or len({x.candidate for _y, x in by_retail[c.retail]}) > 1}
    rows, notes = [], []
    for address in sorted(involved):
        members = by_retail[address]
        records = {key: record(c) for key, c in members}
        library = [records[key][1] for key, _c in members
                   if ":" in key[0] and key[0].split(":", 1)[0].lower() not in ours
                   and records[key][1]]
        value = library[0] if library else ((address * 2654435761) & 0xFFFFFFFF) | 1
        if len({records[key][0] for key, _c in members}) > 1:
            notes.append(f"{address + 0x400000:#x}: retail folds definitions of COMDAT "
                         f"selections {sorted({records[k][0] for k, _c in members})}: "
                         + ", ".join(sorted({c.name for _k, c in members}))[:200])
        for (tag, index), c in members:
            if not (originals / _member(tag)).is_file():
                continue
            label = section_symbols(c.obj, (c.section.name,)).get(index)
            if label is None:
                continue
            unit = _member(tag).removesuffix(".obj")
            rows.append(f"{unit}\tchecksum\t{label}\tset\t{value:#010x}")
    return sorted(set(rows)), notes


def plan(candidate: Path, kinds: tuple[str, ...], survivors: bool = True):
    """(plan rows, fold survivors, notes) from the link that wrote
    `candidate` with /VERBOSE (its .link.log and .objs.rsp beside it);
    without `survivors` only the rows."""
    from homm3.verify.icf_survivors import VerboseLink, survivor_table
    rsp = candidate.with_suffix(".objs.rsp")
    log = candidate.with_suffix(".link.log")
    objs_dir = _view(rsp, candidate.parent / "objects")
    _expected, contribs, slots = placement(candidate, objs_dir)
    originals = HOMM3_DIR / _image_path("build/objdiff/base")
    rows = order_rows(contribs, kinds, originals)
    if "bss" in kinds:
        rows += bss_rows(slots, originals)
    table, notes = [], []
    if "checksum" in kinds:
        more, notes = checksum_rows(contribs, originals)
        rows += more
    if "fold" in kinds and survivors:
        placed = sorted({(c.retail, c.candidate, c.size, False) for c in contribs.values()
                         if c.candidate is not None and c.retail is not None
                         and not c.uninitialized})
        verbose = VerboseLink.read(log, rsp)
        table, notes = survivor_table(verbose, rsp, candidate, placed)
        table, more = placed_survivors(verbose, table, contribs)
        notes += more
        if "checksum" in kinds:
            table = single_survivors(table, contribs)
    return rows, table, notes


def single_survivors(table: list, contribs: dict) -> list:
    """`table` with one row per retail body. The stock link's groups are
    the survivor table's, and where `checksum` rows join two of them into
    the one body retail keeps, both marked copies would tie: the row whose
    object's placed code surrounds the body stays.

        stock groups  {a1, b1} -> row a1     {c2} -> row c2   (both at R)
        retail body R lies in a's range      kept: a1"""
    from homm3.verify.link_diff import COMMON_TAG
    holders: dict[int, int] = {}
    for c in contribs.values():
        if c.code and c.candidate is not None:
            holders[c.candidate] = holders.get(c.candidate, 0) + 1
    spans: dict[str, list[int]] = {}     # from the bodies no fold shares
    for (tag, _index), c in contribs.items():
        if tag != COMMON_TAG and c.code and c.retail is not None \
                and holders.get(c.candidate) == 1:
            span = spans.setdefault(tag.lower(), [c.retail, c.retail])
            span[0], span[1] = min(span[0], c.retail), max(span[1], c.retail)

    def tag(module: str) -> str:
        if module.endswith(")") and "(" in module:
            library, member = module[:-1].split("(", 1)
            return f"{library.removesuffix('.lib').removesuffix('.LIB')}:{member}".lower()
        return module.lower()

    by_body: dict[int, list] = {}
    for row in table:
        by_body.setdefault(row.retail, []).append(row)
    out = []
    for address, rows in by_body.items():
        if len(rows) > 1:
            inside = [r for r in rows if (span := spans.get(tag(r.module)))
                      and span[0] <= address - 0x400000 <= span[1]]
            rows = inside[:1] or rows[:1]
        out += rows
    return out


def placed_survivors(link, table: list, contribs: dict) -> tuple[list, list[str]]:
    """`table` with each group's member chosen by its place: the member that
    lies, in LINK's layout order (section name, module, section number),
    between the bodies retail has right before and after the group's.

        retail      [prev .. A][group body][next .. B]
        members     A.obj#12   B.obj#3   C.obj#40      A.obj#7 < #12 < A.obj#20
        survivor    the one member between prev and next

    Only the toolchain libraries' members are weighed, as neighbours and as
    survivors: their order is retail's own, where our objects' order is
    what the forced link changes. A body held by one contribution only (no
    fold) is a neighbour, and so is each survivor chosen, in retail address
    order. Of several members between the neighbours the one
    config/retail/<image>/runtime-contributions.tsv verifies as the body's
    owner is taken, else the first; a group no library member fits keeps
    the vote's member. MFC's identical stubs interleave its members in
    retail, so the place decides where the vote cannot."""
    import bisect
    from homm3.build.icf_order import Survivor
    from homm3.build.layout_probe import section_symbols
    from homm3.build.link import game_objects
    from homm3.core.tsv import read as read_tsv
    from homm3.verify.link_diff import COMMON_TAG
    order = {m.name.lower(): k for k, m in enumerate(link.modules)}
    ours = {name.lower() for name in game_objects()[1]}

    def module(tag: str) -> str:
        if ":" in tag:
            library, member = tag.split(":", 1)
            return f"{library}.lib({member})".lower()
        return tag.lower()

    def key(tag: str, section) -> tuple | None:
        k = order.get(module(tag))
        return None if k is None else (section.name, k, section.index)

    owners = {(f"{row['library'].lower().removesuffix('.lib')}:{row['member'].lower()}",
               int(row["section"]))
              for row in read_tsv(HOMM3_DIR / _image_path(
                  "config/retail/runtime-contributions.tsv"))[2]
              if row["kind"] == "code" and str(row.get("section", "")).isdigit()}
    holders: dict[int, list] = {}      # every library copy of a retail body
    for (tag, index), c in contribs.items():
        if tag == COMMON_TAG or c.obj is None or not c.code or ":" not in tag \
                or tag.split(":", 1)[0].lower() in ours or c.retail is None \
                or key(tag, c.section) is None:
            continue
        holders.setdefault(c.retail, []).append((key(tag, c.section), tag, c))
    anchors = sorted((rva, held[0][0]) for rva, held in holders.items()
                     if len(held) == 1 and held[0][2].candidate is not None)
    rvas = [rva for rva, _key in anchors]
    by_member = {(r.module.lower(), r.symbol): r for r in table}
    by_modules: dict[frozenset, list[int]] = {}
    for rva, held in holders.items():
        by_modules.setdefault(frozenset(module(tag) for _k, tag, _c in held), []).append(rva)
    groups = []
    for selected, replaced in link.groups:
        members = [selected, *replaced]
        row = next((by_member[(m.lower(), sym)] for sym, m in members
                    if (m.lower(), sym) in by_member), None)
        if row is not None:
            address = row.retail - 0x400000
        else:
            # A group of static COMDATs, which /VERBOSE names `".text"`: the
            # one retail body the group's modules, and only they, share.
            found = by_modules.get(frozenset(m.lower() for _sym, m in members), [])
            if len(found) != 1:
                continue
            address = found[0]
        groups.append((address, members, row))
    # In retail address order, so that a survivor chosen for one group is a
    # neighbour of the next: two groups of identical stubs in one module
    # keep retail's order between them.
    out, notes = list(table), []
    for address, members, row in sorted(groups, key=lambda g: g[0]):
        at = bisect.bisect_left(rvas, address)
        low = anchors[at - 1][1] if at else None
        after = at + (at < len(rvas) and rvas[at] == address)
        high = anchors[after][1] if after < len(anchors) else None
        fits = sorted(((k, tag, c) for k, tag, c in holders.get(address, [])
                       if (low is None or low < k) and (high is None or k < high)
                       and module(tag) in {m.lower() for _sym, m in members}),
                      key=lambda f: f[0])
        if len(fits) > 1:   # the reviewed owner among them, else the first
            notes.append(f"{len(fits)} members fit {address + 0x400000:#x}")
            fits = [f for f in fits if (f[1].lower(), f[2].section.index) in owners] or fits
        if not fits:
            continue
        k, tag, c = fits[0]
        at = bisect.bisect_left(rvas, address)
        rvas.insert(at, address)
        anchors.insert(at, (address, k))
        name = next(m for _sym, m in members if m.lower() == module(tag))
        symbol = section_symbols(c.obj, (c.section.name,)).get(c.section.index)
        if symbol is None or (row and (name.lower(), symbol) == (row.module.lower(), row.symbol)):
            continue
        notes.append(f"placed at {address + 0x400000:#x}: {name} {symbol}"
                     + (f" (vote: {row.module} {row.symbol})" if row else ""))
        out = [r for r in out if r is not row]
        out.append(Survivor(address + 0x400000, name, symbol, c.section.raw_size,
                            c.section.reloc_count))
    return out, notes


def differences(candidate: Path) -> dict[str, int]:
    """Bytes of `candidate` that differ from the retail executable, per
    header and section (file ranges; a size difference counts its bytes)."""
    from homm3.core import common
    from homm3.verify.link_diff import Pe
    want = bytes(common.load_image()[0].data)
    got = candidate.read_bytes()
    retail = Pe.read(want)
    first = min(raw for _n, _r, _v, raw, size in retail.sections if size)
    out = {"headers": sum(a != b for a, b in zip(want[:first], got[:first]))}
    for name, _rva, _vsize, raw, size in retail.sections:
        a, b = want[raw:raw + size], got[raw:raw + size]
        out[name] = sum(x != y for x, y in zip(a, b)) + abs(len(a) - len(b))
    out["file"] = sum(x != y for x, y in zip(want, got)) + abs(len(want) - len(got))
    return out


def _show(label: str, counts: dict[str, int]) -> None:
    parts = ", ".join(f"{k} {v:,}" for k, v in counts.items() if k != "file")
    print(f"[forced] {label}: {counts['file']:,} bytes differ from retail ({parts})")


def run(kinds: tuple[str, ...] = KINDS, rounds: int = ROUNDS) -> int:
    from homm3.build import icf_order
    from homm3.build.link import candidate as candidate_of, main as link
    from homm3.verify.icf_survivors import TABLE_HEADER
    unknown = [k for k in kinds if k not in KINDS]
    if unknown:
        print(f"[forced] unknown kind(s) {', '.join(unknown)}; kinds: {', '.join(KINDS)}",
              file=sys.stderr)
        return 2
    # Every Wine process of the step, the archive builds included, starts
    # the prefix's server in UTC: LINK stamps the header with the server's
    # local time (homm3.build.link.utc_wineserver).
    os.environ["TZ"] = "UTC"
    name = Path(candidate_of()).name.replace(".candidate", ".forced")
    folder = HOMM3_DIR / _image_path("build/exe") / "forced"
    previous = None
    exe = folder / "round0" / name
    if not _fresh(exe) and link(["--out", str(exe), "--", "/VERBOSE"]):
        return 1
    _show("round 0 (stock)", differences(exe))
    survivors = None
    stated: dict[tuple[str, str], str] = {}
    for number in range(1, rounds + 1):
        # The survivors are read once, from the stock link: retail's
        # references to each group's members (homm3.verify.icf_survivors)
        # are only as complete as the placed code that holds them, and the
        # stock link places the most.
        rows, table, notes = plan(exe, kinds, survivors is None)
        survivors = table if survivors is None else survivors
        # A stated checksum stays: once LINK folds as retail does, the
        # placement no longer shows why the member needed it.
        for row in rows:
            unit, kind, label = row.split("\t")[:3]
            if kind == "checksum":
                stated.setdefault((unit, label), row)
        rows = [row for row in rows if row.split("\t")[1] != "checksum"] + sorted(stated.values())
        if rows == previous:
            break
        previous = rows
        here = folder / f"round{number}"
        here.mkdir(parents=True, exist_ok=True)
        (here / "plan.tsv").write_text("".join(f"{row}\n" for row in rows))
        icf_order.write_table(here / "survivors.tsv", survivors, TABLE_HEADER)
        for note in notes:
            print(f"[forced]   {note}")
        exe = here / name
        argv = ["--out", str(exe), "--probe-layout", str(here / "plan.tsv")]
        if survivors:
            argv += ["--fold-survivors", str(here / "survivors.tsv")]
        if link(argv + ["--", "/VERBOSE"]):
            return 1
        _show(f"round {number} ({len(rows)} rows, {len(survivors)} survivors)", differences(exe))
    _view(exe.with_suffix(".objs.rsp"), exe.parent / "objects")
    shutil.copyfile(exe, folder / name)
    shutil.copyfile(exe.with_suffix(".map"), (folder / name).with_suffix(".map"))
    print(f"[forced] {(folder / name).relative_to(HOMM3_DIR)} (from {exe.parent.name}); "
          f"`homm3 verify link-diff --candidate {exe.relative_to(HOMM3_DIR)} --objects "
          f"{(exe.parent / 'objects').relative_to(HOMM3_DIR)}` lists what is left")
    return 0

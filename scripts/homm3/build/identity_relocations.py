"""homm3.build.identity_relocations - compare relocations by proven address.

The stripped retail image names each relocation target once. Where the linker
gave one address several names (identical-code folding, a library section's
alias symbols) or the model names an address by a placeholder, the delinked
target can spell a relocation differently from the candidate although both
reach the same retail address.

This paired pass rewrites a TARGET relocation to the candidate's symbol only
when:

* both relocations sit at the same offset of the same-named function, with
  the same type and matching instruction bytes around the operand;
* the candidate symbol has exactly one proven retail address: a model
  binding or an `address_identities.tsv` row (verified library symbol,
  identical-body fold, import thunk);
* that address plus the candidate addend equals the target symbol's retail
  address plus the target addend (REL32: the same address and inline value).

A same-named global datum with one model-bound address is compared by its
external name when the delinker defines local copies. Both symbols must have
external linkage, and defined symbols must occupy data storage. Unit-specific
evidence must agree with the global binding. Content-named literals keep their proof
rules. Byte-verified library owners also support this comparison (for example
`locale::id` statics). Data definitions and their bytes remain intact.

Unproven names, ambiguous identities and different resolved addresses stay
visible. The candidate symbol is appended to the target's symbol table when
absent; sections, bytes outside the rewritten operands and every other
relocation must stay unchanged.
"""

from __future__ import annotations

import csv
import re
import struct
from pathlib import Path

from homm3.compare import canonicalize as canon

CNT_CODE = 0x00000020
DIR32 = 0x0006
REL32 = 0x0014
PLACEHOLDER = re.compile(r"(?:data|bss|const|vtbl|fn)_([0-9a-fA-F]+)|\$gap_([0-9a-fA-F]+)")


def load_identities(path: Path) -> dict[tuple[str, str], set[int]]:
    """{(unit, name): {rva}} from a generated address_identities.tsv; unit is
    '' for an image-wide identity."""
    out: dict[tuple[str, str], set[int]] = {}
    if not path.is_file():
        return out
    with path.open(newline="") as stream:
        rows = csv.DictReader((line for line in stream if not line.startswith("#")),
                              delimiter="\t")
        for row in rows:
            key = (row.get("unit") or "", row["name"])
            out.setdefault(key, set()).add(int(row["rva"], 0))
    return out


def load_library_names(path: Path) -> frozenset[str]:
    """Names a byte-verified library section defines (proof `library`)."""
    if not path.is_file():
        return frozenset()
    with path.open(newline="") as stream:
        rows = csv.DictReader((line for line in stream if not line.startswith("#")),
                              delimiter="\t")
        return frozenset(row["name"] for row in rows if row.get("proof") == "library")


def resolve_name(name: str, symbol_rvas: dict[str, tuple[int, str]],
                 identities: dict[tuple[str, str], set[int]], unit: str = "") -> int | None:
    """The one retail address `name` is proven at, else None. A unit-scoped
    identity (that compiland's copy of a content-named datum) decides alone."""
    scoped = identities.get((unit, name)) if unit else None
    if scoped:
        return next(iter(scoped)) if len(scoped) == 1 else None
    found = set(identities.get(("", name), ()))
    known = symbol_rvas.get(name)
    if known is not None:
        found.add(known[0])
    if not found:
        match = PLACEHOLDER.fullmatch(name)
        if match:
            found.add(int(match.group(1) or match.group(2), 16))
    return next(iter(found)) if len(found) == 1 else None


LABEL_STORAGE = 6


def eh_thunk_label(coff: canon.CoffObject, symbol) -> bool:
    """A local label in a code `.text$x` section: the candidate's spelling of
    a frame-handler thunk, `$L<n>` with a number the compile chose."""
    if symbol.section <= 0 or symbol.storage_class != LABEL_STORAGE:
        return False
    section = coff.sections[symbol.section - 1]
    return section.name == ".text$x" and bool(section.characteristics & CNT_CODE)


def eh_thunk_address(coff: canon.CoffObject, symbol, owner: str,
                     identities: dict[tuple[str, str], set[int]],
                     unit: str = "") -> int | None:
    """The retail address of `owner`'s frame-handler thunk. The identity is
    keyed by the pushing function (reloc_pairing.eh_thunk_key), never by
    the label's number: after a recompile renumbers the labels, a number
    can name another function's thunk. A table written before that key
    (no `$ehthunk@` row at all) still resolves by the label, as it did."""
    from homm3.delink.reloc_pairing import EH_THUNK_PREFIX, eh_thunk_key
    if not unit:
        return None
    found = identities.get((unit, eh_thunk_key(owner)))
    if not found and not any(name.startswith(EH_THUNK_PREFIX) for _unit, name in identities):
        found = identities.get((unit, symbol.name))
    return next(iter(found)) if found and len(found) == 1 else None


def _pairs(coff: canon.CoffObject):
    ranges = canon._function_ranges(coff)
    names: dict[str, list] = {}
    for rows in ranges.values():
        for _start, _end, symbol in rows:
            names.setdefault(symbol.name, []).append(symbol)
    pairs = {}
    for relocation in coff.relocations:
        if relocation.typ not in (DIR32, REL32):
            continue
        owner = canon._function_owner(ranges, relocation.section, relocation.site)
        if owner is None or len(names.get(owner.name, ())) != 1:
            continue
        pairs[(owner.name, relocation.site - owner.value)] = (relocation, owner.value)
    return pairs


def _context(data: bytes, site: int, start: int) -> bytes:
    """The operand's two preceding instruction bytes, never reaching back
    before the owning function: a site at function offset +1 would otherwise
    compare the previous body's tail (or alignment fill) with a COMDAT that
    starts its section."""
    return data[max(start, site - 2):site]


def _append_symbols(payload: bytearray, coff: canon.CoffObject,
                    new: list[tuple[str, int]]) -> dict[str, int]:
    """Append undefined external symbols; {name: index}."""
    if not new:
        return {}
    strings = bytearray(payload[coff.string_offset + 4:coff.string_offset + coff.string_size])
    records = bytearray()
    indices = {}
    index = coff.symbol_count
    for name, typ in new:
        raw = name.encode("latin-1")
        if len(raw) <= 8:
            field = raw.ljust(8, b"\0")
        else:
            field = struct.pack("<II", 0, 4 + len(strings))
            strings += raw + b"\0"
        records += field + struct.pack("<IhHBB", 0, 0, typ, canon.EXTERNAL_STORAGE, 0)
        indices[name] = index
        index += 1
    tail = struct.pack("<I", 4 + len(strings)) + bytes(strings)
    payload[coff.string_offset:] = bytes(records) + tail
    struct.pack_into("<I", payload, 12, index)
    return indices


def canonicalize(base_payload: bytes, target_payload: bytes,
                 symbol_rvas: dict[str, tuple[int, str]],
                 identities: dict[tuple[str, str], set[int]],
                 unit: str = "", library_names: frozenset[str] = frozenset(),
                 ) -> tuple[bytes, int]:
    base = canon.CoffObject(base_payload)
    target = canon.CoffObject(target_payload)
    base_pairs = _pairs(base)
    target_pairs = _pairs(target)
    rewrites = []                     # (target relocation, base symbol, addend, undefined)
    for key, (trel, tstart) in target_pairs.items():
        brel, bstart = base_pairs.get(key, (None, 0))
        if brel is None or brel.typ != trel.typ:
            continue
        bsym = base.symbols[brel.symbol_index]
        tsym = target.symbols[trel.symbol_index]
        if bsym.name == tsym.name:
            # The delinker may copy one global datum into several local
            # definitions. A unique model data binding (compatible with this
            # unit's identities), or a verified library owner, proves which
            # global address the equal names and addends reference. Keep the
            # data definitions intact and compare the reference by that name.
            binding = symbol_rvas.get(bsym.name)
            proven_global = (
                bsym.section >= 0 and bsym.storage_class == canon.EXTERNAL_STORAGE
                and (bsym.section == 0 or not
                     base.sections[bsym.section - 1].characteristics & CNT_CODE)
                and not bsym.name.startswith(("??_C@", "__real@"))
                and tsym.section > 0 and tsym.storage_class == canon.EXTERNAL_STORAGE
                and not target.sections[tsym.section - 1].characteristics & CNT_CODE
                and binding is not None and binding[1] == "data"
                and resolve_name(bsym.name, symbol_rvas, identities, unit) == binding[0])
            if ((bsym.name in library_names or proven_global) and tsym.section > 0
                    and trel.typ == DIR32
                    and resolve_name(bsym.name, symbol_rvas, identities) is not None
                    and (proven_global or bsym.section <= 0
                         or base.sections[bsym.section - 1].name
                         != target.sections[tsym.section - 1].name)):
                bdata = base.section_bytes(base.sections[brel.section - 1])
                tdata = target.section_bytes(target.sections[trel.section - 1])
                if (brel.site + 4 <= len(bdata) and trel.site + 4 <= len(tdata)
                        and bdata[brel.site:brel.site + 4] == tdata[trel.site:trel.site + 4]
                        and _context(bdata, brel.site, bstart)
                        == _context(tdata, trel.site, tstart)):
                    rewrites.append((trel, bsym, struct.unpack_from("<i", bdata, brel.site)[0],
                                     True))
            continue
        mine = (eh_thunk_address(base, bsym, key[0], identities, unit)
                if eh_thunk_label(base, bsym) else
                resolve_name(bsym.name, symbol_rvas, identities, unit))
        # A delinked unit can name its own admitted literal copy through the
        # emitted COFF name while symbol_rvas names the DATA_COMPGEN owner.
        # The generated unit-copy proof applies to both sides of this pair.
        theirs = resolve_name(tsym.name, symbol_rvas, identities, unit)
        if mine is None or theirs is None:
            continue
        bdata = base.section_bytes(base.sections[brel.section - 1])
        tdata = target.section_bytes(target.sections[trel.section - 1])
        if brel.site + 4 > len(bdata) or trel.site + 4 > len(tdata):
            continue
        badd = struct.unpack_from("<i", bdata, brel.site)[0]
        tadd = struct.unpack_from("<i", tdata, trel.site)[0]
        if trel.typ == REL32:
            if mine != theirs or badd != tadd:
                continue
        elif (mine + badd) & 0xFFFFFFFF != (theirs + tadd) & 0xFFFFFFFF:
            continue
        if _context(bdata, brel.site, bstart) != _context(tdata, trel.site, tstart):
            continue
        rewrites.append((trel, bsym, badd, False))
    if not rewrites:
        return target_payload, 0

    data = bytearray(target_payload)
    existing: dict[tuple[str, bool], int] = {}
    for symbol in target.symbols.values():
        if symbol.storage_class == canon.EXTERNAL_STORAGE:
            existing.setdefault((symbol.name, False), symbol.index)
            if symbol.section == 0:
                existing.setdefault((symbol.name, True), symbol.index)
    wanted = []
    for _trel, bsym, _add, undefined in rewrites:
        if (bsym.name, undefined) not in existing and bsym.name not in dict(wanted):
            wanted.append((bsym.name, bsym.typ))
    appended = _append_symbols(data, target, wanted)
    for name, index in appended.items():
        existing.setdefault((name, False), index)
        existing[(name, True)] = index
    for trel, bsym, badd, undefined in rewrites:
        section = target.sections[trel.section - 1]
        struct.pack_into("<I", data, trel.offset + 4, existing[(bsym.name, undefined)])
        struct.pack_into("<i", data, section.raw_offset + trel.site, badd)

    # Postconditions: topology, unrelated relocations and bytes are unchanged.
    normalized = canon.CoffObject(bytes(data))
    if normalized.section_count != target.section_count or \
            normalized.symbol_count != target.symbol_count + len(wanted):
        raise RuntimeError("identity-relocation normalization changed COFF topology")
    for index, symbol in target.symbols.items():
        if normalized.symbols[index].name != symbol.name or \
                normalized.symbols[index].section != symbol.section:
            raise RuntimeError("identity-relocation normalization changed a symbol")
    changed = {trel.offset: (existing[(bsym.name, undefined)], badd)
               for trel, bsym, badd, undefined in rewrites}
    before = {(r.section, r.site): r for r in target.relocations}
    for row in normalized.relocations:
        original = before[(row.section, row.site)]
        expected = changed.get(original.offset, (original.symbol_index, None))[0]
        if row.symbol_index != expected or row.typ != original.typ:
            raise RuntimeError("identity-relocation normalization changed unrelated relocations")
    for original, now in zip(target.sections, normalized.sections):
        if (original.name, original.raw_size, original.raw_offset, original.reloc_offset,
                original.reloc_count, original.characteristics) != \
                (now.name, now.raw_size, now.raw_offset, now.reloc_offset,
                 now.reloc_count, now.characteristics):
            raise RuntimeError("identity-relocation normalization changed section metadata")
        old = bytearray(target.section_bytes(original))
        new = bytearray(normalized.section_bytes(now))
        for trel, _bsym, _badd, _undefined in rewrites:
            if trel.section == original.index:
                old[trel.site:trel.site + 4] = new[trel.site:trel.site + 4] = bytes(4)
        if old != new:
            raise RuntimeError("identity-relocation normalization changed section bytes")
    return bytes(data), len(rewrites)

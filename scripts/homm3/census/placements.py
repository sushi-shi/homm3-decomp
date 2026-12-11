"""homm3 placements - where the shared units' functions sit in another image.

    homm3 --image h3maped placements [--write] [--check]

A unit the game also compiles spells GAME addresses in its VA() claims. Its
bodies in another image are found from that image's own compile of the same
source (build/<image>/objdiff/base/<unit>.obj, the image's profile):

  1. identity: a compiled function whose bytes, with every relocation field
     masked, equal exactly one census function of the same size (at least
     MIN_FIXED fixed bytes);
  2. references: each placed function's relocations name their referents in
     retail - a REL32 call or jump lands on its callee, a DIR32 operand holds
     its referent's address - so a referenced function defined by an image
     unit is placed at that census start even when its own bytes differ.
     Where a placed body's layout differs from retail's, its DIR32 operands
     pair with the retail function's absolute sites by order, when both
     have the same number and the opcode byte before each agrees. A shared
     unit's `$E` bodies carry the game's compiler-function names
     (`__h3cg$...`, bound by homm3.compare.canonicalize's relocation roles);
  3. vtables: a census vtable whose RTTI class an image unit defines as
     `??_7Class@@6B@`, or a vtable address a placed function stores, places
     every slot symbol of the compiled table at the retail slot's target;
  4. data: a DIR32 reference of a placed function to data an image unit
     defines (globals, string-literal COMDATs) places that datum at the
     retail address less the compiled addend, with the compiled extent.
     A short compiler-generated reference initializer can then be placed
     through its CRT entry, named destination and matching backing word;
     it does not qualify by masked instruction bytes alone;
  5. string literals: a string-literal COMDAT (`??_C@`) whose bytes occur
     at exactly one retail address that retail code references anchors
     every compiled function that references it. A function still unplaced
     whose literals are referenced together by exactly one unclaimed census
     function is placed there, and the literal at its address;
  6. prefixes: a function still unplaced whose masked bytes agree with the
     start of exactly one unclaimed census function for at least
     PREFIX_FIXED fixed bytes, PREFIX_MARGIN more than any other start, is
     placed there (a body whose tail the image's compile changes).

Steps 2 and 3 repeat to a fixpoint after each of steps 1, 5 and 6; steps 5
and 6 never name an address that an earlier step claimed. Functions the image's runtime map names
(statically linked library code) are never placed. A name that reaches two addresses, or an
address that receives two names, is dropped and reported, except an /OPT:ICF
fold: the names that reach only that address, when their compiled bodies
agree byte for byte with the same relocation sites, place the first of them
there, and the comparison pairs the others' references with it. A name
several units compile (a library template) is owned by the first unit whose
body equals retail at its address, masked, else by the first definer: the
linker kept that unit's copy. Internal linkage is per unit: a `static`
function or datum whose decorated name another unit also defines (bitmap24's
RGBToHSV beside palette's) is keyed by unit and name (`local_identities`),
so each definition places alone. Names that differ only by that unit are
one spelling at an address the linker shares between them (/OPT:ICF folded
the static onto the external body); the external name, else the first,
labels it. Each row records its definition's `linkage`; the label model
gives an internal name that several rows spell a `$RVA` discriminator.
The result is
config/retail/<image>/placements.tsv; the label model reads it as the image's
claims for shared units (channel `placement`). A derivation refuses to run
while any of the image's unit objects is missing (a game-only `ninja objects`
compiles none): it would silently drop every placement those units carry.
"""
from __future__ import annotations

import argparse
import bisect
import struct
import sys
from collections import Counter, defaultdict
from pathlib import Path

from homm3.core import common, paths

import re

MIN_FIXED = 12
#: Prefix placement: fixed (unmasked) bytes the agreeing prefix must hold,
#: and its lead over the next best census start.
PREFIX_FIXED = 32
PREFIX_MARGIN = 8
#: A string-literal COMDAT: `??_C@_` plus its length and checksum.
LITERAL = re.compile(r"^\?\?_C@_")
#: Compiler initializer ordinals (`_$E22`): volatile, never a placed name.
VOLATILE = re.compile(r"^_?\$E[0-9]+$")
DIR32, REL32 = 6, 20
#: A decorated datum of a fundamental type (`?g@@3HA`, a guard `?$S27@...@4EA`):
#: its storage class digit, its type code and its cv-qualifier.
SCALAR = re.compile(r"@[0-6](?P<type>_[NJK]|[CDEFGHIJKMNO])[AB]$")
SCALAR_SIZES = {"C": 1, "D": 1, "E": 1, "_N": 1, "F": 2, "G": 2, "H": 4, "I": 4,
                "J": 4, "K": 4, "M": 4, "N": 8, "O": 8, "_J": 8, "_K": 8}
HEADER = "rva\tsize\tkind\tname\tunit\tlinkage\tevidence"
#: Separates an internal-linkage name from its unit in a derivation key.
LOCAL = "\x00"


def plain(key: str) -> str:
    """The decorated name a derivation key spells (`local_identities`)."""
    return key.split(LOCAL, 1)[0]


def _linkage(obj) -> dict[str, int]:
    """{name: COFF storage class} of the functions and data an object
    defines (2 external, 3 static)."""
    out = {}
    for sec in obj.section_table:
        for _off, name, scl in obj.section_members(sec["index"]):
            if scl in (2, 3) and not name.startswith(("$", ".")):
                out.setdefault(name, scl)
    return out


def local_identities(linkages: dict[str, dict[str, int]]) -> set[tuple[str, str]]:
    """The (unit, name) definitions with internal linkage whose decorated
    name another unit also defines: one name, several addresses. Volatile
    `$E` initializer ordinals are never names (`VOLATILE`)."""
    units = defaultdict(set)
    for unit, names in linkages.items():
        for name in names:
            units[name].add(unit)
    return {(unit, name) for unit, names in linkages.items()
            for name, scl in names.items()
            if scl == 3 and len(units[name]) > 1 and not VOLATILE.match(name)}


def _functions_of(obj):
    """[(name, section, offset, bytes, relocs)] for every function an object
    defines: code-section symbols, each running to the next symbol.

    A reference to a weak external the object leaves undefined names its
    default when the object defines that: VC6's vector deleting destructor
    `??_E` defaults to the scalar `??_G`, and a vtordisp thunk's jump to
    `??_E` reaches the `??_G` body in the linked image."""
    defined = {name for sec in obj.section_table
               for _off, name, scl in obj.section_members(sec["index"]) if scl == 2}

    def bound(name):
        default = obj.weak_default(name) if name not in defined else None
        return default if default in defined else name

    out = []
    for sec in obj.section_table:
        if not sec["characteristics"] & 0x20:
            continue
        number = sec["index"]
        payload = obj.section_payload(number)
        members = sorted((off, name) for off, name, scl in obj.section_members(number)
                         if scl in (2, 3) and not name.startswith(("$", ".")))
        if not members:
            continue
        relocs = obj.typed_relocations(number)
        for i, (off, name) in enumerate(members):
            end = members[i + 1][0] if i + 1 < len(members) else len(payload)
            own = {site - off: (bound(ref), kind)
                   for site, (ref, kind) in relocs.items() if off <= site < end}
            # /O2 objects align each function within one .text section; the
            # NOP/INT3 fill belongs to no function (the census strips it too)
            floor = off + max((site + 4 for site in own), default=0)
            from homm3.census.code_padding import trimmed_end
            end = trimmed_end(payload, off, end, floor)
            body = payload[off:end]
            out.append((name, number, off, body, own))
    return out


def scalar_size(name: str) -> int | None:
    """The size a decorated datum's fundamental type proves, or None.

    A datum's compiled extent runs to the next symbol of its section, so it
    holds the padding before that symbol. cl orders the statics of a section
    that a name spelling an anonymous namespace reaches by a hash of that
    name, which repeats the compiled file's path and a per-compile number:
    a function-local static's one-byte guard (`?$S27@...@4EA`) then runs
    for 1 byte before another guard or the section end and for 4 before a
    word-aligned array, from one compile to the next."""
    match = SCALAR.search(name)
    return SCALAR_SIZES[match["type"]] if match else None


def _data_of(obj):
    """{name: (size, bytes)} of the data an object defines: external and
    static symbols (file statics, function-local statics and their guards)
    and string-literal COMDATs in its non-code sections, each running to the
    next symbol of its section, or for its fundamental type's size
    (`scalar_size`; bytes None for uninitialized storage). Vtables and RTTI
    records are the census's."""
    out = {}
    for sec in obj.section_table:
        if sec["characteristics"] & 0x20 or sec["name"].startswith((".debug", ".drectve")):
            continue
        number = sec["index"]
        rows = obj.section_members(number)
        members = sorted((off, name) for off, name, scl in rows
                         if scl in (2, 3) and not name.startswith(("$", ".", "??_7", "??_R")))
        # every symbol bounds the one before it: a function-local static or
        # guard after the last external is not part of it
        bounds = sorted({off for off, _name, _scl in rows})
        payload = None if sec["characteristics"] & 0x80 else obj.section_payload(number)
        for off, name in members:
            later = bounds[bisect.bisect_right(bounds, off):]
            end = later[0] if later else sec["size"]
            end = min(end, off + (scalar_size(name) or end - off))
            if end > off:
                out.setdefault(name, (end - off, payload[off:end] if payload else None))
    # A static of an inline function, and its guard, are communal (COMMON)
    # symbols: undefined, their value the size, the linker allocating them
    # in .bss (objecttype's TObjectType::_getAImageInfo, out of line in the
    # map editor: `?$S<n>@...@4EA` and its vector).
    for index, value, secnum in obj.iter_symbols():
        storage = obj.buf[obj.symptr + index * 18 + 16]
        if secnum == 0 and value > 0 and storage == 2:
            name = obj.sym_name(index)
            if not name.startswith(("$", ".", "??_7", "??_R")):
                out.setdefault(name, (value, None))
    return out


def _data_relocations(obj):
    """{data name: {offset: (referent, kind)}} of the relocations inside each
    datum `_data_of` reports (exception records name their catchable types
    and those their copy constructors)."""
    out = {}
    for sec in obj.section_table:
        if sec["characteristics"] & (0x20 | 0x80) or sec["name"].startswith((".debug", ".drectve")):
            continue
        number = sec["index"]
        relocs = obj.typed_relocations(number)
        if not relocs:
            continue
        rows = obj.section_members(number)
        members = sorted((off, name) for off, name, scl in rows
                         if scl in (2, 3) and not name.startswith(("$", ".", "??_7", "??_R")))
        bounds = sorted({off for off, _name, _scl in rows})
        for off, name in members:
            later = bounds[bisect.bisect_right(bounds, off):]
            end = later[0] if later else sec["size"]
            own = {site - off: ref for site, ref in relocs.items() if off <= site < end}
            if own:
                out.setdefault(name, own)
    return out


def _vtable_slots(obj):
    """{`??_7...` vtable symbol: [slot symbol, ...]} from the object's
    compiled tables. A slot naming a weak external the object leaves
    undefined names its default when the object defines that, as a code
    reference does (`_functions_of`): slot 0's `??_E` is the `??_G` body."""
    defined = {name for sec in obj.section_table
               for _off, name, scl in obj.section_members(sec["index"]) if scl == 2}

    def bound(name):
        default = obj.weak_default(name) if name not in defined else None
        return default if default in defined else name

    out = {}
    for sec in obj.section_table:
        number = sec["index"]
        for off, name, scl in obj.section_members(number):
            if not name.startswith("??_7"):
                continue
            relocs = obj.typed_relocations(number)
            slots = []
            k = off
            while (k in relocs) and relocs[k][1] == DIR32:
                slots.append(bound(relocs[k][0]))
                k += 4
            out[name] = slots
    return out


#: The game's source-owned compiler-function claims (homm3.model), whose
#: unit + kind + owner identify a shared unit's `$E` bodies in any compile.
GAME_COMPGEN = common.HOMM3_DIR / "build/gen/compgen_claims.tsv"


def _owner_compgen(source: str) -> Path:
    """The compiler-function claims of the image that owns a shared source:
    the game's, or those of the image whose source tree holds it (built
    before this one by `homm3 build`)."""
    from homm3.core import images
    key = images.owner(paths.ROOT / source, paths.ROOT)
    if key != images.DEFAULT_IMAGE:
        return paths.ROOT / images.path("build/gen/compgen_claims.tsv", key)
    return GAME_COMPGEN


class _AnyEntry:
    """A function-entry set that holds every address: `scan_file` reads
    the owner's claims here, not its VA() entries."""

    def __contains__(self, _rva) -> bool:
        return True


def source_compgen_claims(unit: str, source: str) -> list[tuple[str, str, str]]:
    """(name, kind, owner) of the compiler-function claims the shared source
    itself spells for the image that owns it, read through the claim
    scanner (homm3.retail_labels.source.scan_file) in that image's view, as
    the owner's model writes them into its build/gen/compgen_claims.tsv.
    That file is regenerated only by the owner's own build, so after a
    rename in a shared source it may still hold the old names; the source
    never does. Empty when the source cannot be scanned."""
    import os
    from homm3.core import images
    from homm3.retail_labels import source as scanner
    path = paths.ROOT / source
    if not path.is_file():
        return []
    key = images.owner(path, paths.ROOT)
    saved = os.environ.get(images.IMAGE_ENV)
    os.environ[images.IMAGE_ENV] = key
    try:
        rows = scanner.scan_file(path, _AnyEntry(), problems=[])
    except (SystemExit, Exception):     # a claim the scanner refuses: no source view
        return []
    finally:
        if saved is None:
            os.environ.pop(images.IMAGE_ENV, None)
        else:
            os.environ[images.IMAGE_ENV] = saved
    stem = f"__h3cg${path.stem}$"
    return [(f"__h3cg${unit}$" + row["name"][len(stem):]
             if row["name"].startswith(stem) else row["name"], row["ckind"], row["owner"])
            for row in rows if row.get("channel") == "src-VA_COMPGEN"]


def owner_compgen_claims(unit: str, source: str) -> list[tuple[str, str, str]]:
    """The owning image's compiler-function claims for a shared unit: those
    its source spells (`source_compgen_claims`), then those of the owner's
    build/gen/compgen_claims.tsv the source scan does not give (claims the
    model numbers or takes from headers)."""
    from homm3.compare import canonicalize as canon
    claims = source_compgen_claims(unit, source)
    known = {name for name, _kind, _owner in claims}
    claims_path = _owner_compgen(source)
    if claims_path.is_file():
        claims += [(c.name, c.kind, c.owner) for c in canon.load_compgen_claims(claims_path, unit)
                   if c.name not in known]
    return claims


def _compgen_names(path, unit: str, source: str, own=()) -> dict[str, str]:
    """{volatile `$E` symbol: `__h3cg$` name} of a shared unit's object: the
    owning image's claims for the unit, and `own` (name, kind, owner) claims
    the image's VA_COMPGEN_AT spells for it, bound by the comparison's
    relocation roles (homm3.compare.canonicalize) and unsized, since this
    image's compile need not give the owner's body sizes."""
    import warnings
    from homm3.compare import canonicalize as canon
    from homm3.retail_labels.source import ANONYMOUS_COMPGEN_KINDS
    claims = tuple(canon.CompgenClaim(name, kind, of, 0)
                   for name, kind, of in owner_compgen_claims(unit, source)
                   if kind not in canon.DIRECT_SYMBOL_COMPGEN_KINDS)
    known = {claim.name for claim in claims}
    claims += tuple(canon.CompgenClaim(name, kind, of, 0) for name, kind, of in own
                    if kind in ANONYMOUS_COMPGEN_KINDS and name not in known)
    if not claims:
        return {}
    coff = canon.CoffObject(path.read_bytes())
    with warnings.catch_warnings():
        warnings.simplefilter("ignore", RuntimeWarning)   # unbound claims stay unbound
        try:
            renames, _rows = canon._compgen_renames(coff, claims)
        except ValueError:
            return {}
    return {coff.symbols[index].name: name for index, name in renames.items()}


#: IMAGE_COMDAT_SELECT_ANY: inline functions, template instances and
#: compiler-generated records. /Gy packages ordinary functions as
#: IMAGE_COMDAT_SELECT_NODUPLICATES instead.
COMDAT_SELECT_ANY = 2


def _any_comdats(obj) -> set[str]:
    """The external names an object defines in pick-any COMDAT sections."""
    out = set()
    for sec in obj.section_table:
        if sec["comdat"] != COMDAT_SELECT_ANY:
            continue
        for _off, name, scl in obj.section_members(sec["index"]):
            if scl == 2:
                out.add(name)
    return out


def _own_claimed_rvas() -> set[int]:
    """Every address the selected image's own sources claim with VA()/DATA()
    and their compiler-function forms (the lexical site sweep)."""
    from homm3.retail_labels.source import sweep_sites
    return {rva for sites in sweep_sites().values() for rva in sites}


def _own_function_claims(owned) -> list:
    """The function claims of the image's own units, freshly extracted from
    their VA() macros (homm3.retail_labels; content-idempotent fragments)."""
    if not owned:
        return []
    from homm3.retail_labels import fragments
    from homm3.retail_labels import source as labels_source
    labels_source.extract(sorted(owned))
    return [claim for unit in sorted(owned) for claim in fragments.unit_claims(unit)
            if claim.kind == "func"]


def portable(text: str, unit: str) -> str:
    """`text` with each anonymous-namespace scope in its checkout-independent
    spelling (homm3.compare.canonicalize), so the table does not depend on
    where the image's units were compiled."""
    from homm3.compare.canonicalize import normalize_anon_ns_name
    if "?%" not in text:
        return text
    return " ".join(normalize_anon_ns_name(word, unit) for word in text.split(" "))


def referrer(name: str, rva: int) -> str:
    """How an evidence note names the placed body that references a symbol:
    its compiled name, or its address when that name spells an anonymous
    namespace. VC6 writes such a scope as the compiled file's full path, and
    a name that repeats it can pass the compiler's length limit in a
    checkout with a longer path, where the object then holds a shortened,
    hashed name: the note would depend on the checkout."""
    name = plain(name)
    return f"0x{rva:08x}" if "?%" in name else name


def clip_data_extents(rows):
    """`rows` with each data row ending where the next placed datum starts.

    A datum's compiled extent runs to the next symbol of its section, and
    the compiler need not lay a section out in the linked order: victor's
    .bss holds g_victorCreateDibSection, g_victorSetDibColorTable and then
    g_victorDibMode, which the editors' retail images (as the game)
    place first, so its compiled extent of 8 covered its neighbour."""
    data = sorted((row for row in rows if row[2] == "data"), key=lambda row: row[0])
    starts = [row[0] for row in data]
    clipped = {}
    for k, row in enumerate(data):
        later = [start for start in starts[k + 1:] if start > row[0]]
        if later and row[0] + row[1] > later[0]:
            clipped[id(row)] = (row[0], later[0] - row[0], *row[2:])
    return [clipped.get(id(row), row) for row in rows]


class MissingObjects(RuntimeError):
    """The image's compile lacks unit objects: a derivation would drop every
    placement those units carry (a game-only `ninja objects` compiles none)."""

    def __init__(self, units, directory):
        self.units = list(units)
        shown = ", ".join(self.units[:5]) + (", ..." if len(self.units) > 5 else "")
        super().__init__(f"{len(self.units)} unit object(s) missing from {directory} "
                         f"({shown}); build the image first (`homm3 --image "
                         f"{paths.image_key()} build`)")


def require_objects(units) -> None:
    """Every unit of the image has its compiled object, or MissingObjects."""
    directory = paths.BUILD / "objdiff/base"
    missing = [unit["unit"] for unit in units
               if not (directory / f"{unit['unit']}.obj").is_file()]
    if missing:
        raise MissingObjects(missing, directory)


def sole_choice(choices):
    """The one (name, evidence) a masked prefix proposes for an address, or
    None when two different names anchor there. Several units compiling the
    same template instance (Quest.cpp's and QuestLocation.cpp's map
    erase) are one choice."""
    if len({name for name, _why in choices}) != 1:
        return None
    return choices[0]


def rtti_class(symbol: str) -> str | None:
    """The class a primary vtable symbol (`??_7<class>@@6B@`) names, as the
    image's vtables.tsv spells RTTI classes, or None for a secondary one."""
    if symbol.startswith("??_7") and symbol.endswith("@@6B@"):
        return symbol[4:-5]
    return None


def relocation_identity(body, relocs):
    """Referents include their COFF addends, not only their symbol names.

    The archive sprite/bitmap searches reference the same context array at
    different member offsets. Masking those offsets invents an ICF fold and
    lets the wrong search infer a second base address for the array.
    """
    return tuple((site, ref, kind, struct.unpack_from("<I", body, site)[0])
                 for site, (ref, kind) in sorted(relocs.items()))


def foreign_to_claim(name, claimed, bodies):
    """Whether the image's own VA() claims (`claimed`, the names one address
    holds) cover bodies whose relocation referents differ from `name`'s.
    /OPT:ICF folds only bodies that reach the same referents, so equal
    masked bytes do not make `name` an identical-code twin of the claimed
    function: Town.cpp's generator-bonus writer, whose retail copy is
    inlined, is no fold of the resource-quantity writer h3maped 0x4b33f0
    (one writes shorts, the other dwords). `bodies`: name -> (body, relocs)."""
    claimed = [other for other in claimed if other in bodies]
    return bool(claimed) and name not in claimed and all(
        relocation_identity(*bodies[other]) != relocation_identity(*bodies[name])
        for other in claimed)


def remove_redundant_function_placements(rows, claims):
    """Keep source ownership when a shared TU emits the same external body.

    A placement cannot repeat an identical source function claim merely
    because home_unit selected another emitter of a header definition.
    Different identities/extents and other units' internal definitions
    remain visible to the model's conflict checks.
    """
    claimed = defaultdict(set)
    for claim in claims:
        if claim.kind == "func":
            key = (claim.rva, claim.size, claim.kind, portable(claim.name, claim.unit))
            claimed[key].add(claim.unit)
    kept, redundant = [], []
    for row in rows:
        owners = claimed.get(row[:4], ())
        if owners and (row[5] == "external" or row[4] in owners):
            redundant.append(row)
        else:
            kept.append(row)
    return kept, redundant


def fold_label(at, names, bodies, definers, owned, rowable=lambda name: True):
    """The one name of an address that several compiled bodies reach (`at`).

    A name that also reaches another address is no witness either way. When
    exactly one name reaches only this address, it labels it: the others are
    a template that a library and an editor unit both emit under different
    options, and the linker kept one body per name, so this address holds
    the instance only one unit emits. Otherwise /OPT:ICF folded the bodies
    that reach only this address when they agree byte for byte with the same
    relocation sites. The first name labels the address, a shared unit's
    before the image's own (whose MFC inline virtuals fold onto shared bodies
    but are no placement), and among the image's own a name that can be a
    table row (`rowable`: a pick-any COMDAT) before an ordinary function,
    which is only a suggestion for its VA() claim; the comparison pairs the
    others' references with it (normalize_objs ICF twins). Names that spell
    one decorated name (`plain`: a unit's static and another unit's external
    or static definition) are labelled by that spelling whatever their
    bodies: the external one, else the first."""
    if len(at) > 1 and len({plain(name) for name in at}) == 1:
        return min(at, key=lambda name: (LOCAL in name, name))
    group = sorted((name for name in at if len(names[name]) == 1),
                   key=lambda name: (definers[name][0] in owned,
                                     definers[name][0] in owned and not rowable(name), name))
    if len(group) == 1 and len(at) > 1:
        return group[0]
    if len(group) < 2 or any(name not in bodies for name in group):
        return None
    shapes = set()
    for name in group:
        body, relocs = bodies[name]
        # Admission already separates ambiguous referents. Independently
        # anchored compiler aliases may call differently named folded
        # destructors, but their relocation addends must still agree.
        shapes.add((bytes(body), tuple(sorted((site, kind)
                                             for site, (_ref, kind) in relocs.items()))))
    return group[0] if len(shapes) == 1 else None


def prefer_firm_data(data_names, firm_data, order_sources=None) -> bool:
    """A datum an operand-order pairing (a body whose layout differs from
    retail's) puts elsewhere yields to the one address that fields whose own
    instruction bytes agree name (artifactSlotStrings: the editors' exact
    teardown beside InitializeArtifactTraitsTable's reordered operands).
    `data_names` maps a name to its proposed addresses, `firm_data` holds
    the (name, address) pairs not proposed by operand order alone.

    `order_sources` maps each operand-order pair to the bodies whose pairing
    proposed it. A body whose pairing a firm address refutes is wrong about
    its operand order, so its other operand-order proposals are withdrawn
    too, unless another body's pairing or firm evidence also makes them.
    Returns whether any proposal was withdrawn."""
    order_sources = order_sources or {}
    refuted = set()
    changed = False
    while True:
        narrowed = False
        for name, rvas in data_names.items():
            firm = {rva for rva in rvas if (name, rva) in firm_data}
            if len(rvas) > 1 and len(firm) == 1:
                for loser in rvas - firm:
                    refuted |= order_sources.get((name, loser), set())
                rvas.intersection_update(firm)
                narrowed = True
        for (name, rva), bodies in order_sources.items():
            if (bodies and bodies <= refuted and (name, rva) not in firm_data
                    and rva in data_names.get(name, ())):
                data_names[name].discard(rva)
                narrowed = True
        if not narrowed:
            break
        changed = True
    for name in [name for name, rvas in data_names.items() if not rvas]:
        del data_names[name]
    return changed


def fitted_data_start(addends, retail_targets, target):
    """The start of a datum that one body references through several DIR32
    fields: `addends` are the compiled fields' addends (offsets into the
    datum), `retail_targets` the addresses retail's absolute fields inside
    the same function reach, and `target` the start one field proposes.
    A body whose bytes differ from retail's may hold another element at a
    field's offset (h3maped's isOutsideDiag reaches
    firstDiagonalOffsets+0x10 where retail stores to +0x4), so the start
    that the most addends land on wins when it alone does better than
    `target`; otherwise `target` stands."""
    addends = set(addends)
    retail_targets = set(retail_targets)
    if len(addends) < 2:
        return target

    def fit(start):
        return sum(1 for a in addends if start + a in retail_targets)

    scores = defaultdict(int)
    for start in {value - a for value in retail_targets for a in addends}:
        scores[start] = fit(start)
    if not scores:
        return target
    best = max(scores.values())
    leaders = [start for start, score in scores.items() if score == best]
    if len(leaders) == 1 and best > fit(target):
        return leaders[0]
    return target


def home_unit(name, units, unit_bodies, size, retail):
    """The unit whose copy of `name` sits at an address of census `size`
    whose bytes `retail(n)` returns: the first of `units` (the definers, in
    manifest order) whose compiled body equals retail there with relocation
    fields masked, else the first definer. A template that a shared library
    unit and an own unit both emit under different options keeps the copy
    the linker met first, so the address names the unit that compiled those
    bytes (MapDoc's /O1 basic_stringbuf members, not resourcemanager's /O2)."""
    for unit in units:
        body, relocs = unit_bodies[(unit, name)]
        if size != len(body):
            continue
        mask = bytearray(len(body))
        for site in relocs:
            mask[site:site + 4] = b"\1\1\1\1"
        if all(m or a == b for a, b, m in zip(retail(len(body)), body, mask)):
            return unit
    return units[0]


def derive(log=print, want_suggestions=False):
    from homm3 import manifest
    from homm3.core.image import Image
    from homm3.delink.coffx import Obj
    from homm3.retail_labels import censuses
    from homm3.core.tsv import read as read_tsv

    units = manifest.units(paths.manifest())
    require_objects(units)
    image = Image(str(common.resolve_exe()))
    base = image.image_base
    retail = paths.retail_dir()
    functions = {r["rva"]: r["size"] for r in censuses.functions(retail / "functions.tsv")}
    # statically linked library code is named by the runtime map, never
    # placed, and a name the runtime map gives one address reaches no other
    from homm3.retail_labels import providers
    library_names = set()
    for claim in providers.runtime_map(retail / "runtime-map.tsv"):
        functions.pop(claim.rva, None)
        library_names.add(claim.name)
    vtables = censuses.vtables(retail / "vtables.tsv")
    vt_by_class = {r["class"]: r for r in vtables if r["class"]}

    def word(rva):
        sec = image.section_of(rva)
        if sec is None or rva + 4 > sec.rva + sec.size:
            return None
        return struct.unpack_from("<I", image.data, sec.raw_offset + rva - sec.rva)[0]

    def blob(rva, size):
        sec = image.section_of(rva)
        if sec is None:
            return None
        o = sec.raw_offset + rva - sec.rva
        return image.data[o:o + size]

    # the image's own units spell their addresses in VA()/DATA(); their
    # placements are suggestions for that source, never table rows. A unit
    # the game or another image owns is shared.
    # The game's sources are the label step's (`_game_sources`): the game
    # also compiles the map editor's random_object_placer.cpp, but that
    # file's VA() claims are the map editor's own.
    from homm3.core import images
    from homm3.retail_labels.source import _game_sources
    shared_sources = set(_game_sources())
    shared_sources |= {u["source"] for u in units
                       if images.foreign(paths.ROOT / u["source"], paths.ROOT)}
    owned = {u["unit"] for u in units if u["source"] not in shared_sources}
    compiled = []                         # (unit, name, body, relocs)
    inline_comdats = set()                # own units' pick-any COMDAT names
    definers = defaultdict(list)          # function name -> units, manifest order
    tables = {}                           # vtable symbol -> slots
    table_units = {}                      # vtable symbol -> first defining unit
    data_definers = {}                    # data name -> (unit, size, bytes)
    data_relocs = {}                      # data name -> {offset: (referent, kind)}
    linkage = {}                          # name -> its first definition's linkage
    # A shared unit's VA_AT/VA_COMPGEN_AT(image, ...) claims are the image's
    # own claims too: the bodies it compiles differently, or keeps where the
    # game's link drops them (homm3.retail_labels.source.image_shared_sources).
    from homm3.retail_labels.source import image_shared_sources
    va_at_units = {path.stem for path in image_shared_sources()} & {u["unit"] for u in units}
    own_function_claims = _own_function_claims(owned | va_at_units)
    va_at_claims = [claim for claim in own_function_claims if claim.unit in va_at_units]
    own_compgen = defaultdict(list)       # shared unit -> its VA_COMPGEN_AT (name, kind, owner)
    for claim in va_at_claims:
        if claim.meta.get("ckind"):
            own_compgen[claim.unit].append((claim.name, claim.meta["ckind"], claim.meta["owner"]))
    objects = []
    for unit in units:
        path = paths.BUILD / "objdiff/base" / f"{unit['unit']}.obj"
        objects.append((unit, path, Obj(path)))
    linkages = {unit["unit"]: _linkage(obj) for unit, _path, obj in objects}
    local = local_identities(linkages)
    for unit, path, obj in objects:
        def key(name, unit=unit["unit"]):
            return f"{name}{LOCAL}{unit}" if (unit, name) in local else name
        for name, scl in linkages[unit["unit"]].items():
            linkage.setdefault(key(name), "internal" if scl == 3 else "external")
        semantic = (_compgen_names(path, unit["unit"], unit["source"],
                                   own_compgen.get(unit["unit"], ()))
                    if unit["source"] in shared_sources else {})
        if unit["unit"] in owned:
            inline_comdats.update(portable(name, unit["unit"])
                                  for name in _any_comdats(obj))
        for name, _sec, _off, body, relocs in _functions_of(obj):
            name = key(semantic.get(name, name))
            relocs = {site: (key(semantic.get(ref, ref)), kind)
                      for site, (ref, kind) in relocs.items()}
            compiled.append((unit["unit"], name, body, relocs))
            if unit["unit"] not in definers[name]:
                definers[name].append(unit["unit"])
        for name, slots in _vtable_slots(obj).items():
            tables.setdefault(name, [key(slot) for slot in slots])
            table_units.setdefault(name, unit["unit"])
        for name, (size, text) in _data_of(obj).items():
            data_definers.setdefault(key(name), (unit["unit"], size, text))
        for name, relocs in _data_relocations(obj).items():
            data_relocs.setdefault(key(name), {site: (key(ref), kind)
                                               for site, (ref, kind) in relocs.items()})

    by_size = defaultdict(list)
    for rva, size in functions.items():
        by_size[size].append(rva)

    names = defaultdict(set)              # name -> {rva}
    evidence = {}                         # (name, rva) -> first evidence
    bodies = {}                           # name -> (body, relocs), first definer

    data_names = defaultdict(set)         # data name -> {rva}
    data_evidence = {}

    firm_data = set()                     # (name, rva) not paired by operand order alone
    order_sources = defaultdict(set)      # (name, rva) -> bodies whose operand order paired it

    def propose_data(name, rva, why, by_order_of=None):
        sec = image.section_of(rva)
        if VOLATILE.match(name) or sec is None or sec.executable or rva in names_by_function:
            return 0
        if by_order_of is None:
            firm_data.add((name, rva))
        else:
            order_sources[(name, rva)].add(by_order_of)
        if rva in data_names[name]:
            return 0
        data_names[name].add(rva)
        data_evidence.setdefault((name, rva), why)
        return 0          # data never seeds further propagation

    names_by_function = set(functions)

    strict = False                        # set once steps 5 and 6 begin
    named_at = defaultdict(set)           # rva -> {name}

    def propose(name, rva, why):
        if VOLATILE.match(name) or rva not in functions:
            return False
        if rva in names[name]:
            return False
        if strict and (names[name] or named_at[rva]):
            # the weaker steps never contradict what is already placed
            return False
        names[name].add(rva)
        named_at[rva].add(name)
        evidence.setdefault((name, rva), why)
        return True

    relocs_of = {}                        # id(body) -> its relocation sites
    unit_bodies = {}                      # (unit, name) -> (body, relocs)
    for unit, name, body, relocs in compiled:
        bodies.setdefault(name, (body, relocs))
        unit_bodies.setdefault((unit, name), (body, relocs))
        relocs_of[id(body)] = tuple(relocs)

    def copy_unit(name, rva):
        return home_unit(name, definers[name], unit_bodies, functions.get(rva),
                         lambda size: blob(rva, size))

    # the image's own VA() claims: a claimed body that equals retail at its
    # claimed address (relocation fields masked) names its referents (the
    # template instances and header inlines it calls) like a placed body,
    # and so do a shared unit's VA_AT claims (above)
    def claim_key(claim):
        return (f"{claim.name}{LOCAL}{claim.unit}" if (claim.unit, claim.name) in local
                else claim.name)

    own_named = defaultdict(set)          # rva -> {name} the image's own VA() claims
    for claim in own_function_claims:
        own_named[claim.rva].add(claim_key(claim))

    # Bodies that agree once relocation fields are masked but reference
    # different symbols are no identity: /OPT:ICF folds only equal referents,
    # so the retail body is at most one of them and the masked bytes cannot
    # say which (GetPalette24 and loadPalette differ only in their callee).
    referents_of_shape = defaultdict(set)
    shared_shape = []                     # (name, rva, body, relocs) settled by referents
    multiple = []                         # (name, [rva], body, relocs) settled by referents
    for unit, name, body, relocs in compiled:
        shape = bytearray(body)
        for site in relocs:
            shape[site:site + 4] = b"\0\0\0\0"
        referents_of_shape[(bytes(shape), tuple(sorted(relocs)))].add(
            relocation_identity(body, relocs))
    for unit, name, body, relocs in compiled:
        mask = bytearray(len(body))
        for site in relocs:
            mask[site:site + 4] = b"\1\1\1\1"
        fixed = len(body) - sum(mask)
        if fixed < MIN_FIXED:
            continue
        shape = bytearray(body)
        for site in relocs:
            shape[site:site + 4] = b"\0\0\0\0"
        ambiguous_shape = len(referents_of_shape[(bytes(shape), tuple(sorted(relocs)))]) > 1
        hits = [rva for rva in by_size.get(len(body), ())
                if all(m or a == b for a, b, m in zip(blob(rva, len(body)), body, mask))]
        if len(hits) == 1 and not foreign_to_claim(name, own_named[hits[0]], bodies):
            if ambiguous_shape:
                shared_shape.append((name, hits[0], body, relocs))
                continue
            propose(name, hits[0], f"masked body ({len(body)} bytes, "
                                   f"{len(relocs)} relocations) unique at a census start")
        elif len(hits) > 1:
            multiple.append((name, hits, body, relocs))

    for claim in own_function_claims:
        name = claim_key(claim)
        if name not in bodies or named_at[claim.rva] - {name}:
            continue
        body, relocs = bodies[name]
        if functions.get(claim.rva) != len(body):
            continue
        mask = bytearray(len(body))
        for site in relocs:
            mask[site:site + 4] = b"\1\1\1\1"
        if all(m or a == b for a, b, m in zip(blob(claim.rva, len(body)), body, mask)):
            propose(name, claim.rva, "the image's own VA() claim, masked body equal")

    # vtables named by RTTI
    def place_table(symbol, vt_rva, why):
        moved = 0
        for k, slot in enumerate(tables.get(symbol, ())):
            target = word(vt_rva + 4 * k)
            if target is not None and slot in definers:
                moved += propose(slot, target - base, f"{why} slot {k}")
        return moved

    for symbol in tables:
        # an anonymous-namespace class's RTTI name spells its scope as the
        # retail build did (C:\Dev\...), the compiled symbol as this checkout
        cls = rtti_class(portable(symbol, table_units[symbol]))
        row = vt_by_class.get(cls) if cls else None
        if row is not None:
            place_table(symbol, row["rva"], f"vtable of {cls} (RTTI)")

    def same_operand(body, rva, site, context=1):
        """A relocation site whose instruction bytes before the field agree
        with retail: a placed body that differs elsewhere still names its
        referents there, and nowhere else. `context` counts the fixed bytes
        compared, other relocation fields skipped."""
        fields = set()
        for other in relocs_of[id(body)]:
            if other != site:
                fields.update(range(other, other + 4))
        offsets = []
        k = site - 1
        while k >= 0 and len(offsets) < context:
            if k not in fields:
                offsets.append(k)
            k -= 1
        if not offsets:
            return True
        theirs = blob(rva + offsets[-1], site - offsets[-1])
        return all(theirs[k - offsets[-1]] == body[k] for k in offsets)

    # reference propagation to a fixpoint over uniquely placed functions
    done = set()

    from homm3.core.tsv import read as _read_tsv
    absolute = sorted(int(row["site_rva"], 16)
                      for row in _read_tsv(retail / "relocs.tsv")[2])

    def paired_sites(body, relocs, rva):
        """{compiled DIR32 site: retail site} by order, for a placed body
        whose layout differs from retail's: when both hold the same number
        of absolute operands, the n-th of each agree when the opcode byte
        before them does."""
        mine = sorted(site for site, (_ref, kind) in relocs.items() if kind == DIR32)
        lo = bisect.bisect_left(absolute, rva)
        hi = bisect.bisect_left(absolute, rva + functions[rva])
        theirs = [site - rva for site in absolute[lo:hi]]
        if len(mine) != len(theirs):
            return {}
        out = {}
        for a, b in zip(mine, theirs):
            if a and b and body[a - 1] == blob(rva + b - 1, 1)[0]:
                out[a] = b
        return out

    def retail_targets(rva):
        """The addresses retail's absolute fields inside the function at
        `rva` reach."""
        lo = bisect.bisect_left(absolute, rva)
        hi = bisect.bisect_left(absolute, rva + functions[rva])
        return {value - base for value in (word(site) for site in absolute[lo:hi])
                if value is not None}

    def divergence(body, relocs, rva):
        """The first offset where a placed body's fixed bytes leave retail's:
        past it a relocation's offset need not name the same instruction in
        retail, however its opcode byte agrees (two `push imm32` of one throw
        swap places; a call at the same offset of a body whose layout moved
        reaches another callee), so the instruction bytes before it must
        agree further back."""
        theirs = blob(rva, min(len(body), functions[rva]))
        fields = set()
        for site in relocs:
            fields.update(range(site, site + 4))
        for k, byte in enumerate(theirs):
            if k not in fields and body[k] != byte:
                return k
        return len(theirs)

    def body_at(name, target):
        """Whether `name`'s compiled body equals retail at the census start
        `target`, relocation fields masked."""
        if name not in bodies or functions.get(target) != len(bodies[name][0]):
            return False
        body, relocs = bodies[name]
        mask = bytearray(len(body))
        for site in relocs:
            mask[site:site + 4] = b"\1\1\1\1"
        return all(m or x == y for x, y, m in zip(blob(target, len(body)), body, mask))

    # the image's pin decides whether a call past the divergence needs proof
    # (config/project.toml `placements_prove_late_calls`)
    from homm3.core import images as _pins
    prove_late_calls = bool(_pins.pins(paths.ROOT).get(_pins.input_key(paths.image_key()), {})
                            .get("placements_prove_late_calls", False))

    followed = set()

    def follow_data():
        """A placed datum's DIR32 fields name their referents, as a placed
        body's do: a ThrowInfo its catchable-type array, that array its
        catchable types, and each of those the exception's copy constructor."""
        moved = 0
        while True:
            fresh = [(name, next(iter(rvas))) for name, rvas in list(data_names.items())
                     if len(rvas) == 1 and name not in followed and name in data_relocs]
            if not fresh:
                return moved
            for name, rva in fresh:
                followed.add(name)
                text = data_definers.get(name, (None, None, None))[2]
                for site, (ref, kind) in data_relocs[name].items():
                    value = word(rva + site)
                    if kind != DIR32 or value is None or text is None or site + 4 > len(text):
                        continue
                    target = value - base - struct.unpack_from("<i", text, site)[0]
                    why = f"referenced by {referrer(name, rva)} at +0x{site:x}"
                    if ref in definers:
                        moved += propose(ref, target, why)
                    elif ref in data_definers:
                        propose_data(ref, target, why)

    def propagate():
        while True:
            moved = follow_data()
            for name, rvas in list(names.items()):
                if len(rvas) != 1 or name in done or name not in bodies:
                    continue
                done.add(name)
                (rva,) = rvas
                body, relocs = bodies[name]
                order = None
                diverged = divergence(body, relocs, rva)
                for site, (ref, kind) in relocs.items():
                    value = word(rva + site)
                    at = f"+0x{site:x}"
                    by_order = False
                    if (value is None or not same_operand(
                            body, rva, site, 4 if site >= diverged
                            and (kind == DIR32 or prove_late_calls) else 1)):
                        if kind == REL32:
                            # past the divergence a call at the same offset
                            # may reach another callee: the callee's own body,
                            # equal at its target, proves the site; otherwise
                            # the site may only name a callee nothing else has
                            # placed, at an address nothing else names
                            if value is None or site < diverged or not prove_late_calls:
                                continue
                            callee = (rva + site + 4 + value) & 0xFFFFFFFF
                            if not body_at(ref, callee) and (names[ref] or named_at[callee]):
                                continue
                        elif kind != DIR32:
                            continue
                        else:
                            if order is None:
                                order = paired_sites(body, relocs, rva)
                            if site not in order:
                                continue
                            value = word(rva + order[site])
                            at = f"+0x{site:x} (retail +0x{order[site]:x}, by operand order)"
                            by_order = True
                            if value is None:
                                continue
                    if kind == REL32:
                        target = (rva + site + 4 + value) & 0xFFFFFFFF
                    elif kind == DIR32:
                        # the compiled field holds the reference's addend
                        target = value - base - struct.unpack_from("<i", body, site)[0]
                    else:
                        continue
                    if own_named[target] and ref not in own_named[target]:
                        # the image's own source names that address; a body
                        # that inlined the claimed callee reaches its callee
                        # through the same field
                        continue
                    if ref in definers:
                        moved += propose(ref, target, f"referenced by {referrer(name, rva)} at {at}")
                    elif ref in tables:
                        moved += place_table(ref, target, f"vtable {ref} stored by {referrer(name, rva)}")
                    elif ref in data_definers and kind == DIR32:
                        if diverged < len(body):
                            fitted = fitted_data_start(
                                (struct.unpack_from("<i", body, other)[0]
                                 for other, (other_ref, other_kind) in relocs.items()
                                 if other_ref == ref and other_kind == DIR32),
                                retail_targets(rva), target)
                            if fitted != target:
                                at += " (start fitted to the function's absolute fields)"
                                target = fitted
                        propose_data(ref, target, f"referenced by {referrer(name, rva)} at {at}",
                                     by_order_of=name if by_order else None)
            if not moved and not follow_data():
                break

    propagate()

    # A global reference initializer has only three fixed instruction bytes.
    # Its source-owned compiler name, CRT entry, independently placed
    # destination and matching backing word provide the missing evidence.
    # Keep the general masked-body threshold unchanged.
    from homm3.census.reference_initializers import reference_initializer, startup_bodies
    initializers = [(int(row["rva"], 0), row["slot"])
                    for row in _read_tsv(retail / "init-thunks.tsv")[2]]

    def reference_read(rva, size):
        sec = image.section_of(rva)
        if sec is None or rva + size > sec.rva + sec.size:
            return None
        return blob(rva, size)

    def reference_data(rva, size):
        sec = image.section_of(rva)
        return (sec is not None and not sec.executable
                and rva + size <= sec.rva + sec.mapped)

    starts = startup_bodies(functions, initializers, reference_read)
    reference_choices = defaultdict(set)
    absolute_sites = set(absolute)
    for _unit, name, body, relocs in compiled:
        if names.get(name):
            continue
        match = reference_initializer(
            name, body, relocs, starts=starts, read=reference_read, image_base=base,
            data_names=data_names, data_definers=data_definers, data_relocs=data_relocs,
            absolute_sites=absolute_sites, is_data=reference_data)
        if match is None:
            continue
        rva, backing, backing_rva = match
        if named_at[rva] or foreign_to_claim(name, own_named[rva], bodies):
            continue
        reference_choices[rva].add((name, backing, backing_rva))
    for rva, choices in reference_choices.items():
        if len(choices) != 1:
            continue
        name, backing, backing_rva = next(iter(choices))
        why = "CRT reference initializer; placed destination and backing word agree"
        propose(name, rva, why)
        propose_data(backing, backing_rva, f"backing word of {referrer(name, rva)}")
    propagate()

    def referents_agree(body, relocs, rva):
        """Whether a body whose masked bytes another name shares references
        what retail references: at least one referent placed at retail's
        target and none placed elsewhere or displaced by another name."""
        agree = 0
        for site, (ref, kind) in relocs.items():
            value = word(rva + site)
            if value is None:
                continue
            if kind == REL32:
                target = (rva + site + 4 + value) & 0xFFFFFFFF
                placed, there = names.get(ref, set()), named_at[target]
            elif kind == DIR32:
                target = value - base - struct.unpack_from("<i", body, site)[0]
                placed = names.get(ref, set()) or data_names.get(ref, set())
                there = named_at[target] | {n for n, r in data_names.items() if target in r}
            else:
                continue
            if placed == {target}:
                agree += 1
            elif placed or (there and ref not in there):
                return False
        return agree > 0

    settled = defaultdict(list)
    for name, rva, body, relocs in shared_shape:
        if referents_agree(body, relocs, rva):
            settled[rva].append(name)
    for rva, group in settled.items():
        if len(group) == 1:
            name = group[0]
            body, relocs = bodies[name]
            propose(name, rva, f"masked body ({len(body)} bytes, {len(relocs)} relocations) "
                               f"unique at a census start; its referents agree with retail's")
    propagate()

    # A body whose masked bytes sit at several census starts (the same
    # template member instantiated for two element types, map<int,
    # TCustomHero> and map<int, TMapObjectRef>'s insert): the one start
    # whose referents agree with retail's, when exactly one does.
    settled = defaultdict(list)
    for name, hits, body, relocs in multiple:
        if names.get(name):
            continue
        agreeing = [rva for rva in hits
                    if not named_at[rva] and referents_agree(body, relocs, rva)]
        if len(agreeing) == 1 and not foreign_to_claim(name, own_named[agreeing[0]], bodies):
            settled[agreeing[0]].append((name, len(hits)))
    for rva, group in settled.items():
        if len(group) == 1:
            name, count = group[0]
            body, relocs = bodies[name]
            propose(name, rva, f"masked body ({len(body)} bytes, {len(relocs)} relocations) "
                               f"at {count} census starts; its referents agree with "
                               "retail's at this one only")
    propagate()

    def claimed():
        return {rva for rvas in names.values() for rva in rvas}

    starts = sorted(functions)

    def owner(site):
        """The census function whose extent holds a retail site."""
        k = bisect.bisect_right(starts, site) - 1
        if k >= 0 and site < starts[k] + functions[starts[k]]:
            return starts[k]
        return None

    strict = True

    # 5. string-literal anchors
    referrers = defaultdict(set)          # retail data address -> {census function}
    for row in read_tsv(retail / "reloc-evidence.tsv")[2]:
        if row["disposition"] != "kept" or row["channel"] != "code":
            continue
        fn = owner(int(row["site_rva"], 16))
        if fn is not None:
            referrers[int(row["value"], 16) - base].add(fn)
    data_blobs = [(sec, image.blob(sec)) for sec in image.sections if not sec.executable]

    def literal_home(text):
        """The one retail address that holds `text` and that code references."""
        hits = []
        for sec, payload in data_blobs:
            at = payload.find(text)
            while at >= 0:
                if sec.rva + at in referrers:
                    hits.append(sec.rva + at)
                at = payload.find(text, at + 1)
        return hits[0] if len(hits) == 1 else None

    homes = {}
    for name, (unit, size, text) in data_definers.items():
        if LITERAL.match(name) and text and len(text) >= 4:
            home = literal_home(text)
            if home is not None:
                homes[name] = home
    taken = claimed()
    anchored = 0
    chosen = defaultdict(list)            # rva -> [(name, literals)]
    for unit, name, body, relocs in compiled:
        if names.get(name):
            continue
        literals = {ref for ref, kind in relocs.values() if kind == DIR32 and ref in homes}
        if not literals:
            continue
        candidates = None
        for ref in literals:
            users = referrers[homes[ref]] - taken
            candidates = users if candidates is None else candidates & users
        if candidates and len(candidates) == 1:
            chosen[next(iter(candidates))].append((name, literals))
    for rva, choices in sorted(chosen.items()):
        if len(choices) != 1:
            continue                      # two compiled bodies anchor here
        name, literals = choices[0]
        shown = ", ".join(sorted(literals))
        anchored += propose(name, rva, f"string literal anchor ({shown})")
        for ref in literals:
            propose_data(ref, homes[ref], f"string literal referenced by {referrer(name, rva)}")
    propagate()
    # a literal's unique home is its address when a placed referrer reads it
    for unit, name, body, relocs in compiled:
        if len(names.get(name, ())) != 1:
            continue
        (rva,) = names[name]
        for ref, kind in relocs.values():
            if kind == DIR32 and ref in homes and rva in referrers[homes[ref]]:
                propose_data(ref, homes[ref], f"string literal referenced by {referrer(name, rva)}")

    # 6. masked prefixes
    taken = claimed()
    windows = {}                          # offset -> {6 retail bytes: [rva]}

    def window(offset):
        if offset not in windows:
            index = defaultdict(list)
            for rva in starts:
                if rva not in taken and functions[rva] >= offset + 6:
                    index[blob(rva + offset, 6)].append(rva)
            windows[offset] = index
        return windows[offset]

    prefixed = 0
    chosen = defaultdict(list)            # rva -> [(name, evidence)]
    for unit, name, body, relocs in compiled:
        if names.get(name) or len(body) < PREFIX_FIXED:
            continue
        mask = bytearray(len(body))
        for site in relocs:
            mask[site:site + 4] = b"\1\1\1\1"
        offset = next((o for o in range(min(32, len(body) - 6))
                       if not any(mask[o:o + 6])), None)
        if offset is None:
            continue
        scores = []
        for rva in window(offset).get(bytes(body[offset:offset + 6]), ()):
            if rva in taken:
                continue
            theirs = blob(rva, min(len(body), functions[rva]))
            fixed = 0
            for k, (a, b) in enumerate(zip(theirs, body)):
                if mask[k]:
                    continue
                if a != b:
                    break
                fixed += 1
            scores.append((fixed, rva))
        scores.sort(reverse=True)
        if not scores or scores[0][0] < PREFIX_FIXED:
            continue
        if not 0.5 <= functions[scores[0][1]] / len(body) <= 2:
            continue
        if len(scores) > 1 and scores[0][0] - scores[1][0] < PREFIX_MARGIN:
            continue
        fixed, rva = scores[0]
        chosen[rva].append((name, f"masked prefix ({fixed} fixed bytes agree, "
                                  f"{len(body)} compiled, {functions[rva]} retail)"))
    for rva, choices in sorted(chosen.items()):
        choice = sole_choice(choices)
        if choice is not None:
            prefixed += propose(choice[0], rva, choice[1])
    propagate()
    log(f"[placements] {len(homes)} string literals at unique referenced addresses; "
        f"{anchored} functions anchored by them, {prefixed} by masked prefixes")

    by_rva = defaultdict(set)
    for name, rvas in names.items():
        for rva in rvas:
            by_rva[rva].add(name)
    # A template body the image's own unit also emits (its suggestions) does
    # not compete with a shared unit's copy at the same address: the shared
    # name places it, and the own unit's VA() claims read the suggestion.
    for rva, group in by_rva.items():
        shared = {name for name in group
                  if any(unit not in owned for unit in definers.get(name, ()))}
        if shared and shared != group:
            by_rva[rva] = shared
    def folded(rva):
        return fold_label(by_rva[rva], names, bodies, definers, owned,
                          lambda name: portable(name, definers[name][0]) in inline_comdats)

    rows, conflicts = [], 0
    placed_keys = set()                   # the function keys rows name

    def table_row(rva, size, kind, name, unit, why):
        return (rva, size, kind, portable(plain(name), unit), unit,
                linkage.get(name, "external"), portable(why, unit))

    for name, rvas in sorted(names.items()):
        if len(rvas) != 1 or plain(name) in library_names:
            conflicts += 1
            continue
        (rva,) = rvas
        if len(by_rva[rva]) != 1:
            if folded(rva) == name:
                unit = copy_unit(name, rva)
                others = len(by_rva[rva]) - 1
                if len({plain(other) for other in by_rva[rva]}) == 1:
                    why = (f"{evidence[(name, rva)]}; the linker shares it with "
                           f"{others} same-named static(s)")
                else:
                    why = f"{evidence[(name, rva)]}; ICF-folded with {others} identical bodies"
                rows.append(table_row(rva, functions[rva], "func", name, unit, why))
                placed_keys.add(name)
            else:
                conflicts += 1
            continue
        unit = copy_unit(name, rva)
        rows.append(table_row(rva, functions[rva], "func", name, unit, evidence[(name, rva)]))
        placed_keys.add(name)
    placed_functions = len(rows)
    # a narrowed datum may now name its referents; follow them in turn
    while prefer_firm_data(data_names, firm_data, order_sources):
        count = len(followed)
        follow_data()
        if len(followed) == count:
            break
    data_by_rva = defaultdict(set)
    for name, rvas in data_names.items():
        for rva in rvas:
            data_by_rva[rva].add(name)
    referenced = {ref for name in placed_keys if name in bodies
                  for ref, _kind in bodies[name][1].values()}

    def data_label(at):
        """The one name of a data address: its only name, or among names
        that spell one decorated name (each unit's copy of a function-local
        static reached through a shared function), the one a placed
        function references, else the external one, else the first."""
        if len(at) == 1:
            return next(iter(at))
        if len({plain(name) for name in at}) != 1:
            return None
        cited = sorted(name for name in at if name in referenced)
        if len(cited) == 1:
            return cited[0]
        return min(at, key=lambda name: (LOCAL in name, name))

    data_conflicts = 0
    for name, rvas in sorted(data_names.items()):
        if len(rvas) != 1 or data_label(data_by_rva[next(iter(rvas))]) != name:
            data_conflicts += 1
            continue
        (rva,) = rvas
        unit, size, _text = data_definers[name]
        rows.append(table_row(rva, size, "data", name, unit, data_evidence[(name, rva)]))
    rows = clip_data_extents(rows)
    rows.sort()
    # An own unit's pick-any COMDAT is a header inline, a template or a
    # compiler-generated record: no source of the image can claim it (its
    # header may be another image's), so its placement is a table row unless
    # the image's own sources already claim that address.
    # A shared unit's name at the same address wins, and two such names for
    # one address (an /OPT:ICF fold) place neither.
    own_claims = _own_claimed_rvas()
    labelled = Counter(row[0] for row in rows if row[4] not in owned)
    candidates = Counter(row[0] for row in rows if row[4] in owned and row[3] in inline_comdats)

    def promoted(row):
        return (row[4] in owned and row[3] in inline_comdats and row[0] not in own_claims
                and not labelled[row[0]] and candidates[row[0]] == 1)

    suggestions = [row for row in rows if row[4] in owned and not promoted(row)]
    rows = [row for row in rows if row[4] not in owned or promoted(row)]
    rows, redundant = remove_redundant_function_placements(rows, own_function_claims)
    placed_functions -= len(redundant)
    # A VA_AT claim names its address and its body itself (the image's
    # claim fragments); no placement row repeats or contradicts it.
    va_at_rvas = {claim.rva for claim in va_at_claims}
    va_at_names = {portable(claim.name, claim.unit) for claim in va_at_claims}
    dropped = [row for row in rows if row[0] in va_at_rvas or row[3] in va_at_names]
    rows = [row for row in rows if row not in dropped]
    placed_functions -= sum(row[2] == "func" for row in dropped)
    placed_functions -= sum(row[2] == "func" for row in suggestions)
    log(f"[placements] {placed_functions} functions and {len(rows) - placed_functions} "
        f"data objects placed from {len(compiled)} compiled bodies of {len(units)} "
        f"units; {conflicts} function and {data_conflicts} data names or addresses "
        "ambiguous and dropped")
    if suggestions:
        log(f"[placements] {len(suggestions)} placements of the image's own units "
            "(`--suggest` lists them for their VA()/DATA() claims)")
    return (rows, suggestions) if want_suggestions else rows


def render(rows) -> str:
    image = paths.image_key()
    lines = [f"# GENERATED by `homm3 --image {image} placements --write` from the",
             "# image's compile of its units and its census; regenerate after a",
             "# census, manifest or shared-source change.",
             *common.provenance("homm3.census.placements"), HEADER]
    lines += [f"0x{rva:08x}\t0x{size:x}\t{kind}\t{name}\t{unit}\t{link}\t{why}"
              for rva, size, kind, name, unit, link, why in rows]
    return "\n".join(lines) + "\n"


def main(argv=None) -> int:
    parser = argparse.ArgumentParser(prog="homm3 placements", description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--write", action="store_true",
                        help="store config/retail/<image>/placements.tsv")
    parser.add_argument("--check", action="store_true",
                        help="fail when the committed table differs from the derivation")
    parser.add_argument("--suggest", metavar="UNIT", action="append",
                        help="list where the image's own UNIT's compiled functions "
                             "and data sit, for its VA()/DATA() claims (repeatable)")
    args = parser.parse_args(argv)
    if paths.is_game():
        print("[placements] the game spells its addresses in source; select "
              "another image with `homm3 --image KEY placements`", file=sys.stderr)
        return 1
    try:
        return _run(args)
    except MissingObjects as exc:
        print(f"[placements] refusing to derive: {exc}", file=sys.stderr)
        return 1


def _run(args) -> int:
    if args.suggest:
        _rows, suggestions = derive(want_suggestions=True)
        for rva, size, kind, name, unit, _linkage, why in suggestions:
            if unit in args.suggest:
                macro = "VA" if kind == "func" else "DATA"
                spelled = f"0x{rva + common.IMAGE_BASE:08x}"
                print(f"{unit}\t{macro}({spelled}{f', 0x{size:x}' if kind == 'func' else ''})"
                      f"\t{name}\t{why}")
        return 0
    text = render(derive())
    target = paths.retail_dir() / "placements.tsv"

    def body(text: str) -> list[str]:
        return [line for line in text.splitlines() if not line.startswith("#")]
    if args.check:
        if not target.is_file() or body(target.read_text()) != body(text):
            print(f"[placements] {target} differs from the derivation", file=sys.stderr)
            return 1
        return 0
    if args.write:
        target.write_text(text)
        print(f"[placements] wrote {target.relative_to(paths.ROOT)}")
    return 0


def logged_main(argv=None) -> int:
    from homm3.core.usage import append, run_logged
    import shlex
    argv = list(sys.argv[1:] if argv is None else argv)
    cmd = shlex.join(["homm3", f"--image={paths.image_key()}", "placements", *argv])
    return run_logged(main, argv,
                      lambda rc, **meta: append(paths.SHARED_BUILD / "homm3_usage.log",
                                                cmd, rc, **meta), failure_rc=1)


if __name__ == "__main__":
    sys.exit(logged_main())

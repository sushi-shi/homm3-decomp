"""Project a canonical header VA onto its comparison object.

The header owns the declaration/name; the chosen object is only the comparison
carrier. If its body stops emitting and no unique replacement is established,
a banked RVA keeps its existing carrier so missing code remains measurable.
New claims require a unique emitter or a unique neighbouring retail
contribution. No independent header-symbol ledger exists.
"""
from pathlib import Path

from homm3.core import common


def equivalent_emitter(mangled: str, emitters: set[str]) -> str | None:
    """Choose a stable carrier when every emitted COMDAT is identical.

    Header bodies can be emitted by several callers after their former carrier
    stops emitting them.  Equal code-and-relocation digests make those copies
    interchangeable comparison carriers; differing or unreadable copies remain
    ambiguous.
    """
    from homm3.retail_labels import source

    if len(emitters) < 2:
        return None
    digests = [source._base_authority_digests(unit).get(mangled)
               for unit in sorted(emitters)]
    if any(digest is None for digest in digests) or len(set(digests)) != 1:
        return None
    return min(emitters)


def claim_files(root: Path = common.HOMM3_DIR) -> list[Path]:
    from homm3.retail_labels import source
    from homm3.core import paths as image_paths
    head, _arity, _prototype = source.MACRO_HEADS['VA']
    # Shared headers spell the game's addresses; another image claims only
    # through its own include/<image>/ tree.
    from homm3.core import images
    return [path for path in images.own_files(root, 'include')
            if path.is_file() and path.suffix.lower() in {'.h', '.hpp', '.inl'}
            and head.search(source.mask_lexical_noise(path.read_text(errors='replace')))]


def image_shared_headers(root: Path = common.HOMM3_DIR) -> list[Path]:
    """The game's headers that carry the selected image's VA_AT or
    VA_COMPGEN_AT claims (objecttype.h's h3maped body); that image reads
    them through `source.image_view`. None for the game."""
    from homm3.retail_labels import source
    from homm3.core import images, paths as image_paths
    if image_paths.is_game() or not (root / 'include').is_dir():
        return []
    image = image_paths.image_key()
    out = []
    for path in sorted((root / 'include').rglob('*')):
        if (not path.is_file() or path.suffix.lower() not in {'.h', '.hpp', '.inl'}
                or images.foreign(path, root)
                or images.owned(path, root, image)):
            continue
        masked = source.mask_lexical_noise(path.read_text(errors='replace'))
        if any(args and args[0].strip() == image
               for head, _game_head in source.IMAGE_CLAIM_HEADS
               for _s, _e, args, _r in source.macro_invocations(masked, head)):
            out.append(path)
    return out


def project(paths: list[Path], functions: set[int], ir_maps: dict,
            rows_by_unit: dict, problems: list[str], *, policy, ownership=None) -> None:
    from homm3.retail_labels import source
    from homm3.match.source_ownership import collect, claim_definitions
    if not paths:
        return
    definitions, errors, _reached = ownership if ownership is not None else collect()
    problems.extend(f"{error} (FATAL)" for error in errors)
    # Clang omits annotate metadata for some linkonce_odr inline definitions
    # in LLVM IR. Its AST still attaches the annotation to the real body.
    # Prefer an object confirming the AST's exact mangled name. An existing
    # comparison binding can also measure a body which has stopped emitting;
    # it supplies only the carrier, never the source name.
    header_names = {d.va - common.IMAGE_BASE: d.mangled for d in claim_definitions(definitions)
                    if d.file.startswith('include/') and d.va is not None}
    for rva, unit in policy.reviewed.items():
        if rva not in header_names or unit not in rows_by_unit:
            problems.append(
                f"reviewed header comparison 0x{rva + common.IMAGE_BASE:08x} "
                f"in {unit}: no active header claim or comparison unit (FATAL)")
    banked = policy.for_units(ir_maps)
    anchors = [(row['rva'], unit) for unit, rows in rows_by_unit.items()
               for row in rows if row['kind'] == 'func']
    authorities = {unit: {name for group in source._base_authority_names(unit).values()
                          for name, _size in group} for unit in ir_maps}
    for path in paths:
        for row in source.scan_file(path, functions, problems):
            if row['channel'] != 'src-VA':
                continue
            rva = row['rva']
            mangled = header_names.get(rva)
            if not mangled:
                problems.append(
                    f"header VA(0x{rva + common.IMAGE_BASE:08x}) in {path.name}: "
                    f"no annotated active definition supplies its identity (FATAL)")
                continue
            emitters = {unit: spelling for unit in ir_maps
                        for spelling in [source.vc6_function_name(mangled, authorities[unit], unit)
                                         if mangled is not None else None]
                        if spelling is not None}
            carrier = policy.choose(rva, set(emitters), banked, anchors)
            if carrier not in emitters and rva not in policy.reviewed:
                carrier = equivalent_emitter(mangled, set(emitters)) or carrier
            if carrier is None:
                problems.append(
                    f"header VA(0x{rva + common.IMAGE_BASE:08x}) in {path.name}: "
                    f"no unique VC6 comparison carrier among {sorted(emitters)} (FATAL)")
                continue
            if carrier not in rows_by_unit:
                problems.append(f"header VA(0x{rva + common.IMAGE_BASE:08x}): "
                                f"comparison unit {carrier!r} is unavailable (FATAL)")
                continue
            row['unit'] = carrier
            row['joined'] = emitters.get(carrier, mangled)
            row['channel'] = 'src-VA+base' if carrier in emitters else 'src-VA+ir'
            if carrier not in emitters:
                problems.append(
                    f"header VA(0x{rva + common.IMAGE_BASE:08x}) in {path.name}: "
                    f"{carrier}.obj emits no {mangled!r}; retaining it as the "
                    f"banked comparison carrier to report the missing body")
            content = {name: size for group in source._base_authority_names(carrier).values()
                       for name, size in group}
            source._report_size_mismatch(carrier, row, row['joined'], content, problems)
            rows_by_unit[carrier].append(row)

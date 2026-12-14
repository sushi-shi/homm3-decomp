"""Order the Complete game with the unmodified VC6 linker.

LINK sorts executable COMDATs before eliminating dead code. A few otherwise
invisible entries affect where it places folded library functions. The first
pass moves whole input sections on copies and observes LINK's own choices.
The second names the actual surviving copies in /ORDER at the positions of
the corresponding retail members. Local functions use LINK's &group form.
The library archives, section payloads and relocation records are immutable.
"""
from __future__ import annotations

import json
import re
import string
from collections import defaultdict
from pathlib import Path

from homm3.build import layout_probe
from homm3.compare.canonicalize import CoffObject, _atomic_write
from homm3.core.tsv import read
from homm3.verify import icf_survivors as icf


def checked_inputs(project, base: Path) -> dict[str, str]:
    """Verify all raw objects, including the members that will go into archives."""
    from homm3.core import cc_wrap, compile_receipt, object_receipt, retail_source

    units = project.manifest['unit']
    default = project.manifest.get('build', {}).get('compiler', 'msvc6.0')
    presentations = retail_source.presentations(project.root, units)
    roots = [p for p in project.includes if p.is_dir()]
    compilers = {}
    hashes, objects, stale = {}, {}, []
    for spec in units:
        unit = spec['unit']
        path = base / (unit + '.obj')
        flags = project.manifest['flags'][spec['flags']]
        compiler = spec.get('compiler', default)
        if compiler not in compilers:
            msvc = (project.toolchain if compiler == default
                    else cc_wrap.compiler_dir(compiler, project.root))
            sdk = msvc / 'include'
            includes = retail_source.include_spellings(project.root, [sdk, *roots], {sdk: compiler})
            cl = cc_wrap.find_ci(msvc / 'bin', 'cl.exe')
            if not cl:
                raise ValueError(f'{compiler}: missing CL.EXE')
            compilers[compiler] = cl, [name for name, _ in includes]
        cl, includes = compilers[compiler]
        identity = presentations[unit]
        beside = retail_source.headers_beside(project.root, identity.source)
        expected = dict(source=identity.source, compiled=identity.compiled, includes=includes)
        if beside:
            expected['beside'] = [name for name, _ in beside]
        required = [project.root / spec['source'], project.root / 'config/project.toml', cl,
                    *(project.root / header for _, header in beside)]
        if object_receipt.current(path, flags=flags, required=required, hashes=hashes) is None:
            stale.append(unit)
            continue
        stamp = json.loads(path.with_suffix('.obj.inputs.json').read_text())
        if (stamp.get('retail') != expected
                or stamp['object_sha256'] != compile_receipt.digest(path)):
            stale.append(unit)
            continue
        objects[unit] = stamp['object_sha256']
    if stale:
        raise ValueError(f'{len(stale)} missing or stale object(s), rebuild {", ".join(stale[:8])}')
    return objects


def read_moves(path: Path, objects: list[Path]):
    """Two sequences of relative moves, each local to one input object."""
    modules = {p.stem: p.name for p in objects if p.suffix.lower() == '.obj'}
    plans = {stage: defaultdict(list) for stage in ('input', 'order')}
    seen = set()
    _, header, rows = read(path)
    if header != ['phase', 'unit', 'symbol', 'after'] or not rows:
        raise ValueError(f'{path}: expected a nonempty stock order plan')
    for row in rows:
        stage, unit = row['phase'], row['unit']
        name, after = row['symbol'], row['after']
        key = (stage, unit, name)
        if (stage not in plans or unit not in modules or not name or not after
                or name == after or key in seen):
            raise ValueError(f'{path}: invalid or repeated move {row}')
        seen.add(key)
        plans[stage][modules[unit]].append((name, after))
    return plans['input'], plans['order']


def _unique(items, what):
    hits = list(items)
    if len(hits) != 1:
        raise ValueError(f'{what}: expected one section, found {len(hits)}')
    return hits[0]


def _save_copy(path: Path, folder: Path, data: bytearray) -> Path:
    target = folder / path.name
    if target.is_symlink() or (target.exists() and path.samefile(target)):
        raise ValueError(f'{target} is not a private object copy')
    _atomic_write(target, data)
    return target


def _move_inputs(coff: CoffObject, module: icf.Module, moves: list[tuple[str, str]]) -> bytearray:
    """Keep debug children with their parents and renumber section references."""
    order = [s.index for s in coff.sections]

    def resolve(name):
        return _unique((s.index for s in module.sections if s.symbol == name
                        and s.storage == icf.EXTERNAL and not s.assoc and s.size
                        and s.characteristics & icf.IMAGE_SCN_MEM_EXECUTE
                        and coff.sections[s.index-1].name == '.text'),
                       f'{module.name}:{name}')

    for name, anchor in moves:
        index, after = resolve(name), resolve(anchor)
        children = [s.index for s in module.sections if s.assoc == index]
        if any(not coff.sections[i-1].name.startswith('.debug') for i in children):
            raise ValueError(f'{module.name}:{name} has non-debug children')
        block = [index, *children]
        if after in block:
            raise ValueError(f'{module.name}:{name} cannot follow its own section')
        for n in block:
            order.remove(n)
        at = order.index(after) + 1
        # Leave the anchor's immediately following debug records in place.
        debug = {s.index for s in module.sections if s.assoc == after
                 and coff.sections[s.index-1].name.startswith('.debug')}
        while at < len(order) and order[at] in debug:
            at += 1
        order[at:at] = block

    data = bytearray(coff.data)
    layout_probe.permute_sections(coff, data, {old: i for i, old in enumerate(order, 1)})
    return data


def prepare(objects: list[Path], moves, folder: Path) -> list[Path]:
    """The first link reads ordinary, unmarked inputs in the reviewed order."""
    result = []
    for path in objects:
        if path.name in moves:
            data = path.read_bytes()
            module = icf.read_module(path.name, data)
            if not module:
                raise ValueError(f'{path}: not a VC6 object')
            changed = _move_inputs(CoffObject(data), module, moves[path.name])
            path = _save_copy(path, folder, changed)
        result.append(path)
    return result


def _folds(link, survivors):
    """Return all folded entries and a map from requested to actual survivor."""
    groups = icf.check(link)
    if not groups or not all(g.agrees for g in groups):
        raise ValueError('the stock sort does not reproduce the verbose link')
    selected = {m: g.members[0] for g in groups for m in g.members}
    array = {s.ident: s for s in link.array()}
    if any(s.lines for s in array.values()):
        raise ValueError('stock order requires unmarked ICF inputs')
    requested = {}
    for row in survivors:
        member = link.resolve(row.symbol, row.module, (row.size, row.relocs))
        if (member not in selected or member in requested
                or array[member].key != (row.size, row.relocs)
                or array[selected[member]].key != (row.size, row.relocs)):
            raise ValueError(f'{row.module}:{row.symbol} is not a unique fold member')
        requested[member] = selected[member]
    if len(requested) != len(groups) or len(set(requested.values())) != len(groups):
        raise ValueError('expected one reviewed placement per fold group')
    return set(selected), requested


def _init_symbol(path: Path, store: str) -> str:
    """A file-static initializer's VC6 $E ordinal varies with the declarations."""
    from capstone import Cs, CS_ARCH_X86, CS_MODE_32
    from homm3.delink.coffx import Obj
    from homm3.verify.startup_bodies import Candidate
    candidate = Candidate(Obj(path))
    dis = Cs(CS_ARCH_X86, CS_MODE_32)
    hits = []
    for name in candidate.roots():
        body = candidate.body(name)
        # A3 moffs32 is the zero-addend store of EAX into a terrain mask.
        for offset, size, _, _ in dis.disasm_lite(body.payload, 0):
            if (size == 5 and body.payload[offset:offset+5] == b'\xa3' + bytes(4)
                    and (offset+1, store, 6) in body.relocations):
                hits.append(name)
    return _unique(hits, f'{path.name}: initializer storing {store}')


def _place(sections, moves, path):
    for name, after in moves:
        if after.startswith('init:'):
            after = _init_symbol(path, after.removeprefix('init:'))
        item = _unique((s for s in sections if s.symbol == name), f'{path.name}:{name}')
        anchor = _unique((s for s in sections if s.symbol == after), f'{path.name}:{after}')
        sections.remove(item)
        sections.insert(sections.index(anchor) + 1, item)


def _discarded(log: Path):
    """Names that LINK explicitly reports eliminating under /OPT:REF."""
    for line in log.read_text(errors='replace').splitlines():
        match = re.match(r'\s*Discarded (.*) from (.*)$', line)
        if match:
            yield match[2].strip(), icf._symbol(match[1])


def _plan(link, mapfile, objects, survivors, inputs, moves, discarded=()):
    paths = {p.name: p for p in objects}
    folded, requested = _folds(link, survivors)
    array = {s.ident: s for s in link.array()}
    # The map also lists folded names. Only one body occupies each address.
    addresses, live = set(), {}
    for va, name, tag in icf._map_functions(mapfile):
        if ':' not in tag:
            addresses.add(va)
            live[tag.lower(), name] = va
    sections = []
    for module in link.modules:
        if module.name not in paths:
            continue
        fixed = []
        for s in module.sections:
            if not s.symbol or not s.size or not s.characteristics & icf.IMAGE_SCN_MEM_EXECUTE:
                continue
            if s.ident in folded:
                if s.ident in requested:
                    fixed.append(s)
            elif (s.ident in array or s.symbol.startswith('_$E')) and (
                    module.name.lower(), s.symbol) in live:
                fixed.append(s)
        moved = {name for name, _ in inputs.get(module.name, ())}
        if moved.intersection(s.symbol for s in fixed):
            raise ValueError(f'{module.name}: an input move would move live code')
        _place(fixed, moves.get(module.name, ()), paths[module.name])
        sections.extend(array[requested[s.ident]] if s.ident in requested else s for s in fixed)
    moved = {(mod, sym) for mod, rows in inputs.items() for sym, _ in rows}
    losers = {(array[m].module, array[m].symbol) for m in folded - set(requested.values())}
    if (moved - losers - set(discarded)
            or moved.intersection((s.module, s.symbol) for s in sections)):
        raise ValueError('input moves require evidence of a discard or a losing fold member')
    if (not sections or len(sections) != len(addresses)
            or {live.get((s.module.lower(), s.symbol)) for s in sections} != addresses
            or len({s.ident for s in sections}) != len(sections)
            or any(s.module not in paths for s in sections)):
        raise ValueError('the order does not cover the direct code contributions exactly once')
    return sections


def _name_groups(data: bytes, groups: dict[int, str]) -> bytearray:
    """Give local .text runs a subgroup name without making a symbol external."""
    coff = CoffObject(data)
    out = bytearray(data)
    for index, name in groups.items():
        section = coff.sections[index-1]
        if section.name != '.text' or len(name) != 8:
            raise ValueError(f'unexpected order group {name} for section {index}')
        definition = _unique((s for s in coff.symbols.values() if s.section == index
                              and s.storage_class == icf.STATIC and s.aux_count
                              and s.name == section.name), f'section {index} definition')
        for start in (section.header_offset, definition.offset):
            out[start:start+8] = name.encode('ascii')
    return out


def _directives(sections: list[icf.IcfSection]):
    # LINK's &.text$XX orders an entire subgroup in .text. Adjacent static
    # entries of one module need just one name when already in section order.
    letters = string.ascii_uppercase + string.digits
    suffixes = iter(a + b for a in letters for b in letters)
    groups = defaultdict(dict)
    order = []
    previous = None
    for s in sections:
        if s.storage == icf.STATIC:
            if not previous or s.module != previous.module or s.index <= previous.index:
                suffix = next(suffixes, None)
                if suffix is None:
                    raise ValueError('exhausted short .text subgroup names')
                group = '.text$' + suffix
                order.append('&' + group)
            groups[s.module][s.index] = group
            previous = s
        elif s.storage == icf.EXTERNAL and s.symbol.startswith(('?', '_', '@')):
            order.append(s.symbol.removeprefix('_'))
            previous = None
        else:
            raise ValueError(f'no /ORDER spelling for {s.module}:{s.symbol}')
    if len(set(order)) != len(order):
        raise ValueError('duplicate LINK /ORDER entry')
    return order, groups


def ordered_inputs(objects, discovery, survivors, inputs, moves, folder):
    """Read the real /VERBOSE decisions. Order their surviving names and local runs."""
    log = discovery.with_suffix('.link.log')
    link = icf.VerboseLink.read(log, discovery.with_suffix('.objs.rsp'))
    sections = _plan(link, discovery.with_suffix('.map'), objects, survivors, inputs, moves,
                     _discarded(log))
    order, groups = _directives(sections)
    folder.mkdir(parents=True, exist_ok=True)
    result = [_save_copy(p, folder, _name_groups(p.read_bytes(), groups[p.name]))
              if p.name in groups else p for p in objects]
    order_file = folder / 'code.order'
    _atomic_write(order_file, ('\n'.join(order) + '\n').encode('ascii'))
    print(f'[stock-order] {len(sections)} direct bodies, {len(order)} /ORDER entries')
    return result, order_file

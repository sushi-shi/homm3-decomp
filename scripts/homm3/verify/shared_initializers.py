"""Match CRT bodies emitted identically by many units for header statics.

Some header statics have no authored storage owner: for example VC6's
`std::ctype<unsigned short>::id` is initialized in every unit that includes
<xlocale>, under a compiler-private one-byte COMMON guard, with an empty
destructor registered through `_atexit`. The startup comparison needs a
source DATA anchor and therefore cannot select those roots.

Here a retail CRT root is credited only when a current raw object emits a
complete body that agrees byte for byte, including every relocation site.
Named code targets must resolve through the model or through an emitted local
body that itself matches completely. Compiler-private COMMON data can be bound
only when every matching copy agrees on one address, the retail storage is
zero-filled, and no model claim already owns that address. Identical copies
identify the header definition, never the retail unit that emitted them.
"""
from __future__ import annotations

from bisect import bisect_right
from collections import Counter, defaultdict
from hashlib import sha256
import struct

from homm3.core import compile_receipt, msvc_names
from homm3.core import object_receipt
from homm3.core.tsv import read
from homm3.delink.coffx import Obj
from homm3.verify.source_initializers import verified_roots
from homm3.verify.startup_bodies import Candidate, match
from homm3.core.images import path as _image_path

DIR32, REL32 = 6, 20
CTYPE_GUARD = '??_B?1???id@?$ctype@G@std@@$D@@9@51'
CTYPE_CLEANUP = '?id@?$ctype@G@std@@$E'
STREAMS = (('__Ios_init', 'Init@ios_base'), ('__Wios_init', '_Winit'))


def commons(obj):
    """Compiler-private data: {name: size}.

    COMMON symbols carry their size. A header's file-static object (such as
    <iostream>'s `_Ios_init`) is a static symbol in uninitialized storage;
    only its first byte is checked, since candidate placement proves no
    retail extent.
    """
    result, statics = {}, defaultdict(list)
    for index, value, section in obj.iter_symbols():
        storage = obj.buf[obj.symptr + index*18 + 16]
        name = obj.sym_name(index)
        if section == 0 and value and storage == 2:
            result[name] = value
        elif (section > 0 and storage == 3 and not name.startswith('.')
              and obj.section_table[section - 1]['characteristics'] & 0x80):
            statics[section].append((value, name))
    for rows in statics.values():
        for value, name in rows:
            # Candidate placement does not give a retail extent: bind the
            # address only and leave the object's size to its DATA owner.
            result[name] = 1
            FILE_STATIC.add(name)
    return result


#: Names of file statics seen by `commons`; each belongs to one unit only.
FILE_STATIC = set()


def proposals(body, rva, actual, image, private, targets=None):
    """Private-data bindings implied by one retail copy, or None on conflict.

    Unrelocated bytes must agree, and a call to a name the model already
    places must reach that address.
    """
    if len(body.payload) != len(actual):
        return None
    for off, name, kind in body.relocations:
        known = (targets or {}).get(msvc_names.mask(name))
        if kind == REL32 and known:
            addend = struct.unpack_from('<i', body.payload, off)[0]
            destination = rva + off + 4 + struct.unpack_from('<i', actual, off)[0] - addend
            if destination not in known:
                return None
    relocated = set()
    for off, _, _ in body.relocations:
        relocated.update(range(off, off+4))
    if any(a != b for i, (a, b) in enumerate(zip(body.payload, actual))
           if i not in relocated):
        return None
    result = {}
    for off, name, kind in body.relocations:
        if kind == DIR32 and name in private:
            addend = struct.unpack_from('<i', body.payload, off)[0]
            target = struct.unpack_from('<I', actual, off)[0] - image.image_base - addend
            if result.setdefault(name, target) != target:
                return None
    return result


def _split_guard(candidate, name, private):
    """The editors count two aligned contributions as one function.

    Resolve only the internal E9, to the end of the guard's emitted padding.
    The registrar must be the local code the COFF relocation actually names.
    """
    guard = candidate.body(name)
    if (not guard or len(guard.payload) != 25 or guard.padding != b'\x90'*7
            or guard.payload[:2] != b'\x8a\x0d' or guard.payload[14:16] != b'\x88\x0d'
            or guard.payload[-5:] != b'\xe9' + bytes(4)
            or private.get(CTYPE_GUARD) != 1 or candidate.symbols.get(CTYPE_GUARD)
            or len(guard.relocations) != 3):
        return None
    target = guard.relocations[-1][1]
    if guard.relocations != ((2, CTYPE_GUARD, DIR32), (16, CTYPE_GUARD, DIR32),
                             (21, target, REL32)):
        return None
    registrar, cleanup = candidate.body(target), candidate.body(CTYPE_CLEANUP)
    if (not registrar or registrar.payload != b'\x68'+bytes(4)+b'\xe8'+bytes(4)+b'\x59\xc3'
            or registrar.relocations != ((1, CTYPE_CLEANUP, DIR32), (6, '_atexit', REL32))
            or not cleanup or cleanup.payload != b'\xc3' or cleanup.relocations):
        return None
    obj = candidate.obj
    roots = candidate.roots()
    if (roots.count(name) != 1 or target in roots or CTYPE_CLEANUP in roots
            or candidate.symbols.get('_atexit')
            or any(s['reloc_count'] != len(obj.typed_relocations(s['index']))
                   for s in obj.section_table if s['name'] == '.CRT$XCU')):
        return None
    for part, storage in ((guard, 3), (registrar, 3), (cleanup, 2)):
        sn = candidate.symbols[part.name][0][1]
        section = obj.section_table[sn-1]
        if (section['name'] != '.text' or part.alignment != 16
                or section['characteristics'] & 0x200000e0 != 0x20000020
                or section['size'] != len(part.payload) + len(part.padding)
                or section['reloc_count'] != len(part.relocations)
                or obj.section_members(sn) != [(0, part.name, storage)]
                or any(part.payload[o:o+4] != bytes(4) for o, _, _ in part.relocations)):
            return None
    return (guard.payload[:-4] + struct.pack('<i', len(guard.padding))
            + guard.padding + registrar.payload)


def _split_matches(image, roots, census, sizes, targets, anchors, witnesses, fresh):
    """Use the COMMON and folded destructor already proved by a whole initializer.

    The campaign editor has two different one-byte ret cleanups. An identical
    empty body alone cannot decide which of them this registration names.
    """
    pairs = {(guard, cleanup) for unit, guard, cleanup in anchors if unit in fresh}
    if len(pairs) != 1 or len(targets.get('_atexit', ())) != 1:
        return []
    guard, cleanup = pairs.pop()
    atexit, = targets['_atexit']
    counts = Counter(int(r['rva'], 0) for r in census)
    if (not sizes.get(atexit) or image.relocs_in(guard-3, guard+1) or counts[cleanup] != 1
            or not any(r['slot'] == '-' and int(r['rva'], 0) == cleanup for r in census)):
        return []
    templates = {}
    for stem, candidate, private, name in witnesses:
        if stem in fresh and (raw := _split_guard(candidate, name, private)):
            templates.setdefault(raw, (stem, name))
    if not templates:
        return []
    members = [(int(r['slot'], 0), int(r['rva'], 0)) for r in census if r['slot'] != '-']
    slots = Counter(slot for slot, _ in members)
    single = {a for slot, a in members if slots[slot] == counts[a] == 1}
    lo, hi = image.pe.text_span()
    matches = []
    for rva in roots:
        if (sizes[rva] != 44 or rva % 16 or rva not in single
                or not lo <= rva < rva+44 <= hi
                or any(a != rva and a < rva+44 and rva < a+n for a, n in sizes.items())
                or image.relocs_in(rva-3, rva+44) != [rva+2, rva+16, rva+33]):
            continue
        actual = image.pe.read(rva, 44)
        for raw, (stem, name) in templates.items():
            expected = bytearray(raw)
            for offset in (2, 16):
                struct.pack_into('<I', expected, offset, image.image_base + guard)
            struct.pack_into('<I', expected, 33, image.image_base + cleanup)
            struct.pack_into('<i', expected, 38, atexit - (rva+42))
            if expected == actual:
                matches.append(dict(unit=stem, symbol=name, rva=rva, size=44,
                                    source=f'{stem} (identical header copy)'))
    return matches


def _stream_pair(candidate, targets, sizes):
    """Two consecutive <iostream> entries with adjacent file-static bytes."""
    obj = candidate.obj
    pair, storage = [], []
    for data, cls in STREAMS:
        if len(candidate.symbols.get(data, ())) != 1 or targets.get(data):
            return None
        offset, sn = candidate.symbols[data][0]
        sec = obj.section_table[sn-1]
        if (sec['name'] != '.bss' or sec['characteristics'] & 0x200000e0 != 0x80
                or offset >= sec['size'] or sec['reloc_count']
                or any(obj.section_payload(sn))
                or [m for m in obj.section_members(sn) if m[0] == offset] != [(offset, data, 3)]):
            return None
        storage.append((sn, offset))
        roots = [candidate.body(n) for n in candidate.roots()
                 if (1, data, DIR32) in candidate.body(n).relocations]
        if len(roots) != 1 or len(roots[0].relocations) != 4:
            return None
        root = roots[0]
        callback = root.relocations[2][1]
        child = candidate.body(callback)
        ctor, dtor = (f'??{k}{cls}@std@@QAE@XZ' for k in '01')
        if (not child or targets.get(callback) or callback in candidate.roots()
                or root.payload != bytes.fromhex('b900000000 e800000000 6800000000 e800000000 59c3')
                or root.relocations != ((1, data, DIR32), (6, ctor, REL32),
                                        (11, callback, DIR32), (16, '_atexit', REL32))
                or child.payload != b'\xb9'+bytes(4)+b'\xe9'+bytes(4)
                or child.relocations != ((1, data, DIR32), (6, dtor, REL32))):
            return None
        for target in (ctor, dtor, '_atexit'):
            known = targets.get(target, ())
            if len(known) != 1 or not sizes.get(next(iter(known))):
                return None
        for body in (root, child):
            sn = candidate.symbols[body.name][0][1]
            sec = obj.section_table[sn-1]
            if (sec['name'] != '.text' or body.padding or sec['size'] != len(body.payload)
                    or sec['characteristics'] & 0x200000e0 != 0x20000020
                    or sec['reloc_count'] != len(body.relocations)
                    or obj.section_members(sn) != [(0, body.name, 3)]):
                return None
        pair.append((root.name, callback))
    if storage[0] != (storage[1][0], storage[1][1]+1):
        return None
    for sec in obj.section_table:
        if sec['name'] == '.CRT$XCU':
            rel = obj.typed_relocations(sec['index'])
            if len(rel) == sec['reloc_count'] and any(
                    t == (pair[0][0], DIR32) and rel.get(i+4) == (pair[1][0], DIR32)
                    for i, t in rel.items()):
                return pair
    return None


def _stream_matches(image, roots, census, sizes, targets, occupied, blocked, witness, result):
    """Bind the two bytes per copy only. They are not shared COMMON symbols."""
    stem, candidate, pair = witness
    roles = defaultdict(list)
    for r in census:
        roles[int(r['rva'], 0)].append(int(r['slot'], 0) if r['slot'] != '-' else None)
    slots = Counter(s for entries in roles.values() for s in entries)
    lo, hi = image.pe.text_span()
    copies, used = [], Counter()
    for start in sorted(roots):
        if sizes[start] != 22 or start+32 not in roots or len(roles[start]) != 1:
            continue
        slot = roles[start][0]
        if (slot is None or slots[slot] != 1 or slots[slot+1] != 1 or roles[start+32] != [slot+1]
                or roles[start+22] != [None] or roles[start+54] != [None]
                or not lo <= start < start+64 <= hi or blocked.intersection((start+22, start+54))
                or any(a in sizes and a-start not in (22, 32, 54)
                       for a in range(start+1, start+64))
                or (sizes.get(start+22), sizes.get(start+32), sizes.get(start+54)) != (10, 22, 10)
                or image.relocs_in(start-3, start+64) != [start+i for i in (1, 11, 23, 33, 43, 55)]):
            continue
        raw = image.pe.read(start, 22)
        if not raw or len(raw) != 22:
            continue
        narrow = struct.unpack_from('<I', raw, 1)[0] - image.image_base
        if (any(a <= narrow and narrow-1 < b for a, b in occupied)
                or image.relocs_in(narrow-4, narrow+1)
                or any(image.classify_storage(a) != 'data-loader-zero-tail'
                       for a in (narrow-1, narrow))):
            continue
        local = dict(targets)
        for k, (name, callback) in enumerate(pair):
            rva = start+32*k
            local[STREAMS[k][0]] = {narrow-k}
            verdict, children, _ = match(candidate, name, rva, image, sizes, local)
            if verdict != 'exact' or children != [(callback, rva+22, 10)]:
                break
        else:
            copies.append((start, narrow))
            used.update((narrow, narrow-1))
    for start, narrow in copies:
        if used[narrow] != 1 or used[narrow-1] != 1:
            continue
        for k, (name, callback) in enumerate(pair):
            rva = start+32*k
            result['matches'].append(dict(unit=stem, symbol=name, rva=rva, size=22,
                source=f'{stem} (identical header copy)', destination=narrow-k))
            result['dependencies'].append(dict(unit=stem, symbol=callback, rva=rva+22,
                                               size=10, root=rva, verdict='exact'))


def compare(project, pe, model, excluded=(), library_names=None):
    """Return exact shared bodies, their dependencies and COMMON bindings."""
    from homm3.core.cc_wrap import scan_header_deps
    from homm3.delink.image import Image
    from homm3.retail_labels.censuses import functions
    result = dict(matches=[], dependencies=[], bindings=[], gaps=[])
    image = Image(pe)
    census = read(project.root / _image_path('config/retail/init-thunks.tsv'))[2]
    roots = verified_roots(pe, census, image=image)
    if not roots:
        result['gaps'].append('retail CRT table does not verify'); return result
    sizes = {row['rva']: row['size'] for row in functions()}
    claimed = {b.rva for b in model.functions if b.channel}
    open_roots = [rva for rva in roots if rva not in excluded and rva not in claimed
                  and rva in sizes]
    targets = defaultdict(set)
    for b in model.functions + model.data:
        for entry in (b, *b.aliases):
            if entry.name and entry.channel:
                targets[msvc_names.mask(entry.name)].add(b.rva)
    from homm3.verify.local_cleanups import runtime_names
    for name, rvas in runtime_names(library_names).items():
        targets[name].update(rvas)
    owned = [(b.rva, b.rva + max(b.size, 1)) for b in model.data if b.channel]
    compiler = [p for p in (project.toolchain / 'bin').iterdir()
                if p.is_file() and p.suffix.lower() in ('.exe', '.dll')]
    hashes, receipts, witnesses = {}, {}, []
    for unit in project.manifest['unit']:
        stem, source = unit['unit'], project.root / unit['source']
        path = project.root / _image_path(f'build/objdiff/base/{stem}.obj')
        if not path.is_file():
            continue
        obj = Obj(path)
        candidate = Candidate(obj)
        private = commons(obj)
        names = [n for n in candidate.roots()
                 if any(k == DIR32 and t in private
                        for _, t, k in candidate.body(n).relocations)]
        if not names:
            continue
        required = [source, project.root / 'config/project.toml', *compiler,
                    *scan_header_deps(source, project.toolchain / 'include', *project.includes)]
        flags = project.manifest['flags'][unit['flags']]
        inputs = object_receipt.current(path, flags=flags, required=required, hashes=hashes)
        if inputs is None or compile_receipt.digest(path) != sha256(obj.buf).hexdigest():
            result['gaps'].append(f'{stem}: source object missing or stale'); continue
        receipts[stem] = (path, flags, inputs, sha256(obj.buf).hexdigest())
        witnesses.extend((stem, candidate, private, name) for name in names)

    # One pattern per distinct emitted body, with every unit that emits it.
    patterns, streams = defaultdict(list), {}
    for stem, candidate, private, name in witnesses:
        body = candidate.body(name)
        # The game's separately padded /O2 statics retain their TU proof.
        if (len(body.payload) == 22 and not body.padding
                and any((1, s, DIR32) in body.relocations for s, _ in STREAMS)):
            streams[stem] = candidate
            continue
        patterns[(body.payload, body.relocations)].append((stem, candidate, private, name))

    # Identical bytes can carry different compiler-private names (e.g. the
    # num_get and num_put facet guards). Retail keeps each object's code
    # contiguous, so such a tie is broken only by the unit that owns the
    # nearest preceding claimed source function; otherwise it stays open.
    owners = sorted((b.rva, b.unit) for b in model.functions
                    if b.channel in ('src', 'src_compgen', 'src_dyninit') and b.unit)
    starts = [rva for rva, _ in owners]

    def enclosing(rva):
        index = bisect_right(starts, rva) - 1
        return owners[index][1] if index >= 0 else None

    proposed = defaultdict(set)
    hits = defaultdict(list)
    for rva in open_roots:
        actual = pe.read(rva, sizes[rva])
        if actual is None:
            continue
        found = []
        unit = enclosing(rva)
        for emitters in patterns.values():
            stem, candidate, private, name = emitters[0]
            binding = proposals(candidate.body(name), rva, actual, image, private, targets)
            if binding is None:
                continue
            # A file static identifies storage of its own unit only.
            if any(symbol in FILE_STATIC for symbol in binding):
                emitters = tuple(e for e in emitters if e[0] == unit)
                if not emitters:
                    continue
            found.append((emitters, binding))
        if len({tuple(sorted(b)) for _, b in found}) > 1:
            found = [(tuple(e for e in emitters if e[0] == unit), b)
                     for emitters, b in found]
            found = [(emitters, b) for emitters, b in found if emitters]
            if len({tuple(sorted(b)) for _, b in found}) != 1:
                result['gaps'].append(f'{rva:#x}: identical bodies name different '
                                      'private data and no enclosing unit decides')
                continue
        for emitters, binding in found:
            stem, candidate, private, name = emitters[0]
            hits[rva].append((stem, candidate, private, name, binding))
            for symbol, target in binding.items():
                proposed[symbol].add(target)

    bound = {}
    claimants = defaultdict(set)
    for symbol, addresses in proposed.items():
        for address in addresses:
            claimants[address].add(symbol)
    for symbol, addresses in sorted(proposed.items()):
        if len(addresses) != 1:
            result['gaps'].append(f'{symbol}: copies disagree on its address'); continue
        address = next(iter(addresses))
        if len(claimants[address]) != 1:
            result['gaps'].append(f'{symbol}: {address:#x} is also proposed for '
                                  + ', '.join(sorted(claimants[address] - {symbol})))
            continue
        size = max(private.get(symbol, 0) for emitters in patterns.values()
                   for _, _, private, _ in emitters)
        if any(lo < address + size and address < hi for lo, hi in owned):
            result['gaps'].append(f'{symbol}: {address:#x} already has a model owner'); continue
        if (image.sec_name(address) != '.data' or image.off(address) is not None
                or image.payload(address, size) != bytes(size)):
            result['gaps'].append(f'{symbol}: {address:#x} is not zero-filled storage'); continue
        bound[symbol] = (address, size)
    for symbol, (address, size) in sorted(bound.items(), key=lambda x: x[1]):
        result['bindings'].append(dict(symbol=symbol, rva=address, size=size))

    anchors = []
    for rva in open_roots:
        exact = []
        for stem, candidate, private, name, binding in hits.get(rva, ()):
            if any(symbol not in bound for symbol in binding):
                continue
            local = defaultdict(set, targets)
            for symbol, (address, _) in bound.items():
                local[msvc_names.mask(symbol)].add(address)
            verdict, children, reason = match(candidate, name, rva, image, sizes, local)
            if verdict == 'exact':
                exact.append((stem, name, children, binding))
        if len(exact) != 1:
            if exact:
                result['gaps'].append(f'ambiguous shared initializer at {rva:#x}')
            continue
        stem, name, children, binding = exact[0]
        result['matches'].append(dict(unit=stem, symbol=name, rva=rva, size=sizes[rva],
                                      source=f'{stem} (identical header copy)'))
        for child, address, size in children:
            if (child == CTYPE_CLEANUP and size == 1 and CTYPE_GUARD in binding
                    and bound[CTYPE_GUARD][1] == 1):
                anchors.append((stem, binding[CTYPE_GUARD], address))
            result['dependencies'].append(dict(unit=stem, symbol=child, rva=address,
                                               size=size, root=rva, verdict='exact'))

    fresh, final = set(), {}
    for stem, (path, flags, inputs, digest) in receipts.items():
        if (object_receipt.current(path, flags=flags, required=inputs, hashes=final) == inputs
                and compile_receipt.digest(path) == digest):
            fresh.add(stem)
        else:
            result['gaps'].append(f'{stem}: source inputs changed during comparison')
    result['matches'] = [r for r in result['matches'] if r['unit'] in fresh]
    kept = {r['rva'] for r in result['matches']}
    result['dependencies'] = [r for r in result['dependencies']
                              if r['unit'] in fresh and r['root'] in kept]
    result['matches'].extend(_split_matches(
        image, [r for r in open_roots if r not in kept], census, sizes,
        targets, anchors, witnesses, fresh))
    for stem, candidate in streams.items():
        if stem in fresh and (pair := _stream_pair(candidate, targets, sizes)):
            occupied = owned + [(a, a+n) for a, n in bound.values()]
            blocked = claimed | set(excluded) | {r['rva'] for r in result['dependencies']}
            _stream_matches(image, set(open_roots)-kept, census, sizes, targets,
                            occupied, blocked, (stem, candidate, pair), result)
            break
    return result

"""Compare source-emitted CRT bodies anchored by ordinary DATA declarations.

The declared objects identify possible retail roots; full raw COFF bytes and
named relocations decide the verdict. Unnamed local cleanup bodies must also
compare completely. No address is inferred for an unknown data reference.
"""
from collections import Counter, defaultdict
from dataclasses import dataclass
from hashlib import sha256
import struct

from capstone import Cs, CS_ARCH_X86, CS_MODE_32

from homm3.core import compile_receipt, msvc_names
from homm3.core import object_receipt
from homm3.core.tsv import read
from homm3.delink.coffx import Obj
from homm3.verify.source_initializers import verified_roots
from homm3.core.images import path as _image_path


@dataclass(frozen=True)
class Body:
    name: str
    payload: bytes
    relocations: tuple
    padding: bytes
    alignment: int


class Candidate:
    def __init__(self, obj):
        self.obj = obj
        self.symbols = defaultdict(list)
        self.cache = {}
        for i, value, section in obj.iter_symbols():
            if section > 0:
                self.symbols[obj.sym_name(i)].append((value, section))

    def body(self, name):
        if name in self.cache:
            return self.cache[name]
        self.cache[name] = None
        if len(self.symbols[name]) != 1:
            return None
        offset, sn = self.symbols[name][0]
        sec = self.obj.section_table[sn-1]
        if offset or not sec['characteristics'] & 0x20:
            return None
        raw = self.obj.section_payload(sn)
        payload = raw.rstrip(b'\x90\xcc')
        ins = list(Cs(CS_ARCH_X86, CS_MODE_32).disasm(payload, 0))
        if (not ins or ins[-1].mnemonic not in ('ret', 'jmp')
                or sum(i.size for i in ins) != len(payload)):
            return None
        relocations = self.obj.typed_relocations(sn)
        covered = set()
        for off, (_, kind) in relocations.items():
            word = set(range(off, off+4))
            if (kind not in (6, 20) or off < 0 or off+4 > len(payload)
                    or covered & word):
                return None
            if kind == 20 and not any(i.mnemonic in ('call', 'jmp')
                    and i.size == 5 and i.address+1 == off for i in ins):
                return None
            covered |= word
        result = Body(name, payload, tuple(sorted((off, name, kind)
                      for off, (name, kind) in relocations.items())),
                      raw[len(payload):], sec['alignment'])
        self.cache[name] = result
        return result

    def roots(self):
        result = []
        for sec in self.obj.section_table:
            if sec['name'] != '.CRT$XCU':
                continue
            payload = self.obj.section_payload(sec['index'])
            for off, (name, kind) in self.obj.typed_relocations(sec['index']).items():
                if (kind == 6 and off % 4 == 0 and off+4 <= len(payload)
                        and payload[off:off+4] == bytes(4) and self.body(name)):
                    result.append(name)
        return result


def match(candidate, name, rva, image, sizes, targets, *, assigned=None, trail=(),
          resolve_code=None):
    """Check a whole body and any unpaired local code it references.

    Returns exact dependencies only after every edge and byte verifies. Known
    identities cannot be overridden by a same-shaped function at another VA.
    An EH caller can supply a resolver for COMDATs emitted by other units.
    """
    assigned = {} if assigned is None else assigned
    body = candidate.body(name)
    if not body or rva not in sizes:
        return 'unresolved', [], 'candidate body or reviewed retail extent absent'
    if name in trail or len(trail) >= 32:
        return 'unresolved', [], 'recursive unpaired code graph'
    if name in assigned and assigned[name] != rva:
        return 'mismatch', [], 'one emitted symbol refers to different retail bodies'
    assigned[name] = rva
    if len(body.payload) != sizes[rva]:
        return 'mismatch', [], 'body size differs'
    actual = image.pe.read(rva, sizes[rva])
    if actual is None or len(actual) != sizes[rva]:
        return 'unresolved', [], 'retail body unavailable'
    required = {rva+off for off, _, kind in body.relocations if kind == 6}
    if required != set(image.relocs_in(rva, rva+sizes[rva])):
        return 'mismatch', [], 'relocation sites differ'
    expected = bytearray(body.payload)
    dependencies, unresolved = [], []
    for off, target, kind in body.relocations:
        addend = struct.unpack_from('<i', body.payload, off)[0]
        destination = ((struct.unpack_from('<I', actual, off)[0]-image.image_base-addend)
                       if kind == 6 else
                       rva+off+4+struct.unpack_from('<i', actual, off)[0]-addend)
        known = targets.get(msvc_names.mask(target), set())
        if known:
            if destination not in known:
                return 'mismatch', [], f'named target differs: {target}'
        elif resolve_code is not None:
            if not resolve_code(target, destination):
                unresolved.append(f'unpaired reference: {target}')
        elif candidate.body(target):
            verdict, children, reason = match(candidate, target, destination,
                image, sizes, targets, assigned=assigned, trail=trail+(name,))
            if verdict == 'mismatch':
                return verdict, [], f'{target}: {reason}'
            if verdict != 'exact':
                unresolved.append(f'{target}: {reason}')
            else:
                dependencies.append((target, destination, sizes[destination]))
                dependencies.extend(children)
        else:
            unresolved.append(f'unpaired reference: {target}')
        # Copied fields are NOT ignored: the identity above must verify, or
        # the entire comparison is explicitly unresolved/mismatching.
        expected[off:off+4] = actual[off:off+4]
    if bytes(expected) != actual:
        return 'mismatch', [], 'instruction bytes differ'
    if unresolved:
        return 'unresolved', [], '; '.join(sorted(set(unresolved)))
    return 'exact', sorted(set(dependencies)), ''


def bindings(model, enrolled, unit, emitted):
    """Use the existing model and same-TU names, including anonymous data."""
    from homm3.retail_labels.source import vc6_function_name
    names, local, owners = defaultdict(set), defaultdict(set), {}
    for b in model.functions + model.data:
        for entry in (b, *b.aliases):
            if entry.name and entry.channel:
                names[msvc_names.mask(entry.name)].add(b.rva)
                if entry.unit == unit:
                    local[msvc_names.mask(entry.name)].add(b.rva)
    for b in model.data:
        if b.channel == 'src' and b.size and b.unit == unit:
            owners[msvc_names.mask(b.name)] = b
    for row in enrolled:
        if 'gap' in row.get('provenance', ''):
            continue
        name, rva = msvc_names.mask(row['name']), int(row['rva'], 0)
        names[name].add(rva)
        if row['object'].removesuffix('.c') == unit:
            local[name].add(rva)
    names.update(local)
    for spelling in list(local):
        if '@?A0x' not in spelling:
            continue
        actual = vc6_function_name(spelling, emitted, unit)
        if actual:
            key = msvc_names.mask(actual)
            names[key].update(local[spelling])
            if spelling in owners:
                owners[key] = owners[spelling]
    return names, owners


def source_anchors(body, owners):
    found = {owners[msvc_names.mask(name)].rva: owners[msvc_names.mask(name)]
             for _, name, kind in body.relocations
             if kind == 6 and msvc_names.mask(name) in owners}
    return [found[rva] for rva in sorted(found)]


def helper_source_anchors(candidate, body, owners, targets):
    """Find owners in local bodies that ``match`` must recursively compare.

    A known callee's identity alone does not prove its accesses, so do not
    borrow anchors from it. Cycles and excessive depth leave the root open,
    just as in the strict matcher. This selects candidates; it credits no bytes.
    """
    found = {}

    def visit(body, trail):
        if body.name in trail or len(trail) >= 32:
            return False
        for owner in source_anchors(body, owners):
            found[owner.rva] = owner
        for _, name, _ in body.relocations:
            if targets.get(msvc_names.mask(name)):
                continue
            child = candidate.body(name)
            if child and not visit(child, trail + (body.name,)):
                return False
        return True

    return [found[rva] for rva in sorted(found)] if visit(body, ()) else []


def paired_roots(owners, roots, references):
    # At least one reference into every declared owner must be present. This
    # only selects candidates: all addends/targets/bytes still have to match.
    return [rva for rva in roots if all(any(b.rva <= target < b.rva+b.size
                for target in references[rva]) for b in owners)]


@dataclass(frozen=True)
class _MapCleanup:
    """The startup comparison sees one cleanup including the std::map destructor."""
    candidate: Candidate
    owner: object
    constructor: Body
    registrar: Body
    cleanup: Body

    def body(self, name):
        return self.cleanup if name == self.cleanup.name else self.candidate.body(name)


def _map_cleanup(candidate, name, owners, targets, sizes):
    """Follow the CRT call/jump and atexit argument to a private cleanup.

    Both editors count the resource cache's ECX setup, tail jump, emitted
    alignment gap and whole std::map destructor as a single body.
    Resolve just that internal jump. The regular matcher must still place
    every named operand of both contributions.
    """
    root = candidate.body(name)
    if root.payload != b'\xe8'+bytes(4)+b'\xe9'+bytes(4) or len(root.relocations) != 2:
        return None
    ctor, reg = (candidate.body(t) for _, t, _ in root.relocations)
    if (not ctor or not reg or root.relocations != ((1, ctor.name, 20), (6, reg.name, 20))
            or reg.payload != b'\x68'+bytes(4)+b'\xe8'+bytes(4)+b'\x59\xc3'
            or len(reg.relocations) != 2):
        return None
    stub = candidate.body(reg.relocations[0][1])
    if (not stub or reg.relocations != ((1, stub.name, 6), (6, '_atexit', 20))
            or stub.payload != b'\xb9'+bytes(4)+b'\xe9'+bytes(4)
            or stub.padding != b'\x90'*6 or len(stub.relocations) != 2):
        return None
    data, dtor = (t for _, t, _ in stub.relocations)
    owner = owners.get(msvc_names.mask(data))
    tail = candidate.body(dtor)
    if (not owner or owner.size != 16 or not tail or not tail.payload.endswith(b'\xc3')
            or not dtor.startswith('??1?$map@') or not dtor.endswith('@@QAE@XZ')
            or stub.relocations != ((1, data, 6), (6, dtor, 20))
            or len(ctor.payload) != 23 or len(ctor.relocations) != 2
            or ctor.payload[11] != 0xb9 or ctor.payload[16] != 0xe8):
        return None
    make = ctor.relocations[1][1]
    if (ctor.relocations != ((12, data, 6), (17, make, 20))
            or not make.startswith('??0'+dtor[3:-2])):
        return None
    obj = candidate.obj
    if len(candidate.symbols[data]) != 1:
        return None
    offset, sn = candidate.symbols[data][0]
    storage = obj.section_table[sn-1]
    if (storage['name'] != '.bss' or storage['characteristics'] & 0x200000e0 != 0x80
            or offset+owner.size > storage['size'] or storage['reloc_count']
            or any(obj.section_payload(sn))
            or [m for m in obj.section_members(sn) if offset <= m[0] < offset+owner.size]
            != [(offset, data, 2)]):
        return None
    parts = (root, ctor, reg, stub, tail)
    local = {p.name for p in parts}
    if len(local) != len(parts) or any(targets.get(msvc_names.mask(t)) for t in local):
        return None
    for part in parts:
        sn = candidate.symbols[part.name][0][1]
        section = obj.section_table[sn-1]
        if (section['name'] != '.text' or part.alignment != 16
                or section['characteristics'] & 0x200000e0 != 0x20000020
                or section['size'] != len(part.payload)+len(part.padding)
                or obj.section_members(sn) != [(0, part.name, 2 if part is tail else 3)]):
            return None
        for offset, target, kind in part.relocations:
            if part.payload[offset:offset+4] != bytes(4):
                return None
            if target in local:
                continue
            key = msvc_names.mask(target)
            known = targets.get(key, ())
            if len(known) != 1 or (kind == 20 and not sizes.get(next(iter(known)))):
                return None
            if kind == 6 and (key not in owners or known != {owners[key].rva}):
                return None
    incoming = Counter()
    for section in obj.section_table:
        if section['name'] in ('.text', '.CRT$XCU'):
            rel = obj.typed_relocations(section['index'])
            if len(rel) != section['reloc_count']:
                return None
            incoming.update(t for t, _ in rel.values() if t in local)
    if incoming != Counter(local):
        return None
    prefix = stub.payload[:-4] + struct.pack('<i', len(stub.padding)) + stub.padding
    relocations = stub.relocations[:1] + tuple(
        (len(prefix)+off, target, kind) for off, target, kind in tail.relocations)
    joined = Body(stub.name, prefix+tail.payload, relocations, tail.padding, stub.alignment)
    return _MapCleanup(candidate, owner, ctor, reg, joined)


def _match_map_cleanup(view, name, rva, image, sizes, targets, census, model):
    """Require the source constructor and the complete reviewed CRT graph."""
    root = view.body(name)
    ctor, reg, cleanup = view.constructor, view.registrar, view.cleanup
    at = rva
    addresses, sites = {}, []
    for part in (root, ctor, reg, cleanup):
        if at % part.alignment or sizes.get(at) != len(part.payload):
            return None
        addresses[part.name] = at
        sites.extend(at+off for off, _, k in part.relocations if k == 6)
        at += len(part.payload) + len(part.padding)
    end = addresses[cleanup.name] + len(cleanup.payload)
    lo, hi = image.pe.text_span()
    if (not lo <= rva < end <= hi or image.relocs_in(rva-3, end) != sites
            or any(a not in addresses.values() and a < end and rva < a+n
                   for a, n in sizes.items())):
        return None
    slot = [r['slot'] for r in census if int(r['rva'], 0) == rva]
    if len(slot) != 1 or slot[0] == '-':
        return None
    members = sorted((int(r['rva'], 0), r['slot']) for r in census
                     if r['slot'] == slot[0] or int(r['rva'], 0) in addresses.values())
    if members != [(rva, slot[0]), (addresses[reg.name], slot[0]), (addresses[cleanup.name], '-')]:
        return None
    # The constructor already has a positive STATIC_CTOR claim. Compare its
    # body with this graph, leaving its existing owner and byte range intact.
    placed = [b for b in model.functions if b.channel and rva <= b.rva < end]
    owner = view.owner
    occupied = [b for b in model.data if b.channel and b.size
                and b.rva < owner.rva+owner.size and owner.rva < b.rva+b.size]
    if (occupied != [owner] or owner.rva % 4
            or image.relocs_in(owner.rva-3, owner.rva+owner.size)
            or any(image.classify_storage(a) != 'data-loader-zero-tail'
                   for a in (owner.rva, owner.rva+owner.size-1))):
        return None
    spelling = owner.name.partition('@')[0].removeprefix('?')
    if (len(placed) != 1 or placed[0].rva != addresses[ctor.name]
            or placed[0].size != len(ctor.payload) or placed[0].channel != 'src_compgen'
            or placed[0].unit != owner.unit
            or placed[0].name != f'__h3cg${owner.unit}$static_ctor${spelling}'):
        return None
    verdict, children, reason = match(view, name, rva, image, sizes, targets, assigned=addresses)
    return verdict, [row for row in children if row[0] != ctor.name], reason


def _fixed_table(candidate, symbol, image, data):
    """Bind a private table confined to its own unrelocated .rdata section.

    The editor passes the river and road patterns to the tileset constructor.
    Use their unique complete bytes only as a target, leaving storage ownership
    with the data comparison.
    """
    definitions = candidate.symbols.get(symbol, ())
    if len(definitions) != 1 or definitions[0][0]:
        return None
    obj = candidate.obj
    sn = definitions[0][1]
    sec = obj.section_table[sn-1]
    if (sec['name'] != '.rdata' or sec['comdat'] or sec['reloc_count']
            or sec['characteristics'] & 0xe00000e0 != 0x40000040
            or obj.section_members(sn) != [(0, symbol, 3)]):
        return None
    raw = obj.section_payload(sn)
    if not raw or len(raw) != sec['size']:
        return None
    offset = image.pe.data.find(raw)
    if offset < 0 or image.pe.data.find(raw, offset+1) >= 0:
        return None
    for region in image.pe.sections:
        displacement = offset - region['rptr']
        if (region['name'] != '.rdata' or displacement < 0
                or displacement+len(raw) > min(region['rsize'], region['vsize'])):
            continue
        rva = region['va'] + displacement
        end = rva + len(raw)
        if (rva % sec['alignment'] or image.relocs_in(rva-3, end)
                or any(b.channel and b.rva < end and rva < b.rva+max(b.size, 1) for b in data)):
            return None
        return rva
    return None


def compare(project, pe, model, enrolled):
    from homm3.core.cc_wrap import scan_header_deps
    from homm3.delink.image import Image
    from homm3.retail_labels.censuses import functions
    from homm3.verify.import_thunks import source_slots
    result = dict(matches=[], comparisons=[], dependencies=[], gaps=[])
    census = read(project.root / _image_path('config/retail/init-thunks.tsv'))[2]
    image = Image(pe)
    roots = verified_roots(pe, census, image=image)
    if not roots:
        result['gaps'].append('retail CRT table does not verify'); return result
    sizes = {row['rva']: row['size'] for row in functions()}
    references = {rva:{image.u32(site)-image.image_base
                  for site in image.relocs_in(rva, rva+sizes.get(rva, 0))} for rva in roots}
    hashes, pending, inputs_by_unit = {}, [], {}
    imports = None
    compiler_files = [p for p in (project.toolchain / 'bin').iterdir()
                      if p.is_file() and p.suffix.lower() in ('.exe', '.dll')]
    for unit in project.manifest['unit']:
        stem, source = unit['unit'], project.root / unit['source']
        path = project.root / _image_path(f'build/objdiff/base/{stem}.obj')
        if not path.is_file():
            continue
        obj = Obj(path)
        candidate = Candidate(obj)
        emitted = list(candidate.symbols)
        targets, owners = bindings(model, enrolled, stem, emitted)
        if not owners:
            continue
        selected = []
        for name in candidate.roots():
            body = candidate.body(name)
            anchors = source_anchors(body, owners)
            if anchors:
                options = paired_roots(anchors, roots, references)
            else:
                anchors = helper_source_anchors(candidate, body, owners, targets)
                # A wrapper need not reference its owner's data directly.
                # Its complete helper graph must establish those identities
                # in match(); size only narrows the reviewed CRT roots to try.
                options = [rva for rva in roots if sizes.get(rva) == len(body.payload)]
            if anchors:
                selected.append((name, anchors, options))
        if not selected:
            continue
        required = [source, project.root / 'config/project.toml', *compiler_files,
                    *scan_header_deps(source, project.toolchain / 'include', *project.includes)]
        inputs = object_receipt.current(path, flags=project.manifest['flags'][unit['flags']],
                                        required=required, hashes=hashes)
        if inputs is None or compile_receipt.digest(path) != sha256(obj.buf).hexdigest():
            result['gaps'].append(f'{stem}: source object missing or stale'); continue
        inputs_by_unit[stem] = (path, unit['flags'], inputs, sha256(obj.buf).hexdigest())
        for name, anchors, options in selected:
            # These references can supplement an already anchored initializer.
            # Neither one identifies its owning data object by itself.
            body = candidate.body(name)
            for offset, symbol, kind in body.relocations:
                key = msvc_names.mask(symbol)
                if kind != 6 or targets.get(key) or body.payload[offset:offset+4] != bytes(4):
                    continue
                if symbol.startswith('__imp_'):
                    if imports is None:
                        imports = source_slots(project.toolchain / 'lib', image.import_slots())
                    target = imports.get(symbol)
                else:
                    target = _fixed_table(candidate, symbol, image, model.data)
                if target is not None:
                    targets[key].add(target)
            hits, attempts = [], []
            joined = _map_cleanup(candidate, name, owners, targets, sizes)
            for rva in options:
                verdict, children, reason = match(candidate, name, rva, image, sizes, targets)
                if joined and verdict != 'exact':
                    full = _match_map_cleanup(joined, name, rva, image, sizes, targets, census, model)
                    if full:
                        verdict, children, reason = full
                attempts.append(dict(rva=rva, verdict=verdict, reason=reason))
                if verdict == 'exact':
                    hits.append((rva, children))
            summary = dict(unit=stem, symbol=name, source=unit['source'],
                owners=[dict(name=b.name, rva=b.rva, size=b.size) for b in anchors],
                verdict='exact' if len(hits) == 1 else
                        attempts[0]['verdict'] if len(attempts) == 1 else 'unavailable',
                candidates=attempts)
            result['comparisons'].append(summary)
            if len(hits) != 1:
                continue
            rva, children = hits[0]
            pending.append(dict(rva=rva, size=sizes[rva], **summary))
            for child, address, size in children:
                result['dependencies'].append(dict(unit=stem, symbol=child,
                    rva=address, size=size, root=rva, verdict='exact'))
    # Recheck receipt content at the end, including headers shared across TUs.
    fresh, final_hashes = set(), {}
    for stem, (path, flags, inputs, digest) in inputs_by_unit.items():
        if (object_receipt.current(path, flags=project.manifest['flags'][flags],
                                  required=inputs, hashes=final_hashes) == inputs
                and compile_receipt.digest(path) == digest):
            fresh.add(stem)
        else:
            result['gaps'].append(f'{stem}: source inputs changed during comparison')
    for row in result['comparisons']:
        if row['unit'] not in fresh:
            row['verdict'] = 'unavailable'
            row['candidates'] = []
    by_address = defaultdict(list)
    for row in pending:
        if row['unit'] in fresh:
            by_address[row['rva']].append(row)
    for rva, rows in sorted(by_address.items()):
        if len(rows) != 1:
            result['gaps'].append(f'ambiguous emitted initializer at {rva:#x}')
        else:
            result['matches'].extend(rows)
    admitted = {(r['unit'], r['rva']) for r in result['matches']}
    result['dependencies'] = [r for r in result['dependencies']
                             if (r['unit'], r['root']) in admitted]
    return result

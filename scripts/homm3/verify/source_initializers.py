"""Match CRT initializer bodies emitted by ordinary header definitions.

Each match binds the source object's store and every named call. No relocation
is merely masked. Identical header copies establish the declaration's identity,
not which retail translation unit emitted it. Only reviewed CRT roots are used.
"""
from collections import Counter, defaultdict
from dataclasses import asdict, dataclass
from hashlib import sha256
from pathlib import Path
import struct

from capstone import Cs, CS_ARCH_X86, CS_GRP_CALL, CS_GRP_JUMP, CS_MODE_32
from capstone.x86 import X86_OP_IMM, X86_OP_MEM

from homm3.core import compile_receipt
from homm3.core import object_receipt
from homm3.core.tsv import read
from homm3.delink.coffx import Obj
from homm3.core.images import path as _image_path


# VC6 /O1 emits a zero-addend REL32 tail jump. The retail initializer
# census admits its target only for jmp $+5 (census.eh.initializer_rows).
JUMP_NEXT = b'\xe9' + bytes(4)


@dataclass(frozen=True)
class Owner:
    source: str
    line: int
    name: str
    symbol: str
    size: int
    type: str


@dataclass(frozen=True)
class Pattern:
    owner: Owner
    body: bytes
    relocations: tuple
    padding: bytes = b''
    alignment: int = 1
    wrapped: bool = False


def declarations(project, source, header):
    import clang.cindex as cx
    from homm3.core.compiler_profile import Profiles
    from homm3.core.clang import parse_source
    tu = parse_source(
        cx.Index.create(), source, Profiles(project).for_source(source),
        options=cx.TranslationUnit.PARSE_SKIP_FUNCTION_BODIES)
    errors = [str(d) for d in tu.diagnostics if d.severity >= cx.Diagnostic.Error]
    if errors:
        return {}, errors
    owners = {}
    for node in tu.cursor.get_children():
        if (node.kind == cx.CursorKind.VAR_DECL and node.location.file
                and Path(node.location.file.name).resolve() == header
                and node.storage_class == cx.StorageClass.STATIC
                and node.is_definition() and node.type.get_size() == 4):
            owner = Owner(header.relative_to(project.root).as_posix(),
                          node.location.line, node.spelling, node.mangled_name,
                          node.type.get_size(), node.type.spelling)
            owners[owner.symbol] = owner
    return owners, []


def _code(obj, symbols, name):
    """One complete code contribution, never a label inside another body."""
    if len(symbols[name]) != 1:
        return None
    offset, sn = symbols[name][0]
    if offset or not 1 <= sn <= obj.nsec:
        return None
    sec = obj.section_table[sn-1]
    raw, rel = obj.section_payload(sn), obj.typed_relocations(sn)
    if (sec['characteristics'] & 0x200000e0 != 0x20000020 or len(raw) != sec['size']
            or len(rel) != sec['reloc_count']):
        return None
    return sn, raw, rel


def _operands(body, dis, wrapped):
    """Every call and absolute access must have its own COFF relocation."""
    ins = list(dis.disasm(body, 0))
    if (not ins or ins[-1].mnemonic != 'ret'
            or ins[-1].address + ins[-1].size != len(body)):
        return None
    sites, starts = {}, {i.address for i in ins}
    for i in ins:
        if i.group(CS_GRP_CALL):
            if i.size != 5 or i.bytes[0] != 0xe8:
                return None
            sites[i.address+1] = 20
        elif i.group(CS_GRP_JUMP):
            # The inlined constructor branches within this contribution.
            if wrapped or i.operands[0].type != X86_OP_IMM or i.operands[0].imm not in starts:
                return None
        elif i.mnemonic == 'ret' and i is not ins[-1]:
            return None
        for index, op in enumerate(i.operands):
            if op.type == X86_OP_MEM and not op.mem.base and not op.mem.index:
                if (index or i.mnemonic != 'mov' or op.mem.segment
                        or op.size != 4 or i.disp_size != 4):
                    return None
                sites[i.address+i.disp_offset] = 6
    return sites


def candidate_patterns(obj, owners):
    symbols = defaultdict(list)
    for i, value, section in obj.iter_symbols():
        symbols[obj.sym_name(i)].append((value, section))
    roots = Counter()
    for sec in obj.section_table:
        if sec['name'] != '.CRT$XCU':
            continue
        slots = obj.section_payload(sec['index'])
        rel = obj.typed_relocations(sec['index'])
        if (len(slots) != sec['size'] or len(slots) % 4 or any(slots)
                or len(rel) != sec['reloc_count'] or set(rel) != set(range(0, len(slots), 4))):
            continue
        roots.update(name for name, kind in rel.values() if kind == 6)

    dis = Cs(CS_ARCH_X86, CS_MODE_32)
    dis.detail = True
    patterns = defaultdict(list)
    for symbol, count in roots.items():
        code = _code(obj, symbols, symbol)
        if count != 1 or not code:
            continue
        sn, raw, rel = code
        wrapped = raw == JUMP_NEXT
        if wrapped:
            # Resolve the actual edge, never an adjacent section or a name
            # guessed from VC6's private symbol numbering.
            if set(rel) != {1} or rel[1][1] != 20:
                continue
            child = rel[1][0]
            code = _code(obj, symbols, child)
            if (not code or child in roots
                    or obj.section_members(sn) != [(0, symbol, 3)]
                    or obj.section_members(code[0]) != [(0, child, 3)]):
                continue
            sn, raw, rel = code
        body = raw.rstrip(b'\x90\xcc')
        stores = [name for name, kind in rel.values() if kind == 6]
        if (len(stores) != 1 or stores[0] not in owners
                or any(len(symbols[name]) != 1 for name, _ in rel.values())
                or _operands(body, dis, wrapped) != {off: k for off, (_, k) in rel.items()}
                or any(body[off:off+4] != bytes(4) for off in rel)):
            continue
        name = stores[0]
        owner = owners[name]
        value, data_section = symbols[name][0]
        if not 1 <= data_section <= obj.nsec or owner.size != 4 or value % owner.size:
            continue
        data = obj.section_table[data_section-1]
        end = value + owner.size
        if (data['name'] != '.bss' or data['characteristics'] & 0x200000e0 != 0x80
                or end > data['size'] or data['reloc_count']
                or any(obj.section_payload(data_section))
                or [m for m in obj.section_members(data_section) if value <= m[0] < end]
                != [(value, name, 3)]):
            continue
        patterns[owner].append(Pattern(owner, body, tuple(sorted(
            (off, name, k) for off, (name, k) in rel.items())),
            raw[len(body):], obj.section_table[sn-1]['alignment'], wrapped))
    return {items[0] for items in patterns.values() if len(items) == 1}


def match_body(pattern, rva, body, image, targets):
    """Return its bound destination only for a complete byte/relocation match."""
    if len(body) != len(pattern.body):
        return None
    required = [site-rva for site in image.relocs_in(rva-3, rva+len(body))]
    if required != [off for off, _, k in pattern.relocations if k == 6]:
        return None
    expected = bytearray(pattern.body)
    destination = None
    for off, name, kind in pattern.relocations:
        if kind == 20:
            actual = rva+off+4+struct.unpack_from('<i', body, off)[0]
            if targets.get(name) != {actual}:
                return None
            struct.pack_into('<I', expected, off, (actual-rva-off-4) & 0xffffffff)
        elif kind == 6 and name == pattern.owner.symbol:
            destination = struct.unpack_from('<I', body, off)[0] - image.image_base
            if destination % pattern.owner.size or not any(
                    s['name'] == '.data' and s['va'] <= destination
                    and destination + pattern.owner.size <= s['va']+s['vsize']
                    for s in image.pe.sections):
                return None
            if image.payload(destination, pattern.owner.size) != bytes(pattern.owner.size):
                return None
            struct.pack_into('<I', expected, off, destination + image.image_base)
        else:
            return None
    if expected != body or destination is None:
        return None
    if pattern.wrapped:
        # An all-zero file-alignment tail alone cannot distinguish initialized
        # storage from BSS. Here the witnessed declaration proves BSS too.
        end = destination + pattern.owner.size
        if (image.relocs_in(destination-3, end)
                or any(image.classify_storage(a) not in
                       ('data-loader-zero-tail', 'data-unprovable-tail')
                       for a in (destination, end-1))):
            return None
    return destination


def matched_padding(pattern, rva, image, starts):
    start = rva + len(pattern.body)
    end = start + len(pattern.padding)
    if (not pattern.padding or rva % pattern.alignment or end % pattern.alignment
            or end not in starts or any(start <= p < end for p in starts)
            or image.relocs_in(start, end)
            or image.pe.read(start, end-start) != pattern.padding):
        return 0
    return end-start


def _slot_members(rows):
    slots = defaultdict(set)
    for row in rows:
        if row['slot'] != '-':
            slots[int(row['slot'], 0)].add(int(row['rva'], 0))
    return slots


def verified_roots(pe, rows, *, image=None):
    """Recover unique native CRT entries from admitted slot/root provenance.

    Census helper rows retain their root's slot number. They are alternatives
    for discovery, not additional table entries: the actual pointer sequence
    must choose one address per recorded slot in one unique data table.
    The census omits null slots; every such hole must contain an actual zero.
    """
    slots = _slot_members(rows)
    if (len(slots) < 4 or min(slots) < 0
            or any(not 0 < rva <= 0xffffffff-pe.image_base
                   for members in slots.values() for rva in members)):
        return []
    count = max(slots) + 1
    size, matches = count * 4, {}
    if size > len(pe.data):
        return []
    first_slot = min(slots)
    for first in sorted(slots[first_slot]):
        needle = struct.pack('<I', pe.image_base + first)
        at = pe.data.find(needle)
        while at >= 0:
            start = at - first_slot * 4
            if start >= 0 and any(s['name'] in ('.data', '.rdata')
                   and s['rptr'] <= start < start+size <= s['rptr']+s['rsize']
                   for s in pe.sections) and start+size <= len(pe.data):
                actual = struct.unpack_from(f'<{count}I', pe.data, start)
                if all(value-pe.image_base in slots[index] if index in slots else value == 0
                       for index, value in enumerate(actual)):
                    matches[start] = [value-pe.image_base for value in actual if value]
                    if len(matches) > 1:
                        return []
            at = pe.data.find(needle, at+1)
    if not matches:
        return []
    start, roots = next(iter(matches.items()))
    if image is not None:
        section = next(s for s in pe.sections if s['rptr'] <= start < s['rptr']+s['rsize'])
        rva = section['va'] + start - section['rptr']
        if (rva % 4 or rva+size > section['va']+section['vsize']
                or image.relocs_in(rva-3, rva+size) != [rva+4*k for k in sorted(slots)]):
            return []
    return roots


def _retail_bodies(image, roots, census, sizes):
    """Yield only complete inline roots or same-slot /O1 root/helper pairs."""
    slots = _slot_members(census)
    counts = Counter(int(row['rva'], 0) for row in census)
    lo, hi = image.pe.text_span()
    # An earlier extent can also cross into this root from below.
    starts, complete, previous_end = sorted(sizes), set(), lo
    for start, following in zip(starts, starts[1:]+[hi]):
        end = start + sizes[start]
        if previous_end <= start < end <= min(following, hi):
            complete.add(start)
        previous_end = max(previous_end, end)
    for slot, root in zip(sorted(slots), roots, strict=True):
        members = slots[slot]
        if not members <= complete or any(counts[rva] != 1 for rva in members):
            continue
        address = root
        if sizes.get(root) == len(JUMP_NEXT):
            address += len(JUMP_NEXT)
            if (members != {root, address} or image.relocs_in(root-3, address)
                    or image.pe.read(root, len(JUMP_NEXT)) != JUMP_NEXT):
                continue
        elif members != {root}:
            continue
        size = sizes[address]
        body = image.pe.read(address, size)
        if body and len(body) == size:
            yield slot, root, address, body


def _same_source_pair(helpers, data, pattern, destination):
    """An existing STATIC_CTOR and DATA must agree on the entire pair."""
    if len(helpers) != 1 or len(data) != 1:
        return False
    helper, storage = helpers[0], data[0]
    owner = pattern.owner
    return (helper.channel == 'src_compgen' and helper.size == len(pattern.body)
            and helper.unit and helper.unit == storage.unit
            and helper.name == f'__h3cg${helper.unit}$static_ctor${owner.name}'
            and storage.channel == 'src' and storage.rva == destination
            and storage.size == owner.size and storage.name == owner.symbol)


@dataclass
class _Witness:
    path: Path
    flags: list
    inputs: dict
    digest: str
    patterns: set

    def current(self):
        try:
            return (object_receipt.current(self.path, flags=self.flags, required=self.inputs)
                    == self.inputs and compile_receipt.digest(self.path) == self.digest)
        except OSError:
            return False  # the object disappeared during the final read


def _load_witness(project, header, stem, gaps):
    """Bind the raw object to this image, the TU's flags and its complete inputs."""
    from homm3.core.cc_wrap import scan_header_deps
    root = project.root
    units = [u for u in project.manifest['unit'] if u['unit'] == stem]
    if len(units) != 1:
        gaps.append(f'{stem}: witness unit not admitted uniquely')
        return None
    unit = units[0]
    source = root / unit['source']
    objpath = root / _image_path(f'build/objdiff/base/{stem}.obj')
    required = [source, header, root / 'config/project.toml',
                *scan_header_deps(source, project.toolchain / 'include', *project.includes),
                *[p for p in (project.toolchain / 'bin').iterdir()
                  if p.is_file() and p.suffix.lower() in ('.exe', '.dll')]]
    flags = project.manifest['flags'][unit['flags']]
    inputs = object_receipt.current(objpath, flags=flags, required=required)
    if inputs is None:
        gaps.append(f'{stem}: witness object missing or stale; rebuild it')
        return None
    owners, errors = declarations(project, source, header)
    if errors:
        gaps.extend(errors)
        return None
    try:
        obj = Obj(objpath)
        patterns = candidate_patterns(obj, owners)
    except (OSError, ValueError, IndexError, struct.error) as exc:
        gaps.append(f'{stem}: unreadable witness object: {exc}')
        return None
    if not patterns:
        gaps.append(f'{stem}: no supported source initializer emitted')
        return None
    return _Witness(objpath, flags, inputs, sha256(obj.buf).hexdigest(), patterns)


def compare(project, pe, model, *, header='include/Game/terrain.h', witness='objecttype'):
    """One ordinary compiled TU can witness repeated copies of a header body.

    Only matches are table entries. A wrapped match and its dependency are
    admitted together. Existing claims retain their own code and data ranges
    and must independently emit the same pattern in their own current object.
    """
    from homm3.delink.image import Image
    from homm3.retail_labels.censuses import functions
    result = dict(matches=[], dependencies=[], gaps=[], header=header, witness=witness)
    root = project.root
    header = (root / header).resolve()
    primary = _load_witness(project, header, witness, result['gaps'])
    if not primary:
        return result
    proofs = {witness: primary}
    census = read(root / _image_path('config/retail/init-thunks.tsv'))[2]
    image = Image(pe)
    roots = verified_roots(pe, census, image=image)
    if not roots:
        result['gaps'].append('retail CRT table does not verify'); return result
    sizes = {row['rva']: row['size'] for row in functions()}
    targets = defaultdict(set)
    claimed = defaultdict(list)
    for b in model.functions:
        if b.channel:
            claimed[b.rva].append(b)
        if b.name and b.channel and sizes.get(b.rva):
            targets[b.name].add(b.rva)
    occupied = [b for b in model.data if b.size and b.channel]
    destinations = defaultdict(list)
    for slot, rva, address, body in _retail_bodies(image, roots, census, sizes):
        wrapped = address != rva
        hits = [(p, d) for p in primary.patterns if p.wrapped == wrapped
                and (d := match_body(p, address, body, image, targets)) is not None]
        if len(hits) != 1:
            if hits:
                result['gaps'].append(f'ambiguous source owner at {rva:#x}')
            continue
        pattern, destination = hits[0]
        destinations[destination].append((slot, rva, address, pattern))
    for destination, copies in sorted(destinations.items()):
        if len(copies) != 1:
            result['gaps'].append(f'multiple initializers write {destination:#x}')
            continue
        slot, rva, address, pattern = copies[0]
        data = [b for b in occupied if b.rva < destination+pattern.owner.size
                and destination < b.rva+b.size]
        wrapped = pattern.wrapped
        if wrapped:
            helpers = claimed.get(address, ())
            if rva in claimed or ((helpers or data)
                    and not _same_source_pair(helpers, data, pattern, destination)):
                result['gaps'].append(f'conflicting initializer claim at {rva:#x}')
                continue
            if data:
                stem = data[0].unit
                if stem not in proofs:
                    proofs[stem] = _load_witness(project, header, stem, result['gaps'])
                proof = proofs[stem]
                if not proof:
                    continue
                if pattern not in proof.patterns:
                    result['gaps'].append(f'{stem}: initializer differs at {rva:#x}')
                    continue
        elif data:
            # Existing inline stores also expose overlaps in the byte ledger.
            result['gaps'].append(f'conflicting storage claim at {destination:#x}')
        padding = matched_padding(pattern, address, image, sizes)
        row = dict(rva=rva, size=sizes[rva], slot=slot, destination=destination,
                   owner=asdict(pattern.owner), witness=witness, verdict='exact',
                   padding_size=0 if wrapped else padding, retail_unit=None)
        if wrapped:
            child = dict(row, root=rva, rva=address, size=sizes[address], padding_size=padding)
            if data:
                row['storage_claimed'] = child['source_claimed'] = True
                row['claim_unit'] = child['claim_unit'] = stem
            result['dependencies'].append(child)
        result['matches'].append(row)
    # A concurrent edit invalidates both halves of every affected proof.
    for stem, proof in proofs.items():
        if proof and not proof.current():
            result['gaps'].append(f'{stem}: witness inputs changed during comparison')
            for key in ('matches', 'dependencies'):
                result[key] = [row for row in result[key]
                               if stem not in (witness, row.get('claim_unit'))]
    result['object_sha256'] = primary.digest
    return result

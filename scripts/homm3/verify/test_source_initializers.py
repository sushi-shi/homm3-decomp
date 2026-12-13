import struct
from pathlib import Path
from tempfile import TemporaryDirectory
from types import SimpleNamespace
import unittest
from unittest.mock import patch

from homm3.build.test_eh_handler_normalization import FixtureSection, _coff, _symbol
from homm3.core import compile_receipt
from homm3.delink.coffx import Obj
from homm3.verify import source_initializers as initializers
from homm3.verify.source_initializers import (Owner, Pattern, candidate_patterns,
                                              match_body, verified_roots)


class SourceInitializerTests(unittest.TestCase):
    owner = Owner('include/example.h', 7, 'mask', '_mask', 4, 'bitset<10>')
    pattern = Pattern(owner, b'\xe8'+bytes(4)+b'\xa3'+bytes(4)+b'\xc3',
                      ((1, 'callee', 20), (6, '_mask', 6)))

    def match(self, *, callee=0x200, destination=0x300, sites=(0x106,),
              payload=bytes(4), change=None):
        body = bytearray(self.pattern.body)
        struct.pack_into('<i', body, 1, callee-0x105)
        struct.pack_into('<I', body, 6, 0x400000+destination)
        if change is not None:
            body[change] ^= 1
        image = SimpleNamespace(image_base=0x400000,
            relocs_in=lambda lo, hi: sites, payload=lambda r, n: payload,
            pe=SimpleNamespace(sections=[dict(name='.data', va=0x300, vsize=16)]))
        return match_body(self.pattern, 0x100, bytes(body), image, {'callee': {0x200}})

    def test_all_instructions_and_named_call_are_compared(self):
        self.assertEqual(self.match(), 0x300)
        self.assertIsNone(self.match(callee=0x204))
        self.assertIsNone(self.match(change=10))

    def test_missing_extra_relocation_and_bad_destination_rejected(self):
        for kwargs in (dict(sites=()), dict(sites=(0x101, 0x106)),
                       dict(destination=0x301), dict(destination=0x400),
                       dict(payload=b'abcd')):
            with self.subTest(kwargs=kwargs):
                self.assertIsNone(self.match(**kwargs))

    def test_every_crt_slot_verified_and_table_unique(self):
        rows = [dict(slot=str(i), rva=hex(0x100+i*16)) for i in range(4)]
        table = b''.join(struct.pack('<I', 0x400100+i*16) for i in range(4))
        def roots(data):
            return verified_roots(SimpleNamespace(data=data, image_base=0x400000,
                sections=[dict(name='.rdata', rptr=0, rsize=len(data))]), rows)
        self.assertEqual(roots(table), [0x100, 0x110, 0x120, 0x130])
        rows.append(dict(slot='-', rva='0x200'))  # reviewed atexit cleanup
        self.assertEqual(roots(table), [0x100, 0x110, 0x120, 0x130])
        self.assertFalse(roots(table+table))
        self.assertFalse(roots(table[:-1]+b'\x01'))

    def test_helper_rows_share_slot_provenance_but_actual_table_selects_root(self):
        rows = [dict(slot=str(i), rva=hex(0x100+i*16)) for i in range(4)]
        rows += [dict(slot='1', rva='0x105'), dict(slot='3', rva='0x300'),
                 dict(slot='-', rva='0x400')]
        table = b''.join(struct.pack('<I', 0x400100+i*16) for i in range(4))
        def roots(data, admitted=rows, section='.rdata'):
            return verified_roots(SimpleNamespace(data=data, image_base=0x400000,
                sections=[dict(name=section, rptr=0, rsize=len(data))]), admitted)
        self.assertEqual(roots(table), [0x100, 0x110, 0x120, 0x130])
        self.assertEqual(roots(table, list(reversed(rows))), [0x100, 0x110, 0x120, 0x130])
        alternative = table[:4] + struct.pack('<I', 0x400105) + table[8:]
        # Two different admitted sequences are still ambiguous.
        self.assertFalse(roots(table + alternative))
        self.assertFalse(roots(table, section='.text'))
        self.assertFalse(roots(table, [r for r in rows if r['slot'] != '2']))
        self.assertFalse(roots(table[:-4]))

    def test_omitted_slots_must_be_actual_null_sentinels(self):
        rows = [dict(slot=str(s), rva=hex(r)) for s,r in
                ((1,0x100),(2,0x110),(4,0x120),(5,0x130))]
        rows += [dict(slot='2',rva='0x105'),dict(slot='-',rva='0x400')]
        values = [0,0x400100,0x400110,0,0x400120,0x400130]
        def roots(words, admitted=rows):
            data = struct.pack(f'<{len(words)}I',*words)
            return verified_roots(SimpleNamespace(data=data,image_base=0x400000,
                sections=[dict(name='.data',rptr=0,rsize=len(data))]),admitted)
        self.assertEqual(roots(values),[0x100,0x110,0x120,0x130])
        for at in (0,3):
            changed = list(values);changed[at]=0x400400
            self.assertFalse(roots(changed))
        self.assertFalse(roots(values,rows+[dict(slot='-1',rva='0x100')]))
        self.assertFalse(roots(values,rows+[dict(slot='999999',rva='0x100')]))

    def test_verified_store_exposes_conflicting_source_extent(self):
        from dataclasses import asdict
        from homm3.verify.byte_accounting import Range, initializer_ranges, partition
        row = dict(rva=0x100, size=11, destination=0x300, owner=asdict(self.owner))
        ranges = initializer_ranges({'matches': [row]})
        ranges.append(Range(0x2f8, 0x308, 'game', 'oversized buffer', 2))
        result = partition(0x400, ranges)
        conflicts = [r for r in result if r['category'] == 'overlap']
        self.assertEqual([(r['start'], r['size']) for r in conflicts], [(0x300, 4)])
        self.assertEqual(sum(r['size'] for r in result
                             if r['category'] == 'source-initializer-exact'), 11)

    def test_candidate_requires_real_crt_root_store_and_zero_addends(self):
        from dataclasses import replace
        def patterns(*, body=self.pattern.body, rel=((1, 2, 20), (6, 1, 6)),
                     root_kind=6, store_size=4):
            raw = bytearray(_coff((
                FixtureSection('.text', body+b'\x90'*5, rel),
                FixtureSection('.bss', bytes(store_size), ()),
                FixtureSection('.CRT$XCU', bytes(4), ((0, 0, root_kind),))),
                (_symbol('init', 0, 1, 0x20, 2),
                 _symbol('_mask', 0, 2, 0, 3),
                 _symbol('callee', 0, 0, 0, 2))))
            struct.pack_into('<I', raw, 20+40+36, 0x80)
            return candidate_patterns(Obj(bytes(raw)), {'_mask': self.owner})
        self.assertEqual(patterns(), {replace(self.pattern, padding=b'\x90'*5)})
        self.assertFalse(patterns(root_kind=20))
        self.assertFalse(patterns(store_size=2))
        self.assertFalse(patterns(body=self.pattern.body[:6]+b'\x01'+self.pattern.body[7:]))
        self.assertFalse(patterns(rel=((1, 2, 6), (6, 1, 6))))
        # Loading a datum is not its initializer's defining store.
        self.assertFalse(patterns(body=self.pattern.body[:5]+b'\xa1'+self.pattern.body[6:]))

    def test_padding_needs_compiler_bytes_and_next_boundary(self):
        from dataclasses import replace
        from homm3.verify.source_initializers import matched_padding
        pattern = replace(self.pattern, padding=b'\x90'*5, alignment=16)
        image = SimpleNamespace(relocs_in=lambda a, b: [],
                                pe=SimpleNamespace(read=lambda a, n: b'\x90'*n))
        self.assertEqual(matched_padding(pattern, 0x100, image, {0x110}), 5)
        self.assertFalse(matched_padding(pattern, 0x100, image, {0x111}))
        self.assertFalse(matched_padding(pattern, 0x100, image, {0x10d, 0x110}))
        image.pe.read = lambda a, n: bytes(n)
        self.assertFalse(matched_padding(pattern, 0x100, image, {0x110}))


class WrappedInitializerTests(unittest.TestCase):
    owner = SourceInitializerTests.owner
    jump = b'\xe9' + bytes(4)
    helper = (b'\xe8' + bytes(4))*2 + b'\xa3' + bytes(4) + b'\xc3'
    calls = ((1, 3, 20), (6, 4, 20), (11, 2, 6))

    def candidate(self, *, jump=jump, body=helper, edge=((1, 1, 20),),
                  rel=calls, child_offset=0, extra=(), flags=0x80, bss=bytes(4)):
        raw = bytearray(_coff((
            FixtureSection('.text', jump, edge),
            FixtureSection('.bss', bss, ()),
            FixtureSection('.text', body, rel),
            FixtureSection('.CRT$XCU', bytes(4), ((0, 0, 6),))),
            (_symbol('root', 0, 1, 0x20, 3),
             _symbol('child', child_offset, 3, 0x20, 3),
             _symbol('_mask', 0, 2, 0, 3),
             _symbol('make', 0, 0, 0, 2),
             _symbol('shift', 0, 0, 0, 2), *extra)))
        struct.pack_into('<I', raw, 20+40+36, flags)
        return bytes(raw)

    def test_only_a_unique_zero_addend_jump_to_a_complete_local_body(self):
        def patterns(**kwargs):
            return candidate_patterns(Obj(self.candidate(**kwargs)), {'_mask': self.owner})
        self.assertEqual(patterns(), {Pattern(self.owner, self.helper,
            ((1, 'make', 20), (6, 'shift', 20), (11, '_mask', 6)), wrapped=True)})
        for kwargs in (dict(jump=b'\xe8'+bytes(4)), dict(jump=b'\xe9\1'+bytes(3)),
                       dict(edge=()), dict(edge=((1, 1, 6),)), dict(edge=((1, 0, 20),)),
                       dict(edge=((1, 1, 20),)*2), dict(child_offset=1),
                       dict(extra=(_symbol('child', 0, 3, 0x20, 3),)),
                       dict(extra=(_symbol('other', 3, 2, 0, 3),)), dict(flags=0xc0),
                       dict(flags=0x20000080), dict(bss=b'abcd'),
                       dict(rel=self.calls[1:]), dict(rel=self.calls[:-1]),
                       dict(body=b'\xe8\1'+self.helper[2:]),
                       dict(body=self.helper[:-1]+b'\xeb\0\xc3'),
                       dict(body=self.helper[:-1]+b'\xeb\x10\xc3')):
            with self.subTest(kwargs=kwargs):
                self.assertFalse(patterns(**kwargs))

    @staticmethod
    def linked(at, destination=0x380):
        return struct.pack('<BiBiBIB', 0xe8, 0x200-at-5, 0xe8, 0x220-at-10,
                           0xa3, 0x400000+destination, 0xc3)

    def setUp(self):
        tmp = TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        root = Path(tmp.name)
        (root / 'tools/bin').mkdir(parents=True)
        self.project = SimpleNamespace(root=root, toolchain=root / 'tools', includes=[],
            manifest={'unit': [dict(unit='objecttype', source='unit.cpp', flags='f')],
                      'flags': {'f': ['/O1']}})
        self.header = root / 'include/Game/terrain.h'
        inputs = [root / 'unit.cpp', self.header, root / 'config/project.toml']
        for path in inputs:
            path.parent.mkdir(parents=True, exist_ok=True)
            path.touch()
        obj = root / initializers._image_path('build/objdiff/base/objecttype.obj')
        obj.parent.mkdir(parents=True)
        obj.write_bytes(self.candidate())
        compile_receipt.publish(obj, compile_receipt.snapshot(inputs), ['/O1'])
        self.claim_obj = obj.with_name('unit.obj')

        roots = [0x100, 0x140, 0x180, 0x1c0]
        self.census = [dict(slot=str(i), rva=hex(r)) for i, r in enumerate(roots)]
        self.census.append(dict(slot='0', rva='0x105'))
        self.code = {0x100: self.jump, 0x105: self.linked(0x105)}
        self.sizes = {0x100: 5, 0x105: 16, 0x200: 1, 0x220: 1}
        self.sites = {0x110, 0x300, 0x304, 0x308, 0x30c}
        self.pe = SimpleNamespace(image_base=0x400000, text_span=lambda: (0x100, 0x300),
            data=struct.pack('<4I', *(0x400000+r for r in roots)),
            sections=[dict(name='.data', va=0x300, vsize=0x100, rptr=0, rsize=16)],
            read=lambda a, n: self.code.get(a, b'')[:n])
        self.image = SimpleNamespace(pe=self.pe, image_base=self.pe.image_base,
            relocs_in=lambda lo, hi: sorted(a for a in self.sites if lo <= a < hi),
            classify_storage=lambda a: 'data-loader-zero-tail', payload=lambda a, n: bytes(n))
        self.model = SimpleNamespace(data=[], functions=[
            SimpleNamespace(rva=0x200, name='make', channel='src'),
            SimpleNamespace(rva=0x220, name='shift', channel='src')])

    def compare(self):
        sizes = [dict(rva=r, size=n) for r, n in self.sizes.items()]
        with (patch.object(initializers, 'declarations', return_value=({'_mask': self.owner}, [])),
              patch.object(initializers, 'read', return_value=([], [], self.census)),
              patch('homm3.retail_labels.censuses.functions', return_value=sizes),
              patch('homm3.delink.image.Image', return_value=self.image)):
            return initializers.compare(self.project, self.pe, self.model)

    def reject(self):
        result = self.compare()
        self.assertEqual((result['matches'], result['dependencies']), ([], []))

    def test_only_verified_root_is_a_table_entry(self):
        result = self.compare()
        root, = result['matches']
        child, = result['dependencies']
        self.assertEqual((root['rva'], root['size'], root['destination']), (0x100, 5, 0x380))
        self.assertEqual((child['rva'], child['size'], child['root']), (0x105, 16, 0x100))
        self.assertEqual(root['owner'], child['owner'])
        self.assertIsNone(root['retail_unit'])
        self.assertFalse(result['gaps'])

    def test_wrong_edge_extent_or_slot_withholds_both(self):
        for changes in ({0x100: b'\xe9\1'+bytes(3)}, {0x100: b'\xe8'+bytes(4)},
                        {0x105: b''}, {0x105: self.code[0x105][:-1]+b'\x90'}):
            with self.subTest(changes=changes), patch.dict(self.code, changes):
                self.reject()
        for changes in ({0xff: 2}, {0x100: 4}, {0x105: 0}, {0x105: 15},
                        {0x105: 17}, {0x114: 1}):
            with self.subTest(changes=changes), patch.dict(self.sizes, changes):
                self.reject()
        for changes in (dict(slot='1'), dict(slot='-'), dict(rva='0x106')):
            with self.subTest(changes=changes), patch.dict(self.census[-1], changes):
                self.reject()
        with patch.object(self.pe, 'data', struct.pack('<I', 0x400105)+self.pe.data[4:]):
            self.reject()  # the helper is a census peer, but cannot stand in for the root
        self.census.append(dict(slot='1', rva='0x105'))
        self.reject()

    def test_named_calls_and_relocations_are_required_and_storage_is_bss(self):
        for site in (0xfe, 0x101, 0x106, 0x110, 0x300, 0x37f, 0x380):
            with self.subTest(site=site), patch.object(self, 'sites', self.sites ^ {site}):
                self.reject()
        with patch.object(self.model.functions[1], 'name', 'unknown'):
            self.reject()
        with patch.object(self.model.functions[0], 'rva', 0x220):
            self.reject()
        with patch.object(self.model, 'functions', self.model.functions + [
                SimpleNamespace(rva=0x220, name='make', channel='src')]):
            self.reject()
        self.image.classify_storage = lambda a: 'data-unprovable-tail'
        self.assertEqual(len(self.compare()['matches']), 1)
        self.image.classify_storage = lambda a: 'data-initialized'
        self.reject()

    def test_duplicate_destination_withholds_both_pairs(self):
        self.sizes.update({0x140: 5, 0x145: 16})
        self.census.append(dict(slot='1', rva='0x145'))
        self.sites.add(0x150)
        with patch.dict(self.code, {0x140: self.jump, 0x145: self.linked(0x145)}):
            self.reject()
        self.assertEqual(len(self.compare()['matches']), 1)

    def test_witness_inputs_must_stay_current(self):
        with patch.dict(self.project.manifest['flags'], {'f': ['/O2']}):
            self.reject()

        def edit_header(a, n):
            self.header.write_text('changed')
            return bytes(n)
        self.image.payload = edit_header
        self.reject()
        self.reject()  # already stale before the next comparison

    def claim_pair(self):
        helper = SimpleNamespace(rva=0x105, size=16, unit='unit', channel='src_compgen',
                                 name='__h3cg$unit$static_ctor$mask')
        data = SimpleNamespace(rva=0x380, size=4, unit='unit', channel='src', name='_mask')
        self.model.data.append(data)
        self.model.functions.append(helper)
        return helper, data

    def admit_owner(self):
        self.project.manifest['unit'].append(dict(unit='unit', source='owner.cpp', flags='owner'))
        self.project.manifest['flags']['owner'] = ['/O1', '/Ob2']
        self.claim_source = self.project.root / 'owner.cpp'
        self.claim_source.touch()

    def publish_owner(self, **kwargs):
        self.claim_obj.write_bytes(self.candidate(**kwargs))
        inputs = [self.claim_source, self.header, self.project.root / 'config/project.toml']
        compile_receipt.publish(self.claim_obj, compile_receipt.snapshot(inputs), ['/O1', '/Ob2'])

    def test_existing_helper_and_storage_must_be_one_complete_source_pair(self):
        self.admit_owner()
        self.publish_owner()
        helper, data = self.claim_pair()
        with patch.object(self.model, 'functions', self.model.functions[:-1]):
            self.reject()
        result = self.compare()
        self.assertTrue(result['matches'][0]['storage_claimed'])
        self.assertTrue(result['dependencies'][0]['source_claimed'])
        self.assertEqual(result['dependencies'][0]['claim_unit'], 'unit')
        for row, field, value in ((helper, 'unit', 'foreign'), (helper, 'size', 15),
                                  (helper, 'name', '__h3cg$unit$static_ctor$other'),
                                  (data, 'unit', 'foreign'), (data, 'name', '_other'),
                                  (data, 'rva', 0x37f), (data, 'size', 5)):
            with self.subTest(field=field, value=value), patch.object(row, field, value):
                self.reject()
        self.model.data.clear()
        self.reject()

    def test_claim_requires_the_owners_current_object_and_its_own_exact_pattern(self):
        self.claim_pair()
        self.reject()  # absent unit
        self.admit_owner()
        self.reject()  # no object
        self.publish_owner()
        self.assertEqual(len(self.compare()['matches']), 1)
        with patch.dict(self.project.manifest['flags'], {'owner': ['/O1']}):
            self.reject()
        self.claim_source.write_text('changed')
        self.reject()
        inputs = [self.claim_source, self.project.root / 'config/project.toml']
        compile_receipt.publish(self.claim_obj, compile_receipt.snapshot(inputs), ['/O1', '/Ob2'])
        self.reject()  # this receipt omits the declaring header
        self.publish_owner(edge=())  # current, but no helper edge
        self.reject()
        self.publish_owner(rel=((1, 4, 20), (6, 3, 20), (11, 2, 6)))  # swapped calls
        self.reject()

    def test_concurrent_owner_edit_invalidates_only_its_pair(self):
        self.claim_pair()
        self.admit_owner()
        self.publish_owner()
        self.sizes.update({0x140: 5, 0x145: 16})
        self.census.append(dict(slot='1', rva='0x145'))
        self.sites.add(0x150)
        self.code.update({0x140: self.jump, 0x145: self.linked(0x145, 0x384)})
        self.assertEqual(len(self.compare()['matches']), 2)

        def edit_after_read(obj, owners):
            patterns = candidate_patterns(obj, owners)
            if loaded.call_count == 2:
                self.claim_source.write_text('changed during comparison')
            return patterns

        with patch.object(initializers, 'candidate_patterns', side_effect=edit_after_read) as loaded:
            result = self.compare()
        self.assertEqual([r['rva'] for r in result['matches']], [0x140])
        self.assertEqual([r['rva'] for r in result['dependencies']], [0x145])
        self.assertIn('unit: witness inputs changed', result['gaps'][0])


if __name__ == '__main__':
    unittest.main()

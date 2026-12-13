import struct
import unittest
from pathlib import Path
from tempfile import TemporaryDirectory
from types import SimpleNamespace
from unittest.mock import patch

from homm3.build.test_eh_handler_normalization import FixtureSection, _coff, _symbol
from homm3.verify.startup_bodies import Body, Candidate, match, compare, helper_source_anchors


class StartupBodyTests(unittest.TestCase):
    def fixture(self, *, scalar=7, pointer=0x300, child_pointer=0x300,
                child_call=0x200, sites=(0x102, 0x201), external=False):
        root = b'\xc7\x05'+bytes(4)+struct.pack('<I', 7)+b'\xe8'+bytes(4)+b'\xc3'
        child = b'\xa1'+bytes(4)+b'\xc3'
        bodies = dict(root=Body('root', root, ((2,'object',6),(11,'cleanup',20)),b'',1),
                      cleanup=Body('cleanup',child,((1,'object',6),),b'',1))
        if external:
            del bodies['cleanup']
        actual = bytearray(root)
        struct.pack_into('<I', actual, 2, 0x400000+pointer)
        struct.pack_into('<I', actual, 6, scalar)
        struct.pack_into('<i', actual, 11, child_call-0x10f)
        actual_child = b'\xa1'+struct.pack('<I',0x400000+child_pointer)+b'\xc3'
        payloads = {0x100:bytes(actual), 0x200:actual_child}
        image = SimpleNamespace(image_base=0x400000,
            pe=SimpleNamespace(read=lambda a,n:payloads.get(a,b'')[:n]),
            relocs_in=lambda a,b:[s for s in sites if a<=s<b])
        return SimpleNamespace(body=bodies.get), image, {0x100:len(root),0x200:len(child)}

    def check(self, *, targets=None, **kwargs):
        candidate,image,sizes = self.fixture(**kwargs)
        return match(candidate,'root',0x100,image,sizes,
                     {'object':{0x300}} if targets is None else targets)

    def test_complete_body_and_local_cleanup(self):
        verdict,dependencies,reason = self.check()
        self.assertEqual((verdict,reason),('exact',''))
        self.assertEqual(dependencies,[('cleanup',0x200,6)])

    def test_scalar_pointer_and_relocation_changes_rejected(self):
        for kwargs in (dict(scalar=8),dict(pointer=0x304),dict(child_pointer=0x304),
                       dict(sites=(0x102,)),dict(sites=(0x102,0x105,0x201)),
                       dict(child_call=0x201)):
            with self.subTest(kwargs=kwargs):
                self.assertNotEqual(self.check(**kwargs)[0],'exact')
                self.assertFalse(self.check(**kwargs)[1])

    def test_unknown_data_or_external_code_never_masked(self):
        self.assertEqual(self.check(targets={})[0],'unresolved')
        self.assertEqual(self.check(external=True)[0],'unresolved')

    def test_known_identity_cannot_be_overridden_by_exact_other_body(self):
        self.assertEqual(self.check(targets={'object':{0x300},'cleanup':{0x250}})[0],
                         'mismatch')

    def test_pointer_addend_checked(self):
        candidate,image,sizes = self.fixture(pointer=0x304)
        body=candidate.body('root')
        raw=bytearray(body.payload);struct.pack_into('<i',raw,2,4)
        changed=Body(body.name,bytes(raw),body.relocations,b'',1)
        original=candidate.body
        candidate.body=lambda name:changed if name=='root' else original(name)
        self.assertEqual(match(candidate,'root',0x100,image,sizes,{'object':{0x300}})[0],
                         'exact')
        self.assertNotEqual(match(candidate,'root',0x100,image,sizes,{'object':{0x304}})[0],
                            'exact')

    def test_repeated_symbol_cannot_take_two_addresses(self):
        candidate,image,sizes=self.fixture()
        self.assertEqual(match(candidate,'root',0x100,image,sizes,{'object':{0x300}},
                               assigned={'cleanup':0x250})[0], 'mismatch')

    def test_recursive_unpaired_graph_is_explicitly_unresolved(self):
        candidate,image,sizes=self.fixture()
        self.assertEqual(match(candidate,'root',0x100,image,sizes,{'object':{0x300}},
                               trail=('root',))[0], 'unresolved')

    def test_helper_anchors_do_not_borrow_known_callee_implementation(self):
        owner = SimpleNamespace(rva=0x300)
        root = Body('root', b'\xe8'+bytes(4)+b'\xc3', ((1,'helper',20),), b'', 1)
        helper = Body('helper', b'\xa1'+bytes(4)+b'\xc3', ((1,'object',6),), b'', 1)
        candidate = SimpleNamespace(body={'root':root, 'helper':helper}.get)
        self.assertEqual(helper_source_anchors(candidate,root,{'object':owner},{}),[owner])
        self.assertFalse(helper_source_anchors(candidate,root,{},{}))
        self.assertFalse(helper_source_anchors(candidate,root,{'object':owner},
                                              {'helper':{0x200}}))

    def test_helper_anchor_cycles_and_depth_limit_are_not_partial_proof(self):
        owner = SimpleNamespace(rva=0x300)
        def chain(count, cycle=False):
            bodies = {str(i):Body(str(i), b'\xe8'+bytes(4)+b'\xc3',
                                 ((1,str(i+1),20),), b'',1) for i in range(count-1)}
            last = str(count-1)
            refs = ((1,'object',6),) + (((6,'0',20),) if cycle else ())
            payload = b'\xa1'+bytes(4)+(b'\xe8'+bytes(4) if cycle else b'')+b'\xc3'
            bodies[last] = Body(last,payload,refs,b'',1)
            return helper_source_anchors(SimpleNamespace(body=bodies.get),
                                         bodies['0'],{'object':owner},{})
        self.assertEqual(chain(32),[owner])
        self.assertFalse(chain(33))
        self.assertFalse(chain(2,cycle=True))

    def integrated(self, *, stale=False, edited_during=False, wrong_scalar=False,
                   wrapped=False, extra_root=False, no_owner=False, known_child=False):
        from homm3.model import Model, Binding
        body=b'\xc7\x05'+bytes(4)+struct.pack('<I',7)+b'\xc3'
        raw=_coff((FixtureSection('.text',body+b'\x90'*5,((2,1,6),)),
                   FixtureSection('.data',bytes(4),()),
                   FixtureSection('.CRT$XCU',bytes(4),((0,0,6),))),
                  (_symbol('init',0,1,0x20,2),_symbol('object',0,2,0,2)))
        actual=bytearray(body);struct.pack_into('<I',actual,2,0x400300)
        if wrong_scalar:actual[6]=8
        payloads = {0x100: bytes(actual)}
        sizes = {0x100: len(body)}
        sites = [0x102]
        roots = [0x100]
        if wrapped:
            wrapper = b'\xe8' + bytes(4) + b'\xc3'
            raw = _coff((
                FixtureSection('.text', wrapper + b'\x90'*10, ((1, 1, 20),)),
                FixtureSection('.text', body + b'\x90'*5, ((2, 2, 6),)),
                FixtureSection('.data', bytes(4), ()),
                FixtureSection('.CRT$XCU', bytes(4), ((0, 0, 6),))),
                (_symbol('init', 0, 1, 0x20, 2),
                 _symbol('helper', 0, 2, 0x20, 2), _symbol('object', 0, 3, 0, 2)))
            if extra_root:
                roots.append(0x110)
            payloads = {r: b'\xe8' + struct.pack('<i', 0x200-r-5) + b'\xc3'
                        for r in roots}
            payloads[0x200] = bytes(actual)
            sizes = {r: len(b) for r, b in payloads.items()}
            sites = [0x202]
        pe=SimpleNamespace(image_base=0x400000,read=lambda a,n:payloads.get(a,b'')[:n])
        image=SimpleNamespace(pe=pe,image_base=pe.image_base,u32=lambda site:0x400300,
                              relocs_in=lambda a,b:[s for s in sites if a<=s<b])
        with TemporaryDirectory() as tmp:
            root=Path(tmp);(root/'build/objdiff/base').mkdir(parents=True)
            (root/'tools/bin').mkdir(parents=True)
            path=root/'build/objdiff/base/example.obj';path.write_bytes(raw)
            project=SimpleNamespace(root=root,toolchain=root/'tools',includes=[],
                manifest={'unit':[dict(unit='example',source='source.cpp',flags='f')],
                          'flags':{'f':['/O2']}})
            model=Model([Binding(0x210,11,'','func','helper','example','src',())]
                        if known_child else [],
                        [] if no_owner else
                        [Binding(0x300,4,'','data','object','example','src',())],[])
            answers=[None] if stale else [{str(root/'source.cpp'):'hash'},
                                          None if edited_during else {str(root/'source.cpp'):'hash'}]
            with patch('homm3.verify.startup_bodies.read',return_value=([],[],[])), \
                 patch('homm3.verify.startup_bodies.verified_roots',return_value=roots), \
                 patch('homm3.delink.image.Image',return_value=image), \
                 patch('homm3.retail_labels.censuses.functions',return_value=[
                     dict(rva=r,size=n) for r,n in sizes.items()]), \
                 patch('homm3.core.cc_wrap.scan_header_deps',return_value=[]), \
                 patch('homm3.core.compile_receipt.current',side_effect=answers):
                return compare(project,pe,model,[])

    def test_crt_wrapper_is_anchored_by_recursively_compared_owner(self):
        result = self.integrated(wrapped=True)
        self.assertEqual([r['rva'] for r in result['matches']], [0x100])
        self.assertEqual([(r['symbol'], r['rva']) for r in result['dependencies']],
                         [('helper', 0x200)])
        self.assertEqual(result['matches'][0]['owners'],
                         [dict(name='object', rva=0x300, size=4)])

    def test_wrapped_roots_still_require_complete_unique_fresh_proof(self):
        for kwargs in (dict(wrong_scalar=True), dict(extra_root=True),
                       dict(no_owner=True), dict(known_child=True),
                       dict(stale=True), dict(edited_during=True)):
            with self.subTest(kwargs=kwargs):
                result = self.integrated(wrapped=True, **kwargs)
                self.assertFalse(result['matches'])
                self.assertFalse(result['dependencies'])

    def test_source_anchored_crt_comparison_and_mismatch_report(self):
        result=self.integrated()
        self.assertEqual(len(result['matches']),1)
        self.assertEqual(result['matches'][0]['owners'],
                         [dict(name='object',rva=0x300,size=4)])
        bad=self.integrated(wrong_scalar=True)
        self.assertFalse(bad['matches'])
        self.assertEqual(bad['comparisons'][0]['verdict'],'mismatch')

    def test_stale_or_concurrently_edited_source_cannot_credit_bytes(self):
        for kwargs in (dict(stale=True),dict(edited_during=True)):
            with self.subTest(kwargs=kwargs):
                result=self.integrated(**kwargs)
                self.assertFalse(result['matches'])
                self.assertFalse(result['dependencies'])
                self.assertTrue(result['gaps'])

    def test_shared_cleanup_counted_once_without_new_data_claim(self):
        from homm3.verify.byte_accounting import startup_ranges
        rows=startup_ranges(dict(matches=[dict(rva=0x100,size=16,source='s.cpp')],
                dependencies=[dict(rva=0x200,size=6),dict(rva=0x200,size=6)]))
        self.assertEqual([(r.start,r.end,r.category) for r in rows],
                         [(0x100,0x110,'source-initializer-exact'),
                          (0x200,0x206,'source-cleanup-exact')])


class PrivateTableTests(unittest.TestCase):
    def table(self, *, duplicate=False, damage=False, relocation=False,
              claimed=False, interior=False, **changes):
        from homm3.verify.startup_bodies import _fixed_table
        raw = struct.pack('<4I', 6, 7, 7, 1)
        section = dict(name='.rdata', characteristics=0x40300040, comdat=0,
                       alignment=4, size=len(raw), reloc_count=0)
        section.update(changes)
        members = [(0, '_patterns', 3)]
        if interior:
            members.append((4, '_other', 3))
        obj = SimpleNamespace(section_table=[section], section_members=lambda _sn: members,
                              section_payload=lambda _sn: raw)
        candidate = SimpleNamespace(obj=obj, symbols={'_patterns': [(0, 1)]})
        payload = bytes(16) if damage else raw
        region = dict(name='.rdata', va=0x2000, rptr=0x80, rsize=16, vsize=16)
        pe = SimpleNamespace(data=bytes(0x80) + payload + (raw if duplicate else b''),
                             sections=[region])
        image = SimpleNamespace(pe=pe, relocs_in=lambda a, b: [0x2008] if relocation else [])
        data = [SimpleNamespace(channel='src', rva=0x2004, size=4)] if claimed else []
        return _fixed_table(candidate, '_patterns', image, data)

    def test_only_one_complete_unclaimed_read_only_table_can_bind_the_operand(self):
        self.assertEqual(self.table(), 0x2000)
        for change in (dict(duplicate=True), dict(damage=True), dict(interior=True),
                       dict(claimed=True), dict(relocation=True), dict(reloc_count=1),
                       dict(comdat=2), dict(name='.data'), dict(size=15),
                       dict(characteristics=0xc0300040)):
            with self.subTest(**change):
                self.assertIsNone(self.table(**change))


class JoinedMapCleanupTests(unittest.TestCase):
    ctor = bytes.fromhex('518d4424028d4c24035051 b900000000 e800000000 59c3')
    cleanup = b'\xb9'+bytes(4)+b'\xe9'+bytes(4)
    make = '??0?$map@X@@QAE@H@Z'
    destroy = '??1?$map@X@@QAE@XZ'

    def publish(self, *, jump=(6, 4, 20), stub=cleanup, callback=3,
                dtor=destroy, extra=(), padding=b'\x90'*6, slots=((0, 0, 6),)):
        from homm3.core import compile_receipt
        raw = bytearray(_coff((
            FixtureSection('.text', b'\xe8'+bytes(4)+b'\xe9'+bytes(4)+b'\x90'*6,
                           ((1, 1, 20), (6, 2, 20))),
            FixtureSection('.text', self.ctor+b'\x90'*9, ((12, 5, 6), (17, 6, 20))),
            FixtureSection('.text', bytes.fromhex('6800000000 e800000000 59c3')+b'\x90'*4,
                           ((1, callback, 6), (6, 7, 20))),
            FixtureSection('.text', stub+padding, ((1, 5, 6), jump)),
            FixtureSection('.text', b'\xa1'+bytes(4)+b'\xe8'+bytes(4)+b'\xc3'+b'\x90'*5,
                           ((1, 8, 6), (6, 9, 20))),
            FixtureSection('.bss', bytes(16), ()),
            FixtureSection('.CRT$XCU', bytes(4), slots)),
            (_symbol('root', 0, 1, 0x20, 3), _symbol('ctor', 0, 2, 0x20, 3),
             _symbol('reg', 0, 3, 0x20, 3), _symbol('stub', 0, 4, 0x20, 3),
             _symbol('dtor', 0, 5, 0x20, 2), _symbol('?cache@', 0, 6, 0, 2),
             _symbol('make', 0, 0, 0x20, 2), _symbol('_atexit', 0, 0, 0x20, 2),
             _symbol('nil', 0, 0, 0, 2), _symbol('erase', 0, 0, 0x20, 2), *extra)))
        for i in range(5):
            struct.pack_into('<I', raw, 20+40*i+36, 0x60501020)
        struct.pack_into('<I', raw, 20+40*5+36, 0xc0300080)
        symbols = struct.unpack_from('<I', raw, 8)[0]
        table = len(raw)-4
        for i, name in ((4, dtor), (6, self.make)):
            struct.pack_into('<II', raw, symbols+18*i, 0, len(raw)-table)
            raw.extend(name.encode()+b'\0')
        struct.pack_into('<I', raw, table, len(raw)-table)
        self.obj.write_bytes(raw)
        compile_receipt.publish(self.obj, compile_receipt.snapshot(self.inputs), ['/O2'])

    def setUp(self):
        from homm3.core.images import path as image_path
        tmp = TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        root = Path(tmp.name)
        (root/'tools/bin').mkdir(parents=True)
        (root/'config').mkdir()
        self.project = SimpleNamespace(root=root, toolchain=root/'tools', includes=[],
            manifest={'unit': [dict(unit='unit', source='unit.cpp', flags='f')],
                      'flags': {'f': ['/O2']}})
        self.inputs = [root/'unit.cpp', root/'config/project.toml']
        for path in self.inputs:
            path.touch()
        self.obj = root/image_path('build/objdiff/base/unit.obj')
        self.obj.parent.mkdir(parents=True)
        self.publish()
        ctor = bytearray(self.ctor)
        struct.pack_into('<I', ctor, 12, 0x400500)
        struct.pack_into('<i', ctor, 17, 0x250-0x125)
        self.code = {0x100: bytes.fromhex('e80b000000 e926000000'), 0x110: bytes(ctor),
            0x130: struct.pack('<BIBiBB', 0x68, 0x400140, 0xe8, 0x270-0x13a, 0x59, 0xc3),
            0x140: struct.pack('<BIBi', 0xb9, 0x400500, 0xe9, 6)+b'\x90'*6
                   +struct.pack('<BIBiB', 0xa1, 0x400550, 0xe8, 0x280-0x15a, 0xc3)}
        roots = (0x100, 0x180, 0x190, 0x1a0)
        self.rows = [dict(slot=str(k), rva=hex(r)) for k, r in enumerate(roots)]
        self.rows += [dict(slot='0', rva='0x130'), dict(slot='-', rva='0x140')]
        self.sizes = {r: len(b) for r, b in self.code.items()}
        self.sizes.update({0x250: 1, 0x270: 1, 0x280: 1})
        self.sites = {0x11c, 0x131, 0x141, 0x151, 0x400, 0x404, 0x408, 0x40c}
        self.pe = SimpleNamespace(image_base=0x400000, text_span=lambda: (0x100, 0x300),
            data=struct.pack('<4I', *(0x400000+r for r in roots)),
            sections=[dict(name='.data', va=0x400, rptr=0, rsize=16, vsize=0x200)],
            read=lambda a, n: self.code.get(a, b'')[:n])
        self.image = SimpleNamespace(pe=self.pe, image_base=self.pe.image_base,
            relocs_in=lambda lo, hi: sorted(a for a in self.sites if lo <= a < hi),
            u32=lambda site: 0x400500, classify_storage=lambda a: 'data-loader-zero-tail')

        def binding(name, rva, size=1, channel='src'):
            return SimpleNamespace(name=name, rva=rva, size=size, unit='unit',
                                   channel=channel, aliases=())
        self.model = SimpleNamespace(functions=[
            binding('__h3cg$unit$static_ctor$cache', 0x110, 23, 'src_compgen'),
            binding(self.make, 0x250), binding('_atexit', 0x270), binding('erase', 0x280)],
            data=[binding('?cache@', 0x500, 16), binding('nil', 0x550, 4)])

    def run_compare(self):
        with (patch('homm3.verify.startup_bodies.read', return_value=([], [], self.rows)),
              patch('homm3.delink.image.Image', return_value=self.image),
              patch('homm3.retail_labels.censuses.functions', return_value=[
                  dict(rva=r, size=n) for r, n in self.sizes.items()])):
            return compare(self.project, self.pe, self.model, [])

    def reject(self):
        report = self.run_compare()
        self.assertEqual((report['matches'], report['dependencies']), ([], []))

    def test_only_the_root_registration_and_joined_cleanup_get_credit(self):
        report = self.run_compare()
        self.assertEqual([r['rva'] for r in report['matches']], [0x100])
        self.assertEqual([(r['rva'], r['size']) for r in report['dependencies']],
                         [(0x130, 12), (0x140, 27)])

    def test_all_edges_padding_and_tail_relocations_are_binding(self):
        for rva, offsets in ((0x100, (1, 6)), (0x110, (12, 17)), (0x130, (1, 6)),
                             (0x140, (1, 6, 10, 15, 17, 22, 26))):
            for off in offsets:
                bad = bytearray(self.code[rva])
                bad[off] ^= 1
                with self.subTest(rva=rva, off=off), patch.dict(self.code, {rva: bytes(bad)}):
                    self.reject()
        for site in (0xff, 0x11c, 0x131, 0x13f, 0x141, 0x14a, 0x151, 0x156, 0x400, 0x500):
            with self.subTest(site=site), patch.object(self, 'sites', self.sites ^ {site}):
                self.reject()

    def test_missing_or_conflicting_claim_slot_or_census_prevents_credit(self):
        for row, key, value in ((self.model.functions[0], 'name', 'other'),
                                (self.model.functions[0], 'size', 22),
                                (self.model.functions[3], 'channel', ''),
                                (self.model.data[0], 'unit', 'other'),
                                (self.model.data[1], 'rva', 0x554)):
            with self.subTest(key=key, value=value), patch.object(row, key, value):
                self.reject()
        for row, slot in ((self.rows[-2], '1'), (self.rows[-1], '0')):
            with self.subTest(slot=slot), patch.dict(row, slot=slot):
                self.reject()
        for bad in ({0x140: 26}, {0x140: 28}, {0x150: 11}):
            with self.subTest(bad=bad), patch.dict(self.sizes, bad):
                self.reject()
        self.inputs[0].write_text('stale')
        self.reject()

    def test_cannot_take_another_claim_or_another_slots_registrar(self):
        with patch.object(self, 'rows', self.rows + [dict(slot='1', rva='0x130')]):
            self.reject()
        with patch.object(self.image, 'classify_storage', return_value='data-initialized'):
            self.reject()
        for segment, address in (('functions', 0x140), ('data', 0x50f)):
            other = SimpleNamespace(name='other', channel='src', unit='foreign', aliases=(),
                                    rva=address, size=4)
            with patch.object(self.model, segment, getattr(self.model, segment)+[other]):
                self.reject()

    def test_no_join_for_wrong_or_ambiguous_compiler_contributions(self):
        for bad in (dict(callback=4), dict(jump=(6, 1, 20)), dict(jump=(6, 4, 6)),
                    dict(stub=self.cleanup[:-4]+b'\1\0\0\0'), dict(padding=b'\xcc'*6),
                    dict(slots=((0, 0, 6),)*2),
                    dict(extra=(_symbol('alias', 1, 5, 0x20, 3),)),
                    dict(dtor='??1?$map@Y@@QAE@XZ')):
            with self.subTest(bad=bad):
                self.publish(**bad)
                self.reject()


if __name__=='__main__':
    unittest.main()

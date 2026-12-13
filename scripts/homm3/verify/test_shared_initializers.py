"""Shared CRT contributions and per-copy header-static evidence."""
from pathlib import Path
import struct
from tempfile import TemporaryDirectory
from types import SimpleNamespace
import unittest
from unittest.mock import patch

from homm3.build.test_eh_handler_normalization import FixtureSection, _coff, _symbol
from homm3.core import compile_receipt
from homm3.core.images import path as image_path
from homm3.verify import shared_initializers as shared


GUARD = bytes.fromhex('8a0d00000000 b00184c875080ac8 880d00000000 e900000000')
REGISTRAR = bytes.fromhex('6800000000 e800000000 59c3')
ANCHOR = bytes.fromhex('a000000000') + REGISTRAR
BASE = 0x400000


def emitted(*, anchor=False, root=GUARD, edge=(21, 2, 20), padding=b'\x90'*7,
            registration=REGISTRAR, callback=3, registrar='reg', common=1):
    if anchor:
        code, rel = ANCHOR, ((1, 1, 6), (6, 3, 6), (11, 4, 20))
    else:
        code, rel = root+padding, ((2, 1, 6), (16, 1, 6), edge)
    raw = bytearray(_coff((
        FixtureSection('.text', code, rel),
        FixtureSection('.text', registration+b'\x90'*4, ((1, callback, 6), (6, 4, 20))),
        FixtureSection('.text', b'\xc3'+b'\x90'*15, ()),
        FixtureSection('.CRT$XCU', bytes(4), ((0, 0, 6),))),
        (_symbol('root', 0, 1, 0x20, 3), _symbol('guard', common, 0, 0, 2),
         _symbol(registrar, 0, 2, 0x20, 3), _symbol('cleanup', 0, 3, 0x20, 2),
         _symbol('_atexit', 0, 0, 0x20, 2))))
    for i in range(3):
        struct.pack_into('<I', raw, 20+40*i+36, 0x60501020)  # executable, 16-aligned
    # Put the two decorated names into the fixture's COFF string table.
    symbols = struct.unpack_from('<I', raw, 8)[0]
    table = len(raw)-4
    for i, name in ((1, shared.CTYPE_GUARD), (3, shared.CTYPE_CLEANUP)):
        struct.pack_into('<II', raw, symbols+18*i, 0, len(raw)-table)
        raw.extend(name.encode()+b'\0')
    struct.pack_into('<I', raw, table, len(raw)-table)
    return bytes(raw)


def linked(rva):
    data = bytearray(GUARD+b'\x90'*7+REGISTRAR)
    struct.pack_into('<I', data, 2, BASE+0x2200)
    struct.pack_into('<I', data, 16, BASE+0x2200)
    struct.pack_into('<i', data, 21, 7)
    struct.pack_into('<I', data, 33, BASE+0x1400)
    struct.pack_into('<i', data, 38, 0x1600-rva-42)
    return bytes(data)


class InitializerFixture(unittest.TestCase):
    def setUp(self):
        tmp = TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        root = Path(tmp.name)
        (root / 'tools/bin').mkdir(parents=True)
        (root / 'config').mkdir()
        (root / 'config/project.toml').touch()
        self.project = SimpleNamespace(root=root, toolchain=root / 'tools', includes=[],
            manifest={'unit': [], 'flags': {'f': ['/O2']}})

    def publish(self, stem, raw):
        root = self.project.root
        source = root / f'{stem}.cpp'
        if not source.exists():
            self.project.manifest['unit'].append(dict(unit=stem, source=source.name, flags='f'))
            source.touch()
        obj = root / image_path(f'build/objdiff/base/{stem}.obj')
        obj.parent.mkdir(parents=True, exist_ok=True)
        obj.write_bytes(raw)
        inputs = compile_receipt.snapshot([source, root / 'config/project.toml'])
        compile_receipt.publish(obj, inputs, ['/O2'])

    def compare(self, excluded=()):
        sizes = [dict(rva=r, size=n) for r, n in self.sizes.items()]
        with (patch.object(shared, 'read', return_value=([], [], self.census)),
              patch('homm3.retail_labels.censuses.functions', return_value=sizes),
              patch('homm3.delink.image.Image', return_value=self.image),
              patch('homm3.verify.local_cleanups.runtime_names', return_value=self.targets)):
            return shared.compare(self.project, self.pe, self.model, excluded=excluded)


class SplitGuardTests(InitializerFixture):
    def setUp(self):
        super().setUp()
        self.publish('whole', emitted(anchor=True))
        self.publish('split', emitted())
        roots = [0x1000, 0x1100, 0x1200, 0x1300]
        self.census = [dict(slot=str(i), rva=hex(a)) for i, a in enumerate(roots)]
        self.census += [dict(slot='-', rva=hex(a)) for a in (0x1400, 0x1500)]
        self.sizes = {0x1000: 44, 0x1100: 44, 0x1200: len(ANCHOR),
                      0x1400: 1, 0x1500: 1, 0x1600: 1}
        anchor = struct.pack('<BIBIBiBB', 0xa0, BASE+0x2200, 0x68, BASE+0x1400,
                             0xe8, 0x1600-0x1200-15, 0x59, 0xc3)
        self.code = {0x1000: linked(0x1000), 0x1100: linked(0x1100),
                     0x1200: anchor, 0x1400: b'\xc3', 0x1500: b'\xc3'}
        self.sites = {0x1002, 0x1010, 0x1021, 0x1102, 0x1110, 0x1121,
                      0x1201, 0x1206, 0x2000, 0x2004, 0x2008, 0x200c}
        self.pe = SimpleNamespace(image_base=BASE, data=struct.pack('<4I', *(BASE+a for a in roots)),
            sections=[dict(name='.data', va=0x2000, rptr=0, rsize=16, vsize=0x400)],
            text_span=lambda: (0x1000, 0x1800), read=lambda a, n: self.code.get(a, b'')[:n])
        self.image = SimpleNamespace(pe=self.pe, image_base=BASE, off=lambda a: None,
            sec_name=lambda a: '.data', payload=lambda a, n: bytes(n),
            relocs_in=lambda lo, hi: sorted(a for a in self.sites if lo <= a < hi))
        self.model = SimpleNamespace(functions=[], data=[])
        self.targets = {'_atexit': {0x1600}}

    def split(self, **kwargs):
        return [r['rva'] for r in self.compare(**kwargs)['matches'] if r['size'] == 44]

    def test_whole_extent_once_even_with_different_private_ordinals(self):
        self.publish('also', emitted(registrar='_$E77'))
        result = self.compare()
        self.assertEqual(sorted((r['rva'], r['size']) for r in result['matches']),
                         [(0x1000, 44), (0x1100, 44), (0x1200, len(ANCHOR))])
        self.assertEqual([r['rva'] for r in result['dependencies']], [0x1400])
        self.assertEqual(result['bindings'], [dict(symbol=shared.CTYPE_GUARD, rva=0x2200, size=1)])
        self.assertEqual(self.split(excluded={0x1000}), [0x1100])

    def test_each_retail_operand_instruction_and_padding_must_match(self):
        # At +34 the change points at the OTHER admitted, byte-identical ret.
        for offset in (2, 7, 16, 21, 27, 32, 34, 38, 43):
            changed = bytearray(self.code[0x1000])
            changed[offset] ^= 1
            with self.subTest(offset=offset), patch.dict(self.code, {0x1000: bytes(changed)}):
                self.assertEqual(self.split(), [0x1100])
        for site in (0x1002, 0x1010, 0x1019, 0x1021, 0x1026):
            with self.subTest(site=site), patch.object(self, 'sites', self.sites ^ {site}):
                self.assertEqual(self.split(), [0x1100])
        for bad in ({0xfff: 2}, {0x1000: 43}, {0x1000: 45}, {0x1020: 12}):
            with self.subTest(bad=bad), patch.dict(self.sizes, bad):
                self.assertEqual(self.split(), [0x1100])

    def test_requires_actual_crt_slot_and_independent_current_identities(self):
        self.assertFalse(self.split(excluded={0x1200}))
        with patch.object(self, 'sites', self.sites - {0x2000}):
            self.assertFalse(self.split())
        with patch.object(self, 'targets', {}):
            self.assertFalse(self.split())
        with patch.object(self, 'targets', {'_atexit': {0x1600, 0x1610}}):
            self.assertFalse(self.split())
        with patch.object(self, 'census', self.census + [dict(slot='1', rva='0x1000')]):
            self.assertFalse(self.split())
        with patch.object(self, 'census', [r for r in self.census if r['rva'] != '0x1400']):
            self.assertFalse(self.split())
        for stem in ('split', 'whole'):
            source = self.project.root / f'{stem}.cpp'
            source.write_text('changed')
            self.assertFalse(self.split())
            source.write_text('')

    def test_guard_needs_unclaimed_zero_storage_and_the_real_cleanup(self):
        with patch.object(self.image, 'payload', return_value=b'\x01'):
            self.assertFalse(self.split())
        with patch.object(self, 'sites', self.sites | {0x21ff}):
            self.assertFalse(self.split())
        with patch.dict(self.code, {0x1400: b'\x90'}):
            self.assertFalse(self.split())
        self.model.data.append(SimpleNamespace(
            name='other', channel='src', rva=0x21ff, size=2, aliases=()))
        self.assertFalse(self.split())

    def test_wrong_local_edge_addend_registration_or_common_is_not_a_witness(self):
        for kwargs in (dict(edge=(21, 3, 20)), dict(edge=(21, 2, 6)),
                       dict(root=GUARD[:-4]+b'\1\0\0\0'), dict(common=2),
                       dict(padding=b'\xcc'*7), dict(callback=1),
                       dict(registration=REGISTRAR[:-2]+b'\x58\xc3')):
            with self.subTest(kwargs=kwargs):
                self.publish('split', emitted(**kwargs))
                self.assertFalse(self.split())


class StreamPairTests(InitializerFixture):
    def emitted_pair(self, *, reversed_slots=False, wrong_callback=False, padding=b''):
        sections = []
        symbols = [_symbol(n, 0, i+1, 0x20, 3) for i, n in enumerate(('a', 'b', 'c', 'd'))]
        symbols += [_symbol('byteA', 1, 5, 0, 3), _symbol('byteB', 0, 5, 0, 3)]
        names = [s for s, _ in shared.STREAMS]
        for k, (_, cls) in enumerate(shared.STREAMS):
            names.extend(f'??{i}{cls}@std@@QAE@XZ' for i in (0, 1))
            sections += [
                FixtureSection('.text', bytes.fromhex('b900000000 e800000000')+REGISTRAR+padding,
                    ((1, 4+k, 6), (6, 6+2*k, 20), (11, 1+2*k, 6), (16, 10, 20))),
                FixtureSection('.text', b'\xb9'+bytes(4)+b'\xe9'+bytes(4),
                    ((1, 4 if wrong_callback else 4+k, 6), (6, 7+2*k, 20)))]
        sections.append(FixtureSection('.bss', bytes(2), ()))
        entries = ((0, 2, 6), (4, 0, 6)) if reversed_slots else ((0, 0, 6), (4, 2, 6))
        sections.append(FixtureSection('.CRT$XCU', bytes(8), entries))
        symbols.extend(_symbol(f'fn{i}', 0, 0, 0x20, 2) for i in range(4))
        symbols.append(_symbol('_atexit', 0, 0, 0x20, 2))
        raw = bytearray(_coff(tuple(sections), tuple(symbols)))
        struct.pack_into('<I', raw, 20+40*4+36, 0xc0300080)
        start = struct.unpack_from('<I', raw, 8)[0]
        table = len(raw)-4
        for i, name in enumerate(names, 4):
            struct.pack_into('<II', raw, start+18*i, 0, len(raw)-table)
            raw.extend(name.encode()+b'\0')
        struct.pack_into('<I', raw, table, len(raw)-table)
        return bytes(raw)

    def install_pair(self, start, narrow):
        for i in (0, 1):
            rva, addr = start+32*i, BASE+narrow-i
            self.code[rva] = struct.pack('<BIBiBIBiBB', 0xb9, addr, 0xe8,
                0x1600+2*i-rva-10, 0x68, BASE+rva+22, 0xe8, 0x1610-rva-20, 0x59, 0xc3)
            self.code[rva+22] = struct.pack('<BIBi', 0xb9, addr, 0xe9, 0x1601+2*i-rva-32)
            self.sites.update((rva+1, rva+11, rva+23))

    def setUp(self):
        super().setUp()
        self.publish('streams', self.emitted_pair())
        self.code, self.sites = {}, {0x2000, 0x2004, 0x2008, 0x200c}
        self.install_pair(0x1000, 0x2201)
        self.install_pair(0x1100, 0x2221)
        roots = [0x1000, 0x1020, 0x1100, 0x1120]
        self.census = [dict(slot=str(i), rva=hex(a)) for i, a in enumerate(roots)]
        self.census += [dict(slot='-', rva=hex(a+22)) for a in roots]
        self.pe = SimpleNamespace(image_base=BASE, data=struct.pack('<4I', *(BASE+a for a in roots)),
            sections=[dict(name='.data', va=0x2000, rptr=0, rsize=16, vsize=0x400)],
            text_span=lambda: (0x1000, 0x1800), read=lambda a, n: self.code.get(a, b'')[:n])
        self.image = SimpleNamespace(pe=self.pe, image_base=BASE,
            classify_storage=lambda a: 'data-loader-zero-tail',
            off=lambda a: None, sec_name=lambda a: '.data', payload=lambda a, n: bytes(n),
            relocs_in=lambda lo, hi: sorted(a for a in self.sites if lo <= a < hi))
        self.model = SimpleNamespace(functions=[], data=[])
        self.targets = {'_atexit': {0x1610}}
        for k, (_, cls) in enumerate(shared.STREAMS):
            for i in (0, 1):
                self.targets[f'??{i}{cls}@std@@QAE@XZ'] = {0x1600+2*k+i}
        self.sizes = {a: len(b) for a, b in self.code.items()}
        self.sizes.update({a: 1 for a, in self.targets.values()})

    def test_each_pair_binds_its_own_two_bytes_without_global_ownership(self):
        report = self.compare()
        self.assertEqual([r['destination'] for r in report['matches']],
                         [0x2201, 0x2200, 0x2221, 0x2220])
        self.assertEqual([r['rva'] for r in report['dependencies']],
                         [0x1016, 0x1036, 0x1116, 0x1136])
        self.assertFalse(report['bindings'])
        self.install_pair(0x1100, 0x2201)
        self.assertFalse(self.compare()['matches'])

    def test_padded_game_roots_keep_their_existing_enclosing_unit_binding(self):
        self.publish('streams', self.emitted_pair(padding=b'\x90'*10))
        self.model.functions = [SimpleNamespace(rva=0xff0, name='preceding', unit='streams',
                                                aliases=(), channel='src')]
        report = self.compare(excluded={0x1100, 0x1120})
        self.assertEqual([r['rva'] for r in report['matches']], [0x1000, 0x1020])
        self.assertEqual({r['rva'] for r in report['bindings']}, {0x2200, 0x2201})

    def test_wrong_member_withholds_its_pair_and_preserves_other_instances(self):
        for address, offset in ((0x1000, 6), (0x1000, 11), (0x1016, 1),
                                (0x1020, 16), (0x1036, 6)):
            bad = bytearray(self.code[address])
            bad[offset] ^= 1
            with patch.dict(self.code, {address: bytes(bad)}):
                self.assertEqual([r['rva'] for r in self.compare()['matches']], [0x1100, 0x1120])
        with patch.object(self, 'sites', self.sites - {0x1017}):
            self.assertEqual(len(self.compare()['matches']), 2)
        self.assertEqual(len(self.compare(excluded={0x1036})['matches']), 2)
        self.model.data.append(SimpleNamespace(channel='src', rva=0x2200,
                               size=1, aliases=(), name='other'))
        self.assertEqual(len(self.compare()['matches']), 2)

    def test_order_matching_cleanup_named_calls_and_current_receipt_are_required(self):
        with patch.dict(self.targets, {'_atexit': set()}):
            self.assertFalse(self.compare()['matches'])
        for options in (dict(reversed_slots=True), dict(wrong_callback=True)):
            self.publish('streams', self.emitted_pair(**options))
            self.assertFalse(self.compare()['matches'])
        self.publish('streams', self.emitted_pair())
        (self.project.root/'streams.cpp').write_text('changed')
        self.assertFalse(self.compare()['matches'])


if __name__ == '__main__':
    unittest.main()

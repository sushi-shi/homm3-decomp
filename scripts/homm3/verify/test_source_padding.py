import struct
import unittest
from pathlib import Path
from tempfile import TemporaryDirectory
from types import SimpleNamespace
from unittest.mock import patch

from homm3.build import normalized_freshness as provenance
from homm3.build.test_eh_handler_normalization import (
    FixtureSection, _coff, _section_aux, _symbol)
from homm3.core import compile_receipt
from homm3.core.images import path as image_path
from homm3.delink.coffx import Obj
from homm3.verify import source_padding
from homm3.verify.shared_initializers import proposals
from homm3.verify.startup_bodies import Body

ALIGN16 = 0x00500000
BODY = b'\x33\xc0\xc3'                     # xor eax,eax; ret
STUB = b'\xb8' + bytes(4) + b'\xe9' + bytes(4)
CLEANUP = b'\x8d\x4d\xf0\xe9' + bytes(4)   # lea ecx,[ebp-0x10]; jmp dtor


def objects(sections, symbols):
    """A COFF fixture whose sections are 16-byte aligned code COMDATs."""
    data = bytearray(_coff(sections, symbols))
    for index in range(len(sections)):
        offset = 20 + index * 40 + 36
        struct.pack_into('<I', data, offset,
                         struct.unpack_from('<I', data, offset)[0] | ALIGN16)
    with TemporaryDirectory() as tmp:
        path = Path(tmp, 'unit.obj')
        path.write_bytes(bytes(data))
        return source_padding.inspect(Obj(path))


def retail(payloads, relocations=()):
    image = dict(payloads)

    def read(start, size):
        return b''.join(bytes([image.get(start + i, 0)]) for i in range(size))
    return (SimpleNamespace(read=read),
            lambda lo, hi: [site for site in relocations if lo <= site < hi])


def bytes_at(start, payload):
    return {start + i: b for i, b in enumerate(payload)}


class CompilerAliasTests(unittest.TestCase):
    claim = '__h3cg$unit$static_dtor$item'

    def setUp(self):
        root = Path(self.enterContext(TemporaryDirectory()))
        for directory in ('bin', 'config', image_path('build/gen'),
                          image_path('build/objdiff/base'), image_path('build/objdiff/normalized/base')):
            (root / directory).mkdir(parents=True)
        self.tool = root / 'transform.py'
        self.tool.write_text('transform')
        self.enterContext(patch.object(provenance, 'implementation_inputs',
                                       return_value={'tool:transform': self.tool}))
        self.project = SimpleNamespace(root=root, toolchain=root, includes=[],
            manifest={'unit': [dict(unit='unit', source='unit.cpp', flags='release')],
                      'flags': {'release': []}})
        source, config = root / 'unit.cpp', root / 'config/project.toml'
        source.write_text('source')
        config.write_text('config')
        self.raw = root / image_path('build/objdiff/base/unit.obj')
        self.raw.write_bytes(_coff((FixtureSection('.text', BODY, ()),),
                                    (_symbol('_$E15', 0, 1, 0x20, 2),)))
        compile_receipt.publish(self.raw, compile_receipt.snapshot([source, config]), [])
        self.output = root / image_path('build/objdiff/normalized/base/unit.obj')
        self.output.write_bytes(b'normalized')
        self.sidecar = self.output.with_suffix('.symbols.tsv')
        self.sidecar.write_text('original_name\tcanonical_name\tfamily\n'
                                f'_$E15\t{self.claim}\tcompgen\n')
        self.manifest = root / image_path('build/gen/compgen_claims.tsv')
        self.manifest.write_text(self.claim)
        self.inputs = {'raw': self.raw, 'compgen_manifest': self.manifest}
        provenance.write_stamp(self.output, self.inputs)

    def load(self):
        objects = source_padding.Objects(self.project)
        self.assertIsNotNone(objects.get('unit'))
        return objects

    def test_truncated_or_unreadable_object_cannot_supply_a_witness(self):
        with patch.object(source_padding, 'Obj', side_effect=FileNotFoundError):
            self.assertIsNone(source_padding.Objects(self.project).get('unit'))
        self.raw.write_bytes(b'\x4c')
        with patch.object(source_padding, 'Obj') as parse:
            self.assertIsNone(source_padding.Objects(self.project).get('unit'))
            parse.assert_not_called()

    def test_only_successful_alias_lookups_need_normalization_at_recheck(self):
        with patch.object(provenance, 'freshness_problems', wraps=provenance.freshness_problems) as check:
            objects = self.load()
            self.assertEqual(objects.fresh(), {'unit'})
            check.assert_not_called()
            for _ in range(2):
                self.assertEqual(objects.compgen_symbol('unit', self.claim), '_$E15')
            self.assertEqual(check.call_count, 1)
            self.assertEqual(objects.fresh(), {'unit'})
            self.assertEqual(check.call_count, 2)
        self.manifest.write_text('changed')
        self.assertEqual(objects.fresh(), set())
        objects = self.load()
        self.assertIsNone(objects.compgen_symbol('unit', self.claim))
        self.assertEqual(objects.fresh(), {'unit'})

    def test_manifest_output_sidecar_and_transform_must_be_current(self):
        for path in (self.manifest, self.output, self.sidecar, self.tool):
            with self.subTest(path=path.name):
                original = path.read_bytes()
                path.write_bytes(original + b'\n')
                self.assertIsNone(self.load().compgen_symbol('unit', self.claim))
                path.write_bytes(original)

    def test_nested_input_changes_invalidate_an_unchanged_manifest(self):
        claims = self.manifest.with_name('source.tsv')
        claims.write_text('original')
        provenance.write_stamp(self.manifest, {'claims': claims})
        self.assertEqual(self.load().compgen_symbol('unit', self.claim), '_$E15')
        claims.write_text('changed')
        self.assertIsNone(self.load().compgen_symbol('unit', self.claim))

    def test_restamping_a_different_raw_object_cannot_rebind_a_loaded_receipt(self):
        objects = self.load()
        self.raw.write_bytes(b'recompiled')
        provenance.write_stamp(self.output, self.inputs)
        self.assertIsNone(objects.compgen_symbol('unit', self.claim))

    def test_identical_bytes_at_another_input_path_are_not_a_receipt(self):
        for role, path in self.inputs.items():
            with self.subTest(role=role):
                other = path.with_name('other' + path.suffix)
                other.write_bytes(path.read_bytes())
                provenance.write_stamp(self.output, {**self.inputs, role: other})
                self.assertIsNone(self.load().compgen_symbol('unit', self.claim))

    def test_unstamped_sidecar_and_missing_manifest_role_are_rejected(self):
        provenance.write_stamp(self.output, {'raw': self.raw})
        self.assertIsNone(self.load().compgen_symbol('unit', self.claim))
        data = self.sidecar.read_bytes()
        self.sidecar.unlink()
        provenance.write_stamp(self.output, self.inputs)
        self.sidecar.write_bytes(data)
        self.assertIsNone(self.load().compgen_symbol('unit', self.claim))

    def test_alias_is_one_to_one_and_cannot_be_replaced_during_comparison(self):
        original = self.sidecar.read_text()
        objects = self.load()
        self.assertEqual(objects.compgen_symbol('unit', self.claim), '_$E15')
        for raw, claim in (('_$E17', self.claim), ('_$E15', self.claim + 'Other')):
            with self.subTest(raw=raw):
                self.sidecar.write_text(original + f'{raw}\t{claim}\tcompgen\n')
                provenance.write_stamp(self.output, self.inputs)
                self.assertIsNone(self.load().compgen_symbol('unit', self.claim))
        self.assertEqual(objects.fresh(), set())


class FunctionPaddingTests(unittest.TestCase):
    def check(self, emitted, retail_gap, *, following=0x110, size=len(BODY)):
        loaded = objects((FixtureSection('.text', emitted, ()),),
                         (_symbol('fn', 0, 1, 0x20, 2),))
        pe, relocs = retail(bytes_at(0x100, BODY + retail_gap))
        entry = source_padding.Entry('unit', 'fn', 0x100, size, 'unit:fn')
        return source_padding.emitted_padding(entry, loaded, pe, relocs, [0x100, following])

    def test_emitted_fill_through_next_boundary_is_exact(self):
        extent, kind, _ = self.check(BODY + b'\x90' * 13, b'\x90' * 13)
        self.assertEqual((extent, kind), ((0x103, 0x110), 'exact'))

    def test_other_content_or_boundary_is_withheld(self):
        self.assertIsNone(self.check(BODY + b'\x90' * 13, b'\xcc' * 13)[0])
        self.assertIsNone(self.check(BODY + b'\x90' * 13, b'\x90' * 13,
                                     following=0x120)[0])

    def test_non_exact_body_uses_its_own_alignment_and_fill(self):
        longer = b'\x90' + BODY + b'\x90' * 12       # emitted body differs
        extent, kind, _ = self.check(longer, b'\x90' * 13)
        self.assertEqual((extent, kind), ((0x103, 0x110), 'aligned'))
        self.assertIsNone(self.check(longer, b'\x00' * 13)[0])

    def test_no_fill_proof_no_credit(self):
        # A section without its own padded tail proves no fill byte.
        body = b'\x90' * 13 + BODY
        self.assertIsNone(self.check(body, b'\x90' * 13)[0])


class LinkerPaddingTests(unittest.TestCase):
    def check(self, gap, *, following=0x220, stub=0x208):
        aux = _section_aux(len(CLEANUP + STUB), 2, parent=1, selection=5)
        loaded = objects((FixtureSection('.text', BODY + b'\x90' * 13, ()),
                          FixtureSection('.text$x', CLEANUP + STUB,
                                         ((4, 3, 20), (9, 3, 6), (14, 3, 20)))),
                         (_symbol('fn', 0, 1, 0x20, 2),
                          _symbol('.text$x', 0, 2, 0, 3, aux),
                          _symbol('handler', 0, 0, 0x20, 2)))
        pe, relocs = retail(bytes_at(0x200, CLEANUP + STUB) | bytes_at(0x212, gap),
                            relocations=(0x209,))
        group = SimpleNamespace(stub=stub, start=0x200)
        return source_padding.eh_padding(group, 'fn', loaded, pe, relocs,
                                         {0x200, following})

    def test_int3_to_next_contribution_is_linker_fill(self):
        extent, reason, content = self.check(b'\xcc' * 14)
        self.assertEqual((extent, reason, content), ((0x212, 0x220), '', 'exact'))

    def test_other_fill_or_unknown_start_is_withheld(self):
        self.assertIsNone(self.check(b'\x90' * 14)[0])
        self.assertIsNone(self.check(b'\xcc' * 14, following=0x230)[0])


class SharedInitializerTests(unittest.TestCase):
    body = Body('init', b'\xa0' + bytes(4) + b'\xc3', ((1, 'guard', 6),), b'', 16)
    image = SimpleNamespace(image_base=0x400000)

    def test_private_common_binding_comes_from_every_relocated_word(self):
        actual = b'\xa0' + struct.pack('<I', 0x6abaa0) + b'\xc3'
        self.assertEqual(proposals(self.body, 0x100, actual, self.image, {'guard': 1}),
                         {'guard': 0x2abaa0})

    def test_unrelocated_difference_rejects_the_copy(self):
        actual = b'\xa1' + struct.pack('<I', 0x6abaa0) + b'\xc3'
        self.assertIsNone(proposals(self.body, 0x100, actual, self.image, {'guard': 1}))


if __name__ == '__main__':
    unittest.main()


class FillBeforeTests(unittest.TestCase):
    def test_int3_gap_from_reviewed_end_to_aligned_start(self):
        pe, _ = retail(bytes_at(0x10c, b'\xcc' * 4))
        self.assertEqual(source_padding.fill_before(pe, 0x110, 16, {0x10c}), (0x10c, 0x110))

    def test_gap_must_start_at_a_reviewed_end_and_be_int3(self):
        pe, _ = retail(bytes_at(0x10c, b'\xcc' * 4))
        self.assertIsNone(source_padding.fill_before(pe, 0x110, 16, {0x108}))
        pe, _ = retail(bytes_at(0x10c, b'\x90' * 4))
        self.assertIsNone(source_padding.fill_before(pe, 0x110, 16, {0x10c}))
        self.assertIsNone(source_padding.fill_before(pe, 0x118, 16, {0x10c}))


class AtexitRegistrationTests(unittest.TestCase):
    def test_guard_store_may_separate_push_and_call(self):
        from homm3.verify.local_cleanups import _pushed_to_atexit
        code = (b'\x68' + struct.pack('<I', 0x404df0)       # push callback
                + b'\x88\x15' + bytes(4)                     # mov [guard], dl
                + b'\xe8' + bytes(4))                        # call _atexit
        self.assertEqual(_pushed_to_atexit(code, lambda address: address == 11),
                         [(1, 0x404df0)])

    def test_stack_adjustment_breaks_the_pairing(self):
        from homm3.verify.local_cleanups import _pushed_to_atexit
        code = (b'\x68' + struct.pack('<I', 0x404df0) + b'\x83\xc4\x04'
                + b'\xe8' + bytes(4))
        self.assertEqual(_pushed_to_atexit(code, lambda address: address == 8), [])


class ImportThunkTests(unittest.TestCase):
    def test_source_slot_requires_a_unique_pinned_member_and_address(self):
        from homm3.verify.import_thunks import source_slots
        with TemporaryDirectory() as tmp:
            directory = Path(tmp)
            library = directory / 'USER32.LIB'
            named = (0x100, 'LoadCursorA', 'USER32.dll', None)
            other = (0x104, 'LoadCursorA', 'USER32.dll', None)
            self.assertEqual(source_slots(directory, [named]), {})
            lib = self.archive(self.short_import('_LoadCursorA@8', 'USER32.dll', 0, 3))
            library.write_bytes(lib)
            self.assertEqual(source_slots(directory, [named]), {'__imp__LoadCursorA@8': 0x100})
            self.assertEqual(source_slots(directory, [named, other]), {})
            conflict = self.archive(self.short_import('_LoadCursorA@4', 'USER32.dll', 0, 3))
            library.write_bytes(lib + conflict[8:])
            self.assertEqual(source_slots(directory, [named]), {})
            library.write_bytes(self.archive(self.short_import('_LoadCursorA@8', 'OTHER.dll', 0, 3)))
            self.assertEqual(source_slots(directory, [named]), {})

    def archive(self, member):
        header = b'VERSION.dll/    ' + bytes(32).replace(b'\0', b' ')
        header += str(len(member)).ljust(10).encode() + b'`\n'
        return b'!<arch>\n' + header + member + (b'\n' if len(member) & 1 else b'')

    def short_import(self, symbol, dll, value, name_type):
        names = symbol.encode() + b'\0' + dll.encode() + b'\0'
        return (struct.pack('<HHHHIIHH', 0, 0xffff, 0, 0x14c, 0, len(names),
                            value, name_type << 2) + names)

    def test_short_import_names_and_ordinals(self):
        from homm3.verify.import_thunks import library_imports
        with TemporaryDirectory() as tmp:
            Path(tmp, 'VERSION.LIB').write_bytes(self.archive(
                self.short_import('_VerQueryValueA@16', 'VERSION.dll', 0, 3)))
            self.assertEqual(library_imports(Path(tmp), 'VERSION.dll'),
                             ({'VerQueryValueA'}, True))
            self.assertEqual(library_imports(Path(tmp), 'IFC20.dll'), (set(), False))
        with TemporaryDirectory() as tmp:
            Path(tmp, 'WSOCK32.LIB').write_bytes(self.archive(
                self.short_import('_send@16', 'WSOCK32.dll', 19, 0)))
            self.assertEqual(library_imports(Path(tmp), 'WSOCK32.dll'), ({19}, True))


class SharedInitializerCallTests(unittest.TestCase):
    def test_known_callee_must_be_reached(self):
        body = Body('init', b'\xe8' + bytes(4) + b'\xc3',
                    ((1, 'ctor', 20),), b'', 16)
        image = SimpleNamespace(image_base=0x400000)
        actual = b'\xe8' + struct.pack('<i', 0x200 - 0x105) + b'\xc3'
        self.assertEqual(proposals(body, 0x100, actual, image, {}, {'ctor': {0x200}}), {})
        self.assertIsNone(proposals(body, 0x100, actual, image, {}, {'ctor': {0x300}}))

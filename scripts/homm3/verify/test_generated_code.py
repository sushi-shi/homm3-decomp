"""Per-function verdicts for library and compiler-generated census rows."""

import struct
import unittest
from pathlib import Path
from tempfile import TemporaryDirectory
from types import SimpleNamespace
from unittest import mock

from homm3.verify import generated_code
from homm3.verify.library_code import Contribution, Verdict

BASE = 0x400000
DIR32, REL32 = 6, 20


class FakePE:
    image_base = BASE

    def __init__(self, memory):
        self.memory = memory

    def read(self, rva, size):
        chunk = bytes(self.memory[rva:rva + size])
        return chunk if len(chunk) == size else None


def _verdict(rva, size, member, section, verdict='exact', kind='code'):
    v = Verdict(Contribution(rva, size, 'LIBCMT.LIB', member, section, f'_{member}', '-', kind))
    v.verdict = verdict
    return v


class RuntimeVerdicts(unittest.TestCase):
    def verdicts(self, census, contributions, memory=None):
        category = {rva: 'runtime' for rva in census}
        pe = FakePE(memory or bytearray(0x200))
        with mock.patch.object(generated_code, '_runtime_names', return_value={}):
            rows = generated_code.runtime_verdicts(pe, census, category, contributions)
        return {int(r['rva'], 16): r for r in rows}

    def test_function_inside_one_exact_section(self):
        rows = self.verdicts({0x10: 8}, [_verdict(0x10, 9, 'a.obj', 3)])
        self.assertEqual(rows[0x10]['verdict'], 'exact')
        self.assertEqual(rows[0x10]['sections'], 'a.obj#3')

    def test_function_spanning_adjacent_sections(self):
        rows = self.verdicts({0x10: 12}, [_verdict(0x10, 5, 'a.obj', 3),
                                          _verdict(0x15, 7, 'a.obj', 4)])
        self.assertEqual(rows[0x10]['verdict'], 'exact')
        self.assertEqual(rows[0x10]['sections'], 'a.obj#3;a.obj#4')

    def test_folded_alias_cannot_hide_its_owner(self):
        owner = _verdict(0x10, 8, 'a.obj', 3)
        alias = _verdict(0x10, 8, 'b.obj', 4, kind='alias')
        for pair in ((owner, alias), (alias, owner)):
            self.assertEqual(self.verdicts({0x10: 8}, pair)[0x10]['sections'], 'a.obj#3')
        owner.verdict = 'mismatch'
        rows = self.verdicts({0x10: 8}, [owner, alias])
        self.assertTrue(rows[0x10]['verdict'].startswith('mismatch'))

    def test_link_fill_between_sections_is_credited_only_as_int3(self):
        memory = bytearray(0x200)
        memory[0x15:0x18] = b'\xcc' * 3
        rows = self.verdicts({0x10: 12}, [_verdict(0x10, 5, 'a.obj', 3),
                                          _verdict(0x18, 4, 'a.obj', 4)], memory)
        self.assertEqual(rows[0x10]['verdict'], 'exact')
        rows = self.verdicts({0x10: 12}, [_verdict(0x10, 5, 'a.obj', 3),
                                          _verdict(0x18, 4, 'a.obj', 4)])
        self.assertTrue(rows[0x10]['verdict'].startswith('unplaced'))

    def test_uncovered_tail_and_mismatch(self):
        rows = self.verdicts({0x10: 12, 0x40: 4},
                             [_verdict(0x10, 8, 'a.obj', 3),
                              _verdict(0x40, 4, 'b.obj', 1, verdict='mismatch')])
        self.assertTrue(rows[0x10]['verdict'].startswith('unplaced'))
        self.assertTrue(rows[0x40]['verdict'].startswith('mismatch'))

    def test_internal_entry_extends_only_to_the_next_verified_code_boundary(self):
        memory = bytearray(0x80)
        memory[0x1e:0x20] = b'\xcc\xcc'
        previous = _verdict(0x10, 14, 'sqrt.obj', 1)
        following = _verdict(0x20, 4, 'ftol.obj', 1)
        following.align = 4

        def result(*rows):
            return self.verdicts({0x14: 12}, rows, memory)[0x14]

        self.assertEqual(result(previous, following)['verdict'], 'exact')
        self.assertEqual(result(previous, following)['sections'], 'sqrt.obj#1')
        for other in ([], [_verdict(0x21, 4, 'other.obj', 1)],
                      [_verdict(0x20, 4, 'other.obj', 1, verdict='mismatch')],
                      [_verdict(0x20, 4, 'other.obj', 1, kind='alias')]):
            self.assertTrue(result(previous, *other)['verdict'].startswith('unplaced'))
        following.align = 2
        self.assertTrue(result(previous, following)['verdict'].startswith('unplaced'))
        following.align = 4
        memory[0x1f] = 0x90
        self.assertTrue(result(previous, following)['verdict'].startswith('unplaced'))

    def test_function_without_contribution(self):
        rows = self.verdicts({0x80: 4}, [_verdict(0x10, 8, 'a.obj', 3)])
        self.assertTrue(rows[0x80]['verdict'].startswith('unplaced'))
        self.assertEqual(rows[0x80]['member'], '-')


class FakeObj:
    """The subset of `homm3.delink.coffx.Obj` the funclet comparison reads."""

    def __init__(self, sections, symbols, relocations):
        self.section_table = sections
        self._symbols = symbols            # [(name, value, section)]
        self._relocations = relocations    # {section: {offset: (target, type)}}
        self.payloads = {}

    def iter_symbols(self):
        for index, (_name, value, section) in enumerate(self._symbols):
            yield index, value, section

    def sym_name(self, index):
        return self._symbols[index][0]

    def defined_symbols(self, section):
        return [(offset, name) for name, offset, number in self._symbols if number == section]

    def section_payload(self, index):
        return self.payloads[index]

    def typed_relocations(self, index):
        return self._relocations.get(index, {})


class FakeImage:
    def __init__(self, sites):
        self.sites = sites

    def relocs_in(self, lo, hi):
        return [s for s in self.sites if lo <= s < hi]


class FuncletGroup(unittest.TestCase):
    """One parent at 0x100 with one cleanup funclet at 0x800 and its stub."""

    def setUp(self):
        # lea ecx,[ebp-0x10]; jmp ??1T@@QAE@XZ | mov eax,$T1; jmp ___CxxFrameHandler
        self.raw = bytes.fromhex('8d4df0e900000000') + bytes.fromhex('b800000000e900000000')
        sections = [dict(index=1, name='.text', comdat=2, assoc=0, characteristics=0x60000020,
                         alignment=16),
                    dict(index=2, name='.text$x', comdat=5, assoc=1, characteristics=0x60000020,
                         alignment=4),
                    dict(index=3, name='.xdata$x', comdat=5, assoc=1, characteristics=0x40000040,
                         alignment=4)]
        self.obj = FakeObj(sections,
                           [('?f@@YAXXZ', 0, 1), ('$T1', 0, 3)],
                           {2: {4: ('??1T@@QAE@XZ', REL32), 9: ('$T1', DIR32),
                                14: ('___CxxFrameHandler', REL32)}})
        self.obj.payloads[2] = self.raw
        self.loaded = (self.obj, {'?f@@YAXXZ': [(0, 1)]}, set(), True)
        self.group = SimpleNamespace(owner_rva=0x100, funclets=(0x800,), stub=0x808,
                                     funcinfo=0x9000)
        self.names = {('', '??1T@@QAE@XZ'): {0x300}, ('', '___CxxFrameHandler'): {0x700}}

    def memory(self, dtor=0x300, handler=0x700, frame=0xf0):
        memory = bytearray(0x1000)
        memory[0x800:0x812] = (bytes([0x8d, 0x4d, frame, 0xe9]) + struct.pack('<i', dtor - 0x808)
                               + b'\xb8' + struct.pack('<I', BASE + 0x9000)
                               + b'\xe9' + struct.pack('<i', handler - 0x812))
        return memory

    def compare(self, memory, sites=(0x809,), names=None, comdats=None):
        return generated_code.funclet_group(
            self.group, '?f@@YAXXZ', 'unit', self.loaded, None, FakePE(memory),
            FakeImage(list(sites)), names or self.names, 0x40, comdats)

    def test_exact_group(self):
        self.assertEqual(self.compare(self.memory())[:2], ('exact', ''))

    def test_wrong_destructor_target(self):
        verdict, reason, _ = self.compare(self.memory(dtor=0x310))
        self.assertEqual(verdict, 'mismatch')
        self.assertIn('??1T@@QAE@XZ', reason)

    def test_frame_offset_difference(self):
        self.assertEqual(self.compare(self.memory(frame=0xe8))[0], 'mismatch')

    def test_absolute_sites_must_agree(self):
        self.assertEqual(self.compare(self.memory(), sites=())[0], 'mismatch')

    def test_registration_cannot_borrow_another_parents_funcinfo(self):
        self.obj.section_table[2]['assoc'] = 4
        self.assertEqual(self.compare(self.memory())[0], 'unresolved')

    def test_registration_must_reference_the_start_of_its_record(self):
        self.obj._symbols[1] = ('$T1', 4, 3)
        self.assertEqual(self.compare(self.memory())[0], 'unresolved')

    def test_invalid_relocation_extent_cannot_hide_a_byte(self):
        for offset in (3, len(self.raw) - 2):
            with self.subTest(offset=offset):
                self.obj._relocations[2][offset] = ('??1T@@QAE@XZ', REL32)
                self.assertEqual(self.compare(self.memory())[0], 'unresolved')
                del self.obj._relocations[2][offset]

    def test_truncated_retail_group(self):
        self.assertEqual(self.compare(self.memory()[:0x810])[0], 'unavailable')

    def test_unknown_destructor_needs_a_comdat_proof(self):
        names = {('', '___CxxFrameHandler'): {0x700}}
        self.assertEqual(self.compare(self.memory(), names=names)[0], 'unresolved')
        seen = []
        verdict = self.compare(self.memory(), names=names,
                               comdats=lambda name, rva: seen.append((name, rva)) or True)[0]
        self.assertEqual(verdict, 'exact')
        self.assertEqual(seen, [('??1T@@QAE@XZ', 0x300)])

    def test_missing_object(self):
        verdict, _reason, start = generated_code.funclet_group(
            self.group, '?f@@YAXXZ', 'unit', None, None, FakePE(self.memory()),
            FakeImage([0x809]), self.names, 0x40)
        self.assertEqual((verdict, start), ('unavailable', None))


class CleanupComdatTests(unittest.TestCase):
    """A folded dtor can be an E9 with just one unrelocated byte."""

    def setUp(self):
        self.memory = bytearray(0x600)
        self.memory[0x200:0x205] = b'\xe9' + struct.pack('<i', 0x300 - 0x205)
        self.memory[0x300] = self.memory[0x400] = 0xc3
        self.image = FakeImage([])
        self.image.pe = FakePE(self.memory)
        self.image.image_base = BASE
        self.sizes = {0x200: 5, 0x300: 1, 0x400: 1}
        self.units = {
            'wrapper': self.body('_wrapper', b'\xe9' + bytes(4), {1: ('_dtor', REL32)}),
            'owner': self.body('_dtor', b'\xc3', {})}
        self.objects = SimpleNamespace(units=self.units, get=self.units.get)

    @staticmethod
    def body(name, payload, relocs):
        obj = FakeObj([dict(index=1, name='.text', comdat=2, alignment=1,
                            characteristics=0x60001020)], [(name, 0, 1)], {1: relocs})
        obj.payloads[1] = payload
        return obj, {name: [(0, 1)]}, set(), False

    def resolver(self, names=None):
        return generated_code._CleanupComdats(self.objects, self.image, self.sizes, names or {})

    def test_named_nested_destination_cannot_be_replaced_by_an_identical_ret(self):
        names = {('', '_dtor'): {0x300}}
        self.assertTrue(self.resolver(names).resolver(set(), {})('_wrapper', 0x200))
        self.memory[0x201:0x205] = struct.pack('<i', 0x400 - 0x205)
        self.assertFalse(self.resolver(names).resolver(set(), {})('_wrapper', 0x200))

    def test_cached_proof_retains_transitive_addresses_and_witnesses(self):
        candidates = self.resolver()
        for _ in range(2):
            used, bindings = set(), {}
            resolve = candidates.resolver(used, bindings)
            self.assertTrue(resolve('_wrapper', 0x200))
            self.assertEqual(used, {'wrapper', 'owner'})
            self.assertEqual(bindings, {'_wrapper': 0x200, '_dtor': 0x300})
            self.assertFalse(resolve('_dtor', 0x400))
        resolve = candidates.resolver(set(), {})
        self.assertTrue(resolve('_dtor', 0x400))
        self.assertFalse(resolve('_wrapper', 0x200))

    def test_uncensused_truncated_or_unavailable_callee(self):
        del self.sizes[0x300]
        self.assertFalse(self.resolver().resolver(set(), {})('_wrapper', 0x200))
        self.sizes[0x300] = 2
        self.assertFalse(self.resolver().resolver(set(), {})('_wrapper', 0x200))
        self.sizes[0x300] = 1
        self.units['owner'] = None
        self.assertFalse(self.resolver().resolver(set(), {})('_wrapper', 0x200))

    def test_only_code_comdats_and_acyclic_edges_can_supply_a_proof(self):
        self.units['owner'][0].section_table[0]['comdat'] = 0
        self.assertFalse(self.resolver().resolver(set(), {})('_wrapper', 0x200))
        self.units['wrapper'][0]._relocations[1][1] = ('_wrapper', REL32)
        self.memory[0x201:0x205] = struct.pack('<i', -5)
        self.assertFalse(self.resolver().resolver(set(), {})('_wrapper', 0x200))


class FuncletOwnership(unittest.TestCase):
    """An exact group is evidence for its own complete census rows only."""

    def verdict(self, *, parent=0x100, size=8, verdict='exact', fresh=True, spans=()):
        group = SimpleNamespace(owner_rva=0x100, funclets=(0x800,), stub=0x808)
        objects = SimpleNamespace(get=lambda unit: None,
                                  fresh=lambda: {'events'} if fresh else set())
        rows = [{'rva': '0x800', 'parent_rva': hex(parent)}]
        with mock.patch.object(generated_code, 'read', return_value=([], [], rows)), \
                mock.patch('homm3.delink.image.Image'), \
                mock.patch('homm3.verify.byte_accounting.verified_eh_groups',
                           return_value=[(group, '?f@@YAXXZ', 'events')]), \
                mock.patch.object(generated_code, 'funclet_group',
                                  return_value=(verdict, 'reason', 0x800)):
            results = generated_code.funclet_verdicts(
                None, None, objects, {}, {0x100: 64, 0x800: size},
                {0x100: 'target', 0x800: 'eh-funclet'}, spans)
        return results[0x800]

    def test_group_end_and_census_parent_must_agree(self):
        self.assertEqual(self.verdict()[0], 'exact')
        self.assertEqual(self.verdict(size=9)[0], 'unclaimed')
        self.assertEqual(self.verdict(parent=0x110)[0], 'unclaimed')

    def test_changed_object_cannot_supply_an_exact_group(self):
        self.assertEqual(self.verdict(fresh=False)[0], 'unavailable')

    def test_library_fold_survives_a_missing_source_witness(self):
        full = [(0x7f0, 0x804), (0x800, 0x808)]
        self.assertEqual(self.verdict(verdict='unavailable', spans=full),
                         ('exact', 0x100, 'library contribution'))
        self.assertEqual(self.verdict(verdict='unavailable', spans=full[:1])[0], 'unavailable')


class InitializerVerdicts(unittest.TestCase):
    def test_library_initializer_needs_one_verified_whole_section(self):
        from dataclasses import replace

        row = Contribution(0x100, 12, 'NAFXCW.LIB', 'app.obj', 1, '_$E2',
                           ownership='whole-section')

        def check(*verdicts, claimed=(), old='unverified'):
            return generated_code.library_initializers(
                verdicts, {0x100: 12}, {0x100: 'init-thunk'}, {0x100: (old, '-', '-')}, claimed)

        self.assertEqual(check(Verdict(row))[0x100],
                         ('exact', 'NAFXCW.LIB:app.obj#1:_$E2', 'library contribution'))
        self.assertFalse(check(Verdict(row), Verdict(row)))
        self.assertFalse(check(Verdict(row, 'unresolved')))
        self.assertFalse(check(Verdict(row), claimed={0x100}))
        self.assertFalse(check(Verdict(row), old='mismatch'))
        for change in (dict(size=11), dict(ownership='-'), dict(kind='alias'),
                       dict(library='zlib'), dict(rva=0x101)):
            with self.subTest(**change):
                self.assertFalse(check(Verdict(replace(row, **change))))

    def test_wrapper_and_child_have_independent_code_extents_and_one_destination(self):
        from homm3.verify.byte_accounting import initializer_ranges

        owner = dict(source='terrain.h', name='mask', size=4)
        root = dict(rva=0x100, size=5, owner=owner, destination=0x400)
        child = dict(root=0x100, rva=0x105, size=39, owner=owner, destination=0x400)
        dynamic = dict(matches=[root], dependencies=[child])
        ranges = initializer_ranges(dynamic)
        self.assertEqual(sorted((r.start, r.end, r.category) for r in ranges), [
            (0x100, 0x105, 'source-initializer-exact'),
            (0x105, 0x12c, 'source-initializer-exact'),
            (0x400, 0x404, 'game')])

        empty = dict(matches=[], dependencies=[])
        parts = dict(dynamic=dynamic, startup=empty, shared=empty, cleanups=empty, thunks=empty)
        sizes = {0x100: 5, 0x105: 39}
        category = dict.fromkeys(sizes, 'init-thunk')
        rows = generated_code.initializer_verdicts(parts, sizes, category)
        self.assertEqual(rows[0x100], ('exact', 'terrain.h:mask', ''))
        self.assertEqual(rows[0x105], rows[0x100])
        sizes[0x105] += 1
        self.assertEqual(generated_code.initializer_verdicts(parts, sizes, category)[0x105][0],
                         'mismatch')

    def test_named_static_and_helper_keep_their_source_ownership(self):
        from homm3.verify.byte_accounting import initializer_ranges
        from homm3.verify.game_bytes import destination_comparisons

        owner = dict(source='terrain.h', name='mask', size=4)
        root = dict(rva=0x100, size=5, owner=owner, destination=0x400, storage_claimed=True)
        child = dict(root=0x100, rva=0x105, size=39, owner=owner, destination=0x400,
                     source_claimed=True)
        dynamic = dict(matches=[root], dependencies=[child])
        self.assertEqual([(r.start, r.end) for r in initializer_ranges(dynamic)],
                         [(0x100, 0x105)])
        self.assertEqual(destination_comparisons(dynamic, None), [])

    def test_sources_and_thunks(self):
        parts = dict(
            dynamic=dict(matches=[dict(rva=0x10, size=8, owner=dict(source='a.cpp', name='g'))]),
            startup=dict(matches=[], dependencies=[dict(rva=0x20, size=4, unit='b')]),
            shared=dict(matches=[dict(rva=0x30, size=6, unit='c', symbol='$E1')],
                        dependencies=[]),
            cleanups=dict(matches=[], dependencies=[]),
            thunks=dict(matches=[dict(rva=0x50, dll='KERNEL32.dll', imported='Sleep')]))
        census = {0x10: 8, 0x20: 4, 0x30: 7, 0x40: 3, 0x50: 6, 0x60: 6}
        category = {0x10: 'init-thunk', 0x20: 'init-thunk', 0x30: 'init-thunk',
                    0x40: 'init-thunk', 0x50: 'import-thunk', 0x60: 'import-thunk'}
        out = generated_code.initializer_verdicts(parts, census, category)
        self.assertEqual({rva: v[0] for rva, v in out.items()},
                         {0x10: 'exact', 0x20: 'exact', 0x30: 'mismatch',
                          0x40: 'unverified', 0x50: 'exact', 0x60: 'unverified'})
        self.assertEqual(out[0x50][1], 'KERNEL32.dll!Sleep')


class ClaimedThunks(unittest.TestCase):
    """The byte map's source owner and the generated census describe one body."""

    def setUp(self):
        self.project = SimpleNamespace(toolchain=Path(self.enterContext(TemporaryDirectory())))
        self.entry = SimpleNamespace(rva=0x100, size=6, name='__h3cg$unit$static_dtor$item',
                                     unit='unit', channel='src_compgen', aliases=[])
        item = SimpleNamespace(name='_item', channel='src', unit='unit', aliases=[],
                               rva=0x300, size=4)
        self.model = SimpleNamespace(functions=[self.entry], data=[item])
        self.category = {0x100: 'init-thunk'}
        self.previous = {0x100: ('unverified', '-', 'no source comparison binds this body')}
        self.name = '_$E12'
        self.object = FakeObj([dict(index=1, name='.text', alignment=16,
                                    characteristics=0x60000020)],
                              [(self.name, 0, 1)], {1: {1: ('_item', DIR32)}})
        self.object.payloads[1] = b'\xa1' + bytes(4) + b'\xc3'
        self.objects = mock.Mock()
        self.objects.get.return_value = (self.object, {self.name: [(0, 1)]}, set(), True)
        self.objects.compgen_symbol.return_value = self.name
        self.objects.fresh.return_value = {'unit'}
        self.memory = bytearray(0x400)
        self.memory[0x100:0x106] = b'\xa1' + struct.pack('<I', BASE + item.rva) + b'\xc3'
        self.pe = FakePE(self.memory)
        self.image = FakeImage([0x101])
        self.image.image_base = BASE
        self.image.pe = self.pe

    def run_check(self):
        with mock.patch('homm3.delink.image.Image', return_value=self.image), \
                mock.patch('homm3.verify.local_cleanups.runtime_names', return_value={}):
            return generated_code.claimed_thunks(
                self.project, self.pe, self.model, self.objects, [], {}, {0x100: 6},
                self.category, self.previous)

    def test_compiler_claim_requires_its_own_named_body(self):
        self.assertEqual(self.run_check()[0x100], ('exact', 'unit:' + self.entry.name, ''))
        self.objects.compgen_symbol.assert_called_once_with('unit', self.entry.name)
        self.objects.compgen_symbol.return_value = None
        self.assertFalse(self.run_check())

    def test_wrong_target_and_unrelocated_byte(self):
        self.memory[0x101] ^= 4
        self.assertFalse(self.run_check())
        self.memory[0x101] ^= 4
        self.memory[0x100] = 0x90
        self.assertFalse(self.run_check())

    def test_unchecked_or_stale_object_cannot_count(self):
        self.objects.fresh.return_value = set()
        self.assertFalse(self.run_check())
        self.objects.get.return_value = None
        self.assertFalse(self.run_check())

    def test_never_replace_a_mismatch_or_a_different_extent(self):
        self.previous[0x100] = ('mismatch', 'source', 'different size')
        self.assertFalse(self.run_check())
        self.previous[0x100] = ('unverified', '-', '-')
        self.entry.size = 7
        self.assertFalse(self.run_check())
        self.objects.get.assert_not_called()

    def import_library(self, *names):
        directory = self.project.toolchain / 'lib'
        directory.mkdir(exist_ok=True)
        archive = bytearray(b'!<arch>\n')
        for name in names:
            strings = name.encode() + b'\0Ticks.dll\0'
            member = struct.pack('<HHHHIIHH', 0, 0xffff, 0, 0x14c,
                                 0, len(strings), 0, 3 << 2) + strings
            archive.extend(b'Ticks.dll/'.ljust(48) + str(len(member)).encode().ljust(10) + b'`\n')
            archive.extend(member + b'\n' * (len(member) % 2))
        (directory / 'TICKS.LIB').write_bytes(archive)

    def test_source_tail_jump_must_name_the_proven_import_slot(self):
        self.entry.name = self.name
        self.entry.channel = 'src'
        self.category[0x100] = 'import-thunk'
        self.object.payloads[1] = b'\xff\x25' + bytes(4)
        self.object._relocations[1] = {2: ('__imp__GetTicks@0', DIR32)}
        self.import_library('_GetTicks@0')
        proof = dict(matches=[dict(rva=0x100, slot=0x220, dll='Ticks.dll',
                                   imported='GetTicks', evidence='pinned-import-library')])
        with mock.patch('homm3.verify.import_thunks.compare', return_value=proof), \
                mock.patch('homm3.verify.library_code.Image') as library:
            slot = library.return_value.import_slot
            slot.return_value = 0x220
            self.assertEqual(self.run_check()[0x100], ('exact', 'unit:' + self.name, ''))
            slot.assert_called_once_with('__imp__GetTicks@0')
            slot.return_value = 0x224
            self.assertFalse(self.run_check())
            slot.return_value = 0x220
            for spelling in ('__imp__GetTicks@4', '__imp_@GetTicks@12', '__imp_GetTicks'):
                with self.subTest(spelling=spelling):
                    self.object._relocations[1][2] = (spelling, DIR32)
                    self.assertFalse(self.run_check())
            self.object._relocations[1][2] = ('__imp__GetTicks@0', DIR32)
            self.import_library('_GetTicks@0', '_GetTicks@4')
            self.assertFalse(self.run_check())
            self.import_library('_GetTicks@0')
            proof['matches'][0]['evidence'] = 'retail-import-directory'
            self.assertFalse(self.run_check())
            proof['matches'][0]['evidence'] = 'pinned-import-library'
            self.object.payloads[1] = b'\xff\x25\x04\x00\x00\x00'
            self.assertFalse(self.run_check())
            self.object.payloads[1] = b'\xff\x25' + bytes(4)
            proof['matches'].clear()
            self.assertFalse(self.run_check())


if __name__ == '__main__':
    unittest.main()

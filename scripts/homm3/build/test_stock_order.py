"""Small COFF and verbose-link controls for the unmodified VC6 link."""
from contextlib import redirect_stderr, redirect_stdout
from hashlib import sha256
from io import StringIO
from pathlib import Path
from tempfile import TemporaryDirectory
from types import SimpleNamespace
import unittest
from unittest.mock import patch

from homm3.build import link, stock_order as order
from homm3.build.icf_order import Survivor
from homm3.build.test_eh_handler_normalization import (
    CODE_COMDAT, FixtureSection, _coff, _section_aux, _symbol)
from homm3.compare.canonicalize import CoffObject
from homm3.core import compile_receipt
from homm3.delink.coffx import Obj
from homm3.verify import icf_survivors as icf


def definition(name, section, size, relocations=0, parent=0):
    aux = _section_aux(size, relocations, parent, 5 if parent else 1)
    return _symbol(name, 0, section, 0, 3, aux)


def object_bytes(child='.debug$F'):
    return _coff((
        FixtureSection('.text', b'\xc3', ()),
        FixtureSection(child, b'\x11\x12', ()),
        FixtureSection('.text', b'\xe8'+bytes(4)+b'\xc3', ((1, 2, 20),)),
        FixtureSection('.text$x', b'\x90\xc3', ())), (
        definition('.text', 1, 1), _symbol('_first', 0, 1, 0x20, 2),
        definition(child, 2, 2, parent=1),
        definition('.text', 3, 6, 1), _symbol('_last', 0, 3, 0x20, 2),
        definition('.text$x', 4, 2, parent=3)))


class InputCopies(unittest.TestCase):
    def setUp(self):
        self.root = Path(self.enterContext(TemporaryDirectory()))
        self.path = self.root / 'one.obj'
        self.path.write_bytes(object_bytes())

    def test_move_preserves_payloads_relocations_and_associative_parents(self):
        original = self.path.read_bytes()
        untouched = self.root / 'two.obj'
        files = order.prepare([self.path, untouched], {'one.obj': [('_first', '_last')]},
                              self.root / 'copies')
        self.assertEqual(files[1], untouched)
        self.assertEqual(self.path.read_bytes(), original)
        result = files[0].read_bytes()
        src, moved = CoffObject(original), CoffObject(result)
        self.assertEqual(len(result), len(original))
        self.assertEqual(result[20 + 4*40:src.symbol_offset], original[20 + 4*40:src.symbol_offset])
        self.assertEqual(Obj(result).typed_relocations(1), {1: ('_first', 20)})
        self.assertEqual([s['assoc'] for s in Obj(result).section_table], [0, 0, 2, 1])
        self.assertEqual([s.name for s in moved.symbols.values()],
                         [s.name for s in src.symbols.values()])
        self.assertEqual([moved.section_bytes(s) for s in moved.sections],
                         [src.section_bytes(src.sections[i]) for i in [2, 0, 1, 3]])

    def test_live_child_or_unknown_anchor_stops_the_move(self):
        with self.assertRaises(ValueError):
            order.prepare([self.path], {'one.obj': [('_first', '_stale')]}, self.root / 'obj')
        self.path.write_bytes(object_bytes('.text$x'))
        with self.assertRaises(ValueError):
            order.prepare([self.path], {'one.obj': [('_first', '_last')]}, self.root / 'obj')

    def test_never_overwrite_an_original_through_a_link(self):
        dest = self.root / 'copies'
        dest.mkdir()
        (dest / self.path.name).symlink_to(self.path)
        with self.assertRaises(ValueError):
            order.prepare([self.path], {'one.obj': [('_first', '_last')]}, dest)
        self.assertEqual(self.path.read_bytes(), object_bytes())

    def test_subgroup_changes_only_the_two_names(self):
        original = self.path.read_bytes()
        coff = CoffObject(original)
        result = order._name_groups(original, {1: '.text$AA'})
        expected = bytearray(original)
        for offset in (coff.sections[0].header_offset, coff.symbols[0].offset):
            expected[offset:offset+8] = b'.text$AA'
        self.assertEqual(result, expected)
        self.assertEqual(Obj(bytes(result)).typed_relocations(3), {1: ('_first', 20)})
        with self.assertRaises(ValueError):
            order._name_groups(original, {4: '.text$AA'})

    def test_initializer_anchor_is_a_real_crt_entry_and_store(self):
        def initializer(opcode=b'\xa3', slot=6, addend=0):
            self.path.write_bytes(_coff((
                FixtureSection('.text', opcode+bytes([addend, 0, 0, 0])+b'\xc3', ((1, 1, 6),)),
                FixtureSection('.rdata', bytes(4), ()),
                FixtureSection('.CRT$XCU', bytes(4), ((0, 0, slot),))), (
                _symbol('_$E4', 0, 1, 0x20, 3), _symbol('_snow', 0, 2, 0, 3))))
            return order._init_symbol(self.path, '_snow')

        self.assertEqual(initializer(), '_$E4')
        for change in (dict(opcode=b'\xa1'), dict(slot=20), dict(addend=4)):
            with self.subTest(**change), self.assertRaises(ValueError):
                initializer(**change)

    def test_only_named_moves_in_a_known_module_are_admitted(self):
        plan = self.root / 'order.tsv'
        header = 'phase\tunit\tsymbol\tafter\n'
        good = 'input\tone\t_first\t_last\n'
        plan.write_text(header + good)
        self.assertEqual(order.read_moves(plan, [self.path])[0], {'one.obj': [('_first', '_last')]})
        for contents in (header, header + good * 2, 'other\nkey\n',
                         header + good.replace('one', 'missing'),
                         header + good.replace('input', 'patch'),
                         header + good.replace('_last', '_first')):
            plan.write_text(contents)
            with self.subTest(contents=contents), self.assertRaises(ValueError):
                order.read_moves(plan, [self.path])


def body(index, name, size=16, storage=icf.EXTERNAL):
    return icf.IcfSection('one.obj', index, size, 0, CODE_COMDAT, 2,
                          symbol=name, storage=storage)


class StockFolds(unittest.TestCase):
    def setUp(self):
        self.items = [body(1, '_first'), body(2, '_middle', 32), body(3, '_last')]
        mod = icf.Module('one.obj', self.items, {s.symbol: s.index for s in self.items})
        members = [(s.symbol, s.module) for s in icf.sort_array(self.items) if s.size == 16]
        self.link = icf.VerboseLink([mod], [(members[0], members[1:])])
        self.winner, self.other = (x[0] for x in members)
        self.row = Survivor(0x401000, 'one.obj', self.other, 16, 0)
        self.symbols = [(0x401000, name, 'one.obj') for name in (self.winner, self.other)]
        self.symbols.append((0x401010, '_middle', 'one.obj'))

    def plan(self, inputs=None, discarded=()):
        with patch.object(icf, '_map_functions', return_value=self.symbols):
            return order._plan(self.link, Path('first.map'), [Path('one.obj')], [self.row],
                               inputs or {}, {}, discarded)

    def test_order_names_the_actual_winner_in_the_requested_slot(self):
        expected = [s.symbol if s.size == 32 else self.winner for s in self.items
                    if s.symbol != self.winner]
        self.assertEqual([s.symbol for s in self.plan()], expected)

    def test_stale_keys_repeated_members_and_marks_are_rejected(self):
        for rows in ([Survivor(0x401000, 'one.obj', self.other, 32, 0)],
                     [self.row, self.row], []):
            with self.subTest(rows=rows), self.assertRaises(ValueError):
                order._folds(self.link, rows)
        self.items[1].lines = 1
        with self.assertRaises(ValueError):
            self.plan()

    def test_a_lost_map_symbol_or_an_input_move_of_live_code_is_an_error(self):
        for name in (self.winner, self.other, '_middle'):
            with self.subTest(name=name), self.assertRaises(ValueError):
                self.plan({'one.obj': [(name, '_x')]})
        self.symbols[-1] = (0x401010, '_wrong', 'one.obj')
        with self.assertRaises(ValueError):
            self.plan()

    def test_dead_body_needs_a_discard_in_the_right_object(self):
        moves = {'one.obj': [('_gone', '_middle')]}
        with TemporaryDirectory() as tmp:
            log = Path(tmp) / 'first.log'
            log.write_text('   Discarded "void __cdecl gone(void)" (_gone) from one.obj\n')
            self.assertEqual(self.plan(moves, order._discarded(log)), self.plan())
            for other in ('Discarded _gone from two.obj', 'Found _gone from one.obj', ''):
                log.write_text(other)
                with self.subTest(other=other), self.assertRaises(ValueError):
                    self.plan(moves, order._discarded(log))

    def test_public_names_and_ordered_static_runs(self):
        def private(i):
            return body(i, '_$E'+str(i), storage=icf.STATIC)

        parts = [body(1, '_start'), private(2), private(4), private(3), body(5, '?foo@@YAXXZ')]
        lines, groups = order._directives(parts)
        self.assertEqual(lines, ['start', '&.text$AA', '&.text$AB', '?foo@@YAXXZ'])
        self.assertEqual(groups, {'one.obj': {2: '.text$AA', 4: '.text$AA', 3: '.text$AB'}})
        with self.assertRaises(ValueError):
            order._directives([parts[0], parts[0]])


class StockChecks(unittest.TestCase):
    def setUp(self):
        self.enterContext(redirect_stderr(StringIO()))
        self.enterContext(redirect_stdout(StringIO()))
        self.root = Path(self.enterContext(TemporaryDirectory()))
        self.out = self.root / 'candidate.exe'

    def test_stock_mode_refuses_other_image_and_competing_orders(self):
        for args in (['--study'], ['--stock-icf'], ['--probe-layout', 'trial'],
                     ['--', '/ORDER:@other'], ['--', '-Out:other.exe'],
                     ['--', '@trial.rsp'], ['--', '/MAP']):
            with self.subTest(args=args), self.assertRaises(SystemExit) as error:
                link.main(['--stock-order', *args])
            self.assertEqual(error.exception.code, 2)
        with patch.dict('os.environ', HOMM3_IMAGE='h3maped'), self.assertRaises(SystemExit):
            link.main(['--stock-order'])

    def test_outputs_must_be_separate_from_inputs(self):
        raw = self.root / 'base'
        retail, linker = self.root / 'game.exe', self.root / 'vc6/bin/link.exe'
        mapfile = self.out.with_suffix('.map')
        link._stock_outputs(self.out, mapfile, raw, linker, retail)
        alias = self.root / 'old.exe'
        alias.symlink_to(retail)
        for path in (retail, linker, linker.with_name('cl.exe'), raw / 'one.exe', alias, mapfile):
            with self.subTest(path=path), self.assertRaises(ValueError):
                link._stock_outputs(path, mapfile, raw, linker, retail)
        with self.assertRaises(ValueError):
            archive = linker.parent.parent / 'lib/libcmt.lib'
            link._stock_outputs(self.out, archive, raw, linker, retail)
        with self.assertRaises(ValueError):
            link._stock_outputs(self.out, mapfile, raw, linker, retail, extra_inputs=[mapfile])
        with self.assertRaises(ValueError):
            link._stock_outputs(self.out, self.out.with_suffix('.link.log'), raw, linker, retail)
        linked = self.root / 'stock-order'
        linked.symlink_to(self.root, target_is_directory=True)
        with self.assertRaises(ValueError):
            link._stock_outputs(linked / self.out.name, mapfile, raw, linker, retail)
        (self.root / 'candidate.order').symlink_to(self.root, target_is_directory=True)
        with self.assertRaises(ValueError):
            link._stock_outputs(self.out, self.out.with_suffix('.map'), raw, linker, retail)

    def test_two_stock_passes_keep_libraries_and_invalidate_failed_output(self):
        from homm3.vc6 import _toolchain
        raw = self.root / 'base'
        linker = self.root / 'link.exe'
        linker.write_bytes(b'original')
        pinned = (sha256(linker.read_bytes()).hexdigest(), linker.stat().st_size)
        mapfile = self.out.with_suffix('.map')
        receipts = {'one': 'current'}
        calls = []

        def invoke(exe, out, linker_map, flags, objects, libraries):
            self.assertEqual(exe, linker)
            self.assertEqual(libraries, ['original.lib'])
            self.assertIn('/VERBOSE', flags)
            calls.append((objects, flags))
            if out == self.out:
                out.write_bytes(b'candidate')
                if outcome != 'missing map':
                    linker_map.write_bytes(b'code')
                if outcome == 'link failure':
                    return 1
            return 0

        def run():
            return link._stock_link(linker, self.out, mapfile, ['/OPT:REF'], ['one.obj'],
                                    ['original.lib'], raw, receipts, self.root / 'folds.tsv')

        self.enterContext(patch.dict(_toolchain.PINNED, {'LINK.EXE': pinned}))
        self.enterContext(patch.object(link, '_invoke', side_effect=invoke))
        self.enterContext(patch.object(link, 'winepath_w', side_effect=str))
        self.enterContext(patch.object(order, 'read_moves', return_value=({}, {})))
        self.enterContext(patch.object(order, 'prepare', return_value=['first.obj']))
        self.enterContext(patch('homm3.build.icf_order.read_table', return_value=[]))
        ordered = (['second.obj'], 'code.order')
        self.enterContext(patch.object(order, 'ordered_inputs', return_value=ordered))
        check = self.enterContext(patch.object(order, 'checked_inputs', return_value=receipts))
        for outcome in ('ok', 'missing map', 'link failure', 'stale input'):
            calls.clear()
            mapfile.unlink(missing_ok=True)
            with self.subTest(outcome=outcome):
                check.return_value = {} if outcome == 'stale input' else receipts
                if outcome in ('missing map', 'stale input'):
                    with self.assertRaises(ValueError):
                        run()
                else:
                    self.assertEqual(run(), int(outcome == 'link failure'))
                self.assertEqual(self.out.exists(), outcome == 'ok')
                self.assertEqual(calls, [
                    (['first.obj'], ['/OPT:REF', '/VERBOSE']),
                    (['second.obj'], ['/OPT:REF', '/VERBOSE', '/ORDER:@"code.order"'])])
        linker.write_bytes(b'modified')
        with self.assertRaisesRegex(ValueError, 'pinned'):
            run()

    def test_only_a_verified_post_link_result_is_published(self):
        from homm3.core import post_link
        pinned = self.root / 'retail.exe'
        pinned.write_bytes(b'ABCD')
        self.out.write_bytes(b'ABXD')
        target = link.shipped(self.out)
        edits = post_link.Edits(spans=[(2, b'C', b'X')])
        with patch('homm3.core.common.resolve_exe', return_value=pinned), \
                patch('homm3.core.post_link.read_edits', return_value=edits):
            self.assertEqual(link.post_link_step(self.out, strict=True), 0)
            self.assertEqual(target.read_bytes(), pinned.read_bytes())
            target.unlink()
            for bad in (b'EBXD', b'ABYD'):
                self.out.write_bytes(bad)
                self.assertEqual(link.post_link_step(self.out, strict=True), 1)
                self.assertFalse(target.exists())
            self.out.write_bytes(b'ABXD')
            target.symlink_to(pinned)
            with self.assertRaises(SystemExit):
                link.post_link_step(self.out, strict=True)
            self.assertEqual(pinned.read_bytes(), b'ABCD')

    def test_exact_check_reads_the_file_and_does_not_change_it(self):
        original = b'original image'
        self.out.write_bytes(original)
        image = (SimpleNamespace(data=b''), None)
        with patch('homm3.core.common.load_image', return_value=image), \
                patch('homm3.core.post_link.read_edits'), \
                patch('homm3.core.post_link.linked_view', return_value=(original, [])):
            self.assertTrue(link._check_stock_image(self.out))
            for bad in (original + b'\0', original[:-1], original[:-1]+b'!'):
                self.out.write_bytes(bad)
                self.assertFalse(link._check_stock_image(self.out))
                self.assertEqual(self.out.read_bytes(), bad)

    def test_object_source_flags_and_compile_clock_must_still_match(self):
        raw = self.root / 'one.obj'
        raw.write_bytes(object_bytes())
        src = self.root / 'one.cpp'
        src.write_text('void f() {}')
        cfg = self.root / 'config/project.toml'
        cfg.parent.mkdir()
        cfg.write_text('')
        unit = dict(unit='one', source='one.cpp', flags='game')
        compiler = self.root / 'vc6/bin/cl.exe'
        compiler.parent.mkdir(parents=True)
        compiler.write_bytes(b'compiler')
        project = SimpleNamespace(root=self.root, includes=[], toolchain=compiler.parent.parent,
                                  manifest={'unit': [unit], 'flags': {'game': ['/O2']}})
        identity = dict(source='fixed.cpp', compiled=100, includes=['SDK'])
        inputs = compile_receipt.snapshot([src, cfg, compiler])
        compile_receipt.publish(raw, inputs, ['/O2'], identity)
        includes = self.enterContext(patch('homm3.core.retail_source.include_spellings',
                                           return_value=[('SDK', self.root)]))
        beside = self.enterContext(patch('homm3.core.retail_source.headers_beside',
                                         return_value=[]))
        with patch('homm3.core.retail_source.presentations',
                   return_value={'one': SimpleNamespace(**identity)}) as presentation:
            self.assertEqual(order.checked_inputs(project, self.root),
                             {'one': compile_receipt.digest(raw)})
            presentation.return_value['one'].compiled += 1
            with self.assertRaises(ValueError):
                order.checked_inputs(project, self.root)
            presentation.return_value['one'].compiled -= 1
            includes.return_value.append(('extra', self.root))
            with self.assertRaises(ValueError):
                order.checked_inputs(project, self.root)
            includes.return_value.pop()
            beside.return_value = [('header.h', 'other.h')]
            with self.assertRaises(ValueError):
                order.checked_inputs(project, self.root)
            beside.return_value = []
            alternate = self.root / 'other/bin/cl.exe'
            alternate.parent.mkdir(parents=True)
            alternate.write_bytes(compiler.read_bytes())
            unit['compiler'] = 'other'
            with patch('homm3.core.cc_wrap.compiler_dir', return_value=alternate.parent.parent), \
                    self.assertRaises(ValueError):
                order.checked_inputs(project, self.root)
            del unit['compiler']
            project.manifest['flags']['game'] = ['/O1']
            with self.assertRaises(ValueError):
                order.checked_inputs(project, self.root)
            project.manifest['flags']['game'] = ['/O2']
            src.write_text('void f(int) {}')
            with self.assertRaises(ValueError):
                order.checked_inputs(project, self.root)


if __name__ == '__main__':
    unittest.main()

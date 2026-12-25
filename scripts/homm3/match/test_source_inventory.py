"""Negative controls for complete, bidirectional source identity coverage."""
from dataclasses import replace
import tempfile
import unittest
from pathlib import Path

from homm3.match.source_inventory import reconcile, validate_dc_roster
from homm3.match.source_ownership import Definition, Origin, original_name_hint, scan_unit
from homm3.match.test_source_ownership import parsing_project


def definition(name='Widget::draw'):
    return Definition('src/widget.cpp', 20, 20, 30, name, 'void ()', 0,
                      True, False, 0x401000, '?draw', argument_types=(), return_type='void')


def origin(name='Widget::Draw'):
    return Origin('widget.cpp', name, 100, 1, 'widget.obj', '0x1000', (), return_type='void')


class SourceInventoryTest(unittest.TestCase):
    def test_module_filter_cannot_hide_global_collection_failure(self):
        from types import SimpleNamespace
        from unittest.mock import patch
        from homm3.match import source_inventory as inventory
        dc = origin()
        symbols = SimpleNamespace(procedures={0x1000:
            SimpleNamespace(name=dc.name, module=dc.module)})
        disposition = {(dc.file, dc.name, str(dc.line)): 'Reviewed removed interface.'}
        with tempfile.TemporaryDirectory() as temp, \
                patch.object(inventory, 'Project'), \
                patch.object(inventory.ownership, 'collect',
                             return_value=([], ['CLANG unrelated TU scan failed'], {})), \
                patch.object(inventory.inputs, 'dreamcast_symbols', return_value=symbols), \
                patch.object(inventory.ownership, 'read_filter',
                             side_effect=[(disposition, []), ({}, []), ({}, []), ({}, []), ({}, []), ({}, [])]):
            result = inventory.audit(Path(temp), modules=['widget'], origins=[dc])
        self.assertEqual(result['unresolved'], 0)
        self.assertEqual(result['violations'], ['CLANG unrelated TU scan failed'])
        self.assertFalse(result['complete'])

    def test_raw_procedures_cannot_disappear_from_generated_roster(self):
        from types import SimpleNamespace
        symbols = SimpleNamespace(procedures={0x1000:
            SimpleNamespace(name='Widget::Draw', module='widget.obj')})
        self.assertEqual(validate_dc_roster([origin()], symbols), [])
        self.assertTrue(validate_dc_roster([], symbols))
        self.assertTrue(validate_dc_roster([origin(), origin()], symbols))
        self.assertTrue(validate_dc_roster([replace(origin(), name='Widget::Erase')], symbols))
        self.assertTrue(validate_dc_roster([replace(origin(), module='other.obj')], symbols))

    def test_deleted_dc_function_is_not_a_clean_empty_inventory(self):
        rows, errors = reconcile([], [origin()], {}, {})
        self.assertEqual(errors, [])
        self.assertEqual(rows[0]['status'], 'missing_source')
        self.assertEqual(rows[0]['dc_name'], 'Widget::Draw')

    def test_valid_name_normalization_matches(self):
        rows, errors = reconcile([definition()], [origin()], {}, {})
        self.assertEqual(errors, [])
        self.assertEqual([r['status'] for r in rows], ['matched'])

    def test_same_named_helpers_are_bound_to_each_source_owner(self):
        first = replace(definition('rgbToHSV'), file='src/bitmap24.cpp', member=False)
        second = replace(first, file='src/palette.cpp')
        first_dc = replace(origin('RGBToHSV'), file='bitmap24.cpp', module='bitmap24.obj')
        second_dc = replace(first_dc, file='palette.cpp', module='palette.obj', offset='0x2000')
        rows, errors = reconcile([first, second], [first_dc, second_dc], {}, {})
        self.assertEqual(errors, [])
        self.assertEqual([(r['dc_file'], r['source_file'], r['status']) for r in rows],
                         [('bitmap24.cpp', 'src/bitmap24.cpp', 'matched'),
                          ('palette.cpp', 'src/palette.cpp', 'matched')])
        rows, errors = reconcile([first], [first_dc, second_dc], {}, {})
        self.assertEqual(errors, [])
        self.assertEqual([r['status'] for r in rows], ['matched', 'missing_source'])
        # A same-file duplicate remains an error even when another TU has
        # an identically named helper; the other owner must not mask it.
        _, errors = reconcile([first, replace(first, offset=40), second],
                              [first_dc, second_dc], {}, {})
        self.assertTrue(any(e.startswith('DUPLICATE ') for e in errors))

    def test_wrong_offset_cannot_rename_a_different_method(self):
        dc = [origin(), replace(origin('Widget::Erase'), offset='0x2000', line=110)]
        rows, errors = reconcile([replace(definition(), dc_offset='0x2000')], dc, {}, {})
        self.assertTrue(any(e.startswith('IDENTITY ') for e in errors))
        self.assertEqual(sum(r['status'] == 'missing_source' for r in rows), 2)
        self.assertTrue(any(r['status'] == 'invalid_source' for r in rows))

    def test_offset_cannot_select_another_same_arity_overload(self):
        d = replace(definition(), dc_offset='0x1000', parameters=1,
                    argument_types=('char *',), signature='void (char *)')
        first = replace(origin(), argument_types=('int',))
        second = replace(first, argument_types=('char *',), offset='0x2000', line=120)
        rows, errors = reconcile([d], [first, second], {}, {})
        self.assertTrue(any('different formal overload' in error for error in errors))
        self.assertFalse(any(row['status'] == 'matched' for row in rows))

    def test_explicit_rename_still_checks_the_actual_original_name(self):
        d = replace(definition('Widget::paint'), original_name='Widget::Draw', dc_offset='0x1000')
        rows, errors = reconcile([d], [origin()], {}, {})
        self.assertEqual(errors, [])
        self.assertEqual(rows[0]['status'], 'matched')
        _, errors = reconcile([replace(d, original_name='Widget::Erase')], [origin()], {}, {})
        self.assertTrue(any(e.startswith('IDENTITY ') for e in errors))

    def test_dc_disposition_needs_an_exact_live_key(self):
        o = origin()
        key = (o.file, o.name, str(o.line))
        rows, errors = reconcile([], [o], {key: 'Removed in Complete; reviewed callers.'}, {})
        self.assertEqual(errors, [])
        self.assertEqual(rows[0]['status'], 'documented_dc_only')
        _, errors = reconcile([], [], {key: 'Old entry'}, {})
        self.assertTrue(any('stale dc_only.tsv' in e for e in errors))

    def test_exempting_both_sides_cannot_hide_a_live_counterpart(self):
        d, o = definition(), origin()
        rows, errors = reconcile([d], [o], {(o.file, o.name, str(o.line)): 'Removed'},
                                 {(d.file, d.name, d.signature): 'Added'})
        self.assertTrue(any('active counterpart' in e for e in errors))

    def test_platform_shim_can_replace_a_same_signature_library_function(self):
        d = definition('libraryCall')
        o = replace(origin('libraryCall'), file='h3/dc_precompiledheaders.cpp')
        rows, errors = reconcile([d], [o], {(o.file, o.name, str(o.line)): 'WinCE shim'},
                                 {(d.file, d.name, d.signature): 'Native Windows implementation'})
        self.assertEqual(errors, [])
        self.assertEqual({r['status'] for r in rows}, {'documented_dc_only', 'documented_win_only'})

    def test_unnamed_namespace_uses_positive_mangled_scope(self):
        d = replace(definition(), mangled='?draw@Widget@?A0x1234@@QAEXXZ', dc_offset='0x1000')
        o = origin("`anonymous namespace'::Widget::Draw")
        rows, errors = reconcile([d], [o], {}, {})
        self.assertEqual(errors, [])
        self.assertEqual(rows[0]['status'], 'matched')
        _, errors = reconcile([replace(d, mangled='?draw@Widget@@QAEXXZ')], [o], {}, {})
        self.assertTrue(any(e.startswith('IDENTITY ') for e in errors))

    def test_unlocated_declaration_cannot_make_an_authored_body_disappear(self):
        d = replace(definition(), file='include/widget.h', inline=True, va=None,
                    class_offset=1, declaration_only_type=0x1234)
        o = replace(origin(), file='', line=0, module='', offset='',
                    declaration_only=True, type_index=0x1234)
        rows, errors = reconcile([d], [o], {}, {})
        self.assertEqual(errors, [])
        self.assertEqual(len(rows), 1)
        self.assertEqual(rows[0]['status'], 'invalid_source')

    def test_windows_only_function_requires_disposition(self):
        d = definition('Widget::newFeature')
        rows, _ = reconcile([d], [], {}, {})
        self.assertEqual(rows[0]['status'], 'missing_dc')
        key = d.file, d.name, d.signature
        rows, errors = reconcile([d], [], {}, {key: 'Complete expansion feature; retail call evidence.'})
        self.assertEqual(errors, [])
        self.assertEqual(rows[0]['status'], 'documented_win_only')
        _, errors = reconcile([], [], {}, {key: 'Stale'})
        self.assertTrue(any('stale win_only.tsv' in e for e in errors))

    def test_sod_or_mac_body_accounts_for_a_function_dreamcast_lacks(self):
        d = definition('Widget::newFeature')
        rows, errors = reconcile([replace(d, od_address=0x6db8bf)], [], {}, {})
        self.assertEqual((errors, rows[0]['status']), ([], 'sod_evidence'))
        rows, errors = reconcile([d], [], {}, {}, sod_pairs={d.mangled})
        self.assertEqual((errors, rows[0]['status']), ([], 'sod_evidence'))
        rows, errors = reconcile([replace(d, mac_offset=0x1000)], [], {}, {})
        self.assertEqual((errors, rows[0]['status']), ([], 'mac_evidence'))
        # A same-named Dreamcast procedure the body fails to pair with stays
        # a source problem: SoD cannot vouch for the wrong interface.
        rows, _ = reconcile([replace(d, name='Widget::draw', od_address=0x6db8bf,
                                     argument_types=('int',), parameters=1,
                                     signature='void (int)')], [origin()], {}, {})
        self.assertIn('invalid_source', {r['status'] for r in rows})

    def test_sod_body_accounts_for_a_member_dreamcast_only_declares(self):
        d = replace(definition(), od_address=0x644720)
        declared = replace(origin(), file='', line=0, module='', offset='',
                           declaration_only=True, type_index=0x1234)
        rows, errors = reconcile([d], [declared], {}, {})
        self.assertEqual((errors, [r['status'] for r in rows]), ([], ['sod_evidence']))
        rows, _ = reconcile([replace(d, od_address=None)], [declared], {}, {})
        self.assertEqual([r['status'] for r in rows], ['invalid_source'])

    def test_dreamcast_order_is_a_lead_not_an_inventory_error(self):
        first = replace(definition('Widget::b'), va=None, inline=True)
        second = replace(definition('Widget::a'), va=None, inline=True, line=30, offset=30)
        origins = [replace(origin('Widget::a'), line=100), replace(origin('Widget::b'), line=200)]
        _, errors = reconcile([first, second], origins, {}, {})
        self.assertFalse([e for e in errors if e.startswith('ORDER ')], errors)

    def test_body_kept_only_by_another_image_is_accounted(self):
        d = replace(definition('TEraseOp::onTerrainTypeChanged'), va=None,
                    va_at=(('h3maped', 0x4b3cd2, 0x63),))
        rows, errors = reconcile([d], [], {}, {})
        self.assertEqual(errors, [])
        self.assertEqual(rows[0]['status'], 'other_image')
        self.assertIn('h3maped', rows[0]['reason'])
        rows, _ = reconcile([replace(d, va=0x401000)], [], {}, {})
        self.assertEqual(rows[0]['status'], 'missing_dc')

    def test_inferred_scalar_writer_uses_windows_disposition_and_exact_live_key(self):
        d = definition('writeValue')
        key = d.file, d.name, d.signature
        evidence = {key: 'Retail caller evidence supports this inferred scalar writer.'}
        rows, errors = reconcile([d], [], {}, evidence)
        self.assertEqual(errors, [])
        self.assertEqual(rows[0]['status'], 'documented_win_only')
        self.assertEqual(rows[0]['reason'], evidence[key])
        rows, errors = reconcile([replace(d, signature='void (int)')], [], {}, evidence)
        self.assertEqual(rows[0]['status'], 'missing_dc')
        self.assertTrue(any('stale win_only.tsv' in e for e in errors))
        _, errors = reconcile([], [], {}, evidence)
        self.assertTrue(any('stale win_only.tsv' in e for e in errors))

    def test_reviewed_inferred_body_stays_visible_without_a_procedure(self):
        d = replace(definition('writeField'), member=False, va=None)
        key = d.file, d.name, d.signature
        reason = 'Reviewed caller-side inline residue; no standalone procedure.'
        rows, errors = reconcile([d], [], {}, {key: reason})
        self.assertEqual(errors, [])
        self.assertEqual(len(rows), 1)
        self.assertEqual(rows[0]['status'], 'documented_win_only')
        self.assertEqual(rows[0]['source_name'], 'writeField')
        self.assertEqual(rows[0]['dc_offset'], '')
        self.assertEqual(rows[0]['reason'], reason)
        rows, errors = reconcile([d], [], {}, {})
        self.assertEqual(rows[0]['status'], 'missing_dc')
        self.assertTrue(errors)

    def test_inferred_disposition_requires_the_exact_owner_and_signature(self):
        d = replace(definition('writeField'), member=False, va=None)
        for file, signature in [('src/other.cpp', d.signature),
                                (d.file, 'void (char)')]:
            with self.subTest(file=file, signature=signature):
                rows, errors = reconcile([d], [], {},
                    {(file, d.name, signature): 'Reviewed other definition.'})
                self.assertEqual(rows[0]['status'], 'missing_dc')
                self.assertTrue(any('stale win_only.tsv' in e for e in errors))

    def test_inferred_disposition_cannot_hide_a_real_procedure_or_deleted_body(self):
        d = definition()
        disposition = {(d.file, d.name, d.signature): 'Former inline-only body.'}
        rows, errors = reconcile([d], [origin()], {}, disposition)
        # A reviewed Windows interface may be separate from its DC namesake,
        # but its disposition cannot discharge the DC source obligation.
        self.assertEqual({r['status'] for r in rows},
                         {'documented_win_only', 'missing_source'})
        rows, errors = reconcile([], [], {}, disposition)
        self.assertEqual(rows, [])
        self.assertTrue(any('stale win_only.tsv' in e for e in errors))

    def test_audit_loads_the_unified_inferred_helper_disposition(self):
        from types import SimpleNamespace
        from unittest.mock import patch
        from homm3.match import source_inventory as inventory
        d = replace(definition('writeField'), member=False, va=None)
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            (root / 'config/source').mkdir(parents=True)
            (root / 'config/source/dc_only.tsv').write_text('file\tfunction\tline\treason\n')
            (root / 'config/source/dc_only_generated.tsv').write_text('file\tfunction\tline\treason\n')
            (root / 'config/source/win_only_modules.tsv').write_text('file\tfunction\tsignature\treason\n')
            (root / 'config/source/owner_placements.tsv').write_text(
                'file\tfunction\tsignature\tdc_file\treason\n')
            (root / 'config/source/order_placements.tsv').write_text(
                'file\tfunction\tsignature\tpreceding_function\tdc_file\treason\n')
            table = root / 'config/source/win_only.tsv'
            table.write_text('file\tfunction\tsignature\treason\n'
                             f'{d.file}\t{d.name}\t{d.signature}\tReviewed inline residue.\n')
            with patch.object(inventory, 'Project'), \
                    patch.object(inventory.ownership, 'collect', return_value=([d], [], {})), \
                    patch.object(inventory.ownership, 'active_stub_definitions', return_value=[]), \
                    patch.object(inventory.inputs, 'dreamcast_symbols',
                                 return_value=SimpleNamespace(procedures={})):
                result = inventory.audit(root, origins=[])
                self.assertTrue(result['complete'], result['violations'])
                self.assertEqual(result['counts'], {'documented_win_only': 1})
                table.unlink()
                result = inventory.audit(root, origins=[])
                self.assertFalse(result['complete'])
                self.assertIn('FILTER missing win_only.tsv', result['violations'])

    def test_repeated_header_emissions_are_all_accounted_for(self):
        d = replace(definition(), file='include/widget.h', inline=True, dc_offset='0x1000')
        o = replace(origin(), file='widget.h')
        repeated = replace(o, module='other.obj', offset='0x2000')
        rows, errors = reconcile([d], [o, repeated], {}, {})
        self.assertEqual(errors, [])
        self.assertEqual([r['status'] for r in rows], ['matched', 'matched'])
        self.assertEqual({r['module'] for r in rows}, {'widget', 'other'})

    def test_same_arity_overloads_keep_distinct_identities(self):
        d = replace(definition(), parameters=1, argument_types=('int',), signature='void (int)')
        o = replace(origin(), argument_types=('int',))
        other = replace(o, line=110, offset='0x2000', argument_types=('char *',))
        rows, errors = reconcile([d], [o, other], {}, {})
        self.assertEqual(errors, [])
        self.assertEqual([r['status'] for r in rows], ['matched', 'missing_source'])

    def test_one_generic_body_covers_its_concrete_emissions(self):
        d = replace(definition('Box::draw'), template=True, dc_offset='0x1000')
        first = replace(origin('Box<int>::Draw'), line=100)
        second = replace(first, name='Box<char>::Draw', module='other.obj', offset='0x2000')
        rows, errors = reconcile([d], [first, second], {}, {})
        self.assertEqual(errors, [])
        self.assertEqual([r['status'] for r in rows], ['matched', 'matched'])

    def test_reviewed_interface_cannot_borrow_another_overload(self):
        d = replace(definition(), parameters=1, signature='void (char *)',
                    argument_types=('char *',), dc_offset='0x1000')
        old = replace(origin(), argument_types=('int', 'int'))
        sibling = replace(origin(), argument_types=('int',), line=120, offset='0x2000')
        rows, errors = reconcile([d], [old, sibling],
            {(old.file, old.name, str(old.line)): 'Old interface changed in Complete'},
            {(d.file, d.name, d.signature): 'Retail uses a char pointer'})
        self.assertEqual(errors, [])
        self.assertEqual({r['status'] for r in rows},
                         {'documented_dc_only', 'documented_win_only', 'missing_source'})

    def test_declared_body_gap_requires_an_explicit_table_disposition(self):
        d = replace(definition(), file='include/widget.h', inline=True, va=None,
                    class_offset=1, declaration_only_type=0x1234)
        o = replace(origin(), file='', line=0, module='', offset='',
                    declaration_only=True, type_index=0x1234)
        rows, errors = reconcile([d], [o], {},
            {(d.file, d.name, d.signature): 'Exact DC declaration; body provenance unknown'})
        self.assertEqual(errors, [])
        self.assertEqual(rows[0]['status'], 'documented_win_only')
        # The table cannot waive the exact declaration proof.
        _, errors = reconcile([replace(d, declaration_only_type=0x9999)], [o], {},
            {(d.file, d.name, d.signature): 'Unproven type'})
        self.assertTrue(any(e.startswith('DECLARATION_ONLY ') for e in errors))

    def test_unemitted_body_review_requires_an_explicit_table_disposition(self):
        d = Definition('src/widget.cpp', 20, 20, 30, 'Widget::create', 'int (const char *)',
                       1, True, False, None, '?create', argument_types=('const char *',),
                       return_type='int', unemitted_body_type=0x1234,
                       unemitted_body_native='loki:0x08196628 create__6WidgetPCc')
        opened = replace(d, line=40, offset=40, end=50, name='Widget::open', va=0x401000,
                         unemitted_body_type=0, unemitted_body_native='')
        declaration = Origin('', 'Widget::create', 0, 1, '', '', ('const char *',),
                             declaration_only=True, type_index=0x1234, return_type='int')
        located = Origin('widget.cpp', 'Widget::open', 30, 1, 'widget.obj', '0x1000',
                         ('const char *',), return_type='int')
        key = (d.file, d.name, d.signature)
        rows, errors = reconcile([d, opened], [declaration, located], {}, {})
        self.assertEqual(errors, [])
        self.assertEqual({r['source_name']: r['status'] for r in rows},
                         {'Widget::create': 'invalid_source', 'Widget::open': 'matched'})
        rows, errors = reconcile([d, opened], [declaration, located], {},
                                 {key: 'Exact DC declaration; body evidenced by Loki'})
        self.assertEqual(errors, [])
        self.assertEqual({r['source_name']: r['status'] for r in rows},
                         {'Widget::create': 'documented_win_only', 'Widget::open': 'matched'})
        # Neither the table nor the annotation stands in for the other's proof.
        bare = replace(d, unemitted_body_type=0, unemitted_body_native='')
        _, errors = reconcile([bare, opened], [declaration, located], {}, {key: 'No procedure'})
        self.assertTrue(any('hides a CodeView counterpart' in e for e in errors))
        _, errors = reconcile([replace(d, unemitted_body_type=0x9999), opened],
                              [declaration, located], {}, {key: 'Unproven type'})
        self.assertTrue(any(e.startswith('UNEMITTED_BODY ') for e in errors))
        _, errors = reconcile([d], [declaration], {}, {key: 'No located class procedure'})
        self.assertTrue(any(e.startswith('UNEMITTED_BODY ') for e in errors))

    def test_class_template_declared_body_gap_instantiates_its_parameters(self):
        disposition = 'Exact DC declaration; body provenance unknown'
        d = replace(definition('Ptr::operator='), file='include/widget.h', inline=True,
                    va=None, class_offset=1, declaration_only_type=0x1234, template=True,
                    template_parameters=('T',), signature='Ptr<T> &(const Ptr<T> &)',
                    parameters=1, argument_types=('const Ptr<T> &',), return_type='Ptr<T> &')
        o = replace(origin('Ptr<Text>::operator='), file='', line=0, module='', offset='',
                    declaration_only=True, type_index=0x1234,
                    argument_types=('const Ptr<Text> &',), return_type='Ptr<Text> &')
        rows, errors = reconcile([d], [o], {}, {(d.file, d.name, d.signature): disposition})
        self.assertEqual(errors, [])
        self.assertEqual(rows[0]['status'], 'documented_win_only')
        release = replace(d, name='Ptr::release', signature='T *() const', parameters=0,
                          argument_types=(), return_type='T *', const=True)
        declared = replace(o, name='Ptr<Text>::release', argument_types=(),
                           return_type='Text *', const=True, parameters=0)
        rows, errors = reconcile([release], [declared], {},
                                 {(release.file, release.name, release.signature): disposition})
        self.assertEqual(errors, [])
        # Another instantiation's types, or a body outside a class template,
        # do not match the declaration.
        for body in (replace(release, return_type='Other *'),
                     replace(release, template=False, template_parameters=())):
            _, errors = reconcile([body], [declared], {},
                                  {(body.file, body.name, body.signature): disposition})
            self.assertTrue(any(e.startswith('DECLARATION_ONLY ') for e in errors))

    def test_compiler_and_library_bodies_do_not_silently_disappear(self):
        rows, errors = reconcile([], [replace(origin(), generated=True),
                                      replace(origin('std::helper'), file='../stlport/helper.h',
                                              offset='0x2000')], {}, {})
        self.assertEqual(errors, [])
        self.assertTrue(all(r['status'] == 'missing_source' for r in rows))

    def test_duplicate_source_bodies_are_not_complete(self):
        d = definition()
        _, errors = reconcile([d, replace(d, line=40, offset=40)], [origin()], {}, {})
        self.assertTrue(any(e.startswith('DUPLICATE ') for e in errors))

    def test_original_name_is_attached_and_scanned(self):
        raw = '// Original: Widget::Draw; widget.cpp:100, dc 0x1000.\nvoid paint() {}\nvoid next() {}\n'
        self.assertEqual(original_name_hint(raw, raw.index('void paint')), 'Widget::Draw')
        self.assertEqual(original_name_hint(raw, raw.index('void next')), '')
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            parsing_project(root)
            (root / 'src').mkdir()
            (root / 'src/widget.cpp').write_text(raw)
            definitions, errors, _ = scan_unit({'source': 'src/widget.cpp'}, root)
            self.assertEqual(errors, [])
            self.assertEqual(definitions[0].original_name, 'Widget::Draw')


if __name__ == '__main__':
    unittest.main()

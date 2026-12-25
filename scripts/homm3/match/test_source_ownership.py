"""Negative controls for definition ownership, order and exact filters."""
import tempfile
import unittest
from pathlib import Path

from homm3.match.source_ownership import Definition, Origin, compare, read_filter, read_dc_filters, read_win_filters


def parsing_project(root):
    config = root / 'config'
    config.mkdir(exist_ok=True)
    manifest = config / 'units.toml'
    if not manifest.exists():
        manifest.write_text('[build]\nincludes=["include"]\nanalysis_profile="test"\n'
                            '[flags]\ntest=["/Gr", "/GX", "/D_WINDOWS"]\n')


def definition(name='Widget::draw', file='include/widget.h', line=20,
               signature='void ()', inline=True):
    return Definition(file, line, line, line + 1, name, signature, 0, True,
                      inline, None, '')


def origin(name='Widget::draw', file='widget.h', line=100):
    return Origin(file, name, line, 1, 'adventure.obj', '0x1000')


class OwnershipTest(unittest.TestCase):
    def test_conditional_parameter_signature_keeps_one_body(self):
        from homm3.match.source_ownership import scan_unit, skip_conditional_signature_tail
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            parsing_project(root)
            (root / 'src').mkdir()
            source = root / 'src/widget.cpp'
            source.write_text(
                'struct Widget { int read(unsigned char value); };\n'
                '#ifdef _MSC_VER\n'
                'int Widget::read(unsigned char value)\n'
                '#else\n'
                'int Widget::read(int value)\n'
                '#endif\n'
                '{ return value; }\n')
            definitions, errors, _ = scan_unit({'source': 'src/widget.cpp'}, root)
            self.assertEqual(errors, [])
            self.assertEqual([(d.name, d.argument_types) for d in definitions],
                             [('Widget::read', ('unsigned char',))])
            self.assertEqual(source.read_text()[definitions[0].end - 1], '}')
        self.assertEqual(skip_conditional_signature_tail('#else\nint x\n', 0), 0)

    def test_fragment_can_retain_original_cpp_owner(self):
        from homm3.match.source_ownership import fragment_owners
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / 'config/source').mkdir(parents=True)
            (root / 'include').mkdir()
            (root / 'src').mkdir()
            (root / 'include/constant.inl').write_text('const int value = 7;\n')
            owner = root / 'src/game.cpp'
            owner.write_text('#include "constant.inl"\n')
            inventory = root / 'config/source/header-fragments.toml'
            inventory.write_text('[[fragments]]\nfragment="include/constant.inl"\n'
                                 'owner="src/game.cpp"\nevidence="original constant"\n')
            with self.assertRaises(ValueError):
                fragment_owners(root)
            owner.write_text('#include "../include/constant.inl"\n')
            self.assertEqual(fragment_owners(root)['include/constant.inl'][0], 'src/game.cpp')
            owner.write_text('#include "../include/constant.inl"\n'
                             '#include "../include/constant.inl"\n')
            with self.assertRaises(ValueError):
                fragment_owners(root)

    def test_fragment_owner_requires_real_include_and_preserves_order_and_duplicates(self):
        from dataclasses import replace
        from homm3.match.source_ownership import fragment_owners, definition_order, scan_unit
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            parsing_project(root)
            (root / 'config/source').mkdir()
            (root / 'include').mkdir()
            owner = root / 'include/widget.h'
            owner.write_text('struct Widget {\nvoid before() {}\n#include "draw.inl"\nvoid after() {}\n};\n')
            (root / 'include/draw.inl').write_text('void draw() {}\n')
            path = root / 'config/source/header-fragments.toml'
            path.write_text('[[fragments]]\nfragment="include/draw.inl"\nowner="include/widget.h"\nevidence="canonical body at original include position"\n')
            defs, errors, _ = scan_unit({'source': 'include/widget.h'}, root)
            self.assertEqual(errors, [])
            defs.sort(key=definition_order)
            self.assertEqual([d.name for d in defs], ['Widget::before', 'Widget::draw', 'Widget::after'])
            draw = defs[1]
            self.assertEqual(draw.file, 'include/draw.inl')
            self.assertEqual(draw.source_owner, 'include/widget.h')
            origins = [origin(name=d.name, line=10 * (i + 1)) for i, d in enumerate(defs)]
            self.assertEqual(compare(defs, origins, {}, {})[0], [])
            self.assertTrue(any(e.startswith('ORDER ') for e in compare(list(reversed(defs)), origins, {}, {})[0]))
            duplicate = replace(draw, file='include/copy.inl')
            self.assertTrue(any(e.startswith('DUPLICATE ') for e in compare([draw, duplicate], origins, {}, {})[0]))
            for bad in (owner.read_text().replace('#include "draw.inl"', ''),
                        owner.read_text().replace('#include "draw.inl"', '/*\n#include "draw.inl"\n*/'),
                        owner.read_text().replace('#include "draw.inl"', '#include "draw.inl"\n#include "draw.inl"')):
                owner.write_text(bad)
                with self.assertRaises(ValueError):
                    fragment_owners(root)

    def test_reviewed_declaration_gap_cannot_hide_other_source_facts(self):
        from dataclasses import replace
        d = replace(definition(), declaration_only_type=0x1234,
                    class_offset=1, return_type='void')
        decl = replace(origin(), file='', line=0, offset='', module='',
                       argument_types=(), declaration_only=True,
                       type_index=0x1234, return_type='void')
        self.assertEqual(compare([d], [decl], {}, {}),
                         ([], {'reviewed_unlocated': 1}))
        # An inline header body behind its class reviews the same gap.
        self.assertEqual(compare([replace(d, class_offset=None)], [decl], {}, {}),
                         ([], {'reviewed_unlocated': 1}))
        for bad in (replace(d, return_type='int'), replace(d, argument_types=('int',)),
                    replace(d, const=True), replace(d, declaration_only_type=0x5678),
                    replace(d, file='src/widget.cpp'),
                    replace(d, class_offset=None, file='src/widget.cpp'),
                    replace(d, inline=False), replace(d, va=0x401000)):
            self.assertTrue(compare([bad], [decl], {}, {})[0], bad)
        self.assertTrue(compare([d], [replace(decl, declaration_only=False)], {}, {})[0])
        self.assertTrue(compare([d], [replace(decl, name='Widget::other')], {}, {})[0])
        # CodeView renders a lowered bool formal as unsigned char; only that
        # direction is accepted, and the return type stays exact.
        flag = replace(d, argument_types=('bool',), parameters=1, signature='void (bool)')
        byte_decl = replace(decl, argument_types=('unsigned char',))
        self.assertEqual(compare([flag], [byte_decl], {}, {})[0], [])
        self.assertTrue(compare([replace(flag, argument_types=('unsigned char',))],
                                [replace(decl, argument_types=('bool',))], {}, {})[0])
        self.assertTrue(compare([replace(flag, argument_types=('int',))], [byte_decl], {}, {})[0])
        self.assertTrue(compare([replace(flag, return_type='bool')],
                                [replace(byte_decl, return_type='unsigned char')], {}, {})[0])
        errors, counts = compare([d, replace(d, offset=100)], [decl], {}, {})
        self.assertTrue(any(e.startswith('DUPLICATE ') for e in errors))
        self.assertEqual(counts['duplicate'], 1)

    def test_declaration_gap_annotation_requires_one_attached_type(self):
        from homm3.match.source_ownership import declaration_only_hint, scan_unit
        good = '// @dc-declaration-only: 0x1234\n'
        self.assertEqual(declaration_only_hint(good, len(good)), (0x1234, False))
        for bad in (good + good, '// @dc-declaration-only: missing\n'):
            self.assertTrue(declaration_only_hint(bad, len(bad))[1])
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            parsing_project(root)
            (root / 'include').mkdir()
            (root / 'include/widget.h').write_text(
                'struct Widget {\n' + good + 'void draw() {}\n};\n')
            definitions, errors, _ = scan_unit({'source': 'include/widget.h'}, root)
            self.assertEqual(errors, [])
            self.assertEqual(definitions[0].declaration_only_type, 0x1234)
            self.assertIsNotNone(definitions[0].class_offset)

    def test_active_stub_gate_uses_active_definitions_and_comment_tokens(self):
        from homm3.match.source_ownership import active_stub_definitions, scan_unit
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            parsing_project(root)
            (root / 'src').mkdir()
            (root / 'include').mkdir()
            (root / 'include/widgets.h').write_text(
                'struct Widget { Widget() {} void pending() { /* @stub */ } };\n')
            (root / 'src/widgets.cpp').write_text(
                '// Unicode evidence: café — source.\n#include "widgets.h"\n'
                '#if 0\nvoid inactive() { /* @stub */ }\n#endif\n'
                'void active() {\n    // @stub\n}\n'
                'const char* literal() { return "// @stub /* @stub */"; }\n'
                'const char* escaped() { return "\\\" // @stub"; }\n'
                "char slash() { return '/'; }\n"
                'void empty() {}\n'
                'void historical() { /* Previously an @stub, now a real empty body. */ }\n')
            definitions, errors, _ = scan_unit({'source': 'src/widgets.cpp'}, root)
            self.assertEqual(errors, [])
            errors = active_stub_definitions(definitions, root)
            self.assertEqual(len(errors), 2, errors)
            self.assertTrue(any('include/widgets.h:1 Widget::pending' in error for error in errors))
            self.assertTrue(any('src/widgets.cpp:6 active' in error for error in errors))
            self.assertTrue(all(error.startswith('ACTIVE-STUB ') for error in errors))

    def test_reviewed_inline_row_recovers_owner_and_keeps_duplicate_checks(self):
        from dataclasses import replace
        from types import SimpleNamespace
        d = replace(definition(), inline_origin=(0x1234, 0x1010))
        declaration = replace(origin(), file='', line=0, offset='', module='',
                              argument_types=(), declaration_only=True, type_index=0x1234)
        caller = replace(origin(name='Window::draw', file='window.cpp'),
                         module='window.obj', argument_types=())
        symbols = SimpleNamespace(
            source_lines={'window.obj': [('E:\\gamedcs\\widget.h', 88, 0x1010),
                                         ('E:\\gamedcs\\widget.h', 89, 0x1020)]},
            procedures={0x1000: SimpleNamespace(size=0x100, module='window.obj')})
        origins = [declaration, caller]
        self.assertEqual(compare([d], origins, {}, {}, symbols=symbols),
                         ([], {'same_file': 1}))
        errors, _ = compare([replace(d, file='include/other.h')], origins, {}, {}, symbols=symbols)
        self.assertTrue(any(e.startswith('OWNER ') for e in errors))
        # Choosing a different statement from one inline body is not a second
        # source definition for that field-list declaration.
        other = replace(d, offset=30, line=30, inline_origin=(0x1234, 0x1020))
        errors, _ = compare([d, other], origins, {}, {}, symbols=symbols)
        self.assertTrue(any('duplicate body' in e for e in errors))
        # A resolved inline row also makes a Windows-only exemption invalid.
        errors, _ = compare([d], origins, {},
                            {(d.file, d.name, d.signature): 'wrong'}, symbols=symbols)
        self.assertTrue(any('hides a CodeView counterpart' in e for e in errors))

    def test_inline_origin_cannot_borrow_another_method_or_a_procedure_boundary(self):
        from dataclasses import replace
        from types import SimpleNamespace
        from homm3.match.source_ownership import inline_origins
        d = replace(definition(), inline_origin=(0x1234, 0x1010))
        decl = replace(origin(), file='', line=0, offset='', module='',
                       argument_types=(), declaration_only=True, type_index=0x1234)
        caller = replace(origin(name='Window::draw', file='window.cpp'),
                         module='window.obj', argument_types=())
        symbols = SimpleNamespace(
            source_lines={'window.obj': [('E:\\gamedcs\\widget.h', 88, 0x1010)]},
            procedures={0x1000: SimpleNamespace(size=0x100, module='window.obj')})
        for bad in (replace(decl, name='Widget::erase'), replace(decl, generated=True),
                    replace(decl, type_index=0x5678), replace(decl, declaration_only=False)):
            self.assertTrue(inline_origins([d], [bad, caller], symbols)[1])
        for bad in (replace(d, inline=False), replace(d, member=False),
                    replace(d, inline_origin=(0x1234, 0x1000)),
                    replace(d, inline_origin=(0x1234, 0x2000))):
            self.assertTrue(inline_origins([bad], [decl, caller], symbols)[1])
        # A caller's own line is not positive foreign-header attribution.
        symbols.source_lines['window.obj'] = [('window.cpp', 88, 0x1010)]
        self.assertTrue(inline_origins([d], [decl, caller], symbols)[1])
        symbols.source_lines['window.obj'] = [('widget.h', 88, 0x1010),
                                              ('other.h', 99, 0x1010)]
        self.assertTrue(inline_origins([d], [decl, caller], symbols)[1])

    def test_inline_origin_hint_is_attached_and_unambiguous(self):
        from homm3.match.source_ownership import inline_origin_hint
        raw = '// @dc-inline-origin: 0x1234 0x1010\nvoid draw() {}\n'
        self.assertEqual(inline_origin_hint(raw, raw.index('void')), ((0x1234, 0x1010), False))
        raw += 'void next() {}\n'
        self.assertEqual(inline_origin_hint(raw, raw.index('void next')), ((), False))
        for comments in ('// @dc-inline-origin: 0x1234\n',
                         '// @dc-inline-origin: 0x1234 0x1010\n' * 2):
            raw = comments + 'void draw() {}\n'
            self.assertTrue(inline_origin_hint(raw, raw.index('void'))[1])

    def test_scanned_inline_origin_and_return_survive_inventory_roundtrip(self):
        from dataclasses import asdict
        import json
        from homm3.match.source_ownership import scan_unit
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            parsing_project(root)
            (root / 'include').mkdir()
            (root / 'src').mkdir()
            (root / 'include/widget.h').write_text(
                'class Widget { public:\n'
                '// @dc-inline-origin: 0x1234 0x1010\n'
                'unsigned char draw() { return 1; }\n'
                '};\n')
            (root / 'src/test.cpp').write_text('#include <widget.h>\n')
            definitions, errors, _ = scan_unit({'source': 'src/test.cpp'}, root)
            self.assertEqual(errors, [])
            self.assertEqual(len(definitions), 1)
            scanned = definitions[0]
            restored = Definition(**json.loads(json.dumps(asdict(scanned))))
            self.assertEqual(tuple(restored.inline_origin), (0x1234, 0x1010))
            self.assertEqual(restored.return_type, 'unsigned char')
            self.assertTrue(restored.inline)

    def test_changed_return_requires_review_and_known_declaration_return(self):
        from dataclasses import replace
        d = replace(definition(signature='unsigned char ()'), return_type='unsigned char')
        decl = replace(origin(), file='', line=0, offset='', module='', argument_types=(),
                       declaration_only=True, type_index=0x1234, return_type='void')
        key = (d.file, d.name, d.signature)
        self.assertTrue(any(e.startswith('UNLOCATED ') for e in compare([d], [decl], {}, {})[0]))
        self.assertEqual(compare([d], [decl], {}, {key: 'Reviewed new result contract'}),
                         ([], {'win_only': 1}))
        for bad in (replace(decl, return_type='unsigned char'), replace(decl, return_type=''),
                    replace(decl, declaration_only=False)):
            self.assertTrue(any('hides a CodeView counterpart' in e for e in
                                compare([d], [bad], {}, {key: 'wrong'})[0]))
        self.assertTrue(any('hides a CodeView counterpart' in e for e in
                            compare([replace(d, return_type='')], [decl], {}, {key: 'wrong'})[0]))

    def test_variadic_formals_preserve_ellipsis_owner_and_duplicate_checks(self):
        from dataclasses import replace
        d = replace(definition(name='formatString', file='src/misc.cpp', inline=False),
                    member=False, parameters=1, argument_types=('const char *',),
                    signature='string (const char *, ...)', variadic=True)
        o = replace(origin(name='formatString', file='misc.cpp'),
                    argument_types=('const char *', '...'))
        self.assertEqual(compare([d], [o], {}, {})[0], [])
        for bad in (replace(d, variadic=False), replace(d, parameters=2)):
            self.assertTrue(compare([bad], [o], {}, {})[0][0].startswith('SIGNATURE '))
        fixed_origin = replace(o, argument_types=('const char *',))
        self.assertTrue(compare([d], [fixed_origin], {}, {})[0][0].startswith('SIGNATURE '))
        wrong_owner = replace(d, file='src/other.cpp')
        self.assertTrue(compare([wrong_owner], [o], {}, {})[0][0].startswith('OWNER '))
        duplicate = replace(d, line=30, offset=30)
        self.assertTrue(any(e.startswith('DUPLICATE ') for e in
                            compare([d, duplicate], [o], {}, {})[0]))
        key = (d.file, d.name, d.signature)
        self.assertTrue(any('hides a CodeView counterpart' in e for e in
                            compare([d], [o], {}, {key: 'Incorrect exemption'})[0]))

    def test_codeview_varargs_marker_is_read_in_procedures_and_declarations(self):
        from types import SimpleNamespace
        from unittest import mock
        from homm3.match.source_ownership import read_dc
        class Types:
            records = {1: {}}
            def get(self, index):
                return {
                    0: dict(kind='primitive'),
                    1: dict(kind='class', name='Logger', fields=10),
                    20: dict(kind='function', arguments=30),
                    30: dict(types=[40, 0]),
                }[index]
            def fields(self, index):
                return [dict(kind='method', name='write', type=20, attributes=0)]
            def declaration(self, index):
                self_type = {40: 'const char *'}
                return self_type[index]  # T_NOTYPE must not become a fixed parameter.
        proc = SimpleNamespace(type_index=20, name='Logger::write')
        symbols = SimpleNamespace(procedures={0x1000: proc})
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            parsing_project(root)
            rows = [dict(offset='0x1000', file='logger.cpp', name='Logger::write',
                         line='50', params='1', module='logger.obj')]
            with mock.patch('homm3.core.inputs.dreamcast_symbols', return_value=symbols), \
                 mock.patch('homm3.core.nb11_types.Types.from_symbols', return_value=Types()), \
                 mock.patch('homm3.analysis.dc_extract.corpus_rows', return_value=(rows, [])):
                procedures = read_dc(root, include_declarations=True)
                self.assertEqual(len(procedures), 1)
                self.assertEqual(procedures[0].argument_types, ('const char *', '...'))
                rows.clear()
                declarations = read_dc(root, include_declarations=True)
                self.assertEqual(len(declarations), 1)
                self.assertTrue(declarations[0].declaration_only)
                self.assertEqual(declarations[0].argument_types, procedures[0].argument_types)

    def test_normalized_operation_keeps_owner_signature_and_duplicate_checks(self):
        from dataclasses import replace
        d = definition(name='Widget::getValue')
        o = replace(origin(name='Widget::Get_Value'), argument_types=())
        self.assertEqual(compare([d], [o], {}, {})[0], [])
        wrong_owner = replace(d, file='include/other.h')
        self.assertTrue(compare([wrong_owner], [o], {}, {})[0][0].startswith('OWNER '))
        wrong_signature = replace(d, parameters=1, argument_types=('int',))
        self.assertTrue(compare([wrong_signature], [o], {}, {})[0][0].startswith('SIGNATURE '))
        duplicate = replace(d, line=30, offset=30, name='Widget::get_value')
        self.assertTrue(any(e.startswith('DUPLICATE ') for e in compare([d, duplicate], [o], {}, {})[0]))
        distinct_type = replace(d, name='widget::getValue')
        self.assertTrue(compare([distinct_type], [o], {}, {})[0][0].startswith('WIN_ONLY '))

    def test_reviewed_owner_placement_requires_exact_live_dc_file(self):
        from dataclasses import replace
        d = replace(definition(), file='include/shared.h')
        o = origin(file='widget.cpp')
        key = (d.file, d.name, d.signature, o.file)
        matched = []
        errors, counts = compare([d], [o], {}, {}, owner_placements={key: 'Mac and retail evidence'},
                                 matched_out=matched)
        self.assertEqual(errors, [])
        self.assertEqual(counts['reviewed_owner_placement'], 1)
        self.assertEqual(len(matched), 1)
        wrong = (*key[:3], 'other.cpp')
        errors, _ = compare([d], [o], {}, {}, owner_placements={wrong: 'wrong origin'})
        self.assertTrue(any(e.startswith('OWNER ') for e in errors))
        self.assertTrue(any(e.startswith('FILTER stale owner_placements.tsv') for e in errors))

    def test_reviewed_order_placement_is_exact_and_stale_checked(self):
        from dataclasses import replace
        first = definition(name='first', line=10)
        second = definition(name='second', line=20)
        first_dc = origin(name='first', line=200)
        second_dc = replace(origin(name='second', line=100), offset='0x2000')
        key = (second.file, second.name, second.signature, first.name, second_dc.file)
        errors, counts = compare([first, second], [first_dc, second_dc], {}, {},
                                 order_placements={key: 'Reviewed Mac source order'})
        self.assertEqual(errors, [])
        self.assertEqual(counts['reviewed_order_placement'], 1)
        wrong = (*key[:3], 'other', key[4])
        errors, _ = compare([first, second], [first_dc, second_dc], {}, {},
                            order_placements={wrong: 'Wrong preceding helper'})
        self.assertTrue(any(e.startswith('ORDER ') for e in errors))
        self.assertTrue(any(e.startswith('FILTER stale order_placements.tsv') for e in errors))

    def test_normalized_name_collision_requires_source_identity(self):
        d = definition(name='Widget::getValue')
        errors, _ = compare([d], [origin(name='Widget::GetValue'),
                                   origin(name='Widget::get_value', line=200)], {}, {})
        self.assertTrue(any(e.startswith('AMBIGUOUS ') for e in errors))

    def test_source_location_accepts_comma_without_crossing_a_body(self):
        from homm3.match.source_ownership import origin_hint
        for suffix in (', dc 0xa8b74. PC adds the version.', '. PC adds the version.', ''):
            raw = '// E:\\gamedcs\\game.cpp:3266' + suffix + '\nvoid load() {}\n'
            self.assertEqual(origin_hint(raw, raw.index('load()')),
                             ('game.cpp', 3266, '0xa8b74' if 'dc ' in suffix else ''))
            raw += '\nvoid next() {}\n'
            self.assertEqual(origin_hint(raw, raw.index('next()')), ('', 0, ''))
        malformed = '// E:\\gamedcs\\game.cpp:3266abc\nvoid load() {}\n'
        self.assertEqual(origin_hint(malformed, malformed.index('load()')), ('', 0, ''))

    def test_private_class_copies_are_distinct_only_in_their_dc_modules(self):
        from unittest import mock
        from homm3.cleanliness.board import _dc_local_classes
        name = "`anonymous namespace'::StringOwner::get"
        dc = [origin(name=name, file=f) for f in ('hero.cpp', 'spell.cpp')]
        sources = [(Path(f), 'namespace { class StringOwner {}; }')
                   for f in ('hero.cpp', 'spell.cpp', 'other.cpp', 'owner.h')]
        with mock.patch('homm3.match.source_ownership.read_dc', return_value=dc):
            allowed = _dc_local_classes(sources)
        self.assertEqual(allowed[Path('hero.cpp')], {'StringOwner'})
        self.assertEqual(allowed[Path('spell.cpp')], {'StringOwner'})
        self.assertEqual(allowed[Path('other.cpp')], set())
        self.assertNotIn(Path('owner.h'), allowed)

    def test_private_class_evidence_does_not_admit_wrong_scope_or_duplicate(self):
        from unittest import mock
        from homm3.cleanliness.board import _dc_local_classes
        dc = [origin(name="`anonymous namespace'::StringOwner::get", file='hero.cpp')]
        cases = [
            'class StringOwner {};',
            'namespace unrelated { class StringOwner {}; }',
            'namespace {} class StringOwner {};',
            'namespace { namespace unrelated { class StringOwner {}; } }',
            'namespace { void f() { class StringOwner {}; } }',
            'namespace { class StringOwner {}; class StringOwner {}; }',
        ]
        for code in cases:
            with self.subTest(code=code), mock.patch(
                    'homm3.match.source_ownership.read_dc', return_value=dc):
                self.assertEqual(_dc_local_classes([(Path('hero.cpp'), code)]),
                                 {Path('hero.cpp'): frozenset()})

    def test_unemitted_copy_constructor_does_not_borrow_pointer_constructor_line(self):
        from dataclasses import replace
        pointer = replace(definition(name='SmartPtr::SmartPtr<T>', file='include/smartptr.h'),
                          parameters=1, argument_types=('T *',), signature='void (T *)')
        copy = replace(pointer, line=30, offset=30,
                       argument_types=('const SmartPtr<T> &',),
                       signature='void (const SmartPtr<T> &)')
        proc = replace(origin(name='SmartPtr<char>::SmartPtr<char>', file='smartptr.h'),
                       argument_types=('char *',))
        declaration = replace(proc, file='', line=0, offset='', module='',
                              argument_types=('const SmartPtr<char> &',),
                              declaration_only=True, type_index=0x1234)
        errors, counts = compare([pointer, copy], [proc, declaration], {}, {})
        self.assertEqual(counts, {'same_file': 1, 'unlocated': 1})
        self.assertEqual(len(errors), 1)
        self.assertTrue(errors[0].startswith('UNLOCATED include/smartptr.h:30 '))
        self.assertIn('type 0x1234', errors[0])
        # Keeping the missing copy body distinct must not permit two bodies
        # for the pointer constructor that really does have a source line.
        duplicate = replace(pointer, line=40, offset=40)
        errors, _ = compare([pointer, copy, duplicate], [proc, declaration], {}, {})
        self.assertTrue(any(e.startswith('DUPLICATE ') for e in errors))

    def test_declaration_only_counterpart_cannot_be_filtered_as_windows_only(self):
        from dataclasses import replace
        d = definition()
        declaration = replace(origin(), file='', line=0, offset='',
                              argument_types=(), declaration_only=True, type_index=0x1234)
        key = (d.file, d.name, d.signature)
        errors, _ = compare([d], [declaration], {}, {key: 'No emitted procedure'})
        self.assertTrue(any('hides a CodeView counterpart' in e for e in errors))
        # The file/line DC filter cannot manufacture a source identity for a
        # field-list declaration, either.
        errors, _ = compare([d], [declaration],
                            {('', declaration.name, '0'): 'No emitted procedure'}, {})
        self.assertTrue(any('stale dc_only' in e for e in errors))

    def test_field_list_declarations_preserve_overloads_without_inventing_lines(self):
        from dataclasses import replace
        from homm3.match.source_ownership import declaration_origins
        class Types:
            records = {1: {}, 2: {}}
            def get(self, index):
                return {
                    0: dict(kind='primitive'),
                    1: dict(kind='class', name='SmartPtr<char>', fields=10),
                    2: dict(kind='class', name='SmartPtr<char>', forward=True),
                    20: dict(entries=[dict(type=30, attributes=3),
                                     dict(type=31, attributes=3)]),
                    30: dict(kind='function', arguments=40),
                    31: dict(kind='function', arguments=41),
                    32: dict(kind='function', arguments=42),
                    40: dict(types=[50]), 41: dict(types=[51]), 42: dict(types=[]),
                }[index]
            def fields(self, index):
                return [dict(kind='overloads', name='SmartPtr<char>', type=20),
                        dict(kind='method', name='~SmartPtr<char>', type=32, attributes=0x103)]
            def declaration(self, index):
                return {50: 'char *', 51: 'const SmartPtr<char> &'}[index]
        proc = replace(origin(name='SmartPtr<char>::SmartPtr<char>', file='smartptr.h'),
                       argument_types=('char *',))
        missing = declaration_origins(Types(), [proc])
        self.assertEqual(len(missing), 2)
        copy, destructor = missing
        self.assertEqual(copy.argument_types, ('const SmartPtr<char> &',))
        self.assertFalse(copy.generated)
        self.assertTrue(destructor.generated)
        self.assertTrue(all(o.declaration_only and not o.file and not o.line
                            and not o.offset for o in missing))
        # A second emission or type-record spelling cannot create a missing
        # definition when the same formal identity already has a procedure.
        copy_proc = replace(copy, file='smartptr.h', line=90, offset='0x2000',
                            declaration_only=False)
        self.assertEqual(len(declaration_origins(Types(), [proc, copy_proc])), 1)

    def test_adapter_cannot_borrow_the_canonical_helpers_dc_identity(self):
        from dataclasses import replace
        a = replace(definition(name='helper', file='src/widget.cpp'),
                    parameters=1, argument_types=('unsigned long',), signature='int (unsigned long)')
        b = replace(a, line=30, offset=30, argument_types=('int',), signature='int (int)')
        o = replace(origin(name='helper', file='widget.cpp'), argument_types=('unsigned long',))
        errors, counts = compare([a, b], [o], {}, {})
        self.assertEqual(counts['duplicate'], 1)
        self.assertTrue(any(e.startswith('DUPLICATE ') for e in errors))
        # An explicit source bridge establishes identity; it cannot waive a
        # second physical definition of that same function.
        errors, _ = compare([a, replace(b, dc_offset=o.offset)], [o], {}, {})
        self.assertTrue(any(e.startswith('DUPLICATE ') for e in errors))

    def test_real_overloads_on_the_same_dc_line_remain_distinct(self):
        from dataclasses import replace
        a = replace(definition(name='helper', file='src/widget.cpp'),
                    parameters=1, argument_types=('unsigned long',), signature='int (unsigned long)')
        b = replace(a, line=30, offset=30, argument_types=('int',), signature='int (int)')
        o = replace(origin(name='helper', file='widget.cpp'), argument_types=('unsigned long',))
        other = replace(o, offset='0x2000', argument_types=('int',))
        self.assertEqual(compare([a, b], [o, other], {}, {})[0], [])

    def test_repeated_dc_emissions_do_not_authorize_duplicate_bodies(self):
        from dataclasses import replace
        a = definition()
        b = replace(a, line=30, offset=30)
        o = origin()
        repeated = replace(o, module='second.obj', offset='0x2000')
        self.assertEqual(compare([a], [o, repeated], {}, {})[0], [])
        errors, _ = compare([a, b], [o, repeated], {}, {})
        self.assertTrue(any(e.startswith('DUPLICATE ') for e in errors))

    def test_source_identity_survives_naming_prose_cleanup_without_waiving_owner(self):
        from dataclasses import replace
        from homm3.match.source_ownership import origin_hint
        raw = '// E:\\gamedcs\\Widget.h:100, dc 0x1000\nvoid draw() {}\n'
        hint = origin_hint(raw, raw.index('draw()'))
        self.assertEqual(hint, ('widget.h', 100, '0x1000'))
        legacy = '// Original: Widget::Draw; Widget.h:100, dc 0x1000.\nvoid draw() {}\n'
        self.assertEqual(origin_hint(legacy, legacy.index('draw()')), hint)
        d = replace(definition(file='src/wrong.cpp'), origin_file=hint[0],
                    origin_line=hint[1], dc_offset=hint[2])
        errors, _ = compare([d], [origin(name='Widget::Draw')], {}, {})
        self.assertTrue(any(e.startswith('OWNER ') for e in errors))
        raw += 'void next() {}\n'
        self.assertEqual(origin_hint(raw, raw.index('next()')), ('', 0, ''))

    def test_original_hint_reaches_across_every_claim_macro(self):
        from homm3.match.source_ownership import original_name_hint
        raw = ('// Original: Window::SleepAllWidgets.\n'
               'DC_ADDRESS(0x000370, 0x3e)\nOD_ADDRESS(0x41af00, 0x4e)\n'
               'DC_LOC(52, 5)\nvoid Window::sleepWidgets(bool) {}\n')
        self.assertEqual(original_name_hint(raw, raw.index('void Window')),
                         'Window::SleepAllWidgets')

    def test_generated_member_is_not_a_written_source_owner(self):
        from dataclasses import replace
        d = definition(name='Widget::~Widget')
        o = replace(origin(name=d.name, file='caller.cpp'), generated=True)
        errors, counts = compare([d], [o], {}, {})
        self.assertEqual(counts, {'generated': 1})
        self.assertTrue(errors[0].startswith('GENERATED '))
        key = (d.file, d.name, d.signature)
        self.assertEqual(compare([d], [o], {}, {key: 'Reviewed new Windows destructor'})[0], [])

    def test_generated_type_metadata_keeps_names_and_overloads_distinct(self):
        from homm3.match.source_ownership import generated_members
        class Types:
            records = {1: {}, 2: {}}
            def get(self, index):
                return {
                    1: dict(kind='class', name='Widget', fields=10),
                    2: dict(kind='class', name='Widget', forward=True),
                    20: dict(entries=[dict(type=30, attributes=0x103),
                                     dict(type=31, attributes=3)]),
                }[index]
            def fields(self, index):
                return [dict(kind='method', name='~Widget', type=40, attributes=0x103),
                        dict(kind='method', name='clear', type=40, attributes=3),
                        dict(kind='overloads', name='Widget', type=20)]
        self.assertEqual(generated_members(Types()),
                         {('Widget::~Widget', 40), ('Widget::Widget', 30)})

    def test_header_origin_is_not_compiland_ownership(self):
        errors, _ = compare([definition()], [origin()], {}, {})
        self.assertEqual(errors, [])

    def test_inline_without_va_is_still_checked(self):
        errors, _ = compare([definition(file='src/adventure.cpp')], [origin()], {}, {})
        self.assertTrue(any(e.startswith('OWNER ') for e in errors))

    def test_dc_line_order_is_independent_of_retail_addresses(self):
        definitions = [definition(name='Widget::b', line=20),
                       definition(name='Widget::a', line=30)]
        origins = [origin(name='Widget::a', line=100), origin(name='Widget::b', line=200)]
        errors, _ = compare(definitions, origins, {}, {})
        self.assertTrue(any(e.startswith('ORDER ') for e in errors))

    def test_retail_emission_run_decides_header_order_over_dc_lines(self):
        from dataclasses import replace
        a = replace(definition(name='Widget::a', line=10), va=0x401010)
        b = replace(definition(name='Widget::b', line=20), va=0x401020)
        caller = replace(definition(name='caller', file='src/widget.cpp', inline=False), va=0x401000)
        origins = [origin(name=a.name, line=200), origin(name=b.name, line=100),
                   origin(name=caller.name, file='widget.cpp')]
        # Dreamcast has b first; retail emits a, b behind one source function,
        # so Dreamcast's lines do not decide this pair.
        self.assertEqual(compare([caller, a, b], origins, {}, {})[0], [])
        # Nor does the run's address order: b may be needed by a, which emits
        # it behind a whatever their definition order (homm3 order check
        # models that with the reference graph).
        errors, _ = compare([caller, b, a], origins, {}, {})
        self.assertEqual([e for e in errors if e.startswith('ORDER ')], [])

    def test_retail_order_of_bodies_dreamcast_does_not_place_is_not_checked_here(self):
        from dataclasses import replace
        a = replace(definition(name='Widget::a', line=10), va=0x401010)
        b = replace(definition(name='Widget::b', line=20), va=0x401020)
        errors, counts = compare([b, a], [], {}, {})
        self.assertEqual(counts.get('order', 0), 0)
        key = (a.file, a.name, a.signature, b.name, 'widget.h')
        errors, counts = compare([b, a], [], {}, {}, order_placements={key: 'needed by b'})
        self.assertTrue(any(e.startswith('FILTER stale order_placements.tsv') for e in errors))

    def test_separate_emission_runs_fall_back_to_dc_lines(self):
        from dataclasses import replace
        a = replace(definition(name='Widget::a', line=10), va=0x401010)
        b = replace(definition(name='Widget::b', line=20), va=0x401030)
        origins = [origin(name=a.name, line=200), origin(name=b.name, line=100)]
        # Another retail function between the two bodies: two runs, and
        # Dreamcast's lines decide.
        for functions in ([0x401010, 0x401020, 0x401030], None):
            separator = [] if functions else [replace(
                definition(name='caller', file='src/widget.cpp', inline=False), va=0x401020)]
            errors, _ = compare([a, b, *separator], origins, {}, {}, retail_functions=functions)
            self.assertTrue(any(e.startswith('ORDER include/widget.h:20 Widget::b (DC 100)')
                                for e in errors), errors)
        errors, _ = compare([a, b], origins, {}, {}, retail_functions=[0x401010, 0x401030])
        self.assertFalse([e for e in errors if e.startswith('ORDER ')])

    def test_retail_emission_runs(self):
        from dataclasses import replace
        from homm3.match.source_ownership import retail_emission_runs
        header = [replace(definition(name=f'h{i}'), va=va)
                  for i, va in enumerate((0x10, 0x20, 0x40, 0x60))]
        explicit = replace(definition(name='helper', file='src/a.cpp'), va=0x70)
        ordinary = replace(definition(name='f', file='src/a.cpp', inline=False), va=0x50)
        template = replace(definition(name='t'), va=0x80, additional_instances=((0x90, 'x', 'y'),))
        runs = retail_emission_runs([*header, explicit, ordinary, template], [0x30])
        self.assertEqual(runs, {0x10: 1, 0x20: 1, 0x40: 2, 0x60: 3, 0x70: 3})

    def test_ordinary_cpp_claims_use_retail_order_without_waiving_ownership(self):
        from dataclasses import replace
        a = replace(definition(name='Widget::a', file='src/widget.cpp', inline=False), va=0x401000)
        b = replace(definition(name='Widget::b', file='src/widget.cpp', line=30, inline=False), va=0x402000)
        origins = [origin(name=a.name, file='widget.cpp', line=200),
                   origin(name=b.name, file='widget.cpp', line=100)]
        self.assertEqual(compare([a, b], origins, {}, {})[0], [])
        errors, _ = compare([replace(a, file='src/wrong.cpp'), b], origins, {}, {})
        self.assertTrue(any(e.startswith('OWNER ') for e in errors))

    def test_ordinary_claim_does_not_advance_inline_source_order(self):
        from dataclasses import replace
        a = definition(name='Widget::a', file='src/widget.cpp', line=10)
        b = replace(definition(name='Widget::b', file=a.file, line=20, inline=False), va=0x401000)
        c = replace(definition(name='Widget::c', file=a.file, line=30), va=0x409000)
        origins = [origin(name=a.name, file='widget.cpp', line=100),
                   origin(name=b.name, file='widget.cpp', line=300),
                   origin(name=c.name, file='widget.cpp', line=200)]
        self.assertEqual(compare([a, b, c], origins, {}, {})[0], [])
        errors, _ = compare([c, b, a], origins, {}, {})
        self.assertTrue(any(e.startswith('ORDER ') for e in errors))

    def test_unclaimed_ordinary_helpers_still_follow_source_order(self):
        a = definition(name='Widget::a', file='src/widget.cpp', inline=False)
        b = definition(name='Widget::b', file=a.file, line=30, inline=False)
        origins = [origin(name=a.name, file='widget.cpp', line=200),
                   origin(name=b.name, file='widget.cpp', line=100)]
        self.assertTrue(any(e.startswith('ORDER ') for e in compare([a, b], origins, {}, {})[0]))

    def test_win_filter_cannot_hide_misplaced_dc_function(self):
        d = definition(file='include/other.h')
        key = (d.file, d.name, d.signature)
        errors, _ = compare([d], [origin()], {}, {key: 'not a legitimate exclusion'})
        self.assertTrue(any('hides a CodeView counterpart' in e for e in errors))

    def test_unlisted_windows_definition_fails(self):
        errors, _ = compare([definition()], [], {}, {})
        self.assertTrue(any(e.startswith('WIN_ONLY ') for e in errors))

    def test_sod_or_mac_body_is_evidence_for_a_definition_dreamcast_lacks(self):
        from dataclasses import replace
        d = replace(definition(name='mapVersionClass', file='src/widget.cpp', inline=False),
                    mangled='?mapVersionClass@@YIHH@Z')
        # An OD_ADDRESS claim, a paired row of the SoD ledger (global or
        # file-local) and a MAC_ADDRESS claim each prove the body was written.
        for case, pairs in ((replace(d, od_address=0x67a060), None),
                            (d, {'?mapVersionClass@@YIHH@Z'}),
                            (d, {('?mapVersionClass@@YIHH@Z', 'widget')}),
                            (replace(d, mac_offset=0x1b9020), None)):
            errors, counts = compare([case], [], {}, {}, sod_pairs=pairs)
            self.assertEqual(errors, [], case)
            self.assertEqual(counts.get('sod_only', 0) + counts.get('mac_only', 0), 1)
        # A file-local pair of another unit, or no evidence at all, still fails.
        for pairs in ({('?mapVersionClass@@YIHH@Z', 'other')}, None):
            errors, _ = compare([d], [], {}, {}, sod_pairs=pairs)
            self.assertTrue(any(e.startswith('WIN_ONLY ') for e in errors))
        # SoD evidence cannot hide a Dreamcast counterpart in another file.
        errors, _ = compare([replace(d, name='Widget::draw', od_address=0x67a060)],
                            [origin(file='other.cpp')], {}, {})
        self.assertTrue(any(e.startswith('OWNER ') for e in errors))

    def test_sod_ledger_pairs_read_paired_and_ambiguous_rows(self):
        from homm3.match.source_ownership import read_sod_pairs
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / 'config').mkdir()
            (root / 'config/od_baseline.tsv').write_text(
                '# unit\tfn\tcur\tmax\thist\tod_va\tstate\tsrc_hash\n'
                'ui\t?a@@YIXXZ\t100\t100\t100\t0x1\tpaired\t-\n'
                'ui\t?b@@YIXXZ@ui\t100\t100\t100\t0x2\tambiguous\t-\n'
                'ui\t?c@@YIXXZ\t-\t0\t0\t-\tunpaired\t-\n')
            self.assertEqual(read_sod_pairs(root), {'?a@@YIXXZ', ('?b@@YIXXZ', 'ui')})

    def test_dc_order_findings_are_leads_not_violations(self):
        from homm3.match.source_ownership import split_order_leads, write_order_leads
        findings = ['ORDER src/Game/mapcell.cpp:3371 NewfullMap::readSeerData (DC 2124) '
                    'follows NewfullMap::loadMonsterData (DC 2768)',
                    'WIN_ONLY src/a.cpp:1 f [void ()]: no Dreamcast, SoD or Mac counterpart',
                    "FILTER stale order_placements.tsv entry ('a', 'b')"]
        violations, leads = split_order_leads(findings)
        self.assertEqual(leads, findings[:1])
        self.assertEqual(violations, findings[1:])
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / 'leads.tsv'
            write_order_leads(leads, path)
            self.assertEqual(path.read_text().splitlines()[1].split('\t'),
                             ['src/Game/mapcell.cpp', '3371', 'NewfullMap::readSeerData', '2124',
                              'NewfullMap::loadMonsterData', '2768'])

    def test_dc_loc_note_names_a_file_only_when_it_is_one(self):
        from homm3.match.source_ownership import origin_hint
        stub = 'DC_ADDRESS(0x0d9f94, 0x4)\nDC_LOC(33, 1)  // DC stub\nint f() { return 0; }\n'
        self.assertEqual(origin_hint(stub, stub.index('int f'), 'include/Game/resrce.h')[:2],
                         ('resrce.h', 33))
        named = 'DC_LOC(70, 1)  // terrain.h, DC stub\nint g() { return 0; }\n'
        self.assertEqual(origin_hint(named, named.index('int g'), 'include/Game/x.h')[:2],
                         ('terrain.h', 70))

    def test_od_address_hint_reads_the_claim_block(self):
        from homm3.match.source_ownership import od_address_hint
        raw = ('// note\nVA(0x401000, 0x10)\nOD_ADDRESS(0x41af00, 0x4e)\n'
               'DC_LOC(52, 5)\nvoid f() {}\nvoid g() {}\n')
        self.assertEqual(od_address_hint(raw, raw.index('void f')), 0x41af00)
        self.assertIsNone(od_address_hint(raw, raw.index('void g')))

    def test_scan_reads_the_od_address_below_a_va(self):
        # The extent of a claimed definition begins at its VA, above the
        # OD_ADDRESS line; reading the claims from there missed every one.
        from homm3.match.source_ownership import scan_unit
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            parsing_project(root)
            (root / 'src').mkdir()
            (root / 'src/widget.cpp').write_text(
                '#define VA(addr, size) __attribute__((annotate("va:" #addr " size:" #size)))\n'
                '#define OD_ADDRESS(addr, size)\n'
                'VA(0x401000, 0x10)\nOD_ADDRESS(0x41af00, 0x4e)\nvoid f() {}\n'
                'OD_ADDRESS(0x41b000, 0x20)\nvoid g() {}\n'
                'VA(0x401020, 0x10)\nvoid h() {}\n')
            definitions, errors, _ = scan_unit({'source': 'src/widget.cpp'}, root)
            self.assertEqual(errors, [])
            self.assertEqual({d.name: d.od_address for d in definitions},
                             {'f': 0x41af00, 'g': 0x41b000, 'h': None})

    def test_dreamcast_calls_this_names_the_older_spelling(self):
        from homm3.match.source_ownership import original_name_hint
        for line, name in (('// Evidence: Dreamcast calls this Widget::Draw.', 'Widget::Draw'),
                           ('// Dreamcast calls this Key::operator<. More prose.', 'Key::operator<'),
                           ('// Dreamcast calls this once per frame.', ''),
                           ('// The game calls this Widget::Draw.', '')):
            raw = f'// note\n//\n{line}\nVA(0x401000, 0x10)\nvoid f() {{}}\n'
            self.assertEqual(original_name_hint(raw, raw.index('void f')), name, line)

    def test_sod_body_locates_a_member_dreamcast_only_declares(self):
        from dataclasses import replace
        d = definition()
        declared = replace(origin(), file='', line=0, offset='',
                           declaration_only=True, type_index=0x1234)
        errors, _ = compare([d], [declared], {}, {})
        self.assertTrue(any(e.startswith('UNLOCATED ') for e in errors))
        errors, counts = compare([replace(d, od_address=0x644720)], [declared], {}, {})
        self.assertEqual((errors, counts), ([], {'sod_only': 1}))

    def test_body_claimed_only_for_another_image_is_not_an_unclaimed_game_function(self):
        from dataclasses import replace
        d = replace(definition(name='TEraseOp::TEraseOp', file='src/widget.cpp', inline=False),
                    va_at=(('h3maped', 0x4b3d3c, 0x5b),))
        errors, counts = compare([d], [], {}, {})
        self.assertEqual(errors, [])
        self.assertEqual(counts['other_image'], 1)
        # A game claim keeps the ordinary disposition requirement.
        errors, _ = compare([replace(d, va=0x401000)], [], {}, {})
        self.assertTrue(any(e.startswith('WIN_ONLY ') for e in errors))
        # Another image's address cannot hide a live CodeView counterpart.
        errors, _ = compare([replace(d, name='Widget::draw')], [origin(file='widget.cpp')], {}, {})
        self.assertFalse(any(e.startswith('WIN_ONLY ') for e in errors))
        self.assertEqual(compare([replace(d, name='Widget::draw')],
                                 [origin(file='widget.cpp')], {}, {})[1].get('other_image', 0), 0)

    def test_va_at_annotation_is_scanned_and_survives_roundtrip(self):
        from dataclasses import asdict
        import json
        from homm3.match.source_ownership import scan_unit
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            parsing_project(root)
            (root / 'include').mkdir()
            (root / 'src').mkdir()
            (root / 'include/va.h').write_text(
                '#define VA_AT(image, addr, size) '
                '__attribute__((annotate("va_at:" #image " " #addr " size:" #size)))\n')
            (root / 'config/project.toml').write_text('[inputs.h3maped]\nimage = true\n')
            (root / 'src/test.cpp').write_text(
                '#include <va.h>\n'
                'VA_AT(h3maped, 0x004b3d3c, 0x5b)\n'
                'void erase() {}\n'
                'VA_AT(game, 0x00401000, 0x10)\n'
                'void wrong() {}\n'
                'VA_AT(h3mapd, 0x00401000, 0x10)\n'
                'void misspelt() {}\n')
            definitions, errors, _ = scan_unit({'source': 'src/test.cpp'}, root)
            by_name = {d.name: d for d in definitions}
            restored = Definition(**json.loads(json.dumps(asdict(by_name['erase']))))
            self.assertEqual([tuple(t) for t in restored.va_at], [('h3maped', 0x4b3d3c, 0x5b)])
            self.assertIsNone(restored.va)
            self.assertTrue(any(e.startswith('VA_AT src/test.cpp:5') for e in errors), errors)
            self.assertTrue(any(e.startswith('VA_AT src/test.cpp:7') and "'h3mapd'" in e
                                for e in errors), errors)
            self.assertEqual(by_name['misspelt'].va_at, ())

    def test_filter_is_exact_and_stale_entries_fail(self):
        d = definition()
        key = (d.file, d.name, d.signature)
        self.assertEqual(compare([d], [], {}, {key: 'Complete-added method'})[0], [])
        errors, _ = compare([definition(signature='int ()')], [], {},
                            {key: 'Complete-added method'})
        self.assertTrue(any(e.startswith('WIN_ONLY ') for e in errors))
        self.assertTrue(any('stale win_only' in e for e in errors))

    def test_filters_require_reasons_and_reject_duplicates(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / 'dc_only.tsv'
            path.write_text('file\tfunction\tline\treason\n'
                            'port.cpp\tport_init\t10\tWinCE-only initialization\n'
                            'port.cpp\tport_init\t10\t\n')
            _, errors = read_filter(path, ('file', 'function', 'line'))
            self.assertTrue(errors)


class TreeFileTest(unittest.TestCase):
    """Dreamcast's source directory is flat: a game file is its file name
    whichever project folder holds it."""

    def test_a_game_file_is_its_name_in_any_folder(self):
        from homm3.match.source_ownership import tree_file
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / 'config').mkdir()
            (root / 'config/project.toml').write_text(
                '[inputs.retail]\npath = "x"\n'
                '[inputs.h3maped]\nimage = true\npath = "y"\nsources = "Editor"\n'
                'shared = ["include/Editor/rmg.h"]\n')
            for path, name in (('src/hero.cpp', 'hero.cpp'),
                               ('src/Game/Hero.cpp', 'hero.cpp'),
                               ('include/ResourceManager/CSprite.h', 'csprite.h'),
                               ('vendor/victor-4.11/victor.cpp', 'victor.cpp'),
                               # the editor's project, the game's claims
                               ('include/Editor/rmg.h', 'rmg.h'),
                               # the editor's own: no Dreamcast file has a directory
                               ('include/Editor/Hero.h', 'editor/hero.h'),
                               ('src/Editor/Hero.cpp', 'editor/hero.cpp')):
                self.assertEqual(tree_file(path, root), name, path)


class SplitDcFiltersTest(unittest.TestCase):
    def test_union_preserves_reasons_and_checks_generated_entries(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / 'config/source').mkdir(parents=True)
            header = 'file\tfunction\tline\treason\n'
            (root / 'config/source/dc_only.tsv').write_text(
                header + 'port.cpp\tport_init\t10\tPlatform operation\n')
            generated = root / 'config/source/dc_only_generated.tsv'
            generated.write_text(header + 'library.h\tallocate\t20\tLibrary emission\n')
            rows, errors = read_dc_filters(root)
            self.assertEqual(errors, [])
            self.assertEqual(rows, {('port.cpp', 'port_init', '10'): 'Platform operation',
                                    ('library.h', 'allocate', '20'): 'Library emission'})
            errors, _ = compare([], [], rows, {})
            self.assertTrue(any('allocate' in error and 'stale' in error for error in errors))
            generated.write_text(header + 'library.h\tallocate\t20\t\n')
            self.assertTrue(read_dc_filters(root)[1])

    def test_cross_file_duplicates_and_missing_list_fail(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / 'config/source').mkdir(parents=True)
            content = 'file\tfunction\tline\treason\nport.cpp\tport_init\t10\tReason\n'
            (root / 'config/source/dc_only.tsv').write_text(content)
            self.assertTrue(any('missing dc_only_generated.tsv' in e
                                for e in read_dc_filters(root)[1]))
            (root / 'config/source/dc_only_generated.tsv').write_text(content)
            errors = read_dc_filters(root)[1]
            self.assertTrue(any('duplicate exclusion' in e and 'dc_only_generated.tsv' in e
                                for e in errors))


    def test_windows_lists_preserve_signatures_and_reject_overlap(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / 'config/source').mkdir(parents=True)
            header = 'file\tfunction\tsignature\treason\n'
            primary = root / 'config/source/win_only.tsv'
            modules = root / 'config/source/win_only_modules.tsv'
            primary.write_text(header + 'src/game.cpp\tload\tint ()\tChanged interface\n')
            self.assertTrue(any('missing win_only_modules.tsv' in e
                                for e in read_win_filters(root)[1]))
            modules.write_text(header + 'src/rmg.cpp\tgenerate\tvoid ()\tWindows module\n')
            rows, errors = read_win_filters(root)
            self.assertEqual(errors, [])
            self.assertEqual(rows, {('src/game.cpp', 'load', 'int ()'): 'Changed interface',
                                    ('src/rmg.cpp', 'generate', 'void ()'): 'Windows module'})
            modules.write_text(primary.read_text())
            self.assertTrue(any('duplicate exclusion' in e and 'win_only_modules.tsv' in e
                                for e in read_win_filters(root)[1]))


class DefinitionScannerTest(unittest.TestCase):
    def scan_instance_fixture(self, body, extra=''):
        from homm3.match.source_ownership import scan_unit
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            parsing_project(root)
            (root / 'src').mkdir()
            (root / 'include').mkdir()
            (root / 'include/instance.h').write_text(
                '#define VA(a,b) __attribute__((annotate("va:" #a " size:" #b)))\n'
                + body)
            (root / 'src/instance.cpp').write_text('#include "instance.h"\n' + extra)
            return scan_unit({'source': 'src/instance.cpp'}, root)

    def test_template_instance_selects_concrete_member_without_copied_body(self):
        definitions, errors, _ = self.scan_instance_fixture(
            'template<int N> struct Bits {\n'
            ' // VA instance: Bits<144>::operator*\n'
            ' VA(0x00401000, 3) int operator*() const { return N; }\n'
            '};\n')
        self.assertEqual(errors, [])
        self.assertEqual(len(definitions), 1)
        body = definitions[0]
        self.assertEqual(body.instance, 'Bits<144>::operator*')
        self.assertEqual(body.mangled, '??D?$Bits@$0JA@@@QBEHXZ')
        self.assertEqual(body.file, 'include/instance.h')
        self.assertEqual(body.va, 0x401000)

    def test_out_of_class_template_body_keeps_its_instance_selector(self):
        definitions, errors, _ = self.scan_instance_fixture(
            'template<int N> struct Bits { int operator*() const; };\n'
            'template<int N>\n'
            '// VA instance: Bits<144>::operator*\n'
            'VA(0x00401000, 3) int Bits<N>::operator*() const { return N; }\n')
        self.assertEqual(errors, [])
        self.assertEqual(len(definitions), 1)
        self.assertEqual(definitions[0].mangled, '??D?$Bits@$0JA@@@QBEHXZ')

    def test_multiple_instances_keep_one_body_and_distinct_claim_identities(self):
        from homm3.match.source_ownership import claim_definitions, claim_identity
        from types import SimpleNamespace
        from dataclasses import asdict
        import json
        definitions, errors, _ = self.scan_instance_fixture(
            'template<int N> struct Bits { int operator*() const; };\n'
            'template<int N>\n'
            '// VA instance: Bits<144>::operator*\n'
            'VA(0x00401000, 3)\n'
            '// VA instance: Bits<145>::operator*\n'
            'VA(0x00402000, 4)\n'
            'int Bits<N>::operator*() const { return N; }\n')
        self.assertEqual(errors, [])
        self.assertEqual(len(definitions), 1)
        # JSON caches preserve every instance while ownership counts one body.
        body = Definition(**json.loads(json.dumps(asdict(definitions[0]))))
        claimed = list(claim_definitions([body]))
        self.assertEqual([d.va for d in claimed], [0x401000, 0x402000])
        self.assertEqual([d.mangled for d in claimed],
                         ['??D?$Bits@$0JA@@@QBEHXZ', '??D?$Bits@$0JB@@@QBEHXZ'])
        self.assertEqual(len({(d.file, d.offset, d.end) for d in claimed}), 1)
        claims = [SimpleNamespace(kind='func', rva=d.va - 0x400000, name=d.mangled)
                  for d in claimed]
        self.assertEqual(claim_identity([body], claims), [])
        self.assertTrue(any('0x402000' in e for e in claim_identity([body], claims[:1])))

    def test_secondary_instance_must_name_the_same_physical_body(self):
        _, errors, _ = self.scan_instance_fixture(
            'template<int N> struct Bits {\n'
            ' // VA instance: Bits<144>::get\n'
            ' VA(0x00401000, 3)\n'
            ' // VA instance: Bits<145>::other\n'
            ' VA(0x00402000, 3)\n'
            ' int get() const { return N; } int other() const { return 0; }\n'
            '};\n')
        self.assertTrue(any('does not name the annotated definition' in e for e in errors), errors)

    def test_instance_pairs_cannot_be_duplicated_or_grouped_ambiguously(self):
        for second_va, second_selector, grouped in (
                ('0x00401000', 'Bits<145>::get', False),
                ('0x00402000', 'Bits<144>::get', False),
                ('0x00402000', 'Bits<145>::get', True)):
            with self.subTest(va=second_va, selector=second_selector, grouped=grouped):
                first = '// VA instance: Bits<144>::get\n'
                second = f'// VA instance: {second_selector}\n'
                annotations = ('VA(0x00401000, 3)\n', f'VA({second_va}, 3)\n')
                prefix = (first + second + ''.join(annotations) if grouped else
                          first + annotations[0] + second + annotations[1])
                _, errors, _ = self.scan_instance_fixture(
                    'template<int N> struct Bits {\n' + prefix +
                    'int get() const { return N; } };\n')
                self.assertTrue(any(e.startswith('INSTANCE ') for e in errors), errors)

    def test_template_destructor_instance_uses_ordinary_destructor_name(self):
        definitions, errors, _ = self.scan_instance_fixture(
            'template<class T> struct Owner {\n'
            ' // VA instance: Owner<int>::~Owner\n'
            ' VA(0x00401000, 3) ~Owner() {}\n'
            '};\n')
        self.assertEqual(errors, [])
        self.assertEqual(len(definitions), 1)
        self.assertEqual(definitions[0].mangled, '??1?$Owner@H@@QAE@XZ')

    def test_nested_selector_type_is_left_to_the_tu_that_declares_it(self):
        # Array.h's TArray<TTown::TBuildingState, 41> beside TArray<int, 15>:
        # a TU without Town.h, or with a file-local Town of its own, resolves
        # only the int instance; the TU with it resolves the private nested
        # one, and collect's merge holds both.
        from homm3.match.source_ownership import (
            instance_identities, merge_instance_identities)
        header = ('template<class T> struct Owner {\n'
                  ' // VA instance: Owner<int>::~Owner\n'
                  ' VA(0x00401000, 3)\n'
                  ' // VA instance: Owner<Town::Building>::~Owner\n'
                  ' VA(0x00402000, 3)\n'
                  ' ~Owner() {}\n'
                  '};\n')
        for extra in ('', 'namespace { class Town {}; }\n'):
            with self.subTest(extra=extra):
                elsewhere, errors, _ = self.scan_instance_fixture(header, extra)
                self.assertEqual(errors, [])
                self.assertEqual([m for _va, _s, m in instance_identities(elsewhere[0])],
                                 ['??1?$Owner@H@@QAE@XZ', ''])
        town, errors, _ = self.scan_instance_fixture(
            header, 'class Town { struct Building {}; Owner<Building> m_owner; };\n')
        self.assertEqual(errors, [])
        merged = merge_instance_identities(town[0], elsewhere[0])
        self.assertEqual([m for _va, _s, m in instance_identities(merged)],
                         ['??1?$Owner@H@@QAE@XZ',
                          '??1?$Owner@UBuilding@Town@@@@QAE@XZ'])

    def test_destructor_instance_ignores_member_pointer_template_arguments(self):
        definitions, errors, _ = self.scan_instance_fixture(
            'struct Dc { virtual int set(int); };\n'
            'template<class T, T (Dc::*pfn)(T)> struct Keep {\n'
            ' // VA instance: Keep<int, &Dc::set>::~Keep\n'
            ' VA(0x00401000, 3) ~Keep() {}\n'
            '};\n')
        self.assertEqual(errors, [])
        self.assertEqual(len(definitions), 1)
        self.assertEqual(definitions[0].mangled, '??1?$Keep@H$1??_9@$BA@AE@@QAE@XZ')

    def test_template_instance_cannot_borrow_another_physical_definition(self):
        for selector, extra in (
                ('Bits<144>::other', ''),
                ('Bits<144>::get', 'template<> int Bits<144>::get() const { return 8; }\n')):
            with self.subTest(selector=selector, specialized=bool(extra)):
                definitions, errors, _ = self.scan_instance_fixture(
                    'template<int N> struct Bits {\n'
                    f' // VA instance: {selector}\n'
                    # Both members share a line: token identity, not merely
                    # line identity, has to distinguish them.
                    ' VA(0x00401000, 3) int get() const { return N; } int other() const { return 0; }\n'
                    '};\n', extra)
                self.assertTrue(any('does not name the annotated definition' in e for e in errors), errors)

    def test_template_instance_requires_one_selector_one_va_and_valid_member(self):
        for hints, annotation in (
                ('// VA instance: Bits<144>::get\n', ''),
                ('// VA instance: Bits<144>::get\n// VA instance: Bits<129>::get\n', 'VA(0x00401000, 3)'),
                ('// VA instance: Bits<144>::missing\n', 'VA(0x00401000, 3)'),
                ('// VA instance: \n', 'VA(0x00401000, 3)')):
            with self.subTest(hints=hints, annotation=annotation):
                _, errors, _ = self.scan_instance_fixture(
                    'template<int N> struct Bits {\n' + hints +
                    annotation + ' int get() const { return N; }\n};\n')
                self.assertTrue(any(e.startswith('INSTANCE ') for e in errors), errors)

    def test_vc6_only_definitions_cannot_hide_from_inventory(self):
        from homm3.match.source_ownership import scan_unit
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            parsing_project(root)
            (root / 'src').mkdir()
            (root / 'include').mkdir()
            # Use the real annotation boundary: selecting the VC6 source
            # branch must not erase VA metadata or enable editor bodies.
            actual_root = Path(__file__).resolve().parents[3]
            (root / 'include/va.h').write_text(
                next((actual_root / 'include').rglob('va.h')).read_text())
            (root / 'include/value.h').write_text(
                '#include "va.h"\n'
                '#if defined(_MSC_VER) && !defined(__clang__)\n'
                'struct Value { VA(0x00401000, 3) int get() { return 1; } };\n'
                '#else\n'
                'struct Value { int editorOnly() { return 2; } };\n'
                '#endif\n')
            (root / 'src/value.cpp').write_text(
                '#include "value.h"\n'
                '#if _MSC_VER == 1200 && !defined(__clang__)\n'
                'VA(0x00402000, 3) int retained() { return 1; }\n'
                '#else\n'
                'int editorOnly() { return 2; }\n'
                '#endif\n'
                '#if 0\nint inactive() { return 0; }\n#endif\n')
            definitions, errors, _ = scan_unit({'source': 'src/value.cpp'}, root)
            self.assertEqual(errors, [])
            bodies = {d.name: d for d in definitions}
            self.assertEqual(set(bodies), {'Value::get', 'retained'})
            self.assertEqual(bodies['Value::get'].file, 'include/value.h')
            self.assertEqual(bodies['Value::get'].va, 0x401000)
            self.assertTrue(bodies['Value::get'].inline)
            self.assertEqual(bodies['retained'].va, 0x402000)
            self.assertFalse(bodies['retained'].inline)

    def test_variadic_ast_flag_does_not_count_callback_ellipsis(self):
        from homm3.match.source_ownership import scan_unit
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            parsing_project(root)
            (root / 'src').mkdir()
            (root / 'include').mkdir()
            (root / 'src/format.cpp').write_text(
                'int format(const char* pattern, ...) { return 0; }\n'
                'void callback(void (*fn)(const char*, ...)) {}\n'
                'struct Logger { void write(const char* pattern, ...) {} };\n')
            definitions, errors, _ = scan_unit({'source': 'src/format.cpp'}, root)
            self.assertEqual(errors, [])
            bodies = {d.name: d for d in definitions}
            self.assertTrue(bodies['format'].variadic)
            self.assertTrue(bodies['Logger::write'].variadic)
            self.assertFalse(bodies['callback'].variadic)
            self.assertTrue(all(d.parameters == 1 for d in definitions))

    def test_conversion_operators_preserve_member_constness(self):
        from dataclasses import replace
        from homm3.match.source_ownership import scan_unit
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            parsing_project(root)
            (root / 'src').mkdir()
            (root / 'include').mkdir()
            (root / 'src/value.cpp').write_text(
                'struct Value { operator bool() const { return true; } '
                'operator int() { return 1; } };\n')
            definitions, errors, _ = scan_unit({'source': 'src/value.cpp'}, root)
            self.assertEqual(errors, [])
            bodies = {d.name: d for d in definitions}
            boolean = bodies['Value::operator bool']
            self.assertTrue(boolean.const)
            self.assertFalse(bodies['Value::operator int'].const)
            dc = replace(origin(name=boolean.name, file='value.cpp'),
                         argument_types=(), const=True)
            self.assertEqual(compare([boolean], [dc], {}, {})[0], [])
            errors, _ = compare([replace(boolean, const=False)], [dc], {}, {})
            self.assertTrue(any(e.startswith('SIGNATURE ') for e in errors))

    def test_macro_annotated_inline_and_union_bodies_use_ast_flags(self):
        from homm3.match.source_ownership import scan_unit
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            parsing_project(root)
            (root / 'src').mkdir()
            (root / 'include').mkdir()
            (root / 'include/va.h').write_text(
                '#define VA(a,b) __attribute__((annotate("va:" #a " size:" #b)))\n')
            (root / 'src/inline.cpp').write_text(
                '#include "va.h"\n'
                'struct Widget { int get() const; };\n'
                'VA(0x00401000, 3) inline int Widget::get() const { return 1; }\n'
                'union Value { int n; VA(0x00402000, 3) int get() { return n; } };\n'
                '__forceinline int forced() { return 1; }\n'
                'int ordinary() { return 1; }\n')
            definitions, errors, _ = scan_unit({'source': 'src/inline.cpp'}, root)
            self.assertEqual(errors, [])
            bodies = {d.name: d for d in definitions}
            self.assertTrue(all(bodies[n].inline for n in
                                ('Widget::get', 'Value::get', 'forced')))
            self.assertIsNotNone(bodies['Value::get'].class_offset)
            self.assertFalse(bodies['ordinary'].inline)

    def test_active_header_bodies_constructors_and_unannotated_templates(self):
        from homm3.match.source_ownership import scan_unit
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            parsing_project(root)
            (root / 'src').mkdir()
            (root / 'include').mkdir()
            (root / 'include/widgets.h').write_text(
                '#define VA(a,b) __attribute__((annotate("va:" #a " size:" #b)))\n'
                'struct Widget { int value; Widget(int x) : value(x) {}\n'
                'VA(0x00401000, 3) int get() const { return value; }\n'
                'void declaration(); };\n'
                'template<class T> inline T helper(T x) { return x; }\n')
            (root / 'src/widgets.cpp').write_text(
                '// Unicode evidence comment: café — source.\n#include "widgets.h"\n'
                '#if 0\nvoid inactive() {}\n#endif\n'
                'void Widget::declaration() { legacy_body_name_not_parsed; }\n')
            definitions, errors, _ = scan_unit({'source': 'src/widgets.cpp'}, root)
            self.assertEqual(errors, [])
            self.assertEqual({d.name for d in definitions},
                             {'Widget::Widget', 'Widget::get', 'Widget::declaration', 'helper'})
            getter = next(d for d in definitions if d.name == 'Widget::get')
            self.assertEqual(getter.file, 'include/widgets.h')
            self.assertEqual(getter.va, 0x401000)
            self.assertTrue(getter.inline)
            method = next(d for d in definitions if d.name == 'Widget::declaration')
            raw = (root / method.file).read_text()
            self.assertEqual(raw[method.offset:method.end],
                             'void Widget::declaration() { legacy_body_name_not_parsed; }')

    def test_header_va_order_is_not_retail_emission_order(self):
        from homm3.match.verify_va_claims import check
        claims = [(1, 'VA', 0x402000, 8), (2, 'VA', 0x401000, 8)]
        functions = {0x1000: 8, 0x2000: 8}
        self.assertEqual(check({'include/a.h': claims}, functions, {}), [])
        self.assertTrue(any(v[0] == 'ORDER' for v in
                            check({'src/a.cpp': claims}, functions, {})))

    def test_dc_size_in_a_claim_comment_is_not_its_identity(self):
        from homm3.match.source_ownership import origin_hint
        raw = '// E:\\gamedcs\\window.cpp:200\nVA(0x401000, 10) // size 2x dc 0x1e0, dc 0x14111c\nvoid f() {}'
        self.assertEqual(origin_hint(raw, raw.index('f()')),
                         ('window.cpp', 200, '0x14111c'))

class LocalClassTest(unittest.TestCase):
    def test_exact_windows_owner_admits_only_unique_local_class(self):
        from unittest import mock
        from homm3.cleanliness import board
        root = Path('/tmp/example')
        path = root / 'src/windows.cpp'
        source = 'class WindowsDialog { void draw(); };'
        windows = {('src/windows.cpp', 'WindowsDialog::draw', 'void ()'): 'retail proof'}
        with mock.patch.object(board, 'REPO', root), \
             mock.patch('homm3.match.source_ownership.read_dc', return_value=[]), \
             mock.patch('homm3.match.source_ownership.read_win_filters', return_value=(windows, [])):
            self.assertEqual(board._dc_local_classes([(path, source)])[path], {'WindowsDialog'})
            other = root / 'src/other.cpp'
            self.assertEqual(board._dc_local_classes([(other, source)])[other], set())
            self.assertEqual(board._dc_local_classes([(path, source),
                (root / 'include/windows.h', source)])[path], set())
        dc = [Origin('original.h', 'WindowsDialog::draw', 10, 1, 'x.obj', '0x1000')]
        with mock.patch.object(board, 'REPO', root), \
             mock.patch('homm3.match.source_ownership.read_dc', return_value=dc), \
             mock.patch('homm3.match.source_ownership.read_win_filters', return_value=(windows, [])):
            self.assertEqual(board._dc_local_classes([(path, source)])[path], set())

    def test_qualified_nested_class_uses_its_own_name(self):
        from homm3.cleanliness import board
        source = 'class Reader::Failure { enum { CODE = 2 }; };'
        self.assertTrue(board._cpp_local_view_sites(source, {'dc_local_classes': {'Reader'}}))
        self.assertEqual(board._cpp_local_view_sites(source,
                         {'dc_local_classes': {'Failure'}}), [])
        self.assertEqual(board._cpp_local_enum_sites(source,
                         {'dc_local_classes': {'Failure'}}), [])

    def test_enum_admission_is_limited_to_proven_class_member_scope(self):
        from homm3.cleanliness import board
        source = '''class LocalDialog {
    enum { OK = 500 };
    void f() { enum { LOCAL = 501 }; }
    class Unproven { enum { NESTED = 502 }; };
};
enum Outside { OTHER = 503 };
'''
        self.assertEqual(len(board._cpp_local_enum_sites(source, {})), 4)
        sites = board._cpp_local_enum_sites(source, {'dc_local_classes': {'LocalDialog'}})
        self.assertEqual(len(sites), 3)
        self.assertTrue(all(source.index('enum { OK') not in range(i, i + 12) for i in sites))

    def test_only_unique_source_proven_local_class_is_admitted(self):
        from unittest import mock
        from homm3.cleanliness import board
        from homm3.match.source_ownership import Origin
        path = Path('/tmp/example/src/dialog.cpp')
        source = 'class LocalDialog { int value; };'
        dc = [Origin('dialog.cpp', 'LocalDialog::LocalDialog', 10, 1, 'dialog.obj', '0x1000')]
        with mock.patch('homm3.match.source_ownership.read_dc', return_value=dc):
            self.assertEqual(board._dc_local_classes([(path, source)])[path], {'LocalDialog'})
            self.assertEqual(board._dc_local_classes([(path, source),
                             (Path('/tmp/example/include/dialog.h'), source)])[path], set())
        dc.append(Origin('dialog.h', 'LocalDialog::get', 20, 1, 'other.obj', '0x2000'))
        with mock.patch('homm3.match.source_ownership.read_dc', return_value=dc):
            self.assertEqual(board._dc_local_classes([(path, source)])[path], set())
        self.assertTrue(board._cpp_local_view_sites(source, {}))

class CoverageTest(unittest.TestCase):
    def test_unadmitted_sources_include_empty_and_inactive_files(self):
        from homm3.match.source_ownership import unadmitted_sources
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / 'src').mkdir()
            (root / 'src/active.cpp').write_text('void active() {}')
            (root / 'src/empty.c').write_text('')
            (root / 'src/reference.cxx').write_text('#if 0\nvoid stub() {}\n#endif\n')
            (root / 'src/notes.md').write_text('reference notes')
            self.assertEqual(unadmitted_sources(root, {'src/active.cpp'}),
                             ['src/empty.c', 'src/reference.cxx'])

    def test_doubled_windows_path_separators(self):
        from homm3.match.source_ownership import source_file
        self.assertEqual(source_file(r'E:\\gamedcs\\philai.cpp'), 'philai.cpp')

    def test_formal_types_disambiguate_const_overload(self):
        from dataclasses import replace
        d = replace(definition(), const=True)
        origins = [replace(origin(line=100), argument_types=(), const=False),
                   replace(origin(line=110), argument_types=(), const=True)]
        self.assertEqual(compare([d], origins, {}, {})[0], [])

    def test_formal_arity_ignores_optimized_debug_parameter_count(self):
        from dataclasses import replace
        d = replace(definition(), parameters=1, argument_types=('int',))
        origins = [replace(origin(line=100), parameters=0, argument_types=('int',)),
                   replace(origin(line=110), parameters=2, argument_types=('int', 'int'))]
        self.assertEqual(compare([d], origins, {}, {})[0], [])

    def test_new_constructor_cannot_borrow_another_overloads_owner(self):
        from dataclasses import replace
        d = definition(name='Widget::Widget')
        o = replace(origin(name=d.name), argument_types=('int',))
        errors, counts = compare([d], [o], {}, {})
        self.assertEqual(counts, {'signature': 1})
        self.assertTrue(errors[0].startswith('SIGNATURE '))
        # A reviewed Windows-only overload is still an exact exception.
        key = (d.file, d.name, d.signature)
        self.assertEqual(compare([d], [o], {}, {key: 'New Windows overload'})[0], [])

    def test_reviewed_same_arity_overload_requires_distinct_known_formals(self):
        from dataclasses import replace
        d = replace(definition(name='Widget::choose', signature='int (int)'),
                    parameters=1, argument_types=('int',))
        o = replace(origin(name=d.name), argument_types=('std::bitset<5>',))
        key = (d.file, d.name, d.signature)
        self.assertEqual(compare([d], [o], {}, {key: 'Reviewed overload'})[0], [])
        unknown = replace(o, argument_types=None)
        self.assertTrue(any('hides a CodeView counterpart' in error for error in
                            compare([d], [unknown], {}, {key: 'Unproven overload'})[0]))

    def test_origin_hints_cannot_waive_formal_arity_or_constness(self):
        from dataclasses import replace
        o = replace(origin(), argument_types=())
        hints = [{}, {'dc_offset': o.offset},
                 {'origin_file': o.file, 'origin_line': o.line},
                 {'dc_offset': o.offset, 'origin_file': o.file,
                  'origin_line': o.line}]
        mismatches = [replace(definition(), parameters=1,
                              argument_types=('int',), signature='void (int)'),
                      replace(definition(), const=True, signature='void () const')]
        for d in mismatches:
            for hint in hints:
                with self.subTest(signature=d.signature, hint=hint):
                    annotated = replace(d, **hint)
                    errors, counts = compare([annotated], [o], {}, {})
                    self.assertEqual(counts, {'signature': 1})
                    self.assertTrue(errors[0].startswith('SIGNATURE '))
                    key = (annotated.file, annotated.name, annotated.signature)
                    self.assertEqual(compare([annotated], [o], {},
                        {key: 'Reviewed Complete overload'})[0], [])

    def test_renamed_body_keeps_explicit_identity_with_matching_signature(self):
        from dataclasses import replace
        o = replace(origin(), argument_types=())
        d = replace(definition(name='Widget::paint'), dc_offset=o.offset)
        self.assertEqual(compare([d], [o], {}, {})[0], [])
        wrong_const = replace(d, const=True)
        self.assertTrue(compare([wrong_const], [o], {}, {})[0][0].startswith('SIGNATURE '))

    def test_sod_body_decides_a_rename_of_the_bound_dreamcast_procedure(self):
        from dataclasses import replace
        o = replace(origin(name='SetupFirstPlayer'), argument_types=())
        d = replace(definition(name='Widget::SetupFirstPlayer'), dc_offset=o.offset,
                    mangled='?SetupFirstPlayer@Widget@@QAEXXZ')
        renamed = replace(d, name='game::SetupFirstPlayer')
        renamed_class = replace(origin(name='TSeerHut::PlayerHasInfo'), argument_types=())
        guard = replace(d, name='type_quest_guard::PlayerHasInfo', dc_offset=renamed_class.offset)
        # Without native evidence the strict inventory asks for the rename.
        self.assertTrue(compare([guard], [renamed_class], {}, {}, strict_names=True)[0][0]
                        .startswith('IDENTITY '))
        # An OD_ADDRESS claim or a paired ledger row decides it.
        self.assertEqual(compare([replace(guard, od_address=0x41f520)], [renamed_class], {}, {},
                                 strict_names=True)[0], [])
        self.assertEqual(compare([guard], [renamed_class], {}, {}, strict_names=True,
                                 sod_pairs={guard.mangled})[0], [])
        # A Mac body says nothing about the Windows spelling.
        self.assertTrue(compare([replace(guard, mac_offset=0x3714)], [renamed_class], {}, {},
                                strict_names=True)[0][0].startswith('IDENTITY '))
        # A free Dreamcast function made a member, as game::SetupFirstPlayer.
        self.assertTrue(compare([renamed], [o], {}, {}, strict_names=True)[0][0]
                        .startswith('IDENTITY '))
        self.assertEqual(compare([replace(renamed, od_address=0x544d30)], [o], {}, {},
                                 strict_names=True)[0], [])

    def test_constness_mismatch_does_not_silently_inherit_source_order(self):
        from dataclasses import replace
        d = definition()
        o = replace(origin(), argument_types=(), const=True)
        errors, counts = compare([d], [o], {}, {})
        self.assertEqual(counts, {'signature': 1})
        self.assertTrue(errors[0].startswith('SIGNATURE '))


class HeaderClaimOwnershipTest(unittest.TestCase):
    def test_removed_claim_cannot_hide_a_banked_header_body(self):
        from dataclasses import replace
        from homm3.match.source_ownership import header_claim_ownership
        from homm3.match.status import MatchRow
        d = replace(definition(), mangled='?draw@Widget@@QAEXXZ')
        banked = {('carrier', d.mangled): MatchRow(None, 100, 100, 0x1000)}
        self.assertTrue(header_claim_ownership([d], [], banked))
        self.assertEqual(header_claim_ownership(
            [replace(d, va=0x401000)], [], banked), [])
        self.assertEqual(header_claim_ownership(
            [replace(d, mangled='?unrelated@Widget@@QAEXXZ')], [], banked), [])

    def test_inactive_cpp_claim_does_not_own_header_body(self):
        from dataclasses import replace
        from types import SimpleNamespace
        from homm3.match.source_ownership import header_claim_ownership
        d = replace(definition(), mangled='?draw@Widget@@QAEXXZ')
        claim = SimpleNamespace(kind='func', channel='src-VA+base',
                                name=d.mangled, rva=0x1000)
        self.assertTrue(header_claim_ownership([d], [claim]))
        self.assertEqual(header_claim_ownership([replace(d, va=0x401000)], [claim]), [])
        self.assertEqual(header_claim_ownership([d], []), [])


class InlineCppOrderTest(unittest.TestCase):
    def test_inline_claim_does_not_advance_ordinary_rva_order(self):
        from homm3.match.verify_va_claims import check
        rows = {'src/lobby.cpp': [(1, 'VA', 0x401000, 8),
                                 (2, 'VA', 0x409000, 8),
                                 (3, 'VA', 0x402000, 8)]}
        functions = {0x1000: 8, 0x2000: 8, 0x9000: 8}
        self.assertTrue(check(rows, functions, {}))
        self.assertEqual(check(rows, functions, {}, {('src/lobby.cpp', 0x409000)}), [])
        rows['src/lobby.cpp'][-1] = (3, 'VA', 0x400800, 8)
        functions[0x800] = 8
        self.assertTrue(check(rows, functions, {}, {('src/lobby.cpp', 0x409000)}))

    def test_an_editor_in_class_inline_sits_where_its_user_emits_it(self):
        # ArtifactsDlg's ~TBufferRelease (h3maped 0x405101) is defined in its
        # class, above the functions before _insertItem that it follows
        from unittest import mock
        from homm3.match import verify_va_claims as gate
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            source = root / 'src/editor/ArtifactsDlg.cpp'
            source.parent.mkdir(parents=True)
            source.write_text('    VA(0x00405101, 0xa)\nVA(0x00404936, 0x8d)\n')
            inline = definition(name='TBufferRelease::~TBufferRelease',
                                file='src/editor/ArtifactsDlg.cpp')
            inline = Definition(**{**inline.__dict__, 'va': 0x405101})
            with mock.patch.object(gate.common, 'HOMM3_DIR', root), \
                    mock.patch.object(gate, '_files', return_value=[source]), \
                    mock.patch.object(gate, 'load_functions',
                                      return_value={0x5101: 0xa, 0x4936: 0x8d}), \
                    mock.patch('homm3.match.universe.classify', return_value=({}, {})), \
                    mock.patch('homm3.match.source_ownership.collect',
                               return_value=([inline], ['PARSE elsewhere'], [])), \
                    mock.patch('homm3.core.paths.is_game', return_value=False):
                _claims, total, violations = gate._scan()
        self.assertEqual((total, violations), (2, []))

    def test_reviewed_source_before_caller_va_inversion_is_exact(self):
        from homm3.match.verify_va_claims import check
        rows = {'src/media.cpp': [(1, 'VA', 0x402000, 8),
                                  (2, 'VA', 0x401000, 8)]}
        functions = {0x1000: 8, 0x2000: 8}
        placement = ('src/media.cpp', 0x401000, 0x402000)
        self.assertEqual(check(rows, functions, {}, order_placements={placement}), [])
        wrong = ('src/media.cpp', 0x401000, 0x403000)
        failures = check(rows, functions, {}, order_placements={wrong})
        self.assertEqual({kind for kind, _, _ in failures}, {'ORDER', 'ORDER_FILTER'})


class CompilerIdentityTest(unittest.TestCase):
    def test_audit_separates_unemitted_generated_body_from_written_identity(self):
        from dataclasses import replace
        from unittest import mock
        from homm3.match.source_ownership import audit
        from homm3.retail_labels import Claim
        raw = '__h3cg$window$class_ctor$Reply'
        claim = Claim(0x1000, raw, 'func', 'src-VA_COMPGEN', 33, 'window',
                      dict(ckind='CLASS_CTOR', owner='Reply', raw=raw))
        body = replace(definition(file='src/window.cpp'), va=0x401000,
                       mangled='??0Reply@@QAE@XZ')
        for definitions in ([], [body]):
            with mock.patch('homm3.match.source_ownership.collect',
                            return_value=(definitions, [], [])), \
                 mock.patch('homm3.match.source_ownership.read_filter', return_value=({}, [])), \
                 mock.patch('homm3.match.source_ownership.read_dc', return_value=[]), \
                 mock.patch('homm3.match.source_ownership.compare', return_value=([], {})), \
                 mock.patch('homm3.match.source_ownership.active_stub_definitions', return_value=[]), \
                 mock.patch('homm3.retail_labels.fragments.all_claims', return_value=[claim]):
                result = audit()
            self.assertEqual(len(result['unpaired_generated_claims']), 1)
            self.assertEqual(bool(result['violations']), bool(definitions))
            if definitions:
                self.assertTrue(result['violations'][0].startswith('CLAIM_IDENTITY '))

    def test_generated_enrollment_without_a_vc6_public_reports_emission_debt(self):
        from homm3.retail_labels import Claim
        from homm3.match.source_ownership import unpaired_generated_claims
        raw = '__h3cg$window$class_ctor$Reply'
        claim = Claim(0x1000, raw, 'func', 'src-VA_COMPGEN', 33, 'window',
                      dict(ckind='CLASS_CTOR', owner='Reply', raw=raw))
        self.assertIn('no VC6 function paired', unpaired_generated_claims([claim])[0])
        paired = claim._replace(name='??0Reply@@QAE@XZ', channel='src-VA+base')
        self.assertEqual(unpaired_generated_claims([paired]), [])

    def test_anonymous_generated_thunk_keeps_its_deliberate_name(self):
        from homm3.retail_labels import Claim
        from homm3.match.source_ownership import unpaired_generated_claims
        claim = Claim(0x1000, '__h3cg$window$static_ctor$record', 'func',
                      'src-VA_COMPGEN', 33, 'window',
                      dict(ckind='STATIC_CTOR', owner='record'))
        self.assertEqual(unpaired_generated_claims([claim]), [])

    def test_retained_address_with_raw_name_is_not_a_valid_identity(self):
        from dataclasses import replace
        from types import SimpleNamespace
        from homm3.match.source_ownership import claim_identity
        d = replace(definition(file='src/lobby.cpp'), va=0x401000,
                    mangled='??0Reply@@QAE@HH@Z')
        claim = SimpleNamespace(kind='func', rva=0x1000, name='Reply')
        self.assertTrue(claim_identity([d], [claim]))
        claim.name = d.mangled
        self.assertEqual(claim_identity([d], [claim]), [])

    def test_ast_keeps_inline_cpp_annotation_and_source_destructor_name(self):
        from homm3.match.source_ownership import scan_unit
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            parsing_project(root)
            (root / 'src').mkdir()
            (root / 'include').mkdir()
            raw = ('#define VA(a,b) __attribute__((annotate("va:" #a " size:" #b)))\n'
                   'class Reply { public: VA(0x401000, 8) Reply(int x) {}\n'
                   'virtual ~Reply() {} };\n')
            (root / 'src/lobby.cpp').write_text(raw)
            definitions, errors, _ = scan_unit({'source': 'src/lobby.cpp'}, root)
            self.assertEqual(errors, [])
            ctor = next(d for d in definitions if d.name == 'Reply::Reply')
            dtor = next(d for d in definitions if d.name == 'Reply::~Reply')
            self.assertEqual(ctor.va, 0x401000)
            self.assertEqual(ctor.class_offset, raw.index('class Reply'))
            self.assertEqual(dtor.mangled, '??1Reply@@UAE@XZ')


class NestedLocalClassTest(unittest.TestCase):
    def test_nested_source_class_still_requires_unique_physical_definition(self):
        from unittest import mock
        from homm3.cleanliness import board
        path = Path('/tmp/example/src/dialog.cpp')
        source = 'class Outer { class Saved { int value; }; };'
        dc = [Origin('dialog.cpp', 'Outer::Outer', 10, 1, 'dialog.obj', '0x1000'),
              Origin('dialog.cpp', 'Outer::Saved::Saved', 11, 1, 'dialog.obj', '0x2000')]
        with mock.patch('homm3.match.source_ownership.read_dc', return_value=dc):
            allowed = board._dc_local_classes([(path, source)])[path]
            self.assertEqual(allowed, {'Outer', 'Saved'})
            duplicate = (Path('/tmp/example/include/duplicate.h'), 'class Saved { int other; };')
            self.assertNotIn('Saved', board._dc_local_classes([(path, source), duplicate])[path])


class ExplicitDcOwnerTest(unittest.TestCase):
    """A same-named Windows function cannot be a procedure another
    definition binds by DC_ADDRESS; only a reviewed row may exempt it."""

    def setUp(self):
        from dataclasses import replace
        self.player = replace(definition('game::getPlayerAlignment', line=40,
                                         signature='int (int)'), dc_offset='0x1000')
        self.creature = definition('game::getAlignment', line=20, signature='int (int)')
        self.origins = [origin('game::get_alignment', 'widget.h', 100)]
        self.waiver = {(self.creature.file, self.creature.name, self.creature.signature): 'r'}

    def test_unreviewed_name_collision_is_a_duplicate(self):
        errors, _ = compare([self.creature, self.player], self.origins, {}, {})
        self.assertTrue(any(e.startswith('DUPLICATE ') for e in errors), errors)

    def test_reviewed_row_exempts_a_collision_with_an_explicit_owner(self):
        errors, counts = compare([self.creature, self.player], self.origins, {}, self.waiver)
        self.assertEqual(errors, [])
        self.assertEqual(counts.get('win_only'), 1)

    def test_reviewed_row_cannot_hide_an_unowned_counterpart(self):
        from dataclasses import replace
        player = replace(self.player, dc_offset='')
        errors, _ = compare([self.creature, player], self.origins, {}, self.waiver)
        self.assertTrue(any('hides a CodeView counterpart' in e for e in errors), errors)

    def test_explicit_owner_cannot_waive_itself(self):
        waiver = {(self.player.file, self.player.name, self.player.signature): 'r'}
        errors, _ = compare([self.player], self.origins, {}, waiver)
        self.assertTrue(any('hides a CodeView counterpart' in e for e in errors), errors)


class CollectInstanceTest(unittest.TestCase):
    """collect() merges each TU's header instance resolutions."""
    HEADER = ('#define VA(a,b) __attribute__((annotate("va:" #a " size:" #b)))\n'
              'template<class T> struct Owner {\n'
              ' // VA instance: Owner<int>::~Owner\n'
              ' VA(0x00401000, 3)\n'
              ' // VA instance: Owner<Town::Building>::~Owner\n'
              ' VA(0x00402000, 3)\n'
              ' ~Owner() {}\n'
              '};\n')

    def collect(self, sources):
        from unittest.mock import patch
        from homm3.match import source_ownership as ownership
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            parsing_project(root)
            for relative in ('scripts/homm3/core/compiler_profile.py',
                             'scripts/homm3/core/project.py', 'scripts/homm3/core/clang.py',
                             'scripts/homm3/vc6/_source.py', 'scripts/homm3/manifest.py',
                             'scripts/homm3/retail_labels/source.py'):
                (root / relative).parent.mkdir(parents=True, exist_ok=True)
                (root / relative).write_text('# fixture\n')
            (root / 'include').mkdir()
            (root / 'include/owner.h').write_text(self.HEADER)
            (root / 'src').mkdir()
            for name, text in sources.items():
                (root / 'src' / name).write_text('#include "owner.h"\n' + text)
            units = [{'source': f'src/{name}'} for name in sources]
            with patch.object(ownership.manifest, 'units', return_value=units):
                definitions, errors, _ = ownership.collect(root, jobs=1, fresh=True)
        return definitions, [e for e in errors if e.startswith('INSTANCE')]

    def test_a_selector_no_tu_can_see_is_an_error(self):
        _, errors = self.collect({'a.cpp': '', 'b.cpp': 'namespace { class Town {}; }\n'})
        self.assertEqual(len(errors), 1, errors)
        self.assertIn("'Owner<Town::Building>::~Owner' is resolved by no translation unit",
                      errors[0])

    def test_the_tu_that_sees_the_type_resolves_it(self):
        definitions, errors = self.collect({
            'a.cpp': '',
            'b.cpp': 'class Town { struct Building {}; Owner<Building> m_owner; };\n'})
        self.assertEqual(errors, [])
        from homm3.match.source_ownership import instance_identities
        owner = [d for d in definitions if d.instance]
        self.assertEqual([m for _va, _s, m in instance_identities(owner[0])],
                         ['??1?$Owner@H@@QAE@XZ', '??1?$Owner@UBuilding@Town@@@@QAE@XZ'])

    def test_two_tus_resolving_one_selector_differently_is_an_error(self):
        _, errors = self.collect({
            'a.cpp': 'struct Town { struct Building {}; };\n',
            'b.cpp': 'class Town { public: class Building {}; };\n'})
        self.assertEqual(len(errors), 1, errors)
        self.assertIn("'Owner<Town::Building>::~Owner' resolves to", errors[0])


class UnemittedBodyTest(unittest.TestCase):
    """An out-of-line body of a member Dreamcast declares and never emits."""

    NATIVE = 'loki:0x08196b34 addItem__6WidgetR5EntryPvib'

    def fixture(self):
        from dataclasses import replace
        d = Definition('src/widget.cpp', 40, 400, 420, 'Widget::addItem',
                       'int (Entry &, void *, int, bool)', 4, True, False, None, '',
                       argument_types=('Entry &', 'void *', 'int', 'bool'),
                       return_type='int', unemitted_body_type=0x1234,
                       unemitted_body_native=self.NATIVE)
        declaration = Origin('', 'Widget::addItem', 0, 4, '', '',
                             ('Entry &', 'void *', 'int', 'unsigned char'),
                             declaration_only=True, type_index=0x1234, return_type='int')
        located = Origin('widget.cpp', 'Widget::open', 30, 1, 'widget.obj', '0x1000',
                         ('const char *',), return_type='int')
        return replace, d, declaration, located

    def test_reviewed_body_needs_no_line_and_makes_no_order_claim(self):
        replace, d, declaration, located = self.fixture()
        self.assertEqual(compare([d], [declaration, located], {}, {}),
                         ([], {'reviewed_unemitted': 1}))
        # It stands ahead of a body the roster places first: no ORDER entry.
        opened = Definition('src/widget.cpp', 60, 600, 620, 'Widget::open',
                            'int (const char *)', 1, True, False, None, '',
                            argument_types=('const char *',), return_type='int')
        closed = replace(opened, line=80, offset=800, end=820, name='Widget::close')
        errors, counts = compare(
            [opened, replace(d, line=70, offset=700, end=720), closed],
            [declaration, located, replace(located, name='Widget::close', line=20)], {}, {})
        self.assertEqual([e for e in errors if not e.startswith('ORDER src/widget.cpp:80 ')], [])
        self.assertEqual(len(errors), 1)
        self.assertEqual(counts['reviewed_unemitted'], 1)

    def test_class_must_have_located_procedures_in_the_same_source(self):
        replace, d, declaration, located = self.fixture()
        for origins in ([declaration],
                        [declaration, replace(located, file='gadget.cpp')],
                        [declaration, replace(located, name='Gadget::open')],
                        [declaration, replace(located, generated=True)],
                        [declaration, replace(located, declaration_only=True, file='', line=0)],
                        [declaration, replace(located, name="Widget::`scalar deleting destructor'")]):
            errors, _ = compare([d], origins, {}, {})
            self.assertTrue(any(e.startswith('UNEMITTED_BODY ') for e in errors), origins)
        # The body itself must stand in that source, out of line.
        for bad in (replace(d, file='src/gadget.cpp'), replace(d, file='include/widget.h'),
                    replace(d, inline=True), replace(d, class_offset=1),
                    replace(d, member=False), replace(d, template=True)):
            errors, _ = compare([bad], [declaration, located], {}, {})
            self.assertTrue(any(e.startswith('UNEMITTED_BODY ') for e in errors), bad)

    def test_interface_must_be_the_declared_one(self):
        replace, d, declaration, located = self.fixture()
        for bad in (replace(d, unemitted_body_type=0x5678),
                    replace(d, return_type='long'), replace(d, const=True),
                    replace(d, argument_types=('Entry &', 'void *', 'long', 'bool')),
                    replace(d, argument_types=('Entry &', 'void *', 'bool'), parameters=3),
                    replace(d, variadic=True)):
            errors, _ = compare([bad], [declaration, located], {}, {})
            self.assertTrue(errors, bad)
        for other in (replace(declaration, return_type=''), replace(declaration, const=True),
                      replace(declaration, argument_types=None),
                      replace(declaration, name='Widget::other')):
            self.assertTrue(compare([d], [other, located], {}, {})[0], other)
        # A located procedure or a second declaration is not an unemitted body.
        emitted = replace(declaration, declaration_only=False, file='widget.cpp',
                          line=50, module='widget.obj', offset='0x2000')
        self.assertTrue(any(e.startswith('UNEMITTED_BODY ')
                            for e in compare([d], [emitted, located], {}, {})[0]))
        self.assertTrue(compare([d], [declaration, replace(declaration, type_index=0x5678),
                                      located], {}, {})[0])

    def test_lowered_bool_needs_the_native_symbol_to_say_bool(self):
        replace, d, declaration, located = self.fixture()
        for native in ('loki:0x08196b34 addItem__6WidgetR5EntryPviUc',   # unsigned char
                       'loki:0x08196b34 addItem__6WidgetR5EntryPvii',    # int
                       'loki:0x08196b34 addItem__6WidgetR5EntryPvbi',    # bool elsewhere
                       'loki:0x08196b34 addItem__6WidgetR5EntryPviPb'):  # pointer to bool
            errors, _ = compare([replace(d, unemitted_body_native=native)],
                                [declaration, located], {}, {})
            self.assertTrue(any(e.startswith('UNEMITTED_BODY ') for e in errors), native)
        # The allowance is that one primitive, in that direction, for a parameter.
        plain = replace(d, argument_types=('Entry &', 'void *', 'int', 'unsigned char'),
                        unemitted_body_native='loki:0x08196b34 addItem__6WidgetR5EntryPviUc')
        self.assertEqual(compare([plain], [declaration, located], {}, {})[0], [])
        self.assertTrue(compare(
            [plain], [replace(declaration, argument_types=('Entry &', 'void *', 'int', 'bool')),
                      located], {}, {})[0])
        self.assertTrue(compare(
            [replace(d, argument_types=('Entry &', 'void *', 'bool', 'bool'))],
            [replace(declaration,
                     argument_types=('Entry &', 'void *', 'unsigned char', 'unsigned char')),
             located], {}, {})[0])
        self.assertTrue(compare([replace(d, return_type='bool')],
                                [replace(declaration, return_type='unsigned char'), located],
                                {}, {})[0])

    def test_cited_native_symbol_must_name_the_same_member(self):
        from homm3.match.source_ownership import gnu2_member
        replace, d, declaration, located = self.fixture()
        self.assertEqual(gnu2_member('addItem__6WidgetR5EntryPvib'),
                         ('addItem', 'Widget', False,
                          (('R', 'Entry'), ('P', 'void'), ('', 'int'), ('', 'bool'))))
        self.assertEqual(gnu2_member('create__7LODFilePCc'),
                         ('create', 'LODFile', False, (('PC', 'char'),)))
        self.assertEqual(gnu2_member('size__CQ25Outer5Innerv'),
                         ('size', 'Outer::Inner', True, ()))
        # g++ 2.95 writes no parameter code for a member that takes none
        # (Loki h3maped's GetDataSize__C10Bitmap8Bit, GetPalette__10Bitmap8Bit).
        self.assertEqual(gnu2_member('GetDataSize__C10Bitmap8Bit'),
                         ('GetDataSize', 'Bitmap8Bit', True, ()))
        self.assertEqual(gnu2_member('addItem__6Widget'), ('addItem', 'Widget', False, ()))
        self.assertEqual(gnu2_member('DrawTile__C7CSpriteiPUsiiibT6'),
                         ('DrawTile', 'CSprite', True,
                          (('', 'int'), ('PU', 'short'), ('', 'int'), ('', 'int'),
                           ('', 'int'), ('', 'bool'), ('', 'bool'))))
        full = gnu2_member('DrawTile__C7CSpriteiiiiiPUsiiiiibT12_')
        self.assertEqual(full[3][-2:], (('', 'bool'), ('', 'bool')))
        for unread in ('', 'addItem', '__6Widget', '_._6Widget',
                       'addItem__6Widgetiv', 'addItem__6Widgetie', 'addItem__9Widgeti',
                       'addItem__6WidgetT1', 'addItem__6WidgetiT0', 'addItem__6WidgetiT2',
                       'addItem__6WidgetiT12_', 'addItem__6WidgetPFi_v', 'addItem__6WidgetA4_i',
                       'addItem__t6Widget1Zii', 'addItem__Q16Widgeti', 'addItem__6WidgetiP'):
            self.assertIsNone(gnu2_member(unread), unread)
        for native in ('', 'loki:0x08196b34',
                       'loki:0x08196b34 create__6WidgetR5EntryPvib',     # another member
                       'loki:0x08196b34 addItem__6GadgetR5EntryPvib',    # another class
                       'loki:0x08196b34 addItem__C6WidgetR5EntryPvib',   # const member
                       'loki:0x08196b34 addItem__6WidgetR5EntryPvi',     # another arity
                       'loki:0x08196b34 addItem__6WidgetR5EntryPvibe'):  # unread symbol
            errors, _ = compare([replace(d, unemitted_body_native=native)],
                                [declaration, located], {}, {})
            self.assertTrue(any(e.startswith('UNEMITTED_BODY ') for e in errors), native)
        # The citation is required on its own, not only as the bool witness.
        plain = replace(d, argument_types=('Entry &', 'void *', 'int', 'unsigned char'))
        for native, admitted in (('loki:0x08196b34 addItem__6WidgetR5EntryPviUc', True),
                                 ('loki:0x08196b34 create__6WidgetR5EntryPviUc', False),
                                 ('loki:0x08196b34 addItem__6GadgetR5EntryPviUc', False),
                                 ('loki:0x08196b34 addItem__6WidgetR5EntryPvi', False),
                                 ('loki:0x08196b34 addItem__6WidgetR5EntryPviUce', False),
                                 ('', False)):
            errors, _ = compare([replace(plain, unemitted_body_native=native)],
                                [declaration, located], {}, {})
            self.assertEqual(not errors, admitted, native)

    def test_review_cannot_join_another_claim_or_duplicate_a_body(self):
        replace, d, declaration, located = self.fixture()
        for bad in (replace(d, declaration_only_type=0x1234), replace(d, dc_offset='0x1000'),
                    replace(d, dc_addresses=((0x1000, 4),))):
            self.assertTrue(compare([bad], [declaration, located], {}, {})[0], bad)
        errors, counts = compare([d, replace(d, offset=900)], [declaration, located], {}, {})
        self.assertTrue(any(e.startswith('DUPLICATE ') for e in errors))
        self.assertEqual(counts['duplicate'], 1)
        # The header route and this one share the declaration.
        exact = replace(declaration, argument_types=('Entry &', 'void *', 'int', 'bool'))
        header = replace(d, file='include/widget.h', inline=True, class_offset=1,
                         unemitted_body_type=0, unemitted_body_native='',
                         declaration_only_type=0x1234)
        errors, _ = compare([header, d], [exact, located], {}, {})
        self.assertTrue(any(e.startswith('DUPLICATE ') for e in errors))
        # A Windows-only row still cannot stand in for the review.
        bare = replace(d, unemitted_body_type=0, unemitted_body_native='')
        errors, _ = compare([bare], [exact, located], {},
                            {(bare.file, bare.name, bare.signature): 'No emitted procedure'})
        self.assertTrue(any('hides a CodeView counterpart' in e for e in errors))

    def test_annotation_requires_type_native_address_and_symbol(self):
        from homm3.match.source_ownership import scan_unit, unemitted_body_hint
        good = '// @dc-unemitted-body: 0x1234 loki:0x08196628 create__6WidgetPCc\n'
        self.assertEqual(unemitted_body_hint(good, len(good)),
                         (0x1234, 'loki:0x08196628 create__6WidgetPCc', False))
        self.assertEqual(unemitted_body_hint('// no annotation\n', 17), (0, '', False))
        for bad in (good + good, '// @dc-unemitted-body: 0x1234\n',
                    '// @dc-unemitted-body: 0x1234 loki:0x08196628\n',
                    '// @dc-unemitted-body: 0x1234 create__6WidgetPCc\n',
                    '// @dc-unemitted-body: 0x1234 mac:0x08196628 create__6WidgetPCc\n',
                    '// @dc-unemitted-body: 0x1234 loki:0x8196628 create__6WidgetPCc\n',
                    '// @dc-unemitted-body: loki:0x08196628 create__6WidgetPCc\n',
                    '// @dc-unemitted-body: 0x1234 loki:0x08196628 create__6WidgetPCc order 3\n'):
            self.assertTrue(unemitted_body_hint(bad, len(bad))[2], bad)
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            parsing_project(root)
            (root / 'src').mkdir()
            (root / 'src/widget.cpp').write_text(
                'struct Widget { int create(const char* name); };\n'
                + good + 'int Widget::create(const char* name) { return 0; }\n')
            definitions, errors, _ = scan_unit({'source': 'src/widget.cpp'}, root)
            self.assertEqual(errors, [])
            self.assertEqual((definitions[0].unemitted_body_type,
                              definitions[0].unemitted_body_native),
                             (0x1234, 'loki:0x08196628 create__6WidgetPCc'))
            self.assertIsNone(definitions[0].class_offset)
            (root / 'src/widget.cpp').write_text(
                'struct Widget { int create(const char* name); };\n'
                '// @dc-unemitted-body: 0x1234\n'
                'int Widget::create(const char* name) { return 0; }\n')
            _, errors, _ = scan_unit({'source': 'src/widget.cpp'}, root)
            self.assertTrue(any(e.startswith('UNEMITTED_BODY ') for e in errors))


if __name__ == '__main__':
    unittest.main()

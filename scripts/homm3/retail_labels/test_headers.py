import unittest

from homm3.model import choose_carrier, CarrierPolicy


class HeaderCarrierTest(unittest.TestCase):
    def test_reviewed_comparison_replaces_an_emitted_banked_copy(self):
        policy = CarrierPolicy({20: 'inlined'}, reviewed={20: 'retained'})
        self.assertEqual(policy.choose(20, {'inlined', 'retained'},
                                       policy.banked, []), 'retained')
        self.assertEqual(policy.for_units({'inlined', 'retained'}),
                         {20: 'retained'})

    def test_reviewed_missing_copy_is_measured_as_missing(self):
        policy = CarrierPolicy({20: 'retained'}, reviewed={20: 'retained'})
        self.assertEqual(policy.choose(20, {'different'}, policy.banked, []),
                         'retained')

    def test_emitter_preferred_over_missing_banked_carrier(self):
        self.assertEqual(choose_carrier(20, {'a', 'b'}, {20: 'b'}, []), 'b')
        self.assertEqual(choose_carrier(20, {'a'}, {20: 'b'}, []), 'a')

    def test_missing_body_preserves_existing_comparison_but_cannot_admit_claim(self):
        self.assertEqual(choose_carrier(20, set(), {20: 'a'}, []), 'a')
        self.assertIsNone(choose_carrier(20, set(), {}, [(10, 'a'), (30, 'a')]))

    def test_existing_carrier_survives_ambiguous_replacement_emitters(self):
        self.assertEqual(choose_carrier(20, {'b', 'c'}, {20: 'a'},
                                        [(10, 'a'), (30, 'a')]), 'a')
        self.assertIsNone(choose_carrier(20, {'b', 'c'}, {},
                                         [(10, 'a'), (30, 'a')]))

    def test_unique_retail_neighbour_selects_new_header_claim(self):
        self.assertEqual(choose_carrier(20, {'a', 'b'}, {}, [(10, 'b'), (30, 'b')]), 'b')

    def test_ambiguous_boundary_is_not_guessed(self):
        self.assertIsNone(choose_carrier(20, {'a', 'b'}, {}, [(10, 'a'), (30, 'b')]))

    def test_identical_emitters_replace_a_missing_banked_carrier(self):
        from unittest.mock import patch
        from homm3.retail_labels.headers import equivalent_emitter

        with patch('homm3.retail_labels.source._base_authority_digests',
                   side_effect=lambda unit: {'body': 'same'}):
            self.assertEqual(equivalent_emitter('body', {'second', 'first'}),
                             'first')

    def test_distinct_emitters_remain_ambiguous(self):
        from unittest.mock import patch
        from homm3.retail_labels.headers import equivalent_emitter

        with patch('homm3.retail_labels.source._base_authority_digests',
                   side_effect=lambda unit: {'body': unit}):
            self.assertIsNone(equivalent_emitter('body', {'first', 'second'}))


class InlineSourceAnnotationTest(unittest.TestCase):
    def test_banked_projection_requires_active_source_identity(self):
        from types import SimpleNamespace
        from unittest.mock import patch
        from homm3.core import common
        from homm3.retail_labels.headers import project

        path = common.HOMM3_DIR / 'include/example.h'
        definition = SimpleNamespace(file='include/example.h', va=0x401000,
                                     mangled='?renamed@Example@@QAEXXZ')
        for definitions in ([definition], []):
            with self.subTest(active=bool(definitions)), \
                 patch('homm3.match.source_ownership.collect', return_value=(definitions, [], [])), \
                 patch('homm3.match.status.load_baseline', return_value={
                     ('example', 'oldName'): SimpleNamespace(rva=0x1000)}), \
                 patch('homm3.retail_labels.source._base_authority_names', return_value={}), \
                 patch('homm3.retail_labels.source.scan_file', return_value=[{
                     'channel': 'src-VA', 'rva': 0x1000, 'size': 16, 'kind': 'func'}]):
                rows, problems = {'example': []}, []
                project([path], {0x1000}, {'example': {}}, rows, problems, policy=CarrierPolicy({0x1000: "example"}))
                if definitions:
                    self.assertEqual(rows['example'][0]['joined'], definition.mangled)
                    self.assertEqual(rows['example'][0]['unit'], 'example')
                    self.assertFalse(any('(FATAL)' in p for p in problems))
                    self.assertTrue(any('missing body' in p for p in problems))
                else:
                    self.assertEqual(rows['example'], [])
                    self.assertTrue(any('(FATAL)' in p for p in problems))

    def test_multiple_header_instances_select_their_own_carriers(self):
        from unittest.mock import patch
        from homm3.core import common
        from homm3.match.source_ownership import Definition
        from homm3.retail_labels.headers import project
        definition = Definition('include/bits.h', 8, 0, 100, 'Bits::get',
                                'int () const', 0, True, True, 0x401000,
                                'bits144', instance='Bits<144>::get',
                                additional_instances=((0x402000, 'Bits<145>::get', 'bits145'),))
        claims = [{'channel': 'src-VA', 'rva': rva, 'size': 3, 'kind': 'func'}
                  for rva in (0x1000, 0x2000)]
        with patch('homm3.match.source_ownership.collect', return_value=([definition], [], [])), \
             patch('homm3.match.status.load_baseline', return_value={}), \
             patch('homm3.retail_labels.source._base_authority_names',
                   side_effect=lambda unit: {unit: [(('bits144' if unit == 'a' else 'bits145'), 3)]}), \
             patch('homm3.retail_labels.source.scan_file', return_value=claims):
            rows, problems = {'a': [], 'b': []}, []
            project([common.HOMM3_DIR / 'include/bits.h'], {0x1000, 0x2000},
                    {'a': {}, 'b': {}}, rows, problems, policy=CarrierPolicy({0x1000: "example"}))
        self.assertEqual(problems, [])
        self.assertEqual([(r['rva'], r['joined']) for r in rows['a']], [(0x1000, 'bits144')])
        self.assertEqual([(r['rva'], r['joined']) for r in rows['b']], [(0x2000, 'bits145')])

    def test_annotation_run_reaches_one_generic_body(self):
        import tempfile
        from pathlib import Path
        from homm3.retail_labels import source
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / 'bits.h'
            path.write_text('template<int N>\n' + ''.join(
                f'// VA instance: Bits<{n}>::operator*\nVA(0x{va:08x}, 3)\n'
                for n, va in ((144, 0x401000), (145, 0x402000), (146, 0x403000))) +
                'int Bits<N>::operator*() const { return N; }\n')
            rows = source.scan_file(path, {0x1000, 0x2000, 0x3000})
        self.assertEqual([r['rva'] for r in rows], [0x1000, 0x2000, 0x3000])
        self.assertEqual(len({r['name'] for r in rows}), 1)

    def test_written_iterator_cannot_use_a_generated_enrollment(self):
        import contextlib
        import io
        import tempfile
        from pathlib import Path
        from homm3.retail_labels import source
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / 'iterator.cpp'
            path.write_text('VA_COMPGEN(0x00401000, 0x14, BITSET_ITERATOR_DEREF, Bitset144)\n')
            stderr = io.StringIO()
            with contextlib.redirect_stderr(stderr), self.assertRaises(SystemExit):
                source.scan_file(path, {0x1000})
            self.assertIn('generic header definition', stderr.getvalue())

    def test_missing_ir_annotation_uses_ast_and_conflict_is_fatal(self):
        from types import SimpleNamespace
        from homm3.core import common
        from homm3.retail_labels.source import ast_names
        definition = SimpleNamespace(file='src/lobby.cpp', va=0x401000,
                                     mangled='??0Reply@@QAE@HH@Z')
        problems = []
        names = ast_names(common.HOMM3_DIR / 'src/lobby.cpp', [definition], {}, problems)
        self.assertEqual(names, {0x1000: definition.mangled})
        self.assertEqual(problems, [])
        ast_names(common.HOMM3_DIR / 'src/lobby.cpp', [definition], {0x1000: 'wrong'}, problems)
        self.assertTrue(any('(FATAL)' in p for p in problems))


class LocalInlineIdentityTest(unittest.TestCase):
    def test_only_active_banked_inline_in_owning_source_gets_fallback(self):
        from dataclasses import replace
        from unittest.mock import patch
        from homm3.core import common
        from homm3.match.source_ownership import Definition
        from homm3.retail_labels.source import banked_unemitted_names, ir_bind
        d = Definition('src/example.cpp', 8, 0, 100, 'Example::run',
                       'void ()', 0, True, True, 0x401000,
                       '?run@Example@@QAEXXZ')
        path = common.HOMM3_DIR / d.file
        for definitions, banked, accepted in (
                ([d], {('example', 0x1000)}, True),
                ([], {('example', 0x1000)}, False),
                ([replace(d, inline=False)], {('example', 0x1000)}, False),
                ([replace(d, file='src/other.cpp')], {('example', 0x1000)}, False),
                ([d], {('other', 0x1000)}, False),
                ([d], {('example', 0x2000)}, False),
                ([d], set(), False)):
            with self.subTest(definitions=definitions, banked=banked), \
                 patch('homm3.retail_labels.source._base_authority_names',
                       return_value={'other': [('?other@@YIXXZ', 8)]}):
                fallback = banked_unemitted_names(path, definitions, banked)
                rows, problems = [dict(channel='src-VA', rva=0x1000, size=8)], []
                taken = ir_bind('example', rows, {0x1000: d.mangled}, problems, fallback)
                if accepted:
                    self.assertEqual(rows[0]['joined'], d.mangled)
                    self.assertEqual(taken, {d.mangled})
                    self.assertTrue(any('missing body' in p for p in problems))
                else:
                    self.assertNotIn('joined', rows[0])
                    self.assertTrue(rows[0]['ir_unconfirmed'])
                    self.assertEqual(taken, set())

    def test_active_banked_file_static_body_gets_fallback(self):
        from dataclasses import replace
        from unittest.mock import patch
        from homm3.core import common
        from homm3.match.source_ownership import Definition
        from homm3.retail_labels.source import banked_unemitted_names, ir_bind
        d = Definition('src/example.cpp', 8, 0, 100, 'run',
                       'void ()', 0, False, False, 0x401000,
                       '?run@@YIXXZ', internal=True)
        path = common.HOMM3_DIR / d.file
        with patch('homm3.retail_labels.source._base_authority_names',
                   return_value={'other': [('?other@@YIXXZ', 8)]}):
            fallback = banked_unemitted_names(path, [d], {('example', 0x1000)})
            rows, problems = [dict(channel='src-VA', rva=0x1000, size=8)], []
            taken = ir_bind('example', rows, {0x1000: d.mangled}, problems, fallback)
        self.assertEqual(rows[0]['joined'], d.mangled)
        self.assertEqual(taken, {d.mangled})
        self.assertTrue(any('missing body' in p for p in problems))
        self.assertEqual(banked_unemitted_names(
            path, [replace(d, internal=False)], {('example', 0x1000)}), {})


class AnonymousNamespaceIdentityTest(unittest.TestCase):
    clang = '??0t_initializer@?A0xCC6F802@@QAE@PAX0@Z'
    vc6 = r'??0t_initializer@?%Z:\tmp\lane\src\forcefeedback.cpp2829932257@@QAE@PAX0@Z'

    def test_constructor_parameter_reuses_class_and_namespace_scope(self):
        from homm3.retail_labels.source import vc6_function_name
        clang = '??0TTraits@?A0x123@@QAE@IPBUTTileProps@0?A0x123@@@Z'
        vc6 = r'??0TTraits@?%C:\src\rmg_terrain.cpp123@@QAE@IPBUTTileProps@01@@Z'
        self.assertEqual(vc6_function_name(clang, [vc6], 'rmg_terrain'), vc6)
        for wrong in (vc6.replace('@01@', '@02@'), vc6.replace('PBU', 'PAU'),
                      vc6.replace('TTileProps', 'TOtherProps')):
            self.assertIsNone(vc6_function_name(clang, [wrong], 'rmg_terrain'))
        self.assertIsNone(vc6_function_name(clang.replace('@0?A0x123', '@0?A0x456'),
                                            [vc6], 'rmg_terrain'))

    def test_namespace_encoding_requires_unique_module_and_exact_signature(self):
        from homm3.retail_labels.source import vc6_function_name
        self.assertEqual(vc6_function_name(self.clang, [self.vc6], 'forcefeedback'), self.vc6)
        header = self.vc6.replace('forcefeedback.cpp', 'forcefeedback.h')
        self.assertEqual(vc6_function_name(self.clang, [header], 'forcefeedback'), header)
        self.assertEqual(vc6_function_name('exact', ['exact'], 'example'), 'exact')
        for candidates in (
                [self.vc6.replace('forcefeedback.cpp', 'other.cpp')],
                [header.replace('forcefeedback.h', 'other.h')],
                [self.vc6.replace('PAX0', 'HH')],
                [self.vc6.replace('t_initializer', 'other')],
                [self.vc6.replace('cpp2829932257', 'cpp')],
                [self.vc6, self.vc6.replace('2829932257', '123')]):
            with self.subTest(candidates=candidates):
                self.assertIsNone(vc6_function_name(self.clang, candidates, 'forcefeedback'))
        self.assertIsNone(vc6_function_name('ordinary', [self.vc6], 'forcefeedback'))

    def test_back_reference_after_the_scope_may_differ(self):
        from homm3.retail_labels.source import vc6_function_name
        clang = '?mutexName@?A0xD71F6C0B@@YA?AVCString@@ABV1@@Z'
        vc6 = r'?mutexName@?%C:\Dev\MapDoc.cpp166062000@@YA?AVCString@@ABV2@@Z'
        self.assertEqual(vc6_function_name(clang, [vc6], 'MapDoc'), vc6)
        self.assertIsNone(vc6_function_name(clang, [vc6.replace('ABV2', 'AAV2')], 'MapDoc'))

    def test_a_retail_path_with_another_file_name_is_the_units_own(self):
        """A unit compiled from its retail path (config/retail/[<image>/]
        source-paths.tsv) carries retail's file name, which need not be ours."""
        from unittest.mock import patch
        from homm3.retail_labels import source
        clang = '??0TSplashWnd@?A0x262312FE@@QAE@PBD@Z'
        vc6 = r'??0TSplashWnd@?%C:\Dev\Heroes 3 Exp 2\Editor\Map Editor.cpp284242958@@QAE@PBD@Z'
        paths = {'mapeditor': r'c:\dev\heroes 3 exp 2\editor\map editor.cpp'}
        with patch.object(source, '_retail_source_paths', lambda: paths):
            self.assertEqual(source.vc6_function_name(clang, [vc6], 'MapEditor'), vc6)
            self.assertIsNone(source.vc6_function_name(clang, [vc6], 'MapDoc'))
            other = vc6.replace('Map Editor.cpp', 'Other Editor.cpp')
            self.assertIsNone(source.vc6_function_name(clang, [other], 'MapEditor'))
            datum = r'?g_splash@?%C:\Dev\Heroes 3 Exp 2\Editor\Map Editor.cpp284242958@@3HA'
            self.assertEqual(source.vc6_data_name('?g_splash@?A0x262312FE@@3HA', {datum},
                                                  'MapEditor'), datum)
            self.assertIsNone(source.vc6_data_name('?g_splash@?A0x262312FE@@3HA', {datum},
                                                   'MapDoc'))
        with patch.object(source, '_retail_source_paths', lambda: {}):
            self.assertIsNone(source.vc6_function_name(clang, [vc6], 'MapEditor'))

    def test_claim_and_object_join_share_the_same_resolution(self):
        from types import SimpleNamespace
        from unittest.mock import patch
        from homm3.match.source_ownership import claim_identity
        from homm3.retail_labels.source import ir_bind
        d = SimpleNamespace(file='src/forcefeedback.cpp', va=0x401000,
                            line=1, name='t_initializer::t_initializer',
                            mangled=self.clang, additional_instances=())
        claim = SimpleNamespace(kind='func', rva=0x1000, name=self.vc6)
        self.assertEqual(claim_identity([d], [claim]), [])
        claim.name = self.vc6.replace('forcefeedback.cpp', 'other.cpp')
        self.assertTrue(claim_identity([d], [claim]))
        rows, problems = [dict(channel='src-VA', rva=0x1000, size=8)], []
        with patch('homm3.retail_labels.source._base_authority_names',
                   return_value={'ctor': [(self.vc6, 8)]}):
            self.assertEqual(ir_bind('forcefeedback', rows, {0x1000: self.clang}, problems),
                             {self.vc6})
        self.assertEqual(rows[0]['joined'], self.vc6)
        self.assertEqual(problems, [])


class LabelGateTest(unittest.TestCase):
    def test_selftest(self):
        from homm3.retail_labels.source import selftest
        self.assertEqual(selftest(), [])

    def test_selftest_failure_is_reported_and_fails_build(self):
        import contextlib
        import io
        from unittest.mock import patch
        from homm3.retail_labels.source import main
        stderr = io.StringIO()
        with patch('homm3.retail_labels.source.run', return_value=([], [], [])), \
             patch('homm3.retail_labels.source.selftest', return_value=['broken control']), \
             contextlib.redirect_stderr(stderr):
            self.assertEqual(main(['--all']), 1)
        self.assertIn('SELFTEST BROKEN: broken control', stderr.getvalue())

    def test_unit_extraction_does_not_silence_fatal_problems(self):
        import contextlib
        import io
        from unittest.mock import patch
        from homm3.retail_labels.source import main
        with patch('homm3.retail_labels.source.run', return_value=([], [], ['(FATAL) conflict'])), \
             contextlib.redirect_stderr(io.StringIO()):
            self.assertEqual(main(['--unit', 'example']), 1)


class DataSpellingTest(unittest.TestCase):
    def test_clang_anonymous_scope_and_local_scope_bridge_to_vc6(self):
        from homm3.retail_labels.source import vc6_data_name
        clang = "_?names@?1??init@@YIXXZ@4PAVTAutoStrPtr@?A0x23B9B69E@@A"
        vc6 = r"_?names@?BC@??init@@YIXXZ@4PAVTAutoStrPtr@?%Z:\tmp\src\herodefs.cpp1919@@A"
        self.assertEqual(vc6_data_name(clang, {vc6}, "herodefs"), vc6)
        # The anonymous scope must be the owning unit's own source file.
        self.assertIsNone(vc6_data_name(clang, {vc6}, "spelldefs"))
        # Two candidates that agree once masked are ambiguous.
        twin = vc6.replace("?BC@??", "?8??")
        self.assertIsNone(vc6_data_name(clang, {vc6, twin}, "herodefs"))
        # Any other difference stays unbridged.
        self.assertIsNone(vc6_data_name(clang.replace("names", "other"), {vc6}, "herodefs"))

    def test_a_member_function_local_class_is_back_referenced_to_its_class(self):
        from homm3.retail_labels.source import vc6_data_name
        # TGUITown::_getPSprite's aSprites: clang scopes the local TSprites by
        # the function, VC6 back-references the function's own class scope.
        clang = "_?aItems@?1??get@TOwner@@ABEPBVX@@XZ@4PAUTItem@?1??12@ABEPBV3@XZ@A"
        vc6 = "_?aItems@?1??get@TOwner@@ABEPBVX@@XZ@4PAUTItem@2@A"
        self.assertEqual(vc6_data_name(clang, {vc6}, "owner"), vc6)
        self.assertIsNone(vc6_data_name(clang, {vc6, vc6.replace("@2@A", "@3@A")}, "owner"))
        # A type without a local scope on the clang side is not bridged so.
        plain = "_?aItems@?1??get@TOwner@@ABEPBVX@@XZ@4PAUTItem@@A"
        self.assertIsNone(vc6_data_name(plain, {vc6}, "owner"))

    def test_an_anonymous_class_recurring_in_the_type_is_back_referenced(self):
        from homm3.retail_labels.source import vc6_data_name
        # QuestLocation.cpp's reader table: member function pointers of a
        # class in the anonymous namespace
        clang = "?_s_apfnRead@TQuestReader@?A0x26A7BBC3@@0QBQ81?A0x26A7BBC3@@AEPAVTQuest@@XZB"
        vc6 = (r"?_s_apfnRead@TQuestReader@?%Z:\tmp\src\editor\QuestLocation.cpp472427463@@"
               "0QBQ812@AEPAVTQuest@@XZB")
        self.assertEqual(vc6_data_name(clang, {vc6}, "QuestLocation"), vc6)
        self.assertIsNone(vc6_data_name(clang, {vc6.replace("XZB", "XZA")}, "QuestLocation"))

    def test_a_namespace_scope_const_object_takes_its_bare_c_name(self):
        from homm3.retail_labels.source import vc6_data_name
        clang = "?castleGenerator2@?A0xC560F696@@3VTAbsoluteGeneratorTraits@?A0xC560F696@@B"
        self.assertEqual(vc6_data_name(clang, {"_castleGenerator2"}, "TownTypeTraits"),
                         "_castleGenerator2")
        # A non-const object keeps its decorated spelling.
        self.assertIsNone(vc6_data_name(clang[:-1] + "A", {"_castleGenerator2"}, "TownTypeTraits"))

    def test_const_array_in_an_anonymous_namespace_inside_a_named_one(self):
        from homm3.retail_labels.source import vc6_data_name
        scope = "?A0x9fe1a4ee619c54d6"
        name = f"?g_roeSpriteArchives@{scope}@ResourceManager@@3QBW4t_lod_id@{scope}@1@B"
        bare = "_g_roeSpriteArchives"
        unit = "resourcemanager"
        self.assertEqual(vc6_data_name(name, {bare}, unit), bare)
        self.assertIsNone(vc6_data_name(name, {"_g_abSpriteArchives"}, unit))
        self.assertIsNone(vc6_data_name(name[:-1] + "A", {bare}, unit))
        self.assertIsNone(vc6_data_name(name.replace("@@3", "@@2"), {bare}, unit))
        spelled = name.replace(scope, r"?%C:\Dev\Game\ResourceManager.cpp244546420")
        self.assertEqual(vc6_data_name(spelled, {bare}, unit), bare)
        self.assertIsNone(vc6_data_name(spelled, {bare}, "other"))

    def test_a_respelled_own_anonymous_scope_bridges_to_vc6(self):
        from homm3.retail_labels.source import vc6_data_name
        # retail_labels.data.own_anonymous_namespace respells every
        # occurrence of the TU's own namespace as its reviewed retail scope,
        # the recurrence in the datum's type included; VC6 back-references
        # that recurrence (FindDlg's TPatterns tables, h3maped)
        scope = r"?%C:\Dev\Heroes 3 Exp 2\Editor\FindDlg.cpp315515326@"
        claim = (f"_?akGenerator1Patterns@?1???0TPatterns@{scope}@QAE@XZ@4"
                 f"QBVTGenerator1Pattern@{scope}@B")
        vc6 = (f"_?akGenerator1Patterns@?1???0TPatterns@{scope}@QAE@XZ@4"
               "QBVTGenerator1Pattern@2@B")
        self.assertEqual(vc6_data_name(claim, {vc6}, "FindDlg"), vc6)
        self.assertIsNone(vc6_data_name(claim, {vc6}, "MapDoc"))
        self.assertIsNone(vc6_data_name(claim, {vc6.replace("Generator1", "Generator4")},
                                        "FindDlg"))
        # a namespace-scope const object of the respelled namespace takes
        # its bare C name (TownTypeTraits' castleGenerator1)
        scope = r"?%C:\Dev\Heroes 3 Exp 2\Editor\TownTypeTraits.cpp373414956@"
        claim = f"?castleGenerator1@{scope}@3VTAbsoluteGeneratorTraits@{scope}@B"
        self.assertEqual(vc6_data_name(claim, {"_castleGenerator1"}, "TownTypeTraits"),
                         "_castleGenerator1")
        # and a namespace-scope object of a class from the respelled
        # namespace: CampaignDoc's bonusWriter, a back-referenced type
        scope = r"?%C:\Dev\Heroes 3 Exp 2\CampaignEditor\CampaignDoc.cpp1959726197@"
        claim = f"?bonusWriter@{scope}@3VTScenarioStartingBonusWriter@{scope}@A"
        vc6 = f"?bonusWriter@{scope}@3VTScenarioStartingBonusWriter@1@A"
        self.assertEqual(vc6_data_name(claim, {vc6}, "CampaignDoc"), vc6)

    def test_data_spelling_bridges_a_respelled_own_anonymous_scope(self):
        from unittest.mock import patch
        from homm3 import model
        scope = r"?%C:\Dev\Heroes 3 Exp 2\Editor\FindDlg.cpp315515326@"
        claim = f"?g_table@{scope}@3PAVTPattern@{scope}@A"
        vc6 = f"?g_table@{scope}@3PAVTPattern@1@A"
        with patch.dict(model._EMITTED, {"FindDlg": {vc6}}):
            self.assertEqual(model.data_spelling(claim, "FindDlg"),
                             model.normalize_anon_ns_name(vc6, "FindDlg"))

    def test_a_local_class_in_a_local_static_s_type_loses_its_scope(self):
        from homm3.retail_labels.source import vc6_data_name
        clang = ("_?akBuildingTextRef@?1??InitializeTownTypeTraitsTable@@YAXXZ@4QAY0CJ@"
                 "$$CBUTBuildingTextRef@?1??1@YAXXZ@A")
        vc6 = ("_?akBuildingTextRef@?1??InitializeTownTypeTraitsTable@@YAXXZ@4QAY0CJ@"
               "$$CBUTBuildingTextRef@@A")
        self.assertEqual(vc6_data_name(clang, {vc6}, "TownTypeTraits"), vc6)

    def test_a_reference_to_a_const_object_takes_the_const_storage_class(self):
        from homm3.retail_labels.source import vc6_data_name
        vc6 = "?kCaptionStr@SNewCampaignDlgText@@3ABQBDB"
        self.assertEqual(vc6_data_name(vc6[:-1] + "A", {vc6}, "CampaignEditorText"), vc6)
        self.assertIsNone(vc6_data_name("?g@@3HA", {"?g@@3HB"}, "CampaignEditorText"))

    def test_a_static_of_an_inline_function_in_the_anonymous_namespace(self):
        from homm3.retail_labels.source import vc6_data_name
        clang = ("_?commandTexts@?1??getCommandTexts@?A0x2392511C@@YAABVTCommandTextMap@?A0x2392511C@@XZ"
                 "@4V2?A0x2392511C@@B")
        vc6 = (r"?commandTexts@?1??getCommandTexts@?%Z:\tmp\src\editor\MainFrame.cpp4422946@@"
               "YAABVTCommandTextMap@2@XZ@4V32@B")
        self.assertEqual(vc6_data_name(clang, {vc6}, "MainFrame"), vc6)
        self.assertIsNone(vc6_data_name(clang.replace("commandTexts", "other"), {vc6}, "MainFrame"))

    def test_type_back_reference_to_the_anonymous_scope(self):
        from homm3.retail_labels.source import vc6_data_name
        clang = "?lines@?A0xD01D01FD@@3VTLinesFunc@?A0xD01D01FD@@A"
        vc6 = r"?lines@?%Z:\tmp\src\editor\MapEditWnd.cpp1859@@3VTLinesFunc@1@A"
        self.assertEqual(vc6_data_name(clang, {vc6}, "MapEditWnd"), vc6)
        self.assertIsNone(vc6_data_name(clang.replace("TLinesFunc", "TOther"), {vc6}, "MapEditWnd"))

    def test_identifier_digits_do_not_make_sibling_statics_ambiguous(self):
        from homm3.retail_labels.source import vc6_data_name
        # FindDlg.cpp's dwelling tables differ only in a digit; the
        # inline-static digit mask must not let one match the other.
        def clang(n):
            return (f"_?akGenerator{n}Patterns@?1???0TPatterns@?A0x37362B30@@QAE@XZ"
                    f"@4QBVTGenerator{n}Pattern@?A0x37362B30@@B")

        def vc6(n):
            return (f"_?akGenerator{n}Patterns@?1???0TPatterns@?%Z:\\tmp\\src\\editor\\FindDlg.cpp1@@"
                    f"QAE@XZ@4QBVTGenerator{n}Pattern@2@B")
        candidates = {vc6(1), vc6(4)}
        self.assertEqual(vc6_data_name(clang(1), candidates, "FindDlg"), vc6(1))
        self.assertEqual(vc6_data_name(clang(4), candidates, "FindDlg"), vc6(4))
        # the right spelling missing, its sibling is still not this datum
        self.assertIsNone(vc6_data_name(clang(1), {vc6(4)}, "FindDlg"))
        inline = ("?akGenerator{n}Patterns@?1??get@?%Z:\\tmp\\src\\editor\\FindDlg.cpp1@@YAXXZ"
                  "@4V32@B")
        local = "_?akGenerator1Patterns@?1??get@?A0x37362B30@@YAXXZ@4V2?A0x37362B30@@B"
        self.assertEqual(vc6_data_name(local, {inline.format(n=1)}, "FindDlg"),
                         inline.format(n=1))
        self.assertIsNone(vc6_data_name(local, {inline.format(n=4)}, "FindDlg"))


if __name__ == '__main__':
    unittest.main()

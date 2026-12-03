"""Compile-only units must stay built without hiding independent retail bodies."""
import json
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

from homm3.build import configure


class CompileOnlyUnitsTest(unittest.TestCase):
    def setUp(self):
        self.root = Path(self.enterContext(tempfile.TemporaryDirectory()))
        self.enterContext(patch.object(configure, 'ROOT', self.root))
        self.unit = {'unit': 'hook', 'source': 'src/hook.cpp',
                     'flags': 'game', 'compare': False}
        (self.root / 'src').mkdir()
        (self.root / 'src/hook.cpp').write_text('void hook() {}\n')

    def test_compile_only_stays_in_build_and_link_but_not_comparison(self):
        configure.write_ninja({'game': ['/c']}, [self.unit])
        graph = (self.root / 'build.ninja').read_text()
        self.assertIn('build build/objdiff/base/hook.obj:', graph)
        self.assertIn('build objects: phony build/objdiff/base/hook.obj', graph)
        self.assertIn('build build/exe/HEROES3.candidate.EXE: link build/objdiff/base/hook.obj', graph)
        configure.write_objdiff({}, [self.unit, {'unit': 'ordinary'}])
        rows = json.loads((self.root / 'build/objdiff/objdiff.json').read_text())['units']
        self.assertEqual([row['name'] for row in rows], ['ordinary'])
        self.assertEqual(rows[0]['target_path'], './dummy.obj')

    def test_retail_compile_identity_reaches_the_compile_command(self):
        table = self.root / 'config/retail/source-paths.tsv'
        table.parent.mkdir(parents=True)
        table.write_text(
            'unit\tretail_source\tcompiled\tnumber\tevidence\n'
            'hook\tC:\\Dev\\Heroes 3 Exp 2\\Game\\ForceFeedback.cpp\t'
            '2000-09-01T01:26:05Z\t210603558\t0x6778c0\n')
        other = {'unit': 'other', 'source': 'src/hook.cpp', 'flags': 'game'}
        configure.write_ninja({'game': ['/c']}, [self.unit, other])
        graph = (self.root / 'build.ninja').read_text().replace('$\n', '')
        hook, rest = graph.split('build build/objdiff/base/other.obj:')[0], \
            graph.split('build build/objdiff/base/other.obj:')[1]
        self.assertIn("--out $out --src $in", graph)
        self.assertRegex(hook, r"retail = --retail-source "
                               r"'C:\\Dev\\Heroes 3 Exp 2\\Game\\ForceFeedback.cpp' +"
                               r"--compiled 967771565")
        self.assertRegex(hook, r"hook.obj: cl[^\n]*config/retail/source-paths.tsv")
        # A unit without a row is still compiled under a fixed spelling and
        # second: the checkout under retail's project root.
        self.assertRegex(rest.split('build ')[0],
                         r"retail = --retail-source "
                         r"'C:\\Dev\\Heroes 3 Exp 2\\src\\hook.cpp' +--compiled +967766400")

    def test_retail_compile_identity_must_name_a_unit(self):
        table = self.root / 'config/retail/source-paths.tsv'
        table.parent.mkdir(parents=True)
        table.write_text(
            'unit\tretail_source\tcompiled\tnumber\tevidence\n'
            'gone\tC:\\Dev\\Heroes 3 Exp 2\\Game\\ForceFeedback.cpp\t'
            '2000-09-01T01:26:05Z\t210603558\t0x6778c0\n')
        with self.assertRaisesRegex(SystemExit, 'names no manifest unit: gone'):
            configure.write_ninja({'game': ['/c']}, [self.unit])

    def test_cannot_hide_existing_retail_target(self):
        for side in ('target', 'normalized/target'):
            with self.subTest(side=side):
                target = self.root / 'build/objdiff' / side / 'hook.c.obj'
                target.parent.mkdir(parents=True, exist_ok=True)
                target.write_bytes(b'retail')
                with self.assertRaisesRegex(SystemExit, 'compile-only unit has a retail target'):
                    configure.write_objdiff({}, [self.unit])
                target.unlink()

    def test_compare_field_requires_boolean(self):
        for value in ('false', 0, None):
            with self.subTest(value=value), patch.object(configure.units_manifest, 'load',
                return_value={'flags': {'game': ['/c']}, 'unit': [dict(self.unit, compare=value)]}):
                with self.assertRaisesRegex(SystemExit, 'compare must be a boolean'):
                    configure.load_manifest()


if __name__ == '__main__':
    unittest.main()

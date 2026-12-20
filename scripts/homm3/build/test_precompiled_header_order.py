"""Readers of explicit and automatic precompiled headers wait for one writer."""
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

from homm3.build import configure


class PrecompiledHeaderOrderTest(unittest.TestCase):
    def setUp(self):
        self.root = Path(self.enterContext(tempfile.TemporaryDirectory()))
        self.enterContext(patch.object(configure, 'ROOT', self.root))
        (self.root / 'src').mkdir()
        for name in ('StdAfx', 'MainFrame', 'Army'):
            (self.root / f'src/{name}.cpp').write_text('#include "stdafx.h"\n')
        self.profiles = {'yc': ['/c', '/Ycapp/stdafx.h'], 'yu': ['/c', '/Yuapp/stdafx.h'],
                         'plain': ['/c']}
        self.units = [{'unit': 'StdAfx', 'source': 'src/StdAfx.cpp', 'flags': 'yc', 'compare': False},
                      {'unit': 'MainFrame', 'source': 'src/MainFrame.cpp', 'flags': 'yu'},
                      {'unit': 'Army', 'source': 'src/Army.cpp', 'flags': 'plain'}]

    def edge(self, graph, unit):
        return graph.split(f'build build/objdiff/base/{unit}.obj: cl ')[1].split('\n')[0]

    def test_reader_depends_on_the_creator(self):
        self.assertEqual(configure.precompiled_header_readers(self.profiles, self.units),
                         {'MainFrame': 'StdAfx'})
        configure.write_ninja(self.profiles, self.units)
        graph = (self.root / 'build.ninja').read_text().replace('$\n', '')
        self.assertIn('build/objdiff/base/StdAfx.obj', self.edge(graph, 'MainFrame'))
        self.assertNotIn('StdAfx.obj', self.edge(graph, 'Army'))
        self.assertNotIn('StdAfx.obj', self.edge(graph, 'StdAfx'))

    def test_first_source_owns_a_named_automatic_prefix(self):
        self.profiles.update(yx=["/c", "/FIstring", "/YXstring"], private=["/c", "/YX"])
        for unit in self.units:
            unit["flags"] = "private" if unit["unit"] == "Army" else "yx"
        # MainFrame precedes StdAfx in the project, even in reverse manifest order.
        configure.write_ninja(self.profiles, self.units)
        graph = (self.root / "build.ninja").read_text().replace('$\n    ', '')
        self.assertIn('MainFrame.obj | build/objdiff/base/MainFrame.pch: cl ', graph)
        self.assertIn('build/objdiff/base/MainFrame.pch', self.edge(graph, 'StdAfx'))
        self.assertNotIn('.pch', self.edge(graph, 'Army'))
        self.assertEqual(graph.count('--auto-pch MainFrame'), 2)

    def test_a_file_with_its_own_prefix_starts_a_new_writer(self):
        # Developer Studio's one .pch: Army replaces it, so the next file of
        # the common prefix writes it again and the one after reads that.
        self.profiles.update(yx=["/c", "/FIstring", "/YXstring"], private=["/c", "/YX"],
                             unforced=["/c", "/YXstring"])
        for name in ('Boat', 'Castle', 'Dock'):
            (self.root / f'src/{name}.cpp').write_text('#include "stdafx.h"\n')
        units = [{'unit': name, 'source': f'src/{name}.cpp', 'flags': flags}
                 for name, flags in (('Army', 'yx'), ('Boat', 'private'), ('Castle', 'yx'),
                                     ('Dock', 'yx'), ('MainFrame', 'unforced'),
                                     ('StdAfx', 'yx'))]
        retail = {u['unit']: type('P', (), {'source': 'C:\\Game\\' + u['unit'] + '.cpp'})
                  for u in units}
        self.assertEqual(configure.automatic_headers(self.profiles, units, retail),
                         {'Army': 'Army', 'Castle': 'Castle', 'Dock': 'Castle',
                          'StdAfx': 'StdAfx'})

    def test_reader_of_a_named_file_depends_on_its_creator(self):
        # A source of another project keeps that project's stdafx.h in its
        # text and reads this project's file.
        self.profiles['shared'] = ['/c', '/Yuother/stdafx.h', '/Fpapp_stdafx.pch']
        self.units.append({'unit': 'Shared', 'source': 'src/Army.cpp', 'flags': 'shared'})
        self.assertEqual(configure.precompiled_header_readers(self.profiles, self.units),
                         {'MainFrame': 'StdAfx', 'Shared': 'StdAfx'})
        self.profiles['shared'][2] = '/Fpnone_stdafx.pch'
        with self.assertRaises(SystemExit):
            configure.precompiled_header_readers(self.profiles, self.units)

    def test_reader_without_creator_is_an_error(self):
        with self.assertRaises(SystemExit):
            configure.precompiled_header_readers(self.profiles, self.units[1:])

    def test_two_creators_are_an_error(self):
        twice = self.units + [{'unit': 'Other', 'source': 'src/Army.cpp', 'flags': 'yc'}]
        with self.assertRaises(SystemExit):
            configure.precompiled_header_readers(self.profiles, twice)


if __name__ == '__main__':
    unittest.main()

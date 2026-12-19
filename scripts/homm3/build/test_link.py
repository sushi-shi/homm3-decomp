"""Link diagnostics must retain identities and vendor imports must be exact."""
import struct
import unittest
from pathlib import Path
from homm3.build.link import unresolved_symbols, link_succeeded, run_wine, main
from homm3.build.import_libraries import named_imports, export_table


class LinkDiagnosticsTest(unittest.TestCase):
    def test_requires_completed_clean_link(self):
        self.assertTrue(link_succeeded('', 0, True))
        for output, rc, exists in [
            ('', 1, True), ('', 124, True), ('', 0, False),
            ('a.obj : error LNK2001: unresolved external symbol missing', 0, True),
            ('a.obj : error LNK2005: duplicate', 0, True),
            ('a.obj : warning LNK4006: duplicate', 0, True),
            ('warning LNK4088: image being generated due to /FORCE', 0, True),
        ]:
            with self.subTest(output=output, rc=rc, exists=exists):
                self.assertFalse(link_succeeded(output, rc, exists))

    def _linked_response(self, argv, *, objects=None, image='game'):
        from contextlib import ExitStack, redirect_stdout
        from io import StringIO
        from pathlib import Path
        from tempfile import TemporaryDirectory
        from types import SimpleNamespace
        from unittest.mock import patch
        with TemporaryDirectory() as directory, ExitStack() as stack:
            root = Path(directory)
            output = root / 'game.exe'
            def run(command, cwd, env=None):
                output.write_bytes(b'linked executable')
                return '', 0
            patches = {
                'homm3.build.link.retail_clock': lambda: {'FAKETIME': 'retail'},
                'homm3.build.link.native_crt_linker': lambda link: link,
                'homm3.build.link.runtime_intact': lambda: True,
                'homm3.build.link.shutil.which': lambda _: 'wine',
                'homm3.build.link.msvc_dir': lambda: root,
                'homm3.build.link.find_ci': lambda parent, name: parent / name,
                'homm3.build.link.ensure_wineserver': lambda: None,
                'homm3.build.link.winepath_w': str,
                'homm3.build.link.collect_objs': lambda _: [root / 'game.obj'],
                'homm3.build.link.retail_inputs': lambda out, link, objs, merges=None: (
                    [root / 'b.obj', root / 'a.obj'],
                    [root / 'zlib.lib', root / 'victor.lib', root / 'Libraries.lib']),
                'homm3.build.link.run_wine': run,
                'homm3.build.resources.compile_resources':
                    lambda out: out.parent / 'heroes3.res',
                'homm3.core.common.load_image': lambda: (
                    SimpleNamespace(image_base=0x400000, data=b'retail'), None),
                'homm3.build.import_libraries.build_vendor_libraries':
                    lambda data, where: [where / 'binkw32.lib'],
            }
            for name, value in patches.items():
                stack.enter_context(patch(name, value))
            stack.enter_context(patch.dict('os.environ', {'WINEPREFIX': directory}))
            stack.enter_context(patch.dict('os.environ', {'HOMM3_IMAGE': image}))
            with redirect_stdout(StringIO()):
                self.assertEqual(main(['--out', str(output), *argv]), 0)
            self.assertEqual(output.with_suffix('.unresolved.txt').read_text(), '')
            return output.with_suffix('.objs.rsp').read_text()

    def test_native_runtime_uses_an_unchanged_copy_of_link(self):
        from tempfile import TemporaryDirectory
        from unittest.mock import patch
        from homm3.build import link
        with TemporaryDirectory() as directory, \
                patch.object(link, 'linker_runtime'), \
                patch.object(link, 'install_linker_runtime'), \
                patch.object(link, 'utc_wineserver'), \
                patch.object(link, 'run_wine', return_value=('native', 0)):
            original = Path(directory) / 'LINK.EXE'
            original.write_bytes(b'original')
            folder = Path(directory) / 'native-crt'
            folder.mkdir()
            (folder / link.NATIVE_CRT_LINKER).write_bytes(b'modified')
            staged = link.native_crt_linker(original, folder=folder)
            self.assertEqual(staged, folder / link.NATIVE_CRT_LINKER)
            self.assertEqual(staged.read_bytes(), b'original')

    def test_study_link_uses_game_libraries_and_real_startup(self):
        response = self._linked_response(['--study'])
        self.assertIn('/ENTRY:WinMainCRTStartup', response)
        self.assertIn('/OPT:NOREF', response)
        self.assertNotIn('/FORCE', response)
        for name in ('LIBCMT.LIB', 'LIBCPMT.LIB', 'binkw32.lib'):
            self.assertIn(name, response)

    def test_retail_link_follows_the_retail_line(self):
        response = self._linked_response([]).splitlines()
        self.assertNotIn('/NODEFAULTLIB', response)
        self.assertNotIn('/FORCE', response)
        self.assertFalse(any(line.startswith('/ENTRY') for line in response))
        for flag in ('/OPT:REF', '/NODEFAULTLIB:LIBC'):
            self.assertIn(flag, response)
        names = [line.strip('"').rsplit('/', 1)[-1] for line in response
                 if not line.startswith('/')]
        # objects in the given order, then the library line in retail order
        self.assertEqual(names[:3], ['b.obj', 'a.obj', 'heroes3.res'])
        self.assertEqual(names[3:5], ['version.lib', 'winmm.lib'])
        self.assertIn('binkw32.lib', names)
        # the library projects the game depends on close the line: retail's
        # import thunks lie ahead of victor's members, zlib's behind them
        self.assertEqual(names[-2:], ['victor.lib', 'zlib.lib'])
        self.assertLess(names.index('ifc20.lib'), names.index('victor.lib'))

    def test_line_table_keeps_its_order_and_needs_evidence(self):
        from pathlib import Path
        from tempfile import TemporaryDirectory
        from homm3.build.link import read_line
        with TemporaryDirectory() as directory:
            table = Path(directory) / 'link-line.tsv'
            table.write_text('# reviewed\nkind\tvalue\tevidence\n'
                             'library\tnafxcw.lib\tfirst\nlibrary\tzlib.lib\tsecond\n'
                             'merge\tLibraries.lib zlib.lib\tdependency\n'
                             'flag\t/OPT:REF\tno COMDAT kept\nlibpath\tbuild/mfc\tSP3\n')
            line = read_line(table)
            self.assertEqual(line.libraries, ['nafxcw.lib', 'zlib.lib'])
            self.assertEqual(line.merges, {'Libraries.lib': ['zlib.lib']})
            self.assertEqual((line.flags, line.libpaths), (['/OPT:REF'], ['build/mfc']))
            self.assertFalse(line.resources or line.vendor)
            for bad in ('library\tx.lib\t\n', 'object\tx.obj\twhy\n', 'merge\ta.lib\twhy\n'):
                table.write_text('kind\tvalue\tevidence\n' + bad)
                with self.subTest(bad=bad), self.assertRaises(ValueError):
                    read_line(table)

    def test_each_image_has_its_candidate_and_line(self):
        from unittest.mock import patch
        from homm3.build.link import candidate, retail_line, RETAIL_LIBRARIES
        self.assertEqual(candidate('game'), 'build/exe/HEROES3.candidate.EXE')
        self.assertEqual(candidate('h3maped'), 'build/h3maped/exe/h3maped.candidate.exe')
        game = retail_line('game')
        self.assertEqual(game.libraries, RETAIL_LIBRARIES)
        self.assertTrue(game.resources and game.vendor)
        with patch('homm3.build.link.HOMM3_DIR', Path('/nonexistent')):
            self.assertIsNone(retail_line('h3maped'))

    def test_editor_link_follows_its_reviewed_line(self):
        from pathlib import Path
        from unittest.mock import patch
        from homm3.build.link import LinkLine
        line = LinkLine(['nafxcw.lib', 'Libraries.lib', 'version.lib'], ['/OPT:REF'],
                        ['build/mfc-sp3/lib'], {'Libraries.lib': ['zlib.lib']})
        with patch('homm3.build.link.retail_line', lambda image=None: line), \
             patch.dict('os.environ', {'HOMM3_IMAGE': 'h3maped'}):
            response = self._linked_response([], image='h3maped').splitlines()
        names = [entry.strip('"').rsplit('/', 1)[-1] for entry in response
                 if not entry.startswith('/')]
        self.assertEqual(names, ['b.obj', 'a.obj', 'nafxcw.lib', 'Libraries.lib', 'version.lib'])
        self.assertIn('/OPT:REF', response)
        self.assertTrue(any(entry.startswith('/LIBPATH:') and 'mfc-sp3' in entry
                            for entry in response))
        self.assertNotIn('binkw32.lib', names)

    def test_timeout_does_not_accept_an_existing_executable(self):
        import subprocess
        import tempfile
        from pathlib import Path
        from unittest.mock import Mock, patch
        process = Mock(pid=12345)
        process.wait.side_effect = [subprocess.TimeoutExpired('wine', 1), 0]
        with tempfile.TemporaryDirectory() as directory:
            produced = Path(directory) / 'candidate.exe'
            produced.write_bytes(b'partial executable')
            with patch('homm3.build.link.subprocess.Popen', return_value=process), \
                 patch('homm3.build.link.os.getpgid', return_value=12345), \
                 patch('homm3.build.link.os.killpg') as kill:
                output, rc = run_wine(['wine'], directory)
            self.assertEqual(rc, 124)
            self.assertEqual(output, '')
            kill.assert_called_once()

    def test_rejects_force_override_before_starting_wine(self):
        from contextlib import redirect_stderr
        from io import StringIO
        for flag in ['/FORCE', '/force:unresolved', '-FORCE:MULTIPLE']:
            with redirect_stderr(StringIO()), self.assertRaises(SystemExit) as error:
                main(['--', flag])
            self.assertEqual(error.exception.code, 2)

    def test_decorated_and_c_symbols(self):
        output = '\n'.join([
            'a.obj : error LNK2001: unresolved external symbol "int g_value" (?g_value@@3HA)',
            'b.obj : error LNK2001: unresolved external symbol "int g_value" (?g_value@@3HA)',
            'b.obj : error LNK2001: unresolved external symbol __imp__GetTickCount@0',
        ])
        self.assertEqual(unresolved_symbols(output), ['?g_value@@3HA', '__imp__GetTickCount@0'])


def import_image():
    data = bytearray(0x600)
    data[:2] = b'MZ'
    struct.pack_into('<I', data, 0x3c, 0x80)
    data[0x80:0x84] = b'PE\0\0'
    struct.pack_into('<HH', data, 0x84, 0x14c, 1)
    struct.pack_into('<H', data, 0x94, 0xe0)
    struct.pack_into('<H', data, 0x98, 0x10b)
    struct.pack_into('<I', data, 0x98 + 28, 0x400000)
    struct.pack_into('<II', data, 0x98 + 104, 0x1000, 40)
    struct.pack_into('<4I', data, 0x178 + 8, 0x400, 0x1000, 0x400, 0x200)
    struct.pack_into('<5I', data, 0x200, 0x1040, 0, 0, 0x1080, 0x1060)
    struct.pack_into('<3I', data, 0x240, 0x10a0, 0x8000000b, 0)
    data[0x280:0x288] = b'TEST.dll'
    data[0x2a2:0x2ac] = b'_Export@4\0'
    return data


class ImportLibraryTest(unittest.TestCase):
    def test_fillers_put_each_name_at_its_hint(self):
        table = export_table({'_AIL_b@0': 2, '_AIL_d@4': 5})
        names = [name for name, _filler in table]
        self.assertEqual(names.index('_AIL_b@0'), 2)
        self.assertEqual(names.index('_AIL_d@4'), 5)
        self.assertEqual(names, sorted(names))
        cpp = export_table({'??0A@@QAE@XZ': 3, '?f@A@@QAEXXZ': 4}, prefix='?')
        self.assertTrue(all(name.startswith('?') for name, _filler in cpp))
        self.assertEqual([n for n, f in cpp if not f], ['??0A@@QAE@XZ', '?f@A@@QAEXXZ'])
        self.assertEqual(len(cpp), 5)
        with self.assertRaisesRegex(ValueError, 'ascending'):
            export_table({'a': 3, 'b': 1})

    def test_preserves_decoration_and_ordinals(self):
        self.assertEqual(named_imports(import_image()), {'TEST.dll': ['_Export@4', 11]})

    def test_missing_directory_terminator(self):
        data = import_image()
        struct.pack_into('<I', data, 0x98 + 108, 20)
        with self.assertRaisesRegex(ValueError, 'unterminated import directory'):
            named_imports(data)

    def test_unbacked_lookup(self):
        data = import_image()
        struct.pack_into('<I', data, 0x200, 0x3000)
        with self.assertRaisesRegex(ValueError, 'not file backed'):
            named_imports(data)


if __name__ == '__main__':
    unittest.main()


class PostLinkStepTest(unittest.TestCase):
    """`homm3 link --post-link`: the shipped image from LINK's candidate."""

    def _run(self, candidate: bytes, pinned: bytes, edits):
        from contextlib import redirect_stdout
        from io import StringIO
        from tempfile import TemporaryDirectory
        from types import SimpleNamespace
        from unittest.mock import patch
        from homm3.build import link
        with TemporaryDirectory() as directory:
            root = Path(directory)
            out = root / "HEROES3.candidate.EXE"
            out.write_bytes(candidate)
            exe = root / "HEROES3.EXE"
            exe.write_bytes(pinned)
            fake = SimpleNamespace(resolve_exe=lambda: exe, BUILD_EXE=exe)
            stdout = StringIO()
            with patch("homm3.core.common.resolve_exe", fake.resolve_exe), \
                    patch("homm3.core.post_link.read_edits", lambda: edits), \
                    redirect_stdout(stdout):
                self.assertEqual(link.main(["--out", str(out), "--post-link"]), 0)
            shipped = (root / "HEROES3.shipped.EXE").read_bytes()
        return shipped, stdout.getvalue()

    def test_applies_the_edits_and_reports_equality(self):
        from homm3.core.post_link import Edits
        edits = Edits(spans=[(4, b"\xeb", b"\x75")])
        shipped, text = self._run(b"MZ\0\0\x75\0", b"MZ\0\0\xeb\0", edits)
        self.assertEqual(shipped, b"MZ\0\0\xeb\0")
        self.assertIn("EQUALS", text)

    def test_reports_where_it_differs_and_rows_without_link_bytes(self):
        from homm3.core.post_link import Edits
        edits = Edits(spans=[(4, b"\xeb", b"\x75")])
        shipped, text = self._run(b"MZ\0\0\x90\0", b"MZ\0\0\xeb\0", edits)
        self.assertEqual(shipped, b"MZ\0\0\x90\0")
        self.assertIn("differs", text)
        self.assertIn("1 edit row(s) without LINK's bytes", text)

import subprocess
import tempfile
import threading
import time
import unittest
from pathlib import Path
from unittest.mock import patch

from homm3.core import clang
from homm3.core.clang import _fstream, _functional


class InputPathTests(unittest.TestCase):
    def test_cl_driver_keeps_source_paths_and_preceding_flags(self):
        import clang.cindex as cx
        source = '#if PROBE != 7\n#error lost option\n#endif\nint marker;\n'
        args = ['--driver-mode=cl', f'--target={clang.TARGET}', '/DPROBE=7']
        index = cx.Index.create()
        for path, extra in (('/Users/clang test/probe.cpp', []),
                            ('/Users/clang test/probe.cpp', ['/TP']),
                            ('/Users/clang test/probe.c', ['/TC']),
                            ('probe.cpp', []), (r'C:\src dir\probe.cpp', [])):
            with self.subTest(path=path, extra=extra):
                tu = clang.parse_source(index, path, [*args, *extra],
                                        unsaved_files=[(path, source)])
                self.assertEqual([str(d) for d in tu.diagnostics
                                  if d.severity >= cx.Diagnostic.Error], [])
                self.assertEqual(tu.spelling, path)
                self.assertIn('marker', [d.spelling for d in tu.cursor.get_children()])

    @unittest.skipUnless(clang.clang_bin(), 'clang unavailable')
    def test_ir_protects_the_filename_after_all_driver_flags(self):
        from types import SimpleNamespace
        from homm3.core.compiler_profile import arguments
        with tempfile.TemporaryDirectory(prefix='clang test ') as td:
            path = Path(td) / 'probe.c'
            path.write_text('extern "C" int marker() { return PROBE; }\n')
            profiles = SimpleNamespace(mirror=path.parent, for_source=lambda _: arguments(['/TP'], []))
            with patch.object(subprocess, 'run', wraps=subprocess.run) as run:
                ir = clang.emit_ir(path, ['/DPROBE=7'], profiles=profiles)
            # The host temporary directory need not itself start with /Users.
            self.assertEqual(run.call_args.args[0][-2:], ['--', str(path)])
            self.assertIn('@marker()', ir or '')
            self.assertIn('ret i32 7', ir)


class PublishTests(unittest.TestCase):
    """Concurrent clang tools share the generated include trees."""

    def populate_counted(self, calls):
        def populate(tmp):
            calls.append(tmp)
            time.sleep(0.05)
            (tmp / 'header.h').write_text('int x;\n')
        return populate

    def test_concurrent_regeneration_never_exposes_a_missing_tree(self):
        with tempfile.TemporaryDirectory() as tmp:
            destination = Path(tmp) / 'msvc-include'
            destination.mkdir()
            (destination / 'header.h').write_text('int old;\n')
            (destination / '.mirror-stamp').write_text('old\n')
            calls, misses, stop = [], [], threading.Event()

            def read():
                while not stop.is_set():
                    if not (destination / 'header.h').is_file():
                        misses.append(time.monotonic())
            reader = threading.Thread(target=read)
            reader.start()
            writers = [threading.Thread(target=clang._publish,
                                        args=(destination, 'new\n', self.populate_counted(calls)))
                       for _ in range(4)]
            for writer in writers:
                writer.start()
            for writer in writers:
                writer.join()
            stop.set()
            reader.join()
            self.assertEqual(len(calls), 1)  # the others waited and found it fresh
            self.assertEqual(misses, [])
            self.assertEqual((destination / '.mirror-stamp').read_text(), 'new\n')
            self.assertEqual((destination / 'header.h').read_text(), 'int x;\n')
            self.assertEqual(sorted(p.name for p in Path(tmp).iterdir()),
                             ['.msvc-include.lock', 'msvc-include'])

    def test_fresh_tree_is_not_rebuilt_and_fallback_swap_leaves_no_temporaries(self):
        with tempfile.TemporaryDirectory() as tmp:
            destination = Path(tmp) / 'msvc-include'
            calls = []
            clang._publish(destination, 'a\n', self.populate_counted(calls))
            clang._publish(destination, 'a\n', self.populate_counted(calls))
            self.assertEqual(len(calls), 1)
            with patch.object(clang, '_exchange', return_value=False):
                clang._publish(destination, 'b\n', self.populate_counted(calls))
            self.assertEqual(len(calls), 2)
            self.assertEqual((destination / '.mirror-stamp').read_text(), 'b\n')
            self.assertEqual(sorted(p.name for p in Path(tmp).iterdir()),
                             ['.msvc-include.lock', 'msvc-include'])

    def test_linked_toolchain_reuses_the_mirror(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp) / 'project'
            sdk = Path(tmp) / 'sdk'
            (sdk / 'include').mkdir(parents=True)
            (sdk / 'include/STDDEF.H').write_text('header\n')
            linked = Path(tmp) / 'toolchain'
            linked.symlink_to(sdk, target_is_directory=True)
            mirror = clang.mirror(root, linked)
            self.assertEqual((mirror / 'stddef.h').readlink(), sdk.resolve() / 'include/STDDEF.H')
            with patch.object(clang.tempfile, 'mkdtemp', side_effect=AssertionError):
                self.assertEqual(clang.mirror(root, linked), mirror)
                self.assertEqual(clang.mirror(root, sdk), mirror)

    def test_mirror_stamp_follows_the_header_source(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp) / 'project'
            first, second = Path(tmp) / 'vc6', Path(tmp) / 'vc4'
            for toolchain, text in ((first, 'vc6\n'), (second, 'vc4\n')):
                (toolchain / 'include').mkdir(parents=True)
                (toolchain / 'include/STDDEF.H').write_text(text)
            header = root / 'build/gen/msvc-include/stddef.h'
            stamp = root / 'build/gen/msvc-include/.mirror-stamp'
            self.assertEqual(clang.mirror(root, first), root / 'build/gen/msvc-include')
            self.assertEqual(header.read_text(), 'vc6\n')
            self.assertEqual(stamp.read_text().splitlines()[0],
                             str((first / 'include').resolve()))
            clang.mirror(root, second)
            self.assertEqual(header.read_text(), 'vc4\n')
            inode = stamp.stat().st_ino
            clang.mirror(root, second)
            self.assertEqual(stamp.stat().st_ino, inode)


class FstreamMirrorTests(unittest.TestCase):
    def test_flags_are_qualified_but_codecvt_calls_keep_their_identity(self):
        original = """openmode mode = in | out | trunc;
setstate(failbit);
_Pcvt->out(state, first, last, next);
_Pcvt -> in(state, first, last, next);
cvt . out(state, first, last, next);
ios_base::in;
"""
        expected = """openmode mode = ios_base::in | ios_base::out | ios_base::trunc;
setstate(ios_base::failbit);
_Pcvt->out(state, first, last, next);
_Pcvt -> in(state, first, last, next);
cvt . out(state, first, last, next);
ios_base::in;
"""
        self.assertEqual(_fstream(original), expected)
        self.assertEqual(_fstream(expected), expected)


class AlgorithmMirrorTests(unittest.TestCase):
    def test_helpers_visible_to_scalar_and_predicate_calls(self):
        import clang.cindex as cx
        source = """
// TEMPLATE FUNCTION sort
template<class T> inline
    void sort(T value) { _Sort_0(value); _Sort_0(value, 1); }
template<class T> inline
    void _Sort_0(T) {}
template<class T, class P> inline
    void _Sort_0(T, P) {}
template<class T> inline
    void another(T) {}
void probe() { sort(1); }
"""
        def errors(text):
            tu = cx.Index.create().parse(
                "test.cpp", args=["-std=c++98", "-fno-delayed-template-parsing"],
                unsaved_files=[("test.cpp", text)])
            return [d.spelling for d in tu.diagnostics if d.severity >= cx.Diagnostic.Error]

        self.assertTrue(errors(source))
        patched = clang.PATCHES["algorithm"](source)
        self.assertEqual(errors(patched), [])
        self.assertEqual(patched.count("void another("), 1)
        self.assertEqual(clang.PATCHES["algorithm"](patched), patched)


class FunctionalMirrorTests(unittest.TestCase):
    def test_dependent_argument_cast_instantiates(self):
        import clang.cindex as cx
        source = """
template<class _Bfn, class T>
typename _Bfn::second_argument_type boundValue(const T& value) {
    return _Bfn::second_argument_type(value);
}
struct Predicate { typedef bool second_argument_type; };
bool probe() { return boundValue<Predicate>(1); }
"""
        def errors(text):
            tu = cx.Index.create().parse(
                'probe.cpp', args=['-x', 'c++', '-std=c++98', '-fms-extensions'],
                unsaved_files=[('probe.cpp', text)])
            return [str(d) for d in tu.diagnostics if d.severity >= cx.Diagnostic.Error]
        self.assertTrue(errors(source))
        patched = _functional(source)
        self.assertEqual(errors(patched), [])
        self.assertEqual(_functional(patched), patched)


class ProjectPatchTests(unittest.TestCase):
    def test_patched_tree_links_other_files_and_leaves_the_original(self):
        original = "    __asm {\n      mov eax,[var]\n      lock inc [eax]\n    }\n" \
                   "       lock dec [eax]\n  #define X(var) __asm { lock inc [var] }\n"
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            tree = root / 'vendor/lib/include'
            tree.mkdir(parents=True)
            (tree / 'Rad.h').write_text(original)
            (tree / 'bink.h').write_text('#include "Rad.h"\n')
            plain = root / 'include'
            plain.mkdir()
            with patch.dict(clang.PROJECT_PATCHES,
                            {'vendor/lib/include/Rad.h': clang._sized_locked_operands}, clear=True):
                mirrored = clang.lowercase_include(tree, root)
                self.assertEqual(clang.lowercase_include(plain, root), plain)
            self.assertNotEqual(mirrored, tree)
            self.assertIn(root / 'build/gen', mirrored.parents)
            self.assertEqual((tree / 'Rad.h').read_text(), original)
            patched = (mirrored / 'Rad.h').read_text()
            self.assertIn('lock inc dword ptr [eax]', patched)
            self.assertIn('lock dec dword ptr [eax]', patched)
            self.assertIn('lock inc [var]', patched)  # macro operand keeps its spelling
            self.assertTrue((mirrored / 'bink.h').is_symlink())
            self.assertEqual((mirrored / 'bink.h').resolve(), (tree / 'bink.h').resolve())

    def test_sized_operands_assemble_under_clang(self):
        exe = clang.clang_bin()
        if not exe:
            self.skipTest('clang unavailable')
        source = ('void __inline locked(void* var) {\n  __asm {\n    mov eax,[var]\n'
                  '    lock inc [eax]\n  }\n}\n')
        with tempfile.TemporaryDirectory() as td:
            for text, ok in ((source, False), (clang._sized_locked_operands(source), True)):
                path = Path(td) / 'probe.cpp'
                path.write_text(text)
                completed = subprocess.run(
                    [exe, '--driver-mode=cl', f'--target={clang.TARGET}', '-fms-extensions',
                     f'-fms-compatibility-version={clang.MS_COMPATIBILITY_VERSION}',
                     '-fsyntax-only', str(path)], capture_output=True, text=True)
                self.assertEqual(completed.returncode == 0, ok, completed.stderr)


if __name__ == '__main__':
    unittest.main()

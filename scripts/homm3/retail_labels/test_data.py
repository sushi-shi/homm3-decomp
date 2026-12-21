import tempfile
import unittest
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

from homm3.retail_labels.data import _source_cursors, _uncached_declarations


class LocalDataTypesTest(unittest.TestCase):
    def test_source_walk_resolves_each_path_once_and_keeps_symlinked_bodies(self):
        def cursor(path, *children):
            return SimpleNamespace(location=SimpleNamespace(file=SimpleNamespace(name=str(path))),
                                   get_children=lambda: iter(children))

        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp).resolve()
            source = root / "probe.cpp"
            source.touch()
            alias = root / "linked.cpp"
            alias.symlink_to(source)
            child = cursor(alias)
            parent = cursor(alias, child)
            tu = SimpleNamespace(cursor=cursor(source, parent, cursor(root / "header.h")))
            with patch.object(Path, "resolve", autospec=True, side_effect=Path.resolve) as resolve:
                self.assertEqual(list(_source_cursors(tu, source)), [(parent, [child]), (child, [])])
                self.assertEqual(resolve.call_count, 2)

    def parse(self, source, header=None, directory='.'):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            path = root / directory / 'probe.cpp'
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text('#define DATA(x) __attribute__((annotate("data:" #x)))\n'
                            + source)
            if header is not None:
                (path.parent / 'dependency.h').write_text(header)
            profiles = SimpleNamespace(
                project=SimpleNamespace(root=root, image=SimpleNamespace(image_base=0x400000)),
                for_source=lambda _: ['-x', 'c++', '-std=c++98',
                                       '--target=i686-pc-windows-msvc', '-fms-extensions'],
                compiler_for_source=lambda _: 'msvc6.0')
            return _uncached_declarations(path, profiles)

    def test_same_named_local_statics_take_their_declaration_ranks(self):
        # libclang mangles every local static `?1?`; the rank is counted in
        # declaration order per function and name, unclaimed statics included
        facts, errors = self.parse('''
int f(int a) {
    DATA(0x00401000) static int x = 1;
    { { static int y = 2; a += y; } DATA(0x00401004) static int y = 3; a += y; }
    if (a) { DATA(0x00401008) static int x = 4; a += x; }
    return x;
}
int g() { DATA(0x0040100c) static int x = 5; return x; }
''')
        self.assertEqual(errors, [])
        self.assertEqual({rva: facts[rva]['name'] for rva in facts}, {
            0x1000: '_?x@?1??f@@YAHH@Z@4HA',
            0x1004: '_?y@?1??f@@YAHH@Z@4HA$DECL2',
            0x1008: '_?x@?1??f@@YAHH@Z@4HA$DECL2',
            0x100c: '_?x@?1??g@@YAHXZ@4HA'})

    def test_an_inline_functions_local_static_is_external(self):
        # cl gives the static of an externally visible inline function or
        # in-class method an external symbol (objecttype's imageCache,
        # retail 0x6aba80); libclang reports no linkage for it
        facts, errors = self.parse('''
struct C {
    static int& cache();
    int inClass() { DATA(0x00401004) static int y = 2; return y; }
};
inline int& C::cache() { DATA(0x00401000) static int x = 1; return x; }
inline int freeInline() { DATA(0x00401008) static int z = 3; return z; }
int use() { C c; return C::cache() + c.inClass() + freeInline(); }
''')
        self.assertEqual(errors, [])
        self.assertEqual({rva: (facts[rva]['name'], facts[rva]['internal'])
                          for rva in facts}, {
            0x1000: ('?x@?1??cache@C@@SAAAHXZ@4HA', False),
            0x1004: ('?y@?1??inClass@C@@QAEHXZ@4HA', False),
            0x1008: ('?z@?1??freeInline@@YAHXZ@4HA', False)})

    def test_a_non_inline_or_tu_local_functions_static_is_internal(self):
        facts, errors = self.parse('''
struct C { static int& cache(); };
int& C::cache() { DATA(0x00401000) static int x = 1; return x; }
static inline int fileInline() { DATA(0x00401004) static int y = 2; return y; }
namespace { struct D { int f() { DATA(0x00401008) static int z = 3; return z; } }; }
int use() { D d; return C::cache() + fileInline() + d.f(); }
''')
        self.assertEqual(errors, [])
        self.assertEqual(facts[0x1000]['name'], '_?x@?1??cache@C@@SAAAHXZ@4HA')
        self.assertEqual(facts[0x1004]['name'][:4], '_?y@')
        self.assertEqual(facts[0x1008]['name'][:4], '_?z@')
        self.assertTrue(all(fact['internal'] for fact in facts.values()))

    def test_own_anonymous_namespace_takes_the_canonical_identity(self):
        # clang hashes the checkout path (`?A0x7437D766`); the label carries
        # the path-derived identity reloc-aliases.tsv and every join use,
        # with no object to bridge it and when clang rejects another body
        import hashlib
        facts, errors = self.parse('''
namespace { DATA(0x00401000) int g_table[2] = { 1, 2 }; }
void broken() { missing(); }
int clean() { DATA(0x00401008) static int s = 1; return s; }
''', directory='src/Game')
        digest = hashlib.sha256(b'src/Game/probe.cpp').hexdigest()[:16]
        self.assertEqual(facts[0x1000]['name'], f'?g_table@?A0x{digest}@@3PAHA')
        self.assertTrue(any('missing' in error for error in errors))

    def test_header_anonymous_namespace_keeps_clangs_spelling(self):
        # VC6 names it after the header that opened it first; only the
        # emitting object can tell that spelling
        facts, _errors = self.parse('''
#include "dependency.h"
namespace { DATA(0x00401000) int g_table[2] = { 1, 2 }; }
''', 'namespace { int g_first; }\n', directory='src/Game')
        self.assertRegex(facts[0x1000]['name'], r'^\?g_table@\?A0x[0-9A-F]{8}@@3PAHA$')

    def test_unrelated_body_error_keeps_clean_local_type(self):
        facts, errors = self.parse('''
void broken() { missing(); }
void clean() { DATA(0x00401000) static int values[3] = { 1, 2, 3 }; }
''')
        self.assertEqual(facts[0x1000]['size'], 12)
        self.assertEqual(facts[0x1000]['type'], 'int[3]')
        self.assertTrue(any('missing' in error for error in errors))

    def test_error_in_own_body_withholds_its_declaration_only(self):
        facts, errors = self.parse('''
void broken() { DATA(0x00401000) static int values[3] = { 1, 2, 3 }; missing(); }
void clean() { DATA(0x00402000) static short values[2] = { 4, 5 }; }
''')
        self.assertNotIn(0x1000, facts)
        self.assertEqual(facts[0x2000]['size'], 4)
        self.assertTrue(errors)

    def test_header_error_does_not_certify_local_types(self):
        facts, errors = self.parse('''
#include "dependency.h"
void clean() { DATA(0x00401000) static int values[3] = { 1, 2, 3 }; }
''', 'struct Broken { Unknown value; };\n')
        self.assertFalse(facts)
        self.assertTrue(errors)

    def test_sdk_inline_asm_operand_keeps_source_local_type(self):
        facts, errors = self.parse('''
#include "dependency.h"
void clean() { DATA(0x00401000) static int values[3] = { 1, 2, 3 }; }
''', '''inline void increment(void* value) {
    __asm {
        mov eax, [value]
        lock inc [eax]
    }
}
''')
        self.assertEqual(facts[0x1000]['size'], 12)
        self.assertTrue(any("ambiguous operand size" in error for error in errors))

    def test_signature_error_does_not_certify_local_types(self):
        facts, errors = self.parse('''
void broken(Unknown value) {}
void clean() { DATA(0x00401000) static int values[3] = { 1, 2, 3 }; }
''')
        self.assertFalse(facts)
        self.assertTrue(errors)

    def test_clean_declaration_remains_source_owned(self):
        facts, errors = self.parse('''
void clean() { DATA(0x00401000) static unsigned char values[5] = { 1 }; }
''')
        self.assertFalse(errors)
        self.assertEqual(facts[0x1000]['size'], 5)
        self.assertTrue(facts[0x1000]['source'].startswith('probe.cpp:'))

    def test_header_static_redeclaration_keeps_typed_address_metadata(self):
        facts, errors = self.parse('''
#include "dependency.h"
namespace std { DATA(0x00401000) extern Init init; }
''', 'namespace std { struct Init { Init(); }; static Init init; }\n')
        self.assertFalse(errors)
        self.assertEqual(facts[0x1000]['size'], 1)
        self.assertTrue(facts[0x1000]['internal'])
        self.assertTrue(facts[0x1000]['defined'])
        self.assertEqual(facts[0x1000]['name'], '_init')

    def test_extern_without_a_definition_does_not_claim_storage(self):
        facts, errors = self.parse('DATA(0x00401000) extern int elsewhere;\n')
        self.assertFalse(errors)
        self.assertFalse(facts[0x1000]['defined'])

    def test_comment_before_unannotated_redeclaration_is_not_an_address(self):
        facts, errors = self.parse('''
static int value;
// DATA(0x00401000)
extern int value;
''')
        self.assertFalse(errors)
        self.assertFalse(facts)

    def test_static_in_anonymous_namespace_takes_cl_c_name(self):
        # cl 12 names `static` data in a source file's anonymous namespace
        # `_name` (retail rmg.obj); without `static` the scope stays mangled.
        facts, errors = self.parse('''
namespace {
DATA(0x00401000) static const int table[4] = { 2, 0, 3, 1 };
DATA(0x00402000) int plain[2] = { 1, 2 };
}
namespace named { DATA(0x00403000) static int inner = 1; }
DATA(0x00404000) static int fileStatic = 1;
''')
        self.assertFalse(errors)
        self.assertEqual(facts[0x1000]['name'], '_table')
        self.assertIn('?A0x', facts[0x2000]['name'])
        self.assertEqual(facts[0x3000]['name'], '_inner')
        self.assertEqual(facts[0x4000]['name'], '_fileStatic')


class StaticGuardExtentTest(unittest.TestCase):
    def test_adjacent_local_static_guards_own_one_byte_each(self):
        from homm3.retail_labels.source import scan_file
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / 'probe.cpp'
            path.write_text("""
DATA_COMPGEN_GUARD(0x00698b98, firstGuard, first)
DATA_COMPGEN_GUARD(0x00698b99, secondGuard, second)
DATA_COMPGEN_GUARD(0x00698b9a, thirdGuard, third)
""")
            rows = scan_file(path, set())
        self.assertEqual([(r['rva'], r['size']) for r in rows],
                         [(0x298b98, 1), (0x298b99, 1), (0x298b9a, 1)])


if __name__ == '__main__':
    unittest.main()

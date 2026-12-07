"""Source-owned Mac DATA claims retained in registered C++ fragments."""
from hashlib import sha256
from pathlib import Path
import tempfile
import unittest

from homm3.mac.source import SourceError, load_data


class TestFragmentData(unittest.TestCase):
    def test_qualified_initializer_preserves_owner_and_requires_emitted_symbol(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            (root / "config/mac").mkdir(parents=True)
            (root / "config/units.toml").write_text("")
            (root / "src").mkdir()
            declaration = "DATA(0x00400100) int Town::values[2] = {3, 7};"
            (root / "src/owner.cpp").write_text(declaration + "\n")
            manifest = root / "config/mac/data.toml"
            body = f'''[[data]]
retail_va = 0x00400100
source = "src/owner.cpp"
mac_section = 1
mac_offset = 0x40
mac_size = 8
sha256 = "{sha256(bytes(8)).hexdigest()}"
evidence = "Complete reviewed static-member initializer and consumer."
'''
            manifest.write_text(body)
            with self.assertRaisesRegex(SourceError, "needs its emitted mac_symbol"):
                load_data(root)
            manifest.write_text(body + 'mac_symbol = "values__4Town"\n')
            pair, = load_data(root)
            self.assertEqual(pair.name, "Town::values")
            self.assertEqual(pair.mac_symbol, "values__4Town")
            self.assertEqual(pair.definition, "int Town::values[2] = {3, 7};")
            self.assertFalse(pair.declaration_only)
            manifest.write_text(body + 'mac_symbol = "values__4Town"\n'
                                + 'declaration_only = true\n')
            pair, = load_data(root)
            self.assertEqual(pair.definition, "")
            self.assertTrue(pair.declaration_only)

    def test_initialized_pointer_definition_binds_by_name(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            (root / "config/mac").mkdir(parents=True)
            (root / "config/units.toml").write_text("")
            (root / "src").mkdir()
            (root / "src/owner.cpp").write_text("DATA(0x00400200) font* smallFont = NULL;\n")
            (root / "config/mac/data.toml").write_text(f'''[[data]]
retail_va = 0x00400200
source = "src/owner.cpp"
mac_section = 1
mac_offset = 0x40
mac_size = 4
sha256 = "{sha256(bytes(4)).hexdigest()}"
evidence = "A pointer global defined with an explicit null initializer."
''')
            pair, = load_data(root)
            self.assertEqual(pair.name, "smallFont")
            self.assertEqual(pair.definition, "font* smallFont = NULL;")

    def test_external_scalar_reference_uses_storage_without_copying_initializer(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            (root / "config/mac").mkdir(parents=True)
            (root / "config/units.toml").write_text("")
            (root / "src").mkdir()
            owner = root / "src/owner.cpp"
            manifest = root / "config/mac/data.toml"
            body = f'''[[data]]
retail_va = 0x00400100
source = "src/owner.cpp"
mac_section = 1
mac_offset = 0x40
mac_size = 4
sha256 = "{sha256(bytes(4)).hexdigest()}"
evidence = "Reviewed reference storage and its retained consumer."
'''
            manifest.write_text(body + 'declaration_only = true\n')
            for declaration, expected in (
                ("int& context = backing;", "extern int& context;"),
                ("const int & context = backing;", "extern const int & context;"),
                ("extern int& context;", "extern int& context;"),
            ):
                with self.subTest(declaration=declaration):
                    owner.write_text("DATA(0x00400100) " + declaration)
                    pair, = load_data(root)
                    self.assertEqual(pair.name, "context")
                    self.assertEqual(pair.mac_symbol, "context")
                    self.assertEqual(pair.definition, expected)
                    self.assertTrue(pair.declaration_only)
                    self.assertFalse(pair.read_only)
            for declaration in ("int&& context = backing;", "int& context();"):
                with self.subTest(declaration=declaration):
                    owner.write_text("DATA(0x00400100) " + declaration)
                    with self.assertRaisesRegex(SourceError, "unsupported Mac data definition"):
                        load_data(root)
            # Address binding does not establish an initializer byte match.
            owner.write_text("DATA(0x00400100) int& context = backing;")
            manifest.write_text(body)
            with self.assertRaisesRegex(SourceError, "unsupported Mac data definition"):
                load_data(root)

    def test_registered_file_scope_const_table_and_duplicate_rejection(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            (root / "config/mac").mkdir(parents=True)
            (root / "config/units.toml").write_text("")
            (root / "config/source").mkdir(parents=True)
            (root / "src").mkdir()
            (root / "include/inline").mkdir(parents=True)
            owner = root / "src/owner.cpp"
            owner.write_text('#include "../include/inline/table.inl"\n')
            fragment = root / "include/inline/table.inl"
            fragment.write_text(
                "DATA(0x00400100) static const int table[3] = {1, 2, 3};\n")
            registry = root / "config/source/header-fragments.toml"
            registry.write_text('''[[fragments]]
fragment = "include/inline/table.inl"
owner = "src/owner.cpp"
evidence = "The literal include retains the canonical table definition."
''')
            (root / "config/mac/data.toml").write_text(f'''[[data]]
retail_va = 0x00400100
source = "src/owner.cpp"
mac_section = 1
mac_offset = 0x40
mac_size = 12
sha256 = "{sha256(bytes(12)).hexdigest()}"
evidence = "Pinned source-owned table and TOC destination."
''')

            pair, = load_data(root)
            self.assertEqual(pair.name, "table")
            self.assertTrue(pair.read_only)
            self.assertIn("static const int table[3]", pair.definition)

            owner.write_text(owner.read_text() +
                             "DATA(0x00400100) static const int duplicate[3] = {1, 2, 3};\n")
            with self.assertRaisesRegex(SourceError, "expected one DATA"):
                load_data(root)

            owner.write_text('void f() {\n#include "../include/inline/table.inl"\n}\n')
            with self.assertRaises(SourceError):
                load_data(root)

            owner.write_text('#include "../include/inline/table.inl"\n')
            registry.unlink()
            with self.assertRaisesRegex(SourceError, "expected one DATA"):
                load_data(root)

    def test_function_owned_mutable_initializer_and_owner_guards(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            (root / "config/mac").mkdir(parents=True)
            (root / "config/units.toml").write_text("")
            (root / "src").mkdir()
            owner = root / "src/owner.cpp"
            body = "VA(0x00400200, 32)\nvoid f() {\n%s\n}\n"
            declaration = "DATA(0x00400100) static int towers[4] = {3,7,0,6};"
            owner.write_text(body % declaration)
            manifest = root / "config/mac/data.toml"
            manifest.write_text(f'''[[data]]
retail_va = 0x00400100
owner_va = 0x00400200
source = "src/owner.cpp"
mac_section = 1
mac_offset = 0x40
mac_size = 16
sha256 = "{sha256(bytes(16)).hexdigest()}"
evidence = "Reviewed mutable local static array, complete payload and owner."
''')
            pair, = load_data(root)
            self.assertEqual(pair.local_owner_va, 0x00400200)
            self.assertEqual(pair.mac_symbol, "towers")
            self.assertFalse(pair.read_only)
            self.assertEqual(pair.definition, "")
            self.assertEqual(pair.name, "f::towers")
            owner.write_text("void f() {\n" + declaration + "\n}\n"
                             "VA(0x00400200, 32)\nDC_ADDRESS(0x230, 16)\n"
                             "MAC_ADDRESS(0x120, 24) // native span\nvoid f();\n")
            self.assertEqual(load_data(root)[0].name, "f::towers")
            with owner.open("a") as out:
                out.write("void f(int x) {}\n")
            with self.assertRaisesRegex(SourceError, "one definition"):
                load_data(root)
            owner.write_text(body % declaration.replace("static ", ""))
            with self.assertRaisesRegex(SourceError, "canonical static initializer"):
                load_data(root)
            owner.write_text(body % declaration.replace(" = {3,7,0,6}", ""))
            with self.assertRaisesRegex(SourceError, "unsupported Mac data definition"):
                load_data(root)
            owner.write_text(declaration + "\n" + body % "")
            with self.assertRaisesRegex(SourceError, "outside its claimed function owner"):
                load_data(root)
            owner.write_text(body % declaration)
            manifest.write_text(manifest.read_text() + 'mac_symbol = "towers$7"\n')
            with self.assertRaisesRegex(SourceError, "counters must not be pinned"):
                load_data(root)


    def _scoped_root(self, directory, source, extra=""):
        root = Path(directory)
        (root / "config/mac").mkdir(parents=True)
        (root / "config/units.toml").write_text("")
        (root / "src").mkdir()
        (root / "src/owner.cpp").write_text(source)
        (root / "config/mac/data.toml").write_text(f'''[[data]]
retail_va = 0x00400100
source = "src/owner.cpp"
mac_section = 1
mac_offset = 0x40
mac_size = 8
sha256 = "{sha256(bytes(8)).hexdigest()}"
evidence = "Reviewed storage and its retained consumer."
''' + extra)
        return root

    def test_unnamed_namespace_storage_requires_its_emitted_symbol(self):
        source = ("namespace Owner {\nnamespace {\n"
                  "DATA(0x00400100)\nint table[2] = {\n    1, 2\n};\n}\n}\n")
        with tempfile.TemporaryDirectory() as directory:
            root = self._scoped_root(directory, source, "declaration_only = true\n")
            with self.assertRaisesRegex(SourceError, "needs its emitted mac_symbol"):
                load_data(root)
        symbol = "table__Q25Owner19@unnamed@owner_cpp@"
        with tempfile.TemporaryDirectory() as directory:
            root = self._scoped_root(directory, source, "declaration_only = true\n"
                                     f'mac_symbol = "{symbol}"\n')
            pair, = load_data(root)
            self.assertEqual(pair.name, "Owner::(anonymous namespace)::table")
            self.assertEqual(pair.mac_symbol, symbol)
            self.assertTrue(pair.declaration_only)
        # Function-local and template scopes stay closed.
        for scoped in ("void f() {\nDATA(0x00400100) static int table[2];\n}\n",
                       "template <class T> struct S {\nDATA(0x00400100) static int table[2];\n};\n"):
            with self.subTest(scoped=scoped), tempfile.TemporaryDirectory() as directory:
                root = self._scoped_root(directory, scoped, 'mac_symbol = "table"\n')
                with self.assertRaisesRegex(SourceError, "local or template scope"):
                    load_data(root)

    def test_claim_annotation_before_a_namespace_is_not_its_declarator(self):
        source = ("VA_COMPGEN(0x00400000, 0x14, VBASE_DTOR, stream)\n\n"
                  "namespace Owner {\nDATA(0x00400100) int table[2] = {1, 2};\n}\n")
        with tempfile.TemporaryDirectory() as directory:
            root = self._scoped_root(directory, source, 'mac_symbol = "table__5Owner"\n')
            pair, = load_data(root)
            self.assertEqual(pair.name, "Owner::table")

    def test_same_tu_storage_admits_only_a_spelled_zero_initializer(self):
        extra = "same_tu_definition = true\nsame_tu_array = true\n"
        for declaration in ("int table[2];", "int table[2] = {0};", "int table[2] = {};"):
            with self.subTest(declaration=declaration), tempfile.TemporaryDirectory() as directory:
                root = self._scoped_root(directory, "DATA(0x00400100) " + declaration + "\n", extra)
                pair, = load_data(root)
                self.assertEqual(pair.name, "table")
                self.assertTrue(pair.same_tu_definition)
        with tempfile.TemporaryDirectory() as directory:
            root = self._scoped_root(directory, "DATA(0x00400100) int table[2] = {1, 2};\n", extra)
            with self.assertRaisesRegex(SourceError, "unsupported Mac data definition"):
                load_data(root)

if __name__ == "__main__":
    unittest.main()

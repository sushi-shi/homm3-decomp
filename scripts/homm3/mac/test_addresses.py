"""Source MAC_ADDRESS claims, the Mac function tables and parity accounting."""
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

from homm3.mac import addresses, tables
from homm3.mac.pef import Section


def scan(text: str, path: str = "src/unit.cpp"):
    return addresses.scan_text(text, path)


class FakePEF:
    def __init__(self, size: int = 0x1000):
        self.size = size

    def section(self, index):
        return Section(index, 0 if index == 0 else 2, 0, self.size, self.size, self.size)

    def code(self, section, offset, size):
        if section != 0 or offset % 4 or size % 4 or offset + size > self.size:
            raise ValueError("invalid code span")
        return bytes(size)


def write_tables(root: Path, functions=(), runtime=(), aliases=(), dispositions=(), glue=(),
                 owner="msl_c", call_kind="direct"):
    config = root / "config/mac"
    config.mkdir(parents=True, exist_ok=True)
    (config / "functions.tsv").write_text(
        "offset\tsize\n" + "".join(f"0x{o:x}\t0x{s:x}\n" for o, s in functions))
    (config / "runtime-map.tsv").write_text(
        "offset\tname\towner\tcall_kind\tevidence\n"
        + "".join(f"0x{o:x}\t{n}\t{owner}\t{call_kind}\treviewed\n" for o, n in runtime))
    (config / "runtime-aliases.tsv").write_text(
        "offset\tname\tevidence\n" + "".join(f"0x{o:x}\t{n}\tfolded\n" for o, n in aliases))
    (config / "glue-map.tsv").write_text(
        "offset\tname\tlibrary\n" + "".join(f"0x{o:x}\t{n}\t{lib}\n" for o, n, lib in glue))
    (config / "dispositions.tsv").write_text(
        "identity\tdisposition\tevidence\n"
        + "".join(f"{i}\t{d}\t{e}\n" for i, d, e in dispositions))


class TestMacAddressScan(unittest.TestCase):
    def test_tree_scan_cache_tracks_file_contents(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            (root / "src").mkdir()
            (root / "include").mkdir()
            source = root / "src/unit.cpp"
            source.write_text("\n\nVA(0x004d8720, 0x568) MAC_ADDRESS(0x0f3fe4, 0x568)\n"
                              "void hero::initialize(short id)\n{\n}\n")
            first = addresses.scan(root)
            self.assertTrue((root / "build/gen/cache/mac-address-scan.pickle").is_file())
            with patch.object(addresses, "scan_text", side_effect=AssertionError("rescanned")):
                self.assertEqual(addresses.scan(root), first)
            self.assertEqual(first[0][0].line, 3)
            source.write_text(source.read_text().replace("0x0f3fe4", "0x0f3fe8"))
            changed = addresses.scan(root)
            self.assertEqual(changed[0][0].offset, 0x0f3fe8)
            claims, windows, _ = addresses.scan_text(source.read_text(), "src/unit.cpp")
            self.assertEqual(changed[:2], (claims, windows))

    def test_same_line_claim_pairs_with_its_va(self):
        claims, windows, problems = scan(
            "VA(0x004d8720, 0x568) MAC_ADDRESS(0x0f3fe4, 0x568)  // dc 0x1\n"
            "void hero::initialize(short id)\n{\n}\n")
        self.assertEqual(problems, [])
        self.assertEqual(claims[0].identity, "va:0x004d8720")
        self.assertEqual((claims[0].offset, claims[0].size), (0xf3fe4, 0x568))
        self.assertIs(windows[0].mac, claims[0])
        self.assertEqual(windows[0].label, "hero::initialize")

    def test_standalone_claim_owns_following_definition(self):
        claims, _, problems = scan(
            "// helper comment\n"
            "MAC_ADDRESS(0x0f1db4, 0x294)\n"
            "static unsigned char initializeMoveConstants()\n{\n    return 1;\n}\n")
        self.assertEqual(problems, [])
        self.assertEqual(claims[0].identity,
                         "source:src/unit.cpp:initializeMoveConstants()")

    def test_standalone_claim_accepts_comparison_operator(self):
        claims, _, problems = scan(
            "MAC_ADDRESS(0x100, 0x10)\n"
            "bool Tile::operator==(const Tile* other) const\n{\n    return true;\n}\n")
        self.assertEqual(problems, [])
        self.assertEqual(claims[0].label, "Tile::operator==")

    def test_overloads_have_distinct_identities(self):
        claims, _, problems = scan(
            "MAC_ADDRESS(0x100, 0x10)\nint f(int value)\n{\n    return value;\n}\n"
            "MAC_ADDRESS(0x110, 0x10)\nint f(long value)\n{\n    return 1;\n}\n")
        self.assertEqual(problems, [])
        self.assertEqual(len({claim.identity for claim in claims}), 2)
        self.assertEqual(addresses.claim_problems(claims), [])

    def test_duplicate_identity_and_overlap_fail(self):
        claims, _, problems = scan(
            "VA(0x00401000, 0x10) MAC_ADDRESS(0x100, 0x20)\nvoid a()\n{\n}\n")
        claims += scan("VA(0x00401000, 0x10) MAC_ADDRESS(0x110, 0x20)\nvoid a()\n{\n}\n",
                       "src/other.cpp")[0]
        found = addresses.claim_problems(claims)
        self.assertTrue(any("2 Mac address claims" in item for item in found))
        self.assertTrue(any("overlaps" in item for item in found))

    def test_functions_only(self):
        _, _, problems = scan("MAC_ADDRESS(0x100, 0x10)\nint g_table[4] = { 0 };\n")
        self.assertTrue(any("functions only" in item for item in problems))
        _, _, problems = scan("MAC_ADDRESS(0x100, 0x10)\nint g_value;\n")
        self.assertTrue(any("functions only" in item for item in problems))

    def test_orphan_and_misplaced_claims_fail(self):
        _, _, problems = scan("void f()\n{\n}\nMAC_ADDRESS(0x100, 0x10)\n")
        self.assertTrue(any("orphan" in item for item in problems))
        _, _, problems = scan("MAC_ADDRESS(0x100, 0x10)\nVA(0x00401000, 0x10)\nvoid f()\n{\n}\n")
        self.assertTrue(any("after the VA" in item for item in problems))
        _, _, problems = scan("class C {\nMAC_ADDRESS(0x100, 0x10)\npublic:\n    C(int x) : m(x) {}\n};\n")
        self.assertTrue(any("access label" in item for item in problems))
        _, _, problems = scan("int x = 1; MAC_ADDRESS(0x100, 0x10)\nvoid f()\n{\n}\n")
        self.assertTrue(any("annotation block" in item for item in problems))

    def test_separate_lines_pair_across_dc_and_comments(self):
        claims, windows, problems = scan(
            "VA(0x00401000, 0x10)\n// symbol evidence\n"
            "DC_ADDRESS(0x80, 8)\nMAC_ADDRESS(0x100, 0x10)\nvoid f() {}\n"
            "VA_COMPGEN(0x00402000, 0x10, STATIC_CTOR, g_object)\n"
            "MAC_COMPGEN_ADDRESS(0x200, 0x10, STATIC_CTOR, g_object)\n")
        self.assertEqual(problems, [])
        self.assertEqual([c.windows_va for c in claims], [0x401000, 0x402000])
        self.assertEqual(windows[0].label, 'f')

    def test_separate_lines_preserve_generated_kind_and_owner_checks(self):
        for mac in ('MAC_ADDRESS(0x100, 0x10)',
                    'MAC_COMPGEN_ADDRESS(0x100, 0x10, STATIC_CTOR, wrong)'):
            _, _, problems = scan(
                'VA_COMPGEN(0x00401000, 0x10, STATIC_CTOR, g_object)\n' + mac + '\n')
            self.assertTrue(problems)

    def test_separate_lines_do_not_pair_across_a_definition_or_directive(self):
        for boundary in ('void first() {}', '#endif'):
            claims, _, problems = scan(
                'VA(0x00401000, 0x10)\n' + boundary + '\n'
                'MAC_ADDRESS(0x100, 0x10)\nvoid second() {}\n')
            self.assertEqual(problems, [])
            self.assertIsNone(claims[0].windows_va)

    def test_generated_blocks_do_not_capture_a_later_standalone_helper(self):
        claims, _, problems = scan(
            'VA_COMPGEN(0x00401000, 0x10, STATIC_CTOR, g_object)\n\n'
            '// An authored helper, expanded on Windows.\n'
            'DC_ADDRESS(0x80, 8)\nMAC_ADDRESS(0x100, 0x10)\nvoid helper() {}\n')
        self.assertEqual(problems, [])
        self.assertIsNone(claims[0].windows_va)

    def test_editor_claims_stay_outside_a_mac_pairing(self):
        # Editor VA_AT/VA_COMPGEN_AT lines are not Windows game claims. Inside
        # a generated block they detach its Mac claim; between MAC_ADDRESS and
        # its definition they replace the definition's label.
        claims, _, problems = scan(
            'VA_COMPGEN(0x00401000, 0x10, IMPLICIT_DTOR, A)\n'
            'MAC_COMPGEN_ADDRESS(0x100, 0x10, IMPLICIT_DTOR, A)\n\n'
            '// an editor fold\n'
            'VA_COMPGEN_AT(h3maped, 0x0049b3b6, 0xb, IMPLICIT_DTOR, B)\n\n'
            'VA_AT(h3maped, 0x0049bad6, 0xd) // editor copy\n'
            'VA(0x00402000, 0x10)\nMAC_ADDRESS(0x200, 0x10)\nC::~C() {}\n')
        self.assertEqual(problems, [])
        self.assertEqual([(c.windows_va, c.label) for c in claims],
                         [(0x401000, ''), (0x402000, 'C::~C')])

    def test_rmg_editor_claims_keep_their_mac_pairs(self):
        root = Path(__file__).resolve().parents[3]
        claims, _, problems = addresses.scan_text(
            (root / 'src/Editor/rmg.cpp').read_text(errors='replace'), 'src/Editor/rmg.cpp')
        self.assertEqual(problems, [])
        by_offset = {claim.offset: claim for claim in claims}
        self.assertEqual(by_offset[0x22d02c].windows_va, 0x530ee0)
        self.assertEqual(by_offset[0x230448].label, 'type_object::~type_object')

    def test_misaligned_or_malformed_spans_fail(self):
        for text in ("MAC_ADDRESS(0x102, 0x10)\nvoid f()\n{\n}\n",
                     "MAC_ADDRESS(0x100, 0x0)\nvoid f()\n{\n}\n",
                     "MAC_ADDRESS(0x100)\nvoid f()\n{\n}\n",
                     "MAC_ADDRESS(section, 0x10)\nvoid f()\n{\n}\n"):
            self.assertTrue(scan(text)[2], text)

    def test_compgen_claim_must_agree_with_va_compgen(self):
        claims, _, problems = scan(
            "VA_COMPGEN(0x0052c570, 0x21, SCALAR_DELETING_DTOR, TPuzzleWindow) "
            "MAC_COMPGEN_ADDRESS(0x100, 0x40, SCALAR_DELETING_DTOR, TPuzzleWindow)\n")
        self.assertEqual(problems, [])
        self.assertEqual(claims[0].identity, "compgen:0x0052c570")
        _, _, problems = scan(
            "VA_COMPGEN(0x0052c570, 0x21, SCALAR_DELETING_DTOR, TPuzzleWindow) "
            "MAC_COMPGEN_ADDRESS(0x100, 0x40, IMPLICIT_DTOR, TPuzzleWindow)\n")
        self.assertTrue(any("disagrees" in item for item in problems))
        _, _, problems = scan(
            "VA_COMPGEN(0x0052c570, 0x21, SCALAR_DELETING_DTOR, TPuzzleWindow) "
            "MAC_ADDRESS(0x100, 0x40)\n")
        self.assertTrue(any("MAC_COMPGEN_ADDRESS" in item for item in problems))

    def test_comments_strings_and_macro_definitions_are_ignored(self):
        claims, _, problems = scan(
            "#define MAC_ADDRESS(offset, size)\n"
            "// MAC_ADDRESS(0x100, 0x10)\n"
            "const char* s = \"MAC_ADDRESS(0x100, 0x10)\";\n")
        self.assertEqual((claims, problems), ([], []))


class TestMacAddressTables(unittest.TestCase):
    def check(self, root, text, stubs=(), **kwargs):
        write_tables(root, **kwargs)
        claims, windows, problems = scan(text)
        self.assertEqual(problems, [])
        with patch("homm3.mac.glue.stubs", return_value=list(stubs)):
            return addresses.check(root, FakePEF(), claims, windows)

    def test_claim_must_resolve_to_one_function_row(self):
        text = "VA(0x00401000, 0x10) MAC_ADDRESS(0x100, 0x20)\nvoid f()\n{\n}\n"
        with tempfile.TemporaryDirectory() as folder:
            self.assertEqual(self.check(Path(folder), text, functions=[(0x100, 0x20)]), [])
        with tempfile.TemporaryDirectory() as folder:
            found = self.check(Path(folder), text, functions=[(0x100, 0x24)])
            self.assertTrue(any("is not a config/mac/functions.tsv row" in item for item in found))

    def test_out_of_bounds_and_overlapping_rows_fail(self):
        with tempfile.TemporaryDirectory() as folder:
            found = self.check(Path(folder), "", functions=[(0xff0, 0x20), (0x100, 0x20), (0x110, 0x8)])
            self.assertTrue(any("in-bounds" in item for item in found))
            self.assertTrue(any("overlaps" in item for item in found))

    def test_runtime_labels_stay_out_of_source_claims(self):
        text = "VA(0x00401000, 0x10) MAC_ADDRESS(0x100, 0x20)\nvoid f()\n{\n}\n"
        with tempfile.TemporaryDirectory() as folder:
            found = self.check(Path(folder), text, functions=[(0x100, 0x20), (0x200, 0x8)],
                               runtime=[(0x100, ".f"), (0x200, ".g"), (0x300, ".h")],
                               aliases=[(0x200, ".g")])
            self.assertTrue(any("also library label .f" in item for item in found))
            self.assertTrue(any(".h at 0x300 has no" in item for item in found))
            self.assertTrue(any("duplicate name .g" in item for item in found))

    def test_disposition_cannot_hide_a_located_function(self):
        text = "VA(0x00401000, 0x10) MAC_ADDRESS(0x100, 0x20)\nvoid f()\n{\n}\n"
        with tempfile.TemporaryDirectory() as folder:
            found = self.check(Path(folder), text, functions=[(0x100, 0x20)],
                               dispositions=[("va:0x00401000", "inlined_only", "calls expand")])
            self.assertTrue(any("has a Mac address" in item for item in found))
        with tempfile.TemporaryDirectory() as folder:
            found = self.check(Path(folder), text, functions=[(0x100, 0x20)],
                               dispositions=[("va:0x00402000", "inlined_only", "calls expand")])
            self.assertTrue(any("names no source claim" in item for item in found))

    def test_dispositions_need_known_kind_and_evidence(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            write_tables(root, dispositions=[("va:0x00401000", "gone", "reason")])
            with self.assertRaises(tables.TableError):
                tables.read_dispositions(root)
            write_tables(root, dispositions=[("va:0x00401000", "inlined_only", " ")])
            with self.assertRaises(tables.TableError):
                tables.read_dispositions(root)

    def test_runtime_owner_and_call_kind_must_be_known(self):
        with tempfile.TemporaryDirectory() as folder:
            found = self.check(Path(folder), "", functions=[(0x200, 0x8)],
                               runtime=[(0x200, ".g")], owner="guess", call_kind="far")
            self.assertTrue(any("unknown owner" in item for item in found))
            self.assertTrue(any("unknown call kind" in item for item in found))

    def test_mac_platform_and_port_labels_are_valid_runtime_owners(self):
        for owner in ("mac_platform", "mac_port"):
            with self.subTest(owner=owner), tempfile.TemporaryDirectory() as folder:
                self.assertEqual(self.check(Path(folder), "", functions=[(0x200, 0x8)],
                                            runtime=[(0x200, ".g")], owner=owner), [])

    def test_glue_rows_must_be_loader_proven_24_byte_stubs(self):
        from homm3.mac.relocations import Address
        proven = [(Address(0, 0x300), "InterfaceLib", ".NewPtr")]
        with tempfile.TemporaryDirectory() as folder:
            self.assertEqual(self.check(Path(folder), "", stubs=proven, functions=[(0x300, 0x18)],
                                        glue=[(0x300, ".NewPtr", "InterfaceLib")]), [])
        with tempfile.TemporaryDirectory() as folder:
            found = self.check(Path(folder), "", stubs=proven, functions=[(0x300, 0x18), (0x400, 0x10)],
                               glue=[(0x400, ".Other", "InterfaceLib")])
            self.assertTrue(any("not a loader-proven import stub" in item for item in found))
            self.assertTrue(any("needs a 0x18-byte" in item for item in found))

    def test_runtime_provenance_needs_positive_evidence(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            header = root / "build/mac/sdk/c/cstring"
            header.parent.mkdir(parents=True)
            header.write_bytes(b"_MSL_IMP_EXP_C char * strcat (char * , const char * );\r\n")
            tables._msl_c_declarations.cache_clear()
            owner = lambda name: tables.runtime_owner(root, name)  # noqa: E731
            self.assertEqual(owner(".strcat"), "msl_c")
            self.assertEqual(owner(".bzero"), "")
            self.assertEqual(owner(".__ct__Q23std6stringFv"), "msl_cxx")
            self.assertEqual(owner(".sort<19type_creature_value>__3stdFPv"), "msl_cxx")
            self.assertEqual(owner(".__nw__FUl"), "msl_cxx")
            self.assertEqual(owner(".__ptr_glue"), "cw_runtime")
            self.assertEqual(owner(".mac_pointer_vector_push_back_20e0"), "")
            tables._msl_c_declarations.cache_clear()


class TestCoverage(unittest.TestCase):
    def test_bytes_are_split_by_owner_and_remainder_stays_unresolved(self):
        claims, _, _ = scan("VA(0x00401000, 0x10) MAC_ADDRESS(0x100, 0x20)\nvoid f()\n{\n}\n")
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            write_tables(root, functions=[(0x100, 0x20), (0x200, 0x8), (0x300, 0x10)],
                   runtime=[(0x200, ".g")])
            report = addresses.coverage(root, FakePEF(0x1000), claims)
        self.assertEqual(report["rows_by_owner"], {"source": 1, "runtime": 1, "unowned": 1})
        self.assertEqual(report["covered_bytes"], 0x38)
        self.assertEqual(report["unresolved_bytes"], 0x1000 - 0x38)


class TestParityIndex(unittest.TestCase):
    def test_unannotated_functions_stay_visible_and_dispositions_apply(self):
        text = ("VA(0x00401000, 0x10) MAC_ADDRESS(0x100, 0x20)\nvoid a()\n{\n}\n"
                "VA(0x00401010, 0x10)\nvoid b()\n{\n}\n"
                "VA(0x00401020, 0x10)\nvoid c()\n{\n}\n")
        claims, windows, _ = scan(text)
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            write_tables(root, dispositions=[("va:0x00401020", "inlined_only",
                                        "every Mac caller expands the body")])
            with patch.object(addresses, "unit_of", return_value="unit"):
                rows, problems = addresses.index(root, claims, windows)
        self.assertEqual(problems, [])
        self.assertEqual({row["identity"]: row["state"] for row in rows},
                         {"va:0x00401000": "located", "va:0x00401010": "unlocated",
                          "va:0x00401020": "inlined_only"})

    def test_standalone_claim_must_bind_to_an_ast_definition(self):
        from homm3.match.source_ownership import Definition
        claims, windows, _ = scan("\n\nMAC_ADDRESS(0x100, 0x20)\nvoid helper()\n{\n}\n")
        definition = Definition("src/unit.cpp", 4, 0, 10, "helper", "void ()", 0,
                                False, False, None, "?helper@@YAXXZ",
                                mac_offset=0x100, mac_size=0x20)
        stranger = Definition("src/unit.cpp", 9, 40, 50, "other", "void ()", 0,
                              False, False, None, "?other@@YAXXZ")
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            write_tables(root)
            with patch.object(addresses, "unit_of", return_value="unit"):
                rows, problems = addresses.index(root, claims, windows, [definition, stranger])
                self.assertEqual(problems, [])
                states = {row["name"]: row["state"] for row in rows}
                self.assertEqual(states, {"helper": "located", "other": "unlocated"})
                _, problems = addresses.index(root, claims, windows, [stranger])
                self.assertTrue(any("binds to no unique authored definition" in item
                                    for item in problems))
                # The analysis arm's attribute must agree with the paired VA line.
                paired, paired_windows, _ = scan("VA(0x00401000, 0x10) MAC_ADDRESS(0x100, 0x20)\n"
                                                 "void f()\n{\n}\n")
                wrong = Definition("src/unit.cpp", 2, 0, 10, "f", "void ()", 0, False, False,
                                   0x00401000, "?f@@YAXXZ", mac_offset=0x104, mac_size=0x20)
                _, problems = addresses.index(root, paired, paired_windows, [wrong])
                self.assertTrue(any("that its VA(0x00401000) claim does not" in item
                                    for item in problems))


class TestRatchetFingerprint(unittest.TestCase):
    def test_same_line_mac_address_is_not_part_of_the_definition(self):
        from homm3.match import status
        from homm3.retail_labels.source import mask_lexical_noise
        plain = "VA(0x00401000, 0x10)  // dc 0x1\nvoid f()\n{\n}\n"
        paired = "VA(0x00401000, 0x10) MAC_ADDRESS(0x000100, 0x20)  // dc 0x1\nvoid f()\n{\n}\n"
        texts = []
        for text in (plain, paired):
            masked = mask_lexical_noise(text)
            end = text.index(")")
            texts.append(status._definition_text(
                text, masked, status._after_windows_claim(masked, end)))
        self.assertEqual(texts[0], texts[1])


if __name__ == "__main__":
    unittest.main()

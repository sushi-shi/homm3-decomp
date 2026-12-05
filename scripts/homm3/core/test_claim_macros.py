"""Every claim-block scanner steps over DC_LOC(line, size) like the claims around it."""
import tempfile
import unittest
from pathlib import Path
from types import SimpleNamespace

from homm3.core import claim_macros

BLOCK = ("VA(0x00401000, 0x10)\n"
         "DC_ADDRESS(0x0fd868, 0x3c)\n"
         "MAC_ADDRESS(0x130cf4, 0x6c)\n"
         "DC_LOC(58, 10)\n"
         "int Random(int min, int max)\n"
         "{\n"
         "    return min;\n"
         "}\n")
PLAIN = BLOCK.replace("DC_LOC(58, 10)\n", "")


class ClaimMacrosTest(unittest.TestCase):
    def test_definitions(self):
        self.assertIn("DC_LOC", claim_macros.CLAIM_MACROS)
        self.assertNotIn("DC_LOC", claim_macros.ADDRESS_MACROS)
        self.assertTrue(claim_macros.CLAIM_LINE_RE.match("    DC_LOC(70, 1)  // terrain.h"))
        self.assertEqual(claim_macros.LOC_LINE_RE.match("    DC_LOC(70, 1)  // terrain.h").groups(),
                         ("70", "1"))
        self.assertIsNone(claim_macros.LOC_LINE_RE.match("DC_LOC(0x10, 1)"))
        self.assertIsNone(claim_macros.LOC_LINE_RE.match("BLOC(1, 1)"))

    def test_va_header_defines_loc_empty_for_the_matching_compilers(self):
        header = (Path(__file__).resolve().parents[3] / "include/Game/va.h").read_text()
        clang, _, other = header.partition("#else")
        self.assertIn('#define DC_LOC(line, size) \\\n    __attribute__((annotate("loc:"', clang)
        self.assertIn("\n#define DC_LOC(line, size)\n", other)


class ScannerTest(unittest.TestCase):
    def test_ledger_fingerprint_ignores_loc(self):
        from homm3.match import status
        from homm3.retail_labels import source

        def definition(raw):
            masked = source.mask_lexical_noise(raw)
            end = source.macro_invocations(masked, source.MACRO_HEADS["VA"][0], raw)[0][1]
            return status._definition_text(raw, masked, status._after_windows_claim(masked, end))
        self.assertEqual(definition(BLOCK), definition(PLAIN))
        self.assertTrue(definition(BLOCK).lstrip().startswith("int Random"))
        # Behind a VA_AT the extracted text keeps the claims; the hash drops DC_LOC.
        from homm3.core.cpp_tokens import fingerprint
        shared = PLAIN.replace("int Random", "VA_AT(h3maped, 0x1, 0x2)\nint Random")
        located = shared.replace("int Random", "DC_LOC(58, 10)  // misc.cpp\nint Random")
        self.assertNotEqual(definition(shared), definition(located))
        self.assertEqual(fingerprint(claim_macros.strip_loc(definition(located))),
                         fingerprint(definition(shared)))

    def test_dc_claims_pair_across_loc(self):
        from homm3.analysis.dc_claims import claims
        self.assertEqual([c.va for c in claims(BLOCK)], [0x00401000])
        reordered = "DC_ADDRESS(0x100, 0x4)\nDC_LOC(1, 1)\nVA(0x00402000, 0x8)\nvoid f() {}\n"
        self.assertEqual([c.va for c in claims(reordered)], [0x00402000])

    def test_mac_address_pairs_its_va_across_loc(self):
        from homm3.mac import addresses
        claims, windows, problems = addresses.scan_text(BLOCK, "src/x.cpp")
        self.assertEqual(problems, [])
        self.assertEqual([c.windows_va for c in claims], [0x00401000])
        self.assertEqual([w.mac.offset if w.mac else None for w in windows], [0x130cf4])

    def test_retail_label_walk_skips_loc(self):
        from homm3.retail_labels import source
        self.assertTrue(source.ANNOTATION_RE.match("DC_LOC(58, 10)"))

    def test_source_ownership_reads_loc_and_short_original(self):
        from homm3.match.source_ownership import origin_hint, original_name_hint
        raw = "// Original: random.\n" + PLAIN.replace(
            "int Random", "DC_LOC(58, 10)  // misc.cpp\nint Random")
        start = raw.index("int Random")
        self.assertEqual(origin_hint(raw, start)[:2], ("misc.cpp", 58))
        self.assertEqual(origin_hint(BLOCK, BLOCK.index("int Random"), "src/Game/Misc.cpp")[:2],
                         ("misc.cpp", 58))
        self.assertEqual(original_name_hint(raw, start), "random")

    def test_definition_walks_read_the_whole_block(self):
        from homm3.analysis import default_args, helper_search
        lines = BLOCK.split("\n")
        expected = {"VA": 0x00401000, "DC_ADDRESS": 0x0fd868, "MAC_ADDRESS": 0x130cf4}
        self.assertEqual(default_args.claims(lines, 1), expected)
        self.assertEqual(default_args.claims(lines, 5), expected)
        cache = {"x.cpp": lines}
        self.assertEqual(helper_search.annotations(Path("."), "x.cpp", 1, cache), expected)
        self.assertEqual(helper_search.annotations(Path("."), "x.cpp", 5, cache), expected)
        commented = BLOCK.replace("DC_LOC(58, 10)", "DC_LOC(58, 10)  // misc.cpp").split("\n")
        self.assertEqual(default_args.claims(commented, 5), expected)
        cache["y.cpp"] = commented
        self.assertEqual(helper_search.annotations(Path("."), "y.cpp", 5, cache), expected)

    def test_claim_comments_treats_loc_as_a_claim(self):
        from homm3.cleanliness import claim_comments
        self.assertEqual(claim_comments.findings(BLOCK), [])
        bad = BLOCK.replace("DC_LOC(58, 10)\n", "DC_LOC(58, 10)\n// note\n")
        self.assertEqual(len(claim_comments.findings(bad)), 1)

    def test_mac_pair_fingerprint_strips_loc(self):
        from homm3.mac import pairs
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            prints = []
            for name, text in (("a.cpp", BLOCK), ("b.cpp", PLAIN)):
                (root / name).write_text(text)
                prints.append(pairs._fingerprint(root, SimpleNamespace(
                    file=name, offset=0, end=len(text))))
        self.assertEqual(prints[0], prints[1])

    def test_flagged_note_walk_reaches_above_loc(self):
        from homm3.cleanliness import debt
        lines = ("// FLAGGED FOR CLEANUP: lever\n" + BLOCK).split("\n")
        self.assertTrue(debt._function_flagged(lines, 6, 9))


if __name__ == "__main__":
    unittest.main()

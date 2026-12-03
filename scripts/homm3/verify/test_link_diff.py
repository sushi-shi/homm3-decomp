"""The link-diff gate states post-link edits and ratchets per region."""
import struct
import tempfile
import unittest
from unittest import mock
from pathlib import Path

from homm3.verify import link_diff


def _edits(rows: str) -> link_diff.Edits:
    with tempfile.TemporaryDirectory() as directory:
        path = Path(directory) / "edits.tsv"
        path.write_text("kind\toffset\tsize\tretail\tlink\twhat\tevidence\n" + rows)
        return link_diff.read_edits(path)


def _image() -> bytes:
    data = bytearray(0x400)
    data[:2] = b"MZ"
    struct.pack_into("<I", data, 0x3C, 0x80)
    data[0x80:0x84] = b"PE\0\0"
    struct.pack_into("<HH", data, 0x84, 0x14C, 1)
    struct.pack_into("<H", data, 0x94, 0xE0)
    struct.pack_into("<I", data, 0x98 + 28, 0x400000)
    struct.pack_into("<4I", data, 0x178 + 8, 0x100, 0x1000, 0x200, 0x200)
    data[0x178:0x17D] = b".text"
    return bytes(data)


class _Memory:
    """An image read by RVA, for the initializer pairing tests."""

    def __init__(self, blocks: dict[int, bytes], base: int = 0x400000):
        self.blocks, self.base = blocks, base

    def read_at(self, rva: int, size: int) -> bytes | None:
        for start, data in self.blocks.items():
            if start <= rva and rva + size <= start + len(data):
                return data[rva - start:rva - start + size]
        return None


def _section(tag: str, index: int, raw: bytes, *, relocations=(), candidate=None,
             retail=None, name="") -> link_diff.Contribution:
    section = type("Section", (), {"index": index, "raw_size": len(raw),
                                   "characteristics": 0x20, "name": ".text"})()
    relocs = [type("Reloc", (), {"section": index, "typ": link_diff._REL_DIR32,
                                 "site": site, "symbol_index": 0})() for site in relocations]
    obj = type("Obj", (), {"relocations": relocs,
                           "section_bytes": staticmethod(lambda _section, raw=raw: raw)})()
    return link_diff.Contribution(tag, obj, section, candidate=candidate, retail=retail,
                                  name=name)


class LinkDiffTest(unittest.TestCase):
    def test_edits_revert_to_link_bytes_and_check_retail(self):
        edits = _edits("bytes\t0x10\t2\tabcd\t0000\twhat\tevidence\n")
        image = bytearray(_image())
        image[0x10:0x12] = b"\xab\xcd"
        view, findings = link_diff.link_view(bytes(image), edits)
        self.assertEqual(findings, [])
        self.assertEqual(view[0x10:0x12], b"\0\0")
        image[0x10] = 0
        _view, findings = link_diff.link_view(bytes(image), edits)
        self.assertEqual(len(findings), 1)

    def test_edit_sizes_must_agree(self):
        with self.assertRaisesRegex(ValueError, "disagrees"):
            _edits("bytes\t0x10\t3\tabcd\t0000\twhat\tevidence\n")

    def test_import_rules(self):
        edits = _edits("import-dll-name\tKERNEL32.dll\t-\tKeRNeL32.dll\tKERNEL32.dll\tw\te\n"
                       "import-hints\tUSER32.dll\t-\t0\tlibrary\tw\te\n"
                       "import-timestamp\t*\t-\t0xad2b0000\t0x0\tw\te\n")
        self.assertEqual(edits.dll_names, {"kernel32.dll": "KeRNeL32.dll"})
        self.assertEqual(edits.zero_hints, {"user32.dll"})
        self.assertEqual(edits.timestamp, 0xAD2B0000)

    def test_ratchet(self):
        counts = {name: 1 for name in link_diff.GATED + link_diff.TRACKED}
        report = link_diff.Report(counts, {})
        self.assertEqual(link_diff.gate_findings(report, dict(counts)), [])
        rising = dict(counts, imports=2)
        self.assertEqual(link_diff.gate_findings(link_diff.Report(rising, {}), counts),
                         ["imports: 2 > ceiling 1"])
        missing = {k: v for k, v in counts.items() if k != "rsrc"}
        self.assertEqual(link_diff.gate_findings(report, missing),
                         ["rsrc: 1, no banked ceiling"])

    def test_unplaced_ledger(self):
        report = link_diff.Report({}, {}, {("game", "_$E*"): 64, ("*", "?f@@YAXXZ"): 16})
        ledger = {("game", "_$E*"): (64, "initializers"), ("*", "?f@@YAXXZ"): (16, "inlined")}
        self.assertEqual(link_diff.unplaced_findings(report, ledger), [])
        grown = dict(ledger)
        grown[("game", "_$E*")] = (48, "initializers")
        self.assertEqual(len(link_diff.unplaced_findings(report, grown)), 1)
        unexplained = dict(ledger)
        unexplained[("*", "?f@@YAXXZ")] = (16, "")
        self.assertIn("no reason", link_diff.unplaced_findings(report, unexplained)[0])
        missing = {("game", "_$E*"): (64, "initializers")}
        self.assertIn("no row", link_diff.unplaced_findings(report, missing)[0])
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "unplaced.tsv"
            self.assertEqual(link_diff.write_unplaced(report, grown, path), [("game", "_$E*")])
            self.assertEqual(link_diff.read_unplaced(path)[("*", "?f@@YAXXZ")], (16, "inlined"))

    def test_unplaced_key(self):
        section = type("Section", (), {"raw_size": 16, "characteristics": 0x20})()
        c = link_diff.Contribution("rmg.obj", None, section, name="_$E31")
        self.assertEqual(link_diff.unplaced_key(c), ("rmg", "_$E*"))
        c = link_diff.Contribution("mapcell.obj", None, section, name="?b@@YAXXZ",
                                   mates=("?a@@YAXXZ",))
        self.assertEqual(link_diff.unplaced_key(c), ("*", "?a@@YAXXZ"))
        c = link_diff.Contribution("objecttype.obj", None, section,
                                   name="??1T@?%Z:\\src\\objecttype.cpp1637@@UAE@XZ")
        self.assertEqual(link_diff.unplaced_key(c), ("objecttype", "??1T@?%anon@@UAE@XZ"))

    def test_anonymous_namespace_identity_ignores_the_build_path(self):
        retail = "??_GT@?%C:\\Dev\\Heroes 3 Exp 2\\Editor\\FindDlg.cpp@@UAEPAXI@Z"
        ours = "??_GT@?%Z:\\home\\src\\editor\\FindDlg.cpp6@@UAEPAXI@Z"
        self.assertEqual(link_diff.anonymous_key(retail), link_diff.anonymous_key(ours))
        ids = link_diff.Identities.__new__(link_diff.Identities)
        ids.by_unit = {("FindDlg", retail): {0x1d6c6}}
        ids.by_name = {retail: {0x1d6c6}}
        ids.by_anonymous = {("FindDlg", link_diff.anonymous_key(retail)): {0x1d6c6}}
        self.assertEqual(ids.lookup("FindDlg", ours), {0x1d6c6})
        self.assertEqual(ids.lookup("FindDlg", ours, static=True), {0x1d6c6})
        self.assertEqual(ids.lookup("MapDoc", ours), set(), "only within its own unit")
        self.assertEqual(ids.lookup("FindDlg", retail), {0x1d6c6})

    def test_uninitialized_symbols_are_placed_by_their_references(self):
        # A code section references two .bss symbols A (+0) and B (+4) of its
        # own object; retail laid the section out B, A. A third field reaches
        # A in the candidate but retail's A+4: one conflicting reference.
        symbol = lambda name, section, value, sc=2: type(
            "Symbol", (), {"name": name, "section": section, "value": value,
                           "storage_class": sc})()
        reloc = lambda site, index: type("Reloc", (), {
            "section": 1, "typ": link_diff._REL_DIR32, "site": site, "symbol_index": index})()
        obj = type("Obj", (), {
            "symbols": {0: symbol("_A", 2, 0), 1: symbol("_B", 2, 4, 3)},
            "relocations": [reloc(0, 1), reloc(4, 0), reloc(8, 0)]})()
        code_section = type("Section", (), {"index": 1, "raw_size": 12,
                                             "characteristics": 0x20, "name": ".text"})()
        bss_section = type("Section", (), {"index": 2, "raw_size": 8,
                                            "characteristics": link_diff._UNINITIALIZED,
                                            "name": ".bss"})()
        code = link_diff.Contribution("x.obj", obj, code_section, candidate=0x401000,
                                      retail=0x1000, name="_f")
        bss = link_diff.Contribution("x.obj", obj, bss_section, candidate=0x403000)
        common = link_diff.Contribution(link_diff.COMMON_TAG, None,
                                        link_diff._CommonSection(4), name="_c",
                                        candidate=0x403008, retail=0x6000)
        self.assertTrue(bss.uninitialized and common.uninitialized and not code.uninitialized)
        candidate = _Memory({0x1000: struct.pack("<3I", 0x403004, 0x403000, 0x403000)})
        expected = _Memory({0x1000: struct.pack("<3I", 0x405000, 0x405004, 0x405008)})
        contribs = {("x.obj", 1): code, ("x.obj", 2): bss, (link_diff.COMMON_TAG, "_c"): common}
        conflicts, details, slots = link_diff.place_uninitialized(contribs, expected, candidate)
        self.assertEqual({s.name: s.retail for s in slots},
                         {"_A": 0x5004, "_B": 0x5000, "_c": 0x6000})
        self.assertEqual(conflicts, 1)
        self.assertEqual(len(details), 1)
        self.assertIn("_A (4 B): 1 of 2", details[0])
        self.assertEqual(bss.retail, 0x5000, "the section takes its lowest placed symbol")
        layout = link_diff.bss_layout(slots, expected)
        self.assertEqual(len(layout), 1)
        self.assertIn("1 of 2 symbol(s)", layout[0])
        candidate.directory = lambda index: (0, 0)
        ids = type("Ids", (), {"lookup": lambda self, *a, **k: set()})()
        with mock.patch.object(link_diff, "import_table", return_value=[]):
            translate = link_diff.Translator([code, bss], [], ids, expected, candidate, slots)
        self.assertIn(0x5000, translate(0x3004))      # B (and one past A's end)
        self.assertEqual(translate(0x3000), {0x5004})

    def test_runtime_row_is_a_section_start(self):
        # string.obj's section 27 holds logic_error's RTTI locator pointer,
        # then the vtable: the row's RVA is the section, the symbol is +4.
        symbol = lambda name, section, value: type(
            "Symbol", (), {"name": name, "section": section, "value": value})()
        member = type("Obj", (), {"symbols": {
            0: symbol("??_7logic_error@std@@6B@", 27, 4),
            1: symbol("??_7length_error@std@@6B@", 18, 4),
            2: symbol("??3@YAXPAX@Z", 1, 0)}})()
        members = {("libcpmt.lib", "string.obj"): member,
                   ("libcmt.lib", "delete.obj"): member}
        row = {"rva": "0x2455b8", "library": "LIBCPMT.LIB", "member": "string.obj",
               "section": "27", "symbol": "??_7logic_error@std@@6B@"}
        self.assertEqual(link_diff.runtime_symbol_rva(row, members), 0x2455bc)
        self.assertEqual(link_diff.runtime_symbol_rva(dict(row, section="18"), members),
                         0x2455b8, "a symbol defined in another section keeps the start")
        self.assertEqual(link_diff.runtime_symbol_rva(
            {"rva": "0x20ab30", "library": "LIBCMT.LIB", "member": "delete.obj",
             "section": "1", "symbol": "??3@YAXPAX@Z"}, members), 0x20ab30)
        self.assertEqual(link_diff.runtime_symbol_rva(dict(row, member="other.obj"), members),
                         0x2455b8, "a member the archives lack keeps the start")
        self.assertEqual(link_diff.runtime_symbol_rva(dict(row, section="0"), {}), 0x2455b8)

    def test_folded_identity_follows_the_mates(self):
        class Ids:
            def lookup(self, unit, name, static=False):
                return {"?a@@YAXXZ": {0x1000}, "?c@@YAXXZ": {0x3000}}.get(name, set())
        section = type("Section", (), {"raw_size": 16, "characteristics": 0x20})()
        own = [type("Symbol", (), {"name": "?b@@YAXXZ", "value": 0})()]
        c = link_diff.Contribution("mapcell.obj", None, section, candidate=0x500000)
        at = {("mapcell.obj", 0x500000): [
            link_diff.MapSymbol(0x500000, n, "mapcell.obj", False)
            for n in ("?a@@YAXXZ", "?b@@YAXXZ", "?c@@YAXXZ")]}
        self.assertEqual(link_diff._folded_identity(c, own, at, Ids()), 0x1000)
        self.assertEqual(c.mates, ("?a@@YAXXZ", "?c@@YAXXZ"))
        self.assertIsNone(link_diff._folded_identity(c, own, {}, Ids()))

    def test_home_is_the_longest_run_of_near_addresses(self):
        # Two far-away COMDATs an earlier object kept do not widen the range.
        rvas = [0x1000, 0x40000, 0x40800, 0x41000, 0x42800, 0x90000]
        self.assertEqual(link_diff._home(rvas), (0x40000, 0x42800))
        self.assertEqual(link_diff._home([0x5000]), (0x5000, 0x5000))

    def test_home_measures_a_step_from_the_end_of_the_previous_section(self):
        rvas = [0x1000, 0x1100, 0x1200, 0x4000, 0x4100, 0x4200, 0x4300]
        self.assertEqual(link_diff._home(rvas), (0x4000, 0x4300))
        self.assertEqual(link_diff._home(rvas, sizes={0x1200: 0x2400}),
                         (0x1000, 0x4300))

    def test_initializer_table_skips_the_empty_slots(self):
        image = _Memory({0x100: struct.pack("<4I", 0, 0x401000, 0, 0x402000)})
        self.assertEqual(link_diff._initializer_table(image, 0x100, 0x110), [0x1000, 0x2000])

    def test_same_initializer_ignores_relocated_fields_and_padding(self):
        body = b"\xc6\x05" + b"\0\0\0\0" + b"\xff\xc3"
        c = _section("a.obj", 1, body + b"\x90" * 8, relocations=[2])
        retail = _Memory({0x1000: b"\xc6\x05\xa6\x68\x69\x00\xff\xc3"})
        self.assertTrue(link_diff._same_initializer(c, retail, 0x1000, 8))
        self.assertFalse(link_diff._same_initializer(c, retail, 0x1000, 0))
        other = _Memory({0x1000: b"\xc6\x05\xa6\x68\x69\x00\xfe\xc3"})
        self.assertFalse(link_diff._same_initializer(c, other, 0x1000, 8))
        tail = _section("a.obj", 1, body + b"\x55" * 8, relocations=[2])
        self.assertFalse(link_diff._same_initializer(tail, retail, 0x1000, 8))

    def test_pair_initializers_by_table_order_inside_the_object(self):
        mask, guard = b"\x55\x8b\xec\xc3", b"\x8a\x0d\xb0\xc3"
        # a.obj: a leading mask, its function, a trailing guard; b.obj: the
        # same mask body, then its function. Retail runs one more mask
        # (0x4f00) that no candidate object has.
        a_mask = _section("a.obj", 1, mask, candidate=0x501000, name="_$E1")
        a_code = _section("a.obj", 2, b"\xc3", candidate=0x501010, name="?f@@YAXXZ",
                          retail=0x2000)
        a_guard = _section("a.obj", 3, guard, candidate=0x501020, name="_$E2")
        b_mask = _section("b.obj", 1, mask, candidate=0x502000, name="_$E1")
        b_code = _section("b.obj", 2, b"\xc3", candidate=0x502010, name="?g@@YAXXZ",
                          retail=0x3000)
        contribs = {(c.tag, c.section.index): c
                    for c in (a_mask, a_code, a_guard, b_mask, b_code)}
        candidate = _Memory({0x100000: struct.pack("<4I", 0, 0x501000, 0x501020, 0x502000)},
                            base=0x400000)
        retail = _Memory({0x200: struct.pack("<5I", 0, 0x401f00, 0x402100, 0x402f00, 0x404f00),
                          0x1f00: mask, 0x2100: guard, 0x2f00: mask, 0x4f00: mask})
        symbols = [link_diff.MapSymbol(0x500000, "___xc_a", "LIBCMT:crt0init.obj", False),
                   link_diff.MapSymbol(0x500010, "___xc_z", "LIBCMT:crt0init.obj", False)]
        identities = type("Ids", (), {"by_name": {"___xc_a": {0x200}, "___xc_z": {0x214}}})()
        sizes = [(0x1f00, 4), (0x2100, 4), (0x2f00, 4), (0x4f00, 4)]
        with mock.patch.object(link_diff, "retail_code", return_value=sizes):
            unpaired, findings = link_diff.pair_initializers(
                contribs, symbols, identities, retail, candidate)
        self.assertEqual((a_mask.retail, a_guard.retail, b_mask.retail),
                         (0x1f00, 0x2100, 0x2f00))
        self.assertEqual(unpaired, 1)
        self.assertEqual(findings, ["retail near b: 1 initializer(s) no candidate runs"])

    def test_a_header_inline_body_does_not_bound_the_initializers(self):
        # rmg_river under /YX: its code, the guard, rmg.h's deferred header-inline
        # ~TRiverOp (a select-any COMDAT, placed at retail 0x2400), then a mask.
        # Retail runs the guard and the mask before 0x2400.
        mask, guard = b"\x55\x8b\xec\xc3", b"\x8a\x0d\xb0\xc3"
        code = _section("r.obj", 1, b"\xc3", candidate=0x501000, name="?f@@YAXXZ",
                        retail=0x2000)
        r_guard = _section("r.obj", 2, guard, candidate=0x501010, name="_$E1")
        inline = _section("r.obj", 3, b"\xc3", candidate=0x501020, retail=0x2400,
                          name="??1TRiverOp@@UAE@XZ")
        r_mask = _section("r.obj", 4, mask, candidate=0x501030, name="_$E2")
        section_symbol = type("Symbol", (), {"name": ".text", "section": 3, "value": 0,
                                             "storage_class": 3, "aux_count": 1,
                                             "offset": 0})()
        data = bytearray(40)
        data[18 + 14] = link_diff._SELECT_ANY
        inline.obj = type("Obj", (), {"relocations": [], "data": bytes(data),
                                      "symbols": {0: section_symbol},
                                      "section_bytes": staticmethod(lambda _s: b"\xc3")})()
        self.assertTrue(link_diff._select_any(inline))
        self.assertFalse(link_diff._select_any(code))
        contribs = {(c.tag, c.section.index): c for c in (code, r_guard, inline, r_mask)}
        candidate = _Memory({0x100000: struct.pack("<3I", 0, 0x501010, 0x501030)})
        retail = _Memory({0x200: struct.pack("<3I", 0, 0x402100, 0x402200),
                          0x2100: guard, 0x2200: mask})
        symbols = [link_diff.MapSymbol(0x500000, "___xc_a", "LIBCMT:crt0init.obj", False),
                   link_diff.MapSymbol(0x50000c, "___xc_z", "LIBCMT:crt0init.obj", False)]
        identities = type("Ids", (), {"by_name": {"___xc_a": {0x200}, "___xc_z": {0x20c}}})()
        with mock.patch.object(link_diff, "retail_code",
                               return_value=[(0x2100, 4), (0x2200, 4)]):
            unpaired, _findings = link_diff.pair_initializers(
                contribs, symbols, identities, retail, candidate)
        self.assertEqual((r_guard.retail, r_mask.retail), (0x2100, 0x2200))
        self.assertEqual(unpaired, 0)

    def test_pair_initializers_of_an_object_without_placed_code(self):
        guard = b"\x8a\x0d\xb0\xc3"
        # m.obj links between a.obj and b.obj and has no code of its own.
        a_code = _section("a.obj", 1, b"\xc3", candidate=0x501000, name="?f@@YAXXZ",
                          retail=0x2000)
        m_guard = _section("m.obj", 1, guard, candidate=0x501800, name="_$E1")
        b_code = _section("b.obj", 1, b"\xc3", candidate=0x502000, name="?g@@YAXXZ",
                          retail=0x3000)
        contribs = {(c.tag, c.section.index): c for c in (a_code, m_guard, b_code)}
        candidate = _Memory({0x100000: struct.pack("<2I", 0, 0x501800)})
        retail = _Memory({0x200: struct.pack("<3I", 0, 0x401000, 0x402800),
                          0x1000: guard, 0x2800: guard})
        symbols = [link_diff.MapSymbol(0x500000, "___xc_a", "LIBCMT:crt0init.obj", False),
                   link_diff.MapSymbol(0x500008, "___xc_z", "LIBCMT:crt0init.obj", False)]
        identities = type("Ids", (), {"by_name": {"___xc_a": {0x200}, "___xc_z": {0x20c}}})()
        with mock.patch.object(link_diff, "retail_code",
                               return_value=[(0x1000, 4), (0x2800, 4)]):
            link_diff.pair_initializers(contribs, symbols, identities, retail, candidate)
        # The guard before a.obj is not m.obj's: it lies outside the gap.
        self.assertEqual(m_guard.retail, 0x2800)

    def test_rich_difference(self):
        def rich(entries):
            key = 0x1234
            body = struct.pack("<4I", 0x536E6144 ^ key, key, key, key)
            for comp, count in entries:
                body += struct.pack("<II", comp ^ key, count ^ key)
            return b"\0" * 0x80 + body + b"Rich" + struct.pack("<I", key)
        total, rows = link_diff.rich_difference(rich([(1, 3), (2, 1)]), rich([(1, 2)]))
        self.assertEqual(total, 2)
        self.assertEqual(len(rows), 2)


if __name__ == "__main__":
    unittest.main()


class LinkStateTest(unittest.TestCase):
    COUNTS = {"headers": 0, "rich": 4, "imports": 2, "rsrc": 0, "code-exact": 10,
              "code-order": 3, "code-unplaced": 20, "code-absent": 30, "data": 40,
              "data-unplaced": 60, "code-nonexact": 140, "initializers": 5,
              "retail-code": 1000, "retail-data": 500, "retail-rsrc": 50}

    def test_state_round_trips_and_renders(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "link_state.tsv"
            link_diff.write_state(link_diff.Report(dict(self.COUNTS), {}), path)
            state = link_diff.read_state(path)
        self.assertEqual(state, self.COUNTS)
        line = link_diff.readme_line(state)
        # code: 10 + 20 + 30 placement + 140 inside non-exact = 200 of 1000
        self.assertIn("code 80.0% (200 of 1,000 bytes", line)
        self.assertIn("94.0% leaving aside the inside of non-exact functions", line)
        self.assertIn("data 80.0% (100 of 500 initialized bytes)", line)
        self.assertIn("resources exact", line)
        self.assertIn("3 code-order breaks, 2 import differences, "
                      "5 unpaired static initializers", line)

    def test_summary_is_the_headline_share(self):
        self.assertEqual(link_diff.readme_summary(self.COUNTS), "code 80.0%, data 80.0%")

    def test_missing_state_renders_nothing(self):
        self.assertIsNone(link_diff.readme_summary({}))
        self.assertIsNone(link_diff.readme_line({}))

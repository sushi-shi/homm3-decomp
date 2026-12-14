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

    def __init__(self, blocks: dict[int, bytes], base: int = 0x400000, sections=()):
        self.blocks, self.base = blocks, base
        #: (name, rva, vsize, raw, rawsize), as link_diff.Pe keeps them
        self.sections = list(sections)

    def section(self, name: str):
        return next((s for s in self.sections if s[0] == name), None)

    def inside(self, rva: int) -> bool:
        return 0 <= rva < max((s[1] + s[2] for s in self.sections), default=1 << 31)

    def read_at(self, rva: int, size: int) -> bytes | None:
        for start, data in self.blocks.items():
            if start <= rva and rva + size <= start + len(data):
                return data[rva - start:rva - start + size]
        return None


_TEXT = 0x60500020                # code, 16-aligned
_DATA = 0xC0300040                # initialized data, 4-aligned
_BSS = 0xC0300080                 # uninitialized data, 4-aligned
_COMDAT = 0x1000


class _Obj:
    """A COFF object: sections with their bytes, symbols and relocations."""

    def __init__(self):
        self.sections, self.symbols, self.relocations, self.raw = [], {}, [], {}

    def section(self, raw, name=".text", flags=_TEXT, size=None):
        index = len(self.sections) + 1
        section = type("Section", (), {
            "index": index, "raw_size": len(raw) if size is None else size,
            "characteristics": flags, "name": name})()
        self.sections.append(section)
        self.raw[index] = bytes(raw)
        return section

    def symbol(self, name, section=0, value=0, storage=2):
        self.symbols[len(self.symbols)] = type("Symbol", (), {
            "name": name, "section": section, "value": value, "storage_class": storage})()
        return len(self.symbols) - 1

    def reloc(self, section, site, symbol, typ=None):
        self.relocations.append(type("Reloc", (), {
            "section": section.index, "site": site, "symbol_index": symbol,
            "typ": link_diff._REL_DIR32 if typ is None else typ})())

    def section_bytes(self, section):
        return self.raw[section.index]

    def contribution(self, tag, section, **placed):
        return link_diff.Contribution(tag, self, section, **placed)


#: An image of `.text` 0x1000..0x3000, `.rdata` ..0x4000, `.data` ..0x8000.
_LAYOUT = ((".text", 0x1000, 0x2000, 0, 0), (".rdata", 0x3000, 0x1000, 0, 0),
           (".data", 0x4000, 0x4000, 0, 0))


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

    def _bss_case(self):
        """x.obj: a function with five fields into its own `.bss` (A, 4 B at
        +0; B, 4 B at +4) and a COMMON `_c`. Retail laid `.bss` out B, A."""
        obj = _Obj()
        code = obj.section(struct.pack("<5i", 0, 0, 4, -4, 0))
        bss = obj.section(b"", ".bss", _BSS, size=8)
        a, b = obj.symbol("_A", bss.index, 0), obj.symbol("_B", bss.index, 4, 3)
        # &B, &A, A + 4 (a loop's end pointer), B - 4 (a biased base), &A
        for site, symbol in enumerate((b, a, a, b, a)):
            obj.reloc(code, 4 * site, symbol)
        f = obj.contribution("x.obj", code, candidate=0x401000, retail=0x1000, name="_f")
        bss = obj.contribution("x.obj", bss, candidate=0x406000)
        common = link_diff.Contribution(link_diff.COMMON_TAG, None,
                                        link_diff._CommonSection(4), name="_c",
                                        candidate=0x406008, retail=0x7000)
        return f, bss, common

    def test_uninitialized_symbols_are_placed_by_the_symbols_that_name_them(self):
        f, bss, common = self._bss_case()
        self.assertTrue(bss.uninitialized and common.uninitialized and not f.uninitialized)
        # Candidate: A 0x6000, B 0x6004. Retail: B 0x5000, A 0x5004. A + 4
        # reaches B's first byte in the candidate and 0x5008 in retail; B - 4
        # reaches A in the candidate and 0x4ffc in retail. Neither is a
        # reference to the neighbour. The last field is a real conflict: the
        # candidate names A where retail names 0x5008.
        candidate = _Memory({0x1000: struct.pack("<5I", 0x406004, 0x406000, 0x406004,
                                                   0x406000, 0x406000)})
        expected = _Memory({0x1000: struct.pack("<5I", 0x405000, 0x405004, 0x405008,
                                                  0x404ffc, 0x405008)}, sections=_LAYOUT)
        contribs = {("x.obj", 1): f, ("x.obj", 2): bss, (link_diff.COMMON_TAG, "_c"): common}
        conflicts, details, slots = link_diff.place_uninitialized(contribs, expected, candidate)
        self.assertEqual({s.name: s.retail for s in slots},
                         {"_A": 0x5004, "_B": 0x5000, "_c": 0x7000})
        self.assertEqual(conflicts, 1)
        self.assertEqual(len(details), 1)
        self.assertIn("_A (4 B): 1 of 3", details[0])
        self.assertEqual(bss.retail, 0x5000, "the section takes its lowest placed symbol")
        wrong, layout = link_diff.bss_layout(slots, expected)
        self.assertEqual(wrong, 1, "two symbols, two bases: one of them is away")
        self.assertEqual(len(layout), 1)
        self.assertIn("1 of 2 symbol(s)", layout[0])
        candidate.directory = lambda index: (0, 0)
        ids = type("Ids", (), {"lookup": lambda self, *a, **k: set()})()
        with mock.patch.object(link_diff, "import_table", return_value=[]):
            translate = link_diff.Translator([f, bss], [], ids, expected, candidate, slots)
        self.assertEqual(translate(0x6004, end=False), {0x5000}, "a symbol's own address")
        self.assertEqual(translate(0x6004), {0x5000, 0x5008}, "B, or one past A")
        self.assertEqual(translate(0x6000), {0x5004})
        # compare reads each field through its symbol: only the conflict differs.
        self.assertEqual(link_diff.compare(f, expected, candidate, translate, ids), (4, 0, 0))

    def test_a_vote_must_name_retail_data(self):
        # The same function placed on bytes that are no addresses votes nothing.
        f, bss, _common = self._bss_case()
        candidate = _Memory({0x1000: struct.pack("<5I", 0x406004, 0x406000, 0x406004,
                                                   0x406000, 0x406000)})
        expected = _Memory({0x1000: struct.pack("<5I", 0x90909090, 0x401234, 0, 1, 2)},
                           sections=_LAYOUT)
        contribs = {("x.obj", 1): f, ("x.obj", 2): bss}
        conflicts, _details, slots = link_diff.place_uninitialized(contribs, expected, candidate)
        self.assertEqual((conflicts, [s.retail for s in slots]), (0, [None, None]))

    def test_a_field_without_a_slot_symbol_votes_by_the_address_it_reaches(self):
        # A library object addresses its `.bss` through the section, +4.
        obj = _Obj()
        code = obj.section(struct.pack("<i", 4))
        bss = obj.section(b"", ".bss", _BSS, size=8)
        obj.symbol("_A", bss.index, 0)
        obj.symbol("_B", bss.index, 4, 3)
        obj.reloc(code, 0, obj.symbol(".bss", bss.index, 0, 3))
        f = obj.contribution("l.obj", code, candidate=0x401000, retail=0x1000)
        contribs = {("l.obj", 1): f,
                    ("l.obj", 2): obj.contribution("l.obj", bss, candidate=0x406000)}
        candidate = _Memory({0x1000: struct.pack("<I", 0x406004)})
        expected = _Memory({0x1000: struct.pack("<I", 0x405014)}, sections=_LAYOUT)
        _conflicts, _details, slots = link_diff.place_uninitialized(contribs, expected, candidate)
        self.assertEqual({s.name: s.retail for s in slots}, {"_A": None, "_B": 0x5014})

    def test_absolute_fields_compare_as_bytes(self):
        # `mov eax, fs:__except_list`: the external resolves to 0 in both images.
        obj = _Obj()
        code = obj.section(b"\x64\xa1" + bytes(4))
        obj.reloc(code, 2, obj.symbol("__except_list"))
        f = obj.contribution("x.obj", code, candidate=0x401000, retail=0x1000)
        candidate = _Memory({0x1000: b"\x64\xa1" + bytes(4)}, sections=_LAYOUT)
        expected = _Memory({0x1000: b"\x64\xa1" + bytes(4)}, sections=_LAYOUT)
        translate = lambda rva, end=True: set()
        ids = type("Ids", (), {"lookup": lambda self, *a, **k: set()})()
        self.assertEqual(link_diff.compare(f, expected, candidate, translate, ids), (0, 0, 0))
        other = _Memory({0x1000: b"\x64\xa1\x04\0\0\0"}, sections=_LAYOUT)
        self.assertEqual(link_diff.compare(f, other, candidate, translate, ids), (1, 0, 0))

    def test_unnamed_sections_get_their_candidate_address_from_a_reference(self):
        # initnum.obj: `.bss` of function-local statics the map does not list,
        # and a COMDAT whose symbol resolves to another object's copy.
        obj = _Obj()
        code = obj.section(struct.pack("<2i", 4, 0))
        bss = obj.section(b"", ".bss", _BSS, size=12)
        comdat = obj.section(b"\xc3", ".text", _TEXT | _COMDAT)
        obj.reloc(code, 0, obj.symbol("_grping", bss.index, 8, 3))
        obj.reloc(code, 4, obj.symbol("?inl@@YAXXZ", comdat.index, 0))
        f = obj.contribution("LIBCMT:initnum.obj", code, candidate=0x401000)
        contribs = {("LIBCMT:initnum.obj", s.index): c for s, c in (
            (code, f), (bss, obj.contribution("LIBCMT:initnum.obj", bss)),
            (comdat, obj.contribution("LIBCMT:initnum.obj", comdat)))}
        candidate = _Memory({0x1000: struct.pack("<2I", 0x40600c, 0x401800)})
        self.assertEqual(link_diff.place_candidate(contribs, candidate), 1)
        self.assertEqual(contribs[("LIBCMT:initnum.obj", 2)].candidate, 0x406000)
        self.assertIsNone(contribs[("LIBCMT:initnum.obj", 3)].candidate)

    def test_a_discarded_copy_of_another_body_is_not_placed(self):
        # f calls the COMDAT `?equal`; LINK kept another object's compilation
        # of it (two other bytes). The discarded section is not at that address.
        obj = _Obj()
        code = obj.section(b"\xe8" + bytes(4) + b"\xc3")
        comdat = obj.section(b"\x8b\xc1\xc3", ".text", _TEXT | _COMDAT)
        obj.reloc(code, 1, obj.symbol("?equal@@YAXXZ", comdat.index, 0),
                  typ=link_diff._REL_REL32)
        f = obj.contribution("l.obj", code, candidate=0x401000, retail=0x1000)
        other = obj.contribution("l.obj", comdat)
        contribs = {("l.obj", 1): f, ("l.obj", 2): other}
        image = {0x1000: b"\xe8" + struct.pack("<i", 0x1800 - 0x1005) + b"\xc3",
                 0x1800: b"\x33\xc0\xc3"}
        candidate = _Memory(dict(image))
        expected = _Memory(dict(image), sections=_LAYOUT)
        link_diff.propagate(contribs, expected, candidate)
        self.assertEqual((other.candidate, other.retail), (None, None))
        candidate.blocks[0x1800] = expected.blocks[0x1800] = b"\x8b\xc1\xc3"
        f.same = None
        link_diff.propagate(contribs, expected, candidate)
        self.assertEqual((other.candidate, other.retail), (0x401800, 0x1800))

    def test_external_references_place_the_object_that_defines_the_symbol(self):
        # Two identical callers name `__pctype`, 8 bytes into ctype.obj's
        # `.data`, which no reviewed row places; a wrongly placed pointer
        # table (nothing but fields) votes for a place outside any section.
        caller = _Obj()
        code = caller.section(b"\xa1" + bytes(4))
        caller.reloc(code, 1, caller.symbol("__pctype"))
        table = _Obj()
        pointers = table.section(bytes(4), ".data", _DATA)
        table.reloc(pointers, 0, table.symbol("__pctype"))
        ctype = _Obj()
        data = ctype.section(bytes(16), ".data", _DATA)
        ctype.symbol("__pctype", data.index, 8)
        d = ctype.contribution("LIBCMT:ctype.obj", data, candidate=0x405000)
        contribs = {
            ("a.obj", 1): caller.contribution("a.obj", code, candidate=0x401000, retail=0x1000),
            ("b.obj", 1): caller.contribution("b.obj", code, candidate=0x401010, retail=0x1010),
            ("t.obj", 1): table.contribution("t.obj", pointers, candidate=0x405100,
                                             retail=0x4100),
            ("LIBCMT:ctype.obj", 1): d}
        candidate = _Memory({0x1000: b"\xa1" + struct.pack("<I", 0x405008),
                             0x1010: b"\xa1" + struct.pack("<I", 0x405008),
                             0x5100: struct.pack("<I", 0x405008)})
        expected = _Memory({0x1000: b"\xa1" + struct.pack("<I", 0x404208),
                            0x1010: b"\xa1" + struct.pack("<I", 0x404208),
                            0x4100: struct.pack("<I", 0x12345678)}, sections=_LAYOUT)
        self.assertEqual(link_diff.place_referenced(contribs, expected, candidate), 1)
        self.assertEqual(d.retail, 0x4200)
        self.assertEqual(link_diff.place_referenced(contribs, expected, candidate), 0)
        # A place in a section of the other kind is refused.
        d.retail = None
        expected.blocks[0x1000] = expected.blocks[0x1010] = b"\xa1" + struct.pack("<I", 0x401808)
        for c in contribs.values():
            c.same = None
        self.assertEqual(link_diff.place_referenced(contribs, expected, candidate), 0)
        self.assertIsNone(d.retail)

    def _eh_case(self, retail_states=1):
        """A function whose bytes differ, its `.text$x` (one funclet, the
        handler stub) and `.xdata$x` (FuncInfo, one unwind entry)."""
        obj = _Obj()
        code = obj.section(b"\x6a\xff\x68" + bytes(4) + b"\x64\xa1" + bytes(4) + b"\x90\xc3")
        funclets = obj.section(b"\x8d\x4d\xcc\xe9" + bytes(4) + b"\xb8" + bytes(4) + b"\xe9"
                               + bytes(4), ".text$x", _TEXT | _COMDAT)
        tables = obj.section(struct.pack("<IIIII", 0x19930520, 1, 20, 0, 0)
                             + struct.pack("<iI", -1, 0), ".xdata$x", _DATA | _COMDAT)
        obj.reloc(code, 3, obj.symbol("$L2", funclets.index, 8, 6))
        obj.reloc(funclets, 4, obj.symbol("??1T@@QAE@XZ"), typ=link_diff._REL_REL32)
        info = obj.symbol("$T1", tables.index, 0, 3)
        obj.reloc(funclets, 9, info)
        obj.reloc(funclets, 14, obj.symbol("___CxxFrameHandler"), typ=link_diff._REL_REL32)
        obj.reloc(tables, 8, info)
        obj.reloc(tables, 24, obj.symbol("$L1", funclets.index, 0, 6))
        f = obj.contribution("x.obj", code, candidate=0x401000, retail=0x1100, name="?f@@YAXXZ")
        contribs = {("x.obj", 1): f, ("x.obj", 2): obj.contribution("x.obj", funclets),
                    ("x.obj", 3): obj.contribution("x.obj", tables)}

        def image(at, handler, info_at, offset, tail):
            return {at: b"\x6a\xff\x68" + struct.pack("<I", 0x400000 + handler)
                        + b"\x64\xa1" + bytes(4) + tail,
                    handler - 8: b"\x8d\x4d" + offset + b"\xe9" + bytes(4) + b"\xb8"
                                 + struct.pack("<I", 0x400000 + info_at) + b"\xe9" + bytes(4),
                    info_at: struct.pack("<IIIII", 0x19930520, 1, 0x400000 + info_at + 20, 0, 0)
                             + struct.pack("<iI", -1, 0x400000 + handler - 8) + bytes(8)}
        candidate = _Memory(image(0x1000, 0x1808, 0x3000, b"\xcc", b"\x90\xc3"))
        retail = image(0x1100, 0x1908, 0x3100, b"\xc8", b"\x91\xc3")
        if retail_states != 1:
            retail[0x3100] = retail[0x3100][:4] + struct.pack("<I", retail_states) \
                + retail[0x3100][8:]
        return contribs, _Memory(retail, sections=_LAYOUT), candidate

    def test_exception_sections_of_a_differing_function_are_placed_by_structure(self):
        contribs, expected, candidate = self._eh_case()
        self.assertEqual(link_diff.place_handlers(contribs, expected, candidate), 1)
        funclets, tables = contribs[("x.obj", 2)], contribs[("x.obj", 3)]
        self.assertEqual((funclets.candidate, funclets.retail), (0x401800, 0x1900))
        self.assertEqual((tables.candidate, tables.retail), (0x403000, 0x3100))
        self.assertTrue(funclets.nonexact and not tables.nonexact)
        # The funclet's frame offset differs (cc, c8): the function's own difference.
        self.assertFalse(link_diff._same_bytes(funclets, expected, candidate))

    def test_exception_sections_with_fs_load_before_handler_push(self):
        contribs, expected, candidate = self._eh_case()
        # SCampaign::load (0x48a310) loads fs:[0] before pushing its handler.
        prologue = expected.blocks[0x1100]
        expected.blocks[0x1100] = prologue[7:13] + prologue[:7] + b"\x50\xc3"
        self.assertEqual(link_diff.place_handlers(contribs, expected, candidate), 1)
        self.assertEqual(contribs[("x.obj", 2)].retail, 0x1900)

    def test_exception_sections_behind_eh_prolog(self):
        # /O1: `mov eax, handler; call __EH_prolog` opens the function.
        contribs, expected, candidate = self._eh_case()
        f = contribs[("x.obj", 1)]
        f.obj.raw[1] = b"\xb8" + bytes(4) + b"\xe8" + bytes(4) + b"\x90\xc3"
        f.section.raw_size = 12
        f.obj.relocations[0].site = 1
        f.obj.reloc(f.section, 6, f.obj.symbol("__EH_prolog"), typ=link_diff._REL_REL32)
        candidate.blocks[0x1000] = b"\xb8" + struct.pack("<I", 0x401808) + b"\xe8" + bytes(4) \
            + b"\x90\xc3"
        expected.blocks[0x1100] = b"\xb8" + struct.pack("<I", 0x401908) + b"\xe8" + bytes(4) \
            + b"\x91\xc3"
        self.assertEqual(link_diff.place_handlers(contribs, expected, candidate), 1)
        self.assertEqual(contribs[("x.obj", 2)].retail, 0x1900)

    def test_exception_sections_stay_unplaced_when_the_states_differ(self):
        contribs, expected, candidate = self._eh_case(retail_states=2)
        self.assertEqual(link_diff.place_handlers(contribs, expected, candidate), 0)
        self.assertEqual([c.retail for c in contribs.values()], [0x1100, None, None])
        self.assertIsNone(contribs[("x.obj", 2)].candidate)

    def test_cleanup_stubs_of_a_differing_function_are_placed_by_its_pushes(self):
        # A function with two local statics: `push offset _$E30` twice, its
        # bytes differing from retail's in one instruction; the stubs behind
        # it. Retail pushes 0x2040 and 0x2060 in the same order.
        obj = _Obj()
        body = b"\x68" + bytes(4) + b"\x90\x68" + bytes(4) + b"\xc3"
        function = obj.section(body)
        first = obj.section(b"\xb9" + bytes(4) + b"\xc3")
        second = obj.section(b"\xb9" + bytes(4) + b"\xc2")
        obj.reloc(function, 1, obj.symbol("_$E29", first.index, 0, 3))
        obj.reloc(function, 7, obj.symbol("_$E30", second.index, 0, 3))
        obj.reloc(first, 1, obj.symbol("_a"))
        obj.reloc(second, 1, obj.symbol("_b"))
        f = obj.contribution("FindDlg.obj", function, candidate=0x401000, retail=0x2000, name="?f@@YAXXZ")
        a = obj.contribution("FindDlg.obj", first, candidate=0x401040, name="_$E29")
        b = obj.contribution("FindDlg.obj", second, candidate=0x401060, name="_$E30")
        contribs = {("FindDlg.obj", x.section.index): x for x in (f, a, b)}
        push = lambda va: b"\x68" + struct.pack("<I", va)
        candidate = _Memory({0x1000: push(0x401040) + b"\x90" + push(0x401060) + b"\xc3"},
                            sections=((".text", 0x1000, 0x1000, 0, 0),))
        retail = {0x2000: push(0x402040) + b"\x91" + push(0x402060) + b"\xc3",
                  0x2040: b"\xb9\x10\x50\x40\x00\xc3", 0x2060: b"\xb9\x20\x50\x40\x00\xc2"}
        expected = _Memory(dict(retail), sections=_LAYOUT)
        inventory = [(0x2000, 12), (0x2040, 6), (0x2060, 6)]
        with mock.patch.object(link_diff, "retail_code", return_value=inventory):
            self.assertEqual(link_diff.place_cleanups(contribs, expected, candidate), 2)
            self.assertEqual((a.retail, b.retail), (0x2040, 0x2060))
            # Another number of pushes in retail: nothing is paired.
            a.retail = b.retail = None
            expected.blocks[0x2000] = push(0x402040) + b"\x91\x90" + bytes(4) + b"\xc3"
            self.assertEqual(link_diff.place_cleanups(contribs, expected, candidate), 0)
            # Retail holds other bytes at the second address: that stub stays.
            expected = _Memory({**retail, 0x2060: b"\xb9\x20\x50\x40\x00\xc3"},
                               sections=_LAYOUT)
            self.assertEqual(link_diff.place_cleanups(contribs, expected, candidate), 1)
            self.assertEqual((a.retail, b.retail), (0x2040, None))

    def test_import_tables_and_stale_identities(self):
        obj = _Obj()
        descriptor = obj.contribution("kernel32:KERNEL32.dll", obj.section(bytes(20), ".idata$2"))
        self.assertTrue(link_diff._import_table(descriptor))
        self.assertFalse(link_diff._import_table(
            obj.contribution("x.obj", obj.section(bytes(4), ".data", _DATA))))
        import os
        with tempfile.TemporaryDirectory() as tmp:
            objs = Path(tmp) / "base"
            objs.mkdir()
            table = Path(tmp) / "address_identities.tsv"
            for name, when in (("rmg_river.obj", 200), ("widget.obj", 50), ("notes.txt", 300)):
                (objs / name).write_bytes(b"")
                os.utime(objs / name, (when, when))
            self.assertEqual(link_diff.stale_objects(objs, table), [], "no table yet")
            table.write_text("")
            os.utime(table, (100, 100))
            self.assertEqual(link_diff.stale_objects(objs, table), ["rmg_river"])
            # A delink that leaves the table's content alone does not touch
            # the file; the objects it writes say when it ran.
            delinked = Path(tmp) / "delink"
            delinked.mkdir()
            (delinked / "widget.c.obj").write_bytes(b"")
            os.utime(delinked / "widget.c.obj", (150, 150))
            self.assertEqual(link_diff.stale_objects(objs, table, delinked), ["rmg_river"])
            os.utime(delinked / "widget.c.obj", (250, 250))
            self.assertEqual(link_diff.stale_objects(objs, table, delinked), [])

    def test_import_thunks_are_contributions(self):
        # `jmp [__imp__RtlUnwind@16]` at 0x401000; the slot is IAT 0x403010.
        class Image(_Memory):
            def directory(self, index):
                return (0x3000, 0x40) if index == 12 else (0, 0)
        thunk = b"\xff\x25" + struct.pack("<I", 0x403010)
        candidate = Image({0x1000: thunk + b"\xff\x25" + struct.pack("<I", 0x405000) + b"\xc3"})
        symbols = [link_diff.MapSymbol(0x401000, "_RtlUnwind@16", "kernel32:KERNEL32.dll", False),
                   link_diff.MapSymbol(0x401006, "_notAnImport", "x:y.obj", False),
                   link_diff.MapSymbol(0x40100c, "_ret", "x:y.obj", False),
                   link_diff.MapSymbol(0x401000, "_main", "main.obj", False)]

        class Ids:
            def lookup(self, unit, name, static=False):
                return {"_RtlUnwind@16": {0x5f340}}.get(name, set())
        contribs = {}
        self.assertEqual(link_diff.import_thunks(contribs, symbols, Ids(), candidate), 1)
        (key, c), = contribs.items()
        self.assertEqual((key[0], c.name, c.candidate, c.retail, c.size, c.code),
                         ("kernel32:KERNEL32.dll", "_RtlUnwind@16", 0x401000, 0x5f340, 6, True))
        (reloc,) = link_diff._fields(c)
        self.assertEqual((reloc.site, c.obj.symbols[reloc.symbol_index].name),
                         (2, "__imp__RtlUnwind@16"))
        self.assertEqual(link_diff._target(c, reloc, candidate, 0x1000), 0x3010)
        self.assertTrue(link_diff._holds(c, candidate, 0x401000))
        # A symbol an object's section defines is that section's, not a thunk.
        self.assertEqual(link_diff.import_thunks(contribs, symbols, Ids(), candidate), 0)

    def test_library_sections_are_placed_beside_their_placed_neighbours(self):
        # iostream.obj: a ten-byte initializer thunk, the body it calls and a
        # named function, one behind another; only the function has a row.
        obj = _Obj()
        thunk = obj.section(b"\xe8" + bytes(4) + b"\xe9" + bytes(4), flags=0x60100020)
        body = obj.section(b"\xb9" + bytes(4) + b"\xc3", flags=0x60100020)
        named = obj.section(b"\x8b\xc1\xc3", flags=0x60100020)
        inner = obj.symbol("_$E16", body.index, 0, 3)
        obj.reloc(thunk, 1, inner, typ=link_diff._REL_REL32)
        obj.reloc(thunk, 6, inner, typ=link_diff._REL_REL32)
        obj.reloc(body, 1, obj.symbol("_cin"))
        tag = "libcpmt:iostream.obj"
        a = obj.contribution(tag, thunk, candidate=0x401000, name="_$E18")
        b = obj.contribution(tag, body, candidate=0x40100a, name="_$E16")
        c = obj.contribution(tag, named, candidate=0x401010, retail=0x2010, name="?f@@YAXXZ")
        contribs = {(tag, s.index): x for s, x in ((thunk, a), (body, b), (named, c))}
        image = b"\xe8" + bytes(4) + b"\xe9" + bytes(4) + b"\xb9" + bytes(4) + b"\xc3\x8b\xc1\xc3"
        candidate = _Memory({0x1000: image})
        expected = _Memory({0x2000: image}, sections=_LAYOUT)
        self.assertEqual(link_diff.place_siblings(contribs, expected, candidate, {"libcpmt"}), 2)
        self.assertEqual((a.retail, b.retail), (0x2000, 0x200a))
        # Not for an image object, and not where retail holds other bytes.
        for x in (a, b):
            x.retail = None
        self.assertEqual(link_diff.place_siblings(contribs, expected, candidate, set()), 0)
        expected.blocks[0x2000] = image[:10] + b"\xb8" + image[11:]
        self.assertEqual(link_diff.place_siblings(contribs, expected, candidate, {"libcpmt"}), 0)

    def _data_layout(self, pieces):
        """Contributions of one object laid out as `pieces` says:
        (name, bytes, flags, candidate VA, retail RVA or None)."""
        obj = _Obj()
        contribs, blocks = {}, {}
        for name, raw, flags, va, rva in pieces:
            section = obj.section(raw, ".rdata", flags)
            contribs[("uuid:guids.obj", section.index)] = obj.contribution(
                "uuid:guids.obj", section, candidate=va, retail=rva, name=name)
            blocks[va - 0x400000] = raw
        return obj, contribs, _Memory(blocks)

    def test_data_between_two_placed_contributions_is_placed_by_the_layout(self):
        # A GUID and a string nothing kept reads, between two placed tables.
        # The paddings differ (4 bytes before the last table in the
        # candidate, 12 in retail): the replay puts each link on its own
        # alignment and still arrives at the second table.
        plain4, plain8, plain16 = 0x40300040, 0x40400040, 0x40500040
        guid, text = bytes(range(16)), b"exp\0"
        obj, contribs, candidate = self._data_layout((
            ("_first", b"\1" * 6, plain4, 0x403000, 0x3404),
            ("_IID_IDropTarget", guid, plain8, 0x403008, None),
            ("??_C@_03CDGJ@exp?$AA@", text, plain4 | _COMDAT, 0x403018, None),
            ("_last", b"\2" * 8, plain16, 0x403020, 0x3430)))
        first, a, b, last = contribs.values()
        retail = {0x3404: b"\1" * 6, 0x3410: guid, 0x3420: text, 0x3430: b"\2" * 8}
        expected = _Memory(dict(retail), sections=_LAYOUT)
        self.assertEqual(link_diff.place_between(contribs, expected, candidate), 2)
        self.assertEqual((a.retail, b.retail), (0x3410, 0x3420))
        # Retail holds other bytes there: that link stays unplaced.
        a.retail = b.retail = None
        expected.blocks[0x3420] = b"log\0"
        self.assertEqual(link_diff.place_between(contribs, expected, candidate), 1)
        self.assertEqual((a.retail, b.retail), (0x3410, None))
        # The second table lies elsewhere: something between changed size.
        a.retail, last.retail = None, 0x3440
        expected = _Memory(dict(retail), sections=_LAYOUT)
        self.assertEqual(link_diff.place_between(contribs, expected, candidate), 0)
        # Nothing is placed without a placed contribution on each side.
        last.retail = None
        self.assertEqual(link_diff.place_between(contribs, expected, candidate), 0)

    def test_a_chain_passes_a_comdat_placed_elsewhere_and_keeps_unlisted_stretches(self):
        # Three vtables, the middle one's identity being another object's
        # copy; a table nothing names; eight bytes of statics the map does
        # not list; the next placed table.
        vtable, plain = 0x40300040 | _COMDAT, 0x40300040
        table = bytes(range(0x20, 0x2c))
        pieces = (("??_7A@@6B@", b"\3" * 16, vtable, 0x403000, 0x3100),
                  ("??_7B@@6B@", b"\4" * 16, vtable, 0x403010, 0x3800),
                  ("_table", table, plain, 0x403020, None),
                  ("_next", b"\5" * 4, plain, 0x403034, 0x3134))
        obj, contribs, candidate = self._data_layout(pieces)
        unplaced = list(contribs.values())[2]
        expected = _Memory({0x3100: b"\3" * 16, 0x3110: b"\4" * 16, 0x3120: table,
                            0x3134: b"\5" * 4}, sections=_LAYOUT)
        self.assertEqual(link_diff.place_between(contribs, expected, candidate), 1)
        self.assertEqual(unplaced.retail, 0x3120)
        # A plain section placed elsewhere is where the layouts differ: the
        # search does not reach past it.
        unplaced.retail = None
        list(contribs.values())[1].section.characteristics = plain
        self.assertEqual(link_diff.place_between(contribs, expected, candidate), 0)

    def test_pull_order_reads_the_hint_name_records_in_address_order(self):
        # Two DLLs whose IAT order is the sort's, not the load order; an
        # ordinal import has no record and no place in it.
        kernel = link_diff.Import("KERNEL32.dll", 0, [("Sleep", 0, 0x10), ("GetVersion", 0, 0x14),
                                                     (23, -1, 0x18)], [0x330, 0x300, None])
        user = link_diff.Import("USER32.dll", 0, [("MoveWindow", 0, 0x20)], [0x310])
        edits = _edits("import-dll-name\tKERNEL32.dll\t-\tKeRNeL32.dll\tKERNEL32.dll\tx\ty\n")
        self.assertEqual(link_diff.pull_order([kernel, user], edits),
                         [("kernel32.dll", "GetVersion"), ("user32.dll", "MoveWindow"),
                          ("kernel32.dll", "Sleep")])

    def test_pull_order_uses_a_longest_subsequence(self):
        def imports(names):
            thunks = [(name, 0, index * 4) for index, name in enumerate(names)]
            return [link_diff.Import("game.dll", 0, thunks, list(range(len(names))))]

        # A longest contiguous match can strand both C and E across B.
        with mock.patch.object(link_diff, "import_table",
                               side_effect=[imports("ABCDE"), imports("ACEDB")]):
            count, total, rows = link_diff.pull_order_difference(None, None, _edits(""))
        self.assertEqual((count, total), (3, 5))
        self.assertEqual(rows, [
            "retail #1 [('game.dll', 'B')], candidate #1 []",
            "retail #3 [('game.dll', 'D')], candidate #2 []",
            "retail #5 [], candidate #3 [('game.dll', 'D'), ('game.dll', 'B')]",
        ])

    def test_a_unique_string_literal_is_placed_by_its_bytes(self):
        # Two literals only a non-exact function reads, a table, and a
        # literal whose bytes retail holds twice.
        literal = 0x40300040 | _COMDAT
        layout = ((".text", 0x1000, 0x2000, 0, 0x2000), (".rdata", 0x3000, 0x100, 0, 0x100))
        obj = _Obj()
        contribs, blocks = {}, {}
        for name, raw, va in (("??_C@_09A@Seed?3?5?$CFu?6?$AA@", b"Seed: %u\n\0", 0x403000),
                              ("??_C@_07B@zone?$CFd?$AA@", b"zone%d\0", 0x40300c),
                              ("_table", b"\7" * 8, 0x403014),
                              ("??_C@_03C@abc?$AA@", b"abc\0", 0x40301c)):
            section = obj.section(raw, ".rdata", 0x40300040 if name == "_table" else literal)
            contribs[("rmg.obj", section.index)] = obj.contribution(
                "rmg.obj", section, candidate=va, name=name)
            blocks[va - 0x400000] = raw
        seed, zone, table, abc = contribs.values()
        candidate = _Memory(blocks, sections=layout)
        image = bytearray(0x100)
        image[0x40:0x4a] = b"Seed: %u\n\0"
        image[0x60:0x67] = b"zone%d\0"
        image[0x80:0x84] = image[0x90:0x94] = b"abc\0"
        expected = _Memory({0x3000: bytes(image)}, sections=layout)
        self.assertEqual(link_diff.place_literals(contribs, expected, candidate), 2)
        self.assertEqual((seed.retail, zone.retail, table.retail, abc.retail),
                         (0x3040, 0x3060, None, None))
        # Retail holds the bytes inside a placed contribution, or off the
        # literal's alignment: not there.
        seed.retail = zone.retail = None
        table.retail = 0x305c
        table.section.raw_size = 8
        self.assertEqual(link_diff.place_literals(contribs, expected, candidate), 1)
        self.assertEqual((seed.retail, zone.retail), (0x3040, None))
        table.retail = seed.retail = None
        image[0x60:0x67], image[0x62:0x69] = bytes(7), b"zone%d\0"
        expected = _Memory({0x3000: bytes(image)}, sections=layout)
        self.assertEqual(link_diff.place_literals(contribs, expected, candidate), 1)
        self.assertIsNone(zone.retail)
        # Two candidate addresses hold the bytes: neither is placed.
        seed.retail = None
        second = obj.section(b"Seed: %u\n\0", ".rdata", literal)
        contribs[("game.obj", second.index)] = obj.contribution(
            "game.obj", second, candidate=0x403040, name=seed.name)
        candidate.blocks[0x3040] = b"Seed: %u\n\0"
        self.assertEqual(link_diff.place_literals(contribs, expected, candidate), 0)

    def test_an_identical_copy_takes_the_place_of_the_copy_that_has_one(self):
        # arccore.obj's and arcex.obj's `??_R0PAVCArchiveException@@@8`: LINK
        # kept one, both have its candidate address, one has an identity.
        descriptor = bytes(4) * 2 + b".PAVCArchiveException@@\0"
        obj, contribs, candidate = self._data_layout((
            ("??_R0PAVCArchiveException@@@8", descriptor, 0x40400040 | _COMDAT, 0x403000, 0x3100),
            ("??_R0PAVCArchiveException@@@8", descriptor, 0x40400040 | _COMDAT, 0x403000, None)))
        kept, copy = contribs.values()
        expected = _Memory({0x3100: descriptor}, sections=_LAYOUT)
        self.assertEqual(link_diff.place_between(contribs, expected, candidate), 1)
        self.assertEqual(copy.retail, 0x3100)
        self.assertEqual(link_diff.place_between(contribs, expected, candidate), 0)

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

    def test_fold_mates_are_noted_for_a_body_with_its_own_name(self):
        # rmg_river's `isBlocked` is the copy the candidate kept of its fold
        # with road's; the placements name retail's copy (inside rmg_road)
        # by river's spelling. It has an identity and is no part of river's
        # own range.
        obj = _Obj()
        body = obj.section(b"\xc3" * 8)
        obj.symbol("?isBlocked@TRiverOp@@UAEHXZ", body.index)
        symbols = [link_diff.MapSymbol(0x401000, name, "rmg_river.obj", False)
                   for name in ("?isBlocked@TRiverOp@@UAEHXZ", "?isBlocked@TRoadOp@@UAEHXZ")]

        class Ids:
            def lookup(self, unit, name, static=False):
                return {"?isBlocked@TRiverOp@@UAEHXZ": {0x2223}}.get(name, set())
        with mock.patch.object(link_diff, "_objects", return_value={"rmg_river.obj": obj}):
            contribs = link_diff.contributions(symbols, Ids(), Path("."), [])
        c = contribs[("rmg_river.obj", body.index)]
        self.assertEqual((c.candidate, c.retail, c.mates),
                         (0x401000, 0x2223, ("?isBlocked@TRoadOp@@UAEHXZ",)))
        self.assertEqual(link_diff._homes({"rmg_river.obj": [c]}), {})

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

    def test_homes_are_where_the_objects_own_functions_are(self):
        inline_symbol = lambda index: type("Symbol", (), {
            "name": ".text", "section": index, "value": 0, "storage_class": 3,
            "aux_count": 1, "offset": 0})()

        def obj(tag, own=(), inline=(), **more):
            o = _Obj()
            o.data = bytes(18 + 14) + bytes([link_diff._SELECT_ANY]) + bytes(8)
            out = []
            for rva in own:
                out.append(o.contribution(tag, o.section(b"\xc3"), candidate=0x500000 + rva,
                                          retail=rva))
            for rva in inline:
                section = o.section(b"\xc3")
                o.symbols[len(o.symbols)] = inline_symbol(section.index)
                out.append(o.contribution(tag, section, candidate=0x500000 + rva, retail=rva))
            for rva, extra in more.items():
                rva = int(rva[1:], 16)
                name = extra.pop("section", ".text")
                out.append(o.contribution(tag, o.section(b"\xc3", name),
                                          candidate=0x500000 + rva, retail=rva, **extra))
            return out
        # Army: its functions, then template members; font (an archive member):
        # three header bodies kept in Army's range, its own code far behind;
        # artifact: one header body kept in Army's range, its functions, and a
        # template member behind them; stdafx: nothing of its own.
        objects = {
            "Army.obj": obj("Army.obj", own=(0x1000, 0x1100), inline=(0x1600, 0x1800)),
            "artifact.obj": obj("artifact.obj", own=(0x1ee0, 0x2360),
                                inline=(0x1180, 0x1ec0, 0x3010)),
            "Libraries:font.obj": obj("Libraries:font.obj", own=(0x4a000, 0x4a100),
                                      inline=(0x1200, 0x1300, 0x1400)),
            "stdafx.obj": obj("stdafx.obj", inline=(0x1700,)),
            "Libraries:gamecontext.obj": obj("Libraries:gamecontext.obj",
                                             inline=(0x49780, 0x497e0))}
        # gamecontext has only header bodies, between the others' ranges:
        # they are its range. stdafx's lies inside Army's: no range.
        self.assertEqual(link_diff._homes(objects), {
            "Army.obj": (0x1000, 0x1800), "artifact.obj": (0x1ec0, 0x3010),
            "Libraries:font.obj": (0x4a000, 0x4a100),
            "Libraries:gamecontext.obj": (0x49780, 0x497e0)})

    def test_homes_leave_out_folds_and_funclets(self):
        # rmg_river: two functions of its own, `setLineType` placed through its
        # fold-mate inside rmg_road (retail kept road's copy), `setTile` at an
        # address road's name shares, and funclets far behind.
        obj = _Obj()
        placed = lambda rva, name=".text", **more: obj.contribution(
            "rmg_river.obj", obj.section(b"\xc3", name), candidate=0x500000 + rva,
            retail=rva, **more)
        sections = [placed(0x1000), placed(0x1100),
                    placed(0x2330, mates=("?setLineType@TRoadOp@@UAEXXZ",)),
                    placed(0x2350),
                    placed(0x9000, ".text$x"), placed(0x9010, ".text$x"),
                    placed(0x9020, ".text$x"), placed(0x9030, ".text$x")]
        names_at = {0x2350: {"?setTile@TRiverOp@@UAEXXZ", "?setTile@TRoadOp@@UAEXXZ"}}
        self.assertEqual(link_diff._homes({"rmg_river.obj": sections}, names_at),
                         {"rmg_river.obj": (0x1000, 0x1100)})
        self.assertEqual(link_diff._homes({"rmg_river.obj": sections}),
                         {"rmg_river.obj": (0x1000, 0x2350)})
        self.assertEqual(link_diff._homes({"x.obj": sections[4:]}), {},
                         "funclets alone give no range")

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

    def test_same_initializer_follows_a_tail_jump_in_the_retail_inventory(self):
        # The /O1 `<string>` guard: 25 bytes ending `jmp $E19`, padded to 32;
        # the editors' census counts it and the 12-byte body behind it as one
        # 44-byte function.
        guard = (b"\x8a\x0d" + bytes(4) + b"\xb0\x01\x84\xc8\x75\x08\x0a\xc8\x88\x0d"
                 + bytes(4) + b"\xe9" + bytes(4) + b"\x90" * 7)
        obj = _Obj()
        section = obj.section(guard)
        flag = obj.symbol("??_B?1???id@?$ctype@G@std@@$D@@9@51")
        obj.reloc(section, 2, flag)
        obj.reloc(section, 16, flag)
        obj.reloc(section, 21, obj.symbol("_$E19", 2, 0, 3), typ=link_diff._REL_REL32)
        c = obj.contribution("Army.obj", section)
        retail_body = bytearray(guard) + b"\x68\xd0\x1e\x40\x00\xe8\x4e\xdf\x04\x00\x59\xc3"
        retail_body[2:6] = retail_body[16:20] = b"\xa4\xe2\x4c\x00"
        retail_body[21:25] = struct.pack("<i", 7)
        retail = _Memory({0x1ea0: bytes(retail_body)})
        self.assertTrue(link_diff._same_initializer(c, retail, 0x1ea0, 44))
        # A longer retail function is the same initializer only behind a jump.
        plain = _section("a.obj", 1, b"\x55\x8b\xec\xc3")
        longer = _Memory({0x1000: b"\x55\x8b\xec\xc3\x90\x90\xc3"})
        self.assertFalse(link_diff._same_initializer(plain, longer, 0x1000, 7))
        retail_body[25] = 0xCC                # the padding must agree too
        self.assertFalse(link_diff._same_initializer(
            c, _Memory({0x1ea0: bytes(retail_body)}), 0x1ea0, 44))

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
        self.assertEqual(findings, ["retail after b: 1 initializer(s) no candidate runs"])
        # The per-entry list: b.obj's own mask loses its pair and shows up too.
        b_mask.retail = None
        with mock.patch.object(link_diff, "retail_code", return_value=sizes):
            count, findings, listing = link_diff.unpaired_initializers(
                contribs, symbols, identities, retail, candidate)
        self.assertEqual(count, 3)
        self.assertEqual(findings, ["candidate b: 1 of 1 initializer(s) without a retail "
                                    "counterpart",
                                    "retail after b: 1 initializer(s) no candidate runs",
                                    "retail between a and b: 1 initializer(s) no candidate "
                                    "runs"])
        self.assertEqual(listing, ["candidate b _$E1 0x502000 (4 B): no relocated field",
                                   "retail between a and b 0x402f00 (4 B): 558becc3",
                                   "retail after b 0x404f00 (4 B): 558becc3"])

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

    def test_initializer_moved_across_a_function_by_link_order(self):
        # Like rmg's swamp mask: the object emits the initializer before
        # tryAddObject, but LINK places it after that function. The images
        # differ in layout, so the two REL32 displacements differ, too.
        obj = _Obj()
        tag = "rmg.obj"
        lead = obj.contribution(tag, obj.section(b"L"), candidate=0x501000, retail=0x2000)
        code = obj.section(b"\xe8" + bytes(4) + b"\xa3" + bytes(4) + b"\xc3\xcc")
        init = obj.contribution(tag, code, candidate=0x501020, name="_$E27")
        moved = obj.contribution(tag, obj.section(b"M"), candidate=0x501010, retail=0x2100)
        tail = obj.contribution(tag, obj.section(b"T"), candidate=0x501030, retail=0x2300)
        bss = obj.contribution(tag, obj.section(b"", ".bss", _BSS, size=16),
                               candidate=0x404000, retail=0x4000)
        obj.reloc(code, 1, obj.symbol("_check"), link_diff._REL_REL32)
        obj.reloc(code, 6, obj.symbol("_mask", bss.section.index, 4, storage=3))
        contribs = {(tag, c.section.index): c for c in (lead, init, moved, tail, bss)}
        symbols = [link_diff.MapSymbol(0x500000, "___xc_a", "crt.obj", False),
                   link_diff.MapSymbol(0x50000c, "___xc_z", "crt.obj", False)]
        ids = link_diff.Identities.__new__(link_diff.Identities)
        ids.by_unit = {}
        ids.by_name = {"___xc_a": {0x200}, "___xc_z": {0x20c}, "_check": {0x1800}}

        def body(at, call=0x1800, store=0x404004, op=0xa3):
            return struct.pack("<BiBIBB", 0xe8, call - at - 5, op, store, 0xc3, 0xcc)

        def pair(*, entries=(0x402200, 0x402800), got=None, want=None):
            init.retail = None
            candidate = _Memory({0x100000: struct.pack("<3I", 0, init.candidate, 0x501800),
                                 0x101020: got or body(0x101020)})
            retail = _Memory({0x200: struct.pack("<3I", 0, *entries),
                              0x2200: want or body(0x2200), 0x2800: b"other"})
            with mock.patch.object(link_diff, "retail_code", return_value=[(0x2200, 11)]):
                link_diff.pair_initializers(contribs, symbols, ids, retail, candidate)
            return init.retail

        self.assertEqual(pair(), 0x2200)
        self.assertIsNone(pair(entries=(0x402800, 0x402200)))  # different CRT ordinal
        self.assertIsNone(pair(entries=(0x402200, 0x402200)))  # repeated entry
        self.assertIsNone(pair(got=body(0x101020, op=0xa1)))
        self.assertIsNone(pair(want=body(0x2200, op=0xa1)))
        self.assertIsNone(pair(got=body(0x101020, store=0x404008)))
        # Agreement between both images cannot overrule independent targets.
        self.assertIsNone(pair(got=body(0x101020, call=0x1804), want=body(0x2200, call=0x1804)))
        self.assertIsNone(pair(got=body(0x101020, store=0x404008),
                               want=body(0x2200, store=0x404008)))
        init.mates = ("_folded",)
        self.assertIsNone(pair())
        init.mates = ()
        bss.retail = None
        self.assertIsNone(pair())
        bss.retail = 0x4000
        obj.reloc(code, 1, obj.symbol("_unsupported"), typ=1)
        self.assertIsNone(pair())

    def test_icf_copy_does_not_bound_an_initializer(self):
        # rmg.obj emits _$E60 directly after completePlacement. Its ICF
        # survivor lies inside rmg's retail range, beyond the initializer.
        lead = _section("rmg.obj", 1, b"L", candidate=0x501000, retail=0x2000)
        folded = _section("rmg.obj", 2, b"F", candidate=0x501010, retail=0x2400)
        init = _section("rmg.obj", 3, b"init", candidate=0x501020, name="_$E60")
        tail = _section("rmg.obj", 4, b"T", candidate=0x501030, retail=0x2500)
        contribs = {(c.tag, c.section.index): c for c in (lead, folded, init, tail)}
        candidate = _Memory({0x100000: struct.pack("<2I", 0, init.candidate)})
        retail = _Memory({0x200: struct.pack("<2I", 0, 0x402200), 0x2200: b"init"})
        symbols = [link_diff.MapSymbol(0x500000, "___xc_a", "crt.obj", False),
                   link_diff.MapSymbol(0x500008, "___xc_z", "crt.obj", False)]
        identities = type("Ids", (), {"by_name": {"___xc_a": {0x200}, "___xc_z": {0x208}}})()
        for mates, names, expected in [(("other",), {}, 0x2200),
                                       ((), {0x2400: {"body", "other"}}, 0x2200),
                                       ((), {}, None)]:
            with self.subTest(candidate_mates=mates, retail_names=names):
                init.retail = None
                folded.mates = mates
                identities.names_at = names
                with mock.patch.object(link_diff, "retail_code", return_value=[(0x2200, 4)]):
                    link_diff.pair_initializers(contribs, symbols, identities, retail, candidate)
                self.assertEqual(init.retail, expected)

    def test_icf_copy_does_not_move_a_neighbour_of_an_initializer_only_object(self):
        # The first spellbookwindow map entry is a fold among rmg's code.
        # Its own code comes much later. Both random_object_placer (only
        # initializers) and recruit start with identical terrain masks.
        a = _section("a.obj", 1, b"A", candidate=0x501000, retail=0x2000)
        folded = _section("z.obj", 1, b"F", candidate=0x501010, retail=0x2010)
        first = _section("m.obj", 1, b"mask", candidate=0x501020, name="_$E1")
        guard = _section("m.obj", 2, b"init", candidate=0x501030, name="_$E2")
        second = _section("b.obj", 1, b"mask", candidate=0x501040, name="_$E1")
        b = _section("b.obj", 2, b"B", candidate=0x501050, retail=0x3000)
        z = _section("z.obj", 2, b"Z", candidate=0x505000, retail=0x7000)
        contribs = {(c.tag, c.section.index): c for c in (a, folded, first, guard, second, b, z)}
        candidate = _Memory({0x100000: struct.pack("<4I", 0, 0x501020, 0x501030, 0x501040)})
        retail = _Memory({0x200: struct.pack("<4I", 0, 0x402800, 0x402810, 0x402820),
                          0x2800: b"mask", 0x2810: b"init", 0x2820: b"mask"})
        symbols = [link_diff.MapSymbol(0x500000, "___xc_a", "crt.obj", False),
                   link_diff.MapSymbol(0x500010, "___xc_z", "crt.obj", False)]
        ids = type("Ids", (), {"by_name": {"___xc_a": {0x200}, "___xc_z": {0x210}}})()
        sizes = [(0x2800, 4), (0x2810, 4), (0x2820, 4)]
        for mates, names in [(("other",), {}), ((), {0x2010: {"body", "other"}})]:
            with self.subTest(candidate_mates=mates, retail_names=names):
                first.retail = guard.retail = second.retail = None
                folded.mates, ids.names_at = mates, names
                with mock.patch.object(link_diff, "retail_code", return_value=sizes):
                    unpaired, _ = link_diff.pair_initializers(
                        contribs, symbols, ids, retail, candidate)
                self.assertEqual((first.retail, guard.retail, second.retail),
                                 (0x2800, 0x2810, 0x2820))
                self.assertEqual(unpaired, 0)

        # A genuinely placed early entry still bounds the search. These
        # contradictory neighbours leave no valid interval for m.obj.
        first.retail = guard.retail = second.retail = None
        folded.retail, folded.mates, ids.names_at = 0x6f00, (), {}
        with mock.patch.object(link_diff, "retail_code", return_value=sizes):
            link_diff.pair_initializers(contribs, symbols, ids, retail, candidate)
        self.assertEqual((first.retail, guard.retail), (None, None))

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




def _pe(text: bytes, rdata: bytes, data: bytes = b"", data_vsize: int | None = None):
    """A link_diff.Pe over three sections at RVA 0x1000/0x2000/0x3000, each
    with its raw bytes at the same file offset."""
    blob = bytearray(0x4000)
    blob[0x1000:0x1000 + len(text)] = text
    blob[0x2000:0x2000 + len(rdata)] = rdata
    blob[0x3000:0x3000 + len(data)] = data
    return link_diff.Pe(bytes(blob), 0x400000, [
        (".text", 0x1000, len(text), 0x1000, 0x1000),
        (".rdata", 0x2000, len(rdata), 0x2000, 0x1000),
        (".data", 0x3000, data_vsize or len(data), 0x3000, 0x1000)])


class FileGateTest(unittest.TestCase):
    def test_layout_figures_are_gated_for_the_campaign_editor_only(self):
        self.assertIn("section-sizes", link_diff.gated("h3ccmped"))
        self.assertIn("bss-size", link_diff.gated("h3ccmped"))
        self.assertEqual(link_diff.gated("heroes3"), link_diff.GATED)

    def test_section_and_bss_sizes(self):
        retail = _pe(b"\xc3" * 0x30, b"\1" * 8, b"\2" * 0x10, data_vsize=0x40)
        candidate = _pe(b"\xc3" * 0x20, b"\1" * 8, b"\2" * 0x10, data_vsize=0x48)
        slot = mock.Mock(retail=0x3010)                    # retail .bss starts at +0x10
        bss = mock.Mock(candidate=0x403010)                # so does the candidate's
        sizes = link_diff.layout_sizes(retail, candidate, [slot], [bss])
        self.assertEqual(sizes, {"section-sizes": 0x10 + 8, "bss-size": 8})

    def test_padding_compares_fill_between_neighbours_in_both_images(self):
        # f (4 bytes) then g at +0x10 in retail; the candidate puts g at +0x8
        retail = _pe(b"\x55\x8b\xec\xc3" + b"\xcc" * 12 + b"\xc3", b"")
        candidate = _pe(b"\x55\x8b\xec\xc3" + b"\xcc" * 4 + b"\xc3", b"")
        count, rows = link_diff.padding_difference(
            [(0x1000, 0x401000, 4), (0x1010, 0x401008, 1)], retail, candidate)
        self.assertEqual(count, 8)
        self.assertEqual(len(rows), 1)
        # data between them is not padding
        retail = _pe(b"\x55\x8b\xec\xc3" + b"\x01" * 12 + b"\xc3", b"")
        self.assertEqual(link_diff.padding_difference(
            [(0x1000, 0x401000, 4), (0x1010, 0x401008, 1)], retail, candidate)[0], 0)

    def test_data_absent_counts_retail_data_the_candidate_does_not_hold(self):
        table = b"\x0e\0\0\0\x15\0\0\0\x1c\0\0\0"
        pointer = (0x402000).to_bytes(4, "little")
        retail = _pe(b"\xc3", b"\7" * 8 + table + pointer + b"ab\0\0")
        # the candidate holds no table, and the string run elsewhere with
        # another address in its field
        candidate = _pe(b"\xc3", b"\7" * 8 + (0x402008).to_bytes(4, "little") + b"ab\0\0")
        count, rows = link_diff.data_absent(
            retail, candidate, [(0x2000, 0x2008)], [(0x402000, 0x402008)], [])
        self.assertEqual(count, 3)
        self.assertEqual(rows, ["0x402008 .rdata 12 B (3 nonzero)"])
        excluded = link_diff.data_absent(
            retail, candidate, [(0x2000, 0x2008)], [(0x402000, 0x402008)], [(0x2008, 0x2014)])
        self.assertEqual(excluded[0], 0)

    def test_data_absent_leaves_an_address_with_a_zero_high_byte_open(self):
        # a lone code address (0x00401001) ends its run in its zero high
        # byte: the whole word is the field, whatever the candidate holds
        retail = _pe(b"\xc3" * 2, b"\7" * 8 + (0x401001).to_bytes(4, "little") + b"\0" * 4)
        candidate = _pe(b"\xc3" * 2, b"\7" * 8 + (0x401000).to_bytes(4, "little") + b"\0" * 4)
        count, rows = link_diff.data_absent(
            retail, candidate, [(0x2000, 0x2008)], [(0x402000, 0x402008)], [])
        self.assertEqual((count, rows), (0, []))


class LinkStateTest(unittest.TestCase):
    COUNTS = {"headers": 0, "rich": 4, "imports": 2, "rsrc": 0, "code-exact": 10,
              "code-order": 3, "code-unplaced": 20, "code-absent": 30, "data": 40,
              "data-unplaced": 60, "code-nonexact": 140, "initializers": 5,
              "retail-code": 1000, "retail-data": 500, "retail-rsrc": 50}
    FILE = {"file:measured": 20261207, "file:file:same": 90, "file:file:bytes": 100,
            "file:file:size": 100, "file:file:candidate": 100}

    def test_state_round_trips_with_the_file_rows(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "link_state.tsv"
            link_diff.write_state(link_diff.Report({**self.COUNTS, **self.FILE}, {}), path)
            state = link_diff.read_state(path)
        self.assertEqual(state, {**self.COUNTS, **self.FILE})

    def test_write_state_flag(self):
        report = link_diff.Report(dict(self.COUNTS, untranslated=7), {})
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / "c.exe").write_bytes(b"")
            state = root / "link_state.tsv"
            with mock.patch.object(link_diff, "measure", return_value=report), \
                    mock.patch.object(link_diff, "STATE", state), \
                    mock.patch.object(link_diff, "ROOT", root), \
                    mock.patch.object(link_diff, "read_ceiling", return_value={}), \
                    mock.patch.object(link_diff, "read_unplaced", return_value={}), \
                    mock.patch("builtins.print"):
                link_diff.main(["--candidate", str(root / "c.exe")])
                self.assertFalse(state.exists(), "only on request")
                link_diff.main(["--candidate", str(root / "c.exe"), "--write-state"])
            written = link_diff.read_state(state)
        self.assertEqual((written["untranslated"], written["code-exact"]), (7, 10))

    def test_file_rows_replace_only_the_file_rows(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "link_state.tsv"
            link_diff.write_state(link_diff.Report(
                {**self.COUNTS, "file:old:same": 1, "file:old:bytes": 2}, {}), path)
            link_diff.write_file_state(dict(self.FILE), path)
            state = link_diff.read_state(path)
        self.assertEqual(state, {**self.COUNTS, **self.FILE})

    def test_missing_state_renders_nothing(self):
        self.assertIsNone(link_diff.file_summary({}))
        self.assertIsNone(link_diff.file_summary(self.COUNTS))


class FileSegmentsTest(unittest.TestCase):
    def test_same_offset_bytes_per_segment(self):
        retail = _pe(b"\x55\x8b\xec\xc3", b"abcd", b"\1\2", data_vsize=0x40)
        # .text differs in one byte, .data has a larger virtual size
        candidate = _pe(b"\x55\x8b\xec\xc2", b"abcd", b"\1\2", data_vsize=0x48)
        with mock.patch.object(link_diff, "_import_ranges", return_value=[]):
            figures = link_diff.file_segments(retail, candidate, 20261207)
        rows = {row["name"]: row for row in link_diff.file_figures(figures)}
        self.assertEqual(list(rows), ["headers", ".text", ".rdata", ".data", "file"])
        self.assertEqual((rows[".text"]["same"], rows[".text"]["bytes"]), (0xFFF, 0x1000))
        self.assertEqual((rows[".data"]["vsize"], rows[".data"]["candidate-vsize"]), (0x40, 0x48))
        self.assertEqual((rows["file"]["same"], rows["file"]["bytes"]), (0x3FFF, 0x4000))
        line = link_diff.file_summary(figures)
        self.assertEqual(line, "99.99% of the file identical to retail at the same "
                               "offsets (16,383 / 16,384 bytes; file size equal, "
                               "sizes differ: .data)")
        self.assertEqual(link_diff._pct_text(99.999), "99.99%", "never rounds up to 100%")

    def test_merged_import_tables_count_apart(self):
        retail = _pe(b"\xc3", b"abcdefgh")
        with mock.patch.object(link_diff, "_import_ranges", return_value=[(0x2000, 0x2004)]):
            figures = link_diff.file_segments(retail, retail)
        rows = {row["name"]: row for row in link_diff.file_figures(figures)}
        self.assertEqual(rows[".idata"]["bytes"], 4)
        self.assertEqual(rows[".rdata"]["bytes"], 0x1000 - 4)
        self.assertEqual(link_diff.file_summary(figures)[:40],
                         "100% of the file identical to retail at ")


class AlignedDifferenceTest(unittest.TestCase):
    """`aligned_difference`: a function against retail's, instruction by instruction."""

    IDS = type("Ids", (), {"lookup": lambda self, *a, **k: set()})()

    def measure(self, ours: bytes, theirs: bytes, *, relocs=(), translate=None,
                retail=0x1800):
        obj = _Obj()
        raw = bytearray(ours)
        for site, _name, _typ in relocs:
            raw[site:site + 4] = bytes(4)             # the object's addend: none
        code = obj.section(raw)
        for site, name, typ in relocs:
            obj.reloc(code, site, obj.symbol(name, 0), typ)
        f = obj.contribution("x.obj", code, candidate=0x401000, retail=retail)
        candidate = _Memory({0x1000: ours}, sections=_LAYOUT)
        expected = _Memory({retail: theirs}, sections=_LAYOUT)
        translate = translate or (lambda rva, end=True: set())
        both = (link_diff.aligned_difference(f, len(theirs), expected, candidate, translate,
                                             self.IDS),
                link_diff.compare(f, expected, candidate, translate, self.IDS)[0]
                if len(ours) <= len(theirs) else None)
        return both

    #: push ebp; mov ebp, esp; mov eax, [ebp+8]; add eax, [ebp+12]; pop ebp; ret
    BODY = bytes.fromhex("55 8bec 8b4508 03450c 5d c3")

    def test_equal_functions_differ_nowhere(self):
        self.assertEqual(self.measure(self.BODY, self.BODY), (0, 0))

    def test_an_added_instruction_counts_itself_not_the_shift_behind_it(self):
        # the candidate saves esi as well: one byte more, everything behind shifted
        ours = self.BODY[:1] + b"\x56" + self.BODY[1:]
        aligned, _ = self.measure(ours, self.BODY)
        self.assertEqual(aligned, 1)
        # and the other way round: retail has the instruction, the candidate lacks it.
        # Position by position every byte behind it differs.
        aligned, positional = self.measure(self.BODY, ours)
        self.assertEqual(aligned, 1)
        self.assertGreater(positional, 5)

    def test_another_register_is_the_bytes_of_its_encoding(self):
        # mov eax, [ebp+8] against mov ecx, [ebp+8]: one ModRM byte
        ours = self.BODY.replace(bytes.fromhex("8b4508"), bytes.fromhex("8b4d08"))
        self.assertEqual(self.measure(ours, self.BODY), (1, 1))

    def test_an_instruction_without_a_counterpart_counts_whole(self):
        # add eax, [ebp+12] replaced by imul eax, [ebp+12] (one byte longer)
        ours = self.BODY.replace(bytes.fromhex("03450c"), bytes.fromhex("0faf450c"))
        aligned, _ = self.measure(ours, self.BODY)
        self.assertEqual(aligned, 4)

    def test_a_branch_over_an_added_instruction_is_equal_when_the_targets_align(self):
        # test eax, eax; jz end; [nop;] inc eax; end: ret
        theirs = bytes.fromhex("85c0 7401 40 c3")
        ours = bytes.fromhex("85c0 7402 90 40 c3")
        # the displacement differs (1 against 2) and both reach the aligned `ret`
        self.assertEqual(self.measure(ours, theirs)[0], 1)
        # a branch to another instruction than retail's differs by its displacement
        wrong = bytes.fromhex("85c0 7400 40 c3")
        self.assertEqual(self.measure(wrong, theirs), (1, 1))

    def test_a_relocated_field_compares_its_target_not_its_bytes(self):
        # mov eax, [global]; ret - the global lies elsewhere in the candidate
        ours = b"\xa1" + struct.pack("<I", 0x406010) + b"\xc3"
        theirs = b"\xa1" + struct.pack("<I", 0x405020) + b"\xc3"
        relocs = [(1, "_global", None)]
        stands_for = lambda rva, end=True: {0x5020} if rva == 0x6010 else set()
        self.assertEqual(self.measure(ours, theirs, relocs=relocs, translate=stands_for),
                         (0, 0))
        elsewhere = lambda rva, end=True: {0x5024} if rva == 0x6010 else set()
        self.assertEqual(self.measure(ours, theirs, relocs=relocs, translate=elsewhere),
                         (4, 4))
        # a target without a retail identity is `untranslated`, not a difference
        self.assertEqual(self.measure(ours, theirs, relocs=relocs), (0, 0))

    def test_switch_table_entries_follow_the_alignment(self):
        # jmp [eax*4 + table]; case0: inc eax; ret; case1: [nop;] dec eax; ret; table
        def function(base, extra):
            code = bytes.fromhex("ff2485") + bytes(4) + bytes.fromhex("40 c3") \
                + extra + bytes.fromhex("48 c3")
            table = base + len(code)
            code = code[:3] + struct.pack("<I", table) + code[7:]
            return code + struct.pack("<II", base + 7, base + 9 + len(extra))
        theirs = function(0x401800, b"")
        ours = function(0x401000, b"\x90")
        relocs = [(3, ".text", None), (len(ours) - 8, ".text", None),
                  (len(ours) - 4, ".text", None)]
        # the added nop and nothing else: the table and both entries are aligned
        self.assertEqual(self.measure(ours, theirs, relocs=relocs)[0], 1)

    def test_fill_behind_the_last_instruction_is_not_compared(self):
        # the section's raw size includes its fill, the census's extent does not
        self.assertEqual(self.measure(self.BODY + b"\x90" * 5, self.BODY)[0], 0)


class MapReaderTest(unittest.TestCase):
    def test_symbol_names_may_contain_spaces(self):
        # Retail's source paths have spaces ("C:\Dev\Heroes 3 Exp 2\..."),
        # and an anonymous-namespace name carries the path.
        text = (" Address         Publics by Value              Rva+Base     Lib:Object\n\n"
                " 0001:00006c6c       ??_GTDlg@?%C:\\Dev\\Heroes 3 Exp 2\\Editor\\A.cpp544924908@@UAEPAXI@Z"
                " 00407c6c f i A.obj\n"
                " 0001:00000010       _plain 00401010 f   B.obj\n")
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "x.map"
            path.write_text(text, encoding="latin-1")
            rows = link_diff.read_map(path)
        self.assertEqual(len(rows), 2)
        self.assertEqual(rows[0].va, 0x00407c6c)
        self.assertEqual(rows[0].name,
                         "??_GTDlg@?%C:\\Dev\\Heroes 3 Exp 2\\Editor\\A.cpp544924908@@UAEPAXI@Z")
        self.assertEqual(rows[0].tag, "A.obj")
        self.assertEqual((rows[1].va, rows[1].name, rows[1].tag), (0x00401010, "_plain", "B.obj"))


class DataLayoutTest(unittest.TestCase):
    """`data_layout` reads the placed initialized data in candidate order."""

    def _data(self, obj, size, candidate, retail, name):
        section = obj.section(b"\0" * size, name=".data", flags=_DATA)
        return obj.contribution("a.obj", section, candidate=candidate, retail=retail, name=name)

    def test_order_breaks_spacing_and_unplaced_pairs(self):
        image = _Memory({}, sections=_LAYOUT)
        obj = _Obj()
        # retail a(8) b(8) c(4) at 0x4000.., the candidate emits b before a
        b = self._data(obj, 8, 0x404000, 0x4008, "b")
        a = self._data(obj, 8, 0x404008, 0x4000, "a")
        c = self._data(obj, 4, 0x404010, 0x4010, "c")
        breaks, spacing, why, _gaps = link_diff.data_layout([b, a, c], image, image)
        self.assertEqual((breaks, spacing), (1, 0))
        self.assertIn("a.obj a follows", why[0])
        # in order, but the candidate pads 4 bytes more ahead of c
        a2 = self._data(obj, 8, 0x404000, 0x4000, "a")
        b2 = self._data(obj, 8, 0x404008, 0x4008, "b")
        c2 = self._data(obj, 4, 0x404014, 0x4010, "c")
        breaks, spacing, _why, gaps = link_diff.data_layout([a2, b2, c2], image, image)
        self.assertEqual((breaks, spacing), (0, 1))
        self.assertIn("gap 4 B", gaps[0])
        # an unplaced contribution between two placed ones ends the pair
        u = self._data(obj, 4, 0x404010, None, "u")
        c3 = self._data(obj, 4, 0x404014, 0x4010, "c")
        self.assertEqual(link_diff.data_layout([a2, b2, u, c3], image, image)[:2], (0, 0))
        # a contribution of the next output section starts a new run
        r = obj.section(b"\0" * 4, name=".rdata", flags=_DATA)
        low = obj.contribution("a.obj", r, candidate=0x403000, retail=0x3000, name="r")
        self.assertEqual(link_diff.data_layout([low, a2], image, image)[:2], (0, 0))


if __name__ == "__main__":
    unittest.main()

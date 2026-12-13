"""Reviewed COFF sections separate scalar payloads from real pointers."""
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch
import struct
import tempfile
import unittest

from homm3.census.libraries import reviewed_fixed_data_words, reviewed_fixed_immediates
from homm3.census.functions import data_code_pointers
from homm3.census.find_relocs import data_sites, Site
from homm3.census.test_reviewed_runtime_exports import function_symbol
from homm3.verify.test_library_code import _coff, _symbol, CODE, DATA


class FixedLibraryDataTests(unittest.TestCase):
    def fixed(self, damage=False, **changes):
        obj = _coff([('.data', DATA, b'\0' * 4 + b'ENC\0', [(0, 1, 6)])],
                    [_symbol('_table', 0, 1, 2), _symbol('_text', 0, 0, 2)])
        payload = struct.pack('<I', 0x402000) + (b'ENU\0' if damage else b'ENC\0')
        sec = SimpleNamespace(rva=0x30000, size=8, raw_offset=0, executable=False,
                              name='.data')
        image = SimpleNamespace(data=payload, image_base=0x400000,
                                section_of=lambda _rva: sec, sections=[sec],
                                blob=lambda _sec: payload)
        row = dict(rva='0x30000', size='8', kind='data', library='LIBCMT.LIB',
                   member='table.obj', section='1', symbol='_table', ownership='whole-section')
        row.update(changes)
        with tempfile.TemporaryDirectory() as directory:
            archive = Path(directory) / 'LIBCMT.LIB'
            archive.touch()
            with patch('homm3.verify.library_code.archive',
                       return_value=({'table.obj': obj}, {})):
                fixed = reviewed_fixed_data_words(image, [row], {'LIBCMT': archive})
        return image, fixed

    def test_fixed_code_is_excluded_and_relocated_pointer_remains(self):
        image, fixed = self.fixed()
        self.assertEqual(fixed, {0x30004})
        census = SimpleNamespace(image=image, nonpointer_data=fixed, literal_masks={},
                                 in_text=lambda rva: 0x1000 <= rva < 0x40000)
        self.assertEqual(data_code_pointers(census), [(0x2000, 0x30000)])
        image.in_image = lambda value: 0x401000 <= value < 0x440000
        self.assertEqual(set(data_sites(image, image.sections[0], nonpointer_data=fixed)),
                         {0x30000})

    def test_unverified_or_mismatching_data_does_not_filter(self):
        for changes in ({'ownership': '-'}, {'kind': 'alias'}, {'size': '4'}, {'damage': True}):
            with self.subTest(changes=changes):
                self.assertEqual(self.fixed(**changes)[1], set())


class FixedLibraryImmediateTests(unittest.TestCase):
    def fixed(self, *, damage=False, reached=True, duplicate=False, field=21,
              kind=6, channel='code', changes=None):
        from capstone import Cs, CS_ARCH_X86, CS_MODE_32

        # OR and AND masks, a raster operation, a memory operand and a
        # relocated push. All five words fall inside the image.
        raw = bytes.fromhex('0d00004e00 25ffff4000 6849005a00 a100004e00 6834124000 c3')
        obj = _coff([('.text', CODE, raw, [(field, 1, kind)])],
                    [function_symbol('_entry', 0, 1, 2), _symbol('_p', 0, 0, 2)])
        section = SimpleNamespace(rva=0x1000, raw_offset=0, size=len(raw), executable=True)
        actual = raw[:-1]+b'\x90' if damage else raw
        image = SimpleNamespace(data=actual, section_of=lambda _: section)
        decoder = Cs(CS_ARCH_X86, CS_MODE_32)
        decoder.detail = True
        code = {i.address: i for i in decoder.disasm(actual, 0x1000)}
        census = SimpleNamespace(image=image, insn=code.get,
                                 reached={0x1000: set(code)} if reached else {})
        sites = {a+1: Site(a+1, struct.unpack_from('<I', ins.bytes, 1)[0], channel, ins.mnemonic)
                 for a, ins in code.items() if ins.size == 5}
        row = dict(rva='0x1000', size=str(len(raw)), kind='code', library='NAFXCW.LIB',
                   member='a.obj', section='1', symbol='_entry', ownership='whole-section')
        row.update(changes or {})
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp, 'library.lib')
            path.touch()
            with patch('homm3.verify.library_code.archive', return_value=({'a.obj': obj}, {})):
                return reviewed_fixed_immediates(census, [row, row] if duplicate else [row],
                                                 {'NAFXCW': path}, sites)

    def test_fixed_immediates_keep_their_section_evidence(self):
        fixed = self.fixed()
        self.assertEqual(set(fixed), {0x1001, 0x1006, 0x100b})
        self.assertEqual(fixed[0x1006], 'fixed NAFXCW:a.obj#1+0x6')

    def test_partial_relocation_overlap_preserves_the_pointer_candidate(self):
        self.assertNotIn(0x1006, self.fixed(field=8))

    def test_no_filter_without_a_named_unambiguous_complete_code_owner(self):
        for options in (dict(damage=True), dict(duplicate=True), dict(reached=False),
                        dict(channel='switch'), dict(kind=15),
                        dict(changes={'kind': 'alias'}), dict(changes={'symbol': '_other'}),
                        dict(changes={'size': '12'}), dict(changes={'ownership': '-'})):
            with self.subTest(**options):
                self.assertEqual(self.fixed(**options), {})


if __name__ == '__main__':
    unittest.main()

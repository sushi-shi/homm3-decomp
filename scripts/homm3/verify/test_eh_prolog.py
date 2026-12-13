"""Retail /O1 registration ownership, independent of candidate byte matching."""
import struct
import tempfile
import unittest

from homm3.core.pe import Pe
from homm3.delink import eh_band
from homm3.model import Binding, Model
from homm3.verify.byte_accounting import verified_eh_groups
from homm3.verify.test_rtti import BASE, DATA, RDATA, TEXT, _Image


class PrologGroups(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.image = _Image()
        self.parent = Binding(TEXT + 0x40, 16, '', 'text', 'owner', 'unit', 'src', ())
        self.prolog = Binding(TEXT, 16, '', 'text', '__EH_prolog', '',
                              'functions_static_libs', ())
        self.handler = self.prolog._replace(rva=TEXT + 0x20, name='___CxxFrameHandler')
        self.stub = TEXT + 0x108
        self.functions = [self.parent, self.prolog, self.handler]
        self.sites = [self.parent.rva + 1, self.stub + 1, RDATA + 8, RDATA + 36]
        # Both rel32 displacements point backwards.
        self.call(self.parent.rva)
        struct.pack_into('<BIBi', self.image.text, self.stub - TEXT,
                         0xb8, BASE + RDATA, 0xe9, self.handler.rva - self.stub - 10)
        self.image.words(0x19930520, 1, BASE + RDATA + 32, 0, 0, 0, 0, 0,
                         0xffffffff, BASE + self.stub - 8)

    def call(self, rva):
        struct.pack_into('<BIBi', self.image.text, rva - TEXT,
                         0xb8, BASE + self.stub, 0xe8, self.prolog.rva - rva - 10)

    def groups(self, bindings=None):
        # Supply real PE HIGHLOW blocks, independent of the selected image's
        # reviewed inventory for stripped executables.
        blocks = bytearray()
        for page in (TEXT, RDATA):
            entries = [0x3000 + site - page for site in sorted(self.sites)
                       if page <= site < page + 0x1000]
            if len(entries) % 2:
                entries.append(0)
            blocks += struct.pack(f'<II{len(entries)}H', page, 8 + 2 * len(entries), *entries)
        self.image.data = blocks
        pe = self.image.pe(self.temp.name)
        raw = bytearray(pe.data)
        header, = struct.unpack_from('<I', raw, 0x3c)
        struct.pack_into('<II', raw, header + 24 + 96 + 5 * 8, DATA, len(blocks))
        pe.path.write_bytes(raw)
        model = Model(self.functions if bindings is None else bindings, [], [])
        return verified_eh_groups(Pe(pe.path), model)

    def test_named_registration_and_packed_record(self):
        group = eh_band.Group(self.parent.rva, 'owner', 'unit', (self.stub - 8,),
                              self.stub, RDATA, 1, True, True)
        self.assertEqual(self.groups(), [(group, 'owner', 'unit')])
        # The verification-only path must not add delink data claims.
        pe = self.image.pe(self.temp.name)
        self.assertEqual(eh_band.groups(pe.path, {self.parent.rva: ('owner', 'unit', 16)},
                                       contiguous=False), [])

    def test_runtime_names_must_be_unique_and_from_the_runtime_map(self):
        for index in (1, 2):
            original = self.functions[index]
            for replacement in ([], [original._replace(channel='src')],
                                [original, original._replace(name='another')],
                                [original, original._replace(rva=TEXT + 0x30)]):
                with self.subTest(index=index, replacement=replacement):
                    bindings = self.functions.copy()
                    bindings[index:index + 1] = replacement
                    self.assertEqual(self.groups(bindings), [])

    def test_only_an_authored_function_entry_can_register_the_stub(self):
        for parent in (self.parent._replace(size=9), self.parent._replace(channel=''),
                       self.parent._replace(unit=''),
                       self.parent._replace(rva=self.parent.rva - 1)):
            with self.subTest(parent=parent):
                self.functions[0] = parent
                self.assertEqual(self.groups(), [])

    def test_conflicting_owners_are_withheld(self):
        self.functions.append(self.parent._replace(name='another'))
        self.assertEqual(self.groups(), [])
        other = self.parent.rva + 0x20
        self.functions[-1] = self.functions[-1]._replace(rva=other)
        self.call(other)
        self.sites.append(other + 1)
        self.assertEqual(self.groups(), [])

    def test_wrong_branch_opcode_or_destination(self):
        for at in (self.parent.rva, self.stub):
            for offset in (0, 5, 6):
                with self.subTest(at=at, offset=offset):
                    self.image.text[at - TEXT + offset] ^= 1
                    self.assertEqual(self.groups(), [])
                    self.image.text[at - TEXT + offset] ^= 1

    def test_only_the_two_absolute_operands_are_relocated(self):
        for at in (self.parent.rva, self.stub):
            self.sites.remove(at + 1)
            self.assertEqual(self.groups(), [])
            self.sites.extend([at + 1, at + 6])
            self.assertEqual(self.groups(), [])
            self.sites.remove(at + 6)

    def test_funcinfo_and_unwind_map_require_exact_pointer_sites(self):
        for offset in (8, 36):
            with self.subTest(missing=offset):
                self.sites.remove(RDATA + offset)
                self.assertEqual(self.groups(), [])
                self.sites.append(RDATA + offset)
        for offset in (4, 16, 24, 32):
            with self.subTest(unexpected=offset):
                self.sites.append(RDATA + offset)
                self.assertEqual(self.groups(), [])
                self.sites.remove(RDATA + offset)

    def test_repeated_action_needs_both_sites_and_null_action_needs_none(self):
        struct.pack_into('<I', self.image.rdata, 4, 3)
        self.image.words(0, 0, 1, BASE + self.stub - 8)
        self.assertEqual(self.groups(), [])
        self.sites.append(RDATA + 52)
        self.assertEqual(self.groups()[0][0].funclets, (self.stub - 8,))
        self.sites.append(RDATA + 44)
        self.assertEqual(self.groups(), [])

    def test_reject_malformed_funcinfo_and_out_of_band_actions(self):
        for offset, value in ((0, 0), (4, 0x7fffffff), (8, BASE + RDATA + 28),
                              (12, 0x7fffffff), (32, 0), (36, BASE + self.stub),
                              (36, BASE + RDATA)):
            with self.subTest(offset=offset, value=value):
                original = self.image.rdata[:]
                struct.pack_into('<I', self.image.rdata, offset, value)
                self.assertEqual(self.groups(), [])
                self.image.rdata = original

    def test_catch_inside_the_parent_and_invalid_catch_counts(self):
        catch = self.parent.rva + 12
        struct.pack_into('<II', self.image.rdata, 12, 1, BASE + RDATA + 40)
        self.image.words(0, 0, 0, 1, BASE + RDATA + 60)
        self.image.words(0, 0, 0, BASE + catch)
        self.sites.extend([RDATA + 16, RDATA + 56, RDATA + 72])
        group, = self.groups()
        self.assertEqual(group[0].funclets, (catch, self.stub - 8))
        for offset in (16, 56, 72):
            with self.subTest(missing=offset):
                self.sites.remove(RDATA + offset)
                self.assertEqual(self.groups(), [])
                self.sites.append(RDATA + offset)
        for count in (-1, 0, 0x7fffffff):
            struct.pack_into('<i', self.image.rdata, 52, count)
            self.assertEqual(self.groups(), [])


if __name__ == '__main__':
    unittest.main()

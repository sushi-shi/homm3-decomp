"""Tests for homm3.analysis.od_claims: claim parsing and the masked compare."""
import struct
import unittest

from homm3.analysis import od_claims as oc


def coff(symbol: str, code: bytes, relocs: list[int]) -> bytes:
    """A one-section i386 COFF object whose function symbol starts .text."""
    header = 20
    section = 40
    raw = header + section
    reloc_at = raw + len(code)
    symtab = reloc_at + 10 * len(relocs)
    out = bytearray(struct.pack("<HHIIIHH", 0x14c, 1, 0, symtab, 2, 0, 0))
    out += struct.pack("<8sIIIIIIHHI", b".text", 0, 0, len(code), raw, reloc_at, 0,
                       len(relocs), 0, 0x60501020)
    out += code
    for r in relocs:
        out += struct.pack("<IIH", r, 0, 0x14)
    name = symbol.encode()
    strtab = b""
    if len(name) <= 8:
        field = name.ljust(8, b"\0")
    else:
        field = struct.pack("<II", 0, 4)
        strtab = name + b"\0"
    out += field + struct.pack("<IhHBB", 0, 1, 0x20, 2, 0)
    out += b"@comp.id" + struct.pack("<IhHBB", 0, -1, 0, 3, 0)
    out += struct.pack("<I", 4 + len(strtab)) + strtab
    return bytes(out)


SOURCE = """\
// a comment
OD_ADDRESS(0x7401f0, 0x8)
int _export WINAPI victowinpal(imgdes* srcimg, HPALETTE* hPal)
{
}

VA(0x00603b20, 0x2d2)
OD_ADDRESS(0x733310, 4)
int _export WINAPI
flipimage(imgdes* srcimg, imgdes* desimg)
"""


class ClaimParsing(unittest.TestCase):
    def test_names_and_extents(self):
        claims = oc.claims_in(SOURCE, "u")
        self.assertEqual([(c.name, c.va, c.size) for c in claims],
                         [("victowinpal", 0x7401f0, 8), ("flipimage", 0x733310, 4)])


class Compare(unittest.TestCase):
    def setUp(self):
        code = bytes.fromhex("e8 00000000 c3 90 90")   # call rel32; ret; padding
        self.table = oc.functions(coff("_victowinpal@8", code, [1]))
        self.claim = oc.Claim("u", "victowinpal", 0x1000, 6, 1)

    def read(self, data):
        return lambda va, n: data[va - 0x1000:va - 0x1000 + n]

    def test_masked_relocation_is_exact(self):
        r = oc.compare(self.claim, self.table, self.read(bytes.fromhex("e8 12345678 c3")))
        self.assertTrue(r.exact)

    def test_differing_byte(self):
        r = oc.compare(self.claim, self.table, self.read(bytes.fromhex("e8 12345678 c2")))
        self.assertFalse(r.exact)
        self.assertEqual(r.same, 5)

    def test_longer_body_is_not_exact(self):
        claim = oc.Claim("u", "victowinpal", 0x1000, 5, 1)
        r = oc.compare(claim, self.table, self.read(bytes.fromhex("e8 12345678")))
        self.assertFalse(r.tail_ok)
        self.assertFalse(r.exact)

    def test_missing_function(self):
        claim = oc.Claim("u", "wintovicpal", 0x1000, 6, 1)
        self.assertFalse(oc.compare(claim, self.table, self.read(b"\0" * 6)).found)


if __name__ == "__main__":
    unittest.main()

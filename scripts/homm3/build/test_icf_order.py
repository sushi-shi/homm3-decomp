"""The fold table describes the map. Only LINK's two keys affect the sort."""
import struct
import tempfile
import unittest
from pathlib import Path

from homm3.build import icf_order
from homm3.verify import icf_survivors


def coff(sections):
    """A minimal i386 object: `sections` are (comdat symbol, raw size,
    relocation count); each is a COMDAT code section with its section
    symbol (selection 2) and an external COMDAT symbol."""
    count = len(sections)
    raw_at = 20 + 40 * count
    body = b"\xc3" * sum(size for _name, size, _relocs in sections)
    symbols, strings = b"", b""
    headers, offset = b"", raw_at
    for k, (name, size, relocs) in enumerate(sections, 1):
        headers += struct.pack("<8sIIIIIIHHI", b".text", 0, 0, size, offset, 0, 0,
                               relocs, 0, 0x60501020)
        offset += size
        aux = struct.pack("<IHHIHB3x", size, relocs, 0, 0, 0, 2)
        symbols += struct.pack("<8sIhHBB", b".text", 0, k, 0, 3, 1) + aux
        if len(name) <= 8:
            label = name.encode().ljust(8, b"\0")
        else:
            label = struct.pack("<II", 0, 4 + len(strings))
            strings += name.encode() + b"\0"
        symbols += struct.pack("<8sIhHBB", label, 0, k, 0x20, 2, 0)
    nsym = len(symbols) // 18
    header = struct.pack("<HHIIIHH", 0x14C, count, 0, raw_at + len(body), nsym, 0, 0)
    return header + headers + body + symbols + struct.pack("<I", 4 + len(strings)) + strings


class ReferenceTableTest(unittest.TestCase):
    def test_table_round_trip(self):
        rows = [icf_order.Survivor(0x402000, "LIB.lib(m.obj)", "_inlib", 32, 1),
                icf_order.Survivor(0x401000, "a.obj", "_second", 16, 0)]
        with tempfile.TemporaryDirectory() as folder:
            table = Path(folder) / "t.tsv"
            icf_order.write_table(table, rows, "# header")
            self.assertEqual(icf_order.read_table(table), sorted(rows, key=lambda r: r.retail))


class ModelTest(unittest.TestCase):
    def test_line_counts_cannot_break_an_icf_tie(self):
        data = bytearray(coff([("_a", 16, 0), ("_b", 16, 0), ("_c", 16, 0), ("_d", 32, 0)]))

        def order():
            module = icf_survivors.read_module("a.obj", data)
            return [s.index for s in icf_survivors.sort_array(module.sections)]

        expected = order()
        # Change only NumberOfLinenumbers in each tied section's COFF header.
        for index in range(3):
            offset = 20 + 40 * index + 34
            struct.pack_into("<H", data, offset, 1)
            self.assertEqual(order(), expected)
            struct.pack_into("<H", data, offset, 0)


if __name__ == "__main__":
    unittest.main()

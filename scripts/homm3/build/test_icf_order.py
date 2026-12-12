"""The stated fold survivors: LINK's comparator patch and the input marks."""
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


def archive(members):
    """A `!<arch>` library of (name, body) members with short names."""
    out = b"!<arch>\n"
    for name, body in members:
        out += f"{name}/".ljust(16).encode() + b" " * 32 + f"{len(body)}".ljust(10).encode() + b"`\n"
        out += body + (b"\n" if len(body) & 1 else b"")
    return out


def lines(data, base, symbol):
    return next(s[3] for s in icf_order._sections(data, base) if s[4] == symbol)


class ComparatorPatchTest(unittest.TestCase):
    def test_replaces_only_linker_6_00_8447s_comparator(self):
        data = b"\x90" * icf_order.COMPARATOR_OFFSET + icf_order.ORIGINAL + b"\x90" * 16
        patched = icf_order.patch_linker(data)
        self.assertEqual(len(patched), len(data))
        self.assertEqual(patched[icf_order.COMPARATOR_OFFSET:][:len(icf_order.REPLACEMENT)],
                         icf_order.REPLACEMENT)
        self.assertEqual(len(icf_order.REPLACEMENT), len(icf_order.ORIGINAL))
        with self.assertRaises(ValueError):
            icf_order.patch_linker(patched)


class MarkTest(unittest.TestCase):
    def setUp(self):
        self.folder = Path(tempfile.mkdtemp())
        self.obj = self.folder / "a.obj"
        self.obj.write_bytes(coff([("?first@@YAXXZ", 16, 0), ("_second", 16, 0)]))
        self.lib = self.folder / "LIB.LIB"
        self.lib.write_bytes(archive([("m.obj", coff([("_inlib", 32, 1)]))]))

    def test_marks_the_stated_section_of_a_copy(self):
        rows = [icf_order.Survivor(0x401000, "a.obj", "_second", 16, 0),
                icf_order.Survivor(0x402000, "LIB.lib(m.obj)", "_inlib", 32, 1)]
        objs, libs, search = icf_order.marked_inputs(
            [self.obj], [], rows, self.folder / "marked", [self.folder])
        self.assertEqual(objs, [self.folder / "marked" / "a.obj"])
        self.assertTrue(search)                   # a default library: searched first
        data = objs[0].read_bytes()
        self.assertEqual(lines(data, 0, "_second"), 1)
        self.assertEqual(lines(data, 0, "?first@@YAXXZ"), 0)
        self.assertEqual(lines(self.obj.read_bytes(), 0, "_second"), 0)
        marked = (self.folder / "marked" / "LIB.LIB").read_bytes()
        (_name, body, _size), = icf_order._members(marked)
        self.assertEqual(lines(marked, body, "_inlib"), 1)

    def test_a_named_library_is_replaced_in_the_line(self):
        rows = [icf_order.Survivor(0x402000, "LIB.lib(m.obj)", "_inlib", 32, 1)]
        objs, libs, search = icf_order.marked_inputs(
            [self.obj], [str(self.lib)], rows, self.folder / "marked")
        self.assertEqual(objs, [self.obj])
        self.assertEqual(libs, [str(self.folder / "marked" / "LIB.LIB")])
        self.assertFalse(search)

    def test_a_stale_key_or_name_is_refused(self):
        for row in (icf_order.Survivor(0, "a.obj", "_second", 16, 1),
                    icf_order.Survivor(0, "a.obj", "_third", 16, 0),
                    icf_order.Survivor(0, "b.obj", "_second", 16, 0)):
            with self.subTest(row=row), self.assertRaises(ValueError):
                icf_order.marked_inputs([self.obj], [], [row], self.folder / "marked")

    def test_table_round_trip(self):
        rows = [icf_order.Survivor(0x402000, "LIB.lib(m.obj)", "_inlib", 32, 1),
                icf_order.Survivor(0x401000, "a.obj", "_second", 16, 0)]
        table = self.folder / "t.tsv"
        icf_order.write_table(table, rows, "# header")
        self.assertEqual(icf_order.read_table(table), sorted(rows, key=lambda r: r.retail))


class ModelTest(unittest.TestCase):
    def test_marked_copy_leads_its_run(self):
        module = icf_survivors.read_module("a.obj", coff(
            [("_a", 16, 0), ("_b", 16, 0), ("_c", 16, 0), ("_d", 32, 0)]))
        plain = [s.ident for s in icf_survivors.sort_array(module.sections)]
        module.sections[2].lines = 1
        marked = [s.ident for s in icf_survivors.sort_array(module.sections)]
        self.assertEqual(marked[0], ("a.obj", 3))
        self.assertEqual(sorted(plain), sorted(marked))
        self.assertEqual(marked[-1], ("a.obj", 4))


if __name__ == "__main__":
    unittest.main()

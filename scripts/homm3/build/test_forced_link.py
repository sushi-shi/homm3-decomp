"""The forced link's moves change only section order, .bss offsets, fold marks
and checksums."""
import struct
import tempfile
import unittest
from pathlib import Path

from homm3.build import icf_order, layout_probe
from homm3.compare.canonicalize import CoffObject

CODE = 0x60501020          # COMDAT code, 16-byte alignment
BSS = 0xC0300080


def coff(sections, bss_symbols=()):
    """A minimal i386 object. `sections` are (section name, COMDAT symbol,
    raw size, associated section number or 0); each gets its section symbol
    (selection 2, or 5 when associated) and its COMDAT symbol. `bss_symbols`
    are (name, offset) in a plain `.bss` section appended last."""
    names = b""

    def label(name: str) -> bytes:
        nonlocal names
        if len(name) <= 8:
            return name.encode().ljust(8, b"\0")
        names += name.encode() + b"\0"
        return struct.pack("<II", 0, 4 + len(names) - len(name) - 1)

    count = len(sections) + bool(bss_symbols)
    raw = 20 + 40 * count
    headers, body, symbols = b"", b"", b""
    for k, (section, symbol, size, parent) in enumerate(sections, 1):
        headers += struct.pack("<8sIIIIIIHHI", section.encode(), 0, 0, size, raw + len(body),
                               0, 0, 0, 0, CODE)
        body += b"\xc3" * size
        aux = struct.pack("<IHHIHB3x", size, 0, 0, 0, parent, 5 if parent else 2)
        symbols += struct.pack("<8sIhHBB", section.encode(), 0, k, 0, 3, 1) + aux
        symbols += struct.pack("<8sIhHBB", label(symbol), 0, k, 0x20, 2, 0)
    if bss_symbols:
        k = count
        size = max(offset for _name, offset in bss_symbols) + 8
        headers += struct.pack("<8sIIIIIIHHI", b".bss", 0, 0, size, 0, 0, 0, 0, 0, BSS)
        aux = struct.pack("<IHHIHB3x", size, 0, 0, 0, 0, 0)
        symbols += struct.pack("<8sIhHBB", b".bss", 0, k, 0, 3, 1) + aux
        for name, offset in bss_symbols:
            symbols += struct.pack("<8sIhHBB", label(name), offset, k, 0, 2, 0)
    header = struct.pack("<HHIIIHH", 0x14C, count, 0, raw + len(body), len(symbols) // 18, 0, 0)
    return header + headers + body + symbols + struct.pack("<I", 4 + len(names)) + names


def layout(data: bytes):
    """[(section name, COMDAT symbol, associated section's COMDAT symbol)]."""
    obj = CoffObject(data)
    labels = layout_probe.section_symbols(obj, tuple({s.name for s in obj.sections}))
    parent = layout_probe.associations(obj)
    return [(s.name, labels.get(s.index), labels.get(parent.get(s.index)))
            for s in obj.sections]


def probe(data: bytes, rows: list[str]) -> bytes:
    with tempfile.TemporaryDirectory() as folder:
        source = Path(folder) / "unit.obj"
        source.write_bytes(data)
        plan = Path(folder) / "plan.tsv"
        plan.write_text("".join(f"{row}\n" for row in rows))
        out, = layout_probe.probe_inputs([source], plan, Path(folder) / "copies")
        return out.read_bytes()


class SectionOrderTest(unittest.TestCase):
    def test_sections_move_among_their_own_names_places(self):
        data = coff([(".text", "_f", 16, 0), (".text", "_g", 16, 0),
                     (".text$x", "$Lf", 4, 1), (".text$x", "$Lg", 4, 2),
                     (".xdata$x", "$Tf", 8, 1)])
        moved = probe(data, ["unit\ttext\t_g\tbefore\t_f", "unit\ttext\t$Lg\tbefore\t$Lf"])
        self.assertEqual(layout(moved), [
            (".text", "_g", None), (".text", "_f", None),
            (".text$x", "$Lg", "_g"), (".text$x", "$Lf", "_f"),
            (".xdata$x", "$Tf", "_f")])
        before = CoffObject(data)
        after = CoffObject(moved)
        self.assertEqual(sorted(before.data[s.raw_offset:s.raw_offset + s.raw_size]
                                for s in before.sections),
                         sorted(after.data[s.raw_offset:s.raw_offset + s.raw_size]
                                for s in after.sections))

    def test_an_associated_section_waits_for_its_parent(self):
        data = coff([(".text", "_f", 16, 0), (".text", "_g", 16, 0),
                     (".text$x", "$Lf", 4, 1), (".text", "_h", 16, 0)])
        moved = probe(data, ["unit\ttext\t_f\tafter\t_h"])
        self.assertEqual([symbol for _name, symbol, _parent in layout(moved)],
                         ["_g", "_h", "_f", "$Lf"])
        self.assertEqual(layout(moved)[3], (".text$x", "$Lf", "_f"))

    def test_a_move_across_section_names_is_refused(self):
        data = coff([(".text", "_f", 16, 0), (".text$x", "$Lf", 4, 1)])
        with self.assertRaises(ValueError):
            probe(data, ["unit\ttext\t$Lf\tbefore\t_f"])


class UninitializedTest(unittest.TestCase):
    def test_bss_symbols_take_their_offsets_and_the_section_its_size(self):
        data = coff([(".text", "_f", 16, 0)], [("_a", 0), ("_b", 8)])
        moved = CoffObject(probe(data, ["unit\tbss\t_b\tat\t0x0", "unit\tbss\t_a\tat\t0x10",
                                        "unit\tbss\t.bss\tsize\t0x18"]))
        bss = next(s for s in moved.sections if s.name == ".bss")
        self.assertEqual(bss.raw_size, 0x18)
        self.assertEqual({s.name: s.value for s in moved.symbols.values()
                          if s.section == bss.index and s.name != ".bss"}, {"_a": 0x10, "_b": 0})

    def test_bss_symbols_keep_distinct_offsets(self):
        data = coff([(".text", "_f", 16, 0)], [("_a", 0), ("_b", 8)])
        with self.assertRaises(ValueError):
            probe(data, ["unit\tbss\t_b\tat\t0x0"])


class FoldMarkTest(unittest.TestCase):
    def test_a_survivor_outranks_any_compiled_line_count(self):
        data = bytearray(coff([(".text", "_survivor", 16, 0), (".text", "_copy", 16, 0)]))
        struct.pack_into("<H", data, 20 + 40 + 34, 2)       # the copy's line count
        row = icf_order.Survivor(0x401000, "unit.obj", "_survivor", 16, 0)
        icf_order.mark(data, 0, [row], "unit.obj")
        lines = {s[4]: s[3] for s in icf_order._sections(bytes(data))}
        self.assertEqual(lines, {"_survivor": icf_order.MARK, "_copy": 2})

    def test_only_link_6_00_8447_is_patched(self):
        with self.assertRaises(ValueError):
            icf_order.patch_linker(bytes(0x40000))


class ChecksumTest(unittest.TestCase):
    def test_a_checksum_row_sets_the_section_records_checksum(self):
        data = coff([(".text", "_f", 16, 0), (".text", "_g", 16, 0)])
        moved = probe(data, ["unit\tchecksum\t_g\tset\t0x1234abcd"])
        obj = CoffObject(moved)
        sums = {s.section: struct.unpack_from("<I", moved, s.offset + 18 + 8)[0]
                for s in obj.symbols.values() if s.name == ".text"}
        self.assertEqual(sums, {1: 0, 2: 0x1234ABCD})


class HeadMembersTest(unittest.TestCase):
    """`members` states a default library's members up to its first late one."""

    def select(self, loads, places, explicit=()):
        from types import SimpleNamespace
        from homm3.build import forced_link
        code = SimpleNamespace(characteristics=0x20)
        contribs = {k: SimpleNamespace(tag=tag, retail=rva, obj=object(), section=code,
                                       code=True)
                    for k, (tag, rva) in enumerate(places)}
        with tempfile.TemporaryDirectory() as folder:
            log = Path(folder) / "link.log"
            log.write_text("".join(f"        Loaded {lib}({member})\n" for lib, member in loads))
            rsp = Path(folder) / "link.rsp"
            rsp.write_text("".join(f'"Z:\\libs\\{lib}"\n' for lib in explicit))
            return forced_link.head_members(log, rsp, contribs)

    def test_the_late_member_and_those_retail_placed_before_it(self):
        rows, notes = self.select(
            [("libcmt.lib", "atox.obj"), ("libcmt.lib", "memcmp.obj"),
             ("libcmt.lib", "_ctype.obj"), ("libcmt.lib", "rand.obj")],
            [("libcmt:atox.obj", 0x100), ("libcmt:_ctype.obj", 0x200),
             ("libcmt:memcmp.obj", 0x300), ("libcmt:rand.obj", 0x400)])
        self.assertEqual(rows, ["libcmt.lib\tatox.obj", "libcmt.lib\t_ctype.obj"])
        self.assertEqual(notes, [])

    def test_a_folded_place_does_not_order_its_member(self):
        rows, _notes = self.select(
            [("libcmt.lib", "atox.obj"), ("libcmt.lib", "frame.obj")],
            [("libcmt:atox.obj", 0x100), ("libcmt:frame.obj", 0x80), ("unit.obj", 0x80),
             ("libcmt:frame.obj", 0x300)])
        self.assertEqual(rows, [])

    def test_an_explicit_library_is_left_alone(self):
        rows, _notes = self.select(
            [("nafxcw.lib", "b.obj"), ("nafxcw.lib", "a.obj")],
            [("nafxcw:a.obj", 0x100), ("nafxcw:b.obj", 0x200)], explicit=["nafxcw.lib"])
        self.assertEqual(rows, [])


if __name__ == "__main__":
    unittest.main()

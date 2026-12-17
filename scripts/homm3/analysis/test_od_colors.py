"""Tests for homm3.analysis.od_colors: the VC5 c2.exe colouring trace."""
import shutil
import struct
import subprocess
import tempfile
import unittest
from pathlib import Path

import capstone

from homm3.analysis import od_colors as colors

TEXT_RVA, TEXT_RAW, TEXT_SIZE = 0x1000, 0x600, 0x8C000
HEADERS = 0x80 + 24 + 0xE0


def raw(va: int) -> int:
    return va - colors.IMAGE_BASE - TEXT_RVA + TEXT_RAW


def fake_c2() -> bytes:
    """A PE whose only section holds the three pristine hook sites."""
    image = bytearray(TEXT_RAW + TEXT_SIZE)
    image[0:2] = b"MZ"
    struct.pack_into("<I", image, 0x3C, 0x80)
    image[0x80:0x84] = b"PE\0\0"
    struct.pack_into("<H", image, 0x80 + 6, 1)
    struct.pack_into("<H", image, 0x80 + 20, 0xE0)
    image[HEADERS:HEADERS + 5] = b".text"
    struct.pack_into("<IIII", image, HEADERS + 8, 0x8BEFF, TEXT_RVA, TEXT_SIZE, TEXT_RAW)
    for va, code in colors.PRISTINE.items():
        image[raw(va):raw(va) + len(code)] = code
    return bytes(image)


def group(priority=0, weight=1, tie=0, handle=0, flags=0) -> bytes:
    words = [0] * 20
    words[1], words[3], words[7], words[15], words[16] = flags, priority, handle, weight, tie
    return struct.pack("<20i", *words)


def members(*registers) -> list[int]:
    return [int(r in registers) for r in range(9)]


def popped(address, body, eligible) -> bytes:
    return colors.POPPED.pack(b"POPG", address, body, *eligible)


def colored(address, body, chosen, eligible, cost=None) -> bytes:
    return colors.COLORED.pack(b"COLR", 0, chosen, address, body, *(cost or [0] * 9), *eligible)


class PatchTest(unittest.TestCase):
    def test_each_site_jumps_to_its_table_entry_and_the_entry_into_the_section(self):
        image = colors.patch_c2(fake_c2())
        md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
        section = colors.IMAGE_BASE + colors.SECTION_RVA
        start = len(image) - colors.SECTION_SIZE
        for va, code in colors.PRISTINE.items():
            site = list(md.disasm(image[raw(va):raw(va) + len(code)], va))
            self.assertEqual((site[0].mnemonic, int(site[0].op_str, 16)),
                             ("jmp", section + colors.ENTRY[va]))
            self.assertTrue(all(i.mnemonic == "nop" for i in site[1:]))
            at = start + colors.ENTRY[va]
            entry = next(md.disasm(image[at:at + 5], section + colors.ENTRY[va]))
            self.assertEqual(entry.mnemonic, "jmp")
            self.assertTrue(section + 15 <= int(entry.op_str, 16) < section + len(colors.CAVE))

    def test_the_section_is_declared_and_mapped(self):
        image = colors.patch_c2(fake_c2())
        self.assertEqual(struct.unpack_from("<H", image, 0x80 + 6)[0], 2)
        header = HEADERS + 40
        self.assertEqual(image[header:header + 6], b".trace")
        vsize, rva, size, offset = struct.unpack_from("<IIII", image, header + 8)
        self.assertEqual((vsize, rva, size), (colors.SECTION_SIZE, colors.SECTION_RVA,
                                              colors.SECTION_SIZE))
        self.assertEqual(offset % 0x200, 0)
        self.assertEqual(image[offset:offset + len(colors.CAVE)], colors.CAVE)
        self.assertEqual(struct.unpack_from("<I", image, 0x80 + 24 + 56)[0],
                         colors.SECTION_RVA + colors.SECTION_SIZE)

    def test_another_compiler_is_refused(self):
        image = bytearray(fake_c2())
        image[raw(colors.COLOR)] ^= 0xFF
        with self.assertRaisesRegex(ValueError, "not the VC5 c2.exe"):
            colors.patch_c2(bytes(image))

    @unittest.skipUnless(shutil.which("nasm"), "nasm is not installed")
    def test_the_bytes_are_the_assembled_source(self):
        source = Path(colors.__file__).with_suffix(".asm")
        with tempfile.TemporaryDirectory() as directory:
            out = Path(directory) / "cave.bin"
            subprocess.run(["nasm", "-f", "bin", "-o", str(out), str(source)], check=True)
            self.assertEqual(out.read_bytes(), colors.CAVE)


class ParseTest(unittest.TestCase):
    def test_a_popped_group_that_is_coloured_is_one_row(self):
        body = group(priority=-26, weight=4, tie=17, handle=0x1A)
        data = (b"FUNC" + struct.pack("<I", 0)
                + popped(0x100, body, members(4)) + colored(0x100, body, 4, members(4)))
        (rows,) = colors.parse(data)
        self.assertEqual(len(rows), 1)
        row = rows[0]
        self.assertEqual((row.decision, row.chosen, row.priority, row.weight, row.tie,
                          row.handle, row.eligible), (1, 4, -26, 4, 17, 0x1A, (4,)))

    def test_a_group_left_without_a_register_stays_visible(self):
        lost = group(priority=-3, weight=0)
        kept = group(priority=-5, weight=16)
        data = (b"FUNC" + struct.pack("<I", 0)
                + popped(0x100, lost, members(4, 8))
                + popped(0x200, kept, members(8)) + colored(0x200, kept, 8, members(8))
                + popped(0x300, lost, members(7)))
        (rows,) = colors.parse(data)
        self.assertEqual([(r.address, r.chosen) for r in rows],
                         [(0x100, None), (0x200, 8), (0x300, None)])
        self.assertIn("none of [ebx,edi]", rows[0].text())

    def test_decisions_count_across_passes(self):
        body = group()
        one = popped(0x100, body, members(7, 8)) + colored(0x100, body, 7, members(7, 8))
        data = (b"FUNC" + struct.pack("<I", 0) + one
                + b"FUNC" + struct.pack("<I", 1) + b"FUNC" + struct.pack("<I", 1) + one)
        passes = colors.parse(data)
        self.assertEqual([len(p) for p in passes], [1, 0, 1])
        self.assertEqual(passes[2][0].decision, 2)
        self.assertEqual(colors.forcible(passes[2]), [(2, 8)])

    def test_costs_are_shown_for_eligible_registers_only(self):
        cost = [0] * 9
        cost[4], cost[6] = 3100, 7
        row = colors.parse(colored(0x100, group(priority=280), 6, members(4, 6), cost))[0][0]
        self.assertIn("-> ebp of [ebx,ebp] ebx=3100 ebp=7", row.text())


class NameTest(unittest.TestCase):
    def test_c_decorations_are_removed(self):
        self.assertEqual(colors.plain("_savepcx@8"), "savepcx")
        self.assertEqual(colors.plain("_packpcx_"), "packpcx_")
        self.assertEqual(colors.plain("_victorPutPcxPacket"), "victorPutPcxPacket")


if __name__ == "__main__":
    unittest.main()

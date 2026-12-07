"""Tests for homm3.analysis.od_rotate: the VC5 c2.exe rotation patch."""
import struct
import unittest

import capstone

from homm3.analysis import od_rotate as rot


def fake_c2() -> bytes:
    """A PE whose .text holds the two pristine hook sites and empty slack."""
    size = rot._offset(rot.CAVE + 0x200)
    image = bytearray(size)
    image[0:2] = b"MZ"
    struct.pack_into("<I", image, 0x3C, 0x80)
    image[0x80:0x84] = b"PE\0\0"
    struct.pack_into("<H", image, 0x80 + 20, 0xE0)        # optional header size
    header = 0x80 + 24 + 0xE0
    image[header:header + 5] = b".text"
    struct.pack_into("<IIII", image, header + 8, 0x8BEFF, rot.TEXT_RVA, 0x8C000, rot.TEXT_RAW)
    struct.pack_into("<I", image, header + 36, 0x60000020)
    for va, code in rot.PRISTINE.items():
        image[rot._offset(va):rot._offset(va) + len(code)] = code
    return bytes(image)


def disasm(image: bytes, va: int, length: int):
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    at = rot._offset(va)
    return list(md.disasm(image[at:at + length], va))


class PatchTest(unittest.TestCase):
    def test_hooks_jump_to_the_cave_and_back(self):
        image = rot.patch_c2(fake_c2(), 3, 7, 2)
        reset = disasm(image, rot.RESET, 10)
        self.assertEqual((reset[0].mnemonic, int(reset[0].op_str, 16)), ("jmp", rot.CAVE))
        load = disasm(image, rot.LOAD, 6)
        self.assertEqual(load[0].mnemonic, "jmp")
        cave_load = int(load[0].op_str, 16)
        reset_cave = disasm(image, rot.CAVE, cave_load - rot.CAVE)
        self.assertEqual(reset_cave[-1].mnemonic, "jmp")
        self.assertEqual(int(reset_cave[-1].op_str, 16), rot.RESET_NEXT)
        self.assertIn("0x491120", reset_cave[-2].op_str)         # the moved store
        body = disasm(image, cave_load, rot.PASS_COUNT - cave_load)
        jumps = {i.mnemonic: int(i.op_str, 16) for i in body if i.mnemonic == "jmp"}
        self.assertEqual(jumps["jmp"], rot.LOAD_NEXT)
        for i in body:                       # every short branch stays inside the cave
            if i.mnemonic in ("jne", "je", "jb", "jnz"):
                self.assertTrue(cave_load <= int(i.op_str, 16) < rot.PASS_COUNT, i)

    def test_counters_hold_the_probe(self):
        image = rot.patch_c2(fake_c2(), 3, 7, 2)
        self.assertEqual(struct.unpack_from("<5I", image, rot._offset(rot.PASS_COUNT)),
                         (0, 0, 3, 7, 2))

    def test_text_becomes_writable_and_covers_the_cave(self):
        image = rot.patch_c2(fake_c2(), 1, 1)
        header = 0x80 + 24 + 0xE0
        vsize, = struct.unpack_from("<I", image, header + 8)
        flags, = struct.unpack_from("<I", image, header + 36)
        self.assertGreaterEqual(rot.TEXT_RVA + vsize + rot.IMAGE_BASE, rot.CAVE + 0x100)
        self.assertTrue(flags & 0x80000000)

    def test_refuses_another_binary(self):
        image = bytearray(fake_c2())
        image[rot._offset(rot.LOAD)] ^= 0xFF
        with self.assertRaises(ValueError):
            rot.patch_c2(bytes(image), 1, 1)


if __name__ == "__main__":
    unittest.main()

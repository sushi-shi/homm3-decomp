"""Tests for homm3.analysis.od_build's image-independent readers."""
import struct
import tempfile
import unittest
from pathlib import Path

from homm3.analysis import od_build


def _coff(code: bytes, symbols: list[tuple[str, int, int, int]], relocs: list[tuple[int, int, int]]) -> bytes:
    """One .text section; symbols (name, value, section, type<<4)."""
    header = 20
    section = 40
    raw = header + section
    reloc_at = raw + len(code)
    sym_at = reloc_at + 10 * len(relocs)
    out = struct.pack("<HHIIIHH", 0x14C, 1, 0, sym_at, len(symbols), 0, 0)
    out += b".text\0\0\0" + struct.pack("<IIIIIIHHI", 0, 0, len(code), raw, reloc_at, 0,
                                         len(relocs), 0, 0x60000020)
    out += code
    for va, index, typ in relocs:
        out += struct.pack("<IIH", va, index, typ)
    strtab = b""
    for name, value, sec, typ in symbols:
        raw_name = name.encode()
        if len(raw_name) <= 8:
            field = raw_name.ljust(8, b"\0")
        else:
            field = struct.pack("<II", 0, 4 + len(strtab))
            strtab += raw_name + b"\0"
        out += field + struct.pack("<IhHBB", value, sec, typ, 2, 0)
    return out + struct.pack("<I", 4 + len(strtab)) + strtab


class SignatureTests(unittest.TestCase):
    def test_conventions(self):
        self.assertEqual(od_build.signature("public: void __thiscall army::add_aura(void)"),
                         ("thiscall", 0, False))
        self.assertEqual(od_build.signature("bool __fastcall f(int, char const *)"),
                         ("fastcall", 2, False))
        self.assertEqual(od_build.signature("int __cdecl g(double)")[2], True)

    def test_class_return_adds_the_hidden_argument(self):
        sig = od_build.signature("public: struct type_point __thiscall game::origin(void)const ")
        self.assertEqual(sig, ("thiscall", 1, False))
        self.assertEqual(od_build.expected_shape(sig), ("c", 1, 4))

    def test_fastcall_is_cdecl_at_od(self):
        # the /Od project did not use /Gr
        self.assertEqual(od_build.expected_shape(("fastcall", 3, False)), ("", 3, 0))


class ListingTests(unittest.TestCase):
    def test_slots_are_numbered_by_first_use(self):
        lines, slots = od_build._number_slots(
            ["mov dword ptr [ebp - 0x10], 0", "mov eax, dword ptr [ebp - 4]",
             "add eax, dword ptr [ebp - 0x10]"])
        self.assertEqual(lines, ["mov dword ptr [L0], 0", "mov eax, dword ptr [L1]",
                                 "add eax, dword ptr [L0]"])
        self.assertEqual(slots, ["-0x10", "-4"])

    def test_loose_diff_reads_scratch_registers_as_one(self):
        theirs = ["mov eax, dword ptr [L0]", "push eax", "call f", "mov cl, byte ptr [L1]"]
        ours = ["mov edx, dword ptr [L0]", "push edx", "call g", "mov al, byte ptr [L1]"]
        lines = od_build._loose_diff(theirs, ours, "a", "b")
        self.assertEqual([x for x in lines if x[:1] in "+-" and x[:3] not in ("+++", "---")],
                         ["-call f", "+call g"])
        self.assertIn(" mov eax, dword ptr [L0]", lines)     # context keeps the /Od spelling

    def test_loose_diff_renames_our_slots_to_theirs(self):
        # the /Od build has one more local (L1): ours' later slots are one lower
        theirs = ["mov dword ptr [L0], 1", "mov dword ptr [L1], 2", "mov eax, dword ptr [L2]",
                  "push eax", "mov ecx, dword ptr [L2]", "call f"]
        ours = ["mov dword ptr [L0], 1", "mov eax, dword ptr [L1]", "push eax",
                "mov ecx, dword ptr [L1]", "call f"]
        lines = od_build._loose_diff(theirs, ours, "a", "b")
        self.assertEqual([x for x in lines if x[:1] in "+-" and x[:3] not in ("+++", "---")],
                         ["-mov dword ptr [L1], 2"])

    def test_lcs(self):
        self.assertEqual(od_build._lcs(["a", "x", "b"], ["a", "b", "y"]), [(0, 0), (2, 1)])

    def test_listing_names_call_fields(self):
        code = bytes.fromhex("e800000000c3")
        self.assertEqual(od_build.listing(code, {1: "_callee"}), ["call _callee", "ret "])


class ObjectTests(unittest.TestCase):
    def test_calls_and_masking(self):
        code = bytes.fromhex("e8" "00000000" "a1" "00000000" "c3")
        data = _coff(code, [("_f", 0, 1, 0x20), ("_callee", 0, 0, 0x20), ("_global", 0, 0, 0)],
                     [(1, 1, 0x14), (6, 2, 0x06)])
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "t.obj"
            path.write_bytes(data)
            f = od_build.object_functions(path)["_f"]
        self.assertEqual(f.calls, ["_callee"])
        self.assertEqual(f.refs, ["_global"])
        self.assertEqual(f.masked, code)
        self.assertEqual(f.fixups, {1: "_callee", 6: "_global"})


class PostLinkEditTests(unittest.TestCase):
    def test_rows_need_equal_retail_and_link_bytes(self):
        with tempfile.TemporaryDirectory() as tmp:
            config = Path(tmp) / "config"
            config.mkdir()
            path = config / "od_post_link_edits.tsv"
            path.write_text("# header\nkind\toffset\tsize\tretail\tlink\twhat\tevidence\n"
                            "bytes\t0x10\t2\t9090\t746f\tje removed\tno-CD edit\n")
            self.assertEqual(od_build.post_link_edits(Path(tmp)),
                             [(0x10, b"\x90\x90", b"\x74\x6f")])
            path.write_text("bytes\t0x10\t2\t9090\t74\tje removed\tno-CD edit\n")
            with self.assertRaises(SystemExit):
                od_build.post_link_edits(Path(tmp))


if __name__ == "__main__":
    unittest.main()

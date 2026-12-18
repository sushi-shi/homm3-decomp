"""Tests for homm3.analysis.od_build's image-independent readers."""
import hashlib
import struct
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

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


class ReleaseBoundaryTests(unittest.TestCase):
    def test_uncalled_members_between_two_known_entries(self):
        # A callee-pop return, then a plain return. Neither following
        # function needs to be a call target in the incremental link.
        text = (b"\x55" * 11 + b"\xc2\x04\x00\x90\x90"
                + b"\x56" * 9 + b"\xc3" + b"\x90" * 6) * 2
        starts = [0x1000, 0x1030, 0x1040]
        self.assertEqual(list(od_build._release_boundaries(text, 0x1000, starts)),
                         [0x1010, 0x1020])

    def test_weak_or_unaligned_padding_does_not_split_a_body(self):
        for pad in (b"\xc3\x90", b"\xc3\x90\x90\x55", b"\x5d\x90\x90"):
            text = pad.rjust(16, b"\x55") + b"\x56" * 15 + b"\x90"
            self.assertEqual(list(od_build._release_boundaries(text, 0, [0, 32])), [])

    def test_incremental_fill_does_not_establish_a_release_run(self):
        text = b"\x55" * 13 + b"\xc3\x90\x90" + b"\x56" * 12 + b"\xcc" * 4
        self.assertEqual(list(od_build._release_boundaries(text, 0, [0, 32])), [])


class ObjectTests(unittest.TestCase):
    def test_release_archive_replaces_debug_object_and_convention_names(self):
        manifest = [{"unit": "game", "source": "src/game.cpp"},
                    {"unit": "wrapper", "source": "src/wrapper.c", "library": "lib"},
                    {"unit": "vendor", "source": "vendor/v.c", "library": "lib"}]
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            target = Path("build/objdiff/base/wrapper.obj")
            (root / target).parent.mkdir(parents=True)
            (root / target).write_bytes(b"release")
            out = root / "obj"
            out.mkdir()
            (out / "wrapper.obj").write_bytes(b"debug")
            (out / "wrapper.names").write_text("stale")
            with patch("homm3.manifest.units", return_value=manifest), patch("subprocess.run") as run:
                od_build._stage_archives(root, out, None)
            run.assert_called_once_with(["ninja", target], cwd=root, check=True)
            self.assertEqual((out / "wrapper.obj").read_bytes(), b"release")
            self.assertFalse((out / "wrapper.names").exists())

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
    def test_disc_and_restored_collection_have_one_link_target(self):
        disc = b"original"
        collection = b"origXXal"
        stub = ("Heroes3.exe", len(disc), hashlib.sha256(collection).hexdigest())
        with (tempfile.TemporaryDirectory() as tmp,
              patch.object(od_build, "PIN", stub),
              patch.object(od_build, "DISC_SHA256", hashlib.sha256(disc).hexdigest()),
              patch.object(od_build, "locate", return_value=Path(tmp)),
              patch.object(od_build, "post_link_edits") as edits):
            target = Path(tmp) / stub[0]
            target.write_bytes(disc)
            self.assertEqual(od_build.read_od_image(), disc)
            self.assertEqual(od_build.read_od_image(as_linked=False), disc)
            edits.assert_not_called()
            target.write_bytes(collection)
            self.assertEqual(od_build.read_od_image(as_linked=False), collection)
            edits.return_value = [(4, b"XX", b"in")]
            self.assertEqual(od_build.read_od_image(), disc)
            edits.return_value = [(4, b"X", b"i")]
            with self.assertRaisesRegex(SystemExit, "differs from the original disc"):
                od_build.read_od_image()
            target.write_bytes(b"unknown!")
            with self.assertRaisesRegex(SystemExit, "not a pinned"):
                od_build.read_od_image()

    def test_find_disc_before_collection_and_respect_override(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp) / "tree"
            root.mkdir()
            root_v = root.parent / "homm3-orig"
            coll = root_v / od_build.RELATIVE
            disc = root_v / od_build.DISC_RELATIVE
            coll.mkdir(parents=True)
            disc.mkdir(parents=True)
            (coll / od_build.PIN[0]).touch()
            with (patch.dict(od_build.os.environ, {"HOMM3_OD_BUILD_DIR": ""}),
                  patch.object(od_build.subprocess, "run") as git):
                git.return_value.stdout = ""
                self.assertEqual(od_build.locate(root), coll)
                (disc / od_build.PIN[0]).touch()
                self.assertEqual(od_build.locate(root), disc)
                od_build.os.environ["HOMM3_OD_BUILD_DIR"] = str(coll)
                self.assertEqual(od_build.locate(root), coll)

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


class PresentationTests(unittest.TestCase):
    COMPLETE = "C:\\Dev\\Heroes 3 Exp 2\\Game\\GzBuf.cpp"

    def test_a_unit_without_a_row_keeps_its_file_name_in_the_od_directory(self):
        self.assertEqual(
            od_build.od_presentation("gzinflatebuf", self.COMPLETE, {}),
            ["--retail-source", "D:\\Source_Code\\Game\\GzBuf.cpp",
             "--compiled", str(od_build.OD_FIXED_SECOND)])

    def test_a_row_gives_the_spelling_and_the_second(self):
        table = {"gzinflatebuf": ("D:\\Source_Code\\Game\\gzbuf.cpp", 963899248)}
        self.assertEqual(
            od_build.od_presentation("gzinflatebuf", self.COMPLETE, table),
            ["--retail-source", "D:\\Source_Code\\Game\\gzbuf.cpp", "--compiled", "963899248"])

    def test_a_row_without_a_second_takes_the_fixed_second(self):
        table = {"remote": ("D:\\Source_Code\\Game\\Remote.cpp", None)}
        self.assertEqual(
            od_build.od_presentation("remote", self.COMPLETE, table)[-1], str(od_build.OD_FIXED_SECOND))

    def test_an_existing_drive_mapping_is_never_repurposed(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / "dosdevices").mkdir()
            link = root / "dosdevices/d:"
            link.symlink_to("elsewhere")
            with patch("homm3.core.cc_wrap.anchor_wine_prefix", return_value=tmp):
                with self.assertRaises(SystemExit):
                    od_build.ensure_od_drive(root)
            self.assertEqual(link.readlink(), Path("elsewhere"))

    def test_the_table_needs_a_basis(self):
        with tempfile.TemporaryDirectory() as tmp:
            (Path(tmp) / "config").mkdir()
            (Path(tmp) / od_build.OD_TABLE).write_text(
                "unit\tsource\tcompiled\tbasis\nremote\tD:\\Source_Code\\Game\\Remote.cpp\t\t\n")
            with self.assertRaises(ValueError):
                od_build.od_compile_paths(Path(tmp))


if __name__ == "__main__":
    unittest.main()

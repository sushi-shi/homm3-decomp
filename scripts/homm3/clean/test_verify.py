"""Object comparison for `homm3 clean --verify`."""
import struct
import tempfile
import unittest
from pathlib import Path

from homm3.clean import verify
from homm3.clean.source import CleanError


def coff(code: bytes, symbols, relocations=(), stamp=0, rdata=b"", rdata_first=False) -> bytes:
    """A minimal i386 object: .text (with relocations) and .rdata, in that
    order unless `rdata_first`.

    `symbols` is [(name, value, section, storage)] with section 1 the .text
    and 2 the .rdata; section symbols for both sections are prepended.
    Relocations are (offset, symbol name, type)."""
    sections = [(".text", 0x60500020, code), (".rdata", 0x40300040, rdata)]
    if rdata_first:
        sections.reverse()
        symbols = [(n, v, {1: 2, 2: 1}.get(s, s), st) for n, v, s, st in symbols]
    table = [(name, 0, i, 3, True) for i, (name, _c, _d) in enumerate(sections, 1)] + \
        [(n, v, s, st, False) for n, v, s, st in symbols]
    index, position = {}, 0
    for name, _v, _s, _st, aux in table:
        index[name] = position
        position += 2 if aux else 1
    header_size = 20 + 40 * len(sections)
    body = b""
    offsets = []
    for _name, _chars, data in sections:
        offsets.append(header_size + len(body))
        body += data
    reloc_offset = header_size + len(body)
    for offset, name, kind in relocations:
        body += struct.pack("<IIH", offset, index[name], kind)
    symbol_offset = header_size + len(body)
    strings = b""
    symtab = b""
    for name, value, section, storage, aux in table:
        raw = name.encode("latin-1")
        if len(raw) <= 8:
            field = raw.ljust(8, b"\0")
        else:
            field = b"\0\0\0\0" + struct.pack("<I", 4 + len(strings))
            strings += raw + b"\0"
        symtab += field + struct.pack("<IhHBB", value, section, 0, storage, 1 if aux else 0)
        if aux:
            symtab += struct.pack("<IHHIHB", len(sections[section - 1][2]), 0, 0, 0, 0, 0)
            symtab += b"\0" * 3
    header = struct.pack("<HHIIIHH", 0x14C, len(sections), stamp, symbol_offset,
                         position, 0, 0)
    for i, (name, chars, data) in enumerate(sections):
        relocs = len(relocations) if name == ".text" else 0
        header += name.encode().ljust(8, b"\0") + struct.pack(
            "<IIIIIIHHI", 0, 0, len(data), offsets[i], reloc_offset if relocs else 0,
            0, relocs, 0, chars)
    return header + body + symtab + struct.pack("<I", 4 + len(strings)) + strings


class CompareTest(unittest.TestCase):
    CODE = b"\xe8\0\0\0\0\xc3"

    def make(self, label="$SG100", code=CODE, stamp=0, extern="_f", rdata=b"hi\0",
             rdata_first=False):
        return coff(code, [(label, 0, 2, 3), (extern, 0, 1, 2), ("_g", 0, 0, 2)],
                    [(1, label, 6), (1, "_g", 20)][:1], stamp, rdata, rdata_first)

    def test_section_order_is_its_own_verdict(self):
        # LINK lays out an object's sections in its order.
        verdict, detail = verify.compare(self.make(), self.make(rdata_first=True))
        self.assertEqual(verdict, "section order")
        self.assertIn("2 of 2 sections", detail)

    def test_timestamp_only_is_identical(self):
        self.assertEqual(verify.compare(self.make(stamp=1), self.make(stamp=2))[0], "identical")

    def test_counter_names_are_equivalent(self):
        self.assertEqual(verify.compare(self.make("$SG100"), self.make("$SG200"))[0],
                         "equivalent")

    def test_counters_inside_names_are_ranked(self):
        self.assertEqual(verify.compare(self.make(extern="_$E28"), self.make(extern="_$E30"))[0],
                         "equivalent")

    def test_code_bytes_differ(self):
        verdict, detail = verify.compare(self.make(), self.make(code=b"\xe8\0\0\0\0\x90"))
        self.assertEqual(verdict, "different")
        self.assertIn(".text", detail)

    def test_data_bytes_differ(self):
        self.assertEqual(verify.compare(self.make(), self.make(rdata=b"ho\0"))[0], "different")

    def test_external_names_differ(self):
        verdict, detail = verify.compare(self.make(extern="_f"), self.make(extern="_h"))
        self.assertEqual(verdict, "different")
        self.assertIn("symbols", detail)

    def test_anonymous_namespace_numbers_are_masked_paths_are_not(self):
        left = self.make(extern=r"?f@?%Z:\a\src\x.cpp123@@YAXXZ")
        right = self.make(extern=r"?f@?%Z:\a\src\x.cpp98765@@YAXXZ")
        self.assertEqual(verify.compare(left, right)[0], "equivalent")
        other = self.make(extern=r"?f@?%Z:\b\src\x.cpp123@@YAXXZ")
        self.assertEqual(verify.compare(left, other)[0], "different")


class HeaderWriterTest(unittest.TestCase):
    def job(self, unit, *flags, image="h3maped"):
        return verify.Job(image, unit, f"src/{unit}.cpp", ["/c", *flags], [])

    def test_a_reader_brings_its_writer(self):
        writer = self.job("StdAfx", '/Yc"StdAfx.h"')
        reader = self.job("Army", '/Yu"StdAfx.h"')
        other = self.job("StdAfx", '/Yc"StdAfx.h"', image="h3ccmped")
        plain = self.job("rmg", "/YX", image="game")
        everything = [writer, reader, other, plain]
        self.assertEqual(verify.with_header_writers([reader], everything), [reader, writer])
        self.assertEqual(verify.with_header_writers([plain], everything), [plain])
        self.assertEqual(verify.with_header_writers([writer, reader], everything),
                         [writer, reader])


class VerifyDirTest(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.repo = Path(self.tmp.name) / "repo"
        (self.repo / "build").mkdir(parents=True)

    def tearDown(self):
        self.tmp.cleanup()

    def test_matching_state_is_refused(self):
        for name in ("objdiff", "objdiff/base", "gen", "clean"):
            with self.subTest(name=name), self.assertRaises(CleanError):
                verify._verify_dir(self.repo, self.repo / "build" / name)

    def test_marker_is_required_to_replace(self):
        target = self.repo / "build/clean-verify"
        target.mkdir()
        with self.assertRaisesRegex(CleanError, "unmarked"):
            verify._verify_dir(self.repo, target)
        (target / verify.VERIFY_MARKER).write_text(verify.VERIFY_MARKER_CONTENT)
        (target / "stale.obj").write_text("x")
        root = verify._verify_dir(self.repo, target)
        self.assertFalse((root / "stale.obj").exists())
        self.assertTrue((root / verify.VERIFY_MARKER).is_file())


if __name__ == "__main__":
    unittest.main()

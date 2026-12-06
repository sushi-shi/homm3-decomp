"""Hermetic tests for `homm3 dreamcast` selector and corpus logic."""
from __future__ import annotations

import contextlib
import io
import struct
import unittest
from unittest.mock import patch

from homm3.analysis import dc_asm, dreamcast
from homm3.core import undname


def _fn(offset: str, name: str, module: str = "unit.obj", cb: str = "12"):
    return {
        "offset": offset, "cb": cb, "kind": "global", "name": name,
        "module": module, "file": r"E:\gamedcs\unit.cpp", "line": "10",
        "debug_start": "0", "debug_end": cb, "params": "0", "locals": "0",
    }


def _bridge(rva: str, offset: str, name: str, module: str = "unit.obj"):
    return {
        "rva": rva, "size": "20", "role": "anchor-global", "name": name,
        "signature": f"void {name}()", "dc_module": module,
        "dc_offset": offset, "dc_cb": "12", "source": r"E:\gamedcs\unit.cpp:10",
    }


def sh4_image(size):
    from homm3.core.test_nb11 import fixture
    data = bytearray(fixture()[:0x200] + bytes(size))
    struct.pack_into('<I', data, 0x98 + 28, 0x30000)
    struct.pack_into('<I', data, 0x178 + 16, size)
    return data


class CorpusResolutionTest(unittest.TestCase):
    def setUp(self):
        self.functions = [
            _fn("0x100", "Widget::Open"),
            _fn("0x120", "Widget::Close"),
            _fn("0x140", "Other::Open", "other.obj"),
        ]
        self.corpus = dreamcast.Corpus(
            functions=self.functions, variables=[],
            bridges=[_bridge("0x2000", "0x100", "Widget::Open")],
            claims=[dreamcast.Claim(0x403000, "unit.obj", 0x120,
                                    "src/unit.cpp", 44)])

    def test_explicit_dc_and_module_offsets(self):
        self.assertEqual(self.corpus.resolve("dc:0x100")["name"], "Widget::Open")
        self.assertEqual(self.corpus.resolve("other.obj:0x140")["name"],
                         "Other::Open")

    def test_retail_rva_va_bridge_and_source_claim(self):
        self.assertEqual(self.corpus.resolve("0x2000")["name"], "Widget::Open")
        self.assertEqual(self.corpus.resolve("0x402000")["name"], "Widget::Open")
        self.assertEqual(self.corpus.resolve("0x403000")["name"], "Widget::Close")

    def test_exact_name_wins_and_substring_ambiguity_is_explicit(self):
        self.assertEqual(self.corpus.resolve("Widget::Open")["module"], "unit.obj")
        with self.assertRaisesRegex(dreamcast.DreamcastError, "ambiguous"):
            self.corpus.resolve("Open")

    def test_short_number_without_retail_bridge_reads_as_dc_offset_with_note(self):
        with contextlib.redirect_stderr(io.StringIO()) as err:
            row = self.corpus.resolve("0x100")
        self.assertEqual(row["name"], "Widget::Open")
        self.assertIn("resolved as the Dreamcast offset dc:0x100", err.getvalue())
        # a bridged retail RVA still wins over the same number as a DC offset
        self.assertEqual(self.corpus.resolve("0x2000")["name"], "Widget::Open")

    def test_dc_offsets_are_hex_with_or_without_prefix(self):
        self.assertEqual(self.corpus.resolve("dc:100")["name"], "Widget::Open")
        self.assertEqual(self.corpus.resolve("dc:120")["name"], "Widget::Close")
        self.assertEqual(self.corpus.resolve("DC:0X140")["name"], "Other::Open")
        self.assertEqual(self.corpus.resolve("other.obj:140")["name"], "Other::Open")
        with self.assertRaisesRegex(dreamcast.DreamcastError, "invalid DC offset"):
            self.corpus.resolve("dc:0x12zz")

    def test_body_offset_snaps_to_its_procedure_with_note(self):
        with contextlib.redirect_stderr(io.StringIO()) as err:
            self.assertEqual(self.corpus.resolve("dc:0x104")["name"], "Widget::Open")
            self.assertEqual(self.corpus.resolve("unit.obj:0x126")["name"],
                             "Widget::Close")
        self.assertIn("dc:0x104 is +0x4 into unit.obj:0x100 Widget::Open", err.getvalue())
        with self.assertRaises(dreamcast.NoMatch):
            self.corpus.resolve("dc:0x10c")  # cb=12: first byte past the body

    def test_nothing_matching_is_an_answer_not_an_error(self):
        self.assertTrue(issubclass(dreamcast.NoMatch, dreamcast.DreamcastError))
        with self.assertRaises(dreamcast.NoMatch):
            self.corpus.resolve("dc:0xdead")
        with self.assertRaises(dreamcast.NoMatch):
            self.corpus.resolve("NoSuchName")
        with self.assertRaises(dreamcast.NoMatch):
            self.corpus.resolve("nothing.obj:0x100")

    def test_exact_name_with_several_procedures_resolves_all(self):
        functions = self.functions + [_fn("0x160", "Widget::Open", "other.obj")]
        corpus = dreamcast.Corpus(functions=functions, variables=[], bridges=[],
                                  claims=[])
        self.assertEqual([r["module"] for r in corpus.resolve_all("Widget::Open")],
                         ["unit.obj", "other.obj"])
        with self.assertRaisesRegex(dreamcast.DreamcastError, "ambiguous"):
            corpus.resolve("Widget::Open")
        with self.assertRaisesRegex(dreamcast.DreamcastError, "ambiguous"):
            corpus.resolve_all("Open")  # a substring still has to be unique

    def test_retail_bridge_to_two_procedures_resolves_all(self):
        corpus = dreamcast.Corpus(
            functions=self.functions, variables=[],
            bridges=[_bridge("0x2000", "0x100", "Widget::Open"),
                     _bridge("0x2000", "0x120", "Widget::Close")], claims=[])
        self.assertEqual([r["name"] for r in corpus.resolve_all("0x402000")],
                         ["Widget::Open", "Widget::Close"])

    def test_pasted_declaration_loses_its_signature(self):
        self.assertEqual(self.corpus.resolve("Widget::Close() const")["name"],
                         "Widget::Close")

    @unittest.skipUnless(undname.available(), "llvm-undname not on PATH")
    def test_retail_address_without_bridge_matches_by_demangled_name(self):
        corpus = dreamcast.Corpus(
            functions=self.functions, variables=[], bridges=[], claims=[],
            retail_names={0x1500: "?Close@Widget@@QAEXXZ",
                          0x1600: "?Nowhere@Widget@@QAEXXZ"})
        with contextlib.redirect_stderr(io.StringIO()) as err:
            self.assertEqual(corpus.resolve("0x401500")["name"], "Widget::Close")
        self.assertIn("BY NAME", err.getvalue())
        with self.assertRaisesRegex(dreamcast.NoMatch, "Widget::Nowhere"):
            corpus.resolve("0x401600")

    @unittest.skipUnless(undname.available(), "llvm-undname not on PATH")
    def test_retail_mangled_name_is_a_selector(self):
        with contextlib.redirect_stderr(io.StringIO()):
            self.assertEqual(self.corpus.resolve("?Open@Widget@@QAEXXZ")["name"],
                             "Widget::Open")

    def test_find_normalizes_module_suffix(self):
        rows = self.corpus.find("open", "unit")
        self.assertEqual([row["name"] for row in rows], ["Widget::Open"])


class ClassificationTest(unittest.TestCase):
    def test_lifetime_and_tiny_helper_classification(self):
        self.assertEqual(dreamcast._call_kind("Widget::Widget", 40), "constructor")
        self.assertEqual(dreamcast._call_kind("Widget::~Widget", 40), "destructor")
        self.assertEqual(dreamcast._call_kind("??0Widget@@QAA@XZ", 40),
                         "constructor")
        self.assertEqual(dreamcast._call_kind("??1Widget@@QAA@XZ", 40),
                         "destructor")
        self.assertEqual(dreamcast._call_kind(
            "std::basic_string<char,std::allocator<char> >::basic_string<char>",
            40), "constructor")
        self.assertEqual(dreamcast._call_kind("Widget::size", 4), "tiny-helper")
        self.assertEqual(dreamcast._call_kind("Widget::Draw", 80), "call")


class SourceLineGapTest(unittest.TestCase):
    def test_leading_gap_uses_procedure_frame_and_first_body_line(self):
        row = _fn("0x100", "Widget::Open", cb="32")
        rows = [
            (r"E:\gamedcs\unit.cpp", 20, 0x100),
            (r"E:\gamedcs\unit.cpp", 22, 0x108),
            (r"E:\gamedcs\unit.cpp", 27, 0x114),
        ]
        row["line"] = "20"
        shape = dreamcast._source_line_shape(row, rows)
        self.assertEqual(shape["first_body_line"], 22)
        self.assertEqual(shape["leading_gap_lines"], 1)
        self.assertEqual(shape["gaps"], [
            {"after_line": 20, "before_line": 22, "missing_lines": 1,
             "first_missing_line": 21, "last_missing_line": 21,
             "leading": True},
            {"after_line": 22, "before_line": 27, "missing_lines": 4,
             "first_missing_line": 23, "last_missing_line": 26,
             "leading": False},
        ])

    def test_same_line_body_has_no_leading_gap(self):
        row = _fn("0x100", "Widget::Open", cb="12")
        rows = [
            (r"E:\gamedcs\unit.cpp", 10, 0x100),
            (r"E:\gamedcs\unit.cpp", 10, 0x104),
            (r"E:\gamedcs\unit.cpp", 11, 0x108),
        ]
        shape = dreamcast._source_line_shape(row, rows)
        self.assertEqual(shape["first_body_line"], 10)
        self.assertEqual(shape["leading_gap_lines"], 0)

    def test_minimal_sh4_body_does_not_turn_close_line_into_body(self):
        row = _fn("0x100", "Widget::Open", cb="4")
        rows = [
            (r"E:\gamedcs\unit.cpp", 10, 0x100),
            (r"E:\gamedcs\unit.cpp", 90, 0x100),
        ]
        shape = dreamcast._source_line_shape(row, rows)
        self.assertTrue(shape["bodyless"])
        self.assertIsNone(shape["first_body_line"])
        self.assertIsNone(shape["leading_gap_lines"])

    def test_previous_closing_row_at_boundary_is_not_a_leading_gap(self):
        previous = _fn("0xe0", "Widget::Previous", cb="30")
        previous["line"] = "10"
        row = _fn("0x100", "Widget::Open", cb="32")
        row["line"] = "20"
        rows = [
            (r"E:\gamedcs\unit.cpp", 10, 0xe0),
            (r"E:\gamedcs\unit.cpp", 18, 0xfc),
            (r"E:\gamedcs\unit.cpp", 20, 0x100),
            (r"E:\gamedcs\unit.cpp", 70, 0x108),
            (r"E:\gamedcs\unit.cpp", 71, 0x114),
        ]
        shape = dreamcast._source_line_shape(row, rows, previous)
        self.assertTrue(shape["borrowed_boundary_line"])
        self.assertFalse(shape["procedure_line_reliable"])
        self.assertIsNone(shape["leading_gap_lines"])


class InlineClueTest(unittest.TestCase):
    def test_foreign_and_earlier_named_source_rows_are_grouped(self):
        caller = _fn("0x100", "Caller", cb="32")
        caller["line"] = "100"
        earlier = _fn("0x200", "EarlierHelper")
        earlier["line"] = "40"
        header = _fn("0x300", "HeaderHelper", "header.obj")
        header["file"] = r"E:\gamedcs\helper.h"
        header["line"] = "20"
        corpus = dreamcast.Corpus(
            functions=[caller, earlier, header], variables=[], bridges=[], claims=[])
        rows = [
            (r"E:\gamedcs\unit.cpp", 100, 0x100),
            (r"E:\gamedcs\helper.h", 20, 0x104),
            (r"E:\gamedcs\helper.h", 21, 0x108),
            (r"E:\gamedcs\unit.cpp", 40, 0x10c),
            (r"E:\gamedcs\unit.cpp", 101, 0x110),
        ]
        clues = dreamcast._inline_clue_rows(corpus, caller, rows)
        self.assertEqual([item["kind"] for item in clues], [
            "foreign-source", "foreign-source", "earlier-source-function"])
        self.assertEqual(clues[0]["definitions"], ["HeaderHelper"])
        self.assertEqual(clues[2]["definitions"], ["EarlierHelper"])
        self.assertTrue(all(item["confidence"] == "positive" for item in clues))
        groups = dreamcast._inline_clue_groups(clues)
        self.assertEqual([item["statement_rows"] for item in groups], [2, 1])
        self.assertEqual([item["emitted_size"] for item in groups], [8, 4])

    def test_ordinary_owning_source_rows_do_not_invent_inline_clues(self):
        caller = _fn("0x100", "Caller", cb="16")
        corpus = dreamcast.Corpus(
            functions=[caller], variables=[], bridges=[], claims=[])
        rows = [
            (r"E:\gamedcs\unit.cpp", 10, 0x100),
            (r"E:\gamedcs\unit.cpp", 11, 0x108),
        ]
        self.assertEqual(dreamcast._inline_clue_rows(corpus, caller, rows), [])

class CfgTest(unittest.TestCase):
    def test_ranges_preserve_block_identity_and_edges_outside_the_slice(self):
        view = {"function": {"dc_offset": 0x100, "dc_size": 8},
                "breakpoints": [], "lexical_scopes": [],
                "blocks": [
                    {"start": 0x100, "end": 0x104, "predecessors": [],
                     "successors": [0x104], "instructions": [{"address": 0x100}, {"address": 0x102}]},
                    {"start": 0x104, "end": 0x108, "predecessors": [0x100],
                     "successors": [], "instructions": [{"address": 0x104}, {"address": 0x106}]},
                ]}
        sliced = dc_asm.slice_view(view, "+4:+6")
        self.assertEqual(sliced["block_labels"][str(0x104)], "B1")
        self.assertEqual(sliced["blocks"][0]["predecessors"], [0x100])
        self.assertEqual(sliced["blocks"][0]["instructions"], [{"address": 0x104}])
        self.assertEqual(len(view["blocks"][1]["instructions"]), 2)
        for spec in ("+1:+3", "8:10", "4:4", "-2:4", ":", "0:9"):
            with self.subTest(spec=spec), self.assertRaises(dc_asm.AsmError):
                dc_asm.slice_view(view, spec)

    def test_call_arguments_read_constant_registers_in_the_calls_block(self):
        # mark_strategic_map's shape: &MAP_WIDTH hoisted in r8 (restored by
        # an epilogue pop), `min(MAP_WIDTH, x + 6)` loads r4 in the delay
        # slot; `max(0, x - 5)` loads r4 by mov #0 and r5 is computed.
        def ins(address, word, mnemonic, operands):
            return {"address": address, "bytes": word.to_bytes(2, "little").hex(),
                    "mnemonic": mnemonic, "operands": operands}
        prologue = [ins(0x0, 0xD83B, "mov.l", "0x100,r8")]
        # A hoisted callee in a callee-saved register names the loop's call.
        body = [ins(0x2, 0xE400, "mov", "#0,r4"), ins(0x4, 0x6503, "mov", "r0,r5"),
                ins(0x6, 0x4C0B, "jsr", "@r12"), ins(0x8, 0x75FB, "add", "#-5,r5"),
                ins(0xA, 0x7506, "add", "#6,r5"), ins(0xC, 0x4B0B, "jsr", "@r11"),
                ins(0xE, 0x6482, "mov.l", "@r8,r4"),
                ins(0x10, 0x4B0B, "jsr", "@r11"), ins(0x12, 0x0009, "nop", "")]
        epilogue = [ins(0x14, 0x6826, "mov.l", "@r2+,r8")]
        hoisted = [ins(0x16, 0xDC3C, "mov.l", "0x108,r12")]
        view = {"blocks": [{"instructions": prologue}, {"instructions": body},
                           {"instructions": epilogue}, {"instructions": hoisted}]}

        class Sh4:
            text_raw = 0
            def __init__(self, data):
                pass
            def pool(self, address):
                return {0x0: 0x8c001000, 0x16: 0x8c002000}.get(address)
        with patch.object(dc_asm.dc_lines, "Sh4", Sh4):
            sites = dc_asm.call_arguments(view, b"", {0x8c001000: "?MAP_WIDTH@@3HA",
                                                      0x8c002000: "?max@@YAHHH@Z"})
        self.assertEqual(sites[0x6]["registers"], {4: {"kind": "immediate", "value": 0}})
        self.assertEqual(sites[0xC]["registers"], {4: {"kind": "global", "symbol": "?MAP_WIDTH@@3HA"}})
        self.assertEqual(sites[0x6]["target"], 0x8c002000)
        # The callee clobbers r4: a later call proves nothing about it.
        self.assertEqual(sites[0x10]["registers"], {})
        # r11 was never loaded: no callee is claimed.
        self.assertIsNone(sites[0xC]["target"])
        self.assertEqual(dc_asm._written_registers("mov.l", "r4,@(24,r14)"), set())
        self.assertEqual(dc_asm._written_registers("mov.l", "r8,@-r15"), {15})
        self.assertEqual(dc_asm._written_registers("cmp/eq", "r1,r2"), set())

    @staticmethod
    def _decoder(rows):
        def decode(address):
            mnemonic, operands = rows[address]
            return dc_asm.Instruction(address, 2, b"\0\0", mnemonic, operands)
        return decode

    def test_conditional_and_delayed_jump_form_blocks(self):
        rows = {
            0: ("bt", "0x8"),
            2: ("mov", "r0,r1"),
            4: ("bra", "0x10"),
            6: ("nop", ""),
            8: ("mov", "r2,r3"),
            10: ("rts", ""),
            12: ("nop", ""),
            16: ("rts", ""),
            18: ("nop", ""),
        }
        blocks = dc_asm.build_cfg(0, 20, self._decoder(rows))
        by_start = {block.start: block for block in blocks}
        self.assertEqual(sorted(by_start), [0, 2, 8, 16])
        self.assertEqual(by_start[0].successors, [2, 8])
        self.assertEqual(by_start[2].successors, [16])
        self.assertEqual([ins.address for ins in by_start[2].instructions],
                         [2, 4, 6])

    def test_uncovered_breakpoint_recovers_indirect_jump_arm(self):
        rows = {
            0: ("jmp", "@r1"),
            2: ("nop", ""),
            8: ("rts", ""),
            10: ("nop", ""),
        }
        blocks = dc_asm.build_cfg(0, 12, self._decoder(rows), extra_roots=[8])
        self.assertEqual([block.start for block in blocks], [0, 8])

    def test_dreamcast_fpu_words_are_decoded_as_sh4_instructions(self):
        # 0xfe17 is one of the common SH4 FPU words Capstone rejects unless
        # CS_MODE_SHFPU is explicitly combined with CS_MODE_SH4.
        data = sh4_image(2)
        data[0x200:] = bytes.fromhex("17fe")
        ins = dc_asm._decode_capstone(bytes(data))(0)
        self.assertNotEqual(ins.mnemonic, ".word")

    def test_control_events_resolve_pool_call_without_scanning_pool_as_code(self):
        target = 0x31000 + 0x100
        data = sh4_image(8)
        data[0x200:0x200 + 4] = \
            bytes.fromhex("00d00b40")  # mov.l @(0,pc),r0; jsr @r0
        data[0x200 + 4:] = struct.pack("<I", target)
        view = {"blocks": [{"instructions": [
            {"address": 0, "bytes": "00d0", "mnemonic": "mov.l"},
            {"address": 2, "bytes": "0b40", "mnemonic": "jsr"},
        ]}]}
        events = dc_asm.control_events(view, bytes(data))
        self.assertEqual(events, {2: {"call_target_va": target}})

    def test_control_events_do_not_leak_call_target_between_cfg_roots(self):
        target = 0x31000 + 0x100
        data = sh4_image(8)
        data[0x200:0x200 + 4] = \
            bytes.fromhex("00d00b40")  # mov.l @(0,pc),r0; jsr @r0
        data[0x200 + 4:] = struct.pack("<I", target)
        view = {"blocks": [
            {"instructions": [
                {"address": 0, "bytes": "00d0", "mnemonic": "mov.l"},
            ]},
            {"instructions": [
                {"address": 2, "bytes": "0b40", "mnemonic": "jsr"},
            ]},
        ]}
        events = dc_asm.control_events(view, bytes(data))
        self.assertEqual(events, {2: {"call_target_va": None}})



class MultipleSelectorTest(unittest.TestCase):
    """`asm` and `inline-clues` take several selectors, like `show`/`lines`."""

    def setUp(self):
        self.corpus = dreamcast.Corpus(
            functions=[_fn("0x100", "Widget::Open"), _fn("0x140", "Other::Open", "other.obj")],
            variables=[], bridges=[], claims=[])

    def _dispatch(self, argv):
        import json
        from unittest.mock import patch
        out = io.StringIO()
        with patch.object(dreamcast, "_shared_corpus", self.corpus), \
                contextlib.redirect_stdout(out):
            self.assertEqual(dreamcast._dispatch(argv), 0)
        return json.loads(out.getvalue())

    def test_asm_renders_every_selected_function(self):
        from unittest.mock import patch
        with patch.object(dreamcast.dc_lines, "load_symbols", return_value=None), \
                patch.object(dreamcast.inputs, "read_dreamcast_exe", return_value=b""), \
                patch.object(dreamcast.dc_asm, "build_view",
                             side_effect=lambda row, dump, data: {"name": row["name"]}):
            payload = self._dispatch(["asm", "Widget::Open", "dc:0x140", "Widget::Open", "--json"])
            self.assertEqual([view["name"] for view in payload["matches"]],
                             ["Widget::Open", "Other::Open"])
            self.assertEqual(payload["selector"], "Widget::Open dc:0x140 Widget::Open")
            self.assertEqual(self._dispatch(["asm", "Widget::Open", "--json"]),
                             {"name": "Widget::Open"})

    def test_inline_clues_reports_each_selected_function(self):
        from unittest.mock import patch
        def payload(corpus, row, detailed=False):
            return {"name": row["name"], "groups": [{}], "foreign_source_rows": 1,
                    "earlier_source_rows": 0}
        with patch.object(dreamcast, "_inline_clue_payload", side_effect=payload):
            result = self._dispatch(["inline-clues", "Widget::Open", "Other::Open", "--json"])
        self.assertTrue(result["selected"])
        self.assertEqual([row["name"] for row in result["functions"]],
                         ["Widget::Open", "Other::Open"])
        self.assertEqual(result["summary"]["functions"], 2)


class WrongNamespaceTest(unittest.TestCase):
    def test_guessed_subcommands_name_their_home(self):
        import os
        from pathlib import Path
        saved = dreamcast.LOG
        dreamcast.LOG = Path(os.devnull)
        try:
            for argv, hint in ((["init", "--help"], "homm3 init"),
                               (["verify", "--changed"], "homm3 build"),
                               (["raw", "-h"], "--no-breakpoints")):
                with contextlib.redirect_stderr(io.StringIO()) as err:
                    self.assertEqual(dreamcast.main(argv), 2)
                self.assertIn(hint, err.getvalue())
        finally:
            dreamcast.LOG = saved


if __name__ == "__main__":
    unittest.main()

"""ICF twin references compare by name only when their bodies are identical."""
import struct
import unittest

from homm3.build import canonicalize_data_symbols as canon
from homm3.build.normalize_objs import (FunctionBody, _canonicalize_icf_aliases,
                                        _canonicalize_proven_fold_calls,
                                        _canonicalize_local_functions,
                                        _icf_identical, _linker_fold_mates,
                                        _local_function_names, _paired_references)

TEXT = 0x60500020
REL32 = 0x14


def coff(text: bytes, functions, relocations, externs=()) -> bytes:
    """One .text section; functions are (name, offset); relocations are
    (site, symbol name); externs are undefined symbol names."""
    names = [name for name, _offset in functions] + list(externs)
    strings = bytearray(struct.pack("<I", 4))

    def field(name):
        raw = name.encode("latin-1")
        if len(raw) <= 8:
            return raw.ljust(8, b"\0")
        offset = len(strings)
        strings.extend(raw + b"\0")
        return struct.pack("<II", 0, offset)

    header_end = 20 + 40
    reloc_offset = header_end + len(text)
    symbol_offset = reloc_offset + 10 * len(relocations)
    index = {name: position for position, name in enumerate(names)}
    records = b"".join(struct.pack("<IIH", site, index[name], REL32)
                       for site, name in relocations)
    symbols = b""
    for name, offset in functions:
        symbols += field(name) + struct.pack("<IhHBB", offset, 1, 0x20, 2, 0)
    for name in externs:
        symbols += field(name) + struct.pack("<IhHBB", 0, 0, 0x20, 2, 0)
    struct.pack_into("<I", strings, 0, len(strings))
    header = struct.pack("<HHIIIHH", 0x14C, 1, 0, symbol_offset, len(names), 0, 0)
    section = struct.pack("<8sIIIIIIHHI", b".text", 0, 0, len(text), header_end,
                          reloc_offset, 0, len(relocations), 0, TEXT)
    return header + section + text + records + symbols + bytes(strings)


CALL = b"\xe8\0\0\0\0\xc3"   # call rel32; ret
JUMP_ONLY = FunctionBody(b"\xe9\0\0\0\0", (1,))
FOLDED = FunctionBody(b"\xe9\0\0\0\0\x90\x90\x90", (1,))


class IcfIdenticalTest(unittest.TestCase):
    def test_relocation_fields_and_linker_fill_are_ignored(self):
        candidate = FunctionBody(b"\x8b\x41\x04\xe9\x01\x02\x03\x04", (4,))
        retail = FunctionBody(b"\x8b\x41\x04\xe9\x00\x00\x00\x00\xcc\xcc", (4,))
        self.assertTrue(_icf_identical(candidate, retail))

    def test_different_code_or_sites_stay_visible(self):
        stores_vtable = FunctionBody(b"\xc7\x01\x00\x00\x00\x00\xe9\x00\x00\x00\x00",
                                     (2, 7))
        self.assertFalse(_icf_identical(stores_vtable, FOLDED))
        self.assertFalse(_icf_identical(FunctionBody(b"\x33\xc0\xc3", ()),
                                        FunctionBody(b"\x33\xc9\xc3", ())))

    def test_trailing_code_is_not_fill(self):
        self.assertFalse(_icf_identical(FunctionBody(b"\xc3", ()),
                                        FunctionBody(b"\xc3\xc3", ())))


class IcfAliasRewriteTest(unittest.TestCase):
    rvas = {"??_GA": (0x10, "func"), "??_GB": (0x20, "func"),
            "??1Folded": (0x30, "func")}

    def test_several_twins_point_at_the_surviving_label(self):
        base = coff(CALL * 2, [("??_GA", 0), ("??_GB", 6)],
                    [(1, "??1TwinA"), (7, "??1TwinB")], ["??1TwinA", "??1TwinB"])
        target = coff(CALL * 2 + FOLDED.payload,
                      [("??_GA", 0), ("??_GB", 6), ("??1Folded", 12)],
                      [(1, "??1Folded"), (7, "??1Folded")])
        index = ({"??1TwinA": JUMP_ONLY, "??1TwinB": JUMP_ONLY},
                 {"??1Folded": FOLDED})
        new_base, new_target, count = _canonicalize_icf_aliases(
            base, target, self.rvas, index)
        self.assertEqual((count, new_target), (2, target))
        parsed = canon.CoffObject(new_base)
        self.assertEqual({parsed.symbols[r.symbol_index].name
                          for r in parsed.relocations}, {"??1Folded"})

    def test_a_twin_after_a_retail_only_call_is_paired_by_order(self):
        # TOverviewWindow's ctor: retail's body is longer before the calls,
        # so the twin's site sits at another offset than the label's.
        base = coff(CALL * 2, [("??_GA", 0)], [(1, "?f"), (7, "??1TwinA")],
                    ["?f", "??1TwinA"])
        target = coff(CALL + b"\x90\x90" + CALL, [("??_GA", 0)],
                      [(1, "?f"), (9, "??1Folded")], ["?f", "??1Folded"])
        index = ({"??1TwinA": JUMP_ONLY}, {"??1Folded": FOLDED})
        _new_base, new_target, count = _canonicalize_icf_aliases(
            base, target, self.rvas, index)
        parsed = canon.CoffObject(new_target)
        self.assertEqual((count, [parsed.symbols[r.symbol_index].name
                                  for r in parsed.relocations]),
                         (1, ["?f", "??1TwinA"]))

    def test_references_pair_by_order_with_unshared_names_as_wildcards(self):
        base = canon.CoffObject(coff(CALL * 3, [("?f", 0)],
                                     [(1, "?a"), (7, "?twin"), (13, "?c")],
                                     ["?a", "?twin", "?c"]))
        # one byte of retail code after the first call shifts every later site
        target = canon.CoffObject(coff(CALL + b"\x90" + CALL * 3, [("?f", 0)],
                                       [(1, "?a"), (8, "?extra"), (14, "?label"),
                                        (20, "?c")], ["?a", "?extra", "?label", "?c"]))
        pairs = [(base.symbols[b.symbol_index].name, target.symbols[t.symbol_index].name)
                 for b, t in _paired_references(base, target)]
        self.assertEqual(sorted(pairs), [("?a", "?a"), ("?c", "?c"), ("?twin", "?label")])

    def test_sites_at_equal_offsets_pair_before_the_order(self):
        # h3maped moveViewRect: retail labels both rulers' folded setStartTile
        # by one name; order alone would pair the candidate's second call
        # with the first label and leave the first unpaired.
        base = canon.CoffObject(coff(CALL * 2, [("?f", 0)],
                                     [(1, "?horizontal"), (7, "?vertical")],
                                     ["?horizontal", "?vertical"]))
        target = canon.CoffObject(coff(CALL * 2, [("?f", 0)],
                                       [(1, "?vertical"), (7, "?vertical")], ["?vertical"]))
        pairs = [(base.symbols[b.symbol_index].name, target.symbols[t.symbol_index].name)
                 for b, t in _paired_references(base, target)]
        self.assertEqual(sorted(pairs), [("?horizontal", "?vertical"), ("?vertical", "?vertical")])

    def test_a_twin_with_different_code_stays_visible(self):
        base = coff(CALL, [("??_GA", 0)], [(1, "??1TwinA")], ["??1TwinA"])
        target = coff(CALL, [("??_GA", 0)], [(1, "??1Folded")], ["??1Folded"])
        stores_vtable = FunctionBody(b"\xc7\x01\0\0\0\0\xe9\0\0\0\0", (2, 7))
        index = ({"??1TwinA": stores_vtable}, {"??1Folded": FOLDED})
        self.assertEqual(_canonicalize_icf_aliases(base, target, self.rvas, index),
                         (base, target, 0))

    def test_a_differing_twin_leaves_the_verified_sites_canonical(self):
        base = coff(CALL * 2, [("??_GA", 0), ("??_GB", 6)],
                    [(1, "??1TwinA"), (7, "??1Other")], ["??1TwinA", "??1Other"])
        target = coff(CALL * 2 + FOLDED.payload,
                      [("??_GA", 0), ("??_GB", 6), ("??1Folded", 12)],
                      [(1, "??1Folded"), (7, "??1Folded")])
        stores_vtable = FunctionBody(b"\xc7\x01\0\0\0\0\xe9\0\0\0\0", (2, 7))
        index = ({"??1TwinA": JUMP_ONLY, "??1Other": stores_vtable},
                 {"??1Folded": FOLDED})
        new_base, new_target, count = _canonicalize_icf_aliases(
            base, target, self.rvas, index)
        self.assertEqual((count, new_target), (1, target))
        parsed = canon.CoffObject(new_base)
        self.assertEqual([parsed.symbols[r.symbol_index].name
                          for r in parsed.relocations], ["??1Folded", "??1Other"])

    def test_a_single_twin_names_the_undefined_target_reference(self):
        base = coff(CALL, [("??_GA", 0)], [(1, "??1TwinA")], ["??1TwinA"])
        target = coff(CALL, [("??_GA", 0)], [(1, "??1Folded")], ["??1Folded"])
        index = ({"??1TwinA": JUMP_ONLY}, {"??1Folded": FOLDED})
        new_base, new_target, count = _canonicalize_icf_aliases(
            base, target, self.rvas, index)
        self.assertEqual((new_base, count), (base, 1))
        parsed = canon.CoffObject(new_target)
        self.assertEqual(parsed.symbols[parsed.relocations[0].symbol_index].name,
                         "??1TwinA")

    def test_a_single_twin_beside_the_surviving_name_is_retargeted_per_site(self):
        # random/sRandom fold: one site calls the twin, another the label;
        # renaming the target's symbol would relabel both sites.
        base = coff(CALL * 2, [("??_GA", 0), ("??_GB", 6)],
                    [(1, "??1TwinA"), (7, "??1Folded")], ["??1TwinA", "??1Folded"])
        target = coff(CALL * 2, [("??_GA", 0), ("??_GB", 6)],
                      [(1, "??1Folded"), (7, "??1Folded")], ["??1Folded"])
        index = ({"??1TwinA": JUMP_ONLY}, {"??1Folded": FOLDED})
        new_base, new_target, count = _canonicalize_icf_aliases(
            base, target, self.rvas, index)
        self.assertEqual((new_target, count), (target, 1))
        parsed = canon.CoffObject(new_base)
        self.assertEqual([parsed.symbols[r.symbol_index].name for r in parsed.relocations],
                         ["??1Folded", "??1Folded"])

    def test_a_twin_with_its_own_retail_address_stays_visible(self):
        base = coff(CALL, [("??_GA", 0)], [(1, "??1TwinA")], ["??1TwinA"])
        target = coff(CALL, [("??_GA", 0)], [(1, "??1Folded")], ["??1Folded"])
        index = ({"??1TwinA": JUMP_ONLY}, {"??1Folded": FOLDED, "??1TwinA": FOLDED})
        rvas = dict(self.rvas, **{"??1TwinA": (0x40, "func")})
        self.assertEqual(_canonicalize_icf_aliases(base, target, rvas, index),
                         (base, target, 0))

    def test_a_surviving_body_with_a_retail_twin_stays_visible(self):
        base = coff(CALL, [("??_GA", 0)], [(1, "??1TwinA")], ["??1TwinA"])
        target = coff(CALL, [("??_GA", 0)], [(1, "??1Folded")], ["??1Folded"])
        index = ({"??1TwinA": JUMP_ONLY}, {"??1Folded": FOLDED})
        twins = {0x30: (0x50,)}
        self.assertEqual(_canonicalize_icf_aliases(
            base, target, self.rvas, index, lambda rva: twins.get(rva, ())),
            (base, target, 0))

    def test_the_candidate_icf_group_places_a_twin_beside_retail_copies(self):
        # _unlockSprite and the RMG's empty releaseReservation are both
        # out-of-line `ret` COMDATs: the linker folds them, and the group's
        # one claimed mate names the address retail keeps among other `ret`s.
        base = coff(CALL, [("??_GA", 0)], [(1, "?unlock")], ["?unlock"])
        target = coff(CALL, [("??_GA", 0)], [(1, "??1Folded")], ["??1Folded"])
        ret, nodup, pick_any = b"\xc3", (1, ()), (2, ())
        candidates = {"?unlock": FunctionBody(ret, (), nodup),
                      "??1Folded": FunctionBody(ret + b"\x90\x90\x90", (), nodup),
                      "??1Inline": FunctionBody(ret, (), pick_any)}
        index = (candidates, {"??1Folded": FunctionBody(ret + b"\x90", ())})
        twins = {0x30: (0x50,)}
        rvas = dict(self.rvas, **{"??1Inline": (0x50, "func")})
        _new_base, new_target, count = _canonicalize_icf_aliases(
            base, target, rvas, index, lambda rva: twins.get(rva, ()))
        parsed = canon.CoffObject(new_target)
        self.assertEqual((count, parsed.symbols[parsed.relocations[0].symbol_index].name),
                         (1, "?unlock"))

    def test_an_icf_group_naming_two_retail_bodies_stays_visible(self):
        # The twin folds with ?other only; retail's label is not its mate.
        base = coff(CALL, [("??_GA", 0)], [(1, "?unlock")], ["?unlock"])
        target = coff(CALL, [("??_GA", 0)], [(1, "??1Folded")], ["??1Folded"])
        nodup = (1, ())
        candidates = {"?unlock": FunctionBody(b"\xc3", (), nodup),
                      "??1Folded": FunctionBody(b"\xc3", (), (2, ())),
                      "?other": FunctionBody(b"\xc3", (), nodup)}
        index = (candidates, {"??1Folded": FunctionBody(b"\xc3", ())})
        rvas = dict(self.rvas, **{"?other": (0x50, "func")})
        self.assertEqual(_canonicalize_icf_aliases(
            base, target, rvas, index, lambda rva: (0x50,) if rva == 0x30 else ()),
            (base, target, 0))

    def test_a_twin_folding_with_the_label_names_it_beside_retail_copies(self):
        # placeKeyTentGuard's ~vector<TRmgPoint>: the candidate link folds it
        # with ~vector<widget*>, the very body the retail site reaches, even
        # though retail keeps other identical copies elsewhere.
        base = coff(CALL, [("??_GA", 0)], [(1, "?unlock")], ["?unlock"])
        target = coff(CALL, [("??_GA", 0)], [(1, "??1Folded")], ["??1Folded"])
        nodup = (1, ())
        candidates = {"?unlock": FunctionBody(b"\xc3", (), nodup),
                      "??1Folded": FunctionBody(b"\xc3", (), nodup),
                      "?other": FunctionBody(b"\xc3", (), nodup)}
        index = (candidates, {"??1Folded": FunctionBody(b"\xc3", ())})
        rvas = dict(self.rvas, **{"?other": (0x50, "func")})
        _new_base, new_target, count = _canonicalize_icf_aliases(
            base, target, rvas, index, lambda rva: (0x50,) if rva == 0x30 else ())
        parsed = canon.CoffObject(new_target)
        self.assertEqual((count, parsed.symbols[parsed.relocations[0].symbol_index].name),
                         (1, "?unlock"))

    def test_other_selections_or_referents_are_other_groups(self):
        nodup = FunctionBody(b"\xe9\0\0\0\0", (1,), (1, ((1, REL32, "?f"),)))
        candidates = {"?a": nodup,
                      "?b": FunctionBody(b"\xe9\0\0\0\0", (1,), (2, ((1, REL32, "?f"),))),
                      "?c": FunctionBody(b"\xe9\0\0\0\0", (1,), (1, ((1, REL32, "?g"),))),
                      "?d": FunctionBody(b"\xe9\0\0\0\0\xcc", (1,), (1, ((1, REL32, "?f"),))),
                      "?e": FunctionBody(b"\xe9\0\0\0\0", (1,))}
        self.assertEqual(_linker_fold_mates(candidates, "?a"), {"?a", "?d"})
        self.assertEqual(_linker_fold_mates(candidates, "?e"), {"?e"})

    def test_referents_of_one_group_fold_their_callers(self):
        # ~vector<A> and ~vector<B> call their own _Destroy, whose bodies fold:
        # the two destructors then fold too (link applies ICF transitively).
        def calls(referent):
            return FunctionBody(b"\xe9\0\0\0\0", (1,), (1, ((1, REL32, referent),)))
        candidates = {"?dtorA": calls("?destroyA"), "?dtorB": calls("?destroyB"),
                      "?dtorC": calls("?destroyC"),
                      "?destroyA": FunctionBody(b"\xc3", (), (1, ())),
                      "?destroyB": FunctionBody(b"\xc3", (), (1, ())),
                      "?destroyC": FunctionBody(b"\x90\xc3", (), (1, ()))}
        self.assertEqual(_linker_fold_mates(candidates, "?dtorA"), {"?dtorA", "?dtorB"})
        self.assertEqual(_linker_fold_mates(candidates, "?dtorC"), {"?dtorC"})


class LocalFunctionNameTest(unittest.TestCase):
    def test_a_static_definition_takes_the_model_name(self):
        # coff() defines functions with storage class 2; mark ?static static.
        payload = bytearray(coff(CALL * 2, [("?static", 0), ("?f", 6)],
                                 [(1, "?ext"), (7, "?static")], ["?ext"]))
        parsed = canon.CoffObject(bytes(payload))
        symbol = next(row for row in parsed.symbols.values() if row.name == "?static")
        payload[symbol.offset + 16] = 3
        names = {"?static": "?static$RVA4bac0", "?ext": "?ext$RVA10"}
        new, count = _canonicalize_local_functions(bytes(payload), names)
        renamed = canon.CoffObject(new)
        self.assertEqual(count, 1)
        self.assertEqual([renamed.symbols[r.symbol_index].name for r in renamed.relocations],
                         ["?ext", "?static$RVA4bac0"])

    def test_symbol_names_give_each_unit_its_discriminated_functions(self):
        import tempfile
        from pathlib import Path
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "symbol_names.csv"
            path.write_text("# generated\nrva,name,unit,size,kind,provenance\n"
                            "0x4ae20,?f@@YAXXZ,palette,0x159,func,placement\n"
                            "0x4bac0,?f@@YAXXZ$RVA4bac0,bitmap24,0x159,func,placement\n"
                            "0x91534,_?x@@4MB$RVA91534,bitmap24,0x4,data,placement\n")
            self.assertEqual(_local_function_names(path),
                             {"bitmap24": {"?f@@YAXXZ": "?f@@YAXXZ$RVA4bac0"}})


class ProvenFoldCallTest(unittest.TestCase):
    rvas = {"?random": (0x30, "func"), "?f": (0x10, "func"), "?g": (0x20, "func")}
    identities = {("", "?sRandom"): {0x30}}

    def names(self, payload):
        parsed = canon.CoffObject(payload)
        return [parsed.symbols[r.symbol_index].name for r in parsed.relocations]

    def test_shifted_call_to_a_fold_takes_the_retail_label(self):
        # The candidate's ?g calls the fold one instruction earlier than retail.
        base = coff(CALL + b"\x90" + CALL, [("?f", 0), ("?g", 6)],
                    [(1, "?random"), (8, "?sRandom")], ["?random", "?sRandom"])
        target = coff(CALL + CALL + b"\x90", [("?f", 0), ("?g", 6)],
                      [(1, "?random"), (7, "?random")], ["?random"])
        new_base, count = _canonicalize_proven_fold_calls(
            base, target, self.rvas, self.identities)
        self.assertEqual((count, self.names(new_base)), (1, ["?random", "?random"]))

    def test_unproven_or_unreferenced_labels_stay_visible(self):
        base = coff(CALL, [("?f", 0)], [(1, "?sRandom")], ["?sRandom"])
        target = coff(CALL, [("?f", 0)], [(1, "?other")], ["?other"])
        self.assertEqual(_canonicalize_proven_fold_calls(
            base, target, self.rvas, self.identities), (base, 0))
        self.assertEqual(_canonicalize_proven_fold_calls(
            base, coff(CALL, [("?f", 0)], [(1, "?random")], ["?random"]),
            self.rvas, {}), (base, 0))


if __name__ == "__main__":
    unittest.main()

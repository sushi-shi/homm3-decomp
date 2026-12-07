#!/usr/bin/env python3
"""Controls for relocation pairing: votes, verdicts, folds and the rewrite."""
from __future__ import annotations

import struct
import unittest

from homm3.delink import reloc_pairing as rp

DIR32, REL32 = 0x6, 0x14
BASE = 0x400000


def coff(functions, *, externals=(), statics=(), data=()):
    """A minimal i386 COFF: one .text section holding `functions`
    [(name, body, [(site, symbol name, type)])] back to back; a name in
    `statics` has STATIC storage, one in `data` is a datum (type 0)."""
    text = b"".join(body for _name, body, _relocs in functions)
    names = [name for name, _b, _r in functions] + [
        name for name in externals if name not in {f[0] for f in functions}]
    for _name, _body, relocs in functions:
        for _site, target, _typ in relocs:
            if target not in names:
                names.append(target)
    index = {name: i + 1 for i, name in enumerate(names)}   # 0 = section symbol
    relocs, offset, values = [], 0, {}
    for name, body, rows in functions:
        values[name] = offset
        relocs += [(offset + site, index[target], typ) for site, target, typ in rows]
        offset += len(body)
    header = 20 + 40
    raw = header
    reloc_at = raw + len(text)
    symtab = reloc_at + 10 * len(relocs)
    strings = bytearray()
    records = bytearray(b".text\0\0\0" + struct.pack("<IhHBB", 0, 1, 0, 3, 0))
    for name in names:
        encoded = name.encode()
        if len(encoded) <= 8:
            field = encoded.ljust(8, b"\0")
        else:
            field = struct.pack("<II", 0, 4 + len(strings))
            strings += encoded + b"\0"
        defined = name in values
        records += field + struct.pack("<IhHBB", values.get(name, 0),
                                       1 if defined else 0,
                                       0 if name in data else 0x20,
                                       3 if name in statics else 2, 0)
    out = bytearray(struct.pack("<HHIIIHH", 0x14C, 1, 0, symtab, 1 + len(names), 0, 0))
    out += b".text\0\0\0" + struct.pack("<IIIIIIHHI", 0, 0, len(text), raw, reloc_at,
                                        0, len(relocs), 0, 0x60000020)
    out += text
    for site, symbol, typ in relocs:
        out += struct.pack("<IIH", site, symbol, typ)
    out += records + struct.pack("<I", 4 + len(strings)) + strings
    return bytes(out)


def coff_with_datum(body, site, datum, data_section):
    """.text holding `_f` (DIR32 at `site` to `datum`) plus one data section
    ('.data' or '.bss') defining `datum`."""
    text_raw = 20 + 80
    data_raw = text_raw + len(body)
    reloc_at = data_raw + (4 if data_section == ".data" else 0)
    symtab = reloc_at + 10
    strings = bytearray()

    def field(name):
        encoded = name.encode()
        if len(encoded) <= 8:
            return encoded.ljust(8, b"\0")
        nonlocal strings
        out = struct.pack("<II", 0, 4 + len(strings))
        strings += encoded + b"\0"
        return out
    records = (field("_f") + struct.pack("<IhHBB", 0, 1, 0x20, 2, 0) +
               field(datum) + struct.pack("<IhHBB", 0, 2, 0, 2, 0))
    flags = 0xC0000040 if data_section == ".data" else 0xC0000080
    out = bytearray(struct.pack("<HHIIIHH", 0x14C, 2, 0, symtab, 2, 0, 0))
    out += b".text\0\0\0" + struct.pack("<IIIIIIHHI", 0, 0, len(body), text_raw,
                                        reloc_at, 0, 1, 0, 0x60000020)
    out += data_section.encode().ljust(8, b"\0") + struct.pack(
        "<IIIIIIHHI", 0, 0, 4, data_raw if data_section == ".data" else 0, 0, 0, 0, 0, flags)
    out += body + (bytes(4) if data_section == ".data" else b"")
    out += struct.pack("<IIH", site, 1, DIR32)
    out += records + struct.pack("<I", 4 + len(strings)) + strings
    return bytes(out)


def coff_with_eh_thunk(body, site, thunk=b"\xb8\0\0\0\0\xe9\0\0\0\0", pad=b"\xc3",
                       label=b"$L7"):
    """.text holding `_f` (DIR32 at `site` to `label`) plus a `.text$x`
    section: `pad` bytes then the `label` label on `thunk`."""
    text_raw = 20 + 80
    x_raw = text_raw + len(body)
    child = pad + thunk
    reloc_at = x_raw + len(child)
    symtab = reloc_at + 10
    records = (b"_f\0\0\0\0\0\0" + struct.pack("<IhHBB", 0, 1, 0x20, 2, 0) +
               label.ljust(8, b"\0") + struct.pack("<IhHBB", len(pad), 2, 0, 6, 0))
    out = bytearray(struct.pack("<HHIIIHH", 0x14C, 2, 0, symtab, 2, 0, 0))
    out += b".text\0\0\0" + struct.pack("<IIIIIIHHI", 0, 0, len(body), text_raw,
                                        reloc_at, 0, 1, 0, 0x60000020)
    out += b".text$x\0" + struct.pack("<IIIIIIHHI", 0, 0, len(child), x_raw,
                                       0, 0, 0, 0, 0x60001020)
    out += body + child
    out += struct.pack("<IIH", site, 1, DIR32)
    out += records + struct.pack("<I", 4)
    return bytes(out)


def mov_eax(value):
    return b"\xa1" + struct.pack("<I", value)


class PlacementVoterTests(unittest.TestCase):
    def claim(self, **overrides):
        from types import SimpleNamespace
        fields = dict(unit="u", name="_f", rva=0x1000, size=999,
                      kind="func", channel="placement")
        fields.update(overrides)
        return SimpleNamespace(**fields)

    def test_placement_uses_the_census_extent_and_reproves_the_body(self):
        body = mov_eax(0) + b"\xc3"
        retail = mov_eax(BASE + 0x5000) + b"\xc3"
        candidate = rp.CandidateObject(coff([("_f", body, [(1, "_g", DIR32)])]))
        voters = rp.voters_from_claims([self.claim()], {0x1000: len(retail)})
        self.assertEqual(voters, [rp.Voter("u", "_f", 0x1000, len(retail))])
        votes, withdrawn, admitted = rp.collect(
            voters, lambda unit: candidate, lambda rva, size: retail,
            [0x1001], BASE)
        self.assertEqual((withdrawn, admitted), ({}, 1))
        self.assertEqual([(v.symbol, v.owner) for v in votes], [("_g", 0x5000)])
        changed = retail[:-1] + b"\x90"
        votes, withdrawn, admitted = rp.collect(
            voters, lambda unit: candidate, lambda rva, size: changed,
            [0x1001], BASE)
        self.assertEqual(admitted, 0)
        self.assertTrue(all(v.site_only for v in votes))
        self.assertIn("instruction: bytes", withdrawn)
        pairings, aliases = rp.decide(
            votes, region_of=lambda rva: "data", claimed_name_at=lambda rva: None,
            claimed_rva_of=lambda name: None)
        self.assertEqual((pairings, aliases), ([], []))
        votes, withdrawn, admitted = rp.collect(
            voters, lambda unit: candidate, lambda rva, size: retail, [], BASE)
        self.assertEqual((votes, admitted), ([], 0))
        self.assertIn("instruction: absolute relocation sites", withdrawn)

    def test_non_source_channels_data_and_missing_census_rows_do_not_vote(self):
        claims = [self.claim(channel="runtime-map"), self.claim(kind="data"),
                  self.claim(rva=0x2000)]
        self.assertEqual(rp.voters_from_claims(claims, {0x1000: 6}), [])

    def test_direct_source_claims_remain_voters(self):
        for channel in ("src-VA+ir", "src-VA+base", "src-VA_COMPGEN"):
            with self.subTest(channel=channel):
                self.assertEqual(rp.voters_from_claims(
                    [self.claim(channel=channel)], {0x1000: 6}),
                    [rp.Voter("u", "_f", 0x1000, 6)])

    def test_compiler_function_claim_votes_through_its_bound_body(self):
        # `mov ecx, OFFSET g_t; jmp ~T`: a static destructor the object
        # spells `$E7`, claimed by owner as __h3cg$u$static_dtor$g_t.
        # Retail's jmp reaches 0x3000, labelled by another class's
        # destructor: the claim's own call site names ~T there.
        from homm3.compare.canonicalize import CompgenClaim
        claim_name = "__h3cg$u$static_dtor$g_t"
        body = b"\xb9" + b"\0" * 4 + b"\xe9" + b"\0" * 4
        retail = (b"\xb9" + struct.pack("<I", BASE + 0x5000)
                  + b"\xe9" + struct.pack("<i", 0x3000 - (0x1000 + 10)))
        candidate = rp.CandidateObject(coff(
            [("_$E7", body, [(1, "?g_t@@3VT@@A", DIR32), (6, "??1T@@QAE@XZ", REL32)])],
            statics=("_$E7",)))
        voter = rp.voters_from_claims(
            [self.claim(name=claim_name, channel="src-VA_COMPGEN", size=10)], {0x1000: 10})
        votes, withdrawn, _admitted = rp.collect(
            voter, lambda unit: candidate, lambda rva, size: retail, [0x1001], BASE)
        self.assertEqual((votes, withdrawn), ([], {"no candidate body": 1}))
        claims = [CompgenClaim(claim_name, "STATIC_DTOR", "g_t", 10)]
        self.assertEqual(rp.name_compgen_bodies(candidate, claims), 1)
        votes, withdrawn, admitted = rp.collect(
            voter, lambda unit: candidate, lambda rva, size: retail, [0x1001], BASE)
        self.assertEqual((withdrawn, admitted), ({}, 1))
        self.assertEqual({(v.symbol, v.owner, v.function) for v in votes},
                         {("?g_t@@3VT@@A", 0x5000, claim_name),
                          ("??1T@@QAE@XZ", 0x3000, claim_name)})
        # The destructor vote proposes a fold at the labelled address; the
        # twin rule and the body proof still decide it.
        def fold(names):
            pairings, _ = rp.decide(
                votes, region_of=lambda rva: "text" if rva < 0x4000 else "data",
                claimed_name_at={0x3000: "??1U@@QAE@XZ", 0x5000: "?g_t@@3VT@@A"}.get,
                claimed_rva_of=lambda name: None)
            self.assertEqual({p.symbol: p.verdict for p in pairings}["??1T@@QAE@XZ"],
                             "candidate")
            rp.prove_folds(pairings, name_at=names.get, prove=lambda symbol, rva: "",
                           twins=lambda rva: [0x3100])
            (pairing,) = [p for p in pairings if p.symbol == "??1T@@QAE@XZ"]
            return pairing.verdict, pairing.reason
        self.assertEqual(fold({0x3000: "??1U@@QAE@XZ"}),
                         ("held", "identical retail twin at 0x3100 is unidentified"))
        verdict, reason = fold({0x3000: "??1U@@QAE@XZ", 0x3100: "??1V@@QAE@XZ"})
        self.assertEqual(verdict, "folded")
        self.assertIn("twin 0x3100 is ??1V@@QAE@XZ", reason)

    def test_an_unbound_compiler_function_claim_names_no_body(self):
        # The claimed owner is absent from the body: the role binding fails
        # and the raw name stays the only key.
        from homm3.compare.canonicalize import CompgenClaim
        candidate = rp.CandidateObject(coff(
            [("_$E7", b"\xc3", [])], statics=("_$E7",)))
        claims = [CompgenClaim("__h3cg$u$static_dtor$g_t", "STATIC_DTOR", "g_t", 1)]
        self.assertEqual(rp.name_compgen_bodies(candidate, claims), 0)
        self.assertEqual(set(candidate.functions), {"_$E7"})


class VoteTests(unittest.TestCase):
    def voter(self, body, relocs, retail, sites, rva=0x1000):
        candidate = rp.CandidateObject(coff([("_f", body, relocs)]))
        return rp.function_votes(rp.Voter("u", "_f", rva, len(retail)), candidate,
                                 retail, sites, BASE)

    def test_identical_function_votes_every_stable_relocation(self):
        body = mov_eax(0) + mov_eax(4) + b"\xc3"
        retail = mov_eax(BASE + 0x5000) + mov_eax(BASE + 0x5004) + b"\xc3"
        votes, reason = self.voter(body, [(1, "?g_a@@3HA", DIR32), (6, "?g_a@@3HA", DIR32)],
                                   retail, [0x1001, 0x1006])
        self.assertEqual(reason, "")
        self.assertEqual({(v.symbol, v.owner, v.addend) for v in votes},
                         {("?g_a@@3HA", 0x5000, 0), ("?g_a@@3HA", 0x5000, 4)})

    def test_instruction_difference_withdraws_every_vote(self):
        body = mov_eax(0) + b"\x90\xc3"
        retail = mov_eax(BASE + 0x5000) + b"\x40\xc3"       # inc eax, not nop
        votes, reason = self.voter(body, [(1, "?g_a@@3HA", DIR32)], retail, [0x1001])
        self.assertEqual(votes, [])
        self.assertEqual(reason, "instruction: bytes")

    def test_different_relocation_sites_withdraw_votes(self):
        body = mov_eax(0) + b"\xc3"
        retail = mov_eax(BASE + 0x5000) + b"\xc3"
        votes, reason = self.voter(body, [(1, "?g_a@@3HA", DIR32)], retail, [])
        self.assertEqual((votes, reason), ([], "instruction: absolute relocation sites"))

    def test_false_literal_retail_site_keeps_the_voter(self):
        # Retail lists 0x1001 (mov eax, 0x4c4b40 == 5000000) as an address;
        # the candidate holds the same literal without a relocation.
        body = mov_eax(0x4C4B40) + mov_eax(0) + b"\xc3"
        retail = mov_eax(0x4C4B40) + mov_eax(BASE + 0x6000) + b"\xc3"
        votes, reason = self.voter(body, [(6, "?g_a@@3HA", DIR32)], retail,
                                   [0x1001, 0x1006])
        self.assertEqual((reason, [v.owner for v in votes]), ("", [0x6000]))
        # A different literal at that site is an instruction difference.
        votes, reason = self.voter(mov_eax(0x4C4B41) + mov_eax(0) + b"\xc3",
                                   [(6, "?g_a@@3HA", DIR32)], retail, [0x1001, 0x1006])
        self.assertEqual((votes, reason), ([], "instruction: absolute relocation sites"))

    def test_volatile_names_do_not_vote(self):
        body = mov_eax(0) + b"\xc3"
        retail = mov_eax(BASE + 0x5000) + b"\xc3"
        votes, reason = self.voter(body, [(1, "$SG1234", DIR32)], retail, [0x1001])
        self.assertEqual((votes, reason), ([], ""))


def call(rva, site, target):
    return b"\xe8" + struct.pack("<i", target - (rva + site + 5))


class SiteVoteTests(unittest.TestCase):
    """A voter withdrawn only for unrelocated bytes still pairs its sites."""

    def collect(self, functions, retail, sites=()):
        objects = {"u": rp.CandidateObject(coff(
            [(name, body, relocs) for name, body, relocs, _rva in functions]))}
        voters = [rp.Voter("u", name, rva, len(retail[rva]))
                  for name, _body, _relocs, rva in functions]
        return rp.collect(voters, objects.get,
                          lambda rva, size: retail.get(rva), list(sites), BASE)

    def test_stack_slot_difference_keeps_direct_call_votes(self):
        # mov [ebp-0x14], eax vs retail's [ebp-0x10]; then call ?b, call ?a.
        body = b"\x89\x45\xec" + b"\xe8\0\0\0\0" + b"\xe8\0\0\0\0" + b"\xc3"
        retail = (b"\x89\x45\xf0" + call(0x1000, 3, 0x3000)
                  + call(0x1000, 8, 0x3100) + b"\xc3")
        votes, withdrawn, admitted = self.collect(
            [("_f", body, [(4, "?b@@YAXXZ", REL32), (9, "?a@@YAXXZ", REL32)], 0x1000)],
            {0x1000: retail})
        self.assertEqual((withdrawn, admitted), ({"instruction: bytes": 1}, 0))
        self.assertEqual(sorted((v.symbol, v.owner) for v in votes),
                         [("?a@@YAXXZ", 0x3100), ("?b@@YAXXZ", 0x3000)])

    def test_a_voter_names_the_symbol_first(self):
        exact = b"\xe8\0\0\0\0\xc3"
        differs = b"\x89\x45\xec" + b"\xe8\0\0\0\0" + b"\xc3"
        votes, _withdrawn, admitted = self.collect(
            [("_g", exact, [(1, "?a@@YAXXZ", REL32)], 0x2000),
             ("_f", differs, [(4, "?a@@YAXXZ", REL32)], 0x1000)],
            {0x2000: call(0x2000, 0, 0x3100) + b"\xc3",
             0x1000: b"\x89\x45\xf0" + call(0x1000, 3, 0x3200) + b"\xc3"})
        self.assertEqual(admitted, 1)
        self.assertEqual([(v.symbol, v.owner) for v in votes], [("?a@@YAXXZ", 0x3100)])

    def test_other_differences_and_data_operands_do_not_vote(self):
        longer = b"\x90\xe8\0\0\0\0\xc3"
        votes, withdrawn, _ = self.collect(
            [("_f", longer, [(2, "?a@@YAXXZ", REL32)], 0x1000)],
            {0x1000: call(0x1000, 0, 0x3100) + b"\xc3"})
        self.assertEqual((votes, withdrawn), ([], {"instruction: longer": 1}))

    def test_data_site_only_names_a_confirmed_claims_outside_operand(self):
        # spriteNames[id - 22] (const char *[9]): retail's operand lands on
        # the string literal 0x58 bytes before the claimed array.
        body = b"\x89\x45\xec" + mov_eax(-0x58 & 0xFFFFFFFF) + mov_eax(0) + b"\xc3"
        retail = (b"\x89\x45\xf0" + mov_eax(BASE + 0x5000 - 0x58)
                  + mov_eax(BASE + 0x6000) + b"\xc3")
        votes, _w, admitted = self.collect(
            [("_f", body, [(4, "?g_names@@3PAPBDA", DIR32), (9, "?g_b@@3HA", DIR32)],
              0x1000)], {0x1000: retail}, sites=[0x1004, 0x1009])
        self.assertEqual(admitted, 0)
        self.assertTrue(all(v.site_only for v in votes))
        claims = {0x5000: "?g_names@@3PAPBDA"}
        pairings, aliases = rp.decide(
            votes, region_of=lambda rva: "data", claimed_name_at=claims.get,
            claimed_rva_of=lambda name: None, extent_of={0x5000: (0x24, 4)}.get)
        self.assertEqual(pairings, [])     # never admits ?g_b at 0x6000
        self.assertEqual([(a.symbol, a.target, a.addend) for a in aliases],
                         [("?g_names@@3PAPBDA", 0x5000 - 0x58, -0x58)])


def vote(symbol, target, addend=0, function=0x1000, site=None, typ=DIR32):
    return rp.Vote(symbol, target - addend, target, addend, function,
                   site if site is not None else function + target % 0x100, typ, "u", "_f")


def decide(votes, claimed=None, bound=None):
    claimed = claimed or {}
    bound = bound or {}
    return rp.decide(votes, region_of=lambda rva: "text" if rva < 0x5000 else "data",
                     claimed_name_at=claimed.get, claimed_rva_of=bound.get)


class DecisionTests(unittest.TestCase):
    def verdicts(self, pairings):
        return {(p.symbol, p.owner): p.verdict for p in pairings}

    def test_unanimous_pairing_binds(self):
        pairings, aliases = decide([vote("?g_a@@3HA", 0x6000),
                                    vote("?g_a@@3HA", 0x6000, function=0x1100)])
        self.assertEqual(self.verdicts(pairings), {("?g_a@@3HA", 0x6000): "admitted"})
        self.assertEqual(aliases, [])

    def test_conflicting_votes_do_not_bind(self):
        # One symbol at two addresses, and one address for two symbols.
        pairings, _ = decide([vote("?g_width@@3HA", 0x6000), vote("?g_width@@3HA", 0x6004),
                              vote("?g_height@@3HA", 0x6004)])
        self.assertEqual(set(self.verdicts(pairings).values()), {"held"})

    def test_claimed_address_or_symbol_does_not_bind(self):
        pairings, _ = decide([vote("?g_a@@3HA", 0x6000)], claimed={0x6000: "?g_b@@3HA"})
        self.assertEqual(pairings[0].verdict, "held")
        pairings, _ = decide([vote("?g_a@@3HA", 0x6000)], bound={"?g_a@@3HA": 0x7000})
        self.assertEqual(pairings[0].verdict, "held")
        pairings, _ = decide([vote("?g_a@@3HA", 0x6000)], claimed={0x6000: "?g_a@@3HA"})
        self.assertEqual(pairings[0].verdict, "confirmed")

    def test_consistent_addends_bind_and_emit_interior_aliases(self):
        pairings, aliases = decide([vote("?g_t@@3PAHA", 0x6000),
                                    vote("?g_t@@3PAHA", 0x6008, addend=8)])
        self.assertEqual(self.verdicts(pairings), {("?g_t@@3PAHA", 0x6000): "admitted"})
        self.assertEqual([(a.target, a.addend) for a in aliases], [(0x6008, 8)])

    def test_addend_mismatch_is_not_bound(self):
        # g_t+8 read at 0x6004 puts the owner at 0x5ffc, not the anchored 0x6000.
        pairings, aliases = decide([vote("?g_t@@3PAHA", 0x6000),
                                    vote("?g_t@@3PAHA", 0x6004, addend=8)])
        self.assertEqual(set(self.verdicts(pairings).values()), {"held"})
        self.assertEqual(aliases, [])

    def test_single_interior_addend_is_unanchored(self):
        pairings, _ = decide([vote("?g_t@@3PAHA", 0x6008, addend=8)])
        self.assertEqual((pairings[0].verdict, pairings[0].reason),
                         ("held", "unanchored addend"))

    def test_content_named_copies_pair_per_unit(self):
        # Two retail copies of one literal: each compiland's votes agree on
        # its own copy, so the pairing is scoped, not held or admitted.
        votes = [rp.Vote("??_C@_03x@", 0x7000, 0x7000, 0, 0x1000, 0x1001, DIR32, "a", "_f"),
                 rp.Vote("??_C@_03x@", 0x7010, 0x7010, 0, 0x1100, 0x1101, DIR32, "b", "_g")]
        pairings, _ = decide(votes)
        self.assertEqual({(p.unit, p.owner, p.verdict) for p in pairings},
                         {("a", 0x7000, "unit-candidate"), ("b", 0x7010, "unit-candidate")})
        votes.append(rp.Vote("??_C@_03x@", 0x7010, 0x7010, 0, 0x1200, 0x1201, DIR32, "a", "_h"))
        pairings, _ = decide(votes)
        self.assertEqual({(p.unit, p.verdict) for p in pairings},
                         {("a", "held"), ("b", "unit-candidate")})

    def test_writable_data_at_one_address_stays_a_conflict(self):
        # Only content-named read-only data may share an address.
        pairings, _ = decide([vote("?g_smallFont@@3PAVfont@@A", 0x6000),
                              vote("?g_tinyFont@@3PAVfont@@A", 0x6000)])
        self.assertEqual({p.verdict for p in pairings}, {"held"})

    def test_code_pairings_need_a_body_proof(self):
        pairings, _ = decide([vote("?size@a@@QBEIXZ", 0x2000, typ=REL32)],
                             claimed={0x2000: "?size@b@@QBEIXZ"})
        self.assertEqual(pairings[0].verdict, "candidate")
        rp.prove_folds(pairings, name_at={0x2000: "?size@b@@QBEIXZ"}.get,
                       prove=lambda symbol, rva: "")
        self.assertEqual(pairings[0].verdict, "folded")
        pairings, _ = decide([vote("?raise@a@@QAEXXZ", 0x2000, typ=REL32)],
                             claimed={0x2000: "?test@a@@QAEXXZ"})
        rp.prove_folds(pairings, name_at={0x2000: "?test@a@@QAEXXZ"}.get,
                       prove=lambda symbol, rva: "body size differs")
        self.assertEqual((pairings[0].verdict, pairings[0].reason),
                         ("held", "body size differs"))


def private_vote(symbol, target, unit, addend=0, function=0x1000, typ=DIR32):
    return rp.Vote(symbol, target - addend, target, addend, function,
                   function + target % 0x100, typ, unit, "_f", True, symbol)


class CompilandPrivateTests(unittest.TestCase):
    def test_same_named_statics_pair_per_compiland(self):
        # redHue: two compilands' local statics, one retail copy each.
        name = "_?redHue@?1??rgbToHSV@@YIXIIIPAM00@Z@4MB"
        pairings, _ = decide([private_vote(name, 0x6000, "bitmap24"),
                              private_vote(name, 0x6100, "palette", function=0x1100)])
        self.assertEqual({(p.unit, p.owner, p.verdict) for p in pairings},
                         {("bitmap24", 0x6000, "unit"), ("palette", 0x6100, "unit")})

    def test_a_unit_with_two_places_or_a_shared_address_holds(self):
        name = "_g_leftRightSave"
        pairings, _ = decide([private_vote(name, 0x6000, "button"),
                              private_vote(name, 0x6100, "button", function=0x1100)])
        self.assertEqual({p.verdict for p in pairings}, {"held"})
        pairings, _ = decide([private_vote(name, 0x6000, "button"),
                              private_vote(name, 0x6000, "slider", function=0x1100)])
        self.assertEqual({p.verdict for p in pairings}, {"held"})
        pairings, _ = decide([private_vote(name, 0x6000, "button"),
                              vote("_g_other", 0x6000, function=0x1100)])
        self.assertEqual({p.verdict for p in pairings}, {"held"})

    def test_claimed_static_confirms_by_its_masked_name(self):
        pairings, _ = decide([private_vote("_g_lastImHoverId", 0x6000, "mainmenu"),
                              private_vote("_g_lastImHoverId", 0x6100, "puzzlewindow",
                                           function=0x1100)],
                             claimed={0x6000: "_g_lastImHoverId$RVA6000",
                                      0x6100: "_g_lastImHoverId$RVA6100"})
        self.assertEqual({p.verdict for p in pairings}, {"confirmed"})
        pairings, _ = decide([private_vote("_g_lastImHoverId", 0x6000, "mainmenu")],
                             claimed={0x6000: "_g_other"})
        self.assertEqual((pairings[0].verdict, pairings[0].reason),
                         ("held", "address claimed as _g_other"))

    def test_private_code_needs_its_own_units_body(self):
        pairings, _ = decide([private_vote("??1TAutoStrPtr@?A0x1@@QAE@XZ", 0x2000,
                                           "spelldefs", typ=REL32)],
                             claimed={0x2000: "??1TAutoStrPtr@?A0x2@@QAE@XZ"})
        self.assertEqual((pairings[0].unit, pairings[0].verdict, pairings[0].raw),
                         ("spelldefs", "unit-candidate", "??1TAutoStrPtr@?A0x1@@QAE@XZ"))

    def test_candidate_object_lists_static_definitions(self):
        body = mov_eax(0) + b"\xc3"
        obj = rp.CandidateObject(coff([("_f", body, [(1, "_g_x", DIR32)])]))
        self.assertEqual(obj.private, set())
        obj = rp.CandidateObject(coff([("_f", body, [(1, "_s", DIR32)]),
                                       ("_s", b"\xc3", [])], statics=("_s",)))
        self.assertEqual(obj.private, {"_s"})
        self.assertTrue(rp.compiland_private("?g@?%C:\\src\\a.cpp12@@3HA", obj))
        self.assertFalse(rp.compiland_private("_g_x", obj))

    def test_same_named_local_statics_vote_by_declaration_rank(self):
        # One macro's statics differ only by cl's scope number (MapEditorText's
        # apBuffer): each votes under its declaration rank, the order of its
        # scope number, as normalization names it; a unique local static
        # votes canonically.
        first, second = "_?b@?5??f@@YAXXZ@4HA", "_?b@?6??f@@YAXXZ@4HA"
        unique = "_?c@?3??f@@YAXXZ@4HA"
        body = mov_eax(0) + mov_eax(0) + mov_eax(0) + b"\xc3"
        retail = (mov_eax(BASE + 0x5000) + mov_eax(BASE + 0x5008)
                  + mov_eax(BASE + 0x5010) + b"\xc3")
        candidate = rp.CandidateObject(coff(
            [("_f", body, [(1, second, DIR32), (6, first, DIR32), (11, unique, DIR32)])]
            + [(name, b"", []) for name in (first, second, unique)],
            statics=(first, second, unique), data=(first, second, unique)))
        self.assertEqual(candidate.scope_distinct, set())
        votes, reason = rp.function_votes(rp.Voter("u", "_f", 0x1000, len(retail)),
                                          candidate, retail, [0x1001, 0x1006, 0x100b], BASE)
        self.assertEqual(reason, "")
        self.assertEqual([(v.symbol, v.owner, v.private) for v in votes],
                         [("_?b@?1??f@@YAXXZ@4HA$DECL2", 0x5000, True),
                          ("_?b@?1??f@@YAXXZ@4HA", 0x5008, True),
                          ("_?c@?1??f@@YAXXZ@4HA", 0x5010, True)])

    def test_an_unproven_rank_keeps_its_own_spelling(self):
        # The model claims ranks 1 and 2 of `b`; the candidate emits only one
        # (cl folded the other): its rank is unproven, so it votes as spelled.
        lone = "_?b@?6??f@@YAXXZ@4HA"
        body = mov_eax(0) + b"\xc3"
        retail = mov_eax(BASE + 0x5000) + b"\xc3"
        candidate = rp.CandidateObject(
            coff([("_f", body, [(1, lone, DIR32)]), (lone, b"", [])],
                 statics=(lone,), data=(lone,)),
            claims={"_?b@?1??f@@YAXXZ@4HA": 0x5000, "_?b@?1??f@@YAXXZ@4HA$DECL2": 0x5004})
        self.assertEqual(candidate.scope_distinct, {lone})
        votes, _reason = rp.function_votes(rp.Voter("u", "_f", 0x1000, len(retail)),
                                           candidate, retail, [0x1001], BASE)
        self.assertEqual([v.symbol for v in votes], [lone])

    def test_reviewed_anonymous_static_data_votes(self):
        # An anonymous-namespace class's message map: the reviewed retail
        # scope replaces the compiland's, so the datum can pair.
        from unittest import mock
        from homm3.compare import canonicalize
        raw = ("?messageMap@TDlg@?%Z:\\home\\src\\editor\\MapDoc.cpp551@@"
               "1UAFX_MSGMAP@@B")
        reviewed = {("mapdoc", "mapdoc.cpp"): "C:\\Dev\\Editor\\MapDoc.cpp166"}
        with mock.patch.object(canonicalize, "_load_anon_ns_canonical",
                               return_value=reviewed):
            name = rp.comparison_spelling(raw, "MapDoc")
            self.assertEqual(name, "?messageMap@TDlg@?%C:\\Dev\\Editor\\MapDoc.cpp166@@"
                                   "1UAFX_MSGMAP@@B")
            self.assertTrue(rp.reviewed_anon_name(name, raw, "MapDoc"))
            self.assertFalse(rp.reviewed_anon_name(raw, raw, "Other"))


class ProofTargetTests(unittest.TestCase):
    def test_admitted_anchor_resolves_in_body_proofs(self):
        from types import SimpleNamespace
        npos = "?npos@?$basic_string@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@2IB"
        pairings, _ = decide([vote(npos, 0x6000), vote("?g_x@@3HA", 0x6010),
                              vote("?g_x@@3HA", 0x6020, function=0x1100)])
        bindings = [SimpleNamespace(rva=0x7000, name="?g_y@@3HA", aliases=())]
        targets = rp.proof_targets(bindings, {0x8000: ["_strlen"]}, pairings)
        self.assertEqual(targets[npos], {0x6000})
        self.assertEqual(targets["?g_y@@3HA"], {0x7000})
        self.assertEqual(targets["_strlen"], {0x8000})
        self.assertNotIn("?g_x@@3HA", targets)     # held: two places


class EhThunkTests(unittest.TestCase):
    PROLOGUE = b"\x55\x8b\xec\x6a\xff\x68"

    def test_handler_thunk_label_votes_for_its_unit(self):
        body = self.PROLOGUE + bytes(4) + b"\xc3"
        candidate = rp.CandidateObject(coff_with_eh_thunk(body, 6))
        self.assertEqual(candidate.eh_thunks, {"$L7"})
        retail = self.PROLOGUE + struct.pack("<I", BASE + 0x22b4c0) + b"\xc3"
        votes, reason = rp.function_votes(rp.Voter("exec", "_f", 0x1000, len(retail)),
                                          candidate, retail, [0x1006], BASE)
        self.assertEqual(reason, "")
        self.assertEqual([(v.symbol, v.owner, v.private) for v in votes],
                         [("$L7", 0x22b4c0, True)])
        pairings, _ = decide(votes)
        self.assertEqual((pairings[0].unit, pairings[0].owner), ("exec", 0x22b4c0))

    def test_only_a_final_thunk_shaped_label_counts(self):
        body = self.PROLOGUE + bytes(4) + b"\xc3"
        not_thunk = rp.CandidateObject(coff_with_eh_thunk(
            body, 6, thunk=b"\x8d\x4d\xcc\xe9\0\0\0\0\x90\x90"))
        self.assertEqual(not_thunk.eh_thunks, set())
        not_last = rp.CandidateObject(coff_with_eh_thunk(
            body, 6, thunk=b"\xb8\0\0\0\0\xe9\0\0\0\0\xc3"))
        self.assertEqual(not_last.eh_thunks, set())

    def test_identity_names_the_thunk_by_its_pushing_function(self):
        vote = rp.Vote("$L7", 0x22b4c0, 0x22b4c0, 0, 0x1000, 0x1006, DIR32, "exec",
                       "_f", True, "$L7")
        pairing = rp.Pairing("$L7", 0x22b4c0, "code", [vote], "unit",
                             rp.EH_THUNK_REASON, "exec", "$L7")
        self.assertEqual(rp.identity_name(pairing), rp.eh_thunk_key("_f"))
        other = rp.Pairing("$S5", 0x22b4c0, "code", [vote], "unit", "x", "exec")
        self.assertEqual(rp.identity_name(other), "$S5")

    def test_a_renumbered_thunk_label_resolves_by_its_function(self):
        # The identity outlives a recompile that renumbers `$L7` to `$L9`
        # (one handle more in the unit); the stale label number does not
        # resolve, since it may now name another function's thunk.
        from homm3.build import identity_relocations as ir
        body = self.PROLOGUE + bytes(4) + b"\xc3"
        base = coff_with_eh_thunk(body, 6, label=b"$L9")
        target = coff([("_f", body, [(6, "fn_22b4c0", DIR32)])])
        keyed = {("exec", rp.eh_thunk_key("_f")): {0x22b4c0}}
        _out, count = ir.canonicalize(base, target, {}, keyed, unit="exec")
        self.assertEqual(count, 1)
        stale = {("exec", rp.eh_thunk_key("_g")): {0x22b4d0},
                 ("exec", "$L9"): {0x22b4c0}}
        _out, count = ir.canonicalize(base, target, {}, stale, unit="exec")
        self.assertEqual(count, 0)
        # a table from before the key resolves by the label, as it did
        legacy = {("exec", "$L9"): {0x22b4c0}}
        _out, count = ir.canonicalize(base, target, {}, legacy, unit="exec")
        self.assertEqual(count, 1)

    def test_retail_operand_must_be_a_thunk(self):
        image = {0x22b4c0: b"\xb8\x10\x20\x30\x00\xe9\x00\x00\x00\x00",
                 0x22b4d0: b"\x8d\x4d\xcc\xe9\0\0\0\0\x90\x90"}
        read = lambda rva, size: image.get(rva)
        self.assertTrue(rp.eh_thunk_at(read, 0x22b4c0))
        self.assertFalse(rp.eh_thunk_at(read, 0x22b4d0))
        self.assertFalse(rp.eh_thunk_at(read, 0x22b4e0))


class OutsideOperandTests(unittest.TestCase):
    def aliases(self, votes, extent, claimed="_g_t"):
        pairings, aliases = rp.decide(
            votes, region_of=lambda rva: "data", claimed_name_at={0x6000: claimed}.get,
            claimed_rva_of=lambda name: None, extent_of={0x6000: extent}.get)
        return pairings, sorted((a.target, a.addend) for a in aliases)

    def test_one_past_the_end_names_the_claimed_array(self):
        # int g_t[4] at 0x6000: a loop bound g_t + 0x10 lands on the next
        # object; the candidate names g_t, so the site keeps g_t + 0x10.
        pairings, aliases = self.aliases(
            [vote("_g_t", 0x6000), vote("_g_t", 0x6010, addend=0x10)], (0x10, 4))
        self.assertEqual(pairings[0].verdict, "confirmed")
        self.assertEqual(aliases, [(0x6010, 0x10)])

    def test_field_of_the_element_past_the_end(self):
        # SWinSetup[37] (8 bytes each): &g_t[37].field at +0x12a.
        _p, aliases = self.aliases([vote("_g_t", 0x612a, addend=0x12a)], (0x128, 8))
        self.assertEqual(aliases, [(0x612a, 0x12a)])

    def test_one_element_before_the_start(self):
        _p, aliases = self.aliases([vote("_g_t", 0x5ff8, addend=-8),
                                    vote("_g_t", 0x5ffc, addend=-4)], (0x200, 8))
        self.assertEqual(aliases, [(0x5ff8, -8), (0x5ffc, -4)])

    def test_negative_addend_is_written_as_vostok_u32(self):
        (row,) = rp.alias_rows(
            [a for a in rp.decide([vote("_g_t", 0x5ffc, addend=-4)],
                                  region_of=lambda rva: "data",
                                  claimed_name_at={0x6000: "_g_t"}.get,
                                  claimed_rva_of=lambda name: None,
                                  extent_of={0x6000: (0x10, 4)}.get)[1]], [])
        self.assertEqual(row[3:5], ["_g_t", "0xfffffffc"])

    def test_compiland_private_claim_names_its_outside_operand(self):
        # A function-local `static char *names[4]` read as names[week - 1]:
        # retail's names - 4 falls inside the preceding string literal.
        pairings, aliases = self.aliases(
            [vote("_g_t", 0x5ffc, addend=-4)._replace(private=True)], (0x10, 4))
        self.assertEqual((pairings[0].unit, pairings[0].verdict), ("u", "confirmed"))
        self.assertEqual(aliases, [(0x5ffc, -4)])

    def test_interior_and_distant_operands_are_left_alone(self):
        _p, aliases = self.aliases([vote("_g_t", 0x6004, addend=4),
                                    vote("_g_t", 0x6018, addend=0x18),
                                    vote("_g_t", 0x5fef, addend=-0x11)], (0x10, 4))
        self.assertEqual(aliases, [])

    def test_folded_index_offsets_reach_k_elements_before(self):
        _p, aliases = self.aliases([vote("_g_t", 0x5fa8, addend=-0x58)], (0x24, 4))
        self.assertEqual(aliases, [(0x5fa8, -0x58)])

    def test_non_array_allows_exactly_one_past_the_end(self):
        _p, aliases = self.aliases([vote("_g_t", 0x6008, addend=8),
                                    vote("_g_t", 0x6009, addend=9),
                                    vote("_g_t", 0x5ffc, addend=-4)], (8, 8))
        self.assertEqual(aliases, [(0x6008, 8)])

    def test_unconfirmed_or_unsized_claims_emit_nothing(self):
        pairings, aliases = self.aliases([vote("_g_t", 0x6010, addend=0x10)], (0x10, 4),
                                         claimed="_g_other")
        self.assertEqual((pairings[0].verdict, aliases), ("held", []))
        _p, aliases = self.aliases([vote("_g_t", 0x6010, addend=0x10)], None)
        self.assertEqual(aliases, [])

    def test_claim_extent_reads_the_outer_array_element(self):
        self.assertEqual(rp.claim_extent(0x60, "int[12][2]"), (0x60, 8))
        self.assertEqual(rp.claim_extent(0x128, "SWinSetup[37]"), (0x128, 8))
        self.assertEqual(rp.claim_extent(0xc, "const char *[3]"), (0xc, 4))
        self.assertEqual(rp.claim_extent(8, "TPoint"), (8, 8))
        self.assertEqual(rp.claim_extent(4, "char (*)[4]"), (4, 4))
        self.assertIsNone(rp.claim_extent(None, "int[4]"))


class FoldEvidenceTests(unittest.TestCase):
    def pairing(self):
        pairings, _ = decide([vote("?size@a@@QBEIXZ", 0x2000, typ=REL32)],
                             claimed={0x2000: "?size@b@@QBEIXZ"})
        return pairings

    def test_identical_retail_twin_holds_a_fold(self):
        # Retail keeps an unfolded copy with the same bytes at 0x3000: the
        # candidate symbol could be either copy, so the vote does not decide.
        pairings = self.pairing()
        rp.prove_folds(pairings, name_at={0x2000: "?size@b@@QBEIXZ"}.get,
                       prove=lambda symbol, rva: "", twins=lambda rva: [0x3000])
        self.assertEqual(pairings[0].verdict, "held")
        self.assertIn("twin", pairings[0].reason)

    def twin_verdict(self, votes, claimed, twins=(0x3000,)):
        pairings, _ = decide(votes, claimed=claimed)
        rp.prove_folds(pairings, name_at=claimed.get, prove=lambda symbol, rva: "",
                       twins=lambda rva: [t for t in (0x2000, *twins) if t != rva])
        return {(p.symbol, p.owner): (p.verdict, p.reason) for p in pairings}

    def test_confirmed_twin_without_a_conflicting_vote_admits_the_fold(self):
        # _Ufill<widget*> votes reach only 0x2000 (_Ufill<int>); the twin at
        # 0x3000 is claimed as another instantiation that no widget vote
        # reaches, so the symbol's address is unambiguous.
        verdicts = self.twin_verdict(
            [vote("?_Ufill@w@@", 0x2000, typ=REL32),
             vote("?_Ufill@v@@", 0x3000, typ=REL32, function=0x1100)],
            {0x2000: "?_Ufill@i@@", 0x3000: "?_Ufill@v@@"})
        verdict, reason = verdicts[("?_Ufill@w@@", 0x2000)]
        self.assertEqual(verdict, "folded")
        self.assertIn("twin 0x3000 is ?_Ufill@v@@", reason)

    def test_unanimous_vote_confirms_an_unclaimed_twin(self):
        verdicts = self.twin_verdict(
            [vote("?_Ufill@w@@", 0x2000, typ=REL32),
             vote("?_Ufill@v@@", 0x3000, typ=REL32, function=0x1100)],
            {0x2000: "?_Ufill@i@@"})
        self.assertEqual(verdicts[("?_Ufill@w@@", 0x2000)][0], "folded")

    def test_generated_binding_confirms_a_twin(self):
        pairings = self.pairing()
        rp.prove_folds(pairings, name_at={0x2000: "?size@b@@QBEIXZ"}.get,
                       prove=lambda symbol, rva: "", twins=lambda rva: [0x3000],
                       bound_at={0x3000: {"_strlen"}}.get)
        self.assertEqual(pairings[0].verdict, "folded")

    def test_unconfirmed_twin_holds_the_fold(self):
        verdicts = self.twin_verdict([vote("?_Ufill@w@@", 0x2000, typ=REL32)],
                                     {0x2000: "?_Ufill@i@@"})
        self.assertEqual(verdicts[("?_Ufill@w@@", 0x2000)],
                         ("held", "identical retail twin at 0x3000 is unidentified"))
        # A twin whose votes disagree is not confirmed either.
        verdicts = self.twin_verdict(
            [vote("?_Ufill@w@@", 0x2000, typ=REL32),
             vote("?_Ufill@v@@", 0x3000, typ=REL32, function=0x1100),
             vote("?_Ufill@u@@", 0x3000, typ=REL32, function=0x1200)],
            {0x2000: "?_Ufill@i@@"})
        self.assertEqual(verdicts[("?_Ufill@w@@", 0x2000)][0], "held")

    def test_conflicting_vote_at_the_twin_holds_the_fold(self):
        # One widget call reaches the twin: both places are held.
        verdicts = self.twin_verdict(
            [vote("?_Ufill@w@@", 0x2000, typ=REL32),
             vote("?_Ufill@w@@", 0x3000, typ=REL32, function=0x1100)],
            {0x2000: "?_Ufill@i@@", 0x3000: "?_Ufill@v@@"})
        self.assertEqual({v for v, _r in verdicts.values()}, {"held"})
        # A unit-scoped candidate reached at the twin by its own unit's vote.
        pairings = [rp.Pairing("_$E4", 0x2000, "code", [], "unit-candidate", "", "a"),
                    rp.Pairing("_$E4", 0x3000, "code", [], "held", "", "a")]
        rp.prove_folds(pairings, name_at={0x3000: "?g@@"}.get,
                       prove=lambda symbol, rva: "", twins=lambda rva: [0x3000])
        self.assertEqual(pairings[0].verdict, "held")
        # A twin bound to the very symbol is a conflict, not a confirmation.
        pairings, _ = decide([vote("?_Ufill@w@@", 0x2000, typ=REL32)],
                             claimed={0x2000: "?_Ufill@i@@"})
        rp.prove_folds(pairings, name_at={0x2000: "?_Ufill@i@@"}.get,
                       prove=lambda symbol, rva: "", twins=lambda rva: [0x3000],
                       bound_at={0x3000: {"?_Ufill@w@@"}}.get)
        self.assertEqual((pairings[0].verdict, pairings[0].reason),
                         ("held", "twin 0x3000 is bound to the symbol"))

    def test_symbol_claimed_elsewhere_is_not_a_fold(self):
        pairings, _ = decide([vote("?size@a@@QBEIXZ", 0x2000, typ=REL32)],
                             claimed={0x2000: "?size@b@@QBEIXZ"},
                             bound={"?size@a@@QBEIXZ": 0x3000})
        self.assertEqual((pairings[0].verdict, pairings[0].reason),
                         ("held", "symbol claimed at 0x3000"))

    def test_local_guard_pairs_per_unit_as_data(self):
        guard = "_?$S27@?1??init@@YIXXZ@4EA"
        votes = [rp.Vote(guard, 0x6000, 0x6000, 0, 0x1000, 0x1001, DIR32, "a", "_f"),
                 rp.Vote(guard, 0x6100, 0x6100, 0, 0x1100, 0x1101, DIR32, "b", "_g")]
        pairings, _ = decide(votes)
        self.assertEqual({(p.unit, p.kind, p.verdict) for p in pairings},
                         {("a", "data", "unit-candidate"), ("b", "data", "unit-candidate")})

    def test_local_function_pairs_per_unit(self):
        votes = [rp.Vote("_$E47", 0x2000, 0x2000, 0, 0x1000, 0x1001, DIR32, "a", "_f"),
                 rp.Vote("_$E47", 0x2100, 0x2100, 0, 0x1100, 0x1101, DIR32, "b", "_g")]
        pairings, _ = decide(votes)
        self.assertEqual({(p.unit, p.owner, p.verdict) for p in pairings},
                         {("a", 0x2000, "unit-candidate"), ("b", 0x2100, "unit-candidate")})


class IdentityRelocationTests(unittest.TestCase):
    def rewrite(self, base_target, target_target, identities, symbol_rvas,
                base_addend=0, target_addend=0):
        from homm3.build import identity_relocations
        from homm3.compare.canonicalize import CoffObject
        body = lambda addend: b"\xe8" + struct.pack("<i", addend) + b"\xc3"
        base = coff([("_f", body(base_addend), [(1, base_target, REL32)])])
        target = coff([("_f", body(target_addend), [(1, target_target, REL32)])])
        out, count = identity_relocations.canonicalize(base, target, symbol_rvas, identities)
        parsed = CoffObject(out)
        name = parsed.symbols[parsed.relocations[0].symbol_index].name
        return count, name

    def test_folded_name_compares_at_the_same_address(self):
        count, name = self.rewrite("?size@a@@QBEIXZ", "?size@b@@QBEIXZ",
                                   {("", "?size@a@@QBEIXZ"): {0x2000}},
                                   {"?size@b@@QBEIXZ": (0x2000, "func")})
        self.assertEqual((count, name), (1, "?size@a@@QBEIXZ"))

    def test_different_address_stays_visible(self):
        count, name = self.rewrite("?size@a@@QBEIXZ", "?size@b@@QBEIXZ",
                                   {("", "?size@a@@QBEIXZ"): {0x3000}},
                                   {"?size@b@@QBEIXZ": (0x2000, "func")})
        self.assertEqual((count, name), (0, "?size@b@@QBEIXZ"))

    def test_unproven_or_ambiguous_name_stays_visible(self):
        count, _ = self.rewrite("?size@a@@QBEIXZ", "?size@b@@QBEIXZ", {},
                                {"?size@b@@QBEIXZ": (0x2000, "func")})
        self.assertEqual(count, 0)
        count, _ = self.rewrite("?size@a@@QBEIXZ", "?size@b@@QBEIXZ",
                                {("", "?size@a@@QBEIXZ"): {0x2000, 0x3000}},
                                {"?size@b@@QBEIXZ": (0x2000, "func")})
        self.assertEqual(count, 0)

    def test_library_datum_compares_by_its_external_name(self):
        from homm3.build import identity_relocations
        from homm3.compare.canonicalize import CoffObject
        name = "?id@?$numpunct@D@std@@2V0locale@2@A"
        body = mov_eax(0) + b"\xc3"
        base = coff_with_datum(body, 1, name, ".bss")
        target = coff_with_datum(body, 1, name, ".data")
        identities = {("", name): {0x2ab1d4}}
        out, count = identity_relocations.canonicalize(
            base, target, {}, identities, library_names=frozenset({name}))
        parsed = CoffObject(out)
        symbol = parsed.symbols[parsed.relocations[0].symbol_index]
        self.assertEqual((count, symbol.name, symbol.section), (1, name, 0))
        # Without library proof the local placements stay compared as they are.
        out, count = identity_relocations.canonicalize(base, target, {}, identities)
        self.assertEqual((out, count), (target, 0))

    def test_placeholder_target_resolves_by_its_address(self):
        count, name = self.rewrite("_memmove", "fn_217590", {("", "_memmove"): {0x217590}}, {})
        self.assertEqual((count, name), (1, "_memmove"))

    def test_unit_scoped_copy_decides_for_its_unit_only(self):
        from homm3.build import identity_relocations
        identities = {("", "??_C@_03x@"): {0x7000},
                      ("u", "??_C@_03x@"): {0x7010}}
        self.assertEqual(identity_relocations.resolve_name(
            "??_C@_03x@", {}, identities, "u"), 0x7010)
        self.assertEqual(identity_relocations.resolve_name(
            "??_C@_03x@", {}, identities, "v"), 0x7000)

    def test_unit_scoped_target_literal_uses_proven_effective_address(self):
        from homm3.build import identity_relocations
        from homm3.compare.canonicalize import CoffObject
        literal = "??_C@_06CMFN@Error?$CB?$AA@"
        base = coff([("_f", mov_eax(0x64) + b"\xc3",
                      [(1, "_offsets", DIR32)])])
        target = coff([("_f", mov_eax(4) + b"\xc3",
                        [(1, literal, DIR32)])])
        authority = {"_offsets": (0x27faa8, "data")}
        identities = {("mapcell", literal): {0x27fb08}}
        out, count = identity_relocations.canonicalize(
            base, target, authority, identities, unit="mapcell")
        parsed = CoffObject(out)
        relocation = parsed.relocations[0]
        self.assertEqual(count, 1)
        self.assertEqual(parsed.symbols[relocation.symbol_index].name, "_offsets")
        data = parsed.section_bytes(parsed.sections[relocation.section - 1])
        self.assertEqual(struct.unpack_from("<I", data, relocation.site)[0], 0x64)

        for unit, proof in (
                ("other", identities),
                ("mapcell", {}),
                ("mapcell", {("mapcell", literal): {0x27fb0c}}),
                ("mapcell", {("mapcell", literal): {0x27fb08, 0x27fb0c}})):
            with self.subTest(unit=unit, proof=proof):
                result = identity_relocations.canonicalize(
                    base, target, authority, proof, unit=unit)
                self.assertEqual(result, (target, 0))


if __name__ == "__main__":
    unittest.main()

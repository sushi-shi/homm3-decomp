"""Tests for homm3.verify.bss_order: the walk keys and LINK's COMMON placement.

Every expectation is a measurement on the pinned toolchain (2026-12-06,
docs/vc6/data-layout.md and docs/reference/link-layout.md)."""
import types
import unittest

from homm3.verify import bss_order as B


class NameHash(unittest.TestCase):
    def test_short_names_hash_like_four_times_plus_the_feedback(self):
        self.assertEqual(B.name_hash("a"), 97)
        self.assertEqual(B.name_hash("aa"), 4 * 97 + 97 // 16 + 97)
        # aj, bf and cb collide: one bucket, most recently declared first.
        self.assertEqual({B.bucket(n) for n in ("aj", "bf", "cb")}, {500})
        # 'p' carries one more into the feedback term than 'o': pa joins of.
        self.assertEqual(B.bucket("pa"), B.bucket("of"))
        self.assertLess(B.bucket("oe"), B.bucket("pa"))

    def test_the_check_folds_the_halves(self):
        # Long names: the 1,024-bucket table uses the 16-bit check, not h.
        h = B.name_hash("cipwvcbx")
        self.assertEqual(B.name_check("cipwvcbx"), (h >> 16) ^ (h & 0xFFFF))
        self.assertEqual(B.bucket("cipwvcbx"), 215)
        self.assertEqual(B.bucket("daserdltac"), 4)

    def test_the_terrain_masks_come_out_in_retail_order(self):
        masks = ["kDirtMask", "kGrassMask", "kLavaMask", "kRockMask", "kRoughMask",
                 "kSandMask", "kSnowMask", "kSubterraneanMask", "kSwampMask", "kWaterMask"]
        self.assertEqual(sorted(masks, key=B.bucket),
                         ["kLavaMask", "kRockMask", "kDirtMask", "kSnowMask", "kRoughMask",
                          "kSwampMask", "kSubterraneanMask", "kWaterMask", "kGrassMask",
                          "kSandMask"])


class Keys(unittest.TestCase):
    def test_global_variables_and_file_statics_use_the_identifier(self):
        self.assertEqual(B.key("?aj@@3HA").path, ((500, "aj"),))
        self.assertEqual(B.key("_kLavaMask").path, ((B.bucket("kLavaMask"), "kLavaMask"),))

    def test_class_statics_locals_and_guards_use_the_decorated_name(self):
        for symbol in ("?ak@T@@2HA", "_?bf@?1??f@@YIHXZ@4HA", "_?$S1@?1??f@@YIHXZ@4EA"):
            decorated = symbol[1:] if symbol.startswith("_") else symbol
            self.assertEqual(B.key(symbol).path, ((B.bucket(decorated), decorated),))
        # measured: T::ak (bucket 24) and T::aj (316) before ::cb (500),
        # U::al (762) and U::ai (1007) after it
        order = ["?ak@T@@2HA", "?aj@T@@2HA", "?cb@@3HA", "?al@U@@2HA", "?ai@U@@2HA"]
        self.assertEqual(B.hash_run(order), 5)

    def test_namespace_members_sit_in_their_namespace_entry(self):
        k = B.key("?ak@P@N@@3HA")
        self.assertEqual(k.path, ((B.bucket("N"), "N"), (B.bucket("P", 256), "P"),
                                  (B.bucket("ak", 256), "ak")))
        # measured: namespace M (77) before N (78), both before ::bf, ::cb (500)
        order = ["?ai@M@@3HA", "?al@M@@3HA", "?am@M@@3HA", "?aj@N@@3HA", "?ak@N@@3HA",
                 "?bf@@3HA", "?cb@@3HA"]
        self.assertEqual(B.hash_run(order), len(order))
        self.assertEqual(B.key("__Ios_init").path[0], (B.bucket("std"), "std"))

    def test_an_anonymous_namespaces_plain_statics_are_resolved_from_the_order(self):
        # namespace { static int kyx; int aImp; }  int fzw;
        # The static's COFF name is plain (`_kyx`); the object's own walk
        # order puts it inside the namespace's entry (bucket 197), not at
        # its file-scope bucket (326), which would come after `fzw` (248).
        space = "?%C:\\a.cpp89"
        member = f"?aImp@{space}@@3PAHA"
        self.assertEqual((B.key(member).top, B.bucket("fzw"), B.bucket("kyx")), (197, 248, 326))
        order = [member, "_kyx", "?fzw@@3HA"]
        self.assertEqual(B.plain_namespaces(order), {"_kyx": space})
        self.assertEqual(B.object_key("_kyx", B.plain_namespaces(order)).top, 197)
        # a plain static the order admits at file scope stays there
        self.assertEqual(B.plain_namespaces([member, "?fzw@@3HA", "_kyx"]), {})

    def test_string_literals_are_not_walked(self):
        self.assertIsNone(B.key("??_C@_00A@?$AA@"))

    def test_the_explicit_zeros_follow_the_walk(self):
        # int cb = 0; int zz = 0; int aj = 0; int bf; int ak = 0; int q;
        measured = ["?q@@3HA", "?bf@@3HA", "?cb@@3HA", "?zz@@3HA", "?aj@@3HA", "?ak@@3HA"]
        # q, bf walk; cb, zz, aj, ak are the zeros in definition order. The
        # longest walk-ordered prefix is an upper bound: cb and zz happen to
        # continue it, aj (bucket 500 after zz's 617) cannot.
        self.assertEqual(B.hash_run(measured), 4)


class Link(unittest.TestCase):
    def test_common_alignment(self):
        self.assertEqual([B.common_alignment(n) for n in (1, 2, 3, 5, 9, 17, 33, 100)],
                         [1, 2, 4, 8, 16, 32, 32, 32])

    def test_commons_are_allocated_in_reverse_order_of_first_definition(self):
        # a.obj: _fltused 4, p 4 (x only referenced); b.obj: y 4; c.obj: z 4, x 12.
        # LINK placed x 0x10, z 0x1c, y 0x20, p 0x24 (and _fltused 0x28).
        layout = B.common_layout([[("__fltused", 4), ("_p", 4)], [("_y", 4)],
                                  [("_z", 4), ("_x", 12)]], 0x10)
        self.assertEqual(layout, {"_x": 0x10, "_z": 0x1C, "_y": 0x20, "_p": 0x24,
                                  "__fltused": 0x28})

    def test_library_members_follow_the_objects_one_library_at_a_time(self):
        # a.obj, b.obj, then x.lib's members m, n, k as LINK pulled them:
        # measured b1 b2 m2 a1 a2 | k1 k2 n1 n2 m1 (and _fltused at the end
        # of the objects' group).
        lists = [[("__fltused", 4), ("_a2", 4), ("_a1", 4)], [("_m2", 4), ("_b2", 4), ("_b1", 4)],
                 [("_m2", 4), ("_m1", 4)], [("_n2", 4), ("_n1", 4)], [("_k2", 4), ("_k1", 4)]]
        layout = B.common_layout(lists, 0, [0, 0, 1, 1, 1])
        order = sorted(layout, key=layout.get)
        self.assertEqual(order, ["_b1", "_b2", "_m2", "_a1", "_a2", "__fltused",
                                 "_k1", "_k2", "_n1", "_n2", "_m1"])

    def test_section_alignment(self):
        self.assertEqual(B.section_alignment(0xC0300080), 4)
        self.assertEqual(B.section_alignment(0xC0400080), 8)


class Misplaced(unittest.TestCase):
    def test_the_base_most_symbols_agree_on_is_the_sections(self):
        section = types.SimpleNamespace(name=".bss", index=3)
        owner = types.SimpleNamespace(obj=object(), tag="x.obj", section=section, size=16)
        slot = lambda name, offset, retail: types.SimpleNamespace(
            owner=owner, name=name, offset=offset, size=4, retail=retail)
        slots = [slot("_a", 0, 0x100), slot("_b", 4, 0x104), slot("_c", 8, 0x200),
                 slot("_d", 12, None)]
        placed, wrong, lines = B.misplaced(slots)
        self.assertEqual((placed, wrong), (3, 1))
        self.assertIn("_c +0x8 -> +0x100", lines[0])


class PrecompiledHeader(unittest.TestCase):
    def test_retail_masks_in_walk_order_say_no_precompiled_header(self):
        section = types.SimpleNamespace(name=".bss", index=4)
        owner = types.SimpleNamespace(obj=object(), tag="Town.obj", section=section, size=40)
        # The candidate read stdafx.h through /Yu: reverse terrain.h order.
        yu = ["kRockMask", "kWaterMask", "kLavaMask", "kSubterraneanMask", "kRoughMask",
              "kSwampMask", "kSnowMask", "kGrassMask", "kSandMask", "kDirtMask"]
        walk = sorted(yu, key=B.bucket)
        slots = [types.SimpleNamespace(owner=owner, name="_" + n, offset=4 * yu.index(n), size=4,
                                       retail=0x1000 + 4 * walk.index(n)) for n in yu]
        (tag, placed, walked, own), = B.precompiled_verdicts(slots)
        self.assertEqual((tag, placed, walked), ("Town.obj", 10, 10))
        self.assertLess(own, walked)


if __name__ == "__main__":
    unittest.main()

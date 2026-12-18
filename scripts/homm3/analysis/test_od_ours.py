"""Tests for homm3.analysis.od_ours: the pairing of our /Od objects' functions."""
import struct
import unittest

from homm3.analysis import od_build, od_ours


def fn(name, code, fixups=None, unit="a", addends=None):
    """One function of ours: `fixups` maps a field offset to its symbol."""
    f = od_build.ObjFunction(name, len(code))
    f.masked = code
    f.fixups = dict(fixups or {})
    f.addends = dict(addends or {})
    f.calls = [s for _k, s in sorted(f.fixups.items())]
    f.unit = unit
    return f


def unit(name, functions, vtables=None):
    return od_ours.Unit(name, list(functions), dict(vtables or {}), set())


CALL = bytes.fromhex("55 8b ec e8 00000000 5d c3")          # push ebp; call X; ret
CALL2 = bytes.fromhex("55 8b ec e8 00000000 e8 00000000 5d c3")
GETTER = bytes.fromhex("55 8b ec 8b 41 04 5d c3")            # one of many equal bodies
LOAD = bytes.fromhex("55 8b ec a1 00000000 5d c3")           # mov eax, [datum]
BIG = bytes.fromhex("55 8b ec 83 ec 10 89 4d fc 8b 45 fc 8b 48 08 89 4d f8 8b 55 f8 8b e5 5d c3")


def pairer(units, od):
    """`od`: VA -> (masked bytes, {offset: (kind, target)})."""
    bodies = {va: od_ours.OdBody(code, dict(sites)) for va, (code, sites) in od.items()}
    calls = {va: [t for _k, (kind, t) in sorted(sites.items()) if kind == "c"]
             for va, (_code, sites) in od.items()}
    return od_ours.Pairer(units, sorted(od), bodies, calls)


class ConventionTests(unittest.TestCase):
    def test_key_ignores_the_convention(self):
        key = od_build.convention_key
        self.assertEqual(key("?f@@YAXH@Z"), key("?f@@YIXH@Z"))
        self.assertEqual(key("?g@T@@SAHXZ"), key("?g@T@@SIHXZ"))
        self.assertEqual(key("_gzopen"), key("@gzopen@8"))
        self.assertNotEqual(key("?f@@YAXH@Z"), key("?f@@YAXJ@Z"))

    def test_names_take_our_builds_spelling(self):
        names = od_build.convention_names(["?f@@YAXH@Z", "?m@T@@QAEXXZ", "_c"],
                                          ["?f@@YIXH@Z", "?m@T@@QAEXXZ", "@c@4"])
        self.assertEqual(names, {"?f@@YAXH@Z": "?f@@YIXH@Z", "_c": "@c@4"})

    def test_an_ambiguous_key_is_left_alone(self):
        names = od_build.convention_names(["?f@@YAXA@Z"], ["?f@@YIXA@Z", "?f@@YIXI@Z"])
        self.assertEqual(names, {})


class TokenTests(unittest.TestCase):
    def test_slots_are_numbered_by_first_use(self):
        a = od_ours.normal_tokens(bytes.fromhex("8b45f8 8b4dfc"))    # mov eax,[ebp-8]; mov ecx,[ebp-4]
        b = od_ours.normal_tokens(bytes.fromhex("8b45fc 8b4df8"))
        self.assertEqual(a, b)
        self.assertIn("[L0]", a[0])

    def test_branch_targets_are_dropped(self):
        self.assertEqual(od_ours.normal_tokens(bytes.fromhex("7402 33c0")),
                         od_ours.normal_tokens(bytes.fromhex("7405 33c0")))


class PairerTests(unittest.TestCase):
    def test_registration_order_identifies_reordered_initializers_and_their_callees(self):
        first = fn("first", CALL, {4: "make_a"})
        second = fn("second", CALL, {4: "make_b"})
        first.static = second.static = True
        obj = unit("a", [fn("start", BIG), first, fn("make_a", GETTER),
                         second, fn("make_b", GETTER), fn("end", LOAD)])
        obj.initializers = ["first", "second"]
        p = pairer([obj], {0x1000: (BIG, {}), 0x2000: (CALL, {4: ("c", 0x2100)}),
                           0x2100: (GETTER, {}), 0x3000: (CALL, {4: ("c", 0x3100)}),
                           0x3100: (GETTER, {}), 0x4000: (LOAD, {})})
        p.data_pointers = {0x800000: 0x3000, 0x800004: 0x2000}
        r = p.run()
        self.assertEqual((r.od_of["first"], r.od_of["second"]), (0x3000, 0x2000))
        self.assertEqual((r.od_of["make_a"], r.od_of["make_b"]), (0x3100, 0x2100))
        self.assertEqual((r.method["first"], r.method["make_a"]), ("crt", "site"))

    def test_equal_callers_name_one_of_several_equal_bodies(self):
        # two getters with the same bytes: only who calls them tells them apart
        units = [unit("a", [fn("caller1", CALL + b"\x90", {4: "getA"}),
                            fn("caller2", CALL + b"\x90\x90", {4: "getB"}),
                            fn("getA", GETTER), fn("getB", GETTER)])]
        od = {0x1000: (CALL + b"\x90", {4: ("c", 0x3000)}),
              0x2000: (CALL + b"\x90\x90", {4: ("c", 0x4000)}),
              0x3000: (GETTER, {}), 0x4000: (GETTER, {})}
        r = pairer(units, od).run()
        self.assertEqual(r.od_of["getA"], 0x3000)
        self.assertEqual(r.od_of["getB"], 0x4000)
        self.assertEqual(r.method["getA"], "site")
        self.assertEqual(r.ratio["getA"], 1.0)

    def test_equal_bodies_without_callers_stay_unpaired(self):
        units = [unit("a", [fn("first", CALL, {4: "x"}), fn("getA", GETTER), fn("last", LOAD, {4: "d"})])]
        od = {0x1000: (CALL, {4: ("c", 0x9000)}), 0x2000: (GETTER, {}), 0x2100: (GETTER, {}),
              0x3000: (LOAD, {4: ("d", 0x800000)}), 0x9000: (b"\xc3", {})}
        r = pairer(units, od).run()
        self.assertNotIn("getA", r.od_of)          # two candidates in the gap, one of ours

    def test_a_callee_whose_bytes_differ_is_found_through_its_callers(self):
        other = BIG[:-3] + bytes.fromhex("33 c0 8b e5 5d c3")
        units = [unit("a", [fn("caller1", CALL + b"\x90", {4: "helper"}),
                            fn("caller2", CALL + b"\x90\x90", {4: "helper"}),
                            fn("helper", BIG)])]
        od = {0x1000: (CALL + b"\x90", {4: ("c", 0x3000)}),
              0x2000: (CALL + b"\x90\x90", {4: ("c", 0x3000)}),
              0x3000: (other, {})}
        r = pairer(units, od).run()
        self.assertEqual(r.od_of["helper"], 0x3000)
        self.assertLess(r.ratio["helper"], 1.0)

    def test_a_library_function_takes_its_callers_name(self):
        units = [unit("a", [fn("caller", CALL, {4: "_memcpy"})])]
        od = {0x1000: (CALL, {4: ("c", 0x7000)}), 0x7000: (b"\xc3", {})}
        r = pairer(units, od).run()
        self.assertEqual(r.od_name[0x7000], "_memcpy")
        self.assertIsNone(r.ratio["_memcpy"])

    def test_data_takes_its_symbol_less_the_fields_own_value(self):
        units = [unit("a", [fn("load", LOAD, {4: "?table@@3PAHA"}, addends={4: 8})])]
        od = {0x1000: (LOAD, {4: ("d", 0x800008)})}
        r = pairer(units, od).run()
        self.assertEqual(r.data[0x800000], "?table@@3PAHA")

    def test_a_site_of_equal_bodies_calling_apart_is_a_mismatch(self):
        # ours calls getB where the /Od build calls getA, from equal bytes
        units = [unit("a", [fn("c1", CALL + b"\x90", {4: "getA"}),
                            fn("c2", CALL + b"\x90\x90", {4: "getA"}),
                            fn("c3", CALL2, {4: "getB", 9: "getB"}),
                            fn("c4", CALL2 + b"\x90", {4: "getB", 9: "getA"}),
                            fn("getA", GETTER), fn("getB", GETTER)])]
        od = {0x1000: (CALL + b"\x90", {4: ("c", 0x5000)}),
              0x2000: (CALL + b"\x90\x90", {4: ("c", 0x5000)}),
              0x3000: (CALL2, {4: ("c", 0x6000), 9: ("c", 0x6000)}),
              0x4000: (CALL2 + b"\x90", {4: ("c", 0x5000), 9: ("c", 0x5000)}),
              0x5000: (GETTER, {}), 0x6000: (GETTER, {})}
        r = pairer(units, od).run()
        self.assertEqual((r.od_of["getA"], r.od_of["getB"]), (0x5000, 0x6000))
        (row,) = r.mismatches
        self.assertEqual(row[:5], ("c4", 4, "getB", 0x5000, "twin"))
        self.assertIn("1 of 3 sites", row[5])
        self.assertIn("emission order agrees", row[5])
        self.assertEqual(r.twins["getA"], (2, 2))      # two of ours, two /Od bodies with these bytes
        self.assertEqual(r.votes["getB"], (2, 3))

    def test_a_site_calling_a_differing_body_is_a_distinct_mismatch(self):
        # the forwarder and the function it forwards to differ: no doubt which is which
        forward = bytes.fromhex("55 8b ec 51 e8 00000000 5d c3")
        units = [unit("a", [fn("c1", CALL + b"\x90", {4: "index"}),
                            fn("c2", CALL + b"\x90\x90", {4: "get"}),
                            fn("c3", CALL2, {4: "get", 9: "get"}),
                            fn("index", forward, {5: "get"}), fn("get", GETTER)])]
        od = {0x1000: (CALL + b"\x90", {4: ("c", 0x5000)}),
              0x2000: (CALL + b"\x90\x90", {4: ("c", 0x6000)}),
              0x3000: (CALL2, {4: ("c", 0x6000), 9: ("c", 0x5000)}),
              0x5000: (forward, {5: ("c", 0x6000)}), 0x6000: (GETTER, {})}
        r = pairer(units, od).run()
        self.assertEqual((r.od_of["index"], r.od_of["get"]), (0x5000, 0x6000))
        self.assertEqual([row[:5] for row in r.mismatches], [("c3", 9, "get", 0x5000, "distinct")])

    def test_two_names_of_ours_on_one_body_is_marked_one_body(self):
        # ours has an overload with the same bytes; the /Od build has one function
        units = [unit("a", [fn("c1", CALL + b"\x90", {4: "freeA"}),
                            fn("c2", CALL + b"\x90\x90", {4: "freeA"}),
                            fn("c3", CALL2, {4: "freeB", 9: "freeA"}),
                            fn("freeA", GETTER), fn("freeB", GETTER)])]
        od = {0x1000: (CALL + b"\x90", {4: ("c", 0x5000)}),
              0x2000: (CALL + b"\x90\x90", {4: ("c", 0x5000)}),
              0x3000: (CALL2, {4: ("c", 0x5000), 9: ("c", 0x5000)}),
              0x5000: (GETTER, {})}
        r = pairer(units, od).run()
        self.assertEqual(r.od_of["freeA"], 0x5000)
        self.assertNotIn("freeB", r.od_of)
        self.assertEqual([row[:5] for row in r.mismatches], [("c3", 4, "freeB", 0x5000, "one-body")])

    def test_vtable_slots_pair_in_order(self):
        ctor = bytes.fromhex("55 8b ec c7 01 00000000 5d c3")
        units = [unit("a", [fn("ctor", ctor, {5: "??_7T@@6B@"}), fn("v0", BIG), fn("v1", GETTER)],
                      {"??_7T@@6B@": ["v0", "v1"]})]
        od = {0x1000: (ctor, {5: ("d", 0x900000)}), 0x2000: (BIG, {}), 0x3000: (GETTER, {}),
              0x3100: (GETTER, {})}
        p = pairer(units, od)
        p.vtable_slots = lambda va, n: [0x2000, 0x3100][:n] if va == 0x900000 else []
        r = p.run()
        self.assertEqual(r.od_of["v1"], 0x3100)
        self.assertEqual(r.method["v1"], "vtable")

    def test_order_pairs_a_changed_body_between_two_equal_ones(self):
        changed = BIG[:6] + bytes.fromhex("89 4d f8 8b 45 f8 8b 48 08 89 4d fc 8b 55 fc 8b e5 5d c3")
        units = [unit("a", [fn("first", CALL, {4: "x"}), fn("middle", BIG * 9 + b"\xc3"),
                            fn("last", LOAD, {4: "d"})])]
        od = {0x1000: (CALL, {4: ("c", 0x9000)}), 0x2000: (changed * 9 + b"\xc3", {}),
              0x3000: (LOAD, {4: ("d", 0x800000)}), 0x9000: (b"\xc3", {})}
        r = pairer(units, od).run()
        self.assertEqual(r.od_of["middle"], 0x2000)     # the same code, locals declared in another order
        self.assertEqual(r.method["middle"], "order")

    def test_file_local_names_carry_their_unit(self):
        self.assertEqual(od_ours.keyed("a", {"_$E1"}, "_$E1"), "_$E1@a")
        self.assertEqual(od_ours.keyed("a", {"_$E1"}, "?f@@YAXXZ"), "?f@@YAXXZ")


class StartTests(unittest.TestCase):
    def test_self_call_is_a_relocation_but_a_loop_is_not(self):
        from types import SimpleNamespace
        code = bytes.fromhex("e8 fbffffff e9 f6ffffff")
        pe = SimpleNamespace(data=code, offset=lambda va: va - 0x401000)
        f = od_build.Function(0x401000, 0x401000 + len(code))
        od = SimpleNamespace(pe=pe, functions={f.va: f}, resolve=lambda va: va)
        body = od_ours.od_bodies(od, set())[f.va]
        self.assertEqual(body.sites, {1: ("c", f.va)})
        self.assertEqual(body.masked, bytes.fromhex("e8 00000000 e9 f6ffffff"))
        self.assertEqual(od_build.od_masked(od, set(), f.va), body.masked)

    def test_call_targets_without_a_prologue_are_found(self):
        # 0x401000: call 0x401010; ret / 0x401010: a body with no frame
        code = bytearray(0x20)
        code[0:6] = bytes.fromhex("e8 0b000000 c3")
        code[0x10:0x13] = bytes.fromhex("33 c0 c3")
        image = bytes(code)

        class FakePe:
            data = image
            def text(self):
                return 0x401000, 0x401020
            def offset(self, va):
                return va - 0x401000
        found = od_build._called_starts(FakePe(), {0x401000}, {})
        self.assertEqual(found, {0x401000, 0x401010})


if __name__ == "__main__":
    unittest.main()

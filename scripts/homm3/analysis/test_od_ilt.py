"""Matching release symbols and COFF first occurrences with SoD jumps."""
import unittest

from homm3.analysis.od_ilt import collision_bounds, debug_name, first_externals


class DebugName(unittest.TestCase):
    def test_global_operator(self):
        self.assertEqual(debug_name("??8@YIHABU_GUID@@0@Z"), "??8@YAHABU_GUID@@0@Z")
        self.assertEqual(debug_name("??H@YI?AUtype_3d_point@@U0@Utype_2d_vector@@@Z"),
                         "??H@YA?AUtype_3d_point@@U0@Utype_2d_vector@@@Z")
        self.assertEqual(debug_name("??_U@YIPAXI@Z"), "??_U@YAPAXI@Z")

    def test_stream_operator(self):
        self.assertEqual(debug_name("??5@YIAAVTRawIStream@@AAV0@AAVTObjectType@@@Z"),
                         "??5@YAAAVTRawIStream@@AAV0@AAVTObjectType@@@Z")

    def test_leave_member_and_parameter_types_alone(self):
        for name in ("??5@YAAAVTRawIStream@@AAV0@AAVTObjectType@@@Z",
                     "??8Yields@@QBE_NABV0@@Z", "?value@@YAIVYInput@@@Z"):
            with self.subTest(name=name):
                self.assertEqual(debug_name(name), name)

    def test_callback_in_thiscall_member(self):
        for name in ("??0type_func_button@@QAE@ABUtype_icon_definition@@HP6IHAAUmessage@@@Z@Z",
                     "??0slider@@QAE@HHHHHHP6IXHPAVheroWindow@@@ZW4EGraphics@0@H_N@Z",
                     "?DoDialogDraw@heroWindowManager@@QAEHPAVheroWindow@@P6IHAAUmessage@@@Z2H@Z"):
            with self.subTest(name=name):
                self.assertEqual(debug_name(name), name.replace("P6I", "P6A"))

    def test_callback_and_enclosing_function(self):
        self.assertEqual(debug_name("?Set@@YIXP6IXXZ@Z"), "?Set@@YAXP6AXXZ@Z")
        for name in ("?P6IName@@QAEHXZ", "?f@@YAXPAVP6IName@@@Z", "?f@@YAXP6GXXZ@Z"):
            with self.subTest(name=name):
                self.assertEqual(debug_name(name), name)

    def test_ordinary_symbols(self):
        self.assertEqual(debug_name("?read@@YIXXZ"), "?read@@YAXXZ")
        self.assertEqual(debug_name("?read@Stream@@SIXXZ"), "?read@Stream@@SAXXZ")
        self.assertEqual(debug_name("@read@8"), "_read")


class CollisionOrder(unittest.TestCase):
    def test_definitions_precede_references_and_first_file_wins(self):
        order = first_externals([
            [("called", 0, 0, 2), ("local", 0, 2, 3), ("defined", 0, 3, 2),
             ("later", 0, 4, 2)],
            [("called", 0, 1, 2), ("later", 0, 5, 2), ("other", 0, 4, 2)]
        ])
        self.assertNotIn("local", order)
        self.assertEqual(sorted(order, key=order.get), ["defined", "later", "called", "other"])

    def test_exclude_the_probe_and_rule_out_both_ends(self):
        # The Chinese TCP reader follows an adventure-manager definition
        # and precedes an overview definition. Neither endpoint can tie.
        positions = {245: 2, 246: 72, 247: 86}
        chain = [(245, 184), (246, 184), (247, 186)]
        self.assertEqual(collision_bounds(chain, 246, 7124, positions), (185, 185))

    def test_reverse_insertion_order_permits_ties(self):
        chain = [(5089, 3539), (5091, 3539)]
        positions = {5089: 140, 5090: 72, 5091: 32}
        self.assertEqual(collision_bounds(chain, 5090, 7123, positions), (3539, 3539))
        # If both neighbours entered earlier, no spelling at that first
        # use can satisfy the slot. The interval stays explicitly empty.
        positions[5089] = 60
        self.assertEqual(collision_bounds(chain, 5090, 7123, positions), (3540, 3539))

    def test_missing_first_occurrence_does_not_constrain_a_tie(self):
        chain = [(3, 4), (7, 9)]
        self.assertEqual(collision_bounds(chain, 5, 20, {3: 0, 7: 8}), (4, 9))
        self.assertEqual(collision_bounds(chain, 5, 20, {3: 0, 5: 1}), (5, 9))
        self.assertEqual(collision_bounds(chain, 8, 20, {7: 0, 8: 8}), (10, 19))

"""Calling conventions used to compare release symbols with SoD jumps."""
import unittest

from homm3.analysis.od_ilt import debug_name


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

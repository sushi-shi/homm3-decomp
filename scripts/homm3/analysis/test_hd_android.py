"""HD Android symbols: demangled-signature splitting and origin classes."""
import unittest

from homm3.analysis import hd_android as hd


class SignatureTest(unittest.TestCase):
    def test_method_params_and_const(self):
        sig = hd.signature("CSpriteFrame::Clip(int&, int&, int, bool, bool) const")
        self.assertEqual(sig.qualified, "CSpriteFrame::Clip")
        self.assertEqual(sig.params, ["int&", "int&", "int", "bool", "bool"])
        self.assertTrue(sig.const)
        self.assertEqual(sig.template_return, "")

    def test_template_function_return_and_nested_commas(self):
        sig = hd.signature("bool load_vector<long>(void*, std::vector<long, "
                           "std::allocator<long> >&)")
        self.assertEqual(sig.qualified, "load_vector<long>")
        self.assertEqual(sig.template_return, "bool")
        self.assertEqual(sig.params, ["void*", "std::vector<long, std::allocator<long> >&"])

    def test_no_params_and_operator(self):
        self.assertEqual(hd.signature("widget::OnSetFocus()").params, [])
        sig = hd.signature("NewSMapHeader::operator=(NewSMapHeader const&)")
        self.assertEqual(sig.qualified, "NewSMapHeader::operator=")


class OriginTest(unittest.TestCase):
    def test_origins(self):
        self.assertEqual(hd.origin_of("advManager::Open", "_ZN10advManager4OpenEi"), "game")
        self.assertEqual(hd.origin_of("std::vector<army*>::push_back", "_ZNSt6vector"),
                         "runtime")
        self.assertEqual(hd.origin_of("AndroidSocialManager::connect", "_ZN20A"), "port")
        self.assertEqual(hd.origin_of("skNetPlay::Send", "_ZN9skNetPlay4SendEv"), "port")
        self.assertEqual(hd.origin_of("unsigned int*", "_ZTIPj"), "runtime")
        self.assertEqual(hd.origin_of("gpAdvManager", "gpAdvManager"), "game")


if __name__ == "__main__":
    unittest.main()

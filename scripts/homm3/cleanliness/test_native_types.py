"""Pure tests for homm3 native-types: shapes, differences and rewrites."""
import unittest

from homm3.cleanliness import native_types as nt


class ShapeTest(unittest.TestCase):
    def test_spellings(self):
        s = nt.parse_spelling("class army const *")
        self.assertEqual((s["base"], s["kind"], s["cv"], s["ind"]),
                         ("army", "record", [["const"], []], ["*"]))
        self.assertEqual(nt.parse_spelling("unsigned")["base"], "unsigned int")
        self.assertEqual(nt.parse_spelling("long int")["base"], "long")
        self.assertEqual(nt.parse_spelling("signed char")["base"], "signed char")
        self.assertEqual(nt.parse_spelling("enum TArtifact")["kind"], "enum")
        self.assertEqual(nt.parse_spelling("char [255]")["ind"], ["[255]"])
        self.assertIsNone(nt.parse_spelling("void (__cdecl *)(int)"))

    def test_differences(self):
        p = nt.parse_spelling
        self.assertEqual(nt.differences(p("long"), p("int"), signature=True),
                         [("integer", "long vs int")])
        self.assertEqual(nt.differences(p("char const *"), p("char *"), signature=True),
                         [("const", "layer 0: const vs -")])
        # top-level cv of a by-value parameter is not part of the signature
        self.assertEqual(nt.differences(p("int"), p("int const"), signature=True), [])
        self.assertEqual(nt.differences(p("int"), p("int const"), signature=False),
                         [("const", "layer 0: - vs const")])
        self.assertEqual(nt.differences(p("bool"), p("unsigned char"), signature=True), [])
        self.assertEqual(nt.differences(p("enum E"), p("int"), signature=True), [])
        self.assertEqual(nt.differences(p("army &"), p("army *"), signature=True)[0][0],
                         "indirection")
        self.assertEqual(nt.differences(p("char [255]"), p("char [256]"), signature=False), [])

    def test_rewrite(self):
        p = nt.parse_spelling
        self.assertEqual(nt.rewrite("int ", p("int"), p("long"), True), "long ")
        self.assertEqual(nt.rewrite("char*", p("char *"), p("char const *"), True), "const char*")
        self.assertEqual(nt.rewrite("const army *", p("army const *"), p("army *"), True),
                         "army *")
        self.assertIsNone(nt.rewrite("DWORD", p("DWORD"), p("long"), True))
        # an array's extent follows the name; only the element is respelled
        self.assertEqual(nt.rewrite("int ", p("int [5]"), p("long [5]"), False),
                         "long ")
        self.assertEqual(nt.rewrite("const long ", p("long const [4]"), p("int const [4]"), False),
                         "const int ")
        # bool positions keep our base, only the cv layers follow the native
        self.assertEqual(nt.rewrite("bool*", p("bool *"), p("unsigned char const *"), True),
                         "const bool*")


if __name__ == "__main__":
    unittest.main()

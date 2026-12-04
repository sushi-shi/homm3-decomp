"""VC6 DATA spellings derived from Clang's Microsoft-ABI names."""
import unittest

from homm3.core import msvc_names


class DataNameTests(unittest.TestCase):
    def test_reference_to_const_uses_vc6_storage_class(self):
        # cl 12.00 defines and imports every global reference with `A`;
        # Clang writes the referent's const (`B`).
        self.assertEqual(
            msvc_names.data('?g_spellTraits@@3AAY0FB@$$CBUSSpellTraits@@B',
                            internal=False, decorated=True),
            '?g_spellTraits@@3AAY0FB@$$CBUSSpellTraits@@A')
        self.assertEqual(
            msvc_names.data('?x@C@@2AAY01$$CBHB', internal=False, decorated=True),
            '?x@C@@2AAY01$$CBHA')

    def test_non_reference_storage_class_is_kept(self):
        for name in ('?g_generalText@@3PBVTTextResource@@B',
                     '?g_videoGameState@@3AAHA',
                     '?g_count@@3HB'):
            self.assertEqual(
                msvc_names.data(name, internal=False, decorated=True), name)


class AnonymousNamespaceTests(unittest.TestCase):
    """`?%<path><number>@` becomes `?A0x<digest of the tree path>@`."""

    @staticmethod
    def scope(name):
        import hashlib
        return "?A0x" + hashlib.sha256(name.encode()).hexdigest()[:16] + "@"

    def test_the_identity_is_the_tree_path_below_the_checkout(self):
        for spelled, tree in (
                ("Z:\\home\\x\\src\\hero.cpp", "src/hero.cpp"),
                ("C:\\Dev\\Heroes 3 Exp 2\\src\\ResourceManager\\resourcemanager.cpp",
                 "src/ResourceManager/resourcemanager.cpp"),
                # a checkout below a directory named src: the last one counts
                ("Z:\\home\\src\\tree\\src\\Game\\hero.cpp", "src/Game/hero.cpp"),
                # the reconstructed vendor sources are sources too
                ("Z:\\home\\src\\tree\\vendor\\victor\\victor.cpp",
                 "vendor/victor/victor.cpp")):
            self.assertEqual(msvc_names.anonymous_namespaces(f"?g@?%{spelled}123@@3HA"),
                             f"?g@{self.scope(tree)}@3HA", spelled)

    def test_a_pristine_vendor_source_and_a_header_keep_their_scope(self):
        for spelled in ("Z:\\tree\\vendor\\zlib-1.1.3\\inflate.cpp",
                        "Z:\\tree\\include\\hero.h"):
            name = f"?g@?%{spelled}123@@3HA"
            self.assertEqual(msvc_names.anonymous_namespaces(name), name)


if __name__ == '__main__':
    unittest.main()

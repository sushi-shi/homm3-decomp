"""VC6 DATA spellings derived from Clang's Microsoft-ABI names."""
import unittest

from homm3.core import msvc_names


class DataNameTests(unittest.TestCase):
    def test_reference_storage_class_repeats_the_reference_cv(self):
        # cl 12.00 gives a reference variable its reference type's own cv
        # modifier as the storage class; Clang writes the referent's const.
        # A reference to an array of const elements is `AA`: storage `A`.
        self.assertEqual(
            msvc_names.data('?g_spellTraits@@3AAY0FB@$$CBUSSpellTraits@@B',
                            internal=False, decorated=True),
            '?g_spellTraits@@3AAY0FB@$$CBUSSpellTraits@@A')
        self.assertEqual(
            msvc_names.data('?x@C@@2AAY01$$CBHB', internal=False, decorated=True),
            '?x@C@@2AAY01$$CBHA')
        # A reference to a const pointer is `AB`: storage `B`, as VC6
        # emits the editors' text references (`const char* const& kXxxStr`).
        for name in ('?kAboutMapEditorStr@SHelpMenuText@@3ABQBDB',
                     '?kUnknownStr@@3ABQBDB'):
            self.assertEqual(msvc_names.data(name, internal=False, decorated=True), name)
            self.assertEqual(
                msvc_names.data(name[:-1] + 'A', internal=False, decorated=True), name)

    def test_non_reference_storage_class_is_kept(self):
        for name in ('?g_generalText@@3PBVTTextResource@@B',
                     '?g_videoGameState@@3AAHA',
                     '?g_count@@3HB',
                     # A function-local static: its function's signature
                     # holds `@@0AB...` (a const armyGroup& parameter), which
                     # is not the variable's own storage.
                     '?defense_estimates@?1??AI_value_of_combat@@YIJPBVhero@@'
                     '0ABVarmyGroup@@PBVtown@@PAVNewmapCell@@@Z@4PANA'):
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
                ("Z:\\home\\src\\tree\\vendor\\victor-4.12\\victor.cpp",
                 "vendor/victor-4.12/victor.cpp")):
            self.assertEqual(msvc_names.anonymous_namespaces(f"?g@?%{spelled}123@@3HA"),
                             f"?g@{self.scope(tree)}@3HA", spelled)

    def test_a_pristine_vendor_source_and_a_header_keep_their_scope(self):
        for spelled in ("Z:\\tree\\vendor\\zlib-1.1.3\\inflate.cpp",
                        "Z:\\tree\\include\\hero.h"):
            name = f"?g@?%{spelled}123@@3HA"
            self.assertEqual(msvc_names.anonymous_namespaces(name), name)


class LocalStaticRankTests(unittest.TestCase):
    """Same-named statics of one function keep their declaration ranks."""

    F = "_?x@?{}??f@@YAHH@Z@4HA"

    def test_clang_numbers_the_same_named_statics_by_declaration(self):
        # clang's scope number is the declaration rank plus one (measured:
        # `?1?` .. `?9?`, `?L@` for the tenth, `?BA@` for the fifteenth)
        for clang, expected in (("?x@?1??f@@YAHH@Z@4HA", "_?x@?1??f@@YAHH@Z@4HA"),
                                ("?x@?2??f@@YAHH@Z@4HA", "_?x@?1??f@@YAHH@Z@4HA$DECL2"),
                                ("?x@?L@??f@@YAHH@Z@4HA", "_?x@?1??f@@YAHH@Z@4HA$DECL10"),
                                ("?x@?BA@??f@@YAHH@Z@4HA", "_?x@?1??f@@YAHH@Z@4HA$DECL15")):
            self.assertEqual(msvc_names.data(clang, internal=True, decorated=True), expected)

    def test_sibling_scopes_of_one_function_stay_distinct(self):
        outer, inner = self.F.format("1"), self.F.format("BP@")
        masked = msvc_names.mask_names([inner, outer])
        self.assertEqual(masked, {outer: "_?x@?1??f@@YAHH@Z@4HA",
                                  inner: "_?x@?1??f@@YAHH@Z@4HA$DECL2"})
        # mask alone still folds them: a raw name does not carry its rank
        self.assertEqual(msvc_names.mask(inner), msvc_names.mask(outer))

    def test_the_same_name_in_two_functions_is_two_families(self):
        f, g = "_?last@?1??f@@YIHXZ@4JA", "_?last@?M@??g@@YIHXZ@4JA"
        self.assertEqual(msvc_names.mask_names([f, g]),
                         {f: "_?last@?1??f@@YIHXZ@4JA", g: "_?last@?1??g@@YIHXZ@4JA"})

    def test_scope_numbers_shifted_by_a_constant_name_the_same_objects(self):
        # a block added above both statics moves every cl number; the ranks hold
        retail = [self.F.format("1"), self.F.format("EB@"), self.F.format("FA@")]
        shifted = [self.F.format("5"), self.F.format("EF@"), self.F.format("FE@")]
        self.assertEqual([msvc_names.mask_names(retail)[n] for n in retail],
                         [msvc_names.mask_names(shifted)[n] for n in shifted])

    def test_a_ranked_spelling_survives_masking_and_discrimination(self):
        ranked = "_?x@?1??f@@YAHH@Z@4HA$DECL2"
        self.assertEqual(msvc_names.mask(ranked), ranked)
        self.assertEqual(msvc_names.mask_names([ranked]), {ranked: ranked})
        self.assertEqual(msvc_names.mask(msvc_names.discriminate(ranked, 0x10, internal=True)),
                         ranked)
        self.assertEqual(msvc_names.decl_rank(ranked + "$RVA10"), 2)
        self.assertEqual(msvc_names.with_rank("_x$S", 3), "_x$DECL3$S")
        self.assertEqual(msvc_names.with_rank(ranked, 1), "_?x@?1??f@@YAHH@Z@4HA")

    def test_equal_spellings_are_ordered_only_by_definition(self):
        tie = self.F.format("3")
        ranks, ambiguous = msvc_names.local_static_ranks(
            [("a", tie, (1, 4)), ("b", tie, (1, 0)), ("c", self.F.format("M@"), None)])
        self.assertEqual((ranks, ambiguous), ({"b": 1, "a": 2, "c": 3}, set()))
        ranks, ambiguous = msvc_names.local_static_ranks([("a", tie, None), ("b", tie, None)])
        self.assertEqual(ambiguous, {"a", "b"})

    def test_guards_and_other_names_take_no_rank(self):
        guards = ["_?$S1@?1??f@@YAHH@Z@4EA", "_?$S2@?M@??f@@YAHH@Z@4EA"]
        ranks, _ambiguous = msvc_names.local_static_ranks((n, n, None) for n in guards)
        self.assertEqual(ranks, {})
        self.assertEqual(msvc_names.mask_names(["?g@@3HA"]), {"?g@@3HA": "?g@@3HA"})

    def test_anonymous_namespace_names_are_unchanged(self):
        name = "?g@?%Z:\\tree\\vendor\\zlib-1.1.3\\inflate.cpp123@@3HA"
        self.assertEqual(msvc_names.mask_names([name]), {name: msvc_names.mask(name)})
        local = "_?s@?M@??f@?%Z:\\tree\\include\\hero.h7@@YAXXZ@4HA"
        self.assertEqual(msvc_names.mask_names([local])[local],
                         msvc_names.mask(local))


if __name__ == '__main__':
    unittest.main()

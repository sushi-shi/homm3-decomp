"""A shared source read by another image: only its VA_AT claims count."""
import tempfile
import unittest
from pathlib import Path
from unittest import mock

from homm3.core import common
from homm3.retail_labels import source

SHARED = """\
VA(0x0055ee50, 0x76)
VA_AT(h3maped, 0x004b3c4e, 0x61)
MAC_ADDRESS(0x253c60, 0x6c)
TRiverPlacementOp::TRiverPlacementOp(TAbstractMap* newAdapter)
    : TRiverOp(newAdapter)
{
}

VA_COMPGEN(0x0055eed0, 0x21, SCALAR_DELETING_DTOR, TRiverPlacementOp)

VA_AT(h3ccmped, 0x00401000, 0x10)
VA_AT(h3maped, 0x004b3d3c, 0x5b)
TRiverEraseOp::TRiverEraseOp(TAbstractMap* newAdapter)
{
}

DATA(0x0069E5D0)
TRmgLinePatternTable g_rmgRiverPatternTable(13, DATA_COMPGEN(0x00641140, kPatterns, "x"));
"""


class ImageViewTest(unittest.TestCase):
    def test_a_unit_of_the_manifest_without_a_fragment_is_a_known_unit(self):
        # h3ccmped compiles src/ResourceManager/bitmap816.cpp, which carries no VA_AT claim
        # for it and so has no fragment; a unit's name need not be its
        # source's stem.
        units = [{"unit": "bitmap816", "source": "src/ResourceManager/bitmap816.cpp"},
                 {"unit": "CampaignEditor", "source": "src/CampaignEditor/Campaign Editor.cpp"}]
        known = {"Campaign"}
        self.assertEqual(source.unknown_units(
            ["Campaign", "bitmap816", "CampaignEditor", "Campaign Editor"], known, units), [])
        self.assertEqual(source.unknown_units(["advmgr", "Campaign"], known, units), ["advmgr"])

    def test_image_reads_only_its_own_va_at_claims_at_unchanged_offsets(self):
        view = source.image_view(SHARED, "h3maped")
        self.assertEqual(len(view), len(SHARED))
        self.assertEqual(view.count("\n"), SHARED.count("\n"))
        self.assertNotIn("0x0055ee50", view)
        self.assertNotIn("VA_COMPGEN", view)
        self.assertNotIn("DATA", view)
        self.assertNotIn("0x00401000", view)
        heads = [line.split(",")[0].replace(" ", "") for line in view.splitlines()
                 if line.lstrip().startswith("VA(")]
        self.assertEqual(heads, ["VA(0x004b3c4e", "VA(0x004b3d3c"])
        # the game reads the file as written: VA_AT is no VA() site
        self.assertEqual(len(source.macro_invocations(
            source.mask_lexical_noise(SHARED), source.VA_HEAD_RE)), 1)

    def test_image_reads_only_its_own_compgen_claims(self):
        text = ("VA_COMPGEN(0x0044d340, 0x16, STATIC_DTOR, artifactSlotStrings)\n"
                "VA_COMPGEN_AT(h3maped, 0x00403aff, 0x16, STATIC_DTOR, artifactSlotStrings)\n"
                "VA_COMPGEN_AT(h3ccmped, 0x00402e1f, 0x16, STATIC_DTOR, artifactSlotStrings)\n")
        view = source.image_view(text, "h3maped")
        self.assertEqual(len(view), len(text))
        sites = source.macro_invocations(source.mask_lexical_noise(view),
                                         source.VA_COMPGEN_HEAD_RE)
        self.assertEqual([[a.strip() for a in args] for _s, _e, args, _r in sites],
                         [["0x00403aff", "0x16", "STATIC_DTOR", "artifactSlotStrings"]])
        # the game reads only its own VA_COMPGEN
        self.assertEqual(len(source.macro_invocations(
            source.mask_lexical_noise(text), source.VA_COMPGEN_HEAD_RE)), 1)

    def test_a_claim_naming_no_pinned_image_is_an_error(self):
        # a typo would otherwise be blanked for every image, read by none
        for text in ("VA_AT(h3mapd, 0x004b3c4e, 0x61)\nvoid f()\n{\n}\n",
                     "VA_COMPGEN_AT(game, 0x00403aff, 0x16, STATIC_DTOR, s)\n"):
            with self.subTest(text=text):
                with self.assertRaisesRegex(ValueError, "line 1: .* not another pinned image"):
                    source.image_view(text, "h3maped")
                with tempfile.TemporaryDirectory() as tmp:
                    path = Path(tmp) / "widget.cpp"
                    path.write_text(text)
                    # the game, which reads the file as written, refuses it too
                    with self.assertRaises(SystemExit):
                        source.scan_file(path, {0x1000}, [])

    def test_scan_binds_each_va_at_claim_to_its_own_declarator(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "rmg_river.cpp"
            path.write_text(SHARED)
            functions = {0x4b3c4e - common.IMAGE_BASE, 0x4b3d3c - common.IMAGE_BASE}
            with mock.patch.object(source, "shared_image_source", return_value=True), \
                    mock.patch("homm3.core.paths.image_key", return_value="h3maped"):
                rows = source.scan_file(path, functions, [])
        self.assertEqual([(r["rva"] + common.IMAGE_BASE, r["size"], r["name"], r["dtor"])
                          for r in rows],
                         [(0x4b3c4e, 0x61, "TRiverPlacementOp_TRiverPlacementOp", False),
                          (0x4b3d3c, 0x5b, "TRiverEraseOp_TRiverEraseOp", False)])

    def test_another_images_source_it_compiles_is_shared(self):
        # The campaign editor compiles the map editor's
        # src/Editor/TownTypeTraits.cpp; its VA_COMPGEN_AT(h3ccmped, ...)
        # claims are the campaign editor's, the file's VA()s the map editor's.
        borrowed = "src/Editor/TownTypeTraits.cpp"
        path = common.HOMM3_DIR / borrowed
        units = {"units.toml": [{"source": "src/Game/artifact.cpp"}],
                 "units.h3ccmped.toml": [{"source": borrowed}],
                 "units.h3maped.toml": [{"source": borrowed}]}
        for image, shared in (("h3ccmped", True), ("h3maped", False)):
            with self.subTest(image=image):
                source._game_sources.cache_clear()
                source._borrowed_sources.cache_clear()
                try:
                    with mock.patch("homm3.core.paths.image_key", return_value=image), \
                            mock.patch("homm3.core.paths.is_game", return_value=False), \
                            mock.patch.dict("os.environ", {"HOMM3_IMAGE": image}), \
                            mock.patch("homm3.manifest.units",
                                       side_effect=lambda manifest: units[Path(manifest).name]):
                        self.assertEqual(source.shared_image_source(path), shared)
                        self.assertEqual(source.image_shared_sources(), [path] if shared else [])
                finally:
                    source._game_sources.cache_clear()
                    source._borrowed_sources.cache_clear()

    def test_a_source_of_an_images_tree_stays_its_own_when_the_game_compiles_it(self):
        # The game links src/Editor/random_object_placer.cpp as a
        # compile-only object. Its VA()s spell the map editor's addresses:
        # for the map editor it is an owned source, not a shared one.
        placer = "src/Editor/random_object_placer.cpp"
        units = {"units.toml": [{"source": "src/Game/artifact.cpp"},
                                {"source": placer, "compare": False}],
                 "units.h3maped.toml": [{"source": placer}, {"source": "src/Game/artifact.cpp"}]}
        source._game_sources.cache_clear()
        source._borrowed_sources.cache_clear()
        try:
            with mock.patch("homm3.core.paths.image_key", return_value="h3maped"), \
                    mock.patch("homm3.core.paths.is_game", return_value=False), \
                    mock.patch.dict("os.environ", {"HOMM3_IMAGE": "h3maped"}), \
                    mock.patch("homm3.manifest.units",
                               side_effect=lambda manifest: units[Path(manifest).name]):
                self.assertFalse(source.shared_image_source(common.HOMM3_DIR / placer))
                self.assertTrue(source.shared_image_source(common.HOMM3_DIR / "src/Game/artifact.cpp"))
                self.assertEqual(source.image_owned_sources(), [common.HOMM3_DIR / placer])
        finally:
            source._game_sources.cache_clear()
            source._borrowed_sources.cache_clear()

    def test_game_declarator_search_skips_a_va_at_line(self):
        text = "VA(0x00401000, 0x10)\nVA_AT(h3maped, 0x00402000, 0x10)\nvoid draw()\n{\n}\n"
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "widget.cpp"
            path.write_text(text)
            rows = source.scan_file(path, {0x1000}, [])
        self.assertEqual([(r["rva"], r["name"]) for r in rows], [(0x1000, "draw")])

    def test_ir_destructor_annotation_ignores_generated_deleting_wrappers(self):
        annotation = '@.str = private constant [27 x i8] c"va:0x004e9740 size:0x4e\\00"\n'
        dtor = "??1Dialog@@UAE@XZ"
        wrappers = ["??_GDialog@@UAEPAXI@Z", "??_EDialog@@UAEPAXI@Z"]
        for names in ([dtor, *wrappers], [*wrappers, dtor], wrappers):
            with self.subTest(names=names):
                entries = ", ".join(f'{{ ptr @"{name}", ptr @.str, ptr null, i32 1, ptr null }}'
                                    for name in names)
                ir = annotation + "@llvm.global.annotations = appending global [" + entries + "]\n"
                self.assertEqual(source.ir_va_names(ir), {0xe9740: dtor} if dtor in names else {})

    def test_ir_names_follow_the_selected_image(self):
        ir = ('@.str = private constant [27 x i8] c"va:0x0055ee50 size:0x76\\00"\n'
              '@.str.1 = private constant [36 x i8] c"va_at:h3maped 0x004b3c4e size:0x61\\00"\n'
              '@.str.2 = private constant [37 x i8] c"va_at:h3ccmped 0x00401000 size:0x10\\00"\n'
              '@llvm.global.annotations = appending global [3 x { ptr, ptr, ptr, i32, ptr }] '
              '[{ ptr, ptr, ptr, i32, ptr } { ptr @"?a@@YAXXZ", ptr @.str, ptr null, i32 1, ptr null }, '
              '{ ptr, ptr, ptr, i32, ptr } { ptr @"?a@@YAXXZ", ptr @.str.1, ptr null, i32 1, ptr null }, '
              '{ ptr, ptr, ptr, i32, ptr } { ptr @"?b@@YAXXZ", ptr @.str.2, ptr null, i32 1, ptr null }]\n')
        self.assertEqual(source.ir_va_names(ir), {0x15ee50: "?a@@YAXXZ"})
        self.assertEqual(source.ir_va_names(ir, "h3maped"), {0xb3c4e: "?a@@YAXXZ"})
        self.assertEqual(source.ir_va_names(ir, "h3ccmped"), {0x1000: "?b@@YAXXZ"})


if __name__ == "__main__":
    unittest.main()

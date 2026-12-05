"""homm3.core.images: image selection and per-image path spelling."""
import os
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

from homm3.core import images

PROJECT = """
[inputs.retail]
name = "retail executable"
path = "build/orig/HEROES3.EXE"

[inputs.dreamcast]
name = "Dreamcast executable"
path = "build/orig/dreamcast/H3.EXE"

[inputs.h3maped]
name = "GOG Complete map editor"
image = true
path = "build/orig/h3maped.exe"
sources = "editor"

[inputs.h3ccmped]
name = "GOG Complete campaign editor"
image = true
path = "build/orig/h3ccmped.exe"
sources = "campaign_editor"
"""


class ImagesTest(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.root = Path(self.tmp.name)
        (self.root / "config").mkdir()
        (self.root / "config/project.toml").write_text(PROJECT)

    def test_each_image_reads_only_its_own_source_trees(self):
        editor = [self.root / "src/editor/GameMap.cpp", self.root / "include/editor/GameMap.h"]
        shared = [self.root / "src/rmg.cpp", self.root / "include/rmg.h"]
        with patch.dict(os.environ, {images.IMAGE_ENV: "game"}):
            self.assertEqual(images.source_dir("h3maped", self.root), "editor")
            self.assertTrue(all(images.foreign(p, self.root) for p in editor))
            self.assertFalse(any(images.foreign(p, self.root) for p in shared))
        with patch.dict(os.environ, {images.IMAGE_ENV: "h3maped"}):
            self.assertFalse(any(images.foreign(p, self.root) for p in editor + shared))

    def test_a_third_image_shares_another_images_tree(self):
        editor = [self.root / "src/editor/Player.cpp", self.root / "include/editor/Player.h"]
        campaign = [self.root / "src/campaign_editor/CampaignDoc.cpp"]
        with patch.dict(os.environ, {images.IMAGE_ENV: "h3ccmped"}):
            self.assertTrue(all(images.foreign(p, self.root) for p in editor))
            self.assertFalse(any(images.foreign(p, self.root) for p in campaign))
        with patch.dict(os.environ, {images.IMAGE_ENV: "h3maped"}):
            self.assertTrue(all(images.foreign(p, self.root) for p in campaign))

    def test_an_explicit_image_overrides_the_selection(self):
        editor = self.root / "src/editor/GameMap.cpp"
        campaign = self.root / "src/campaign_editor/CampaignDoc.cpp"
        with patch.dict(os.environ, {images.IMAGE_ENV: "game"}):
            self.assertFalse(images.foreign(editor, self.root, "h3maped"))
            self.assertTrue(images.foreign(campaign, self.root, "h3maped"))
        root = self.root.resolve()
        self.assertEqual(images.own_trees("h3maped", self.root),
                         (root / "src/editor", root / "include/editor"))
        self.assertEqual(images.own_trees("game", self.root), ())

    def test_a_shared_file_of_an_image_tree_is_the_games(self):
        """The pin's `shared` files stand in the editor's folders and carry
        the game's claims: no image finds them foreign, and the editor does
        not count them among its own."""
        project = PROJECT.replace(
            'sources = "editor"',
            'sources = "editor"\nshared = ["src/editor/rmg.cpp", "include/editor/rmg.h"]')
        (self.root / "config/project.toml").write_text(project)
        for name in ("src/editor/rmg.cpp", "src/editor/GameMap.cpp", "src/hero.cpp",
                     "include/editor/rmg.h", "include/editor/GameMap.h", "include/hero.h",
                     "src/campaign_editor/CampaignDoc.cpp"):
            (self.root / name).parent.mkdir(parents=True, exist_ok=True)
            (self.root / name).touch()
        shared = [self.root / "src/editor/rmg.cpp", self.root / "include/editor/rmg.h"]
        own = self.root / "src/editor/GameMap.cpp"
        for image in ("game", "h3maped", "h3ccmped"):
            self.assertFalse(any(images.foreign(p, self.root, image) for p in shared), image)
            self.assertEqual({images.owner(p, self.root) for p in shared}, {"game"})
        self.assertEqual(images.owner(own, self.root), "h3maped")
        self.assertTrue(images.owned(own, self.root, "h3maped"))
        self.assertFalse(images.owned(shared[0], self.root, "h3maped"))
        self.assertTrue(images.owned(shared[0], self.root, "game"))

        def names(top, image):
            return [p.relative_to(self.root).as_posix()
                    for p in images.own_files(self.root, top, image) if p.is_file()]
        self.assertEqual(names("src", "game"), ["src/editor/rmg.cpp", "src/hero.cpp"])
        self.assertEqual(names("src", "h3maped"), ["src/editor/GameMap.cpp"])
        self.assertEqual(names("include", "h3maped"), ["include/editor/GameMap.h"])
        self.assertEqual(names("include", "game"), ["include/editor/rmg.h", "include/hero.h"])
        self.assertEqual(names("src", "h3ccmped"), ["src/campaign_editor/CampaignDoc.cpp"])

    def test_without_a_shared_list_a_tree_is_all_its_images(self):
        path = self.root / "src/editor/rmg.cpp"
        self.assertEqual(images.shared(self.root), frozenset())
        self.assertEqual(images.owner(path, self.root), "h3maped")
        self.assertTrue(images.foreign(path, self.root, "game"))

    def test_reconstructed_vendor_sources_are_sources(self):
        self.assertTrue(images.is_source("src/hero.cpp"))
        self.assertTrue(images.is_source("src/Game/hero.cpp"))
        self.assertTrue(images.is_source("vendor/victor-4.12/victor.cpp"))
        self.assertFalse(images.is_source("vendor/zlib-1.1.3/inflate.c"))
        self.assertFalse(images.is_source("include/hero.h"))
        self.assertFalse(images.is_source("vendor/victory/x.cpp"))
        (self.root / "src").mkdir()
        self.assertEqual(images.claim_roots(self.root), [self.root / "src"])
        (self.root / "vendor/victor-4.12").mkdir(parents=True)
        (self.root / "vendor/zlib-1.1.3").mkdir()
        self.assertEqual(images.claim_roots(self.root),
                         [self.root / "src", self.root / "vendor/victor-4.12"])
        self.assertEqual(images.claim_roots(self.root, ()), [self.root / "vendor/victor-4.12"])

    def test_only_image_pins_are_images(self):
        self.assertEqual(images.images(self.root), ["game", "h3maped", "h3ccmped"])

    def test_selection_defaults_to_the_game_and_rejects_unknown_keys(self):
        with patch.dict(os.environ, {}, clear=False):
            os.environ.pop(images.IMAGE_ENV, None)
            self.assertEqual(images.selected(self.root), "game")
        with patch.dict(os.environ, {images.IMAGE_ENV: "h3maped"}):
            self.assertEqual(images.selected(self.root), "h3maped")
        with patch.dict(os.environ, {images.IMAGE_ENV: "dreamcast"}):
            with self.assertRaises(RuntimeError):
                images.selected(self.root)

    def test_game_paths_are_unchanged(self):
        for rel in ("build/gen/claims", "build/objdiff/base/x.obj", "config/retail/relocs.tsv",
                    "config/units.toml", "config/match_baseline.tsv",
                    "config/generated_code_baseline.tsv", "build.ninja",
                    "config/link_diff.tsv", "config/link_unplaced.tsv",
                    "config/link_state.tsv", "build/wineprefix"):
            self.assertEqual(images.path(rel, "game"), rel)

    def test_image_paths(self):
        expected = {
            "build/gen/claims": "build/h3maped/gen/claims",
            "build/objdiff": "build/h3maped/objdiff",
            "build/delink": "build/h3maped/delink",
            "config/retail": "config/retail/h3maped",
            "config/retail/relocs.tsv": "config/retail/h3maped/relocs.tsv",
            "config/units.toml": "config/units.h3maped.toml",
            "config/match_baseline.tsv": "config/match_baseline.h3maped.tsv",
            "config/generated_code_baseline.tsv": "config/generated_code_baseline.h3maped.tsv",
            "config/link_diff.tsv": "config/link_diff.h3maped.tsv",
            "config/link_unplaced.tsv": "config/link_unplaced.h3maped.tsv",
            "config/link_state.tsv": "config/link_state.h3maped.tsv",
            "build/exe/h3maped.candidate.exe": "build/h3maped/exe/h3maped.candidate.exe",
            "build.ninja": "build/h3maped/build.ninja",
            # shared state keeps its spelling
            "build/wineprefix": "build/wineprefix",
            "build/orig/h3maped.exe": "build/orig/h3maped.exe",
            "build/generated": "build/generated",
        }
        for rel, want in expected.items():
            self.assertEqual(images.path(rel, "h3maped"), want, rel)

    def test_input_key(self):
        self.assertEqual(images.input_key("game"), "retail")
        self.assertEqual(images.input_key("h3maped"), "h3maped")


if __name__ == "__main__":
    unittest.main()

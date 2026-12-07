"""placements._compgen_names: a shared unit's VA_COMPGEN_AT claims name its `$E`s.

resourcemanager's g_soundHeaderDescriptors initializer is a CRT body only the
map editor scores (the game's slot is the body itself). The game claims no
STATIC_CTOR for it, so only the editor's own VA_COMPGEN_AT can name the `$E`
whose DIR32 fields then place the descriptor table.
"""
from pathlib import Path
from types import SimpleNamespace
import tempfile
import unittest
from unittest import mock

from homm3.census import placements


class OwnCompgenNamesTests(unittest.TestCase):
    def names(self, owner_rows, own):
        seen = []

        def renames(coff, claims):
            seen.extend(claims)
            return {1: claims[0].name} if claims else {}, ()
        coff = SimpleNamespace(symbols={1: SimpleNamespace(name="_$E34")})
        with tempfile.TemporaryDirectory() as tmp:
            obj = Path(tmp) / "resourcemanager.obj"
            obj.write_bytes(b"")
            owner = Path(tmp) / "compgen_claims.tsv"
            if owner_rows is not None:
                owner.write_text("")
            with mock.patch.object(placements, "_owner_compgen", return_value=owner), \
                    mock.patch("homm3.compare.canonicalize.load_compgen_claims",
                               return_value=owner_rows or ()), \
                    mock.patch("homm3.compare.canonicalize.CoffObject", return_value=coff), \
                    mock.patch("homm3.compare.canonicalize._compgen_renames", renames):
                out = placements._compgen_names(obj, "resourcemanager",
                                                "src/resourcemanager.cpp", own)
        return out, [(c.name, c.kind, c.owner) for c in seen]

    def test_an_own_static_constructor_names_the_initializer(self):
        name = "__h3cg$resourcemanager$static_ctor$g_soundHeaderDescriptors"
        out, claims = self.names(None, [(name, "STATIC_CTOR", "g_soundHeaderDescriptors"),
                                        ("__h3cg$resourcemanager$implicit_dtor$basic_ostream",
                                         "IMPLICIT_DTOR", "basic_ostream")])
        self.assertEqual(out, {"_$E34": name})
        # a direct-symbol kind names a COFF symbol already; it is no `$E`
        self.assertEqual(claims, [(name, "STATIC_CTOR", "g_soundHeaderDescriptors")])

    def test_the_owners_claim_is_not_repeated(self):
        name = "__h3cg$artifact$static_dtor$artifactSlotStrings"
        row = SimpleNamespace(name=name, kind="STATIC_DTOR", owner="artifactSlotStrings")
        _out, claims = self.names([row], [(name, "STATIC_DTOR", "artifactSlotStrings")])
        self.assertEqual(claims, [(name, "STATIC_DTOR", "artifactSlotStrings")])


class SourceCompgenClaimsTests(unittest.TestCase):
    """A rename in a shared source reaches the placements even while the
    owner image's generated claims still spell the old names."""

    def test_the_source_names_win_over_a_stale_owner_file(self):
        import os
        from homm3.core import images
        seen_image = []

        def scan(path, functions, problems=None):
            seen_image.append(os.environ.get(images.IMAGE_ENV))
            self.assertIn(0x1234, functions)              # any VA() entry passes
            return [{"channel": "src-VA_COMPGEN", "ckind": "STATIC_CTOR",
                     "owner": "kCastleGenerator1Traits",
                     "name": "__h3cg$TownTypeTraits$static_ctor$kCastleGenerator1Traits"},
                    {"channel": "src-VA", "name": "?f@@YAXXZ"}]
        stale = [SimpleNamespace(name="__h3cg$TownTypeTraits$static_ctor$castleGenerator1",
                                 kind="STATIC_CTOR", owner="castleGenerator1"),
                 SimpleNamespace(name="__h3cg$TownTypeTraits$static_ctor$kCastleGenerator1Traits",
                                 kind="STATIC_CTOR", owner="kCastleGenerator1Traits")]
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / "src").mkdir()
            (root / "src/TownTypeTraits.cpp").write_text("")
            owner_file = root / "compgen_claims.tsv"
            owner_file.write_text("")
            before = os.environ.get(images.IMAGE_ENV)
            with mock.patch.object(placements.paths, "ROOT", root), \
                    mock.patch.object(placements, "_owner_compgen", return_value=owner_file), \
                    mock.patch("homm3.core.images.owner", return_value="h3maped"), \
                    mock.patch("homm3.retail_labels.source.scan_file", scan), \
                    mock.patch("homm3.compare.canonicalize.load_compgen_claims",
                               return_value=stale):
                claims = placements.owner_compgen_claims("TownTypeTraits",
                                                         "src/TownTypeTraits.cpp")
            self.assertEqual(os.environ.get(images.IMAGE_ENV), before)
        self.assertEqual(seen_image, ["h3maped"])
        self.assertEqual(claims, [
            ("__h3cg$TownTypeTraits$static_ctor$kCastleGenerator1Traits", "STATIC_CTOR",
             "kCastleGenerator1Traits"),
            ("__h3cg$TownTypeTraits$static_ctor$castleGenerator1", "STATIC_CTOR",
             "castleGenerator1")])

    def test_a_unit_named_otherwise_than_its_file_keeps_the_unit(self):
        def scan(path, functions, problems=None):
            return [{"channel": "src-VA_COMPGEN", "ckind": "STATIC_DTOR", "owner": "x",
                     "name": "__h3cg$Campaign Editor$static_dtor$x"}]
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / "Campaign Editor.cpp").write_text("")
            with mock.patch.object(placements.paths, "ROOT", root), \
                    mock.patch("homm3.core.images.owner", return_value="h3ccmped"), \
                    mock.patch("homm3.retail_labels.source.scan_file", scan):
                claims = placements.source_compgen_claims("CampaignEditor",
                                                          "Campaign Editor.cpp")
        self.assertEqual(claims, [("__h3cg$CampaignEditor$static_dtor$x", "STATIC_DTOR", "x")])


if __name__ == "__main__":
    unittest.main()

"""OwnerReplay.v1 and map trigger checks without running either game."""

import gzip
from pathlib import Path
import struct
import tempfile
import unittest

import site_replay


class HarvestSiteReplay(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.file = Path(folder.name) / "after.gm1"
        self.pos = 20 | 2 << 16 | 1 << 26
        section = site_replay.SECTION
        key = f"ERA_RuntimeServices.Owner.{self.pos}".encode()
        self.data = (struct.pack("<I", len(section)) + section +
                     struct.pack("<9i", 32, 1, 146, 1, 16, 146, self.pos, -1, 0) +
                     struct.pack("<I", len(key)) + key + struct.pack("<ii", 1, 0))
        self.file.write_bytes(gzip.compress(self.data))
        # One trigger a square to the left and a square up from the corner.
        shape = b"\x04\x02" + bytes(18) + (1 << 38).to_bytes(6, "little") + bytes(7)
        objects = bytes(35) + struct.pack("<BBBH", 21, 3, 1, 0)
        self.blocks = [("?saveObjectType@NewfullMap@@", shape), ("?saveObject@NewfullMap@@", objects)]
        self.rules = {"saved.SiteOwner.7": "1", "saved.SiteReplay.0": "1", "saved.SiteReplay.1": "147",
                      "saved.SiteReplay.2": "8", "saved.SiteReplay.4": "1"}
        self.game = {"map.20.2.1.type": "55"}

    def changes(self):
        return [key for key, _ in site_replay.differences(self.file, 146, self.blocks, self.rules, self.game)]

    def test_separate_native_owner_and_replay_match_the_port(self):
        self.assertEqual(self.changes(), [])
        self.rules["saved.SiteOwner.7"] = "2"
        self.assertEqual(self.changes(), ["site.owner.20/2/1"])

    def test_right_owner_at_the_wrong_step(self):
        self.rules["saved.SiteReplay.1"] = "146"
        self.assertEqual(self.changes(), ["replay.sites.1"])

    def test_owner_without_the_replay(self):
        self.rules = {"saved.SiteOwner.7": "1"}
        self.assertEqual(self.changes(), ["replay.sites.count"])

    def test_reject_incomplete_or_duplicate_native_section(self):
        for blob in (self.data[:70], self.data * 2):
            self.file.write_bytes(gzip.compress(blob))
            with self.assertRaisesRegex(ValueError, "OwnerReplay"):
                self.changes()

    def test_reject_missing_map_object(self):
        self.rules["saved.SiteReplay.2"] = "9"
        with self.assertRaisesRegex(ValueError, "missing map object"):
            self.changes()

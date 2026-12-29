"""A change in a caller, target or translation unit is visible even at the same total."""
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
import measure


class EngineCalls(unittest.TestCase):
    def test_overloads_and_shared_caller_names_keep_their_owners(self):
        def site(file, target, n=1):
            return {"file": file, "caller": "?inspect@@YIXH@Z", "target": target, "count": n}

        # A local helper and the typed dispatcher can have the same readable name.
        hero = "?dispatch@Era@@YIXPAVhero@@@Z"
        event = "?dispatch@Era@@YI_NW4Event@1@PBXIPAXI@Z"
        self.assertEqual(measure.label(hero), measure.label(event))
        a = {"sites": [site("a.cpp", event, 2), site("b.cpp", event), site("b.cpp", hero)]}
        b = {"sites": [site("a.cpp", event), site("b.cpp", event), site("c.cpp", event, 2)]}
        changes = list(measure.site_changes(a, b))
        self.assertEqual([(r["file"], r["target"], r["before"], r["after"]) for r in changes],
                         [("a.cpp", event, 2, 1), ("b.cpp", hero, 1, 0), ("c.cpp", event, 0, 2)])
        self.assertEqual(list(measure.site_changes(a, a)), [])

"""The delink brings existing candidate objects up to date before carving."""
from __future__ import annotations

import contextlib
import io
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

from homm3.build import configure, delink


class BaseObjectRefreshTest(unittest.TestCase):
    def refresh(self, present, rc=0):
        calls = []

        def run_ninja(*units):
            calls.append(units)
            return rc
        stderr = io.StringIO()
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            base = root / "build/objdiff/base"
            base.mkdir(parents=True)
            for unit in present:
                (base / f"{unit}.obj").write_bytes(b"object")
            units = [{"unit": name} for name in ("events", "adventuremapwindow", "hero")]
            with patch.object(delink.common, "HOMM3_DIR", root), \
                    patch.object(delink, "_image_path", side_effect=lambda p: p), \
                    patch.object(configure, "load_manifest", return_value=({}, {}, units)), \
                    contextlib.redirect_stdout(io.StringIO()), \
                    contextlib.redirect_stderr(stderr):
                refreshed = delink.refresh_base_objects(run_ninja)
        return refreshed, calls, stderr.getvalue()

    def test_every_compiled_unit_goes_through_ninja_first(self):
        refreshed, calls, _ = self.refresh(["events", "adventuremapwindow"])
        self.assertEqual(refreshed, ["adventuremapwindow", "events"])
        self.assertEqual(calls, [("adventuremapwindow", "events")])

    def test_missing_objects_are_not_compiled(self):
        self.assertEqual(self.refresh([])[:2], ([], []))

    def test_failed_compile_is_reported_not_fatal(self):
        refreshed, _calls, stderr = self.refresh(["hero"], rc=1)
        self.assertEqual(refreshed, ["hero"])
        self.assertIn("delink again", stderr)

    def test_run_refreshes_objects_before_labels(self):
        order = []
        with patch.object(delink, "refresh_base_objects",
                          side_effect=lambda: order.append("refresh")), \
                patch.object(delink.labels_source, "extract",
                             side_effect=lambda units: order.append("labels") or 1):
            with self.assertRaises(RuntimeError):
                delink.run(["events"])
        self.assertEqual(order, ["refresh", "labels"])


if __name__ == "__main__":
    unittest.main()

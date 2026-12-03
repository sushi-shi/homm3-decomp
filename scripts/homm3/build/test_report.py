"""objdiff reports leave out units whose objects do not exist yet."""
import io
import json
from contextlib import redirect_stderr
from pathlib import Path
import subprocess
import tempfile
import unittest

from homm3.build import report


def project(root: Path, *present: str) -> None:
    units = []
    for name in ("adler32", "victor_jpeg", "rmg"):
        units.append({"name": name, "base_path": f"./normalized/base/{name}.obj",
                      "target_path": f"./normalized/target/{name}.c.obj"})
    for kind, suffix in (("base", ".obj"), ("target", ".c.obj")):
        (root / "normalized" / kind).mkdir(parents=True, exist_ok=True)
        for name in present:
            (root / "normalized" / kind / f"{name}{suffix}").write_bytes(b"")
    (root / "objdiff.json").write_text(json.dumps({"build_base": False, "units": units}))


class ReportTest(unittest.TestCase):
    def test_complete_project_runs_in_place(self):
        calls = []
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            project(root, "adler32", "victor_jpeg", "rmg")
            report.generate(root, run=lambda args, **kw: calls.append((args, kw))
                            or subprocess.CompletedProcess(args, 0, "", ""))
        self.assertEqual(calls[0][0], ['objdiff-cli', 'report', 'generate', '-o', 'report.json'])

    def test_unit_without_objects_is_left_out_and_named(self):
        seen = {}

        def fake(args, cwd, **kw):
            seen["args"] = args
            seen["config"] = json.loads((Path(args[args.index("-p") + 1]) / "objdiff.json").read_text())
            return subprocess.CompletedProcess(args, 0, "", "")

        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            project(root, "adler32", "rmg")
            err = io.StringIO()
            with redirect_stderr(err):
                out = report.generate(root, run=fake)
            self.assertEqual(out, root / "report.json")
            names = [u["name"] for u in seen["config"]["units"]]
            self.assertEqual(names, ["adler32", "rmg"])
            self.assertTrue(all(Path(u["base_path"]).is_absolute() for u in seen["config"]["units"]))
            self.assertEqual(seen["args"][-1], str((root / "report.json").resolve()))
            self.assertIn("victor_jpeg", err.getvalue())
            self.assertFalse(seen["config"]["build_base"])

    def test_failure_still_raises(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            project(root, "adler32", "victor_jpeg", "rmg")
            with self.assertRaises(RuntimeError):
                report.generate(root, run=lambda args, **kw: subprocess.CompletedProcess(args, 1, "", "boom"))


if __name__ == "__main__":
    unittest.main()

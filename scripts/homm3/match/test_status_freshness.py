"""Score writes must reject both stale comparison copies and unbuilt sources."""
import contextlib
import io
import json
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest
from unittest.mock import patch

from homm3.build.normalized_freshness import write_stamp
from homm3.match import status


class FreshnessTest(unittest.TestCase):
    def setUp(self):
        self.root = Path(self.enterContext(tempfile.TemporaryDirectory()))
        self.enterContext(patch.object(status, "OBJDIFF_DIR", self.root))
        self.enterContext(patch.object(status.common, "HOMM3_DIR", self.root))
        self.enterContext(contextlib.redirect_stderr(io.StringIO()))
        self.raw = self.root / "raw.obj"
        self.raw.write_bytes(b"old object")
        self.objects = []
        for side in ("base", "target"):
            path = self.root / "normalized" / side / "unit.obj"
            path.parent.mkdir(parents=True)
            path.write_bytes(b"normalized object")
            write_stamp(path, {"raw": self.raw})
            self.objects.append(path)
        (self.root / "objdiff.json").write_text(json.dumps({"units": [{
            "base_path": str(self.objects[0]), "target_path": str(self.objects[1])}]}))

    def test_raw_edit_rejected_before_objdiff_or_ledger_write(self):
        status.require_fresh_comparisons()
        self.raw.write_bytes(b"rebuilt object")
        with patch.object(status.subprocess, "run") as run:
            with self.assertRaises(SystemExit):
                status.refresh_report()
            run.assert_not_called()
        with patch.object(status, "require_built_sources"), \
                patch.object(status, "write_baseline") as write:
            with self.assertRaises(SystemExit):
                status.cmd_update({})
            write.assert_not_called()

    def test_missing_or_unstamped_target_is_not_a_fresh_report(self):
        self.objects[1].with_name("unit.obj.stamp.json").unlink()
        with self.assertRaises(SystemExit):
            status.require_fresh_comparisons()
        self.objects[1].unlink()
        with self.assertRaises(SystemExit):
            status.require_fresh_comparisons()

    @unittest.skipUnless(shutil.which("ninja"), "requires Ninja")
    def test_ninja_detects_source_header_and_command_changes_without_building(self):
        source, header = self.root / "source", self.root / "header"
        source.write_text("source")
        header.write_text("header")
        graph = "rule copy\n  command = cp source object\nbuild object: copy source | header\nbuild objects: phony object\n"
        (self.root / "build.ninja").write_text(graph)
        subprocess.run(["ninja", "objects"], cwd=self.root, check=True, capture_output=True)
        status.require_built_sources()
        for path in (source, header, self.root / "build.ninja"):
            with self.subTest(path=path.name):
                path.write_text(graph.replace("cp source object", "cp -f source object")
                                if path.name == "build.ninja" else "edited")
                with patch.object(status, "write_baseline") as write:
                    with self.assertRaises(SystemExit):
                        status.cmd_update({})
                    write.assert_not_called()
                self.assertEqual((self.root / "object").read_text(), "source")
                if path.name != "build.ninja":
                    path.write_text(path.name)
                    subprocess.run(["ninja", "objects"], cwd=self.root, check=True, capture_output=True)

    def test_invalid_subcommand_does_not_generate_a_report(self):
        with patch.object(status, "refresh_report") as report:
            self.assertEqual(status.main(["show"]), 2)
            report.assert_not_called()

    def test_no_work_does_not_depend_on_ninjas_human_message(self):
        result = subprocess.CompletedProcess([], 0, "notice: using Ninja wrapper\n", "")
        with patch.object(status.subprocess, "run", return_value=result) as run:
            status.require_built_sources()
            marker = run.call_args.kwargs["env"]["NINJA_STATUS"]
            result.stdout = marker + "copy source object\n"
            with self.assertRaises(SystemExit):
                status.require_built_sources()

    @unittest.skipUnless(shutil.which("ninja"), "requires Ninja")
    def test_read_only_views_show_last_report_and_name_unbuilt_units(self):
        # Read-only views used to refuse outright while any unit had a
        # pending edit, so agents parsed report.json by hand (4,005 reads).
        # They now show the last measured report, never regenerate it from
        # pre-edit objects, and name the lagging unit and its fast build.
        (self.root / "source").write_text("before merge")
        (self.root / "build.ninja").write_text(
            "rule cl\n  command = cp source compiled\n  description = VC6 $unit\n"
            "build compiled: cl source\n  unit = hero\nbuild objects: phony compiled\n")
        subprocess.run(["ninja", "objects"], cwd=self.root, check=True, capture_output=True)
        (self.root / "source").write_text("after merge")
        status.require_fresh_comparisons()
        report_path = self.root / "report.json"
        report_path.write_text(json.dumps({"units": [{"name": "hero", "functions": [
            {"name": "f", "fuzzy_match_percent": 50.0, "size": 4}]}]}))
        for argv, command in (([], "cmd_summary"), (["functions", "unit"], None)):
            stderr = io.StringIO()
            with self.subTest(argv=argv), patch.object(status, "refresh_report") as report, \
                    patch.object(status, "REPORT", report_path), \
                    patch.object(status, "load_baseline", return_value={}), \
                    patch.object(status, "function_rvas", return_value={}), \
                    patch.object(status, "cmd_summary", return_value=0) as summary, \
                    contextlib.redirect_stderr(stderr), \
                    contextlib.redirect_stdout(io.StringIO()):
                self.assertEqual(status.main(argv), 0)
                report.assert_not_called()
                if command:
                    self.assertEqual(summary.call_args.args[1], {"hero": "unbuilt changes"})
                self.assertIn("1 unit(s) with unbuilt changes: hero.", stderr.getvalue())
                self.assertIn("homm3 build --fast hero", stderr.getvalue())

    @unittest.skipUnless(shutil.which("ninja"), "requires Ninja")
    def test_writing_and_judging_commands_still_reject_unbuilt_source(self):
        (self.root / "source").write_text("before merge")
        (self.root / "build.ninja").write_text(
            "rule cl\n  command = cp source compiled\n  description = VC6 $unit\n"
            "build compiled: cl source\n  unit = hero\nbuild objects: phony compiled\n")
        subprocess.run(["ninja", "objects"], cwd=self.root, check=True, capture_output=True)
        (self.root / "source").write_text("after merge")
        for argv, advice in ((["update"], "1 unit(s) are stale (hero). "
                                          "Run `homm3 build --fast` (all units) first"),
                             (["update", "--write-readme"], "Run `homm3 build --fast` (all units)"),
                             (["check"], "homm3 build --fast hero")):
            stderr = io.StringIO()
            with self.subTest(argv=argv), patch.object(status, "refresh_report") as report, \
                    patch.object(status, "write_readme") as readme, \
                    contextlib.redirect_stderr(stderr):
                with self.assertRaises(SystemExit):
                    status.main(argv)
                report.assert_not_called()
                readme.assert_not_called()
                self.assertIn(advice, stderr.getvalue())

    def test_update_refuses_a_stale_comparison_of_any_unit(self):
        config = json.loads((self.root / "objdiff.json").read_text())
        config["units"][0]["name"] = "hero"
        (self.root / "objdiff.json").write_text(json.dumps(config))
        self.raw.write_bytes(b"rebuilt object")
        stderr = io.StringIO()
        with patch.object(status, "pending_build_edges", return_value=(0, "")), \
                patch.object(status, "refresh_report") as report, \
                contextlib.redirect_stderr(stderr), self.assertRaises(SystemExit):
            status.main(["update"])
        report.assert_not_called()
        self.assertIn("1 unit(s) are stale (hero). Run `homm3 build --fast` (all units) first",
                      stderr.getvalue())

    def test_stale_comparison_names_the_fast_build_of_its_unit(self):
        # The advice used to be a full `homm3 build` (224 failures).
        config = json.loads((self.root / "objdiff.json").read_text())
        config["units"][0]["name"] = "hero"
        (self.root / "objdiff.json").write_text(json.dumps(config))
        self.raw.write_bytes(b"rebuilt object")
        self.assertEqual(list(status.comparison_problems_by_unit()), ["hero"])
        stderr = io.StringIO()
        with contextlib.redirect_stderr(stderr), self.assertRaises(SystemExit):
            status.require_fresh_comparisons()
        self.assertIn("run `homm3 build --fast hero`", stderr.getvalue())

    def _two_units(self):
        """hero (the test's unit) and town, whose own raw input goes stale."""
        town_raw = self.root / "town-raw.obj"
        town_raw.write_bytes(b"old town")
        town = []
        for side in ("base", "target"):
            path = self.root / "normalized" / side / "town.obj"
            path.write_bytes(b"normalized town")
            write_stamp(path, {"raw": town_raw})
            town.append(path)
        config = json.loads((self.root / "objdiff.json").read_text())
        config["units"][0]["name"] = "hero"
        config["units"].append({"name": "town", "base_path": str(town[0]),
                                "target_path": str(town[1])})
        (self.root / "objdiff.json").write_text(json.dumps(config))
        return town_raw

    def test_named_unit_build_requires_only_its_own_units_fresh(self):
        # `homm3 --image K build --fast UNIT` used to refuse because every
        # OTHER unit went stale when a tool input changed.
        self._two_units().write_bytes(b"rebuilt town")
        self.assertEqual(list(status.require_fresh_comparisons(units={"hero"})), ["town"])
        report = self.root / "report.json"
        report.write_text(json.dumps({"units": []}))
        stderr = io.StringIO()
        with patch("homm3.build.report.generate", return_value=report) as generate, \
                contextlib.redirect_stderr(stderr):
            self.assertEqual(status.refresh_report(units={"hero"}), {"units": []})
        generate.assert_called_once()
        self.assertIn("1 other unit(s) have stale comparison objects (town)",
                      stderr.getvalue())
        self.assertIn("homm3 build --fast town", stderr.getvalue())

    def test_named_unit_build_still_refuses_its_own_stale_unit(self):
        self._two_units()
        self.raw.write_bytes(b"rebuilt hero")
        stderr = io.StringIO()
        with patch("homm3.build.report.generate") as generate, \
                contextlib.redirect_stderr(stderr), self.assertRaises(SystemExit):
            status.refresh_report(units={"hero", "town"})
        generate.assert_not_called()
        self.assertIn("homm3 build --fast hero", stderr.getvalue())

    def test_whole_report_still_refuses_any_stale_unit(self):
        self._two_units().write_bytes(b"rebuilt town")
        with patch("homm3.build.report.generate") as generate, \
                self.assertRaises(SystemExit):
            status.refresh_report()
        generate.assert_not_called()
        with self.assertRaises(SystemExit):
            status.require_fresh_comparisons(units=set())

    def test_new_unit_without_a_target_is_told_to_delink(self):
        # A unit new to the manifest has configure's dummy.obj as its target
        # until its first delink; a fast build cannot make one.
        (self.root / "dummy.obj").write_bytes(b"dummy")
        (self.root / "objdiff.json").write_text(json.dumps({"units": [
            {"name": "victor_jpeg", "base_path": str(self.objects[0]),
             "target_path": "./dummy.obj"}]}))
        stderr = io.StringIO()
        with contextlib.redirect_stderr(stderr), self.assertRaises(SystemExit):
            status.require_fresh_comparisons(units={"victor_jpeg"})
        self.assertIn("no retail target yet for victor_jpeg", stderr.getvalue())
        self.assertIn("homm3 delink --unit victor_jpeg", stderr.getvalue())
        self.assertNotIn("not a normalized comparison object", stderr.getvalue())

    def test_fast_build_advice_lists_units_only_while_useful(self):
        self.assertEqual(status.fast_build_advice({"b", "a", None}),
                         "`homm3 build --fast a b`")
        self.assertEqual(status.fast_build_advice({f"u{i}" for i in range(40)}),
                         "`homm3 build --fast`")
        from homm3.core import paths
        with patch.object(paths, "image_key", return_value="h3maped"):
            self.assertEqual(status.fast_build_advice({"a"}),
                             "`homm3 --image h3maped build --fast a`")

    def test_missing_ninja_is_a_clear_error(self):
        stderr = io.StringIO()
        with patch.object(status.subprocess, "run", side_effect=FileNotFoundError("ninja")), \
                contextlib.redirect_stderr(stderr), self.assertRaises(SystemExit):
            status.require_built_sources()
        self.assertIn("ninja not found on PATH", stderr.getvalue())

    def test_pending_units_reads_compile_edges(self):
        marker = "[homm3 pending build edge] "
        units, other = status.pending_units(
            f"{marker}VC6 hero\nnoise\n{marker}VC6 town\n{marker}CONFIGURE\n")
        self.assertEqual(units, {"hero", "town"})
        self.assertEqual(other, ["CONFIGURE"])

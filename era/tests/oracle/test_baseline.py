"""A reference for the Luau pass must cover the whole suite in a single build."""
import json
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

import baseline
import oracle
import outcomes


class Scenarios(unittest.TestCase):
    def test_profiles_and_options_resolve_before_either_game_runs(self):
        folders = [folder for _, folder in baseline.SUITES.values()]
        for folder in [*folders, baseline.HERE / "large"]:
            files = sorted(folder.glob("*.txt"))
            self.assertTrue(files, folder)
            plugin = folder.parent / "original.c" if folder == baseline.SUITES["hotseat"][1] else None
            with patch.object(oracle, "HOTSEAT_PLUGIN", plugin):
                for path in files:
                    with self.subTest(scenario=path):
                        scenario = oracle.read_scenario(path)
                        self.assertTrue(scenario.cases)
                        self.assertEqual(len(scenario.cases), len({case.name for case in scenario.cases}))


class Baseline(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.path = self.root / "example.txt"
        self.path.write_text("map field\nlike common\n", encoding="utf-8")
        self.shared = self.root / "common"
        self.shared.write_text("case a day\nendturn\n", encoding="utf-8")
        self.title = "example / a day"
        self.identity = {"era.pack": "bundle"}
        key = outcomes.capture(self.root / "outcomes", "input", [], {}, pictures=[("menu", "equal")])
        self.row = dict(result="agree", outcome=key, pictures={"equal": 1}, known={}, accepted={"example": 1},
                        frames=[dict(name="menu", verdict="equal", details="")],
                        draws=3, actions=2, dialogs=1, values_changed=1)
        self.report = dict(stored=False, filter="", files=1, files_checked=1, cases={self.title: self.row},
                           inputs=oracle.case_inputs([self.path]), sha256=self.identity, other_checks={}, success=True)

    def verify(self, candidate=False):
        return baseline.check(self.root, [self.path], self.report, self.identity, candidate=candidate)

    def frozen(self):
        self.identity.update({"EraOracle.exe": "game", "EraLuau.dll": "module"})
        report = self.root / "results.json"
        report.write_text(json.dumps(self.report), encoding="utf-8")
        saved = {**self.verify(), "report": oracle.file_hash(report)}
        summary = self.root / "summary.json"
        summary.write_text(json.dumps(dict(success=True, suites={"cases": saved})), encoding="utf-8")
        suites = patch.object(baseline, "SUITES", {"cases": (None, self.root)})
        suites.start()
        self.addCleanup(suites.stop)
        directory = self.root / "cases"
        directory.mkdir()
        (self.root / "outcomes").rename(directory / "outcomes")
        report.rename(directory / "results.json")
        return summary

    def test_reference_hashes_and_inputs(self):
        summary = self.frozen()
        self.assertEqual(baseline.reference(self.root), oracle.file_hash(summary))
        self.shared.write_text("case a day\\nvisit\\n", encoding="utf-8")
        with self.assertRaisesRegex(ValueError, "commands"):
            baseline.reference(self.root)
        (self.root / "cases/results.json").write_text("{}", encoding="utf-8")
        with self.assertRaisesRegex(ValueError, "report changed"):
            baseline.reference(self.root)

    def test_incomplete_or_candidate_reference(self):
        summary = self.frozen()
        valid = json.loads(summary.read_text(encoding="utf-8"))
        for change in (dict(success=False), dict(suites={}), dict(reference="older")):
            summary.write_text(json.dumps({**valid, **change}), encoding="utf-8")
            with self.assertRaisesRegex(ValueError, "passing reference"):
                baseline.reference(self.root)
        valid["suites"]["cases"]["draws"] += 1
        summary.write_text(json.dumps(valid), encoding="utf-8")
        with self.assertRaisesRegex(ValueError, "counts"):
            baseline.reference(self.root)

    def test_recordings_use_the_correct_observer(self):
        for kind in ("oracle", "hotseat"):
            (self.root / kind / "runs").mkdir(parents=True)
        self.assertEqual(baseline.recordings(None), dict.fromkeys(baseline.SUITES))
        with patch.dict("os.environ", {"ERA_ORACLE_RECORDINGS": "previous"}):
            environments = baseline.recordings(self.root)
        for suite, env in environments.items():
            kind = "hotseat" if suite == "hotseat" else "oracle"
            self.assertEqual(Path(env["ERA_ORACLE_RECORDINGS"]), self.root.resolve() / kind / "runs")

    def test_missing_hotseat_inputs_fail_before_play(self):
        (self.root / "oracle/runs").mkdir(parents=True)
        with self.assertRaisesRegex(ValueError, "hotseat"):
            baseline.recordings(self.root)

    def test_expanded_input_and_result_must_match(self):
        result = self.verify()
        self.assertEqual((result["cases"], result["pictures"], result["accepted"]), (1, {"equal": 1}, 1))
        self.shared.write_text("case a day\nendturn\nendturn\n", encoding="utf-8")
        with self.assertRaisesRegex(ValueError, "commands"):
            self.verify()

    def test_complete_comparison_needed(self):
        for key, value in [("filter", "day"), ("stored", True), ("files_checked", 0), ("files", 2),
                           ("other_checks", {"startup": "failed"}), ("cases", {}), ("sha256", {"era.pack": "old"})]:
            previous = self.report[key]
            self.report[key] = value
            with self.subTest(key=key), self.assertRaises(ValueError):
                self.verify()
            self.report[key] = previous

    def test_only_completed_candidate_differences_go_to_outcome_review(self):
        self.report["success"] = False
        self.row.update(result="differ", first="changed rule")
        with self.assertRaisesRegex(ValueError, "changed rule"):
            self.verify()
        self.assertEqual(self.verify(True)["agreement_with_era"], 0)
        self.row.update(result="unplayed", first="could not start")
        with self.assertRaisesRegex(ValueError, "could not start"):
            self.verify(True)

    def test_errors_cannot_be_approved_as_rule_changes(self):
        self.row.update(result="differ", errors=["port error (1): invalid action"])
        with self.assertRaisesRegex(ValueError, "invalid action"):
            self.verify(True)

    def test_unusable_frames_cannot_be_approved_as_rule_changes(self):
        for verdict in ("invalid", "empty"):
            self.row.update(result="differ", first="changed frame", pictures={verdict: 1})
            with self.assertRaisesRegex(ValueError, "damaged or empty"):
                self.verify(True)

    def test_picture_verdicts_require_the_recorded_frame_and_explanation(self):
        self.row["pictures"] = {"accepted": 1}
        with self.assertRaisesRegex(ValueError, "counts disagree"):
            self.verify()
        frame = self.row["frames"][0]
        frame["verdict"] = "accepted"
        with self.assertRaisesRegex(ValueError, "missing reason"):
            self.verify()
        frame["details"] = "verified grouped gold amount"
        self.assertEqual(self.verify()["pictures"], {"accepted": 1})
        frame["name"] = "unrelated picture"
        with self.assertRaisesRegex(ValueError, "differs from outcome"):
            self.verify()

    def test_omitted_picture_log_is_rejected(self):
        self.row.update(frames=[], pictures={})
        with self.assertRaisesRegex(ValueError, "frame count"):
            self.verify()

    def test_different_picture_includes_its_pixel_digest(self):
        frame = dict(name="menu", verdict="differs", details="changed artwork")
        self.row.update(result="differ", frames=[frame], pictures={"differs": 1})
        with self.assertRaisesRegex(ValueError, "differs from outcome"):
            self.verify(True)
        self.row["outcome"] = outcomes.capture(self.root / "outcomes", "input", [], {},
                                               pictures=[("menu", "differs abc")])
        with self.assertRaisesRegex(ValueError, "differs from outcome"):
            self.verify(True)
        self.row["outcome"] = outcomes.capture(self.root / "outcomes", "input", [], {},
                                               pictures=[("menu", "differs " + "c" * 64)])
        self.assertEqual(self.verify(True)["pictures"], {"differs": 1})

    def test_modified_snapshot_is_rejected(self):
        extra = outcomes.capture(self.root / "outcomes", "input", [], {"hero.0.level": 2})
        key = self.row["outcome"]["result"]
        folder = self.root / "outcomes"
        self.assertNotEqual(extra["result"], key)
        (folder / (key + ".json.gz")).write_bytes((folder / (extra["result"] + ".json.gz")).read_bytes())
        with self.assertRaisesRegex(ValueError, "mismatch"):
            self.verify()


if __name__ == "__main__":
    unittest.main()

"""Build-mode controls: full checkpoints refresh targets; iteration preserves them."""
from __future__ import annotations

import contextlib
import io
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

from homm3.build import build, configure, delink, normalize_objs
from homm3.cleanliness import board, loc
from homm3.verify import byte_accounting
from homm3.core import inputs
from homm3.core.nb11 import NB11Error
from homm3.mac import build as mac_build
from homm3.match import banked_rows, single_view, source_ownership, source_inventory, status, verify_va_claims


class BuildModeTest(unittest.TestCase):
    ACCOUNTING = {"totals": {"file": {}}, "initializers": [],
                  "generated_code": {"baseline": [], "runtime": []}}

    def setUp(self):
        directory = self.enterContext(tempfile.TemporaryDirectory())
        self.root = Path(directory)
        self.target = self.root / "build/objdiff/target/cursor.c.obj"
        self.target.parent.mkdir(parents=True)
        self.target.write_bytes(b"existing retail target")
        (self.root / "config").mkdir()
        (self.root / "config/units.toml").write_text(
            '[[unit]]\nunit = "cursor"\n[[unit]]\nunit = "hero"\n')
        self.events = []
        self.mocks = {}
        self.preflight = self.enterContext(patch.object(inputs, "stage_executable"))
        self.enterContext(patch.object(build, "ROOT", self.root))
        self.enterContext(patch.object(status, "REPORT", self.root / "build/objdiff/report.json"))
        self.enterContext(patch.object(status, "overall_line", return_value="report"))
        # The link-diff ceiling reads the staged retail executable.
        self.enterContext(patch.object(build, "_link_diff", return_value=[]))
        # --data banks the compiler-generated verdicts beside the accounting.
        from homm3.verify import generated_code
        self.enterContext(patch.object(generated_code, "write_baseline"))
        self.enterContext(patch.object(generated_code, "stale", return_value=False))
        self.enterContext(contextlib.redirect_stdout(io.StringIO()))
        self.stderr = self.enterContext(contextlib.redirect_stderr(io.StringIO()))

        for name, module, function, result in [
            ("configure", configure, "configure", None),
            ("compile", build, "_run", 0),
            ("link", build, "_link", 0),
            ("delink", delink, "run", 0),
            ("normalize", normalize_objs, "normalize_all", 0),
            ("report", status, "refresh_report", {}),
            ("stale_check", status, "comparison_problems", []),
            ("fingerprints", status, "source_hash_pair", ({}, {})),
            ("fast_max", status, "fast_max_movements", None),
            ("mac", mac_build, "run", []),
            ("history", status, "baseline_history", ''),
            ("check", status, "cmd_check", None),
            ("checkpoint", status, "cmd_update", None),
            ("origins", source_ownership, "read_dc", []),
            ("banked", banked_rows, "run_gate", []),
            ("claims", verify_va_claims, "run_gate", []),
            # The DC_LOC gate reads the staged Dreamcast symbols, which these
            # tests do not stage.
            ("loc", loc, "run_gate", []),
            ("single_view", single_view, "run_gate", []),
            ("ownership", source_ownership, "run_gate", []),
            ("inventory", source_inventory, "run_gate", []),
            ("cleanliness", board, "check_and_roll", []),
            ("data_accounting", byte_accounting, "report", self.ACCOUNTING),
            ("readme", status, "write_readme", None),
        ]:
            def called(*args, _name=name, _result=result, **kwargs):
                self.events.append(_name)
                return _result
            self.mocks[name] = self.enterContext(patch.object(module, function, side_effect=called))

    def test_full_build_refreshes_existing_targets_before_checkpoint(self):
        self.assertEqual(build.main([]), 0)
        self.assertEqual(self.events, ["configure", "compile", "delink", "report",
                                      "fingerprints", "history", "check", "checkpoint", "link", "banked", "claims",
                                      "single_view", "origins", "ownership", "inventory", "loc",
                                      "cleanliness", "readme"])
        self.mocks["compile"].assert_called_once_with("ninja")
        self.mocks["normalize"].assert_not_called()  # delink already normalizes
        self.assertEqual(self.preflight.call_count, 2)  # Windows + Dreamcast only
        self.mocks["mac"].assert_not_called()  # Mac is `homm3 mac build` only
        self.mocks["fingerprints"].assert_called_once_with(only_units=None)
        self.mocks["data_accounting"].assert_not_called()
        self.mocks["readme"].assert_called_once_with(data_accounting=None)
        self.mocks["origins"].assert_called_once_with(include_declarations=True)
        self.mocks["ownership"].assert_called_once_with(origins=[])
        self.mocks["cleanliness"].assert_called_once_with(write=True, dc_origins=[])

    def test_editor_image_build_checks_its_own_cleanliness_board(self):
        from homm3.census import placements
        from homm3.core import paths
        self.enterContext(patch.object(paths, "is_game", return_value=False))
        self.enterContext(patch.object(paths, "image_key", return_value="h3maped"))
        self.enterContext(patch.object(placements, "main", return_value=0))
        self.assertEqual(build.main([]), 0)
        self.assertEqual(self.events[-3:], ["origins", "cleanliness", "readme"])
        self.mocks["origins"].assert_called_once_with(include_declarations=True)
        self.mocks["cleanliness"].assert_called_once_with(
            write=True, dc_origins=[], image="h3maped")

    def test_editor_image_writes_placements_between_compile_and_delink(self):
        from homm3.census import placements
        from homm3.core import paths
        self.enterContext(patch.object(paths, "is_game", return_value=False))
        self.enterContext(patch.object(paths, "image_key", return_value="h3maped"))
        calls = []

        def derive(argv):
            calls.append(argv)
            self.events.append("placements")
            return 0
        self.enterContext(patch.object(placements, "main", side_effect=derive))
        self.assertEqual(build.main(["--write-placements"]), 0)
        self.assertEqual(calls, [["--write"]])
        self.assertEqual(self.events[:4], ["configure", "compile", "placements", "delink"])
        calls.clear()
        self.assertEqual(build.main([]), 0)
        self.assertEqual(calls, [["--check"]])

    def test_full_build_forwards_write_placements_to_each_image(self):
        from homm3.core import images
        self.enterContext(patch.object(images, "images", return_value=["game", "h3maped"]))
        self.enterContext(patch.object(build, "_image_problems", return_value=[]))
        from homm3.init import mfc_sp3
        self.enterContext(patch.object(mfc_sp3, "staged", return_value=True))
        self.assertEqual(build.main(["--write-placements", "-j4"]), 0)
        image_runs = [call.args for call in self.mocks["compile"].call_args_list
                      if "--image" in call.args]
        self.assertEqual(len(image_runs), 1)
        self.assertIn("--write-placements", image_runs[0])
        self.assertEqual(image_runs[0][-2:], ("--", "-j4"))

    def test_editor_image_cleanliness_violation_fails_and_keeps_floors(self):
        from homm3.census import placements
        from homm3.core import paths
        self.enterContext(patch.object(paths, "is_game", return_value=False))
        self.enterContext(patch.object(paths, "image_key", return_value="h3maped"))
        self.enterContext(patch.object(placements, "main", return_value=0))
        self.mocks["cleanliness"].side_effect = lambda **kwargs: [
            "h3maped cleanliness ratchet violated: volatile qualifiers rose 0 -> 1",
            "  include/editor/MapDoc.h:1: volatile bool"]
        self.assertEqual(build.main([]), 1)
        self.mocks["readme"].assert_called_once()
        self.assertIn("cleanliness board (1 violation(s))", self.stderr.getvalue())
        self.mocks["claims"].side_effect = lambda: ["invalid source claim"]
        self.mocks["cleanliness"].reset_mock()
        build.main([])
        self.assertEqual(self.mocks["cleanliness"].call_args.kwargs["write"], False)

    def test_data_opt_in_refreshes_byte_accounting_before_readme(self):
        self.assertEqual(build.main(["--data"]), 0)
        self.assertEqual(self.events[-2:], ["data_accounting", "readme"])
        self.mocks["compile"].assert_called_once_with("ninja")
        self.mocks["readme"].assert_called_once_with(data_accounting=self.ACCOUNTING)

    def test_link_failure_fails_checkpoint_but_keeps_evidence_gates(self):
        self.mocks['link'].side_effect = lambda: 1
        self.assertEqual(build.main(["--data"]), 1)
        self.mocks['claims'].assert_called_once()
        self.mocks['data_accounting'].assert_called_once()
        self.mocks['readme'].assert_called_once()
        self.mocks['cleanliness'].assert_called_once_with(write=False, dc_origins=[])

    def test_unavailable_byte_accounting_fails_without_hiding_other_gates(self):
        self.mocks['data_accounting'].side_effect = ValueError('invalid extent')
        self.assertEqual(build.main(["--data"]), 1)
        self.mocks['claims'].assert_called_once()
        self.mocks['readme'].assert_called_once_with(data_accounting=None)

    def test_missing_dc_evidence_preserves_independent_diagnostics_and_fails(self):
        for error in (inputs.InputError, NB11Error, FileNotFoundError):
            with self.subTest(error=error):
                self.mocks['origins'].side_effect = error('missing DC evidence')
                before = len(self.events)
                self.assertEqual(build.main([]), 1)
                events = self.events[before:]
                for gate in ('banked', 'claims', 'single_view', 'readme'):
                    self.assertIn(gate, events)
                self.mocks['ownership'].assert_not_called()
                self.mocks['cleanliness'].assert_not_called()
                self.assertIn('missing DC evidence', self.stderr.getvalue())
                self.assertIn('floors unchanged', self.stderr.getvalue())

    def test_unreadable_independent_gate_does_not_skip_later_gates(self):
        self.mocks['banked'].side_effect = OSError('unreadable banked evidence')
        self.assertEqual(build.main([]), 1)
        for gate in ('claims', 'single_view', 'ownership', 'readme'):
            self.mocks[gate].assert_called_once()
        self.mocks['cleanliness'].assert_called_once_with(write=False, dc_origins=[])

    def test_missing_pinned_input_fails_before_compile_or_ledger_changes(self):
        self.preflight.side_effect = inputs.InputError("Dreamcast executable missing")
        self.assertEqual(build.main([]), 1)
        self.assertEqual(self.events, [])

    def test_full_build_also_initializes_missing_targets(self):
        self.target.unlink()
        self.assertEqual(build.main([]), 0)
        self.mocks["delink"].assert_called_once_with()

    def test_failed_source_gate_still_refreshes_readme_and_remains_fatal(self):
        self.mocks["claims"].side_effect = lambda: ["invalid source claim"]
        self.assertEqual(build.main([]), 1)
        self.mocks["cleanliness"].assert_called_once_with(write=False, dc_origins=[])
        self.mocks["checkpoint"].assert_called_once()
        self.mocks["readme"].assert_called_once()

    def test_unexplained_dc_body_fails_the_full_checkpoint(self):
        self.mocks['inventory'].side_effect = lambda **kwargs: ['SOURCE-INVENTORY missing DC body']
        self.assertEqual(build.main([]), 1)
        self.mocks['inventory'].assert_called_once_with(origins=[])
        self.mocks['cleanliness'].assert_called_once_with(write=False, dc_origins=[])
        self.assertIn('SOURCE-INVENTORY', self.stderr.getvalue())
        self.assertIn('FAILED gates (details above): source_inventory (1 finding(s))',
                      self.stderr.getvalue())

    def test_fast_build_preserves_targets_and_skips_checkpoint(self):
        self.assertEqual(build.main(["--fast", "cursor"]), 0)
        self.assertEqual(self.events, ["configure", "compile", "normalize", "stale_check",
                                       "configure", "report", "fingerprints", "fast_max"])
        self.mocks["compile"].assert_called_once_with("ninja", "cursor")
        self.assertEqual(self.target.read_bytes(), b"existing retail target")
        self.mocks["delink"].assert_not_called()
        self.mocks["checkpoint"].assert_not_called()
        self.mocks["link"].assert_not_called()
        self.preflight.assert_not_called()
        self.mocks["mac"].assert_not_called()
        # Only the selected unit is normalized and fingerprinted.
        self.mocks["normalize"].assert_called_once_with({"cursor"})
        self.mocks["fingerprints"].assert_called_once_with(only_units={"cursor"})
        self.mocks["fast_max"].assert_called_once_with({}, {"cursor"}, ({}, {}))

    def test_fast_build_renormalizes_everything_when_another_unit_is_stale(self):
        self.mocks["stale_check"].side_effect = lambda context: ["hero.obj is stale"]
        self.assertEqual(build.main(["--fast", "cursor"]), 0)
        self.assertEqual([c.args for c in self.mocks["normalize"].call_args_list],
                         [({"cursor"},), ()])
        self.mocks["report"].assert_called_once_with(None, units={"cursor"})

    def test_fast_build_without_a_unit_keeps_the_complete_pass(self):
        self.assertEqual(build.main(["--fast"]), 0)
        self.mocks["normalize"].assert_called_once_with(None)
        self.mocks["stale_check"].assert_not_called()
        self.mocks["report"].assert_called_once_with(None, units=None)
        self.mocks["fingerprints"].assert_called_once_with(only_units=None)
        self.mocks["fast_max"].assert_called_once_with({}, None, ({}, {}))

    def test_editor_image_named_unit_build_scores_only_its_units(self):
        # The report of a named-unit editor build requires only the named
        # units' comparisons to be fresh; the others are reported as stale.
        from homm3.core import paths
        self.enterContext(patch.object(paths, "is_game", return_value=False))
        self.enterContext(patch.object(paths, "image_key", return_value="h3maped"))
        self.enterContext(patch.object(build, "_image_path", side_effect=lambda p: p))
        self.target.rename(self.target.with_name("cursor.obj"))
        self.assertEqual(build.main(["--fast", "cursor"]), 0)
        self.mocks["normalize"].assert_called_once_with({"cursor"})
        self.mocks["report"].assert_called_once_with(None, units={"cursor"})
        self.mocks["fast_max"].assert_called_once_with({}, {"cursor"}, ({}, {}))
        self.mocks["delink"].assert_not_called()

    def test_editor_fast_build_delinks_missing_targets_for_its_units(self):
        # A new worktree delinks the game only: an editor's first named-unit
        # fast build compiles the units, then delinks, then compares.
        from homm3.core import paths
        self.enterContext(patch.object(paths, "is_game", return_value=False))
        self.enterContext(patch.object(paths, "image_key", return_value="h3maped"))
        self.enterContext(patch.object(build, "_image_path", side_effect=lambda p: p))
        self.target.unlink()
        self.assertEqual(build.main(["--fast", "cursor"]), 0)
        self.assertEqual(self.events[:4], ["configure", "compile", "delink", "normalize"])
        self.mocks["delink"].assert_called_once_with(["cursor"])
        self.mocks["checkpoint"].assert_not_called()
        self.events.clear()
        self.mocks["delink"].reset_mock()
        self.assertEqual(build.main(["--fast"]), 1)
        self.assertEqual(self.events, [])
        self.assertIn("name the units", self.stderr.getvalue())

    def test_fast_build_cannot_silently_bootstrap_a_delink(self):
        self.target.unlink()
        self.assertEqual(build.main(["--fast", "cursor"]), 1)
        self.assertEqual(self.events, [])

    def test_failed_compilation_cannot_delink_from_stale_objects(self):
        self.mocks["compile"].side_effect = lambda *args: 1
        self.assertEqual(build.main([]), 1)
        self.mocks["delink"].assert_not_called()
        self.mocks["report"].assert_not_called()

    def test_failed_delink_cannot_update_checkpoint(self):
        self.mocks["delink"].side_effect = RuntimeError("delink failed")
        with self.assertRaisesRegex(RuntimeError, "delink failed"):
            build.main([])
        self.mocks["report"].assert_not_called()
        self.mocks["checkpoint"].assert_not_called()

    def test_failed_normalization_cannot_report_a_fast_build(self):
        self.mocks["normalize"].side_effect = RuntimeError("normalization failed")
        with self.assertRaisesRegex(RuntimeError, "normalization failed"):
            build.main(["--fast", "cursor"])
        self.mocks["report"].assert_not_called()

    def test_removed_units_prune_cache_even_when_old_raw_objects_remain(self):
        raw = self.root / 'build/objdiff/base'
        raw.mkdir(parents=True)
        normalized = self.root / 'build/objdiff/normalized/base'
        normalized.mkdir(parents=True)
        for name in ('kept', 'removed'):
            (raw / (name + '.obj')).write_bytes(b'raw')
            for suffix in ('.obj', '.obj.stamp.json', '.symbols.tsv'):
                (normalized / (name + suffix)).write_bytes(b'cache')
        with patch.object(delink.common, 'HOMM3_DIR', self.root):
            delink._prune_normalized([{'unit': 'kept'}])
        self.assertEqual({p.name for p in normalized.iterdir()},
                         {'kept.obj', 'kept.obj.stamp.json', 'kept.symbols.tsv'})
        self.assertTrue((raw / 'removed.obj').exists())

    def test_prune_handles_nested_units_and_interrupted_stamp_writes(self):
        for side, obj_suffix in (('base', '.obj'), ('target', '.c.obj')):
            raw = self.root / 'build/objdiff' / side
            normalized = self.root / 'build/objdiff/normalized' / side
            expected = set()
            for unit in ('kept', 'nested/kept', 'removed/kept'):
                obj = raw / (unit + obj_suffix)
                obj.parent.mkdir(parents=True, exist_ok=True)
                obj.write_bytes(b'raw')
                cached = normalized / (unit + obj_suffix)
                cached.parent.mkdir(parents=True, exist_ok=True)
                for file in (cached, cached.with_suffix('.symbols.tsv'),
                             cached.with_name(cached.name + '.stamp.json')):
                    file.write_bytes(b'cache')
                    if not unit.startswith('removed/'):
                        expected.add(file)
            # Both legacy unnamed temps and new identifiable temps are debris.
            for name in ('tmp123abc', 'nested/.stamp-abcd.tmp'):
                (normalized / name).write_bytes(b'incomplete stamp')
            with patch.object(delink.common, 'HOMM3_DIR', self.root):
                delink._prune_normalized([{'unit': 'kept'}, {'unit': 'nested/kept'}])
            self.assertEqual({p for p in normalized.rglob('*') if p.is_file()}, expected)
            self.assertTrue((raw / ('removed/kept' + obj_suffix)).exists())


if __name__ == "__main__":
    unittest.main()

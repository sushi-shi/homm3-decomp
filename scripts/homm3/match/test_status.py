#!/usr/bin/env python3
"""Hermetic tests for cur/max/hist baseline evolution."""
from __future__ import annotations

import contextlib
import io
import unittest
import tempfile
from pathlib import Path
from homm3.match import status
from unittest import mock

from homm3.match.banked_rows import missing_rows, parse_history, selftest
from homm3.match.status import (_canonical_definition_text, _definition_text,
                                MatchRow, checkpoint_drops, checkpoint_events, cmd_check,
                                overall_line, projected_rows, seed_historical_maxima, update_rows)


class ReadmeUniverseTest(unittest.TestCase):
    def test_manifest_rejects_invalid_module_labels(self):
        from homm3.build.configure import load_manifest
        for invalid in ('', '   ', 123, []):
            manifest = {'flags': {'default': []}, 'unit': [
                {'unit': 'cursor', 'source': 'src/cursor.cpp',
                 'flags': 'default', 'module': invalid}]}
            with self.subTest(module=invalid), \
                 mock.patch('homm3.manifest.load', return_value=manifest):
                with self.assertRaisesRegex(SystemExit, 'module must be a nonempty string'):
                    load_manifest()

    def test_explicit_modules_split_game_without_changing_totals(self):
        units = [
            {'unit': 'cursor', 'source': 'src/cursor.cpp'},
            {'unit': 'rmg', 'source': 'src/rmg.cpp', 'module': 'rmg'},
            {'unit': 'rmg_support', 'source': 'src/rmg_support.cpp', 'module': 'rmg'},
            {'unit': 'cspriteframe', 'source': 'src/cspriteframe.cpp', 'module': 'codec'},
            {'unit': 'victor', 'source': 'src/victor.cpp', 'module': 'victor'},
            {'unit': 'adler32', 'source': 'vendor/zlib-1.1.3/adler32.c'},
        ]
        rvas = {(u['unit'], 'f'): 0x1000 + i * 16 for i, u in enumerate(units)}
        ledger = {key: MatchRow(100, 100, 100, rva) for key, rva in rvas.items()}
        summary = ({r: 'target' for r in rvas.values()}, dict.fromkeys(rvas.values(), 10),
                   {'target': (6, 60)})
        with tempfile.TemporaryDirectory() as tmp:
            readme = Path(tmp) / 'README.md'
            # Byte accounting is opt-in; without it the last measured line stays.
            kept = '**Byte accountability:** 7 file bytes unclaimed.'
            readme.write_text(status.RM_START + '\n' + kept + '\n' + status.RM_END + '\n')
            with mock.patch.object(status, 'README_PATH', readme), \
                 mock.patch.object(status, 'load_baseline', return_value=ledger), \
                 mock.patch('homm3.match.universe.summary', return_value=summary), \
                 mock.patch('homm3.build.configure.load_manifest', return_value=({}, {}, units)), \
                 contextlib.redirect_stdout(io.StringIO()):
                status.write_readme()
            text = readme.read_text()
            rows = {line.split('|')[1].strip(): [c.strip() for c in line.split('|')[2:-1]]
                    for line in text.splitlines() if line.startswith('| `')}
            self.assertEqual(rows['`game`'][0:2], ['1', '1 / 1 (100.0%)'])
            self.assertEqual(rows['`rmg`'][0:2], ['2', '2 / 2 (100.0%)'])
            self.assertEqual(rows['`codec`'][0:2], ['1', '1 / 1 (100.0%)'])
            self.assertEqual(rows['`victor`'][0:2], ['1', '1 / 1 (100.0%)'])
            self.assertEqual(rows['`zlib-1.1.3`'][0:2], ['1', '1 / 1 (100.0%)'])
            self.assertIn('- Functions exact: 6 / 6 (100.0%)', text)
            self.assertEqual(text.count(kept), 1)


class ImageLinkLinesTest(unittest.TestCase):
    STATE = ("region\tcount\nretail-code\t1000\ncode-order\t3\ncode-exact\t0\n"
             "section-sizes\t10\nfile:measured\t20261207\n"
             "file:headers:same\t4096\nfile:headers:bytes\t4096\n"
             "file:headers:size\t4096\nfile:headers:candidate\t4096\n"
             "file:.text:same\t900\nfile:.text:bytes\t1000\nfile:.text:size\t1000\n"
             "file:.text:candidate\t1000\nfile:.text:vsize\t990\n"
             "file:.text:candidate-vsize\t980\n"
             "file:file:same\t4996\nfile:file:bytes\t5096\nfile:file:size\t5096\n"
             "file:file:candidate\t5096\n")

    def test_each_image_renders_its_own_file_figures(self):
        from homm3.build.link import LinkLine
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            (root / "config").mkdir()
            (root / "config/link_state.h3maped.tsv").write_text(self.STATE)
            with mock.patch("homm3.core.paths.ROOT", root), \
                 mock.patch("homm3.build.link.retail_line",
                            lambda image=None: LinkLine([], []) if image == "h3maped" else None):
                short, detail = status.image_link_lines("h3maped")
                self.assertEqual(status.image_link_lines("h3ccmped"), ("not built yet", None))
        self.assertEqual(short, "not identical to retail yet. Left to fix: 3 breaks in code "
                                "order; section sizes 10 bytes off in total. Last linked "
                                "2026-12-07; byte figures per section are in the details.")
        self.assertNotIn("in place", short)
        self.assertIn("**Linked executable vs retail** (the candidate linked 2026-12-07)", detail)
        self.assertIn("Function-level scores are above.", detail)
        self.assertIn("| `.text`", detail)
        self.assertIn("990 / 980 (differs)", detail)
        self.assertIn("| whole file", detail)

    def test_game_distinguishes_the_raw_link_from_the_shipped_executable(self):
        from homm3.build.link import LinkLine
        state = self.STATE.replace("order\t3", "order\t0").replace("sizes\t10", "sizes\t0")
        state = state.replace("same\t900", "same\t1000").replace("vsize\t980", "vsize\t990")
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            (root / "config").mkdir()
            (root / "config/link_state.tsv").write_text(state.replace("4996", "5096"))
            with mock.patch("homm3.core.paths.ROOT", root), \
                 mock.patch("homm3.build.link.retail_line", lambda image=None: LinkLine([], [])):
                short, detail = status.image_link_lines()
        self.assertIn("5,096 bytes match the original link", short)
        self.assertIn("`homm3 link`", detail)
        self.assertIn("`homm3 link --post-link`", detail)

    def test_an_image_with_a_line_but_no_file_figures_is_not_measured(self):
        from homm3.build.link import LinkLine
        with tempfile.TemporaryDirectory() as directory, \
             mock.patch("homm3.core.paths.ROOT", Path(directory)), \
             mock.patch("homm3.build.link.retail_line", lambda image=None: LinkLine([], [])):
            self.assertEqual(status.image_link_lines("h3maped"), ("not measured yet", None))


class ImageForcedLineTest(unittest.TestCase):
    """The README line from config/forced_link.<image>.tsv."""
    STATE = ("# generated\nfield\tvalue\ndiffer\t{differ}\ndiffer:headers\t0\n"
             "differ:.text\t{differ}\nrows\t10\nchecksums\t0\nsurvivors\t2\n"
             "size\t4096\nsha256\t00\n")

    def line(self, image: str, text: str | None) -> str | None:
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            (root / "config").mkdir()
            if text is not None:
                (root / f"config/forced_link.{image}.tsv").write_text(text)
            with mock.patch("homm3.core.paths.ROOT", root):
                return status.image_forced_line(image)

    def test_an_identical_forced_link_says_so(self):
        self.assertEqual(
            self.line("h3ccmped", self.STATE.format(differ=0)),
            "Forced link (retail's order imposed on the same objects, "
            "`homm3 --image h3ccmped link --forced`): identical to retail.")

    def test_a_differing_forced_link_counts_its_bytes(self):
        self.assertEqual(
            self.line("h3maped", self.STATE.format(differ=12345)),
            "Forced link (retail's order imposed on the same objects, "
            "`homm3 --image h3maped link --forced`): 12,345 bytes differ from retail.")

    def test_no_state_file_gives_no_line(self):
        self.assertIsNone(self.line("h3maped", None))


class UpdateRowsTest(unittest.TestCase):
    def setUp(self):
        self.enterContext(mock.patch("homm3.match.status.require_built_sources"))

    def test_rva_migrates_history_across_label_promotion(self):
        old = {("unit", "flat_name"): MatchRow(75.0, 90.0, 95.0, 0x1234)}
        rows, stats = update_rows(
            {("unit", "?Decorated@@YAXXZ"): 100.0}, old,
            {("unit", "?Decorated@@YAXXZ"): 0x1234})
        row = rows[("unit", "?Decorated@@YAXXZ")]
        self.assertEqual((row.cur, row.max, row.hist, row.rva),
                         (100.0, 100.0, 100.0, 0x1234))
        self.assertNotIn(("unit", "flat_name"), rows)
        self.assertEqual(stats["migrated"], 1)

    def test_lost_row_identity_cannot_lower_banked_peaks(self):
        key = ("rmg", "canPlaceTreasureGroup")
        previous = {key: MatchRow(96.95, 96.95, 97.5, 0x100, "same")}
        # A stale RVA map makes the label claim another body: update_rows
        # starts a new row, which alone would lower MAX and HIST.
        rows, _ = update_rows({key: 81.10}, previous, {key: 0x200}, {key: "same"})
        self.assertEqual(rows[key].hist, 81.10)
        kept, losses = status.guard_peaks(previous, rows)
        self.assertEqual((kept[key].cur, kept[key].max, kept[key].hist), (81.10, 96.95, 97.5))
        self.assertEqual(len(losses), 1)
        self.assertIn("RVA 0x100 -> 0x200", losses[0])
        allowed, _ = status.guard_peaks(previous, rows, allow_loss=True)
        self.assertEqual(allowed[key], rows[key])
        # An edited source may reset MAX; its HIST still never drops.
        rows, _ = update_rows({key: 81.10}, previous, {key: 0x200}, {key: "edited"})
        kept, losses = status.guard_peaks(previous, rows)
        self.assertEqual((kept[key].max, kept[key].hist), (81.10, 97.5))
        # A legitimate source reset loses nothing.
        rows, _ = update_rows({key: 81.10}, previous, {key: 0x100}, {key: "edited"})
        self.assertEqual(status.guard_peaks(previous, rows)[1], [])

    def test_same_source_dip_never_lowers_max_or_history(self):
        key = ("unit", "function")
        old = {key: MatchRow(98.0, 98.0, 99.0, 0x5678, "same")}
        rows, stats = update_rows(
            {key: 80.0}, old, {key: 0x5678}, {key: "same"})
        self.assertEqual((rows[key].cur, rows[key].max, rows[key].hist),
                         (80.0, 98.0, 99.0))
        self.assertEqual(stats["reset"], 0)

    def test_fast_loop_reports_only_selected_max_movement(self):
        rows = {
            ("cursor", "up"): MatchRow(90, 90, 90, 1, "same"),
            ("cursor", "dip"): MatchRow(100, 100, 100, 2, "same"),
            ("cursor", "reset"): MatchRow(80, 98, 100, 3, "old"),
            ("cursor", "changed"): MatchRow(80, 98, 100, 4, "old"),
            ("cursor", "oldLabel"): MatchRow(70, 70, 70, 5, "same"),
            ("hero", "other"): MatchRow(90, 90, 90, 6, "same"),
        }
        scores = {("cursor", "up"): 100, ("cursor", "dip"): 50,
                  ("cursor", "reset"): 80, ("cursor", "changed"): 75,
                  ("cursor", "newLabel"): 80, ("cursor", "new"): 100,
                  ("hero", "other"): 100}
        hashes = {key: ("new" if key[1] in ("reset", "changed") else "same")
                  for key in scores}
        rvas = {("cursor", "up"): 1, ("cursor", "dip"): 2,
                ("cursor", "reset"): 3, ("cursor", "changed"): 4,
                ("cursor", "newLabel"): 5, ("cursor", "new"): 8,
                ("hero", "other"): 6}
        report = {"units": [{"name": unit, "functions": [
            {"name": fn, "fuzzy_match_percent": value}
            for (owner, fn), value in scores.items() if owner == unit]}
            for unit in ("cursor", "hero")]}
        output = io.StringIO()
        with mock.patch.object(status, "load_baseline", return_value=rows), \
                mock.patch.object(status, "function_rvas", return_value=rvas), \
                mock.patch.object(status, "write_baseline") as write, \
                contextlib.redirect_stdout(output):
            status.fast_max_movements(report, {"cursor", "empty"}, (hashes, {}))
        text = output.getvalue()
        self.assertIn("cursor: 3/6 at MAX 100", text)
        self.assertIn("90.00% -> 100.00% MAX  up [UP]", text)
        self.assertIn("98.00% -> 80.00% MAX  reset [RESET; CUR held", text)
        self.assertIn("98.00% -> 75.00% MAX  changed [CHANGED-CUR;", text)
        self.assertIn("70.00% -> 80.00% MAX  newLabel [UP]", text)
        self.assertIn("new -> 100.00% MAX  new [NEW]", text)
        self.assertIn("empty: no paired functions in report", text)
        self.assertNotIn("dip [", text)
        # a named unit's current-score drop with MAX held is shown, not banked
        self.assertIn("CUR 100.00% -> 50.00% (MAX held)  dip", text)
        self.assertNotIn("hero:", text)
        write.assert_not_called()
        # `homm3 build --fast cursor` fingerprints only cursor; even an
        # unselected unit's edit cannot change the selected projection.
        scoped = {key: value for key, value in hashes.items() if key[0] == "cursor"}
        hashes[("hero", "other")] = "edited"
        for pair in ((hashes, {}), (scoped, {})):
            again = io.StringIO()
            with mock.patch.object(status, "load_baseline", return_value=rows), \
                    mock.patch.object(status, "function_rvas", return_value=rvas), \
                    contextlib.redirect_stdout(again):
                status.fast_max_movements(report, {"cursor", "empty"}, pair)
            self.assertEqual(again.getvalue(), text)

    def test_unscoped_fast_loop_suppresses_unchanged_unit_rows(self):
        key = ("unit", "held")
        report = {"units": [{"name": "unit", "functions": [
            {"name": "held", "fuzzy_match_percent": 50}]}]}
        output = io.StringIO()
        with mock.patch.object(status, "load_baseline", return_value={
                key: MatchRow(100, 100, 100, 1, "same")}), \
                mock.patch.object(status, "function_rvas", return_value={key: 1}), \
                contextlib.redirect_stdout(output):
            status.fast_max_movements(report, None, ({key: "same"}, {}))
        self.assertEqual(output.getvalue(),
                         "[build] no per-function MAX change across this fast build\n")

    def test_summary_uses_projected_max_without_writing_ledger(self):
        report = {"units": [{"name": "unit", "functions": [
            {"name": "held", "size": 10, "fuzzy_match_percent": 20},
            {"name": "edited", "size": 30, "fuzzy_match_percent": 80},
        ]}]}
        old = {("unit", "held"): MatchRow(100, 100, 100, 1, "same"),
               ("unit", "edited"): MatchRow(100, 100, 100, 2, "old")}
        hashes = {("unit", "held"): "same", ("unit", "edited"): "new"}
        with mock.patch("homm3.match.status.load_baseline", return_value=old), \
                mock.patch("homm3.match.status.policy_baseline", side_effect=lambda rows: rows), \
                mock.patch("homm3.match.status.function_rvas", return_value={
                    ("unit", "held"): 1, ("unit", "edited"): 2}), \
                mock.patch("homm3.match.status.write_baseline") as write:
            rows = projected_rows(report, fingerprint_pair=(hashes, {}))
            self.assertEqual(overall_line(report, rows=rows),
                             "MAX 1/2 functions exact (50.0%), 85.00% weighted MAX across 1 unit(s)")
            write.assert_not_called()
        self.assertEqual(old[("unit", "edited")].max, 100)

    def test_source_edit_resets_max_but_never_history(self):
        key = ("unit", "function")
        old = {key: MatchRow(80.0, 98.0, 99.0, 0x5678, "old")}
        rows, stats = update_rows(
            {key: 85.0}, old, {key: 0x5678}, {key: "new"})
        self.assertEqual((rows[key].cur, rows[key].max, rows[key].hist),
                         (85.0, 85.0, 99.0))
        self.assertEqual(stats["reset"], 1)

    def test_unknown_hash_cannot_reset_max(self):
        key = ("unit", "function")
        old = {key: MatchRow(80.0, 98.0, 99.0, 0x5678, "known")}
        rows, stats = update_rows({key: 70.0}, old, {key: 0x5678}, {})
        self.assertEqual((rows[key].cur, rows[key].max, rows[key].hist),
                         (70.0, 98.0, 99.0))
        self.assertEqual(stats["reset"], 0)

    def test_renamed_source_edit_reports_the_same_rva_max_reset(self):
        old_key, new_key = ("old_unit", "old_name"), ("new_unit", "new_name")
        previous = {old_key: MatchRow(80, 98, 100, 0x1234, "old")}
        current, hashes, rvas = {new_key: 85}, {new_key: "new"}, {new_key: 0x1234}
        updated, _ = update_rows(current, previous, rvas, hashes)
        self.assertEqual(updated[new_key].max, 85)
        self.assertEqual(checkpoint_drops(current, hashes, previous, rvas),
                         [(new_key, 98, 100, 85)])
        self.assertEqual(checkpoint_drops(
            current, {new_key: "old"}, previous, rvas), [])

    def test_reused_label_for_another_rva_does_not_report_a_drop(self):
        key = ("unit", "name")
        previous = {key: MatchRow(80, 98, 100, 0x1234, "old")}
        self.assertEqual(checkpoint_drops(
            {key: 70}, {key: "new"}, previous, {key: 0x5678}), [])

    def test_row_rejects_cur_max_hist_invariant_violations(self):
        with self.assertRaisesRegex(ValueError, "CUR .* exceeds MAX"):
            MatchRow(91.0, 90.0, 100.0)
        with self.assertRaisesRegex(ValueError, "MAX .* exceeds HIST"):
            MatchRow(90.0, 100.0, 99.0)

    def test_unchanged_below_max_function_is_not_a_drop(self):
        key = ("unit", "function")
        rows = {key: MatchRow(80.0, 98.0, 99.0, 0x5678, "same")}
        self.assertEqual(
            checkpoint_drops({key: 80.0}, {key: "same"}, rows), [])

    def test_changed_function_is_reported_when_new_max_falls(self):
        # The new implementation resets MAX to its current score. It is a MAX
        # drop even if CUR improved from the previous 80% snapshot.
        key = ("unit", "function")
        rows = {key: MatchRow(80.0, 98.0, 99.0, 0x5678, "old")}
        self.assertEqual(
            checkpoint_drops({key: 85.0}, {key: "new"}, rows),
            [(key, 98.0, 99.0, 85.0)])
        self.assertEqual(checkpoint_drops(
            {key: 99.0}, {key: "new"}, rows), [])

    def test_unchanged_holdout_below_banked_max_is_never_reported(self):
        # NEGATIVE CONTROL for the standing order "we chase MAX, not cur":
        # a row whose own source did not change is silent however far its
        # current score falls below its banked MAX (even to MISSING).
        key = ("unit", "function")
        rows = {key: MatchRow(80.0, 98.0, 99.0, 0x5678, "same")}
        self.assertEqual(
            checkpoint_drops({key: 20.0}, {key: "same"}, rows), [])
        self.assertEqual(
            checkpoint_drops({key: None}, {key: "same"}, rows), [])

    def test_unrelated_dip_with_banked_max_never_fails_check(self):
        touched = ("touched.obj", "improved")
        unrelated = ("unrelated.obj", "collateral")
        previous = {
            touched: MatchRow(90.0, 90.0, 90.0, 0x1000, "touched-old"),
            unrelated: MatchRow(
                98.0, 98.0, 99.0, 0x2000, "unrelated-same"),
        }
        current = {touched: 100.0, unrelated: 80.0}
        report = {
            "units": [
                {"name": unit, "functions": [
                    {"name": fn, "fuzzy_match_percent": value}
                ]}
                for (unit, fn), value in current.items()
            ]
        }

        output = io.StringIO()
        with mock.patch("homm3.match.status.load_baseline",
                        return_value=previous), mock.patch(
                            "homm3.match.status.source_hash_pair",
                            return_value=({
                                touched: "touched-new",
                                unrelated: "unrelated-same",
                            }, {})), contextlib.redirect_stdout(output):
            self.assertEqual(cmd_check(report), 0)

        self.assertEqual(previous[unrelated].max, 98.0)
        self.assertNotIn("unrelated.obj collateral", output.getvalue())
        self.assertIn("unchanged-source CUR dips are never reported",
                      output.getvalue())

    def test_changed_regression_reports_max_drop_and_held_history(self):
        key = ("unit", "function")
        report = {"units": [{"name": "unit", "functions": [{
            "name": "function", "fuzzy_match_percent": 75.0,
        }]}]}
        rows = {key: MatchRow(80.0, 98.0, 99.0, 0x5678, "old")}
        output = io.StringIO()
        with mock.patch("homm3.match.status.load_baseline",
                        return_value=rows), mock.patch(
                            "homm3.match.status.source_hash_pair",
                            return_value=({key: "new"}, {})), \
                contextlib.redirect_stdout(output):
            self.assertEqual(cmd_check(report), 0)
        self.assertIn("CHANGED-CUR SOURCE-EDIT MAX DROP unit function: "
                      "98.00% -> 75.00% (banked CUR 80.00%; "
                      "HIST held at 99.00%)",
                      output.getvalue())

    def test_check_distinguishes_byte_neutral_reset_from_changed_cur(self):
        reset, changed = ("unit", "reset"), ("unit", "changed")
        rows = {reset: MatchRow(80, 98, 100, 1, "old"),
                changed: MatchRow(80, 98, 100, 2, "old")}
        events = checkpoint_events(
            {reset: 80, changed: 85}, {reset: "new", changed: "new"},
            rows, {reset: 1, changed: 2})
        self.assertEqual([event[0] for event in events],
                         ["CHANGED-CUR", "RESET"])

    def test_check_can_compare_with_ref_after_lane_banked(self):
        key = ("unit", "function")
        report = {"units": [{"name": "unit", "functions": [
            {"name": "function", "fuzzy_match_percent": 80}]}]}
        prior = {key: MatchRow(80, 98, 100, 1, "old")}
        output = io.StringIO()
        with mock.patch.object(status, "baseline_at_ref", return_value=prior) as ref, \
                mock.patch.object(status, "load_baseline") as local, \
                mock.patch.object(status, "function_rvas", return_value={key: 1}), \
                contextlib.redirect_stdout(output):
            self.assertEqual(cmd_check(report, fingerprint_pair=({key: "new"}, {}),
                                       baseline_ref="origin/main"), 0)
        ref.assert_called_once_with("origin/main")
        local.assert_not_called()
        self.assertIn("RESET SOURCE-EDIT", output.getvalue())

    def test_unknown_fingerprint_is_not_mistaken_for_an_edit(self):
        key = ("unit", "function")
        rows = {key: MatchRow(80.0, 98.0, 99.0, 0x5678, "known")}
        self.assertEqual(checkpoint_drops({key: 70.0}, {}, rows), [])

    def test_definition_extent_excludes_the_following_function(self):
        from homm3.retail_labels.source import mask_lexical_noise

        raw = ("\nvoid first() { const char *s = \"} not a brace\"; }\n"
               "void second() { return; }\n")
        definition = _definition_text(raw, mask_lexical_noise(raw), 0)
        self.assertEqual(
            definition,
            'void first() { const char *s = "} not a brace"; }')

    def test_source_hash_body_is_stable_across_annotated_redeclaration(self):
        from homm3.retail_labels.source import mask_lexical_noise

        direct = "VA(0x00401000, 4)\ninline long helper(int x) { return x; }\n"
        redeclared = ("inline long helper(int x) { return x; }\n"
                      "VA(0x00401000, 4)\nlong helper(int x);\n")
        direct_after = direct.index(")") + 1
        redeclared_after = redeclared.rindex(")") + 1
        self.assertEqual(
            _canonical_definition_text(
                direct, mask_lexical_noise(direct), direct_after,
                "?helper@@YAJH@Z"),
            _canonical_definition_text(
                redeclared, mask_lexical_noise(redeclared),
                redeclared_after, "?helper@@YAJH@Z"))

    def test_missing_legacy_zero_row_is_retired(self):
        old = {("unit", "obsolete_flat_name"): MatchRow(0.0, 0.0, 0.0)}
        rows, stats = update_rows({}, old, {})
        self.assertEqual(rows, {})
        self.assertEqual(stats["retired"], 1)

    def test_missing_zero_row_outside_census_targets_is_retired(self):
        old = {("unit", "?folded@@YAXXZ"): MatchRow(None, 0.0, 0.0, 0x200),
               ("unit", "?scored@@YAXXZ"): MatchRow(None, 40.0, 40.0, 0x300),
               ("unit", "?kept@@YAXXZ"): MatchRow(None, 0.0, 0.0, 0x400)}
        rows, stats = update_rows({}, old, {}, targets={0x400})
        self.assertEqual(sorted(rows), [("unit", "?kept@@YAXXZ"), ("unit", "?scored@@YAXXZ")])
        self.assertEqual(stats["retired"], 1)

    def test_missing_scored_row_on_library_code_is_retired(self):
        # A game label once placed on a body the runtime map now names (the
        # map editor's ios_base::failure members, banked as overflow_error).
        old = {("artifact", "??1overflow_error@std@@UAE@XZ"):
                   MatchRow(None, 100.0, 100.0, 0x200),
               ("unit", "?handler@@YAXXZ"): MatchRow(None, 40.0, 40.0, 0x300),
               ("unit", "?library@@YAXXZ"): MatchRow(100.0, 100.0, 100.0, 0x500)}
        rows, stats = update_rows({("unit", "?library@@YAXXZ"): 100.0}, old,
                                  {("unit", "?library@@YAXXZ"): 0x500},
                                  targets={0x400}, library={0x200, 0x500})
        # Only the missing library row retires: a scored row outside the
        # targets for another reason, and a measured row, are kept.
        self.assertEqual(sorted(rows), [("unit", "?handler@@YAXXZ"),
                                        ("unit", "?library@@YAXXZ")])
        self.assertEqual(stats["retired"], 1)

    def test_separate_overload_claim_selects_unique_parameter_arity(self):
        from homm3.retail_labels.source import mask_lexical_noise

        raw = ("VA(0x00401000, 4)\nlong helper(int renamed, int other, long& result);\n"
               "long helper(int x, int y) { return x + y; }\n"
               "long helper(int x, int y, long& out) { return out + x + y; }\n")

        def resolve(text):
            return _canonical_definition_text(
                text, mask_lexical_noise(text), text.index(")") + 1,
                "?helper@@YAJHHAAJ@Z")

        body = resolve(raw)
        self.assertEqual(body,
                         "long helper(int x, int y, long& out) { return out + x + y; }")
        self.assertEqual(resolve(raw.replace("return x + y;", "return x - y;")), body)
        self.assertNotEqual(resolve(raw.replace("return out + x", "return out - x")), body)

    def test_separate_same_arity_overloads_remain_unresolved(self):
        from homm3.retail_labels.source import mask_lexical_noise

        raw = ("VA(0x00401000, 4)\nlong helper(int value);\n"
               "long helper(int x) { return x; }\n"
               "long helper(long x) { return x + 1; }\n")
        self.assertIsNone(_canonical_definition_text(
            raw, mask_lexical_noise(raw), raw.index(")") + 1, "?helper@@YAJH@Z"))

    def test_parameter_arity_respects_nested_declarations(self):
        from homm3.match.status import _parameter_arity

        self.assertEqual(_parameter_arity("std::map<int, long>& x, void (*f)(int, int)"), 2)
        self.assertEqual(_parameter_arity("void"), 0)
        self.assertEqual(_parameter_arity(""), 0)
        self.assertIsNone(_parameter_arity("int x = less(1, 2)"))
        self.assertIsNone(_parameter_arity("std::map<int, long"))

    def test_unsupported_overload_cannot_create_false_unique_owner(self):
        from homm3.retail_labels.source import mask_lexical_noise

        raw = ("VA(0x00401000, 4)\nlong helper(int value);\n"
               "long helper(int x) { return x; }\n"
               "long helper(long x = 0) { return x + 1; }\n")
        self.assertIsNone(_canonical_definition_text(
            raw, mask_lexical_noise(raw), raw.index(")") + 1, "?helper@@YAJH@Z"))

    def test_canonical_header_hash_preserves_comment_cleanup_history(self):
        import tempfile
        from pathlib import Path
        from homm3.match import status

        key = ("carrier", "?helper@@YAHXZ")
        with tempfile.TemporaryDirectory() as directory:
            header = Path(directory) / "helper.h"
            header.write_text("VA(0x00401000, 4)\n"
                              "inline int helper() { /* evidence */ return 1; }\n")
            with mock.patch.object(status, "function_rvas", return_value={key: 0x1000}), \
                    mock.patch("homm3.build.configure.load_manifest", return_value=({}, {}, [])), \
                    mock.patch("homm3.retail_labels.headers.claim_files", return_value=[header]):
                legacy = status.source_hashes(legacy=True)
                hashes = status.source_hashes()
                previous = {key: MatchRow(90, 100, 100, 0x1000, legacy[key])}
                migrated = status.migrate_source_hashes(previous, hashes, legacy)
                header.write_text("VA(0x00401000, 4)\n"
                                  "inline int helper()\n{\n    return 1;\n}\n")
                cleaned = status.source_hashes()
                self.assertEqual(hashes, cleaned)
                rows, stats = update_rows({key: 90}, migrated, {key: 0x1000}, cleaned)
                self.assertEqual(rows[key].max, 100)
                self.assertEqual(stats["reset"], 0)
                header.write_text(header.read_text().replace("return 1", "return 2"))
                rows, stats = update_rows({key: 90}, migrated, {key: 0x1000},
                                          status.source_hashes())
                self.assertEqual((rows[key].max, rows[key].hist), (90, 100))
                self.assertEqual(stats["reset"], 1)

    def test_source_hashes_read_candidate_tree_and_filter_units(self):
        import tempfile
        from pathlib import Path
        from homm3.match import status

        function = ("unit", "?function@@YAHXZ")
        helper = ("unit", "?helper@@YAHXZ")
        identities = {function: 0x1000, helper: 0x2000,
                      ("unselected", "?absent@@YAHXZ"): 0x3000}
        units = [{"unit": "unit", "source": "src/unit.cpp"},
                 {"unit": "unselected", "source": "src/absent.cpp"}]
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            (root / "src").mkdir()
            (root / "include").mkdir()
            source = root / "src/unit.cpp"
            header = root / "include/helper.h"
            source.write_text("VA(0x00401000, 4)\nint function() { return 1; }\n")
            header.write_text("VA(0x00402000, 4)\ninline int helper() { return 2; }\n")
            with mock.patch.object(status, "function_rvas", return_value=identities), \
                    mock.patch("homm3.build.configure.load_manifest", return_value=({}, {}, units)):
                old = status.source_hashes(source_root=root, only_units={"unit"})
                self.assertEqual(set(old), {function, helper})
                source.write_text(source.read_text().replace("return 1", "/* note */ return 1"))
                header.write_text(header.read_text().replace("return 2", "return 3"))
                new = status.source_hashes(source_root=root, only_units={"unit"})
                self.assertEqual(old[function], new[function])
                self.assertNotEqual(old[helper], new[helper])

    def test_shared_image_claim_owns_candidate_source_hash(self):
        import tempfile
        from pathlib import Path
        from homm3.match import status

        key = ("unit", "?function@@YAHXZ")
        units = [{"unit": "unit", "source": "src/unit.cpp"}]
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            (root / "src").mkdir()
            (root / "include").mkdir()
            source_file = root / "src/unit.cpp"
            source_file.write_text(
                "VA(0x00401000, 4)\nVA_AT(h3maped, 0x00402000, 4)\n"
                "VA_AT(h3ccmped, 0x00403000, 4)\nint function() { return 1; }\n")
            with mock.patch.object(status, "function_rvas", return_value={key: 0x2000}), \
                    mock.patch("homm3.build.configure.load_manifest", return_value=({}, {}, units)), \
                    mock.patch("homm3.retail_labels.source.shared_image_source", return_value=True), \
                    mock.patch("homm3.core.paths.image_key", return_value="h3maped"):
                before = status.source_hashes(source_root=root)
                self.assertEqual(set(before), {key})
                source_file.write_text(source_file.read_text().replace("return 1", "return 2"))
                after = status.source_hashes(source_root=root)
                self.assertNotEqual(before[key], after[key])
                rows, stats = update_rows(
                    {key: 85}, {key: MatchRow(98, 98, 100, 0x2000, before[key])},
                    {key: 0x2000}, after)
                self.assertEqual((rows[key].max, rows[key].hist), (85, 100))
                self.assertEqual(stats["reset"], 1)
                # The campaign editor has no claim there: it places the same
                # body, found by name, and fingerprints it identically.
                with mock.patch("homm3.core.paths.image_key", return_value="h3ccmped"):
                    self.assertEqual(status.source_hashes(source_root=root), after)

    def test_shared_header_image_claim_owns_its_source_hash(self):
        # include/objecttype.h carries a VA_AT(h3maped, ...) body: editing it
        # must reset that image's MAX like a shared source's claim does.
        import tempfile
        from pathlib import Path
        from homm3.match import status

        key = ("unit", "?helper@@YAHXZ")
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            (root / "include/editor").mkdir(parents=True)
            (root / "config").mkdir()
            (root / "config/project.toml").write_text(
                '[inputs.h3maped]\nimage = true\nsources = "editor"\n'
                '[inputs.h3ccmped]\nimage = true\n')
            header = root / "include/helper.h"
            header.write_text("VA(0x00401000, 4)\nVA_AT(h3maped, 0x00402000, 4)\n"
                              "inline int helper() { return 1; }\n")
            with mock.patch.object(status, "function_rvas", return_value={key: 0x2000}), \
                    mock.patch("homm3.build.configure.load_manifest", return_value=({}, {}, [])), \
                    mock.patch("homm3.core.paths.is_game", return_value=False), \
                    mock.patch("homm3.core.paths.image_key", return_value="h3maped"), \
                    mock.patch.dict("os.environ", {"HOMM3_IMAGE": "h3maped"}):
                before = status.source_hashes(source_root=root)
                self.assertEqual(set(before), {key})
                header.write_text(header.read_text().replace("return 1", "return 2"))
                self.assertNotEqual(before[key], status.source_hashes(source_root=root)[key])
                with mock.patch("homm3.core.paths.image_key", return_value="h3ccmped"), \
                        mock.patch.dict("os.environ", {"HOMM3_IMAGE": "h3ccmped"}):
                    self.assertEqual(status.source_hashes(source_root=root), {})

    def test_missing_positive_history_is_retained(self):
        key = ("unit", "lost")
        rows, _stats = update_rows(
            {}, {key: MatchRow(80.0, 90.0, 95.0, 0x9abc)}, {})
        self.assertEqual(rows[key], MatchRow(None, 90.0, 95.0, 0x9abc))

    def test_missing_unit_with_surviving_source_claim_keeps_its_bank(self):
        key, kept = ("removed_unit", "lost"), ("kept_unit", "present")
        old = MatchRow(80, 90, 100, 0x1234, "same")
        for claim in (key, ("renamed_unit", "new_label")):
            with self.subTest(claim=claim):
                rows, _ = update_rows(
                    {kept: 50}, {key: old}, {claim: 0x1234, kept: 0x5678})
                self.assertEqual(rows[key], MatchRow(None, 90, 100, 0x1234, "same"))
                self.assertEqual(rows[kept].cur, 50)

    def test_legacy_git_peak_seeds_history_not_enforced_max(self):
        key = ("unit", "function")
        rows, recovered = seed_historical_maxima(
            {key: MatchRow(80.0, 80.0, 80.0, 0x1234)}, {key: 100.0})
        self.assertEqual(rows[key], MatchRow(80.0, 80.0, 100.0, 0x1234))
        self.assertEqual(recovered, 1)

    def test_git_peak_seeds_history_by_rva_across_a_rename(self):
        key = ("unit", "new_name")
        rows, recovered = seed_historical_maxima(
            {key: MatchRow(80.0, 80.0, 80.0, 0x1234)}, {0x1234: 99.0})
        self.assertEqual(rows[key], MatchRow(80.0, 80.0, 99.0, 0x1234))
        self.assertEqual(recovered, 1)


class PlacedSourceHashTest(unittest.TestCase):
    """An editor's placed functions (no VA claim) fingerprint their unit
    source's definition, found by decorated name, like a claimed one."""

    UNITS = [{"unit": "unit", "source": "src/unit.cpp"}]

    def hashes(self, root, identities, text, *, image="h3maped", demangled=None):
        (root / "src").mkdir(exist_ok=True)
        (root / "include").mkdir(exist_ok=True)
        (root / "src/unit.cpp").write_text(text)
        with mock.patch.object(status, "function_rvas", return_value=identities), \
                mock.patch("homm3.build.configure.load_manifest",
                           return_value=({}, {}, self.UNITS)), \
                mock.patch("homm3.retail_labels.source.shared_image_source",
                           return_value=True), \
                mock.patch("homm3.core.paths.image_key", return_value=image), \
                mock.patch("homm3.core.undname.demangle",
                           return_value=dict(demangled or {})):
            return status.source_hashes(source_root=root)

    def test_placed_shared_function_hashes_and_resets_on_edit(self):
        key = ("unit", "??0TRequest@@QAE@HH@Z")
        demangled = {key[1]: "public: __thiscall TRequest::TRequest(int,int)"}
        text = ("VA(0x0054BF00, 0x57)\nMAC_ADDRESS(0x250fe0, 0x90) // note\n"
                "TRequest::TRequest(int width, int height)\n"
                "    : m_width(width)\n{\n    m_height = height;\n}\n")
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            before = self.hashes(root, {key: 0x9e000}, text, demangled=demangled)
            self.assertEqual(set(before), {key})
            # Formatting and comments are not an edit.
            same = self.hashes(root, {key: 0x9e000}, text.replace(
                "    m_height", "    // kept\n    m_height"), demangled=demangled)
            self.assertEqual(before, same)
            after = self.hashes(root, {key: 0x9e000}, text.replace(
                "= height", "= height + 1"), demangled=demangled)
            self.assertNotEqual(before[key], after[key])
            rows, stats = update_rows({key: 90}, {key: MatchRow(98, 98, 100, 0x9e000,
                                                                 before[key])},
                                      {key: 0x9e000}, after)
            self.assertEqual((rows[key].max, rows[key].hist), (90, 100))
            self.assertEqual(stats["reset"], 1)
            # The game names its bodies by claim only.
            self.assertEqual(self.hashes(root, {key: 0x14bf00}, "TRequest::TRequest"
                                         "(int a, int b) { }\n", image="game",
                                         demangled=demangled), {})

    def test_unhashed_row_takes_its_hash_with_max_held(self):
        key = ("unit", "?run@@YAHXZ")
        with tempfile.TemporaryDirectory() as directory:
            hashes = self.hashes(Path(directory), {key: 0x1000},
                                 "int run() { return 1; }\n",
                                 demangled={key[1]: "int __cdecl run(void)"})
        rows, stats = update_rows({key: 80}, {key: MatchRow(80, 95, 99, 0x1000, None)},
                                  {key: 0x1000}, hashes)
        self.assertEqual((rows[key].cur, rows[key].max, rows[key].hist), (80, 95, 99))
        self.assertEqual(rows[key].src_hash, hashes[key])
        self.assertEqual(stats["reset"], 0)

    def test_placed_hash_survives_a_later_claim(self):
        key = ("unit", "?draw@TView@@QAEXH@Z")
        demangled = {key[1]: "public: void __thiscall TView::draw(int)"}
        body = "void TView::draw(int x)\n{\n    paint(x);\n}\n"
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            placed = self.hashes(root, {key: 0x2000},
                                 "VA(0x00501000, 4)\n" + body, demangled=demangled)
            claimed = self.hashes(root, {key: 0x2000},
                                  "VA(0x00501000, 4)\nVA_AT(h3maped, 0x00402000, 4)\n"
                                  + body, demangled=demangled)
            self.assertEqual(placed, claimed)

    def test_overloads_need_matching_parameter_types(self):
        copy = ("unit", "??0TItem@@QAE@ABV0@@Z")
        single = ("unit", "??0TItem@@QAE@H@Z")
        reader = ("unit", "?get@TItem@@QBEHXZ")
        writer = ("unit", "?get@TItem@@QAEHXZ")
        demangled = {copy[1]: "public: __thiscall TItem::TItem(class TItem const &)",
                     single[1]: "public: __thiscall TItem::TItem(int)",
                     reader[1]: "public: int __thiscall TItem::get(void) const",
                     writer[1]: "public: int __thiscall TItem::get(void)"}
        text = ("TItem::TItem(int value) : m_value(value) { }\n"
                "TItem::TItem(long a, long b) : m_value(a + b) { }\n"
                "int TItem::get() const { return m_value; }\n"
                "int TItem::get() { return ++m_value; }\n")
        identities = {copy: 0x1000, single: 0x2000, reader: 0x3000, writer: 0x4000}
        with tempfile.TemporaryDirectory() as directory:
            hashes = self.hashes(Path(directory), identities, text, demangled=demangled)
        # The implicit copy constructor is not the user's int constructor.
        self.assertEqual(set(hashes), {single, reader, writer})
        self.assertNotEqual(hashes[reader], hashes[writer])

    def test_thunks_and_foreign_class_bodies_stay_unknown(self):
        thunk = ("unit", "?hasText@TBox@@$4PPPPPPPM@A@BE_NXZ")
        member = ("unit", "?hasText@TBox@@UBE_NXZ")
        other = ("unit", "?show@TOther@@QAEXXZ")
        demangled = {
            thunk[1]: "[thunk]: public: virtual bool __thiscall "
                      "TBox::hasText`vtordisp{-4, 0}'(void) const",
            member[1]: "public: virtual bool __thiscall TBox::hasText(void) const",
            other[1]: "public: void __thiscall TOther::show(void)"}
        text = ("class TBox {\npublic:\n    bool hasText() const { return true; }\n"
                "};\nclass TPanel {\npublic:\n    void show() { }\n};\n")
        identities = {thunk: 0x1000, member: 0x2000, other: 0x3000}
        with tempfile.TemporaryDirectory() as directory:
            hashes = self.hashes(Path(directory), identities, text, demangled=demangled)
        self.assertEqual(set(hashes), {member})
        # The access label belongs to the class: the in-class body's text is
        # the member's own, as a claim above it would extract.
        from homm3.core.cpp_tokens import fingerprint
        self.assertEqual(hashes[member],
                         fingerprint("bool hasText() const { return true; }"))


class BankedRowsTest(unittest.TestCase):
    """The row that leaves the file entirely - the ratchet's blind spot."""

    PATCH = ("+unit\t?banked@@YAXXZ\t83.2927\t83.2927\t83.2927\t0x428f0\n"
             "+unit\t?kept@@YAXXZ\t100.0000\t100.0000\t100.0000\t0x42880\n")

    def test_silently_dropped_row_is_fatal(self):
        history = parse_history(self.PATCH)
        current = {("unit", "?kept@@YAXXZ"):
                   MatchRow(100.0, 100.0, 100.0, 0x42880)}
        self.assertEqual([row[0] for row in missing_rows(history, current,
                                                         set())],
                         [0x428F0])

    def test_same_rva_relabel_is_not_a_loss(self):
        history = parse_history(self.PATCH)
        current = {("unit", "?kept@@YAXXZ"):
                   MatchRow(100.0, 100.0, 100.0, 0x42880),
                   ("unit", "?banked@@YBAXXZ"):  # const-qualified label
                   MatchRow(92.0, 92.0, 92.0, 0x428F0)}
        self.assertEqual(missing_rows(history, current, set()), [])

    def test_waiver_admits_a_deliberate_withdrawal(self):
        history = parse_history(self.PATCH)
        self.assertEqual(missing_rows(history, {}, {0x428F0, 0x42880}), [])

    def test_gate_negative_control_still_passes(self):
        self.assertEqual(selftest(), [])


if __name__ == "__main__":
    unittest.main()

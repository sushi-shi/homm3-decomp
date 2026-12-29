"""Tests of replay comparisons between two ports. No game installation needed."""
from contextlib import redirect_stdout
import io
import json
from pathlib import Path
import struct
import tempfile
import unittest

import oracle
import outcomes


class Ink(unittest.TestCase):
    def test_only_the_opaque_highlight_matches_the_battle_log_color(self):
        tagged = oracle.marked(r"\x03\x07\x07\x08(1)\x1f")
        self.assertEqual(tagged, oracle.marked("{~ffe794ff}(1){~}"))
        for color in ("ffe79400", "ffe795ff", "gold", "00000000"):
            self.assertNotEqual(tagged, oracle.marked("{~" + color + "}(1){~}"))
        self.assertNotEqual(tagged, oracle.marked("{(1)}"))


class RuleState(unittest.TestCase):
    def test_map_start_reads_the_port_save_before_any_erm_import(self):
        team = f"state.{oracle.state_field('InvaderTeam')}.value.0"
        week = f"state.{oracle.state_field('WeekSchedule')}.value.0"
        source = {team: "8", week: "-1"}
        port = {}
        oracle.initial_fields(source, port, {})
        self.assertEqual(port, {team: "0"})
        port.clear()
        oracle.initial_fields(source, port, {"saved.InvaderTeam.0": "7", "saved.WeekSchedule.0": "2"})
        self.assertEqual(port, {team: "7", week: "2"})
        with self.assertRaises(oracle.Problem):
            oracle.initial_fields({"state.0.value.0": "0"}, port, {})

    def test_reads_saved_rules_independently_of_the_original(self):
        writer = "?saveState@Era@@YI_NPAVTAbstractFile@@@Z"
        data = struct.pack("<4sIIIiIi", b"ERAL", 1, 2, 0x0100002a, -2, 0x01ffffff, 5)
        self.assertEqual(oracle.saved_rules([("unrelated", data)]), {})
        self.assertEqual(oracle.saved_rules([(writer, data)]),
                         {"saved.ShrineDay.42": "-2", "saved.ShrineDay.16777215": "5"})

    def test_rejects_truncated_duplicate_or_bad_keys_and_zero_values(self):
        header = struct.pack("<4sII", b"ERAL", 1, 1)
        entry = struct.pack("<Ii", 0x01000000, 1)
        for data in (header[:4], header, header + entry[:-1], header + bytes(8),
                     header + struct.pack("<Ii", 1, 2), header + struct.pack("<Ii", 0xff000001, 2),
                     header + struct.pack("<Ii", 0x01000000, 0),
                     struct.pack("<4sII", b"ERAL", 1, 2) + entry * 2):
            with self.subTest(data=data), self.assertRaises(oracle.Problem):
                oracle.saved_rules([("?saveState@Era@@", data)])


class Results(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.old = Path(tmp.name) / "old"
        self.new = Path(tmp.name) / "new"
        self.save(self.old)

    def save(self, folder, *, roll=10, source="same", state=None, battle=(), text="Train?", success=True, frames=(),
             exports=None):
        section = oracle.Section("visit", draws=[oracle.Draw(1, 100, roll, "owner")],
                                 says=[("caller", ("question", text))], battle=battle)
        result = outcomes.capture(folder / "outcomes", source, [section],
                                  state or {"hero.1.mana": "7", "map.8.8.0.animated": "1"}, pictures=frames, exports=exports)
        data = {"success": success, "files": 1, "files_checked": 1, "other_checks": {},
                "cases": {"field / training": {"result": "agree" if success else "differ", "outcome": result}}}
        (folder / "results.json").write_text(json.dumps(data))

    def test_exported_values_can_change_without_a_dialog_or_save_change(self):
        path = "en/HeroText.json"
        old = {"heroes": [{"name": "Orrin", "specialty": 1}]}
        reordered = {"heroes": [{"specialty": 1, "name": "Orrin"}]}
        changed = {"heroes": [{"specialty": 1, "name": "Fiona"}]}
        self.save(self.old, exports={path: old})
        with redirect_stdout(io.StringIO()):
            self.save(self.new, exports={path: reordered})
            self.assertTrue(outcomes.compare(self.old, self.new))
            for exports in ({}, {"renamed.json": old}, {path: old, "extra.json": []}, {path: changed}):
                self.save(self.new, success=False, exports=exports)
                self.assertFalse(outcomes.compare(self.old, self.new))
            plan = self.old / "changes.json"
            plan.write_text(json.dumps([{"case": "field / training", "path": f"exports.{path}.heroes[0].name",
                                        "before": "Orrin", "after": "Fiona", "reason": "Correct the name."}]))
            self.assertTrue(outcomes.compare(self.old, self.new, plan))
            self.save(self.new, success=False, exports={path: {"heroes": [{"name": "Fiona", "specialty": 2}]}})
            self.assertFalse(outcomes.compare(self.old, self.new, plan))

    def test_standalone_comparison_checks_expanded_port_inputs(self):
        commands = self.old / "field.txt"
        commands.write_text("map field\nlike common\n")
        for folder, answer in ((self.old, 0), (self.new, 1)):
            self.save(folder)
            (self.old / "common").write_text(f"case training\nport-answer {answer}\n")
            report = folder / "results.json"
            data = dict(json.loads(report.read_bytes()), inputs=oracle.case_inputs([commands]))
            report.write_text(json.dumps(data))
        with self.assertRaisesRegex(ValueError, "scenario commands"):
            outcomes.compare(self.old, self.new)

    def test_choices_before_the_map_are_visible_with_identical_saved_state(self):
        def capture(answer):
            sections = oracle.read_records(f"say\t\tdialog\t2\tRestart?\t\t{answer}\nmenu\t10\n")
            value = outcomes.capture(self.new / "outcomes", "same", sections, {})
            return json.loads(outcomes.load(self.new / "outcomes", value["result"]))

        self.assertEqual(list(outcomes.differences(capture("7805"), capture("7806"))),
                         [("events[0].menu_dialogs[0][4]", "7805", "7806")])

    def test_field_layout_cache_does_not_change_map_start(self):
        def capture(extra):
            sections = [oracle.Section("start"), *extra, oracle.Section("draws"), oracle.Section("save start.port.gm1")]
            return outcomes.capture(self.new / "outcomes", "same", oracle.port_start(sections), {})

        fresh = capture([])
        fields = oracle.Section("fields fields.tsv")
        self.assertEqual(fresh, capture([fields]))
        self.assertNotEqual(fresh["result"], capture([oracle.Section("other")])["result"])
        ending = oracle.Section("draws")
        self.assertEqual(oracle.port_start([oracle.Section("start"), fields, ending])[-1], ending)
        fields.draws.append(oracle.Draw(1, 8, 3, "battle"))
        self.assertEqual(oracle.port_start([oracle.Section("start"), fields, ending])[-1], ending)
        self.assertNotEqual(fresh["draws"], capture([fields])["draws"])

    def test_seed_position_changes_the_recorded_inputs_but_not_the_outcome(self):
        def capture(n):
            section = oracle.Section("battle", draws=[oracle.Draw(1, 8, 3, "battle")], seeds=[(n, "9")])
            return outcomes.capture(self.new / "outcomes", "same", [section], {})
        before, after = capture(0), capture(1)
        self.assertNotEqual(before["draws"], after["draws"])
        self.assertEqual(before["result"], after["result"])

    def test_draw_changes_are_reported_separately(self):
        self.save(self.new, roll=11, state={"hero.1.mana": "7", "map.8.8.0.animated": "2"})
        with redirect_stdout(io.StringIO()) as output:
            self.assertTrue(outcomes.compare(self.old, self.new))
        self.assertIn("1 cases have changed draws", output.getvalue())

    def test_changes_to_visible_text_actions_or_state_fail(self):
        for args, field in (({"state": {"hero.1.mana": "6"}}, "hero.1.mana"),
                            ({"battle": [("action", "shoot")]}, "combat.length"),
                            ({"text": "Choose"}, "dialogs[0][1]")):
            with self.subTest(field=field), redirect_stdout(io.StringIO()) as output:
                self.save(self.new, **args)
                self.assertFalse(outcomes.compare(self.old, self.new))
                self.assertIn(field, output.getvalue())

    def test_review_includes_every_field_and_keeps_absence_distinct(self):
        plan = self.old / "changes.json"
        plan.write_text(json.dumps([{"case": "field / training", "path": "state.hero.1.mana",
                                    "before": "7", "reason": "The old field is obsolete."}]))
        self.save(self.new, state={"hero.1.level": "6", "hero.1.extra": None})
        audit = io.StringIO()
        with redirect_stdout(io.StringIO()):
            self.assertFalse(outcomes.compare(self.old, self.new, plan, audit=audit))
        rows = [json.loads(line) for line in audit.getvalue().splitlines()]
        self.assertEqual(len(rows), 3)
        self.assertEqual([row["review"] for row in rows], ["planned", "unexpected", "unexpected"])
        self.assertNotIn("after", rows[0])
        self.assertNotIn("before", rows[2])
        self.assertIsNone(rows[2]["after"])
        with self.assertRaisesRegex(ValueError, "separate"):
            outcomes.compare(self.old, self.old)

    def test_visible_picture_fault_is_not_a_draw_difference(self):
        self.save(self.old, frames=[("window", "equal")])
        with redirect_stdout(io.StringIO()):
            self.save(self.new, frames=[("window", "alike")])
            self.assertTrue(outcomes.compare(self.old, self.new))
            for frames in ([], [("different window", "equal")], [("window", "differs")]):
                self.save(self.new, frames=frames)
                self.assertFalse(outcomes.compare(self.old, self.new))
            path = self.new / "results.json"
            path.write_text(json.dumps(dict(json.loads(path.read_text()), exact_pictures=True)))
            with self.assertRaisesRegex(ValueError, "picture comparison settings"):
                outcomes.compare(self.old, self.new)

    def test_planned_changes_are_exact_and_all_must_apply(self):
        plan = self.old / "changes.json"
        change = {"case": "field / training", "path": "state.hero.1.mana",
                  "before": "7", "after": "6", "reason": "Training costs one point."}
        plan.write_text(json.dumps([change]))
        with redirect_stdout(io.StringIO()) as output:
            self.save(self.new, state={"hero.1.mana": "6"}, success=False)
            self.assertTrue(outcomes.compare(self.old, self.new, plan))
            self.assertIn("1 changed as planned", output.getvalue())
            self.save(self.new, state={"hero.1.mana": "5"})
            self.assertFalse(outcomes.compare(self.old, self.new, plan))
            self.save(self.new, state={"hero.1.mana": "6"}, text="Different")
            self.assertFalse(outcomes.compare(self.old, self.new, plan))
            self.save(self.new)
            with self.assertRaisesRegex(ValueError, "unused changes"):
                outcomes.compare(self.old, self.new, plan)
        for changes in [[change, change], [dict(change, reason="")], [dict(change, pattern="*")], [{}]]:
            plan.write_text(json.dumps(changes))
            with self.subTest(changes=changes), self.assertRaises(ValueError):
                outcomes.compare(self.old, self.new, plan)

    def test_list_length_never_hides_the_new_values(self):
        self.assertEqual(list(outcomes.differences({"numbers": [1]}, {"numbers": [True, None]})), [
            ("numbers.length", 1, 2), ("numbers[0]", 1, True), ("numbers[1]", outcomes.MISSING, None)])
        self.assertFalse(outcomes.same_value(outcomes.MISSING, None))
        self.assertFalse(outcomes.same_value([True], [1]))

    def test_input_and_evidence_are_required(self):
        self.save(self.new, source="other")
        with self.assertRaisesRegex(ValueError, "input changed"):
            outcomes.compare(self.old, self.new)
        self.save(self.new)
        next((self.new / "outcomes").glob("*.json.gz")).write_bytes(b"bad")
        with self.assertRaises(OSError):
            outcomes.compare(self.old, self.new)

    def test_failed_reference_cannot_certify_another_build(self):
        self.save(self.old, success=False)
        self.save(self.new)
        with self.assertRaisesRegex(ValueError, "reference comparison"):
            outcomes.compare(self.old, self.new)


if __name__ == "__main__":
    unittest.main()

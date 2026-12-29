"""Small recording checks, without Wine or an installation of the game."""
import hashlib
import io
import json
import os
from pathlib import Path
import shutil
import struct
import sys
import tempfile
import time
import unittest
from unittest.mock import patch

import oracle
import sandbox


class ScriptProvenance(unittest.TestCase):
    def test_chapter_directories_distinguish_reused_script_names(self):
        maps = [f"Maps/Resources/HC1 - Warlords/{n}/Data/s/HC1.erm" for n in (1, 8)]
        with patch.object(oracle.parity, "sources", return_value=[("WoG", p, "ZVSE") for p in maps]):
            scripts = oracle.Scripts(None)
        scripts.mods = ["WoG"]
        self.assertEqual(scripts.at(r"HC1 - Warlords\1\HC1.erm:2")[1], maps[0])
        self.assertEqual(scripts.at("hc1 - warlords/8/hc1.erm:2<caller")[1], maps[1])
        self.assertIsNone(scripts.at("HC1.erm:2"))
        self.assertIsNone(scripts.at("HC1 - Warlords/9/HC1.erm:2"))

    def test_normal_script_replacement_still_uses_mod_order(self):
        sources = [("base", "a.erm", "ZVSE"), ("mod", "lib/a.erm", "ZVSE")]
        with patch.object(oracle.parity, "sources", return_value=sources):
            scripts = oracle.Scripts(None)
        scripts.mods = ["base", "mod"]
        self.assertEqual(scripts.at(r"Lib\A.erm:1")[:2], ("mod", "lib/a.erm"))
        scripts.mods.reverse()
        self.assertEqual(scripts.at("a.erm:1")[0], "base")

    def test_same_mod_collisions_do_not_overwrite_a_script(self):
        sources = [("base", "a.erm", "ZVSE"), ("base", "lib/a.erm", "ZVSE")]
        with patch.object(oracle.parity, "sources", return_value=sources):
            with self.assertRaisesRegex(oracle.Problem, "ambiguous recording name"):
                oracle.Scripts(None)


class GeneratedMaps(unittest.TestCase):
    def test_start_both_games_on_the_original_generated_map(self):
        with tempfile.TemporaryDirectory() as tmp, patch.object(oracle, "WORK", Path(tmp)):
            original = Path(tmp) / "random-maps/original/252-2-dry-2.h3m"
            name = "generated/" + original.name
            with self.assertRaisesRegex(oracle.Problem, "random_maps.py"):
                oracle.find_map(name)
            original.parent.mkdir(parents=True)
            original.touch()
            self.assertEqual(oracle.find_map(name), original)
            for path in (oracle.HERE / "large").glob("*.txt"):
                scenario = oracle.read_scenario(path)
                self.assertEqual(oracle.find_map(scenario.map), original)
                self.assertEqual(scenario.settings["random"], 1)


class DialogAnswers(unittest.TestCase):
    def test_menu_consumes_answers_before_map_defaults(self):
        record = ("beforemenu\t144\t0\nsay\tentry\tdialog\t1\tNotice\t\t7802\n"
                  "say\tentry\tdialog\t2\tRestart?\t\t7806\n"
                  "say\tentry\tchoose\t2\tOrders?\tStay|Go|\t0\n"
                  "menu\t50\nsay\tstart\tchecks\t2\tRules?\tA|B|\t1\n")
        sections = oracle.read_records(record)
        self.assertEqual(len(sections[0].says), 1)
        self.assertEqual(len(sections[0].menu_dialogs), 3)
        self.assertEqual(oracle.answer_counts(sections, ["30726", "0"]),
                         dict(given=2, menu=2, used=2, unused=0, defaults=1))
        self.assertEqual(oracle.answer_counts(sections, [])["defaults"], 3)
        for old, new in (("7806", "7805"), ("Restart?", "Quit?"), ("Stay|Go|", "Wait|Go|")):
            other = oracle.read_records(record.replace(old, new))
            self.assertEqual(other[0].says, sections[0].says)
            self.assertEqual(len(list(oracle.compare_menu_dialogs(sections[0], other[0]))), 1)
        same = oracle.read_records(record.replace("entry", "other caller"))
        self.assertEqual(list(oracle.compare_menu_dialogs(sections[0], same[0])), [])

    def test_only_questions_during_the_action_consume_answers(self):
        question = "say\t\tdialog\t2\tTake?\t\t7805\n"
        record = ("run\t1\tload base\n" + question + "run\t2\tbegin\nrun\t3\tvisit\n"
                  "say\t\tdialog\t1\tNotice\t\t7802\nsay\t\tdialog\t4\tHint\t\t7802\n"
                  "say\t\twindow\tTest\nrun\t4\tfinish\n" + question)
        action = list(oracle.during(oracle.read_records(record)))
        self.assertEqual(oracle.answer_counts(action, ["30725"]),
                         dict(given=1, menu=0, used=0, unused=1, defaults=0))
        action[0].says.extend(("", ("dialog", mode)) for mode in ("2", "3", "7", "10"))
        self.assertEqual(oracle.answer_counts(action, ["30725"] * 5),
                         dict(given=5, menu=0, used=4, unused=1, defaults=0))


class ObserverFailures(unittest.TestCase):
    def test_errors_survive_menu_and_fall_outside_the_action(self):
        record = ("failed\tmod onMenu: missing\nmenu\nrun\t0\tload sample\nfailed\tmod onLoad: broken\n"
                  "run\t0\tbegin\nrun\t0\tendturn\nrun\t0\tfinish\nfailed\tmod onSave: invalid\n"
                  "say\t\twindow\tno window opened for the clicks of case line 1\n")
        sections = oracle.read_records(record)
        self.assertEqual([s.command for s in oracle.during(sections)], ["endturn"])
        self.assertEqual([error for s in sections for error in s.failed], [
            "mod onMenu: missing", "mod onLoad: broken", "mod onSave: invalid",
            "no window opened for the clicks of case line 1"])

    def test_accepted_pattern_cannot_hide_a_script_failure(self):
        from types import SimpleNamespace
        title = "example / map start"
        message = "known.0: original 1, port 0"
        errors = [oracle.Difference(message, kind="failed")]
        with patch("builtins.print"):
            left, _, _ = oracle.report(SimpleNamespace(name="example"), "map start", errors, "",
                                         [], oracle.Accepted(), 1)
        result = oracle.case_results({title: ([], left)}, SimpleNamespace(evidence={title: {}}))
        self.assertEqual(result["cases"][title]["errors"], [message])


class BattleRecords(unittest.TestCase):
    def test_seed_after_one_draw_restarts_the_stream(self):
        def read(text):
            return oracle.read_records("run\t0\tbattle\n" + text)
        seed = "seed\t9\n"
        draw = "draw\trandom\t1\t8\t3\t004626d4\n"
        once = read(seed + draw)
        self.assertEqual(oracle.compare_seeds(once, read(seed + seed + draw)), [])
        for other in (seed + draw + seed, draw + seed, seed + "run\t1\tbattle\n" + seed + draw,
                      seed + draw + "seed\t13562112\nseed\t10\n"):
            self.assertTrue(oracle.compare_seeds(once, read(other)), other)

    def test_seed_compares_play_despite_clock_driven_combat_fidgets(self):
        def read(*rows):
            return oracle.read_records("run\t0\tbattle\n" + "".join(rows))

        seed = "seed\t9\n"
        roll = "draw\trandom\t0\t100\t3\t"
        first, later = roll + "004961f2\n", "draw\trandom\t0\t9000\t17\t0049624b\n"
        cycle = "?CycleCombatScreen@combatManager@@QAEXXZ"
        frame = roll + cycle + "<?Play@@YAXXZ\n"
        play = roll + "?Play@@YAXXZ<" + cycle + "\n"
        original = read(first, later, play, seed, play, first, seed)
        self.assertFalse(oracle.compare_seeds(original, read(play, seed, frame, play, seed)))
        # A raw count match must not hide a misplaced roll of the same range.
        self.assertTrue(oracle.compare_seeds(original, read(frame, play, play, seed, frame, frame, seed)))
        self.assertTrue(oracle.compare_seeds(read(seed), read(seed, frame, seed)))
        self.assertTrue(oracle.compare_seeds(read(seed), read(roll + "004961f3\n", seed)))

    def test_player_input_is_queued_before_the_battle_without_advancing_the_game(self):
        before = [oracle.Section("view 14 14 0"), oracle.Section("pointer 0 0")]
        inputs = ("playbattle", "battlepoint 770 578 2010 0", "inown")
        battle = oracle.Section("battle 0 5", seeds=[(1, 3974857)])
        original = [*before, battle]
        port = [*before, *(oracle.Section(text) for text in inputs), battle]
        self.assertFalse(oracle.compare_seeds(original, port, inputs))
        self.assertTrue(oracle.compare_seeds(original, port))
        self.assertTrue(oracle.compare_seeds(original, port, inputs[:-1]))
        self.assertTrue(oracle.compare_seeds(original, [*port[:-1], oracle.Section("wait"), battle], inputs))
        self.assertTrue(oracle.compare_seeds(original, [*port[:-1], oracle.Section("battle 0 5", seeds=[(2, 3974857)])], inputs))
        port[3].seeds.append((0, 3974857))
        self.assertTrue(oracle.compare_seeds(original, port, inputs))

    def test_passive_troops_keep_their_luck_after_the_first_action(self):
        def battle(luck):
            return [oracle.Section("battle", battle=[("action", "stack 1 attacks"),
                                                      ("stack 7", f"wolf count=2 luck={luck}")])]
        errors, index, actions = oracle.compare_battles(battle(-1), battle(1))
        self.assertEqual((index, actions), (1, 1))
        self.assertIn("luck original -1, port 1", errors[0])


class ReferenceExceptions(unittest.TestCase):
    def test_artifact_overrun_is_limited_to_the_aliases(self):
        rules = oracle.Accepted()
        found = "common.cpp:3667 (ArtDisabledSet)"
        start = "example / map start"
        table = "tables-wog / the tables"
        self.assertEqual(rules.rule_of(start, "known.0 4 26: original 1, port 0"), found)
        for key in ("0 27", "31", "26 28", "two", "2.subtype"):
            self.assertIsNone(rules.rule_of(start, f"known.{key}: original 1, port 0"))
        self.assertIsNone(rules.rule_of(start, "known.0 26: original 2, port 0"))
        for index in (143, 144, 170, 171):
            self.assertEqual(rules.rule_of(table, f"artifact.{index}.disabled: original 0, port 1"),
                             found if index in (144, 170) else None)
        self.assertIsNone(rules.rule_of(table, "artifact.144.disabled: original 1, port 0"))
        self.assertIsNone(rules.rule_of(table, "and 2 more of artifact.*.disabled"))


class EventTable(unittest.TestCase):
    columns = "event\toriginal\tcalls\tverdict\tnote\n"
    row = "WeekArmy\t766\tera_world.cpp Era::growArmy\tsame\t-\n"

    def test_requires_exactly_one_row_per_schema_event(self):
        def read(text, names):
            return oracle.parity.read_calls(io.StringIO(self.columns + text), names)

        self.assertIn("WeekArmy", read(self.row, ["WeekArmy"]))
        for text, keys, message in (
                (self.row, ["WeekArmy", "Shrine"], "missing events Shrine"),
                (self.row, ["Shrine"], "unknown event WeekArmy"),
                (self.row * 2, ["WeekArmy"], "repeated event"),
                (self.row.replace("same", "differs"), ["WeekArmy"], "explanation")):
            with self.subTest(message=message), self.assertRaisesRegex(ValueError, message):
                read(text, keys)


class HandlerCoverage(unittest.TestCase):
    def test_only_events_from_the_requested_build_are_read(self):
        with patch.object(sys, "path", [str(Path(__file__).resolve().parents[1]), *sys.path]):
            import handlers
        with tempfile.TemporaryDirectory() as work:
            folder = Path(work)
            trace = folder / "observations"
            original = {"era.pack": b"scripts", "EraLuau.dll": b"runtime"}
            for name, data in original.items():
                (folder / name).write_bytes(data)
            inputs = {name: oracle.file_hash(folder / name) for name in original}
            (folder / "era.log").write_text("private text\ncalled onVisit quest\nchanged onVisit quest\n"
                                             "called onVisit quest\nchanged onKey keys\nignored diagnostic\n")
            oracle.save_activity(trace, inputs, folder)
            package = folder / "era.pack"
            self.assertEqual(handlers.oracle_activity(trace, package),
                             {("quest", "onVisit"): "changed", ("keys", "onKey"): "changed"})
            saved, = trace.rglob("*.events")
            self.assertEqual(saved.read_text().splitlines(),
                             ["called onVisit quest", "changed onKey keys", "changed onVisit quest"])
            for name, data in original.items():
                (folder / name).write_bytes(data + b"changed")
                with self.assertRaisesRegex(ValueError, "No replay traces"):
                    handlers.oracle_activity(trace, package)
                (folder / name).write_bytes(data)


class DialogPictures(unittest.TestCase):
    def test_native_commander_button_on_the_hero_screen(self):
        click = oracle.command("heroscreen 0 @Commander+right @Commander")
        self.assertEqual(oracle.original_command(click), "heroscreen 0 4445+right 4445")
        self.assertEqual(click, "heroscreen 0 @Commander+right @Commander")
        for other in ("heroscreen 0 @CommanderList", "townscreen 1 @Commander", "reply @Commander"):
            self.assertEqual(oracle.original_command(other), other)

    def test_commander_skill_picture_keeps_frame_and_caption(self):
        def stone(picture):
            return oracle.dialog(("dialog", "2", "Opal", picture, "7805"))

        original = stone("317069025:25:Dlg_NPC2.def:Destroy or leave")
        self.assertEqual(original, stone("46:25:Dlg_NPC2.def:Destroy or leave"))
        self.assertNotEqual(original, stone("46:1:Dlg_NPC2.def:Destroy or leave"))
        self.assertNotEqual(original, stone("46:25:Dlg_NPC2.def:Bonus"))
        self.assertNotEqual(original, stone("37:25:Dlg_NPC2.def:Destroy or leave"))
        self.assertNotEqual(stone("317069025:25:other.def:Bonus"), stone("46:25:other.def:Bonus"))

    def test_rank_cells_exclude_only_the_shared_tail_past_column_16(self):
        names = "Basic Novice Trained Skilled Proven Veteran Adept Expert Elite Master Ace".split()
        headings = ["Stack Experience", "Basic Hierophant [Rank 0]", "Artifact", *names,
                    "% Exp. Ranks", "# Exp. Ranks", "Defense"]
        cells = [f"{i * 10}%" for i in range(11)] + [str(i * 500) for i in range(11)] + ["+2"] * 11
        padded = [v.ljust(16) + "tail" for v in cells]

        def window(values, title=headings):
            return oracle.window(["window", "79693764", *("text " + v for v in title + values)])

        self.assertEqual(window(cells), window(padded))
        self.assertNotEqual(window(cells), window([*padded[:-1], "+3".ljust(16) + "tail"]))
        self.assertNotEqual(window(cells), window([*padded[:-1], padded[-1] + "!"]))
        self.assertNotEqual(window(cells, []), window(padded, []))


class DrawOwners(unittest.TestCase):
    def test_hot_seat_load_picker_uses_the_recorded_background(self):
        # PickLoadGame opens the same scenario picker during a replay.
        # readable() drops the first '?' of the VC6 constructor name.
        picker = "TSingleSelectionWindow::TSingleSelectionWindow"
        sections = oracle.read_records("draw\trandom\t1\t100\t50\t0057a292\t")
        lines = oracle.draws_of(sections).splitlines()
        self.assertIn(f"?0TSingleSelectionWindow\t={picker}", lines)
        self.assertIn(f"1 100 50\t{picker}\t0|@0057a292", lines)

    def test_bounty_and_hidden_enemies_choose_distinct_heroes(self):
        # Both roll 0..132 on the second month of A Viking We Shall Go.
        # The bounty uses the shared library. An unrelated function in
        # era_factions.cpp must not take hidden enemies' later roll.
        bounty = "option 725 - bounty hunting.erm"
        enemies = "option 763 - hidden enemies.erm"
        draws = [oracle.Draw(0, 132, 54, "701234", "1000 es - stdlib.erm:656", user=bounty),
                 oracle.Draw(0, 99, 52, "701234", enemies + ":61"),
                 oracle.Draw(0, 132, 88, "701234", enemies + ":86")]
        queues = oracle.draws_of([oracle.Section("endturn", draws)])
        self.assertIn("Era::bountyDay\t@1000 es - stdlib.erm for " + bounty, queues)
        self.assertIn("Era::invader\t@" + enemies, queues)
        self.assertNotIn("Era::availableHero\t@" + enemies, queues)
        self.assertNotIn("Era::bountyDay\t@" + enemies, queues)

    def test_repeated_tome_shuffles_belong_to_the_chest(self):
        chest = "47 wog - treasure chest 2.erm"
        other = "option 760 - achievements.erm"
        library = r"lib\9999 era - stdlib.erm"
        shuffle = f"draw\trandom\t0\t1\t0\t044218dc\t{library}:945<era.dll+318dc"
        choice = f"draw\trandom\t0\t1\t1\t044218dc\t{chest}:241<era.dll+318dc"
        # The second visit does not report line 301 again. The owner of
        # its shuffle comes from the live chain of commands.
        sections = oracle.read_records("\n".join([
            f"line\t{chest}:301", shuffle + "\t" + chest, choice,
            f"line\t{other}:284", shuffle + "\t" + chest, choice,
        ]))
        queues = oracle.draws_of(sections)
        self.assertEqual(queues.count(f"0 1 0\t{library} for {chest}\t"), 2)
        self.assertEqual(queues.count(f"0 1 1\t{chest}\t"), 2)
        self.assertNotIn(library + " for " + other, queues)
        # Empty caller and earlier recordings without the field are distinct.
        section, = oracle.read_records(f"line\t{other}:284\n{shuffle}\t\n{shuffle}")
        self.assertEqual([d.user for d in section.draws], ["", other])

    def test_obstacles_spend_the_first_random_number_after_reseeding(self):
        sections = oracle.read_records("seed\t9\ndraw\trandom\t0\t7\t1\t044218dc\tera.dll+318dc<era.dll+72474\n")
        queues = oracle.draws_of(sections)
        self.assertIn("Era::ObstacleRolls::ObstacleRolls\t=combatManager::SetupAndLoadObstacles\n", queues)
        self.assertIn("0 7 1\tcombatManager::SetupAndLoadObstacles\t", queues)

    def test_troop_count_uses_its_caller(self):
        # The original inlined GetRandomNumTroops both when placing map
        # monsters and when creating roaming stacks at a month boundary.
        queues, _, aliases = oracle.draw_queues()
        self.assertNotIn("game::GetRandomNumTroops", aliases)
        self.assertIn((0x4C8C00, "game::PerMonth", False), queues)
        self.assertIn((0x4C0980, "game::RandomizeEvents", False), queues)


class ExpectedState(unittest.TestCase):
    def test_both_games_agree_on_an_unintended_defeat(self):
        expected = {"player.6.dead": "0"}
        defeated = {"player.6.dead": "1"}
        self.assertEqual(len(list(oracle.check_expected(expected, defeated, defeated))), 2)
        self.assertEqual(len(list(oracle.check_expected(expected, expected, {}))), 1)
        self.assertFalse(list(oracle.check_expected(expected, expected, expected)))

    def test_assertions_do_not_add_moves(self):
        scenario = oracle.read_scenario(oracle.HERE / "cases/invaders.txt", False)
        case = next(c for c in scenario.cases if c.name == "no vacant seat")
        self.assertEqual(case.event, ["endturn"])
        self.assertEqual(case.expected["player.7.heroes"], "0")

    def test_saved_raid_team_is_observed_only_with_its_module(self):
        field = oracle.state_field("InvaderTeam")
        variable = f"{field} 0 es_763_hiddenAlliancePlusOne\n"
        self.assertIn(variable, oracle.kept_variables({"es_hidden_enemies"}))
        self.assertNotIn(variable, oracle.kept_variables({"wog"}))
        scenario = oracle.read_scenario(oracle.HERE / "cases/invaders.txt", False)
        self.assertEqual(scenario.cases[0].expected[f"state.{field}.value.0"], "8")

    def test_mithril_is_a_signed_balance_for_each_player(self):
        field = oracle.state_field("Mithril")
        # The resource survives even if no scripts currently offer purchases.
        balances = [row for row in oracle.kept_variables({}).splitlines() if row.endswith(" OW:R7")]
        self.assertEqual(balances, [f"{field} {player} OW:R7" for player in range(8)])
        scenario = oracle.read_scenario(oracle.HERE / "cases/bank-mithril.txt", False)
        red, blue = (f"state.{field}.value.{i}" for i in range(2))
        self.assertEqual([(c.expected[red], c.expected[blue]) for c in scenario.cases],
                         [("-2", "3"), ("0", "1"), ("0", "8")])

    def test_dialog_requirements_are_not_moves(self):
        from types import SimpleNamespace
        expected = {("dialog", "4"): 2, ("window",): 0}
        sections = [SimpleNamespace(says=[("", ("dialog", "4", "Sword")), ("", ("dialog", "2"))])]
        self.assertEqual(list(oracle.check_says(expected, sections)), ["opened 1 of kind dialog 4, expected 2"])
        sections.append(SimpleNamespace(says=[("", ("dialog", "4", "Club"))]))
        self.assertEqual(list(oracle.check_says(expected, sections)), [])
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "game.txt"
            fixture = "map field\ncase end\nexpect-say dialog 4 2\nexpect-say window 0\nendturn\n"
            path.write_text(fixture)
            case = oracle.read_scenario(path, False).cases[0]
            self.assertEqual(case.expected_says, expected)
            self.assertEqual(case.event, ["endturn"])
            for bad in ("window 2", "dialog 4 3", "dialog -1", "unknown 3", "window 1 4", "dialog 3 x"):
                path.write_text(fixture + "expect-say " + bad + "\n")
                with self.assertRaisesRegex(oracle.Problem, "one count"):
                    oracle.read_scenario(path, False)

    def test_reject_ambiguous_assertions(self):
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "game.txt"
            for bad in ("expect player.6.dead", "expect player.6.dead 0\nexpect player.6.dead 0"):
                path.write_text(f"map a.h3m\ncase end\nendturn\n{bad}\n")
                with self.assertRaisesRegex(oracle.Problem, "one value per field"):
                    oracle.read_scenario(path, False)


class MapCoordinates(unittest.TestCase):
    def tail(self, x=42, y=12, level=1, spare=0, skill=7, count=1, boundary=True, exit_index=-1):
        points = struct.pack("<HHH", count, x | (spare & 0xfc00), y | (level << 10) | (spare & 0xc000))
        blocks = [("?saveLiths@Era@@", bytes(4)),
                  ("?Save@game@@", points + struct.pack("<HHH", 1, 23, 24)),
                  ("?save_vector@@", struct.pack("<Hi", 1, exit_index)),
                  ("?save_vector@@", struct.pack("<H4I", 1, skill, 1, 2, 3))]
        if boundary:
            blocks.append(("?save_object_vector@@", b"\x01\x00"))
        oracle.normalize_gate_tail(blocks)
        return blocks

    def test_only_the_spare_bits_change_after_the_extension(self):
        clean = self.tail()
        self.assertEqual(self.tail(spare=0xffff), clean)
        for args in ({"x": 298}, {"y": 13}, {"level": 0}, {"skill": 0xfc07}):
            self.assertNotEqual(clean, self.tail(**args))

    def test_gate_exit_indices_keep_all_bits(self):
        # The high bits of an x coordinate are spare. The same bits in a
        # long index must survive, both across saveLiths and in one run.
        self.assertNotEqual(self.tail(exit_index=0), self.tail(exit_index=0xfc00))
        header = bytes(40) + oracle.CARTOGRAPHERS + bytes(7 + 2 * 36 * 36)
        liths_and_whirlpools = bytes(2 * 17)

        def compact(index, spare=0):
            gate = struct.pack("<HHH", 1, 23 | spare, 24)
            exits = struct.pack("<Hi", 1, index)
            return oracle.without_noise("?Save@game@@", header + liths_and_whirlpools + gate + exits)

        self.assertEqual(compact(0), compact(0, spare=0xfc00))
        self.assertNotEqual(compact(0), compact(0xfc00))

    def test_fail_closed_on_damaged_or_incomplete_vectors(self):
        for args in ({"count": 2}, {"count": 65535}, {"boundary": False}):
            self.assertNotEqual(self.tail(**args), self.tail(spare=0xffff, **args))

    def test_large_monolith_table(self):
        data = bytes(40) + oracle.CARTOGRAPHERS + bytes(7 + 2 * 252 * 252 * 2)
        table = struct.pack("<H", 1) + bytes(4 + 2 * 15)
        self.assertEqual(oracle.gates(data + table), [len(data) + 2])
        self.assertEqual(oracle.gates(data + table[:-2]), [])


class Results(unittest.TestCase):
    def test_completed_missing_and_setup_failures_are_distinct(self):
        ledger = oracle.Ledger()
        ledger.evidence["map / captured"] = {"pictures": {"alike": 2}, "known": {"documented": 1}}
        ledger.evidence["map / wrong"] = {"draws": 0}
        results = {
            "map / captured": ([("WoG", "x", 1, "trigger")], []),
            "map / stopped": ([], [oracle.Difference(oracle.NOT_PLAYED + "invalid command")]),
            "map / wrong": ([], [oracle.Difference("hero level")]),
            "map": ([], [oracle.Difference("script error")]),
            "map / WoG Options": ([], [oracle.Difference("144")]),
        }
        with tempfile.TemporaryDirectory() as tmp:
            oracle.write_tables(Path(tmp), results, ledger, False, run={"stored": True, "success": False})
            data = json.loads((Path(tmp) / "results.json").read_text())
        self.assertEqual(len(data["cases"]), 3)
        self.assertEqual(data["cases"]["map / captured"], {"result": "agree", "pictures": {"alike": 2},
                                                          "known": {"documented": 1}, "triggers": 1})
        self.assertEqual(data["cases"]["map / stopped"]["result"], "unplayed")
        self.assertNotIn("draws", data["cases"]["map / stopped"])
        self.assertEqual(data["cases"]["map / wrong"]["first"], "hero level")
        self.assertEqual(set(data["other_checks"]), {"map", "map / WoG Options"})
        self.assertEqual(oracle.outcome(results, ledger),
                         "1 cases agree, 1 differ, 1 were not played, 3 in all, 2 other checks failed")


class PlacementClicks(unittest.TestCase):
    def test_only_placement_requests_its_plugin(self):
        scenario = oracle.Scenario(Path("game.txt"))
        scenario.cases.append(oracle.Case("battle", event=["inbattle 252+right"]))
        self.assertEqual(oracle.plugin_of(scenario), "")
        scenario.cases[0].event.insert(0, oracle.command("intactics 143 30722"))
        self.assertEqual(oracle.plugin_of(scenario), "tactics")
        scenario.pictures = "windows"
        scenario.cases[0].event.append("computers")
        self.assertEqual(oracle.plugin_of(scenario), "pictures-mapplace-tactics")

    def test_click_list_must_fit_the_original(self):
        for command in ("inbattle", "intactics", "intactics" + " 2009" * 33):
            with self.assertRaisesRegex(oracle.Problem, "1 to 32"):
                oracle.command(command)


class StagedGame(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.work = Path(folder.name)
        self.game = self.work / "game"
        self.mod = self.game / "Mods/WoG/Data/s/rule.erm"
        self.mod.parent.mkdir(parents=True)
        self.mod.write_bytes(b"old")
        (self.game / "heroes3.ini").write_bytes(b"settings")
        (self.game / "Data").mkdir()
        (self.game / "Data/H3bitmap.lod").write_bytes(b"medium")

    def test_identical_copy_and_different_paths(self):
        first = sandbox.game_id(self.work, self.game)
        other = self.work / "copy"
        shutil.copytree(self.game, other)
        self.assertEqual(first, sandbox.game_id(self.work, other))
        (other / "heroes3.ini").rename(other / "default heroes3.ini")
        self.assertNotEqual(first, sandbox.game_id(self.work, other))

    def test_hard_link_changes_despite_same_size_and_mtime(self):
        source = self.work / "source.erm"
        source.hardlink_to(self.mod)
        first = sandbox.game_id(self.work, self.game)
        before = source.stat()
        time.sleep(0.02)  # let a coarse file clock advance before restoring mtime
        source.write_bytes(b"new")
        os.utime(source, ns=(before.st_atime_ns, before.st_mtime_ns))
        self.assertNotEqual(first, sandbox.game_id(self.work, self.game))

    def test_changed_media_is_the_only_file_rehashed(self):
        first = sandbox.game_id(self.work, self.game)
        with patch("sandbox.hashlib.file_digest", wraps=hashlib.file_digest) as hashed:
            self.assertEqual(first, sandbox.game_id(self.work, self.game))
            hashed.assert_not_called()
            (self.game / "Data/H3bitmap.lod").write_bytes(b"another medium")
            self.assertNotEqual(first, sandbox.game_id(self.work, self.game))
            hashed.assert_called_once()


class DifficultyOptions(unittest.TestCase):
    def test_initial_options_belong_to_the_original_run(self):
        scenario = oracle.read_scenario(oracle.HERE / "cases/difficulty-ai.txt")
        original, port = oracle.sides_of(scenario)
        name = "Runtime/difficulty mod.ini"
        fixture = oracle.menu_fixture(scenario, original)
        self.assertNotIn(name, oracle.menu_fixture(scenario, port))
        self.assertEqual(list(fixture), [name])
        self.assertTrue(fixture[name][1].startswith(b"[main]\r\nH3_Game_Difficulty=3\r\n"))
        with tempfile.TemporaryDirectory() as work:
            files = oracle.menu_files(Path(work), fixture)
            self.assertEqual(files[name].read_bytes(), fixture[name][1])
        scenario.difficulty_ini["H3_Game_Difficulty"] = 2
        updated = oracle.menu_fixture(scenario, original)
        self.assertNotEqual(oracle.digest(*fixture.items()), oracle.digest(*updated.items()))

    def test_option_names_ignore_case_and_values_are_integers(self):
        with tempfile.TemporaryDirectory() as work:
            path = Path(work) / "difficulty.txt"
            for bad in ("AIPayday=1.5", "[main]=1", "aipayday=2"):
                with self.subTest(bad=bad), self.assertRaises(oracle.Problem):
                    path.write_text(f"map Case.h3m\ndifficulty-option AIPayday=1\ndifficulty-option {bad}\ncase map start\n")
                    oracle.read_scenario(path)


class Recordings(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.work = Path(folder.name)
        self.runs = self.work / "other/runs"
        self.original = oracle.Side(self.runs / "file/original", "the original", "base")
        self.local = oracle.Side(self.work / "runs/file/original", "the original", "base")

    def test_export_checks_nested_values_and_names(self):
        scenario = oracle.read_scenario(oracle.HERE / "pictures/menu-merged.txt")
        port = oracle.Side(self.work / "port", "the port", "start")
        for side in self.original, port:
            folder = side.folder / (side.start + ".exports/Combined/en")
            folder.mkdir(parents=True)
            data = '{"name": "Wolf", "creatures": [1]}' if side is self.original else '{"creatures":[1],"name":"Wolf"}'
            for i in range(9):
                (folder / f"{i}.json").write_text(data)
        self.assertEqual(list(oracle.compare_exports(scenario, self.original, port)), [])
        (folder / "0.json").write_text('{"creatures":[true],"name":"Wolf"}')
        (folder / "1.json").rename(folder / "extra.json")
        exported = {}
        wrong = list(oracle.compare_exports(scenario, self.original, port, captured=exported))
        self.assertEqual(len(wrong), 3)
        self.assertIs(exported["Combined/en/0.json"]["creatures"][0], True)
        self.assertIn("Combined/en/extra.json", exported)
        self.assertNotIn("Combined/en/1.json", exported)
        self.assertIn("0.json.creatures[0] type", wrong[0])
        self.assertIn("1.json missing", wrong[1])
        self.assertIn("extra.json missing", wrong[2])
        (folder / "extra.json").write_text("{")
        with self.assertRaisesRegex(oracle.Problem, "cannot read Combined/en/extra.json"):
            list(oracle.compare_exports(scenario, self.original, port))
        (self.original.folder / "base.exports/Combined/en/1.json").unlink()
        with self.assertRaisesRegex(oracle.Problem, "incomplete original export"):
            list(oracle.compare_exports(scenario, self.original, port))

    def record(self, case):
        work = self.work / "record"
        work.mkdir(exist_ok=True)
        name = oracle.slug(case)
        if case == oracle.START:
            files = ["base.gm1", "base.wog", "base.erm"]
        else:
            files = [f"{name}.{part}.{ext}" for part in ("before", "after") for ext in ("original.gm1", "wog", "erm")]
        for path in files:
            (work / path).write_bytes(b"save")
        self.original.keep(work, case, "current", "run\t1\tbegin\n", [])

    def test_hotseat_inputs_include_startup_cells_and_supplied_choices(self):
        case = oracle.Case("a day", event=["endturn", "computers"])
        scenario = oracle.Scenario(Path("computers.txt"), cases=[case], pack=self.work / "pack")
        for name in (oracle.START, case.name):
            self.record(name)
        start = oracle.Section("start", draws=[oracle.Draw(1, 5, 2, "original")])
        sections = [oracle.Section("endturn"), oracle.Section("computers", cells=2142830612)]
        choices = sections[0].says
        choices.append(("original", ("choose", "2", "Orders?", "Stay|Go|", "1")))

        def source():
            startup = oracle.startup_input(scenario, self.original, start)
            return oracle.case_input(startup, self.original, case, sections)

        before = source()
        scenario.pack.write_bytes(b"another program")
        self.assertEqual(source(), before)
        sections[1].cells += 4
        self.assertNotEqual(source(), before)
        sections[1].cells -= 4
        choices[0] = ("original", ("choose", "2", "Orders?", "Stay|Go|", "0"))
        self.assertNotEqual(source(), before)
        choices[0] = ("changed stack", ("choose", "2", "Orders?", "Stay|Go|", "1"))
        self.assertEqual(source(), before)
        start.draws.clear()
        self.assertNotEqual(source(), before)
        start.draws.append(oracle.Draw(1, 5, 2, "original"))
        (self.original.folder / "base.wog").write_bytes(b"other setup")
        self.assertNotEqual(source(), before)
        sections[1].cells = 0
        with self.assertRaisesRegex(oracle.Problem, "cells"):
            source()

    def test_spy_inputs_track_the_imported_w_values_before_and_after(self):
        case = oracle.Case("spy", spies=[48])
        self.record(case.name)
        data = bytearray(41000 + 4 * 156 * 200)
        paths = [self.original.folder / f"spy.{when}.erm" for when in ("before", "after")]
        for path in paths:
            path.write_bytes(data)

        def source():
            return oracle.case_input("base", self.original, case, [])

        before = source()
        data[0] = 9  # unrelated v variable
        for path in paths:
            path.write_bytes(data)
            self.assertEqual(source(), before)
            at = 41000 + 4 * (48 * 200 + 50)
            data[at] = 2
            path.write_bytes(data)
            self.assertNotEqual(source(), before)
            data[at] = 0
            path.write_bytes(data)

    def port_dumps(self, case):
        work = self.work / "record"
        work.mkdir(exist_ok=True)
        name = "start" if case == oracle.START else oracle.slug(case)
        for part in ("original", "port", "before"):
            if case == oracle.START and part == "before":
                continue
            for ext in ("txt", "index", "raw"):
                (work / f"{name}.{part}.{ext}.gz").write_bytes(b"dump")
        return work

    def test_startup_error_is_not_lost_when_only_the_case_is_recorded(self):
        port = oracle.Side(self.work / "runs/file/port", "the port", "start")
        port.folder.mkdir(parents=True)
        case = oracle.Case("a visit")

        def start(work):
            (work / "records.txt").write_text(
                "failed\tmod onMenu: broken\nmenu\nrun\t0\tcase a visit\nend\t0\n")

        for fresh in False, True:
            keys = {case.name: str(fresh)}
            if fresh:
                keys[oracle.START] = "key"
                port.keep(self.port_dumps(oracle.START), oracle.START, "key", "", [])
            port.play([case], keys, lambda work, left: None, start)
            self.assertEqual(port.note(case.name, "refused"), "mod onMenu: broken")

    def test_incomplete_port_dumps_are_replayed_but_stops_remain_visible(self):
        port = oracle.Side(self.work / "runs/file/port", "the port", "start")
        for name, file in [(oracle.START, "start.original.raw.gz"), ("a visit", "a-visit.before.index.gz")]:
            work = self.port_dumps(name)
            port.keep(work, name, "key", "", [])
            self.assertTrue(port.fresh(name, "key"))
            (port.folder / file).unlink()
            self.assertFalse(port.fresh(name, "key"))
            port.keep(work, name, "key", "", [], "the game stopped")
            self.assertTrue(port.fresh(name, "key"))

    def test_parallel_scenarios_cannot_share_a_recording_name(self):
        with patch("sys.argv", ["oracle", "a/army.txt", "b/army.txt", "--second"]), patch("sys.stderr"):
            with self.assertRaises(SystemExit) as result:
                oracle.main(as_second=lambda path: self.fail("overwriting the first scenario"))
            self.assertEqual(result.exception.code, 2)

    def test_serial_checks_recompute_the_original_and_port_keys(self):
        case = oracle.Case("a visit")
        scenario = oracle.Scenario(self.work / "file.txt", map="field", cases=[case], pack=self.work / "era.pack")
        game = self.work / "game"
        game.mkdir()
        plugin, chart = self.work / "oracle.era", self.work / "field.h3m"
        inputs = [game / "era.dll", plugin, chart, scenario.pack, self.work / "port/EraOracle.exe",
                  self.work / "port/EraOracle.map", self.work / "build/src/Game/EraLuau.dll"]
        for path in inputs:
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(b"first")
        for name in (oracle.START, case.name):
            self.record(name)
        with (patch.object(oracle, "WORK", self.work), patch.object(sandbox, "CACHE", self.work),
              patch.object(oracle, "find_map", return_value=chart), patch.object(oracle, "build_plugin", return_value=plugin),
              patch.dict(os.environ, ERA_ORACLE_RECORDINGS=""), patch.object(self.original, "play") as run):
            oracle.play_original(scenario, [case], self.original)
            for name, key in run.call_args.args[1].items():
                (self.original.folder / f"{oracle.slug(name)}.key").write_text(key)
            self.assertFalse(oracle.play_original(scenario, [case], self.original, look=True))
            for path in inputs[:3]:
                path.write_bytes(b"second")
                self.assertTrue(oracle.play_original(scenario, [case], self.original, look=True))
                path.write_bytes(b"first")
        port = oracle.Side(self.work / "runs/file/port", "the port", "start")
        with (patch.object(oracle, "WORK", self.work), patch.object(oracle, "ROOT", self.work),
              patch.object(oracle, "find_map", return_value=chart), patch.object(oracle, "draws_of", return_value=[]),
              patch.object(port, "play") as run):
            oracle.play_port(scenario, [case], port, self.original)
            key = run.call_args.args[1][case.name]
            port.keep(self.port_dumps(case.name), case.name, key, "run\t1\tbegin\n", [])
            for path in (inputs[2:] + [self.original.folder / file for file in
                                      ("base.gm1", "a-visit.before.original.gm1", "a-visit.after.wog", "a-visit.key")]):
                with self.subTest(path=path):
                    self.assertFalse(oracle.play_port(scenario, [case], port, self.original, look=True))
                    before = path.read_bytes()
                    path.write_bytes(b"second")
                    self.assertTrue(oracle.play_port(scenario, [case], port, self.original, look=True))
                    path.write_bytes(before)

    def test_import_copies_the_start_and_case_independently(self):
        keys = {oracle.START: "current", "a visit": "current"}
        for case in keys:
            self.record(case)
        self.local.reuse(self.runs, keys)
        for case, key in keys.items():
            self.assertTrue(self.local.fresh(case, key))
            self.assertEqual(self.local.read(case)[-1].command, "begin")
        (self.local.folder / "base.gm1").write_bytes(b"changed")
        self.assertEqual((self.original.folder / "base.gm1").read_bytes(), b"save")
        (self.local.folder / "a-visit.before.wog").unlink()
        self.assertFalse(self.local.fresh("a visit", "current"))
        self.local.reuse(self.runs, keys)
        self.assertTrue(self.local.fresh("a visit", "current"))

    def test_no_import_of_incomplete_stopped_or_stale_cases(self):
        keys = {"incomplete": "current", "stopped": "current", "stale": "different", "missing records": "current"}
        for case in keys:
            self.record(case)
        (self.original.folder / "incomplete.after.original.gm1").unlink()
        (self.original.folder / "stopped.stopped").write_text("crashed")
        (self.original.folder / "missing-records.records.gz").unlink()
        self.local.reuse(self.runs, keys)
        for case in keys:
            self.assertIsNone(self.local.read(case))

    def test_input_keeps_the_literal_text_and_respects_the_widget_capacity(self):
        for command in ("reply", "reply Magic Arrow", "reply key:F3", "reply " + "Я"*63):
            self.assertEqual(oracle.command(command), command)
        for text in ("x"*64, "x\ty", "x\0y", "x雪y"):
            with self.subTest(value=text), self.assertRaises(oracle.Problem):
                oracle.command("reply " + text)

    def test_battle_takes_only_complete_creature_stacks(self):
        for command in ("battle", "quickbattle"):
            for army in ("", " 0 132 2", " 0 -1", " 2 0", " 197 1", " 1 x", " 1 2147483648", " 1 2"*8):
                with self.subTest(line=command+army), self.assertRaises(oracle.Problem):
                    oracle.command(command+army)
            for army in (" 0 300", " 196 1"*7):
                self.assertEqual(oracle.command(command+army), command+army)

    def test_spy_orders_read_the_selected_heroes_and_skip_other_w_variables(self):
        path = self.work / "spies.txt"
        path.write_text("map field\ncase orders\nport spy 0\nport spy 155\n")
        case = oracle.read_scenario(path).cases[0]
        self.assertEqual(case.spies, [0, 155])
        data = bytearray(41000 + 4 * 156 * 200)
        struct.pack_into("<10i", data, 41000 + 4 * 49, 2, 1, 41, 42, 43, 3, 5, 52, 12, 0)
        struct.pack_into("<10i", data, 41000 + 4 * (155 * 200 + 49), 0, 5, 47, 48, 49, 0, -2, 12, 12, 1)
        path.write_bytes(data)
        self.assertEqual(list(oracle.spy_orders(path, case.spies)),
                         ["spy 0 2 1 3 5 52 12 0", "spy 155 0 5 0 -2 12 12 1"])
        path.write_bytes(data[:-1])
        with self.assertRaises(oracle.Problem):
            list(oracle.spy_orders(path, case.spies))
        for command in ["port spy", "port spy -1", "port spy 156", "port spy 0\nport spy 0"]:
            path.write_text("map field\ncase orders\n" + command + "\n")
            with self.subTest(command=command), self.assertRaises(oracle.Problem):
                oracle.read_scenario(path)

    def test_case_names_must_not_overwrite_another_recording(self):
        path = self.work / "cases.txt"
        for cases in ("case a visit\ncase A-Visit", "case !!!", "case BASE", "case start", "case map-start"):
            path.write_text(f"map field\n{cases}\n")
            with self.subTest(cases=cases), self.assertRaises(oracle.Problem):
                oracle.read_scenario(path)

    def test_core_keeps_original_options_and_runs_only_the_surviving_modules(self):
        core = oracle.read_scenario(oracle.HERE / "cases/more-objects-era.txt")
        self.assertTrue(all(core.options[n] for n in (733, 881, 49)))
        self.assertIn("es_third_class", core.modules)
        # ERA Scripts skips the file with the spaced ZV SE2 header.
        self.assertNotIn("es_tavern_preview", core.modules)
        for preset in ("Era", "Released"):
            self.assertNotIn("es_tavern_preview", {row.split()[0] for row in oracle.launcher_preset(preset)})
        self.assertNotIn("es_custom_primary", core.modules)
        self.assertIn("enhanced_henchmen", core.modules)
        self.assertNotIn("wog_henchmen", core.modules)
        wog = oracle.read_scenario(oracle.HERE / "cases/more-objects-wog.txt")
        self.assertIn("wog_henchmen", wog.modules)


class SavedMoves(unittest.TestCase):
    def records(self, actions):
        header = "?save_recorded_events@game@@AAE_NPAVTAbstractFile@@@Z"
        data = struct.pack("<I", len(actions))
        blocks = [("world", b"before")]
        if not actions:
            blocks.append((header, data))
        for kind, writers in actions:
            blocks.append((header, data + bytes([kind])))
            data = b""
            for name, value in writers:
                blocks.append((f"?save@type_record_{name}@@UAE_NPAVTAbstractFile@@@Z", value))
        blocks.append(("?saveState@Era@@", b"after"))
        moves = oracle.take_replay(blocks)
        self.assertEqual(blocks, [("world", b"before"), ("?saveState@Era@@", b"after")])
        return moves

    def test_only_the_unused_bits_of_the_points_can_differ(self):
        def moves(x=58, padding=0, info=0xa000, tag=1, sight=1):
            p = struct.pack("<HH", x | (padding & 0xfc00), 83 | (padding & 0xc000))
            return self.records([
                (tag, [("move_hero", struct.pack("<BiB", 1, 66, 4) + p + p)]),
                (7, [("erase", b"\x01" + p + struct.pack("<iIi", 2344, info, 15))]),
                (11, [("shroud", b"\x01\x01\x00" + p + struct.pack("<HH", 0, sight))]),
            ])

        left = moves()
        self.assertEqual(moves(padding=0xffff), left)
        self.assertEqual(len(list(oracle.replay_differences(left, moves(x=314)))), 3)
        info = list(oracle.replay_differences(left, moves(info=0x8000)))
        self.assertIn("object 2344 at 58/83/0", info[0][1])
        self.assertIn("info 0xa000", info[0][1])
        self.assertIn("teleports", next(oracle.replay_differences(left, moves(tag=2)))[1])
        self.assertIn("visibility", next(oracle.replay_differences(left, moves(sight=0x8001)))[1])
        self.assertEqual(next(oracle.replay_differences(left, self.records([])))[0], "replay.count")

    def test_extra_replay_event_has_its_actor_and_destination(self):
        # The second hero in town in human-ai-heroes.
        entry = bytes.fromhex("09019900000001ff34000c00ff03ff3f0000")
        count, change = oracle.replay_differences([], [entry])
        self.assertEqual(count[0], "replay.count")
        self.assertEqual(change[0], "replay.1")
        self.assertIn("original none, port player 1 shows hero 153 from -1/-1/-1 to 52/12/0", change[1])
        self.assertIn("owner -1 to 1", change[1])
        self.assertIn("port none", list(oracle.replay_differences([entry], []))[1][1])
        self.assertIn("owner 2 (garrison) to 3", oracle.describe_move(struct.pack("<BBiBB",8,0,45,3,66)))

    def test_boat_slot_width_is_visible_in_a_replay_difference(self):
        common = struct.pack("<BBhh", 0, 1, -1, 12)
        a = struct.pack("<BBB", 5, 0, 123) + common
        b = struct.pack("<BBi", 5, 0, 123) + common
        self.assertIn("hides boat 123", oracle.describe_move(a))
        self.assertIn("12 bytes", next(oracle.replay_differences([a], [b]))[1])
        b = struct.pack("<BBi", 6, 1, 512) + common + struct.pack("<HHHH", 0, 1, 2, 1027)
        self.assertIn("shows boat 512 from 2/3/1 to 0/1/0", oracle.describe_move(b))

    def test_nested_writers_make_one_event(self):
        a = (9, [("hide_hero", bytes(7)), ("show_hero", bytes(10))])
        b = (4, [("claim_mine", bytes(7))])
        left = self.records([a, b])
        self.assertEqual(list(map(len, left)), [18, 8])
        self.assertEqual(len(list(oracle.replay_differences(left, self.records([b, a])))), 2)


class Timing(unittest.TestCase):
    def test_erm_error_is_a_question_before_the_choice(self):
        error = "say\tscript\tdialog\t2\t{ERM Error}\\n{~FF3333}bad assignment{~}\t\t7805"
        choice = "say\tscript\tdialog\t2\tHire the instructor?\t\t7805"
        original = oracle.read_records(error + "\n" + choice)
        same = oracle.read_records(error.replace("FF3333", "ff3333") + "\n" + choice)
        self.assertEqual(oracle.compare_says(original, same), ([], [], [], 2))
        for changed in (choice, choice + "\n" + error, error.replace("7805", "7806") + "\n" + choice,
                        error.replace("FF3333", "FF0000") + "\n" + choice):
            self.assertTrue(oracle.compare_says(original, oracle.read_records(changed))[0])

    def test_interleaving_and_counts_across_commands(self):
        draw = "draw\trandom\t0\t1\t1\t0050c7c0\t"
        say = "say\twhere\tmessagebox\tHi"
        action = "battle\taction\t0.0 does 8 0 at 0 0"
        run = "run\t1\tbattle 3 12"
        original = oracle.read_records("\n".join([draw, say, run, draw, action]))
        same = oracle.read_records("\n".join([draw, run, say, draw, action]))
        self.assertEqual(list(oracle.timing_differences(original, same)), [])
        swapped = oracle.read_records("\n".join([draw, run, action, say, draw]))
        self.assertEqual(list(oracle.timing_differences(original, swapped)), [
            (1, "dialog 1", "action 1", 1, 1), (2, "action 1", "dialog 1", 2, 1)])
        late = oracle.read_records("\n".join([draw, run, draw, say, action, draw]))
        self.assertEqual(list(oracle.timing_differences(original, late)), [
            (1, "dialog 1", "dialog 1", 1, 2), (3, "end", "end", 2, 3)])


class ScriptPackage(unittest.TestCase):
    def test_change_only_named_library_even_without_trailing_newlines(self):
        pack = b"ERA-LUAU-1 1\nmod main 1 4\nrolllib table 1 4\nrollmod next -1 4\nroll"
        changed = oracle.broken_pack(pack, "table", "roll", "another")
        self.assertEqual(changed, b"ERA-LUAU-1 1\nmod main 1 4\nrolllib table 1 7\nanothermod next -1 4\nroll")

    def test_incomplete_or_duplicate_pack_is_not_current(self):
        with tempfile.TemporaryDirectory() as tmp, patch.object(oracle, "ROOT", Path(tmp)):
            scripts = Path(tmp) / "era/scripts"
            scripts.mkdir(parents=True)
            pack = Path(tmp) / "era.pack"
            (scripts / "script.luau").write_bytes(b"rule")
            for body in (b"", b"mod script 1 4\nru", b"mod script 1 4\nrule"*2):
                pack.write_bytes(b"ERA-LUAU-1 1\n" + body)
                with self.subTest(body=body), self.assertRaises(oracle.Problem):
                    oracle.pack_is_current(pack)
            pack.write_bytes(b"ERA-LUAU-1 1\nmod script 1 4\nrule")
            oracle.pack_is_current(pack)


if __name__ == "__main__":
    unittest.main()

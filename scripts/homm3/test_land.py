"""`homm3 land`: gate verdicts, Mac relevance and generated-file rebase conflicts.

The lock and queue are tested in homm3.core.test_land_queue. Nothing here
compiles: build verdicts are read from recorded summary lines.
"""
from __future__ import annotations

from pathlib import Path
import subprocess
import tempfile
import unittest
from unittest.mock import patch

from homm3 import land

IMAGES = ["h3maped", "h3ccmped"]


def build_output(game="all gates passed", **images):
    """A full build's summary lines; images map KEY -> its gates line or None
    (did not compile) or "skip"."""
    lines = ["[build] MAX 4545/4785 functions exact (95.0%), 99.10% weighted MAX across 160 unit(s)"]
    failed = [] if game == "all gates passed" else [game]
    for key in IMAGES:
        state = images.get(key, "all gates passed")
        if state == "skip":
            lines.append(f"[build] image {key}: SKIPPED (--skip-image {key})")
            continue
        lines.append(f"[build] image {key}: building")
        if state is None:
            failed.append(f"image {key}")
            continue
        lines.append(f"[build] {key}: MAX 10/20 functions exact (50.0%), 60.00% weighted MAX "
                     "across 3 unit(s)")
        if state == "all gates passed":
            lines.append(f"[build] {key}: all gates passed")
        else:
            lines.append(f"[build] {key}: FAILED gates: {state}")
            failed.append(f"image {key}")
    lines.append("[build] FAILED gates (details above): " + "; ".join(failed) if failed
                 else "[build] all gates passed")
    return "\n".join(lines) + "\n"


class BuildVerdictTests(unittest.TestCase):
    def test_green_build_of_every_image(self):
        output = build_output()
        self.assertEqual(land.build_problems(output, IMAGES), [])

    def test_a_skipped_or_missing_image_is_not_green(self):
        problems = land.build_problems(build_output(h3ccmped="skip"), IMAGES)
        self.assertIn("image h3ccmped was skipped", problems)
        output = build_output().replace("[build] image h3maped: building\n", "")
        self.assertTrue(any("h3maped was not built" in p for p in
                            land.build_problems(output, IMAGES)))

    def test_a_failed_image_gate_is_not_green(self):
        problems = land.build_problems(
            build_output(h3maped="banked_rows (2 finding(s))"), IMAGES)
        self.assertIn("image h3maped did not pass its gates", problems)


class MacRelevanceTests(unittest.TestCase):
    def test_game_sources_and_shared_headers_need_the_mac_build(self):
        paths = ["src/Game/hero.cpp", "include/Game/hero.h", "vendor/zlib-1.1.3/zlib.h",
                 "config/units.toml", "config/mac/units.toml"]
        self.assertEqual(land.mac_paths(paths), paths)

    def test_editor_trees_and_other_files_do_not(self):
        self.assertEqual(land.mac_paths([
            "src/Editor/MapView.cpp", "include/Editor/GameMap.h",
            "src/CampaignEditor/Campaign.cpp", "include/CampaignEditor/Campaign.h",
            "config/units.h3maped.toml", "config/match_baseline.tsv", "README.md",
            "docs/tooling/land.md", "scripts/homm3/land.py"]), [])


class _Quiet:
    def __call__(self, message):
        pass

    def raw(self, line):
        pass


class CycleMacTests(unittest.TestCase):
    """The gate cycle runs `homm3 mac build` only when asked (`--mac`)."""

    class _Turn:
        def __init__(self):
            self.record, self.phases = {}, []

        def phase(self, name):
            self.phases.append(name)

    def cycle(self, mac: bool):
        from types import SimpleNamespace
        commands = []

        def run(log, *command, check=None):
            commands.append(command)
            return 0, ""

        def git(*args):
            if args[0] == "rev-parse":
                return "f" * 40 + "\n"
            if args[0] == "rev-list":
                return "a" * 40 + "\n"
            if args[0] == "diff":
                return "src/Game/hero.cpp\ninclude/hero.h\n"
            return ""

        turn = self._Turn()
        args = SimpleNamespace(branch=land.BRANCH, jobs=4, mac=mac, dry_run=True)
        with patch.object(land, "run", run), patch.object(land, "git", git), \
                patch.object(land, "rebase"), patch.object(land, "editor_images",
                                                           return_value=IMAGES), \
                patch.object(land, "full_build", return_value=build_output()), \
                patch.object(land, "refresh_commit"), \
                patch.object(land.subprocess, "run",
                             return_value=subprocess.CompletedProcess([], 0)):
            self.assertEqual(land.cycle(_Quiet(), turn, args, [], ()), 0)
        return [command for command in commands if "mac" in command], turn.phases

    def test_game_source_commits_skip_the_mac_build_without_the_flag(self):
        mac, phases = self.cycle(mac=False)
        self.assertEqual((mac, "mac build" in phases), ([], False))

    def test_one_build_writes_and_uses_the_placements_tables(self):
        with patch.object(land, "full_build", return_value=build_output()) as build:
            mac, phases = self.cycle(mac=False)
        self.assertEqual(phases.count("build"), 1)
        self.assertNotIn("placements", phases)

    def test_the_flag_runs_it(self):
        mac, phases = self.cycle(mac=True)
        self.assertEqual(len(mac), 1)
        self.assertIn("mac build", phases)


README = """# Title

Prose.

<!-- match-score:start -->
{score}
<!-- match-score:end -->

{tail}
"""


class RebaseTests(unittest.TestCase):
    """land.rebase on a scratch repository (ROOT patched)."""

    def setUp(self):
        self.root = Path(self.enterContext(tempfile.TemporaryDirectory())).resolve()
        self.enterContext(patch.object(land, "ROOT", self.root))
        self.git("init", "-q", "-b", "main")
        self.git("config", "user.name", "t")
        self.git("config", "user.email", "t@t")
        self.write(score="MAX 1", tail="end", source="int a;\n")
        self.git("add", ".")
        self.git("commit", "-q", "-m", "base")
        self.git("branch", "upstream")
        self.lines = []

    def git(self, *args):
        return subprocess.run(["git", *args], cwd=self.root, check=True,
                              capture_output=True, text=True).stdout

    def write(self, *, score=None, tail=None, source=None):
        if score is not None:
            (self.root / "README.md").write_text(README.format(score=score, tail=tail))
        if source is not None:
            (self.root / "a.cpp").write_text(source)

    def commit(self, message):
        self.git("commit", "-qam", message)

    class _Log:
        def __init__(self, sink):
            self.sink = sink

        def __call__(self, line):
            self.sink.append(line)

        def raw(self, text):
            self.sink.append(text)

    def rebase(self):
        land.rebase(self._Log(self.lines), "upstream")

    def test_score_block_conflicts_take_origin_and_keep_the_lane(self):
        self.git("checkout", "-q", "upstream")
        self.write(score="MAX 2", tail="end")
        self.commit("upstream scores")
        self.git("checkout", "-q", "main")
        self.write(score="MAX 3", tail="end", source="int a = 1;\n")
        self.commit("lane work with scores")
        self.rebase()
        self.assertFalse(land.rebase_in_progress())
        self.assertIn("MAX 2", (self.root / "README.md").read_text())
        self.assertEqual((self.root / "a.cpp").read_text(), "int a = 1;\n")
        self.assertEqual(self.git("log", "--format=%s").split("\n")[:3],
                         ["lane work with scores", "upstream scores", "base"])
        self.assertIn("resolved generated README.md", self.lines)

    def test_a_lane_commit_left_empty_is_dropped(self):
        self.git("checkout", "-q", "upstream")
        self.write(score="MAX 2", tail="end")
        self.commit("upstream scores")
        self.git("checkout", "-q", "main")
        self.write(score="MAX 3", tail="end")
        self.commit("lane refresh")
        self.rebase()
        self.assertFalse(land.rebase_in_progress())
        self.assertEqual(self.git("log", "--format=%s").split("\n")[:2],
                         ["upstream scores", "base"])

    def test_prose_and_source_conflicts_abort_the_rebase(self):
        for upstream, lane in (({"source": "int b;\n"}, {"source": "int c;\n"}),
                               ({"score": "MAX 1", "tail": "origin prose"},
                                {"score": "MAX 1", "tail": "lane prose"})):
            with self.subTest(upstream=upstream):
                self.git("checkout", "-q", "upstream")
                self.write(**upstream)
                self.commit("upstream")
                self.git("checkout", "-q", "main")
                self.write(**lane)
                self.commit("lane")
                head = self.git("rev-parse", "HEAD")
                with self.assertRaises(land.GateFailed) as caught:
                    self.rebase()
                self.assertEqual(caught.exception.gate, "rebase")
                self.assertFalse(land.rebase_in_progress())
                self.assertEqual(self.git("rev-parse", "HEAD"), head)
                self.assertEqual(self.git("status", "--porcelain"), "")
                self.git("reset", "-q", "--hard", "upstream")

    def test_score_block_detector(self):
        inside = README.format(score="<<<<<<< a\nMAX 1\n=======\nMAX 2\n>>>>>>> b", tail="t")
        outside = README.format(score="MAX 1", tail="<<<<<<< a\nx\n=======\ny\n>>>>>>> b")
        self.assertTrue(land.score_block_conflicts_only(inside))
        self.assertFalse(land.score_block_conflicts_only(outside))
        self.assertFalse(land.score_block_conflicts_only(README.format(score="", tail="")))


class RefreshPathTests(unittest.TestCase):
    def test_refresh_commit_takes_only_generated_files(self):
        for path in ("README.md", "config/match_baseline.tsv",
                     "config/match_baseline.h3ccmped.tsv", "config/retail/h3maped/placements.tsv",
                     "config/mac/match_baseline.tsv", "config/cleanliness/baseline.tsv",
                     "config/cleanliness/baseline.h3maped.tsv", "config/link_state.tsv",
                     "config/link_state.h3ccmped.tsv"):
            self.assertTrue(land._generated(path), path)
        for path in ("src/Game/hero.cpp", "build.ninja", "config/units.toml",
                     "config/retail/h3maped/census.tsv",
                     "docs/README.md", "config/link_diff.h3maped.tsv",
                     "config/link_unplaced.h3maped.tsv"):
            self.assertFalse(land._generated(path), path)


if __name__ == "__main__":
    unittest.main()

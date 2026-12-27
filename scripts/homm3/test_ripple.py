"""`homm3 ripple`: status per edge kind, the mirror's path rules and picks,
merges with and without conflicts, and the export's refusals and push.

Everything runs on temporary repositories with a local bare repository as
`origin`; no network and no compiler. The export's generator and every
edge check are stubs passed in.
"""
from __future__ import annotations

import contextlib
import io
import json
from pathlib import Path
import subprocess
import tempfile
import unittest

from homm3 import ripple
from homm3.clean import publish
from homm3.clean.source import GENERATED_MARKER, GENERATED_MARKER_CONTENT, PROVENANCE_FILE, \
    source_state

CONFIG = """
remote = "origin"

[branch.decomp]
ref = "decomp-complete-4.0"
[branch.source]
ref = "source-complete-4.0"
[branch.engine]
ref = "engine-complete-4.0"
about = "Hand-edited, compatible engine"
[branch.new-world]
ref = "new-world"
[branch.sod]
ref = "decomp-sod-chs-3.1"
[branch.loki]
ref = "decomp-loki-1.0"
[branch.era]
planned = true

[[edge]]
from = "decomp"
to = "source"
kind = "export"
[[edge.check]]
name = "build"
run = ["true"]

[[edge]]
from = "source"
to = "engine"
kind = "merge"
own = ["README.md"]
[[edge.check]]
name = "engine build"
run = ["true"]

[[edge]]
from = "engine"
to = "new-world"
kind = "merge"
[[edge.check]]
name = "tests"
run = ["true"]

[[edge]]
from = "decomp"
to = "sod"
kind = "mirror"
game_only = ["src/Editor/**", "include/Editor/**"]
game_manifest = "config/units.toml"
exclude = ["README.md", "config/match_baseline.tsv", "src/CampaignEditor/**", "tools/**"]

[[edge]]
from = "decomp"
to = "loki"
kind = "none"

[[edge]]
from = "engine"
to = "era"
kind = "merge"
"""

UNITS = """
[[unit]]
name = "a"
source = "src/Game/a.cpp"

[[unit]]
name = "rmg"
source = "src/Editor/rmg.cpp"

[[unit]]
name = "zone"
source = "src/Editor/zone.cpp"
"""


def git(cwd, *argv, input=None):
    return subprocess.run(("git", *argv), cwd=cwd, check=True, text=True, input=input,
                          capture_output=True).stdout.strip()


class Lines(list):
    """A Log sink; keeps the messages without the `[ripple] ` prefix."""

    def __call__(self, line):
        self.append(line.removeprefix("[ripple] "))

    def text(self):
        return "\n".join(self)


def passed(check, tree, root, log):
    return ripple.CheckResult(check, "passed")


def failed(check, tree, root, log):
    return ripple.CheckResult(check, "failed", "exited 1")


class Repo(unittest.TestCase):
    """A work repository on decomp with a bare `origin`."""

    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        base = Path(self.tmp.name)
        self.origin = base / "origin.git"
        git(base, "init", "-q", "--bare", str(self.origin))
        self.root = base / "work"
        self.root.mkdir()
        git(self.root, "init", "-q", "-b", "decomp-complete-4.0")
        git(self.root, "config", "user.name", "Test")
        git(self.root, "config", "user.email", "test@example.invalid")
        git(self.root, "remote", "add", "origin", str(self.origin))
        self.graph = ripple.load(CONFIG)
        self.git = ripple.Git(self.root)
        self.base = self.commit("start", {
            ".gitignore": "build/\n", "README.md": "decomp\n", "config/units.toml": UNITS,
            "src/Game/a.cpp": "a1\n", "src/Game/b.cpp": "b1\n", "src/Editor/rmg.cpp": "r1\n",
            "src/Editor/MapView.cpp": "v1\n"})

    def tearDown(self):
        self.tmp.cleanup()

    def log(self):
        log = ripple.Log(Lines())
        self.addCleanup(log.close)
        return log

    def commit(self, message, files, cwd=None):
        cwd = cwd or self.root
        for name, text in files.items():
            path = Path(cwd) / name
            if text is None:
                path.unlink()
            else:
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_text(text)
        git(cwd, "add", "-A")
        git(cwd, "commit", "-q", "-m", message)
        return git(cwd, "rev-parse", "HEAD")

    def push(self, *refs):
        git(self.root, "push", "-q", "origin", *refs)

    def export(self, decomp, text="int x;\n"):
        """A source commit recording `decomp`, on top of the source branch."""
        tree = git(self.root, "mktree", input=f"100644 blob "
                   f"{git(self.root, 'hash-object', '-w', '--stdin', input=text)}\ta.cpp\n")
        parent = self.git.commit("refs/heads/source-complete-4.0")
        commit = git(self.root, "commit-tree", tree, *(["-p", parent] if parent else []),
                     "-m", f"{publish.TITLE}\n\n{publish.PROVENANCE}\n\nSource-Commit: {decomp}\n")
        git(self.root, "update-ref", "refs/heads/source-complete-4.0", commit)
        return commit

    def edges(self):
        tips, edges = ripple.collect(self.git, self.graph)
        return {e.edge.down.key: e for e in edges}, tips


class StatusTests(Repo):
    def test_export_level_and_behind(self):
        self.export(self.base)
        edges, _ = self.edges()
        self.assertEqual(edges["source"].state, "level")
        self.commit("more", {"src/Game/a.cpp": "a2\n"})
        self.commit("more again", {"src/Game/a.cpp": "a3\n"})
        edges, _ = self.edges()
        self.assertEqual(edges["source"].state, "behind")
        self.assertEqual(edges["source"].data["behind"], 2)
        self.assertIn("has 2 commit(s) since", edges["source"].summary)

    def test_merge_level_behind_and_unrelated(self):
        first = self.export(self.base)
        git(self.root, "branch", "engine-complete-4.0", first)
        edges, _ = self.edges()
        self.assertEqual(edges["engine"].state, "level")
        self.commit("more", {"src/Game/a.cpp": "a2\n"})
        self.export(git(self.root, "rev-parse", "HEAD"), "int y;\n")
        edges, _ = self.edges()
        self.assertEqual((edges["engine"].state, edges["engine"].data["missing"]), ("behind", 1))
        git(self.root, "update-ref", "refs/heads/engine-complete-4.0", self.base)    # unrelated history
        edges, _ = self.edges()
        self.assertTrue(edges["engine"].data["unrelated"])
        self.assertIn("shares no history", edges["engine"].summary)

    def test_planned_and_none_edges_do_not_count(self):
        git(self.root, "branch", "decomp-loki-1.0")
        self.commit("more", {"src/Game/a.cpp": "a2\n"})
        edges, _ = self.edges()
        self.assertEqual(edges["era"].state, "planned")
        self.assertEqual(edges["loki"].state, "reported")
        self.assertEqual(edges["loki"].data["upstream_since"], 1)

    def test_local_ahead_and_behind_origin(self):
        self.export(self.base)
        git(self.root, "branch", "engine-complete-4.0", "source-complete-4.0")
        git(self.root, "branch", "new-world", "engine-complete-4.0")
        git(self.root, "branch", "decomp-sod-chs-3.1")
        self.push("decomp-complete-4.0", "source-complete-4.0", "engine-complete-4.0",
                  "new-world", "decomp-sod-chs-3.1")
        git(self.root, "fetch", "-q", "origin")
        out = Lines()
        self.assertEqual(ripple.status(self.git, self.graph, fetch_first=True, as_json=False,
                                       out=out), 0, out.text())
        self.assertIn("engine -> new-world merge", out.text())
        self.commit("lane work", {"src/Game/a.cpp": "a2\n"})       # decomp ahead
        _, tips = self.edges()
        decomp = next(t for t in tips if t.branch.key == "decomp")
        self.assertEqual(decomp.relation(), "local 1 ahead of origin (not pushed)")
        self.assertTrue(decomp.unpushed)
        git(self.root, "branch", "-f", "decomp-sod-chs-3.1", self.base)
        self.push("decomp-complete-4.0")
        git(self.root, "fetch", "-q", "origin")
        git(self.root, "reset", "-q", "--hard", self.base)          # decomp behind
        _, tips = self.edges()
        decomp = next(t for t in tips if t.branch.key == "decomp")
        self.assertEqual(decomp.relation(), "local 1 behind origin")
        self.assertFalse(decomp.unpushed)
        self.assertEqual(decomp.commit, git(self.root, "rev-parse", "origin/decomp-complete-4.0"))


class MirrorTests(Repo):
    def setUp(self):
        super().setUp()
        git(self.root, "checkout", "-q", "-b", "decomp-sod-chs-3.1")
        self.commit("SoD keeps its own README", {"README.md": "sod\n",
                                                  "src/Editor/MapView.cpp": None})
        git(self.root, "checkout", "-q", "decomp-complete-4.0")
        self.first = self.commit("carried earlier", {"src/Game/b.cpp": "b2\n"})
        self.sod_carry(self.first)
        self.whole = self.commit("Change the game\n\nWhy.\n\nCo-Authored-By: A <a@b>",
                                 {"src/Game/a.cpp": "a2\n"})
        self.editor = self.commit("Change the editor", {"src/Editor/MapView.cpp": "v2\n",
                                                        "src/CampaignEditor/c.cpp": "c\n"})
        self.part = self.commit("Change the game and bank it", {"src/Game/b.cpp": "b3\n",
                                                                "README.md": "decomp 2\n"})
        self.generator = self.commit("Change the generator", {"src/Editor/rmg.cpp": "r2\n",
                                                              "src/Editor/zone.cpp": "z\n"})

    def sod_carry(self, commit):
        git(self.root, "checkout", "-q", "decomp-sod-chs-3.1")
        git(self.root, "cherry-pick", commit)
        git(self.root, "commit", "-q", "--amend", "-F", "-",
            input=ripple.carried_message(self.git, commit))
        git(self.root, "checkout", "-q", "decomp-complete-4.0")

    def worklist(self):
        return ripple.worklist(self.git, self.graph.edge_into("sod", "mirror"),
                               self.git.commit("decomp-complete-4.0"),
                               self.git.commit("decomp-sod-chs-3.1"))

    def test_classification_by_path_rules(self):
        work = self.worklist()
        self.assertEqual(work.last, self.first)
        kinds = {pick.commit: pick for pick in work.picks}
        self.assertEqual(kinds[self.whole].kind, "whole")
        self.assertEqual(kinds[self.editor].kind, "none")
        self.assertEqual(kinds[self.part].kind, "part")
        self.assertEqual(kinds[self.part].excluded, ("README.md",))
        # rmg.cpp is in the SoD tree; zone.cpp is new but the game manifest compiles it.
        self.assertEqual(kinds[self.generator].kind, "whole")
        self.assertEqual([p.commit for p in work.picks],
                         [self.whole, self.editor, self.part, self.generator])
        edges, _ = self.edges()
        self.assertEqual(edges["sod"].state, "behind")
        self.assertIn("2 to carry whole, 1 in part, 1 not to carry", edges["sod"].summary)

    def test_patch_equivalent_and_same_subject_commits_count_as_carried(self):
        git(self.root, "checkout", "-q", "decomp-sod-chs-3.1")
        git(self.root, "cherry-pick", self.whole)                 # no from line
        self.commit("Change the generator", {"src/Editor/rmg.cpp": "r2 by hand\n"})
        git(self.root, "checkout", "-q", "decomp-complete-4.0")
        commits = [pick.commit for pick in self.worklist().picks]
        self.assertNotIn(self.whole, commits)
        self.assertNotIn(self.generator, commits)

    def test_level_when_only_excluded_commits_remain(self):
        self.sod_carry(self.whole)
        work = ripple.worklist(self.git, self.graph.edge_into("sod", "mirror"), self.editor,
                               self.git.commit("decomp-sod-chs-3.1"))
        self.assertTrue(work.level)
        self.assertEqual([p.kind for p in work.picks], ["none"])

    def test_apply_carries_whole_commits_and_stops_at_a_partial_pick(self):
        log = self.log()
        rc = ripple.mirror(self.root, self.graph, "decomp-sod-chs-3.1", apply=True,
                           fetch_first=False, log=log)
        self.assertEqual(rc, 1)
        out = log.out.text()
        self.assertIn(f"STOPPED at {self.part[:9]}", out)
        self.assertIn("needs a partial pick", out)
        message = git(self.root, "log", "-1", "--format=%B", "decomp-sod-chs-3.1")
        self.assertEqual(message, f"Change the game\n\nWhy.\n\n(from Complete {self.whole[:9]})"
                                  "\n\nCo-Authored-By: A <a@b>")
        self.assertEqual(git(self.root, "show", "decomp-sod-chs-3.1:src/Game/a.cpp"), "a2")
        tree = self.root / "build/ripple/mirror-sod"
        self.assertTrue(tree.is_dir())
        # The printed recipe carries the shared part; the next run goes on.
        recipe = [line.strip() for line in log.out if line.strip().startswith("git ")]
        for line in recipe:
            subprocess.run(line, shell=True, cwd=tree, check=True, capture_output=True)
        self.assertEqual(git(tree, "show", "HEAD:README.md"), "sod")
        self.assertEqual(git(tree, "show", "HEAD:src/Game/b.cpp"), "b3")
        self.assertIn(f"(from Complete {self.part[:9]})", git(tree, "log", "-1", "--format=%B"))
        log = self.log()
        rc = ripple.mirror(self.root, self.graph, "sod", apply=True, fetch_first=False, log=log)
        self.assertEqual(rc, 0, log.out.text())
        self.assertFalse(tree.exists())
        self.assertTrue(self.worklist().level)
        self.assertEqual(git(self.root, "show", "decomp-sod-chs-3.1:src/Editor/zone.cpp"), "z")

    def test_apply_stops_at_a_conflict_with_the_from_line_ready(self):
        git(self.root, "checkout", "-q", "decomp-sod-chs-3.1")
        self.commit("SoD's own a.cpp", {"src/Game/a.cpp": "chinese\n"})
        git(self.root, "checkout", "-q", "decomp-complete-4.0")
        log = self.log()
        rc = ripple.mirror(self.root, self.graph, "sod", apply=True, fetch_first=False, log=log)
        self.assertEqual(rc, 1)
        self.assertIn("it conflicts in 1 file(s)", log.out.text())
        self.assertIn("  src/Game/a.cpp", log.out)
        tree = self.root / "build/ripple/mirror-sod"
        (tree / "src/Game/a.cpp").write_text("resolved\n")
        git(tree, "add", "src/Game/a.cpp")
        subprocess.run(["git", "-c", "core.editor=true", "cherry-pick", "--continue"], cwd=tree,
                       check=True, capture_output=True)
        self.assertIn(f"(from Complete {self.whole[:9]})", git(tree, "log", "-1", "--format=%B"))
        with self.assertRaisesRegex(ripple.RippleError, "checked out at"):
            ripple.downstream_checkout(self.git, self.graph, self.graph.branch("sod"),
                                       self.root / "build/ripple/elsewhere", self.log())

    def test_apply_stops_at_a_commit_already_on_the_downstream_branch(self):
        git(self.root, "checkout", "-q", "decomp-sod-chs-3.1")
        self.commit("A wider SoD change", {"src/Game/a.cpp": "a2\n", "src/Game/c.cpp": "c\n"})
        git(self.root, "checkout", "-q", "decomp-complete-4.0")
        log = self.log()
        rc = ripple.mirror(self.root, self.graph, "sod", apply=True, fetch_first=False, log=log)
        self.assertEqual(rc, 1)
        self.assertIn("already on decomp-sod-chs-3.1 (the pick is empty)", log.out.text())
        tree = self.root / "build/ripple/mirror-sod"
        git(tree, "commit", "-q", "--allow-empty", "--no-edit")
        self.assertIn(f"(from Complete {self.whole[:9]})", git(tree, "log", "-1", "--format=%B"))
        self.assertNotIn(self.whole, [p.commit for p in self.worklist().picks])

    def test_a_merge_with_its_own_changes_is_carried_by_hand(self):
        git(self.root, "checkout", "-q", "-b", "side", self.generator)
        side = self.commit("Side change", {"src/Game/a.cpp": "side\n"})
        git(self.root, "checkout", "-q", "decomp-complete-4.0")
        main = self.commit("Main change", {"src/Game/a.cpp": "main\n"})
        subprocess.run(["git", "merge", "-q", "side"], cwd=self.root, capture_output=True)
        (self.root / "src/Game/a.cpp").write_text("both\n")
        git(self.root, "add", "src/Game/a.cpp")
        git(self.root, "commit", "-q", "--no-edit")
        merge = git(self.root, "rev-parse", "HEAD")
        kinds = {p.commit: (p.kind, p.shared) for p in self.worklist().picks}
        self.assertEqual(kinds[side][0], "whole")
        self.assertEqual(kinds[main][0], "whole")
        self.assertEqual(kinds[merge], ("merge", ("src/Game/a.cpp",)))

    def test_status_json(self):
        out = Lines()
        rc = ripple.status(self.git, self.graph, fetch_first=False, as_json=True, out=out)
        self.assertEqual(rc, 1)
        data = json.loads(out.text())
        engine = next(b for b in data["branches"] if b["key"] == "engine")
        self.assertEqual(engine["about"], "Hand-edited, compatible engine")
        sod = next(e for e in data["edges"] if e["to"] == "sod")
        self.assertEqual(sod["last_carried"], self.first)
        self.assertEqual([p["kind"] for p in sod["picks"]], ["whole", "none", "part", "whole"])

    def test_worklist_only_lists_without_apply(self):
        log = self.log()
        rc = ripple.mirror(self.root, self.graph, "sod", apply=False, fetch_first=False, log=log)
        self.assertEqual(rc, 1)
        out = log.out.text()
        self.assertIn("carry in part (1):", out)
        self.assertIn("leaves out: README.md", out)
        self.assertFalse((self.root / "build/ripple").exists())


class MergeTests(Repo):
    def setUp(self):
        super().setUp()
        self.first = self.export(self.base)
        git(self.root, "checkout", "-q", "-b", "engine-complete-4.0", self.first)
        self.engine = self.commit("Type-safe engine interface", {"engine.h": "enum class Id {};\n"})
        git(self.root, "checkout", "-q", "-b", "new-world")
        self.commit("New World adds a generator", {"tools/Cargo.toml": "[workspace]\n"})
        git(self.root, "checkout", "-q", "decomp-complete-4.0")
        self.push("decomp-complete-4.0", "source-complete-4.0", "engine-complete-4.0",
                  "new-world")
        git(self.root, "fetch", "-q", "origin")

    def test_export_reaches_new_world_through_hand_edited_engine(self):
        decomp = self.commit("more", {"src/Game/a.cpp": "a2\n"})
        second = self.export(decomp, "int y;\n")
        self.push("decomp-complete-4.0", "source-complete-4.0")
        seen = []

        def check(check, tree, root, log):
            seen.append(check.name)
            self.assertEqual((tree / "a.cpp").read_text(), "int y;\n")
            self.assertEqual((tree / "engine.h").read_text(), "enum class Id {};\n")
            return ripple.CheckResult(check, "passed")

        log = self.log()
        rc = ripple.merge(self.root, self.graph, "engine", push=True, fetch_first=False,
                          log=log, runner=check)
        self.assertEqual(rc, 0, log.out.text())
        engine = git(self.origin, "rev-parse", "engine-complete-4.0")
        self.assertTrue(self.git.is_ancestor(second, engine))
        self.assertTrue(self.git.is_ancestor(self.engine, engine))
        self.assertIn(f"The export of decomp {decomp[:9]}.",
                      git(self.root, "log", "-1", "--format=%B", engine))
        edges, _ = self.edges()
        self.assertEqual(edges["engine"].state, "level")
        self.assertEqual(edges["new-world"].state, "behind")

        log = self.log()
        rc = ripple.merge(self.root, self.graph, "new-world", push=True, fetch_first=False,
                          log=log, runner=check)
        self.assertEqual(rc, 0, log.out.text())
        new_world = git(self.origin, "rev-parse", "new-world")
        self.assertTrue(self.git.is_ancestor(engine, new_world))
        self.assertEqual(git(self.origin, "show", "new-world:tools/Cargo.toml"), "[workspace]")
        self.assertEqual(git(self.origin, "ls-tree", "--name-only", second), "a.cpp")
        self.assertEqual(seen, ["engine build", "tests"])
        for branch in ("engine", "new-world"):
            self.assertFalse((self.root / f"build/ripple/merge-{branch}").exists())

    def test_new_world_push_waits_for_local_engine_merge(self):
        self.export(self.commit("more", {"src/Game/a.cpp": "a2\n"}), "int y;\n")
        self.push("decomp-complete-4.0", "source-complete-4.0")
        ripple.merge(self.root, self.graph, "engine", push=False, fetch_first=False,
                     log=self.log(), runner=passed)
        with self.assertRaisesRegex(ripple.RippleError, "push engine-complete-4.0 first"):
            ripple.merge(self.root, self.graph, "new-world", push=True, fetch_first=False,
                         log=self.log(), runner=passed)

    def test_push_waits_for_the_upstream_push(self):
        self.export(self.commit("more", {"src/Game/a.cpp": "a2\n"}), "int y;\n")
        with self.assertRaisesRegex(ripple.RippleError, "push source-complete-4.0 first"):
            ripple.merge(self.root, self.graph, "engine", push=True, fetch_first=False,
                         log=self.log(), runner=passed)

    def test_conflict_leaves_the_worktree(self):
        git(self.root, "checkout", "-q", "engine-complete-4.0")
        self.commit("A manual engine edit", {"a.cpp": "int engine;\n"})
        git(self.root, "checkout", "-q", "decomp-complete-4.0")
        self.export(self.commit("more", {"src/Game/a.cpp": "a2\n"}), "int y;\n")
        log = self.log()
        rc = ripple.merge(self.root, self.graph, "engine", push=False, fetch_first=False, log=log,
                          runner=passed)
        self.assertEqual(rc, 1)
        self.assertIn("conflicts in 1 file(s)", log.out.text())
        self.assertIn("  a.cpp", log.out)
        tree = self.root / "build/ripple/merge-engine"
        self.assertTrue((tree / "a.cpp").read_text().startswith("<<<<<<<"))
        with self.assertRaisesRegex(ripple.RippleError, "in the middle of a merge"):
            ripple.merge(self.root, self.graph, "engine", push=False, fetch_first=False,
                         log=self.log(), runner=passed)

    def readmes(self, source, engine):
        """A README on both branches: `source` changes it after engine made it its own."""
        lines = "".join(f"{number}\n" for number in range(20))
        git(self.root, "checkout", "-q", "source-complete-4.0")
        self.commit("A README", {"README.md": lines})
        git(self.root, "checkout", "-q", "engine-complete-4.0")
        git(self.root, "merge", "-q", "--no-edit", "source-complete-4.0")
        self.commit("A manual engine README", {"README.md": engine(lines)})
        git(self.root, "checkout", "-q", "source-complete-4.0")
        self.commit("Another README and code", {"README.md": source(lines), "new.cpp": "new\n"})
        git(self.root, "checkout", "-q", "decomp-complete-4.0")
        log = self.log()
        rc = ripple.merge(self.root, self.graph, "engine", push=False, fetch_first=False,
                          log=log, runner=passed)
        self.assertEqual(rc, 0, log.out.text())
        self.assertEqual(git(self.root, "show", "engine-complete-4.0:README.md") + "\n",
                         engine(lines))
        self.assertEqual(git(self.root, "show", "engine-complete-4.0:new.cpp"), "new")
        self.assertIn("engine-complete-4.0 keeps its own README.md", log.out.text())
        parents = git(self.root, "rev-list", "--parents", "-1", "engine-complete-4.0").split()
        self.assertEqual(len(parents), 3)
        self.assertNotIn("#", git(self.root, "log", "-1", "--format=%B", "engine-complete-4.0"))

    def test_the_receiving_branch_keeps_its_own_files(self):
        """Where Git would merge them without a conflict and have parts of both."""
        self.readmes(lambda lines: "source\n" + lines, lambda lines: lines + "engine\n")

    def test_a_conflict_in_an_own_file_does_not_stop_the_merge(self):
        self.readmes(lambda lines: "source\n" + lines, lambda lines: "engine\n" + lines)

    def test_failed_check_keeps_the_merge_local(self):
        self.export(self.commit("more", {"src/Game/a.cpp": "a2\n"}), "int y;\n")
        before = git(self.origin, "rev-parse", "engine-complete-4.0")
        rc = ripple.merge(self.root, self.graph, "engine", push=False, fetch_first=False,
                          log=self.log(), runner=failed)
        self.assertEqual(rc, 1)
        self.assertTrue((self.root / "build/ripple/merge-engine").is_dir())
        self.assertEqual(git(self.origin, "rev-parse", "engine-complete-4.0"), before)

    def test_a_missing_needed_path_skips_the_check(self):
        check = ripple.Check("tests", ("false",), needs="tools/Cargo.toml")
        result = ripple.run_check(check, self.root, self.root, self.log())
        self.assertEqual(result.state, "skipped")


class ExportTests(Repo):
    def setUp(self):
        super().setUp()
        self.generated = []

    def generate(self, root, out, branch, log):
        self.generated.append(branch)
        (out / "src").mkdir(parents=True)
        (out / GENERATED_MARKER).write_text(GENERATED_MARKER_CONTENT)
        (out / "src/a.cpp").write_text(git(root, "show", "HEAD:src/Game/a.cpp"))
        (out / PROVENANCE_FILE).write_text(source_state(root) + "\n")
        with contextlib.redirect_stdout(io.StringIO()):
            publish.publish(root, out, branch)

    def run_export(self, push, runner=passed):
        return ripple.export(self.root, self.graph, push=push, fetch_first=False,
                             log=self.log(), generate=self.generate, runner=runner)

    def test_refuses_a_dirty_checkout_and_another_branch(self):
        (self.root / "notes.txt").write_text("x\n")
        with self.assertRaisesRegex(ripple.RippleError, "dirty checkout"):
            self.run_export(push=False)
        (self.root / "notes.txt").unlink()
        git(self.root, "checkout", "-q", "-b", "lane/x")
        with self.assertRaisesRegex(ripple.RippleError, "on lane/x"):
            self.run_export(push=False)
        self.assertEqual(self.generated, [])

    def test_exports_checks_and_pushes_a_fast_forward(self):
        self.push("decomp-complete-4.0")
        self.assertEqual(self.run_export(push=True), 0)
        source = self.git.commit("refs/heads/source-complete-4.0")
        self.assertEqual(git(self.origin, "rev-parse", "source-complete-4.0"), source)
        self.assertEqual(ripple.recorded_source(self.git, source), self.base)
        self.commit("more", {"src/Game/a.cpp": "a2\n"})
        self.push("decomp-complete-4.0")
        self.assertEqual(self.run_export(push=True), 0)
        self.assertEqual(git(self.origin, "rev-parse", "source-complete-4.0^"), source)
        self.assertFalse(any((self.root / "build/ripple").glob("export-*/")))

    def published(self):
        """A pushed export, then one more decomp commit."""
        self.push("decomp-complete-4.0")
        self.assertEqual(self.run_export(push=True), 0)
        source = self.git.commit("refs/heads/source-complete-4.0")
        self.commit("more", {"src/Game/a.cpp": "a2\n"})
        return source

    def test_a_local_export_continues_the_published_source(self):
        """Without --push, and without a local source branch (issue 368)."""
        source = self.published()
        git(self.root, "branch", "-D", "source-complete-4.0")
        self.assertEqual(self.run_export(push=False), 0)
        self.assertEqual(self.git.commit("refs/heads/source-complete-4.0^"), source)

    def test_an_export_continues_a_source_branch_this_clone_does_not_track(self):
        source = self.published()
        git(self.root, "branch", "-D", "source-complete-4.0")
        git(self.root, "update-ref", "-d", "refs/remotes/origin/source-complete-4.0")
        self.assertEqual(self.run_export(push=False), 0)
        self.assertEqual(self.git.commit("refs/heads/source-complete-4.0^"), source)

    def test_an_export_first_takes_the_newer_published_source(self):
        source = self.published()
        self.push("decomp-complete-4.0")
        self.assertEqual(self.run_export(push=True), 0)
        newer = self.git.commit("refs/heads/source-complete-4.0")
        git(self.root, "branch", "-f", "source-complete-4.0", source)
        self.commit("still more", {"src/Game/a.cpp": "a3\n"})
        self.assertEqual(self.run_export(push=False), 0)
        self.assertEqual(self.git.commit("refs/heads/source-complete-4.0^"), newer)

    def test_a_failed_first_export_leaves_the_published_source(self):
        source = self.published()
        git(self.root, "branch", "-D", "source-complete-4.0")
        self.assertEqual(self.run_export(push=False, runner=failed), 1)
        self.assertEqual(self.git.commit("refs/heads/source-complete-4.0"), source)

    def test_refuses_a_source_branch_that_diverged(self):
        self.push("decomp-complete-4.0")
        self.export(self.base)
        other = git(self.root, "commit-tree", f"{self.base}^{{tree}}", "-m", "someone else's")
        git(self.root, "push", "-q", "origin", f"{other}:refs/heads/source-complete-4.0")
        for push in (True, False):
            with self.assertRaisesRegex(ripple.RippleError, "not be a fast-forward"):
                self.run_export(push=push)
        self.assertEqual(self.generated, [])

    def test_refuses_a_source_branch_checked_out_elsewhere(self):
        self.export(self.base)
        git(self.root, "worktree", "add", "-q", str(Path(self.tmp.name) / "reading"),
            "source-complete-4.0")
        with self.assertRaisesRegex(ripple.RippleError, "checked out at"):
            self.run_export(push=False)
        self.assertEqual(self.generated, [])

    def test_refuses_to_push_an_export_of_an_unpushed_decomp_commit(self):
        self.push("decomp-complete-4.0")
        self.commit("lane work", {"src/Game/a.cpp": "a2\n"})
        with self.assertRaisesRegex(ripple.RippleError, "push decomp-complete-4.0 first"):
            self.run_export(push=True)

    def test_a_failed_check_puts_the_branch_back(self):
        self.assertEqual(self.run_export(push=False), 0)
        source = self.git.commit("refs/heads/source-complete-4.0")
        self.commit("more", {"src/Game/a.cpp": "a2\n"})
        self.assertEqual(self.run_export(push=False, runner=failed), 1)
        self.assertEqual(self.git.commit("refs/heads/source-complete-4.0"), source)


class ConfigTests(unittest.TestCase):
    def test_the_repository_config_loads(self):
        root = Path(__file__).resolve().parents[2]
        graph = ripple.load_file(root)
        self.assertEqual(graph.only("export").down.ref, "source-complete-4.0")
        self.assertEqual(graph.edge_into("engine-complete-4.0", "merge").up.key, "source")
        self.assertEqual(graph.edge_into("new-world", "merge").up.key, "engine")
        self.assertEqual([e.down.key for e in graph.edges if e.up.key == "source"], ["engine"])
        variants = {"era", "hota", "hd"}
        self.assertEqual({e.down.key for e in graph.edges if e.up.key == "engine"},
                         variants | {"new-world"})
        self.assertEqual({e.down.key for e in graph.edges if e.up.key == "new-world"},
                         {f"new-world-{variant}" for variant in variants})
        self.assertTrue(any(c.sha256 for c in graph.only("export").checks))
        for key in ("engine", "new-world"):
            checks = graph.edge_into(key, "merge").checks
            self.assertTrue(any(c.needs is None for c in checks))
            self.assertFalse(any(c.sha256 for c in checks))
            self.assertEqual(graph.edge_into(key, "merge").own, ("README.md", "AGENTS.md"))
        # Chinese SoD is finished: nothing is carried to it.
        with self.assertRaises(ripple.RippleError):
            graph.edge_into("decomp-sod-chs-3.1", "mirror")

    def test_refusals(self):
        with self.assertRaisesRegex(ripple.RippleError, "kind"):
            ripple.load('[branch.a]\nref = "a"\n[branch.b]\nref = "b"\n'
                        '[[edge]]\nfrom = "a"\nto = "b"\nkind = "copy"\n')
        with self.assertRaisesRegex(ripple.RippleError, "planned"):
            ripple.load('[branch.a]\n')
        graph = ripple.load(CONFIG)
        with self.assertRaisesRegex(ripple.RippleError, "by mirror, not merge"):
            graph.edge_into("sod", "merge")
        with self.assertRaisesRegex(ripple.RippleError, "nothing is carried to decomp-loki-1.0"):
            graph.edge_into("loki", "merge")
        with self.assertRaisesRegex(ripple.RippleError, "`own` belongs to a merge edge"):
            ripple.load('[branch.a]\nref = "a"\n[branch.b]\nref = "b"\n'
                        '[[edge]]\nfrom = "a"\nto = "b"\nkind = "export"\nown = ["x"]\n')
        with self.assertRaisesRegex(ripple.RippleError, "planned"):
            graph.edge_into("era", "merge")

    def test_glob(self):
        self.assertTrue(ripple._glob("config/**/*.h3maped.*").match("config/units.h3maped.toml"))
        self.assertTrue(ripple._glob("config/**/*.h3maped.*").match("config/a/b.h3maped.tsv"))
        self.assertFalse(ripple._glob("config/*.tsv").match("config/a/b.tsv"))
        self.assertFalse(ripple._glob("README.md").match("docs/README.md"))


if __name__ == "__main__":
    unittest.main()

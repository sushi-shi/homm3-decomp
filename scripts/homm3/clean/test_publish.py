"""The local generated-branch flow of `homm3 clean --publish`."""
import subprocess
import tempfile
import unittest
from pathlib import Path

from homm3.clean import publish
from homm3.clean.source import (GENERATED_MARKER, GENERATED_MARKER_CONTENT, PROVENANCE_FILE,
                                CleanError, source_state)


def git(cwd, *argv):
    return subprocess.run(("git", *argv), cwd=cwd, check=True, text=True,
                          capture_output=True).stdout.strip()


class PublishTest(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        root = Path(self.tmp.name)
        self.repo = root / "repo"
        self.repo.mkdir()
        git(self.repo, "init", "-q", "-b", "decomp-complete-4.0")
        git(self.repo, "config", "user.name", "Test")
        git(self.repo, "config", "user.email", "test@example.invalid")
        (self.repo / ".gitignore").write_text("build/\n")
        (self.repo / "src.cpp").write_text("VA(0x1, 0x2)\nint x;\n")
        git(self.repo, "add", ".")
        git(self.repo, "commit", "-q", "-m", "decomp")
        self.out = self.repo / "build/clean"
        self.generate("int x;\n")

    def tearDown(self):
        self.tmp.cleanup()

    def generate(self, text):
        if self.out.exists():
            import shutil
            shutil.rmtree(self.out)
        (self.out / "src").mkdir(parents=True)
        (self.out / GENERATED_MARKER).write_text(GENERATED_MARKER_CONTENT)
        (self.out / "src/a.cpp").write_text(text)
        (self.out / PROVENANCE_FILE).write_text(source_state(self.repo) + "\n")

    def files(self, ref="source-complete-4.0"):
        return git(self.repo, "ls-tree", "-r", "--name-only", ref).split("\n")

    def count(self, ref="source-complete-4.0"):
        return int(git(self.repo, "rev-list", "--count", ref))

    def test_creates_then_adds_a_commit_on_top(self):
        decomp = git(self.repo, "rev-parse", "HEAD")
        publish.publish(self.repo, self.out, "source-complete-4.0")
        self.assertEqual(self.files(), ["src/a.cpp"])
        message = git(self.repo, "log", "-1", "--format=%B", "source-complete-4.0")
        self.assertIn(publish.PROVENANCE, message)
        self.assertIn(f"Source-Commit: {decomp}", message)
        self.assertEqual(self.count(), 1)
        tip = git(self.repo, "rev-parse", "source-complete-4.0")

        publish.publish(self.repo, self.out, "source-complete-4.0")    # nothing new
        self.assertEqual(git(self.repo, "rev-parse", "source-complete-4.0"), tip)

        (self.repo / "src.cpp").write_text("VA(0x1, 0x2)\nint y;\n")
        git(self.repo, "commit", "-q", "-am", "decomp 2")
        decomp2 = git(self.repo, "rev-parse", "HEAD")
        self.generate("int y;\n")
        publish.publish(self.repo, self.out, "source-complete-4.0")
        self.assertEqual(git(self.repo, "show", "source-complete-4.0:src/a.cpp"), "int y;")
        self.assertEqual(self.count(), 2)
        self.assertEqual(git(self.repo, "rev-parse", "source-complete-4.0^"), tip)
        self.assertIn(f"Source-Commit: {decomp2}",
                      git(self.repo, "log", "-1", "--format=%B", "source-complete-4.0"))
        self.assertEqual(git(self.repo, "rev-parse", "--abbrev-ref", "HEAD"),
                         "decomp-complete-4.0")
        self.assertEqual(git(self.repo, "worktree", "list").count("\n"), 0)

    def test_unchanged_output_from_a_new_source_records_the_new_source(self):
        publish.publish(self.repo, self.out, "source-complete-4.0")
        (self.repo / "notes.txt").write_text("x\n")
        git(self.repo, "add", "notes.txt")
        git(self.repo, "commit", "-q", "-m", "decomp 2")
        decomp2 = git(self.repo, "rev-parse", "HEAD")
        self.generate("int x;\n")
        publish.publish(self.repo, self.out, "source-complete-4.0")
        self.assertEqual(self.count(), 2)
        self.assertEqual(self.files(), ["src/a.cpp"])
        self.assertIn(f"Source-Commit: {decomp2}",
                      git(self.repo, "log", "-1", "--format=%B", "source-complete-4.0"))

    def test_executable_bits_do_not_depend_on_the_checkouts_file_mode(self):
        git(self.repo, "config", "core.fileMode", "false")
        (self.out / "tool.py").write_text("print()\n")
        (self.out / "tool.py").chmod(0o755)
        publish.publish(self.repo, self.out, "source-complete-4.0")
        modes = {line.split("\t")[1]: line.split(" ")[0] for line in git(
            self.repo, "ls-tree", "-r", "source-complete-4.0").split("\n")}
        self.assertEqual(modes, {"src/a.cpp": "100644", "tool.py": "100755"})

    def test_merge_targets_cannot_be_regenerated_even_with_an_export_at_the_tip(self):
        config = Path("config/branches.toml")
        (self.repo / config).parent.mkdir()
        (self.repo / config).write_text((Path(__file__).resolve().parents[3] / config).read_text())
        git(self.repo, "add", str(config))
        git(self.repo, "commit", "-q", "-m", "configure branches")
        self.generate("int x;\n")
        publish.publish(self.repo, self.out, "source-complete-4.0")
        for ref, key in (("engine-complete-4.0", "engine"), ("new-world", "new-world")):
            git(self.repo, "branch", ref, "source-complete-4.0")
            with self.assertRaisesRegex(CleanError, f"ripple merge {key}"):
                publish.publish(self.repo, self.out, ref)

    def test_refusals(self):
        with self.assertRaisesRegex(CleanError, "source branch"):
            publish.publish(self.repo, self.out, "decomp-complete-4.0")
        git(self.repo, "branch", "handmade")
        with self.assertRaisesRegex(CleanError, "non-generated"):
            publish.publish(self.repo, self.out, "handmade")
        (self.out / GENERATED_MARKER).unlink()
        with self.assertRaisesRegex(CleanError, "ungenerated"):
            publish.publish(self.repo, self.out, "source-complete-4.0")
        self.generate("int x;\n")
        (self.repo / "src.cpp").write_text("dirty\n")
        with self.assertRaisesRegex(CleanError, "dirty source"):
            publish.publish(self.repo, self.out, "source-complete-4.0")

    def test_tree_must_come_from_the_clean_head(self):
        (self.repo / "src.cpp").write_text("VA(0x1, 0x2)\nint z;\n")
        git(self.repo, "commit", "-q", "-am", "decomp 2")        # tree now stale
        with self.assertRaisesRegex(CleanError, "not generated from this clean checkout"):
            publish.publish(self.repo, self.out, "source-complete-4.0")
        (self.repo / "untracked.cpp").write_text("x\n")
        self.generate("int z;\n")                               # from a dirty checkout
        (self.repo / "untracked.cpp").unlink()
        with self.assertRaisesRegex(CleanError, "not generated from this clean checkout"):
            publish.publish(self.repo, self.out, "source-complete-4.0")

    def test_checked_out_branch_is_refused(self):
        publish.publish(self.repo, self.out, "source-complete-4.0")
        view = Path(self.tmp.name) / "view"
        git(self.repo, "worktree", "add", "-q", str(view), "source-complete-4.0")
        (self.repo / "src.cpp").write_text("VA(0x1, 0x2)\nint w;\n")
        git(self.repo, "commit", "-q", "-am", "decomp 2")
        self.generate("int w;\n")
        with self.assertRaisesRegex(CleanError, "checked out"):
            publish.publish(self.repo, self.out, "source-complete-4.0")

if __name__ == "__main__":
    unittest.main()

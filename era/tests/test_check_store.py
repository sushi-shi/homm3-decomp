"""The counters in these tests replace external programs. Never launch Wine."""
from concurrent.futures import ThreadPoolExecutor
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import threading
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import check_store
import pack


class CheckStore(unittest.TestCase):
    def setUp(self):
        work = tempfile.TemporaryDirectory()
        self.addCleanup(work.cleanup)
        self.root = Path(work.name)
        self.cache = self.root / "store"
        self.store = check_store.Store(self.cache)
        self.events = []

    def step(self, source, recipe="check"):
        return self.store.check("case", recipe, {"source": source}, lambda: self.events.append(recipe))

    def test_move_touch_modify_revert(self):
        a, b = self.root / "a", self.root / "b"
        a.mkdir()
        (a / "rule").write_bytes(b"first")
        self.assertTrue(self.step(a))
        shutil.copytree(a, b)
        file = b / "rule"
        os.utime(file, (42, 42))
        self.assertFalse(self.step(b))
        file.write_bytes(b"other")
        os.utime(file, (42, 42))
        self.assertTrue(self.step(b))
        file.write_bytes(b"first")
        self.assertFalse(self.step(b))
        self.assertTrue(self.step(b, "different invocation"))
        self.assertEqual(self.events, ["check", "check", "different invocation"])

    def test_dry_runs_are_read_only(self):
        plan = check_store.Store(self.cache, plan=True, report=lambda *args: self.events.append(args))
        plan.check("a", "case", {"wine": b"original"}, self.fail)
        self.assertFalse(self.cache.exists())
        self.store.check("a", "case", {"wine": b"original"}, lambda: None)
        plan.check("a", "case", {"wine": b"original"}, self.fail)
        plan.check("a", "case", {"wine": b"another"}, self.fail)
        self.assertEqual([e[0] for e in self.events], ["pending", "cached", "pending"])
        self.assertIn("changed wine", self.events[-1][1])
        self.assertEqual(len(list(self.cache.rglob("*.json"))), 1)

    def test_no_success_for_failures_mutations_or_partial_records(self):
        file = self.root / "source"
        file.write_bytes(b"one")
        def fail():
            raise RuntimeError("interrupted check")

        with self.assertRaises(RuntimeError):
            self.store.check("x", "check", {"source": file}, fail)
        with self.assertRaisesRegex(ValueError, "changed while running"):
            self.store.check("x", "check", {"source": file}, lambda: file.write_bytes(b"two"))
        self.assertFalse(list(self.cache.rglob("*.json")))
        file.write_bytes(b"one")
        self.assertTrue(self.step(file))
        record, = self.cache.rglob("*.json")
        record.write_bytes(b"{")
        self.assertTrue(self.step(file))
        self.assertFalse(self.step(file))

    def test_concurrent_requests_share_one_execution(self):
        rendezvous = threading.Barrier(4)

        def enter(_):
            rendezvous.wait(timeout=10)
            return self.step(b"source")

        with ThreadPoolExecutor(max_workers=4) as pool:
            self.assertEqual(sum(pool.map(enter, range(4))), 1)
        self.assertEqual(self.events, ["check"])

    def test_analysis_and_link_have_separate_dependencies(self):
        analyzer, linker = self.root / "analyzer", self.root / "EraLink"
        library = self.root / ("EraLuau.dll" if os.name == "nt" else "libEraLuau.so")
        package = self.root / "case.pack"
        for file in (analyzer, linker, library, package):
            file.write_bytes(file.name.encode())
        tree = self.root / "staging"
        tree.mkdir()
        script = tree / "example.luau"
        script.write_bytes(b"--!strict\nreturn {}\n")

        def build(selection):
            pack.analyze(analyzer, tree, self.store)
            pack.linked_profile(linker, package, "selection", selection, self.store)

        def record(argv, **kwargs):
            self.events.append(Path(argv[0]).name)
            return subprocess.CompletedProcess(argv, 0, stdout="", stderr="")

        with patch.object(pack.subprocess, "run", record):
            build(["b", "a"])
            build(["a", "b"])
            self.assertEqual(self.events, ["analyzer", "EraLink"])
            build(["a"])
            library.write_bytes(b"new runtime")
            build(["a"])
            script.write_bytes(b"new types")
            build(["a"])
            self.assertEqual(self.events, ["analyzer", "EraLink", "EraLink", "EraLink", "analyzer"])

    def test_an_inactive_rule_is_physically_absent(self):
        programs = {"local": b'local helper = require("./helper")',
                    "helper": b"return 1", "other": b"return 2"}
        modules = {"one": {"bindings": [{"rule": "local", "at": [{"on": "income"}]}]},
                   "two": {"bindings": [{"rule": "other", "at": []}]}}
        reduced = pack.focused(programs, modules, {"site": {}}, ["one"])
        self.assertEqual(set(reduced[0]), {"local", "helper"})
        self.assertEqual(set(reduced[1]), {"one"})
        self.assertEqual(reduced[2], {})
        programs["other"] = b"unrelated edit"
        self.assertEqual(reduced, pack.focused(programs, modules, {}, ["one"]))
        programs["helper"] = b"return 3"
        self.assertNotEqual(reduced, pack.focused(programs, modules, {}, ["one"]))
        programs["helper"] = b"return require(name)"
        self.assertEqual(pack.focused(programs, modules, {}, ["one"])[0], programs)


if __name__ == "__main__":
    unittest.main()

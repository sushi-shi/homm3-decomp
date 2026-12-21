from __future__ import annotations

import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

from homm3.core import cc_wrap, retail_source
from homm3.core.cc_wrap import _compile_staged


class WinePrefixAnchorTests(unittest.TestCase):
    """cc_wrap must pin WINEPREFIX to this tree's prefix.

    The guard used to be `if not Path(os.environ.get("WINEPREFIX", "")).is_dir()`.
    Path("") is PosixPath("."), whose is_dir() is True, so an ABSENT WINEPREFIX
    satisfied the guard and the compile silently ran against the shared ~/.wine
    prefix instead of build/wineprefix. Every unit then failed with
    `fatal error C1083: Cannot open include file: 'va.h'` even though INCLUDE
    named the right directories, and it only looked healthy while a correct
    wineserver happened to be running.
    """

    @staticmethod
    def anchor(environ_value, root):
        env = {} if environ_value is None else {"WINEPREFIX": environ_value}
        return cc_wrap.anchor_wine_prefix(env, root=root)

    def test_absent_prefix_is_pinned_to_the_tree(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            self.assertEqual(self.anchor(None, root),
                             str(root / "build/wineprefix"))
            self.assertEqual(self.anchor("", root),
                             str(root / "build/wineprefix"))

    def test_stale_prefix_is_pinned_to_the_tree(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            self.assertEqual(self.anchor(str(root / "gone"), root),
                             str(root / "build/wineprefix"))

    def test_existing_prefix_is_respected(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            other = root / "other"
            other.mkdir()
            self.assertEqual(self.anchor(str(other), root), str(other))

    def test_required_prefix_reports_a_missing_tree_prefix(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            with self.assertRaises(cc_wrap.WineUnavailable) as caught:
                cc_wrap.anchor_wine_prefix({}, root=root, require=True)
            self.assertIn("homm3 init", str(caught.exception.code))
            (root / "build/wineprefix").mkdir(parents=True)
            env = {}
            cc_wrap.anchor_wine_prefix(env, root=root, require=True)
            self.assertEqual(env["WINEPREFIX"], str(root / "build/wineprefix"))

    def test_vc6_tools_share_the_anchor(self):
        # The shim and IL capture used `Path(os.environ.get("WINEPREFIX",
        # "")).is_dir()`, true for an unset variable, so `predict-inline
        # --trace` in a worktree ran on ~/.wine and could not find windows.h.
        from homm3.vc6 import il
        from homm3.vc6.shim import build
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / "build/wineprefix").mkdir(parents=True)
            for module in (build, il):
                with self.subTest(module=module.__name__), \
                        patch.dict(os.environ, {}, clear=False), \
                        patch.object(module._common, "REPO", root), \
                        patch.object(module.shutil, "which", return_value="/bin/wine"), \
                        patch.object(cc_wrap, "ensure_wineserver"):
                    os.environ.pop("WINEPREFIX", None)
                    module._ensure_wine_env()
                    self.assertEqual(os.environ["WINEPREFIX"],
                                     str(root / "build/wineprefix"))


class StagedObjectTests(unittest.TestCase):
    def test_timeout_cannot_publish_an_incomplete_object(self):
        with tempfile.TemporaryDirectory() as tmp:
            out = Path(tmp) / "hero.obj"
            out.write_bytes(b"previous")

            def command(staged):
                staged.write_bytes(b"partial")
                return ["CL"]

            with patch.object(subprocess, "Popen") as launch, \
                    patch.object(os, "getpgid", return_value=123), patch.object(os, "killpg"):
                launch.return_value.wait.side_effect = [subprocess.TimeoutExpired("CL", 1), 0]
                output, rc, published = _compile_staged(out, command)
            self.assertIn("timed out", output)
            self.assertEqual((rc, published, out.read_bytes()), (1, False, b"previous"))

    def test_empty_output_cannot_replace_the_previous_object(self):
        with tempfile.TemporaryDirectory() as tmp:
            out = Path(tmp) / "hero.obj"
            out.write_bytes(b"previous")

            def empty(command, staged):
                staged.touch()
                return "", 0

            output, rc, published = _compile_staged(out, lambda path: [str(path)], run=empty)
            self.assertIn("empty object", output)
            self.assertEqual((rc, published, out.read_bytes()), (1, False, b"previous"))

    def test_failed_compile_preserves_the_previous_object(self):
        with tempfile.TemporaryDirectory() as tmp:
            out = Path(tmp) / "hero.obj"
            out.write_bytes(b"previous")

            def fail(command, staged):
                self.assertEqual(command, [str(staged)])
                return "Wine failed", 1

            self.assertEqual(_compile_staged(out, lambda path: [str(path)],
                                             run=fail),
                             ("Wine failed", 1, False))
            self.assertEqual(out.read_bytes(), b"previous")
            self.assertEqual(list(Path(tmp).glob(".*.tmp.obj")), [])

    def test_success_replaces_the_previous_object(self):
        with tempfile.TemporaryDirectory() as tmp:
            out = Path(tmp) / "hero.obj"
            out.write_bytes(b"previous")

            def compile_object(command, staged):
                self.assertEqual(command, [str(staged)])
                staged.write_bytes(b"new object")
                return "", 0

            self.assertEqual(_compile_staged(out, lambda path: [str(path)],
                                             run=compile_object),
                             ("", 0, True))
            self.assertEqual(out.read_bytes(), b"new object")
            self.assertEqual(list(Path(tmp).glob(".*.tmp.obj")), [])

    def test_failed_compile_with_partial_object_preserves_previous_object(self):
        with tempfile.TemporaryDirectory() as tmp:
            out = Path(tmp) / "hero.obj"
            out.write_bytes(b"previous")

            def fail_after_writing(command, staged):
                self.assertEqual(command, [str(staged)])
                staged.write_bytes(b"partial object")
                return "compiler error", 1

            self.assertEqual(_compile_staged(
                out, lambda path: [str(path)], run=fail_after_writing),
                ("compiler error", 1, False))
            self.assertEqual(out.read_bytes(), b"previous")
            self.assertEqual(list(Path(tmp).glob(".*.tmp.obj")), [])


def _fake_tool(directory: Path, name: str, body: str) -> None:
    tool = directory / name
    tool.write_text("#!/bin/sh\n" + body)
    tool.chmod(0o755)


class WinepathFailureTests(unittest.TestCase):
    """A failed `winepath -w` used to surface as a raw CalledProcessError
    traceback with Wine's own explanation discarded (stderr=DEVNULL)."""

    def winepath(self, body: str):
        """Run cc_wrap.winepath_w against a fake `winepath` on PATH."""
        tmp = Path(self.enterContext(tempfile.TemporaryDirectory()))
        _fake_tool(tmp, "winepath", body)
        self.enterContext(patch.dict(os.environ, {
            "PATH": f"{tmp}:{os.environ.get('PATH', '')}",
            "WINEPREFIX": "/x/build/wineprefix"}))
        return lambda path: cc_wrap.winepath_w(path)

    def test_failure_reports_stderr_and_advice(self):
        translate = self.winepath(
            "echo 'wineserver: bind /tmp/.wine-1000: Operation not permitted' >&2\nexit 1\n")
        with self.assertRaises(cc_wrap.WineUnavailable) as caught:
            translate("/x/src/a.cpp")
        message = str(caught.exception.code)
        self.assertIn("Operation not permitted", message)
        self.assertIn("sandbox", message)
        self.assertIn("WINEPREFIX=/x/build/wineprefix", message)
        self.assertIsInstance(caught.exception, SystemExit)

    def test_missing_winepath_names_the_toolchain_shell(self):
        with patch.object(cc_wrap.subprocess, "run", side_effect=FileNotFoundError):
            with self.assertRaises(cc_wrap.WineUnavailable) as caught:
                cc_wrap.winepath_w("/x")
        self.assertIn("nix develop .#build", str(caught.exception.code))

    def test_success_returns_the_translated_path(self):
        translate = self.winepath("echo 'fixme: noise' >&2\necho 'Z:\\x'\n")
        self.assertEqual(translate("/x"), "Z:\\x")

    def test_a_lingering_wine_service_does_not_block_translation(self):
        # Wine may start wineserver/prefix services that inherit the output
        # handles; reading pipes to EOF would wait for them to exit.
        import time
        translate = self.winepath("sleep 20 &\necho 'Z:\\x'\n")
        started = time.monotonic()
        self.assertEqual(translate("/x"), "Z:\\x")
        self.assertLess(time.monotonic() - started, 10)

    def test_compiler_wrapper_exits_without_a_traceback(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            bin_dir = root / "bin"
            bin_dir.mkdir()
            _fake_tool(bin_dir, "wine", "exit 0\n")
            _fake_tool(bin_dir, "wineserver", "exit 0\n")
            _fake_tool(bin_dir, "winepath",
                       "echo 'wineserver: bind: Operation not permitted' >&2\nexit 1\n")
            msvc = root / "msvc"
            (msvc / "bin").mkdir(parents=True)
            (msvc / "bin/CL.EXE").write_bytes(b"")
            src = root / "a.cpp"
            src.write_text("int a;\n")
            scripts = Path(__file__).resolve().parents[2]
            env = dict(os.environ, PATH=f"{bin_dir}:{os.environ.get('PATH', '')}",
                       MSVC_DIR=str(msvc), WINEPREFIX=str(root),
                       PYTHONPATH=str(scripts))
            result = subprocess.run(
                [sys.executable, "-m", "homm3.core.cc_wrap", "--out",
                 str(root / "a.obj"), "--src", str(src), "--", "/c"],
                env=env, capture_output=True, text=True)
        self.assertNotEqual(result.returncode, 0)
        self.assertNotIn("Traceback", result.stderr)
        self.assertIn("Operation not permitted", result.stderr)
        self.assertIn("winepath -w", result.stderr)


if __name__ == "__main__":
    unittest.main()


class UnitCompilerTests(unittest.TestCase):
    """A unit naming a non-default compiler compiles with that toolchain."""

    def tree(self, tmp):
        root = Path(tmp)
        (root / "config").mkdir()
        (root / "src").mkdir()
        (root / "config/units.toml").write_text(
            '[build]\ncompiler = "msvc6.0"\n'
            '[[unit]]\nunit = "lib"\nsource = "src/lib.cpp"\n'
            'compiler = "msvc5.0"\nflags = "p"\n'
            '[[unit]]\nunit = "game"\nsource = "src/game.cpp"\nflags = "p"\n')
        (root / "config/project.toml").write_text(
            '[toolchain]\nlocations = ["build/vc6/msvc"]\n'
            '[toolchain.compilers."msvc5.0"]\nenv = "TEST_VC5"\n'
            'locations = ["build/vc5/msvc"]\n')
        for name in ("vc5", "vc6"):
            (root / "build" / name / "msvc/bin").mkdir(parents=True)
            (root / "build" / name / "msvc/bin/CL.EXE").write_bytes(b"")
        return root

    def test_named_compiler_selects_its_toolchain(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = self.tree(tmp)
            with patch.dict(os.environ, {"MSVC_DIR": str(root / "build/vc6/msvc")}):
                self.assertEqual(cc_wrap.unit_compiler(root / "src/lib.cpp", root), "msvc5.0")
                self.assertEqual(cc_wrap.source_msvc_dir(root / "src/lib.cpp", root),
                                 root / "build/vc5/msvc")
                self.assertIsNone(cc_wrap.unit_compiler(root / "src/game.cpp", root))
                self.assertEqual(cc_wrap.source_msvc_dir(root / "src/game.cpp", root),
                                 root / "build/vc6/msvc")
                self.assertIsNone(cc_wrap.unit_compiler(root / "probe.cpp", root))

    def test_environment_names_the_compiler_tree(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = self.tree(tmp)
            other = root / "nix/msvc"
            (other / "bin").mkdir(parents=True)
            (other / "bin/cl.exe").write_bytes(b"")
            with patch.dict(os.environ, {"TEST_VC5": str(other)}):
                self.assertEqual(cc_wrap.compiler_dir("msvc5.0", root), other)


class PrecompiledHeaderTests(unittest.TestCase):
    """/YX gets a per-object .pch beside the object; /Yc<header> writes and
    /Yu<header> reads the header's one shared file there."""

    def test_no_precompiled_header_leaves_flags_alone(self):
        flags, pch, writes = cc_wrap.precompiled_header(["/O2", "/Gr"], Path("/b/x.obj"))
        self.assertEqual(flags, ["/O2", "/Gr"])
        self.assertIsNone(pch)
        self.assertIsNone(writes)

    def test_automatic_readers_share_the_file_without_deleting_it(self):
        with patch.object(cc_wrap, "winepath_w", str):
            flags, remove, writes = cc_wrap.precompiled_header(
                ["/YXstring"], Path("/b/a.obj"), automatic="a")
            reader = cc_wrap.precompiled_header(
                ["/YXstring"], Path("/b/b.obj"), automatic="a")
        self.assertEqual(remove, Path("/b/a.pch"))
        self.assertEqual(writes, remove)
        self.assertEqual(flags, ["/YXstring", "/Fp/b/a.pch"])
        self.assertEqual(reader, (flags, None, None))

    def test_yx_gets_its_own_file(self):
        with patch.object(cc_wrap, "winepath_w", lambda p: f"W:{p}"):
            flags, pch, writes = cc_wrap.precompiled_header(["/O2", "/YX"], Path("/b/rmg.obj"))
        self.assertEqual(pch, Path("/b/rmg.pch"))
        self.assertEqual(flags, ["/O2", "/YX", "/FpW:/b/rmg.pch"])
        self.assertIsNone(writes)

    def test_named_file_is_respected(self):
        flags, pch, writes = cc_wrap.precompiled_header(["/Yu", "/Fpall.pch"], Path("/b/a.obj"))
        self.assertEqual(flags, ["/Yu", "/Fpall.pch"])
        self.assertIsNone(pch)
        self.assertIsNone(writes)

    def test_yc_writes_the_headers_shared_file(self):
        with patch.object(cc_wrap, "winepath_w", lambda p: f"W:{p}"):
            flags, pch, writes = cc_wrap.precompiled_header(
                ["/O2", "/Yccampaign_editor/stdafx.h"], Path("/b/StdAfx.obj"))
        self.assertEqual(pch, Path("/b/campaign_editor_stdafx.pch"))
        self.assertEqual(writes, pch)
        self.assertEqual(flags[-1], "/FpW:/b/campaign_editor_stdafx.pch")

    def test_yu_reads_the_same_file_and_never_deletes_it(self):
        with patch.object(cc_wrap, "winepath_w", lambda p: f"W:{p}"):
            flags, pch, writes = cc_wrap.precompiled_header(
                ["/O2", '/Yu"campaign_editor/stdafx.h"'], Path("/b/MainFrame.obj"))
        self.assertIsNone(pch)
        self.assertIsNone(writes)
        self.assertEqual(flags[-1], "/FpW:/b/campaign_editor_stdafx.pch")

    def test_bare_yc_keeps_a_file_per_object(self):
        with patch.object(cc_wrap, "winepath_w", lambda p: f"W:{p}"):
            flags, pch, writes = cc_wrap.precompiled_header(["/Yc"], Path("/b/a.obj"))
        self.assertEqual(pch, Path("/b/a.pch"))
        self.assertIsNone(writes)


class RetailCompileTests(unittest.TestCase):
    """A unit with a retail compile identity is given to CL under retail's
    path, with the Wine process's clock frozen at retail's second."""

    SPELLING = r"C:\Dev\Heroes 3 Exp 2\Editor\Map Editor.cpp"

    def setUp(self):
        self.root = Path(self.enterContext(tempfile.TemporaryDirectory()))
        self.prefix = self.root / "prefix"
        (self.prefix / "drive_c").mkdir(parents=True)
        (self.prefix / "dosdevices").mkdir()
        (self.prefix / "dosdevices/c:").symlink_to("../drive_c")
        self.source = self.root / "src/editor/MapEditor.cpp"
        self.source.parent.mkdir(parents=True)
        self.source.write_text("int main;\n")
        self.library = self.root / "libfaketime.so.1"
        self.library.write_bytes(b"")
        self.enterContext(patch.dict(os.environ, {"HOMM3_FAKETIME_LIB": str(self.library)}))

    def test_cl_gets_the_retail_spelling_and_a_frozen_clock(self):
        seen = {}

        def fake_run(cmd, out, env=None):
            seen.update(cmd=cmd, env=env)
            return "", 0

        with patch.object(cc_wrap, "_run_cl", fake_run):
            spelled, run = cc_wrap.retail_compile(self.source, self.SPELLING, 967772239,
                                                  [], self.prefix)
            self.assertEqual(spelled, self.SPELLING)
            staged = self.prefix / "drive_c/Dev/Heroes 3 Exp 2/Editor/Map Editor.cpp"
            self.assertEqual(staged.resolve(), self.source.resolve())
            self.assertEqual(run(["wine", "cl", spelled], self.root / "x.obj"), ("", 0))
        self.assertEqual(seen["env"]["FAKETIME"], "2000-09-01 01:37:19")
        self.assertEqual(seen["env"]["TZ"], "UTC")
        self.assertEqual(seen["env"]["LD_PRELOAD"], str(self.library))

    def test_the_clock_reaches_the_wine_process_only(self):
        with patch.object(cc_wrap.subprocess, "Popen") as popen:
            popen.return_value.wait.return_value = 0
            popen.return_value.returncode = 0
            cc_wrap._run_cl(["wine", "cl"], self.root / "x.obj", {"FAKETIME": "2000-09-01 01:37:19"})
            self.assertEqual(popen.call_args.kwargs["env"]["FAKETIME"], "2000-09-01 01:37:19")
            self.assertEqual(popen.call_args.kwargs["env"]["HOMM3_FAKETIME_LIB"], str(self.library))
            cc_wrap._run_cl(["wine", "cl"], self.root / "x.obj")
            self.assertIsNone(popen.call_args.kwargs["env"])
        self.assertNotIn("FAKETIME", os.environ)

    def test_a_compile_whose_link_was_taken_fails(self):
        other = self.root / "other.cpp"
        other.write_text("other\n")

        def stolen(cmd, out, env=None):
            retail_source.stage(self.prefix, self.SPELLING, other)
            return "compiled", 0

        with patch.object(cc_wrap, "_run_cl", stolen):
            _spelled, run = cc_wrap.retail_compile(self.source, self.SPELLING, None,
                                                   [], self.prefix)
            output, rc = run(["wine", "cl"], self.root / "x.obj")
        self.assertEqual(rc, 1)
        self.assertIn("another checkout uses this Wine prefix", output)

    def test_a_header_beside_the_source_is_refused(self):
        beside = self.source.with_name("local.h")
        beside.write_text("\n")
        with self.assertRaises(SystemExit), patch("sys.stderr"):
            cc_wrap.retail_compile(self.source, self.SPELLING, None, [str(beside)], self.prefix)

    def test_a_header_retail_kept_beside_the_source_is_staged_there(self):
        header = self.root / "include/ce/RawStream.h"
        header.parent.mkdir(parents=True)
        header.write_text("\n")
        name = r"C:\Dev\Heroes 3 Exp 2\Editor\RawStream.h"
        with patch.object(cc_wrap, "_run_cl", lambda cmd, out, env=None: ("", 0)):
            spelled, run = cc_wrap.retail_compile(self.source, self.SPELLING, None, [],
                                                  self.prefix, beside=[(name, header)])
            self.assertEqual(run(["wine", "cl", spelled], self.root / "x.obj"), ("", 0))
        staged = self.prefix / "drive_c/Dev/Heroes 3 Exp 2/Editor/RawStream.h"
        self.assertTrue(os.path.samefile(staged, header))

    def test_a_staged_header_must_stand_in_the_source_directory(self):
        header = self.root / "RawStream.h"
        header.write_text("\n")
        with self.assertRaises(SystemExit), patch("sys.stderr"):
            cc_wrap.retail_compile(self.source, self.SPELLING, None, [], self.prefix,
                                   beside=[(r"C:\Dev\Other\RawStream.h", header)])

    def test_beside_alone_is_a_usage_error(self):
        result = subprocess.run(
            [sys.executable, "-m", "homm3.core.cc_wrap", "--out", "x.obj", "--src", "x.cpp",
             "--beside", r"C:\Dev\x.h=x.h", "--", "/c"],
            capture_output=True, text=True,
            env={**os.environ, "PYTHONPATH": str(Path(cc_wrap.__file__).parents[2])})
        self.assertEqual(result.returncode, 2)

    def test_the_tree_spelling_presents_the_directory_with_its_headers(self):
        beside = self.source.with_name("local.h")
        beside.write_text("\n")
        include = self.root / "include"
        include.mkdir()
        sdk = self.root / "elsewhere/msvc/include"
        sdk.mkdir(parents=True)
        spelling = retail_source.tree_spelling(self.root, self.source)
        self.assertEqual(spelling, r"C:\Dev\Heroes 3 Exp 2\src\editor\MapEditor.cpp")
        includes = [(r"C:\Program Files\Microsoft Visual Studio\VC98\INCLUDE", sdk),
                    (retail_source.tree_spelling(self.root, include), include)]
        with patch.object(cc_wrap, "_run_cl", lambda cmd, out, env=None: ("", 0)):
            spelled, run = cc_wrap.retail_compile(
                self.source, spelling, 967766400, [str(beside)], self.prefix,
                includes, root=self.root)
            self.assertEqual(run(["wine", "cl", spelled], self.root / "x.obj"), ("", 0))
        drive = self.prefix / "drive_c"
        self.assertTrue((drive / "Dev/Heroes 3 Exp 2/src").is_symlink())
        self.assertTrue(os.path.samefile(drive / "Dev/Heroes 3 Exp 2/src/editor/local.h", beside))
        self.assertTrue(os.path.samefile(drive / "Dev/Heroes 3 Exp 2/include", include))
        self.assertTrue(os.path.samefile(
            drive / "Program Files/Microsoft Visual Studio/VC98/INCLUDE", sdk))

    def test_an_include_directory_taken_by_another_checkout_fails(self):
        include = self.root / "include"
        include.mkdir()
        other = self.root / "other/include"
        other.mkdir(parents=True)
        name = r"C:\Program Files\Microsoft Visual Studio\VC98\INCLUDE"

        def stolen(cmd, out, env=None):
            retail_source.stage_directory(self.prefix, name, other)
            return "compiled", 0

        with patch.object(cc_wrap, "_run_cl", stolen):
            _spelled, run = cc_wrap.retail_compile(self.source, self.SPELLING, None, [],
                                                   self.prefix, [(name, include)])
            output, rc = run(["wine", "cl"], self.root / "x.obj")
        self.assertEqual(rc, 1)
        self.assertIn("another checkout uses this Wine prefix", output)

    def test_a_frozen_clock_needs_the_build_shell(self):
        with patch.dict(os.environ, {"HOMM3_FAKETIME_LIB": ""}), \
                self.assertRaises(SystemExit), patch("sys.stderr"):
            cc_wrap.retail_compile(self.source, self.SPELLING, 967772239, [], self.prefix)

    def test_compiled_alone_is_a_usage_error(self):
        result = subprocess.run(
            [sys.executable, "-m", "homm3.core.cc_wrap", "--out", "x.obj", "--src", "x.cpp",
             "--compiled", "1", "--", "/c"],
            capture_output=True, text=True,
            env={**os.environ, "PYTHONPATH": str(Path(cc_wrap.__file__).parents[2])})
        self.assertEqual(result.returncode, 2)
        self.assertIn("--compiled needs --retail-source", result.stderr)


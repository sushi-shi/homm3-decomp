#!/usr/bin/env python3
"""Build the game with the test driver and run its scripted tests
(docs/hd-testing.md).

    nix run .#check                    every game suite
    nix run .#check -- unchanged       one suite
    nix run .#check -- --build-only    the game alone

The table at the end counts, for every suite, the tests that passed,
failed or only differ from the HD mod's own pictures ("unlike HD"), the
pictures waiting for approval and the files that are as the mod's.

For one area name its suites, or narrow them with --only
SUITE/VARIANT/TEST globs. The build treats warnings as errors, as the Nix
build commands do, and runs under nice. It needs the tools and libraries
of `nix run .#linux`, whose tests it does not run.
"""

import argparse
import json
import os
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
GAMETEST = ROOT / "tools" / "gametest.py"
sys.path.append(str(ROOT / "tools"))
import gametest  # noqa: E402

# The game with the driver has a build folder of its own.
BUILD = ROOT / "build" / "test-linux"
GAME = BUILD / "Game" / "heroes3"


def build():
    """Configure and build the game like `nix run .#linux`."""
    env = dict(os.environ)
    env.setdefault("CMAKE_BUILD_PARALLEL_LEVEL", "6")
    options = [
        "-DHOMM3_PLATFORM=Linux",
        "-DCMAKE_BUILD_TYPE=RelWithDebInfo",
        "-DHOMM3_WARNINGS_AS_ERRORS=ON",
        "-DHOMM3_TEST_DRIVER=ON",
        "-DHOMM3_DATA=",
    ]
    BUILD.mkdir(parents=True, exist_ok=True)
    log = BUILD / "check-build.log"
    started = time.time()
    with open(log, "w") as out:
        ok = subprocess.run(
            ["nice", "-n", "19", "cmake", "-S", str(ROOT), "-B", str(BUILD),
             "-G", "Ninja"] + options, stdout=out, stderr=subprocess.STDOUT,
            env=env, cwd=ROOT).returncode == 0
        ok = ok and subprocess.run(
            ["nice", "-n", "19", "cmake", "--build", str(BUILD),
             "--target", "Heroes3"], stdout=out, stderr=subprocess.STDOUT,
            env=env, cwd=ROOT).returncode == 0
    print("%-6s %s %4.0f s" % ("built" if ok else "FAILED",
                               GAME.relative_to(ROOT),
                               time.time() - started), file=sys.stderr)
    if not ok:
        print("       see %s" % log, file=sys.stderr)
    return ok


def run_suites(args):
    label = "check-%d" % os.getpid()
    command = [sys.executable, "-I", str(GAMETEST), "run"] + args.suites + [
        "--game", str(GAME), "--label", label, "--jobs", str(args.jobs)]
    for pattern in args.only or []:
        command += ["--only", pattern]
    for option in ("install", "hd_data", "references", "hd_references",
                   "work"):
        value = getattr(args, option)
        if value:
            command += ["--" + option.replace("_", "-"), value]
    subprocess.run(command, cwd=ROOT)
    work = Path(args.work or os.environ.get("HOMM3_TEST_WORK") or
                _configured_work())
    runs = sorted((work / "results").glob("*/*-" + label))
    if not runs or not (runs[-1] / "results.json").is_file():
        return []
    data = json.loads((runs[-1] / "results.json").read_text())
    if data.get("hd_note"):
        print(data["hd_note"])
    return data["results"]


def _configured_work():
    config = Path.home() / ".config" / "homm3" / "tests.toml"
    if config.exists():
        import tomllib
        with open(config, "rb") as file:
            value = tomllib.load(file).get("work")
        if value:
            return Path(value).expanduser()
    return Path.home() / ".cache" / "homm3-tests"


def main():
    parser = argparse.ArgumentParser(
        description="Build the game with the test driver and run its"
                    " scripted tests.")
    parser.add_argument("suites", nargs="*", metavar="SUITE")
    parser.add_argument("--only", action="append",
                        help="SUITE/VARIANT/TEST glob; repeatable")
    parser.add_argument("--jobs", type=int, default=2)
    parser.add_argument("--no-build", action="store_true",
                        help="test the game already built")
    parser.add_argument("--build-only", action="store_true",
                        help="build, run no tests")
    for option in ("--install", "--hd-data", "--references",
                   "--hd-references", "--work"):
        parser.add_argument(option)
    args = parser.parse_args()
    if not args.no_build and not build():
        return 1
    if args.build_only:
        return 0
    if not GAME.exists():
        print("No game with the test driver to run: %s" % GAME,
              file=sys.stderr)
        return 1
    results = run_suites(args)

    print()
    commit = subprocess.run(["git", "-C", str(ROOT), "log", "-1",
                             "--format=%h %s"], capture_output=True,
                            text=True).stdout.strip()
    dirty = subprocess.run(["git", "-C", str(ROOT), "status", "--porcelain",
                            "--untracked-files=no"], capture_output=True,
                           text=True).stdout.strip()
    print("%s at %s%s" % (ROOT, commit, " (with changes)" if dirty else ""))
    print("game %s, built %s" % (GAME.relative_to(ROOT), time.strftime(
        "%Y-%m-%d %H:%M:%S", time.localtime(GAME.stat().st_mtime))))
    print("%-22s %6s %7s %7s %9s %8s %9s %8s" % (
        ("suite",) + gametest.SUMMARY_HEADINGS))
    rows = {}
    for result in results:
        row = rows.setdefault(result["suite"], [0] * 7)
        for column, value in enumerate(gametest.summary_columns(result)):
            row[column] += value
    for key, row in rows.items():
        print("%-22s %6d %7d %7d %9d %8d %9d %8s" % (
            (key,) + tuple(row[:6])
            + (gametest.hd_column(results, key, row[6]),)))
    failed = any(r["status"] not in ("passed", "skipped") for r in results)
    return 1 if failed or not results else 0


if __name__ == "__main__":
    sys.exit(main())

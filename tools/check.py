#!/usr/bin/env python3
"""Build the game and run its tests: the one check (docs/hd-testing.md).

    nix run .#check                    quick: C++17 game with the test
                                       driver, every game suite
    nix run .#check -- unchanged       quick, one suite
    nix run .#check -- --full          both compilers, the editors too,
                                       every suite with both games

The table at the end counts, for every suite, the tests that passed,
failed or only differ from the HD mod's own pictures ("unlike HD"), the
pictures waiting for approval and the files that are as the mod's.

Quick mode is for a lane's own area: name the suites, or narrow them
with --only SUITE/VARIANT/TEST globs. Full mode is what the coordinator
runs before integrating a branch. Builds treat warnings as errors, as the
Nix build commands do, and run one at a time under nice.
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

# Build folders: the programs as shipped, and the game with the driver.
PLAIN = {"cxx17": ROOT / "build" / "cxx17", "vc6": ROOT / "build"}
DRIVER = {"cxx17": ROOT / "build" / "test-cxx17",
          "vc6": ROOT / "build" / "test-vc6"}
PROGRAMS = ["Heroes3", "MapEditor", "CampaignEditor"]


def build(compiler, folder, targets, driver):
    """Configure and build like `nix run .#cxx17` or `nix run .`."""
    env = dict(os.environ)
    env.setdefault("CMAKE_BUILD_PARALLEL_LEVEL", "6")
    if compiler == "vc6":
        env["WINEPREFIX"] = str(ROOT / "build" / "wineprefix")
        env.setdefault("WINEDEBUG", "-all")
        env.setdefault("WINEDLLOVERRIDES", "mscoree,mshtml=")
    options = [
        "-DHOMM3_CHECK_EXECUTABLES=ON",
        "-DHOMM3_CXX17=" + ("ON" if compiler == "cxx17" else "OFF"),
        "-DHOMM3_WARNINGS_AS_ERRORS=ON",
        "-DHOMM3_TEST_DRIVER=" + ("ON" if driver else "OFF"),
        "-DHOMM3_MSVC_DIR=" + env.get("HOMM3_MSVC_DIR", ""),
        "-DHOMM3_MSVC_OVERLAYS=" + env.get("HOMM3_MSVC_OVERLAYS", ""),
        "-DHOMM3_2XSAI_SOURCE=" + env.get("HOMM3_2XSAI_SOURCE", ""),
        "-DHOMM3_2XSAI_GLSL=" + env.get("HOMM3_2XSAI_GLSL", ""),
        "-DHOMM3_FSR1_GLSL=" + env.get("HOMM3_FSR1_GLSL", ""),
    ]
    if driver:
        options += ["-DHOMM3_GAME_EXE=", "-DHOMM3_H3MAPED_EXE=",
                    "-DHOMM3_H3CCMPED_EXE="]
    folder.mkdir(parents=True, exist_ok=True)
    log = folder / "check-build.log"
    started = time.time()
    with open(log, "w") as out:
        ok = subprocess.run(
            ["nice", "-n", "19", "cmake", "-S", str(ROOT), "-B", str(folder),
             "-G", "Ninja"] + options, stdout=out, stderr=subprocess.STDOUT,
            env=env, cwd=ROOT).returncode == 0
        ok = ok and subprocess.run(
            ["nice", "-n", "19", "cmake", "--build", str(folder),
             "--target"] + targets, stdout=out, stderr=subprocess.STDOUT,
            env=env, cwd=ROOT).returncode == 0
    return {"name": "%s %s%s" % (compiler, " ".join(targets),
                                 " (test driver)" if driver else ""),
            "ok": ok, "seconds": time.time() - started, "log": str(log)}


def run_suites(compiler, args):
    game = DRIVER[compiler] / "src" / "Game" / "HEROES3.EXE"
    label = "check-%s-%d" % (compiler, os.getpid())
    command = [sys.executable, "-I", str(GAMETEST), "run"] + args.suites + [
        "--game", str(game), "--label", label, "--jobs", str(args.jobs)]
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
    if not runs:
        return []
    data = json.loads((runs[-1] / "results.json").read_text())
    if data.get("hd_note"):
        print(data["hd_note"])
    for result in data["results"]:
        result["compiler"] = compiler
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
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("suites", nargs="*", metavar="SUITE")
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--quick", action="store_true",
                      help="the C++17 game only (the default)")
    mode.add_argument("--full", action="store_true",
                      help="both compilers, the editors, every suite")
    parser.add_argument("--only", action="append",
                        help="SUITE/VARIANT/TEST glob; repeatable")
    parser.add_argument("--jobs", type=int, default=2)
    parser.add_argument("--no-build", action="store_true",
                        help="test the games already built")
    parser.add_argument("--build-only", action="store_true",
                        help="build, run no tests")
    for option in ("--install", "--hd-data", "--references",
                   "--hd-references", "--work"):
        parser.add_argument(option)
    args = parser.parse_args()
    compilers = ["cxx17", "vc6"] if args.full else ["cxx17"]

    builds = []
    if not args.no_build:
        if args.full:
            for compiler in compilers:
                builds.append(build(compiler, PLAIN[compiler], PROGRAMS,
                                    False))
        for compiler in compilers:
            builds.append(build(compiler, DRIVER[compiler], ["Heroes3"],
                                True))
        for item in builds:
            print("%-6s %-55s %4.0f s" % ("built" if item["ok"] else "FAILED",
                                         item["name"], item["seconds"]),
                  file=sys.stderr)
            if not item["ok"]:
                print("       see " + item["log"], file=sys.stderr)

    if args.build_only:
        return 1 if any(not item["ok"] for item in builds) else 0
    results = []
    for compiler in compilers:
        game = DRIVER[compiler] / "src" / "Game" / "HEROES3.EXE"
        if not game.exists():
            print("No %s game with the test driver to run" % compiler,
                  file=sys.stderr)
            continue
        results += run_suites(compiler, args)

    print()
    commit = subprocess.run(["git", "-C", str(ROOT), "log", "-1",
                             "--format=%h %s"], capture_output=True,
                            text=True).stdout.strip()
    dirty = subprocess.run(["git", "-C", str(ROOT), "status", "--porcelain",
                            "--untracked-files=no"], capture_output=True,
                           text=True).stdout.strip()
    print("%s at %s%s" % (ROOT, commit, " (with changes)" if dirty else ""))
    for compiler in compilers:
        game = DRIVER[compiler] / "src" / "Game" / "HEROES3.EXE"
        if game.exists():
            print("%-6s game %s, built %s" % (
                compiler, game.relative_to(ROOT), time.strftime(
                    "%Y-%m-%d %H:%M:%S",
                    time.localtime(game.stat().st_mtime))))
    print("%-22s %6s %7s %7s %9s %8s %9s %8s" % (
        ("suite",) + gametest.SUMMARY_HEADINGS))
    rows = {}
    for result in results:
        result["suite"] = "%s (%s)" % (result["suite"], result["compiler"])
        row = rows.setdefault(result["suite"], [0] * 7)
        for column, value in enumerate(gametest.summary_columns(result)):
            row[column] += value
    for key, row in rows.items():
        print("%-22s %6d %7d %7d %9d %8d %9d %8s" % (
            (key,) + tuple(row[:6])
            + (gametest.hd_column(results, key, row[6]),)))
    for item in builds:
        if not item["ok"]:
            print("%-22s build failed: %s" % ("", item["name"]))
    failed = any(not item["ok"] for item in builds) or any(
        r["status"] not in ("passed", "skipped") for r in results)
    return 1 if failed or not results else 0


if __name__ == "__main__":
    sys.exit(main())

"""Compares the port with the original game (docs/porting.md, "Like the
original"). From the root of the tree:

    nix run .#feel -- pictures [scene ...]    pixels of the scenes in scenes/
    nix run .#feel -- schedule [scene ...]    the game time of every copy and sound

The original game is a HEROES3.EXE of the English GOG Complete 4.0 named by
HOMM3_ORIGINAL_EXE or --original; the installed game is HOMM3_DATA. Results
and pictures go to build/feel; nothing of them belongs in the repository.
"""
import argparse
import os
import pathlib
import sys

import games
import pictures
import schedule

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parent.parent


def main():
    parser = argparse.ArgumentParser(prog="feel", description="The port beside the original game.")
    parser.add_argument("--original", default=os.environ.get("HOMM3_ORIGINAL_EXE"))
    parser.add_argument("--data", default=os.environ.get("HOMM3_DATA"))
    parser.add_argument("--port", default=ROOT / "build/linux/Game/heroes3")
    parser.add_argument("--probe", default=os.environ.get("HOMM3_FEEL_PROBE"))
    parser.add_argument("--work", default=ROOT / "build/feel")
    parser.add_argument("--saves", default=None, help="folder of the scenes' saved games")
    commands = parser.add_subparsers(dest="command", required=True)
    command = commands.add_parser("pictures", help="compare the scenes' pictures")
    command.add_argument("scenes", nargs="*", help="names in scenes/ or paths of replays")
    command = commands.add_parser("schedule", help="compare the time of every copy and sound")
    command.add_argument("scenes", nargs="*")
    options = parser.parse_args()
    if not options.data:
        print("skipped: HOMM3_DATA is not set")
        return 77
    if not options.original or not options.probe:
        print("skipped: the original game (HOMM3_ORIGINAL_EXE) or its probe is not given")
        return 77
    work = pathlib.Path(options.work)
    work.mkdir(parents=True, exist_ok=True)
    try:
        original = games.Original(options.original, options.data, options.probe, work)
        port = games.Port(options.port, options.data, work)
        chosen = [name if name.endswith(".replay") else HERE / "scenes" / (name + ".replay")
                  for name in options.scenes] or sorted((HERE / "scenes").glob("*.replay"))
        scenes = [pictures.Scene(path) for path in chosen]
        saves = pathlib.Path(options.saves or work / "saves")
        if options.command == "schedule":
            return 1 if schedule.run(scenes, original, port, saves) else 0
        return 1 if pictures.run(scenes, original, port, saves, work / "pictures") else 0
    except games.Failure as failure:
        print("feel: %s" % failure, file=sys.stderr)
        return 2


if __name__ == "__main__":
    sys.exit(main())

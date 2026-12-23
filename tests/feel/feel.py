"""Compares the port with the original game (docs/porting.md, "Like the
original"). From the root of the tree:

    nix run .#feel -- pictures [scene ...]    pixels of the scenes in scenes/
    nix run .#feel -- schedule [scene ...]    the game time of every copy and sound
    nix run .#feel -- timing [--rounds 3]     a player's clicks in real time
    nix run .#feel -- stall [--minutes 30]    the same after forced stalls, for long
    nix run .#feel -- check                   the port's pictures alone (CTest)
    nix run .#feel                            all of it but check

The original game is a HEROES3.EXE of the English GOG Complete 4.0 named by
HOMM3_ORIGINAL_EXE or --original; the installed game is HOMM3_DATA. Results
and pictures go to build/feel; nothing of them belongs in the repository.
Without the original, timing compares the port with the figures measured
before (reference.json) and stall watches the port alone.
"""
import argparse
import os
import pathlib
import sys

import games
from scene import Scene, check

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
    commands = parser.add_subparsers(dest="command")
    command = commands.add_parser("pictures", help="compare the scenes' pictures")
    command.add_argument("scenes", nargs="*", help="names in scenes/ or paths of replays")
    command.add_argument("--save-reference", action="store_true",
                         help="keep the hashes of the equal pictures in pictures.txt")
    command = commands.add_parser("check", help="compare the port's pictures with pictures.txt")
    command.add_argument("--fixes", action="store_true",
                         help="the port is built with HOMM3_FIX_BUGS")
    command = commands.add_parser("schedule", help="compare the time of every copy and sound")
    command.add_argument("scenes", nargs="*")
    command = commands.add_parser("timing", help="compare a player's clicks in real time")
    command.add_argument("--rounds", type=int, default=3)
    command.add_argument("--save-reference", action="store_true",
                         help="keep the original's figures in reference.json")
    command = commands.add_parser("stall", help="the delays after forced stalls")
    command.add_argument("--minutes", type=float, default=30)
    options = parser.parse_args()
    if not options.data:
        print("skipped: HOMM3_DATA is not set")
        return 77
    beside = bool(options.original and options.probe)
    if not beside and options.command in ("pictures", "schedule"):
        print("skipped: the original game (HOMM3_ORIGINAL_EXE) or its probe is not given")
        return 77
    work = pathlib.Path(options.work)
    work.mkdir(parents=True, exist_ok=True)
    saves = pathlib.Path(options.saves or work / "saves")
    try:
        if options.command == "check":
            port = games.Port(options.port, options.data, work)
            return 1 if check(port, saves, options.fixes) else 0
        # These need more than Python itself.
        import pictures
        import schedule
        import timing
        original = games.Original(options.original, options.data, options.probe, work) \
            if beside else None
        port = games.Port(options.port, options.data, work)
        names = getattr(options, "scenes", [])
        chosen = [name if name.endswith(".replay") else HERE / "scenes" / (name + ".replay")
                  for name in names] or sorted((HERE / "scenes").glob("*.replay"))
        bad = 0
        if beside and options.command in (None, "pictures"):
            bad += pictures.run([Scene(path) for path in chosen], original, port, saves,
                                work / "pictures",
                                save_reference=getattr(options, "save_reference", False))
        if beside and options.command in (None, "schedule"):
            bad += schedule.run([Scene(path) for path in chosen], original, port, saves)
        if options.command in (None, "timing"):
            bad += timing.run(original, port, saves, getattr(options, "rounds", 3),
                              getattr(options, "save_reference", False))
        if options.command in (None, "stall"):
            subjects = [("port", port, {}), ("original", original, {}) if beside
                        else ("no-record", port, {"HOMM3_INPUT_RECORD": "off"})]
            bad += timing.stall(subjects, port, saves, getattr(options, "minutes", 5))
        return 1 if bad else 0
    except games.Failure as failure:
        print("feel: %s" % failure, file=sys.stderr)
        return 2


if __name__ == "__main__":
    sys.exit(main())

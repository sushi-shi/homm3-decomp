"""Play a private test game in the original ERA and replay the moves on the port.

    python3 era/tests/oracle/record.py play first
    python3 era/tests/oracle/record.py replay first
    python3 era/tests/oracle/record.py play route --smoke

See record.md for the controls, files, setup and limits. Both games always
run in separate oracle sandboxes. Only the player's preview runs on the host.
"""
import argparse
from concurrent.futures import ThreadPoolExecutor
import csv
from dataclasses import asdict, dataclass
import gzip
import json
import os
from pathlib import Path
import re
import shutil
import tempfile

import oracle
from oracle import Problem
import pictures
import player

PLAYS = oracle.WORK / "plays"
PRESETS = ("Released", "Era", "WoG", "AdvancedClasses", "core")
VIKING = "A Viking We Shall Go Allied.h3m"


class Session(oracle.Scenario):
    @property
    def folder(self):
        return self.path.parent

    @property
    def picture_folder(self):
        return self.folder / "pictures"


@dataclass(frozen=True)
class Settings:
    map: str
    preset: str
    seed: int

    def scenario(self, folder):
        # The scenario text is always generated here, including when replaying
        # an old recording. A recording carries no executable case language.
        if self.preset not in PRESETS or type(self.seed) is not int or not 1 <= self.seed <= 2147483647:
            raise Problem("unknown preset or seed outside 1..2147483647")
        if self.map not in ("field", "towns"):
            if not isinstance(self.map, str) or not re.fullmatch(r"[^/\\:#\x00-\x1f]{1,180}\.h3m", self.map, re.I):
                raise Problem("choose field, towns or the file name of a staged map")
            path = oracle.sandbox.CACHE / "complete/Maps" / self.map
            if (self.map.strip() != self.map or not self.map.isprintable()
                    or not path.is_file() or path.is_symlink() or oracle.find_map(self.map) != path):
                raise Problem(f"no staged map named {self.map}")
        preset = {"core": "preset core", "Released": "released"}.get(self.preset, f"launcher {self.preset}")
        path = folder / "play.txt"
        path.write_text(f"map {self.map}\n{preset}\nseed {self.seed}\npictures windows\ncase map start\n")
        return Session(**vars(oracle.read_scenario(path)))


def title(name):
    if not re.fullmatch(r"[a-zA-Z0-9][a-zA-Z0-9_-]{0,40}", name):
        raise Problem("use a short name with letters, digits, underscores or dashes")
    return PLAYS / name


def replay_source(name, archive):
    """Only recorded choices, never commands or executables, come from the other checkout."""
    folder = (archive or PLAYS) / title(name).name
    source = folder / "recording"
    required = ("config.json", "inputs.jsonl", "moves.json")
    if (folder.is_symlink() or source.is_symlink() or
            any((source / entry).is_symlink() or not (source / entry).is_file() for entry in required)):
        raise Problem(f"no completed recording named {name}")
    return source


def modifiers(keys):
    if keys & ~player.KEYS:
        raise Problem(f"invalid click modifiers {keys}")
    return "".join("+" + label for bit, label in ((player.SHIFT, "shift"), (player.CONTROL, "ctrl"),
                   (player.ALT, "alt"), (player.RIGHT, "right")) if keys & bit)


def button(part, minimum=0):
    return bool(re.fullmatch(r"@[a-zA-Z0-9._]{1,63}", part)
                or part.isdecimal() and minimum <= int(part) <= 32767)


def action(line):
    if line in ("endturn", "computers", "key 59", "battle 0 5"):
        return line
    if re.fullmatch(r"view -?[0-9]{1,3} -?[0-9]{1,3} [01]", line):
        return line
    match = re.fullmatch(r"mapclick ([0-9]{1,3}) ([0-9]{1,3}) ([0-9]{1,3})", line)
    if match:
        x, y, keys = map(int, match.groups())
        if 8 <= x < 600 and 8 <= y < 552 and not keys & ~player.KEYS:
            return line
    match = re.fullmatch(r"button ([0-9]{1,5})( \+shift)?( \+ctrl)?( \+alt)?( \+right)?", line)
    if match:
        part = int(match[1])
        if part == 1 and match[5] or 1 < part <= 32767 and part not in (37, 38):
            return line
    raise Problem("unexpected adventure command in a recording")


def move(number, records):
    """Turn one completed original move into an oracle case. A child window
    may take several clicks before its parent gets the next one."""
    name = f"move-{number:04d}"
    moves, windows, answers, commands = [], [], [], []
    complete = False
    for line in records.split("\n"):
        row = line.split("\t")
        if row[0] == "run":
            commands.append(row[2])
        elif row[0] == "play":
            if complete:
                raise Problem(f"{name}: input after the end of the move")
            match row[1:]:
                case ["action", text] if not moves:
                    moves.append(action(text))
                case ["answer", value] if (moves and value.isdecimal() and len(value) <= 5
                                           and (int(value) < 4096 or 0x7801 <= int(value) <= 0x7810)):
                    answers.append(value)
                case ["window", index, kind] if (moves and index == str(len(windows) + 1)
                        and kind in ("inwindow", "inown", "inrecruit", "inscreen", "playbattle")):
                    windows.append([kind])
                case ["part", index, part, keys] if (index.isdecimal() and 1 <= int(index) <= len(windows)
                        and windows[int(index) - 1][0] != "playbattle"
                        and button(part) and keys.isdecimal()):
                    windows[int(index) - 1].append(part + modifiers(int(keys)))
                case ["combat", index, x, y, part, keys] if (index.isdecimal() and 1 <= int(index) <= len(windows)
                        and windows[int(index) - 1][0] == "playbattle" and all(v.isdecimal() for v in (x, y, keys))
                        and int(x) < 800 and int(y) < 600 and not int(keys) & ~player.KEYS
                        and (part == "0" if int(y) < 556 else button(part, minimum=300))):
                    target = f"0 {int(keys)} {part}" if part.startswith("@") else f"{int(part)} {int(keys)}"
                    windows[int(index) - 1].append(f"battlepoint {int(x)} {int(y)} {target}")
                case ["complete", index] if index == str(number):
                    complete = True
                case _:
                    raise Problem(f"{name}: unexpected player record")
    if not complete or len(moves) != 1 or len(commands) != 12:
        raise Problem(f"{name}: incomplete move")
    view, pointer = commands[5:7]
    point = re.fullmatch(r"pointer ([0-9]{1,3}) ([0-9]{1,3})", pointer)
    if (not view.startswith("view ") or action(view) != view or not point or int(point[1]) >= pictures.WIDTH
            or int(point[2]) >= pictures.HEIGHT):
        raise Problem(f"{name}: missing camera or pointer")
    if commands != [f"case {name}", f"save {name}.before.original.gm1", f"variables {name}.before",
                    f"pictures {name} 1", "begin", view, pointer, *moves, "picture after", "finish",
                    f"save {name}.after.original.gm1", f"variables {name}.after"]:
        raise Problem(f"{name}: unexpected command order")
    event = [view, pointer]
    for window in windows:
        event.extend(window if window[0] == "playbattle" else [" ".join(window)])
    event.extend([*moves, "picture after"])
    if any(len(line) >= 4095 for line in [*event, "answer " + " ".join(answers)]):
        raise Problem(f"{name}: too many choices in one move")
    return oracle.Case(name, event=event, answers=answers, replay_inputs=tuple(event[2:-2]))


def finished(work, who):
    for path in work.iterdir():
        if path.is_symlink() or not (path.is_file() or path.name == "debug" and path.is_dir()):
            raise Problem(f"unexpected file in {work}")
    records = work / "records.txt"
    text = records.read_text(encoding="cp1251", errors="replace") if records.exists() else ""
    stop = oracle.stop_of(text, who)
    if stop:
        raise Problem(f"{stop[1]}\n  records left in {work}")
    return oracle.by_case(text)


class Original(oracle.Side):
    def __init__(self, scenario, choose):
        super().__init__(scenario.folder / "original", "the original", "base")
        self.scenario, self.choose = scenario, choose

    def reuse(self, recordings, keys):
        # ERA_ORACLE_RECORDINGS applies to scripted cases. A player's game
        # always starts fresh, even when comparing the same input again.
        return

    def play(self, cases, keys, prepare, start):
        work = self.folder.with_name("live")
        work.mkdir()
        prepare(work, [])
        with (work / "commands.txt").open("a", encoding="cp1251") as file:
            file.write("load base.gm1\nsettle\nplay\n")
        # Only the game runs in the background. Tk and the recorder stay on
        # the main thread. A broken prompt or closed window cancels the game.
        with ThreadPoolExecutor(max_workers=1) as pool:
            game = pool.submit(start, work)
            try:
                player.drive(work, self.folder.with_name("inputs.jsonl"), self.choose, game)
            except BaseException:
                with (work / "cancel").open("x"):
                    pass
                if game.done():
                    # Preserve the specific native failure and last command.
                    game.result()
                    finished(work, self.who)
                raise
            finally:
                if isinstance(self.choose, player.Window):
                    self.choose.root.destroy()
            game.result()
        parts = finished(work, self.who)
        self.keep(work, oracle.START, keys[oracle.START], parts.pop(oracle.START), [])
        if not parts:
            raise Problem("the player stopped without recording a move")
        for number, (name, records) in enumerate(parts.items(), 1):
            case = move(number, records)
            files = [f"{name}.{when}.{suffix}" for when in ("before", "after")
                     for suffix in ("original.gm1", "wog", "erm")]
            if (case.name != name or any(not (work / file).is_file() for file in files)
                    or not (work / f"{name}.001.raw").is_file()):
                raise Problem(f"{name}: missing snapshots or picture")
            self.keep(work, name, oracle.digest(keys[oracle.START], records), records, [])
            self.scenario.cases.append(case)
        shutil.rmtree(work)


class Port(oracle.Side):
    """One uninterrupted playthrough. Retrying just a suffix from the
    start would give every move in the suffix a different history."""
    def play(self, cases, keys, prepare, start):
        work = self.folder.with_name("port.run")
        work.mkdir()
        prepare(work, cases)
        start(work)
        parts = finished(work, self.who)
        refused = oracle.refusals(work / "era.log")
        for case in [oracle.START, *(c.name for c in cases)]:
            if case not in parts or case != oracle.START and "read-" + case not in parts:
                raise Problem(f"the port did not finish {case}")
            self.keep(work, case, keys[case], parts[case], refused)
        shutil.rmtree(work)


def write_changes(scenario, side):
    """Named save values, including changes both games agree on. The
    oracle's regular report also checks regions without field names."""
    with gzip.open(scenario.folder / "report/changes.tsv.gz", "wt", encoding="utf-8", newline="") as file:
        rows = csv.writer(file, delimiter="\t", lineterminator="\n")
        rows.writerow(["move", "field", "before", "original", "port"])
        for case in scenario.cases[1:]:
            dumps = [oracle.read_dump(side.folder / f"{case.name}.{when}.txt")
                     for when in ("before", "original", "port")]
            for key in sorted(set().union(*dumps)):
                a, b, c = (table.get(key) for table in dumps)
                if a != b or b != c:
                    rows.writerow([case.name, key, a, b, c])


def frames(folder, row):
    """Resolve the oracle's paired picture names inside this run."""
    for side in ("original", "port"):
        name = row[side]
        if not name or row["verdict"] == "invalid":
            yield None
            continue
        path = folder / side / name
        if (not re.fullmatch(r"(?:base|start|move-[0-9]+)\.[0-9]+\.pic", name)
                or path.parent.is_symlink() or path.is_symlink()):
            raise Problem("unexpected picture path")
        yield pictures.read(path)


def picture_rows(folder):
    with (folder / "pictures/play.tsv").open(encoding="utf-8") as file:
        yield from csv.DictReader(file, delimiter="\t", quoting=csv.QUOTE_NONE)


def write_pixels(folder):
    """Report every changed RGB565 pixel, including accepted differences
    and those below the oracle's threshold for a visible difference."""
    equal, count = 0, 0
    with (folder / "report/pixels.tsv").open("w") as file:
        print("move", "picture", "verdict", "changed pixels", "first x", "first y", sep="\t", file=file)
        for row in picture_rows(folder):
            count += 1
            a, b = frames(folder, row)
            changed, x, y = "", "", ""
            if a is not None and b is not None:
                changed = 0
                if a != b:
                    for i, (left, right) in enumerate(zip(memoryview(a).cast("H"), memoryview(b).cast("H"))):
                        if left != right:
                            if not changed:
                                y, x = divmod(i, pictures.WIDTH)
                            changed += 1
                else:
                    equal += 1
            print(row["case"], row["picture"].split()[0], row["verdict"], changed, x, y, sep="\t", file=file)
    print(f"{equal} of {count} pictures are identical at every pixel")
    return count > 0 and equal == count


def show(args):
    if not re.fullmatch(r"recording|replay-[a-zA-Z0-9_-]+", args.run):
        raise Problem("use recording or the name of a replay folder")
    folder = title(args.name) / args.run
    if folder.is_symlink() or folder.parent.is_symlink():
        raise Problem("a play folder cannot be a link")
    for row in picture_rows(folder):
        if row["case"] == args.move and row["picture"].split()[0] == args.picture:
            data = [frame for frame in frames(folder, row) if frame]
            if not data:
                raise Problem("no usable picture")
            if len(data) == 2:
                data.append(pictures.differing(*data, exact=True)[-1])
            with tempfile.NamedTemporaryFile(dir=folder / "pictures", prefix="inspect-", suffix=".png",
                                             delete=False) as image:
                pictures.write_panels(Path(image.name), data, (0, 0, pictures.WIDTH, pictures.HEIGHT))
            print(image.name)
            return
    raise Problem("choose a move and picture number listed in report/pixels.tsv")


def compare(scenario, reference, exact):
    original, _ = oracle.sides_of(scenario)
    port = Port(scenario.folder / "port", "the port", "start")
    oracle.same_build(oracle.WORK / "port/EraOracle.exe", oracle.ROOT / "build/src/Game/EraLuau.dll", scenario.pack)
    oracle.pack_is_current(scenario.pack)
    oracle.play_port(scenario, scenario.cases[1:], port, original, continuous=True)
    scripts = oracle.Scripts(reference)
    names = oracle.Names(os.environ.get("ERA_DEBUGMAP"))
    report, ledger, results = scenario.folder / "report", oracle.Ledger(), {}
    good = oracle.check(scenario, "", scripts, names, ledger, 40, results)
    oracle.write_tables(report, results, ledger, False)
    write_changes(scenario, port)
    identical = write_pixels(scenario.folder)
    print(f"State, scripts and pictures compared in {scenario.folder}")
    if exact and not identical:
        print("FAIL exact pixel comparison (see report/pixels.tsv)")
        return False
    return good


def check_smoke(moves, chart, battle):
    """Unrecognized clicks return to the same screen. Don't report a
    successful exercise if the player never moved or never defended."""
    if battle:
        if not any("battlepoint 770 578 2010 0" in step["event"] for step in moves):
            raise Problem("the player did not get to defend in the test battle")
        return
    actions = [step["event"][-2] for step in moves]
    if actions != ["mapclick 336 272 0", "mapclick 336 272 0", "mapclick 304 272 512", "endturn"]:
        raise Problem("the test route did not complete all four actions")
    if chart in ("field", "towns") and moves[2]["event"][0] != "view 15 14 0":
        raise Problem("the test route did not move the hero to (15,14)")


def play(args):
    home = title(args.name)
    smoke = args.command == "play" and (args.smoke or args.smoke_battle)
    if args.command == "play":
        if home.exists():
            raise Problem(f"{args.name} is already in use, choose a new recording name")
        settings = Settings(args.map or ("field" if smoke else VIKING),
                            args.preset or ("core" if smoke else "Released"), args.seed)
        choose = player.smoke(args.smoke_battle) if smoke else player.Window()
        folder = home / "recording"
        folder.mkdir(parents=True, mode=0o700)
    else:
        if home.is_symlink():
            raise Problem("a play folder cannot be a link")
        source = replay_source(args.name, args.from_plays)
        config = json.loads((source / "config.json").read_text())
        if config["format"] != 1:
            raise Problem("unknown recording format")
        settings = Settings(**config["settings"])
        inputs = (json.loads(line) for line in (source / "inputs.jsonl").read_text().splitlines())
        choose = player.replay(inputs, source / "original")
        home.mkdir(mode=0o700, parents=True, exist_ok=True)
        folder = Path(tempfile.mkdtemp(prefix="replay-", dir=home))
    print(f"Private test run in {folder}", flush=True)
    scenario = settings.scenario(folder)
    chart = oracle.find_map(scenario.map)
    metadata = dict(format=1, settings=asdict(settings), map_sha256=oracle.digest(chart.read_bytes()))
    if args.command == "replay" and config != metadata:
        raise Problem("the recorded map has changed")
    (folder / "config.json").write_text(json.dumps(metadata, indent=2) + "\n")
    oracle.play_original(scenario, [], Original(scenario, choose), plugin=oracle.build_plugin("record_play"))
    moves = [dict(name=c.name, event=c.event, answers=c.answers) for c in scenario.cases[1:]]
    if smoke:
        check_smoke(moves, settings.map, args.smoke_battle)
    if args.command == "replay" and moves != json.loads((source / "moves.json").read_text()):
        raise Problem("the original took different actions with the recorded input")
    (folder / "moves.json").write_text(json.dumps(moves, indent=2) + "\n")
    print(f"Recorded {len(moves)} moves. Replay with python3 era/tests/oracle/record.py replay {args.name}", flush=True)
    return args.original or compare(scenario, args.reference, args.exact_pixels)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = parser.add_subparsers(dest="command", required=True)
    record = sub.add_parser("play", help="make a new recording, then compare both games")
    record.add_argument("--map", help=f"staged .h3m, field or towns (default: {VIKING})")
    record.add_argument("--preset", choices=PRESETS, help="default: Released")
    record.add_argument("--seed", type=int, default=2306)
    smoke = record.add_mutually_exclusive_group()
    smoke.add_argument("--smoke", action="store_true", help="play a short test route without a window (field, core)")
    smoke.add_argument("--smoke-battle", action="store_true", help="defend in a test battle without a window")
    again = sub.add_parser("replay", help="repeat a recording in fresh copies of both games")
    again.add_argument("--from-plays", type=Path, help="read the original recording from another build/oracle/plays")
    image = sub.add_parser("show", help="write the full picture pair and exact differences to a private PNG")
    image.add_argument("name")
    image.add_argument("move", help="a move name from report/pixels.tsv")
    image.add_argument("picture", help="a picture number from report/pixels.tsv")
    image.add_argument("--run", default="recording", help="recording or a replay folder name")
    for command in (record, again):
        command.add_argument("name")
        mode = command.add_mutually_exclusive_group()
        mode.add_argument("--original", action="store_true", help="run only the original")
        mode.add_argument("--exact-pixels", action="store_true", help="also fail on any unequal RGB565 pixel")
        command.add_argument("--reference", type=Path, default=os.environ.get("ERA_2306"),
                             help="checkout of the original scripts (ERA_2306)")
    args = parser.parse_args()
    if args.command != "show" and not (args.original or args.reference):
        parser.error("set ERA_2306 or give --reference")
    os.umask(0o077)
    try:
        if args.command == "show":
            show(args)
            return 0
        return 0 if play(args) else 1
    except (OSError, ValueError, KeyError, TypeError) as e:
        raise Problem(f"cannot use this recording: {e}") from e


if __name__ == "__main__":
    raise SystemExit(main())

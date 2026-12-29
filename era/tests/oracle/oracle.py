"""Run the same events in the original ERA and in the port, and compare them.

    python3 era/tests/oracle/oracle.py                     every scenario in cases/
    python3 era/tests/oracle/oracle.py cases/visits.txt    one of them
    ... --case "market of time"                            cases with this in their name
    ... --jobs 3 --through "nice -n 19"                    three files at a time, each behind a command
    ... --stored                                           compare what was recorded, play nothing
    ... --pictures                                         compare every window as a picture, too
    ... --stored --exact-pictures                          show even one changed pixel in recorded windows
    ... --report FOLDER                                    where the comparison reports go

README.md explains the scenario files. For each case the original prepares a
state and saves it, runs the event while its random draws are recorded, and
saves again. The port loads the first save, gets the same draws and answers,
and runs the event. Then it loads the second save, so one piece of code
writes both states as text.
"""
import argparse
import bisect
from concurrent.futures import ThreadPoolExecutor, as_completed
from collections import Counter, OrderedDict
import contextlib
import csv
from dataclasses import dataclass, field
import difflib
import fnmatch
import gzip
import hashlib
import io
import itertools
import json
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys
import time

import field as field_map
import outcomes
import pictures
import sandbox
import site_replay
import stage

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]
WORK = ROOT / "build/oracle"
HOTSEAT_PLUGIN = None  # hotseat.py supplies the plugin with extra local players
sys.path.insert(0, str(ROOT / "era"))
import parity  # noqa: E402

START = "map start"
# The opening bonus list of each Chronicle names a different player.
# Reject a wrong seat before recording. Both observers check it again on the loaded map.
CHAPTER_PLAYERS = {"HC1": 5, "HC2": 0, "HC3": 1, "HC4": 3, "HC5": 7, "HC6": 2, "HC7": 4, "HC8": 6}
CHAPTER_DATA = HERE.parent / "chronicle_data.h"
# What "answer" lines can say besides the number of a choice.
BUTTONS = {"yes": 0x7805, "no": 0x7806, "ok": 0x7802, "cancel": 0x7801, "left": 0x7809, "right": 0x780A,
           "third": 0x780B, "fourth": 0x780C, "fifth": 0x780D}
# What the port writes into a save besides rules: the file name, the unset
# bytes between fields and the version of its own state.
UNNAMED_NOISE = ("?save@t_save_game_header@@",)
BOTH = {"tables", "visit", "heroscreen", "townscreen", "meet", "inbattle", "intactics", "inwindow", "click", "hover", "button", "aivisit", "key", "endturn", "computers", "experience", "select", "battle", "quickbattle", "erm",
        "picture", "pointer", "view", "inown", "inrecruit", "reply", "reload", "activehero"}


class Problem(SystemExit):
    pass


# ----- scenarios ------------------------------------------------------------

@dataclass
class Case:
    name: str
    setup: list = field(default_factory=list)     # the original only, before its state is saved
    port: list = field(default_factory=list)      # the port only, before the event
    event: list = field(default_factory=list)     # both
    rolls: list = field(default_factory=list)     # draws of the original with a chosen result
    answers: list = field(default_factory=list)
    port_answers: list = field(default_factory=list)    # if the port asks something else
    known: list = field(default_factory=list)     # "pattern -- reason" of accepted differences
    active: int | None = None    # expected local player at the end of the turn sequence
    computers: list = field(default_factory=list)   # expected seats for each computers command, [] for any
    spies: list = field(default_factory=list)    # heroes whose orders to read from the original's w variables
    expected: dict = field(default_factory=dict)   # final values required of both games
    expected_says: dict = field(default_factory=dict)  # actual dialogs, lists and windows opened
    replay_inputs: tuple = ()   # controls entered during this move, queued before it on replay


@dataclass
class Scenario:
    path: Path
    map: str = ""
    mods: list = field(default_factory=list)
    settings: dict = field(default_factory=lambda: OrderedDict(human=0, difficulty=1, seed=2306, random=0))
    options: dict = field(default_factory=OrderedDict)
    places: list = field(default_factory=list)    # objects added to the map, as TYPE/SUBTYPE
    modules: dict = field(default_factory=OrderedDict)
    cases: list = field(default_factory=list)
    setup: list = field(default_factory=list)     # the original only, before the first day
    released: bool = False      # all mods and options of the release
    ini: list = field(default_factory=list)       # KEY=VALUE of heroes3.ini, other than those of the release
    difficulty_ini: dict = field(default_factory=dict)  # [main] in ERA Runtime/difficulty mod.ini
    pictures: str = ""          # "named" for those that a case names, "windows" for every window as well
    last_wallpaper: bool = False   # check the other end of each RandomSkin group
    campaigns: bool = False     # require all eight Chronicles, their choosers and the briefing
    second_bonus: bool = False  # expect the right bonus after the opening briefing
    player_menu: bool = False   # seat the local players through the actual multiplayer dialogs
    apart: bool = False         # pictures of a file that has none: its other records stay
    part: str = ""      # ".broken" for the port with a broken rule
    pack: Path = ROOT / "build/src/Game/era.pack"

    @property
    def name(self):
        return self.path.stem

    @property
    def chart(self):
        return "random_maps/Case.h3m" if self.settings["random"] else "Maps/Case.h3m"

    @property
    def chapter(self):
        return self.campaigns and self.map in CHAPTER_PLAYERS

    def loose_map(self):
        # The briefing reads the real map from its compressed campaign.
        # Do not let a failed Begin fall back to the usual single scenario.
        return {} if self.chapter else {self.chart: find_map(self.map, self.settings.get("seats", 2))}

    @property
    def folder(self):
        return WORK / "runs" / (self.name + "-pictures" * self.apart)

    @property
    def picture_folder(self):
        return WORK / "pictures"


def lines_of(path):
    """(number, line) of a file, and in the place of "like NAME" those of another in the same folder."""
    for number, raw in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
        line = raw.split("#", 1)[0].strip()
        if line.startswith("like "):
            yield from lines_of(path.with_name(line[5:].strip()))
        else:
            yield number, line


def case_inputs(paths):
    """Fingerprint commands after expanding 'like', so a shared fixture cannot go stale."""
    return {path.name: digest([line for _, line in lines_of(path) if line]) for path in paths}


def read_scenario(path, with_pictures=False):
    scenario = Scenario(path)
    case = None
    names = set()
    for number, line in lines_of(path):
        if not line:
            continue
        word, _, rest = line.partition(" ")
        rest = rest.strip()
        if word == "case":
            case = Case(rest)
            name = slug(rest)
            if not name or name in ("start", "base") or (name == slug(START) and rest != START):
                raise Problem(f"{path}:{number}: unusable recording name for {rest!r}")
            if name in names:
                raise Problem(f"{path}:{number}: second case writing the records of {name}")
            names.add(name)
            scenario.cases.append(case)
        elif case is None:
            if word == "map":
                scenario.map = rest
            elif word == "mods":
                scenario.mods = rest.split("|")
            elif word == "pictures" and rest in ("named", "windows"):
                scenario.pictures = rest
            elif word == "wallpaper" and rest == "last":
                scenario.last_wallpaper = True
            elif word == "campaigns" and rest in ("", "second"):
                scenario.campaigns = True
                scenario.second_bonus = rest == "second"
            elif word == "playermenu" and not rest and HOTSEAT_PLUGIN:
                scenario.player_menu = True
            elif word == "seats" and HOTSEAT_PLUGIN:
                if rest not in ("2", "3", "4", "5", "6", "7", "8"):
                    raise Problem(f"{path}:{number}: expected 2 through 8 local players")
                scenario.settings[word] = int(rest)
            elif word in scenario.settings:
                scenario.settings[word] = int(rest)
            elif word == "option":
                option, _, value = rest.partition(" ")
                scenario.options[int(option)] = int(value or 1)
            elif word == "module":
                module, _, value = rest.partition(" ")
                scenario.modules[module] = value
            elif word == "setup":
                scenario.setup.append(command(rest))
            elif word == "place":
                scenario.places += rest.split()
            elif word == "ini" and "=" in rest:
                scenario.ini.append(rest)
            elif word == "difficulty-option" and re.fullmatch(r"[a-zA-Z][a-zA-Z0-9_]*=-?[0-9]+", rest):
                option, value = rest.split("=")
                if option.lower() in map(str.lower, scenario.difficulty_ini):
                    raise Problem(f"{path}:{number}: repeated Difficulty Mod option {option}")
                scenario.difficulty_ini[option] = int(value)
            elif word == "preset":
                for entry in (HERE.parent / f"{rest}.cfg").read_text().splitlines():
                    module, _, value = entry.partition(" ")
                    scenario.modules.setdefault(module, value.strip())
            elif word == "released" or word == "launcher":
                if word == "released":
                    scenario.released, scenario.mods = True, list(RELEASED)
                for entry in launcher_preset(rest or "Released"):
                    module, _, value = entry.partition(" ")
                    scenario.modules[module] = value
            else:
                raise Problem(f"{path}:{number}: unknown setting {word}")
        elif word == "roll":
            case.rolls.append(line)
        elif word == "expect-say":
            prefix, _, count = rest.rpartition(" ")
            key = tuple(prefix.split())
            if (not re.fullmatch(r"(?:window|choose|dialog(?: [0-9]+)?|messagebox)", prefix)
                    or not re.fullmatch("[0-9]{1,6}", count) or key in case.expected_says):
                raise Problem(f"{path}:{number}: expected one count per dialog kind: expect-say KIND [MODE] COUNT")
            case.expected_says[key] = int(count)
        elif word == "expect":
            key, _, value = rest.partition(" ")
            if state := re.fullmatch(r"state\.(\w+)\.value\.(\d+)", key):
                key = f"state.{state_field(state[1])}.value.{state[2]}"
            if not key or not value.strip() or key in case.expected:
                raise Problem(f"{path}:{number}: expected one value per field: expect FIELD VALUE")
            case.expected[key] = value.strip()
        elif word == "port" and rest.partition(" ")[0] == "spy":
            hero = rest.partition(" ")[2]
            if (case.name == START or not re.fullmatch(r"[0-9]{1,3}", hero)
                    or int(hero) >= 156 or int(hero) in case.spies):
                raise Problem(f"{path}:{number}: expected one spy per hero (0..155) during a case")
            case.spies.append(int(hero))
        elif word in ("setup", "port", "known"):
            getattr(case, word).append(command(rest) if word != "known" else rest)
        elif word in ("answer", "port-answer"):
            answers = case.answers if word == "answer" else case.port_answers
            answers += [str(BUTTONS.get(a, a)) for a in rest.split()]
        elif line == "restart" and HOTSEAT_PLUGIN and case.name != START:
            case.event.append(line)
        elif word == "active" and HOTSEAT_PLUGIN:
            players = range(scenario.settings.get("seats", 2))
            if case.active is not None or rest not in map(str, players):
                raise Problem(f"{path}:{number}: expected one active local player")
            case.active = int(rest)
        elif word == "computers":
            players = rest.split()
            if (case.name == START or len(players) != len(set(players))
                    or any(player not in map(str, range(8)) for player in players)):
                raise Problem(f"{path}:{number}: expected distinct computer players 0 through 7 during a turn")
            case.computers.append(list(map(int, players)))
            case.event.append("computers")
        elif word == "reload":
            if case.name == START or (rest and not (HOTSEAT_PLUGIN and rest == "classic")
                                      and not (scenario.player_menu and rest == "menu")):
                raise Problem(f"{path}:{number}: use reload during a turn")
            # Both games resume their own saves, including all on-load scripts.
            # The version-42 variant exercises the port's earlier-save reader.
            players = scenario.settings.get("seats", 2 if HOTSEAT_PLUGIN else 1)
            save = "save42" if rest == "classic" else "save"
            load = "loadmenu" if rest == "menu" else "load"
            case.event.extend([f"{save} resume.gm{players}", f"{load} resume.gm{players}"])
        elif word in BOTH:
            case.event.append(command(line))
        else:
            raise Problem(f"{path}:{number}: unknown command {word}")
    if not scenario.map:
        raise Problem(f"{path}: no map")
    if HOTSEAT_PLUGIN and not 0 <= scenario.settings["human"] < scenario.settings.get("seats", 2):
        raise Problem(f"{path}: the starting player needs a local seat")
    if scenario.player_menu and (scenario.pictures != "windows" or scenario.chapter or
                                 not any(c.name == START and c.event for c in scenario.cases)):
        raise Problem(f"{path}: playermenu requires pictures windows and clicks in a map start case")
    if scenario.campaigns and (scenario.pictures != "windows" or not any(c.name == START for c in scenario.cases)):
        raise Problem(f"{path}: campaigns requires pictures windows and a map start case")
    if scenario.campaigns and re.fullmatch(r"HC[0-9]+", scenario.map) and not scenario.chapter:
        raise Problem(f"{path}: select HC1 through HC8")
    if scenario.second_bonus and not scenario.chapter:
        raise Problem(f"{path}: campaigns second needs an opening map HC1 through HC8")
    if scenario.chapter:
        player = CHAPTER_PLAYERS[scenario.map]
        if not scenario.released or scenario.settings["human"] != player:
            raise Problem(f"{path}: {scenario.map} uses the release with human {player}")
    if with_pictures and not scenario.pictures:
        scenario.pictures, scenario.apart = "windows", True
    if scenario.pictures != "windows" and any("+at" in c for case in scenario.cases for c in case.event
                                             if c.split()[0] in ("inown", "inwindow")):
        raise Problem(f"{path}: clicking screen coordinates requires pictures windows")
    if any((scenario.pictures != "windows" or case.name != START) and "+wait" in step
           for case in scenario.cases for step in case.event if step.startswith("inwindow ")):
        raise Problem(f"{path}: a timed menu needs pictures windows and a map start case")
    if scenario.places and any(c.name == START for c in scenario.cases):
        raise Problem(f"{path}: the port cannot place objects, so it cannot compare the map start")
    for module, unless in everywhere():
        if not any(m in scenario.modules for m in unless):
            scenario.modules.setdefault(module, default_setting(module))
    options, always = options_of(scenario.modules)
    for option, value in options.items():
        scenario.options.setdefault(option, value)
    origin = {}
    for mod, module in ported_from():
        if MODS.index(mod) < MODS.index(origin.get(module, MODS[-1])) or module not in origin:
            origin[module] = mod
    needed = [*MODS[:2], "WoG Scripts", *(origin[m] for m in scenario.modules if m in origin)]
    scenario.mods = scenario.mods or sorted(set(needed), key=MODS.index)
    if scenario.last_wallpaper and (scenario.pictures != "windows" or "Random wallpaper" not in scenario.mods):
        raise Problem(f"{path}: wallpaper last requires Random wallpaper and pictures windows")
    missing = [m for m in scenario.modules if origin.get(m, "WoG") not in scenario.mods]
    if missing:
        raise Problem(f"{path}: these modules need another mod: {' '.join(missing)}")
    for module, main, optional in always:     # they run in the original with their mod
        if origin[main] in scenario.mods:
            scenario.modules.setdefault(module, "0" if optional else default_setting(module))
    # Keep both options in the original's input. Third Class turns 881 off at
    # startup (option 733, line 48), and Enhanced Henchmen replaces WoG's
    # script 29 under the same file name. Only the surviving scripts run.
    if "es_third_class" in scenario.modules:
        scenario.modules.pop("es_custom_primary", None)
    if "enhanced_henchmen" in scenario.modules:
        scenario.modules.pop("wog_henchmen", None)
    return scenario


# The mods in the order in which they replace each other's files: the list that
# the release ships, and the mods it leaves out by the "priority" of their mod.json.
MODS = ["WoG", "Era Erm Framework", "Easy Cheats", "BattleQueue", "Spells Description", "Unleashed Editor", "Game Enhancement Mod",
        "Quick Savings", "WoG Scripts", "WoG Fix Lite", "TrainerX", "ERA Scripts", "Mixed Neutrals", "Difficulty Mod",
        "Secondary Skills Scrolling", "10SSkills", "AMER_HumanAI", "Enhanced Henchmen", "Advanced Classes Mod",
        "Random wallpaper"]


# "default_mod_list.txt" of the release.
RELEASED = ["WoG", "Era Erm Framework", "Easy Cheats", "BattleQueue", "Spells Description", "Unleashed Editor",
            "Game Enhancement Mod", "WoG Scripts", "WoG Fix Lite", "TrainerX", "ERA Scripts", "10SSkills",
            "AMER_HumanAI", "Enhanced Henchmen", "Random wallpaper"]


def launcher_preset(name):
    """The scripts of a preset of the launcher, with its own settings."""
    sys.path.insert(0, str(HERE.parent))
    import load
    return load.presets()[name]


def ported_from():
    """(mod, module) for each script of era/ports.tsv, and for the plugins that are modules."""
    yield "10SSkills", "ten_skills"
    yield "Random wallpaper", "random_wallpaper"
    with open(ROOT / "era/ports.tsv", encoding="utf-8") as file:
        for row in csv.DictReader(file, delimiter="\t"):
            if row["source"].startswith("Mods/"):
                for module in re.findall(r"\w+", row["implementation"]):
                    yield row["source"].split("/")[1], module


def state_fields():
    fields = re.search(r"enum Field \{(.*?)\};", (ROOT / "era/state.h").read_text(), re.S)[1]
    return [field.split("=")[0].strip() for field in fields.split(",")]


def state_field(name):
    """The number of a field of the port's own state, by its name in era/state.h."""
    names = state_fields()
    if name not in names:
        raise Problem(f"era/state.h has no field {name}")
    return names.index(name) + 1


# Keys of the keyboard by their scan codes.
KEYS = {name: code for first, names in ((1, "Esc"), (2, "1 2 3 4 5 6 7 8 9 0"), (16, "Q W E R T Y U I O P"),
                                        (28, "Enter"), (30, "A S D F G H J K L"), (41, "Tilde"), (44, "Z X C V B N M"),
                                        (57, "Space"), (59, "F1 F2 F3 F4 F5 F6 F7 F8 F9 F10"),
                                        (72, "Up PageUp"), (80, "Down PageDown"))
        for code, name in enumerate(names.split(), first)}


def key_code(name):
    if name not in KEYS:
        raise Problem(f"no key {name}, only {' '.join(KEYS)}")
    return str(KEYS[name])


def command(line):
    """"visit 63/9 1" is a visit to the second object 63/9 of the map."""
    if line == "reply" or line.startswith("reply "):
        # The IF:D control takes a 64-byte buffer, including the terminator.
        value = line.partition(" ")[2]
        try:
            raw = value.encode("cp1251")
        except UnicodeEncodeError as error:
            raise Problem(f"reply is outside the original game's character set: {value!r}") from error
        if len(raw) >= 64 or any(byte < 32 for byte in raw):
            raise Problem(f"expected a reply of at most 63 printable bytes, got {value!r}")
        return line
    line = re.sub(r"key:(\w+)", lambda match: "key" + key_code(match[1]), line)
    word, *rest = line.split()
    if word in ("intactics", "inbattle") and not 1 <= len(rest) <= 32:
        raise Problem(f"expected 1 to 32 battle clicks in {line!r}")
    if word in ("battle", "quickbattle"):
        # The current hero is implicit. Each pair fills a slot of the
        # opposing army. Both games silently dropped an unpaired argument.
        if (len(rest) not in range(2, 15, 2) or any(not re.fullmatch(r"[0-9]{1,10}", n) for n in rest)
                or any(int(unit) > 196 for unit in rest[::2])
                or any(not 1 <= int(count) <= 2147483647 for count in rest[1::2])):
            raise Problem(f"expected 1 to 7 pairs of creature (0-196) and positive count in {line!r}")
    if word == "key":
        name, *held = rest[0].split("+")
        return " ".join([word, key_code(name), *("+" + key for key in held)])
    if word == "state":
        return " ".join([word, str(state_field(rest[0])), *rest[1:]])
    if word in ("inown", "inwindow"):
        for i, click in enumerate(rest):
            part, plus, keys = click.partition("+")
            if part.startswith("wait:") or "+wait" in click:
                delay = part[5:]
                if (word != "inwindow" or plus or not re.fullmatch(r"[0-9]{1,10}", delay)
                        or not 1 <= int(delay) <= 2147483647):
                    raise Problem(f"expected wait:milliseconds in a menu window, got {click!r}")
                rest[i] = f"{int(delay)}+wait"
                continue
            if "," not in part:
                continue
            if not re.fullmatch(r"\d+,\d+", part):
                raise Problem(f"bad position {part}")
            x, y = map(int, part.split(","))
            if x >= pictures.WIDTH or y >= pictures.HEIGHT:
                raise Problem(f"position {part} outside the screen")
            rest[i] = f"{x + (y << 16)}+at{plus}{keys}"
        return " ".join([word, *rest])
    if word in ("visit", "aivisit", "click", "hover", "view"):
        for i, part in enumerate(rest):
            if "/" in part:
                nth = [n for n in rest[i + 1:] if not n.startswith("+")] or ["0"]
                keys = [n for n in rest[i + 1:] if n.startswith("+")]
                return " ".join([word + "object", *rest[:i], *part.split("/"), *nth, *keys])
    return line


def prepared(setup):
    """The setup for the original. A new date is also told to ERA, which else takes the rest of the
    old day for a new one and runs the scripts of a day once more (9999 era - stdlib.erm:235)."""
    for line in setup:
        yield line
        if date := re.fullmatch(r"date (\d+) (\d+) (\d+)", line):
            month, week, day = map(int, date.groups())
            yield f"erm SN:W^era_everyDayTimerLastDay^/{(month - 1) * 28 + (week - 1) * 7 + day}"


def everywhere():
    """(module, those that turn it off) for the scripts that WoG Scripts turns on at every start."""
    rows = re.findall(r"^(\w+)\teverywhere(.*)$", (HERE / "options.tsv").read_text(), re.M)
    return [(module, re.findall(r"-(\w+)", entries)) for module, entries in rows]


def options_of(modules):
    """The original's options for a set of the port's modules, by options.tsv,
    and the modules whose scripts no option turns off, each with the one that
    era/ports.tsv has for its script, and whether an option is its setting."""
    result, known, always = OrderedDict(), {}, []
    for line in (HERE / "options.tsv").read_text().splitlines():
        if not line.startswith(("#", "module\t")):
            module, entries, *absent = line.split("\t")
            known[module] = [entry for entry in entries.split() if entry[0] != "-" or entry == "-"]
            if module not in modules:
                known[module] = " ".join(absent).split()
            if entries.startswith("always"):
                always.append((module, entries.split()[0][7:] or module, " " in entries))
    unknown = [m for m in modules if known.get(m, ["?"]) == ["?"]]
    if unknown:
        raise Problem("options.tsv does not say which options these modules stand for: " + " ".join(unknown))
    for module, entries in known.items():
        setting = modules.get(module) or default_setting(module)
        for entry in entries:
            if entry in ("-", "?", "everywhere") or entry.startswith("always"):
                continue
            option, bit, only, value = re.fullmatch(
                r"(\d+)(?:&(\d+))?(?:\[(-?\d+)\])?(?:=(\w+))?", entry).groups()
            if only is not None and int(only) != int(setting):
                if value is None:
                    raise Problem(f"options.tsv has no options for {module} {setting}")
                continue
            if bit and int(setting) & int(bit) != int(bit):
                continue
            result[int(option)] = int(setting) if value == "setting" else int(value or 1)
    return result, always


def default_setting(module):
    text = (ROOT / f"era/scripts/{module}.luau").read_text(encoding="utf-8")
    found = re.search(r"^--@setting (-?\d+)", text, re.M)
    return found[1] if found else "1"


def find_map(name, seats=2):
    if name in ("field", "towns"):
        path = WORK / (f"{name}.h3m" if seats == 2 else f"{name}-{seats}.h3m")
        data = field_map.build(sandbox.CACHE / "complete/Maps", field_map.TOWNS if name == "towns" else (), seats)
        if not path.exists() or path.read_bytes() != data:     # another game may be reading it
            # Several workers can start with the same fixture in an empty build.
            temporary = path.with_suffix(f".{os.getpid()}.tmp")
            temporary.write_bytes(data)
            temporary.replace(path)
        return path
    if Path(name).parent == Path("generated"):
        # Use the same input for both games, even if a later port changes its generator.
        path = WORK / "random-maps/original" / Path(name).name
        if not path.is_file() or path.suffix.lower() != ".h3m":
            raise Problem(f"no generated map {name}, run random_maps.py first")
        return path
    for folder in (HERE / "maps", sandbox.CACHE / "complete/Maps"):
        if (folder / name).is_file():
            return folder / name
    raise Problem(f"no map {name}; Complete's maps come from stage.py")


# ----- records --------------------------------------------------------------

@dataclass
class Draw:
    low: int
    high: int
    result: int
    caller: str         # an address in the original, a chain of functions in the port
    place: str = ""     # the script line that runs, if any
    when: int = 0       # how many lines of battle came before it in the case
    user: str = ""      # the script calling the library, if a library draws


@dataclass
class Section:
    """What one game recorded for one command."""
    command: str
    draws: list = field(default_factory=list)
    says: list = field(default_factory=list)
    events: list = field(default_factory=list)     # (event, draws so far in this command)
    lines: list = field(default_factory=list)       # (script line, lines of battle before it)
    wrote: list = field(default_factory=list)       # (kind, index, first byte, bytes, script line)
    faults: list = field(default_factory=list)
    failed: list = field(default_factory=list)      # "module onEvent: error" of the port's scripts
    battle: list = field(default_factory=list)
    battles: list = field(default_factory=list)     # where each battle begins and ends, as in Draw.when
    log: list = field(default_factory=list)         # (kind, text, script line, lines of battle before it)
    seeds: list = field(default_factory=list)       # (draws so far in this command, seed)
    tables: dict = field(default_factory=dict)      # {creature.13.speed: value}
    options: dict = field(default_factory=dict)     # {number: value} of the options that are on after the start
    defaults: dict = field(default_factory=dict)    # the same before the start, after visiting any menus
    before_menu: dict = field(default_factory=dict) # with pictures, before touching any controls
    menu_options: dict = field(default_factory=dict) # port, all slots after visiting the menus
    preferences: str = ""   # what the original has from its heroes3.ini, in the order of original/oracle.c
    pictures: list = field(default_factory=list)    # pictures.Taken
    computers: list = field(default_factory=list)   # each player that completed philAI::DoAI
    played: int = 0         # milliseconds of processor time that the computer players needed
    places: list = field(default_factory=list)      # where "visitobject" and the like found the object
    cells: int = 0          # where the original had the map in memory when the computers began
    modules: list = field(default_factory=list)     # how many the port runs, counted at each start and loaded game
    menu_dialogs: list = field(default_factory=list)  # questions and messages before starting the selected map


def stop_of(text, who):
    """(case, why) if the game did not reach the end of its commands, else None."""
    case, command, ended = START, "start", None
    for line in text.split("\n"):
        kind, *rest = line.split("\t")
        if kind == "run":
            command = rest[1]
            case = command[5:] if command.startswith("case ") else case
        elif kind in ("fail", "stuck"):
            return case, f"{who} stopped in \"{command}\": " + (" ".join(rest) if kind == "fail" else "it did not end")
        elif kind == "end":
            ended = int(rest[0])
    return None if ended == 0 else (case, f"{who} crashed or ran out of time in \"{command}\"")


def by_case(text):
    """{case: its lines}, and those before the first under START."""
    parts = re.split(r"(?m)^(?=run\t[^\t\n]*\tcase )", text)
    return {START: parts[0], **{re.match(r"run\t[^\t]*\tcase ([^\n]*)", part)[1]: part for part in parts[1:]}}


def read_records(text):
    """The sections of the lines of a case."""
    sections, battle, script = [Section("start")], 0, ""
    windows = {}
    for line in text.split("\n"):
        kind, *rest = line.split("\t")
        if kind == "run":
            sections.append(Section(rest[1]))
            windows.clear()
            if rest[1] == "begin":
                battle = 0
        elif kind == "menu":
            # Menu rolls precede the seed of the map. A dialog can already
            # have consumed an answer, e.g. declining a language restart.
            previous = sections[-1]
            dialogs = [say for section in sections for _, say in section.says
                       if say[0] in ("dialog", "choose", "checks")]
            sections = [Section("start", pictures=previous.pictures, before_menu=previous.before_menu,
                                menu_dialogs=dialogs, failed=[text for section in sections for text in section.failed])]
        elif kind == "draw":
            place = rest[5] if len(rest) > 5 else ""
            library = LIBRARY in place.split("<")[0]
            if library:
                # Earlier recordings only have the last script seen, which
                # can be stale when a previously seen line runs again.
                user = rest[6] if len(rest) > 6 else script
            else:
                script = script_of(place) or script
                user = ""
            sections[-1].draws.append(Draw(int(rest[1]), int(rest[2]), int(rest[3]), rest[4], place, battle, user))
        elif kind == "say":
            # Old port observers reported unused click lists as a synthetic
            # window in finish, outside the span compared by during().
            if rest[1] == "window" and rest[2].startswith("no window opened for the clicks of case line "):
                sections[-1].failed.append(rest[2])
                continue
            sections[-1].events.append(("dialog", len(sections[-1].draws)))
            show = {"window": window, "choose": choice, "dialog": dialog}.get(rest[1], tuple)
            said = tuple(show([marked(part) for part in rest[1:]]))
            sections[-1].says.append((rest[0], said))
            if rest[1] == "window":
                # The parent can resume after a dialog or a different plugin
                # window. Keep its raw class before aliases collapse to one.
                windows[rest[2]] = said
        elif kind == "line":
            sections[-1].lines.append((rest[0], battle))
            script = script if LIBRARY in rest[0] else script_of(rest[0])
        elif kind == "wrote":
            sections[-1].wrote.append((rest[0], *map(int, rest[1:4]), rest[4]))
        elif kind == "table":
            sections[-1].tables[rest[0]] = " ".join(marked(rest[1]).split())
        elif kind == "seed":
            sections[-1].seeds.append((len(sections[-1].draws), rest[0]))
        elif kind == "option":
            sections[-1].options[int(rest[0])] = int(rest[1])
        elif kind == "default":
            sections[-1].defaults[int(rest[0])] = int(rest[1])
        elif kind == "beforemenu":
            sections[-1].before_menu[int(rest[0])] = int(rest[1])
        elif kind == "menuoption":
            sections[-1].menu_options[int(rest[0])] = int(rest[1])
        elif kind == "preferences":
            sections[-1].preferences = rest[0]
        elif kind == "picture":
            sections[-1].pictures.append(picture_of(rest, sections[-1].says, windows))
        elif kind == "failed":
            sections[-1].failed.append(rest[0])
        elif kind == "modules":
            sections[-1].modules.append(int(rest[0]))
        elif kind == "computer":
            sections[-1].computers.append(int(rest[0]))
            sections[-1].events.append(("computer turn", len(sections[-1].draws)))
        elif kind == "played":
            sections[-1].played = int(rest[0])
        elif kind == "object":
            sections[-1].places.append("/".join(rest))
        elif kind == "cells":
            sections[-1].cells = int(rest[0])
        elif kind == "battle":
            # Defending (3) and waiting (8) leave old values in the rest, and all but
            # a spell of the hero (1) and an attack (6) in the first number.
            if rest[0] == "action":
                sections[-1].events.append(("action", len(sections[-1].draws)))
                rest[1] = re.sub(r"does ([38]) .*", r"does \1", rest[1])
                rest[1] = re.sub(r"does (?![1386] )(\d+) -?\d+", r"does \1", rest[1])
            sections[-1].battle.append(rest)
            battle += 1
            if rest[0] in ("begin", "end"):
                sections[-1].battles.append(battle)
        elif kind == "log":
            sections[-1].log.append((rest[1], " ".join(marked(rest[2]).split()), rest[0], battle))
        elif kind == "missing":         # the original's draw, with its "when"
            when, _, rest[2] = rest[2].partition("|")
            sections[-1].faults.append((kind, rest, int(when)))
        elif kind == "extra":
            sections[-1].faults.append((kind, rest, battle))
    return sections


LIBRARY = "stdlib.er"       # scripts whose functions draw for others


def script_of(place):
    """The script of a place "script.erm:line<...", or "" for one of a plugin."""
    found = re.match(r"(.*?\.er[mt]):\d+", place)
    return found[1] if found else ""


PLUGIN_WINDOW = "of WoG or a plugin"
CLASSES = dict(line.split("\t") for line in (HERE / "original/classes.tsv").read_text().splitlines()[2:])


def colors():
    """{name of a color in lower case: how the texts below write it}, {code of the port: that}"""
    table = re.search(r"local colors.*?= \{(.*?)\n\}", (ROOT / "era/scripts/text.luau").read_text(), re.S)[1]
    names, first = {}, {}
    for name, number in re.findall(r"(\w+)=(\d+)", table):
        first.setdefault(int(number), name)
        names[name] = first[int(number)]
    # Rainbow expands a highlighted span to its opaque RRGGBBAA spelling.
    # The port stores the identical (255, 231, 148) ink as the color g.
    names["ffe794ff"] = names["g"]

    def code(i):
        bits = [3, *(7 + (i - 19 >> n & 1) for n in (2, 1, 0))] if i >= 19 else [i - 16 if i >= 17 else i + 14]
        return "".join(f"\\x{byte:02x}" for byte in bits)
    return names, {code(i): name for i, name in first.items()}


COLORS, COLOR_BYTES = colors()
COLOR_BYTES[r"\x0b"] = "00000000"  # the widget color in a wrapped line
SIDE_BYTES = {r"\x03\x08\x08\x08" + code: f"text align={side}" for side, code in
              (("left", r"\x07\x07"), ("center", r"\x07\x08"), ("right", r"\x08\x07"))}


def marked(text):
    """A text with its colors by name. The original writes {~Red}no{~}, the
    port a code for each tag. Pictures inside a text become {~>file:group:frame}.
    A carriage return is not drawn.
    The port's name for the skill pictures of Advanced Classes is its own."""
    for byte, name in (COLOR_BYTES | SIDE_BYTES).items():
        text = text.replace(byte, "{~" + name + "}")
    text, kept = text.replace("\\x0d", "").replace("\\x1f", "{~}").replace("acskil82.def", "secsk82.def"), []

    def tag(match):
        word = match[1]
        if not word:
            return "{~}" if not kept or kept.pop() else ""
        picture = re.match(r">\s*(\w+)\.\w+((?::\d+)*)", word)
        if picture:
            numbers = [int(n) for n in picture[2].split(":")[1:]]
            group, frame = numbers if len(numbers) == 2 else (0, *numbers, 0)[:2]
            return f"{{~>{picture[1].lower()}:{group}:{frame}{' block' * ('block' in word)}}}"
        kept.append(not word.startswith("text ") or word in SIDE_BYTES.values())
        return "{~" + COLORS.get(word.lower(), word.lower()) + "}" if kept[-1] else ""

    text = re.sub(r"\{~([^{}]*)\}", tag, text)
    # A block stands on lines of its own. The port makes room for it with empty ones.
    return re.sub(r"(?:\\n)*\{~>([^{}]*) block\}(?:\\n)*", r"{~>\1}", text)


def dialog(say):
    """The game passes a morale or luck of one as 0 and writes +1 under the picture.
    Some scripts of the port write a blank there where the original writes nothing."""
    def icons(part):
        # QuickDialog passes the sprite filename by pointer instead of an
        # enum (wog native dialogs.era+EFF0, +5A12, +5A8F). Use the port's
        # RES_COMMANDER_SKILL for this DEF. Keep the frame and caption.
        sprite = re.match(r"(\d+)(?=:\d+:Dlg_NPC2\.def:)", part)
        if sprite and 0x100000 < int(sprite[1]) <= 0x7fffffff:
            part = "46" + part[sprite.end():]
        return re.sub(r"\b(1[1346]):0:(\w+\.def):([+-])1\b",
                      lambda m: f"{m[1]}:{m[3].strip('+')}1:{m[2]}:{m[3]}1",
                      re.sub(r"(?<=\.def:) +", " ", part))

    return tuple(icons(part) if i == 3 else part for i, part in enumerate(say))


def picture_of(rest, says, windows):
    """A picture with the same name for both games: windows by their class, dialogs with their text."""
    kind, _, name = rest[1].partition(" ")
    opened = windows.get(name) if kind in ("window", "view") else None
    text = ""
    if kind in ("window", "view"):
        name = CLASSES.get(name, name)
        name = "of a mod" if name not in CLASSES.values() else name
    said = says[-1][1] if says and (kind == "dialog" or name == "of a mod") else ("",)
    if opened and name == "of a mod":
        said = opened
    if said[0] in ("dialog", "choose", "checks"):   # a window of its own only in one of the games
        kind, name, text = "dialog", "", said[2]
    elif said[0] == "window":
        text = max(said[2], key=len, default="")
    text = shorten([re.sub(r"(\\r|\\n|\s)+", " ", text)], 1)[:60]
    return pictures.Taken(int(rest[0]), f"{kind} {name}".strip(), text)


def choice(say):
    """A list to choose from. The port has a button in place of a last line "Cancel"."""
    kind, count, title, lines, line = say
    if lines.endswith("|Cancel|"):
        count, lines = int(count) - 1, lines.removesuffix("Cancel|")
    return kind, str(count), title, lines, line


def rank_cells(parts):
    """Compare the eight-byte cells of WoG's Stack Experience table.

    The native dialogs plugin at +C245..+C29F pads from the first space
    through byte 16 without terminating its stack buffer. On affected runs
    textWidget copies the same bytes from beyond it into every cell. The
    54 by 16 widgets draw one line. Raw records and frames remain intact.
    """
    ranks = "Basic Novice Trained Skilled Proven Veteran Adept Expert Elite Master Ace".split()
    if (len(parts) < 16 or parts[0] != "text Stack Experience"
            or list(parts[3:14]) != ["text " + rank for rank in ranks]
            or list(parts[14:16]) != ["text % Exp. Ranks", "text # Exp. Ranks"]):
        return parts
    # Captions come first, then eleven cells per caption in the same order.
    first = "text " + "0%".ljust(16)
    start = next((i for i in range(16, len(parts)) if parts[i].startswith(first)), None)
    if start is None:
        return parts
    end = start + (start - 14) * len(ranks)
    suffix = parts[start][len(first):]
    if end > len(parts) or not suffix:
        return parts
    cells = []
    for part in parts[start:end]:
        visible = part[len("text "):len(first)].rstrip(" ")
        if (not part.startswith("text ") or part[len(first):] != suffix or len(visible) > 8
                or not re.fullmatch(r"[+=-]?[0-9]+%?|YES|NO", visible)):
            return parts
        cells.append("text " + visible)
    return [*parts[:start], *cells, *parts[end:]]


def window(say):
    """A window by its class, with its texts and what a right click on its parts says."""
    unknown = re.fullmatch("[0-9a-f]+", say[1]) and say[1] not in CLASSES
    parts = {"text": [], "right": []}
    widgets = rank_cells(say[2:]) if unknown else say[2:]
    for part in widgets:
        kind, _, text = part.partition(" ")
        parts[kind].append(re.sub(r"(\\r|\\n|\s)+", " ", text).strip())
    return ("window", PLUGIN_WINDOW if unknown else CLASSES.get(say[1], say[1]),
            *(tuple(sorted(filter(None, texts))) for texts in parts.values()))


def texts_of(say):
    """The texts of any dialog and what a right click says, as window() gives them."""
    if say[0] == "window":
        return say[2:]
    if say[0] == "choose":
        texts = [say[2], *say[3].split("|")]
    elif say[0] == "dialog":
        texts = [say[2], *(icon.split(":", 3)[-1] for icon in say[3].split(" ") if icon.count(":") >= 3)]
    else:
        texts = say[1:]
    return tuple(filter(None, (re.sub(r"(\\r|\\n|\s)+", " ", text).strip() for text in texts))), ()


def compare_windows(left, right):
    """What a window of the original shows and the port does not, and the other way around."""
    result = []
    if left[0] == "window" != right[0]:
        # The port asks with a dialog or a list of its own instead.
        words = " ".join(texts_of(right)[0]).replace("{", "").replace("}", "")
        missing = [text for text in sum(texts_of(left), ()) if text.replace("{", "").replace("}", "") not in words]
        return "\n      " + ("its texts that the port does not show: " + shorten(missing, 20) if missing
                            else "the port shows its texts, but not such a window")
    for what, a, b in zip(("texts", "right clicks"), texts_of(left), texts_of(right)):
        for who, texts in (("the original", Counter(a) - Counter(b)), ("the port", Counter(b) - Counter(a))):
            if texts:
                result.append(f"\n      {what} only in {who}: " + shorten(list(texts), 12))
    return "".join(result)


def shorten(texts, most):
    return " | ".join(text if len(text) < 200 else text[:200] + "..." for text in texts[:most]) + (
        f" and {len(texts) - most} more" if len(texts) > most else "")


def slug(name):
    return re.sub(r"[^a-z0-9]+", "-", name.lower()).strip("-")


# ----- running --------------------------------------------------------------

def compiler():
    gcc = sorted(Path("/nix/store").glob("*-i686-w64-mingw32-gcc-wrapper-*/bin/i686-w64-mingw32-gcc"))
    threads = sorted(p.parent for p in Path("/nix/store").glob("*-mcfgthread-i686-w64-mingw32-*/lib/libmcfgthread.a"))
    if not gcc or not threads:
        raise Problem("no i686-w64-mingw32-gcc in the Nix store")
    return [str(gcc[-1]), f"-L{threads[-1]}"]


def plugin_of(scenario):
    """Compile only the optional hooks this scenario uses, in a stable order."""
    commands = {command.partition(" ")[0] for case in scenario.cases for command in case.event}
    hooks = []
    if scenario.pictures:
        hooks.append("recruits" if "inrecruit" in commands else "pictures")
    if scenario.chapter:
        hooks.append("chronicles")
    if scenario.player_menu:
        hooks.append("playermenu")
    if scenario.last_wallpaper:
        hooks.append("lastwallpaper")
    if "computers" in commands:
        hooks.append("mapplace")
    if "intactics" in commands:
        hooks.append("tactics")
    if any("+wait" in step for case in scenario.cases if case.name == START for step in case.event
           if step.startswith("inwindow ")):
        hooks.append("menuclock")
    if "restart" in commands:
        hooks.append("restart")
    return "-".join(hooks)


def thinks(case):
    return any(command.split()[:1] == ["computers"] for command in case.event)


def build_plugin(variant=""):
    """The plugin for the original. Those that take pictures and the one that
    says where the map is in memory are other files, so a change of them leaves
    the records of all other files as they are."""
    source = HOTSEAT_PLUGIN or HERE / "original/oracle.c"
    target = WORK / f"oracle{'-' * bool(variant)}{variant}.era"
    sources = {source, HERE / "original/oracle.c", HERE / "tables.h"}
    hooks = variant.split("-") if variant else []
    if {"pictures", "recruits", "record_play"}.intersection(hooks):
        sources.add(HERE / "original/pictures.h")
    if "chronicles" in hooks:
        sources.add(CHAPTER_DATA)
    if "playermenu" in hooks:
        sources.add(HERE.parent / "hotseat/menu.h")
    if "record_play" in hooks:
        sources.add(HERE / "original/record_play.h")
    newest = max(path.stat().st_mtime for path in sources)
    if not target.exists() or target.stat().st_mtime < newest:
        gcc, *libraries = compiler()
        subprocess.run([gcc, "-O1", "-Wall", "-Wextra", "-Wno-cast-function-type", "-shared", "-static-libgcc",
                        "-Wl,--no-insert-timestamp", *(f"-D{hook.upper()}" for hook in hooks), "-o", str(target), str(source),
                        *libraries], check=False)
        if not target.exists() or target.stat().st_mtime < newest:
            raise Problem(f"{source} does not compile")
    return target


class Side:
    """What one game did in the cases of a file. Each case is kept by itself, with
    a key of all that went into it, and is played again only if that changes."""
    def __init__(self, folder, who, start):
        self.folder, self.who, self.start = folder, who, start      # "start" names the files of the map start

    def fresh(self, case, key):
        path = self.folder / f"{slug(case)}.key"
        if not path.is_file() or path.read_text() != key or not path.with_suffix(".records.gz").is_file():
            return False
        # A stop is a recorded failure until the user asks for another run.
        if path.with_suffix(".stopped").is_file():
            return True
        if self.start == "base":
            return self.has_saves(case)
        # The port discards its saves. All three dumps (two at map start)
        # are needed to compare the values and the bytes that supplied them.
        name = self.start if case == START else slug(case)
        parts = ["original", "port"] if case == START else ["before", "original", "port"]
        return all((self.folder / f"{name}.{part}.{ext}.gz").is_file()
                   for part in parts for ext in ("txt", "index", "raw"))

    def save_files(self, case):
        """The saves and script variables of a completed original case."""
        name = slug(case)
        parts = [self.start] if case == START else [name + ".before", name + ".after"]
        suffix = ".gm1" if case == START else ".original.gm1"
        return [self.folder / (part + ext) for part in parts for ext in (suffix, ".wog", ".erm")]

    def has_saves(self, case):
        return all(path.is_file() for path in self.save_files(case))

    def port_input(self, case):
        """A new recording of the same commands can still give different saves."""
        return (self.note(case, "key"), *(file_hash(path) for path in self.save_files(case) if path.suffix != ".erm"))

    def reuse(self, recordings, keys):
        """Seed this checkout with complete, matching records of the original.

        A previous run may have been interrupted. Never copy a stop, a key
        without its saves, or anything from an unfinished .run directory.
        Write the local key last, as in keep(). The other checkout stays intact.
        """
        source = Side(recordings / self.folder.parent.name / "original", self.who, self.start)
        if not source.folder.is_dir() or source.folder.resolve() == self.folder.resolve():
            return
        files = {}
        for path in source.folder.iterdir():
            files.setdefault(path.name.partition(".")[0], []).append(path)
        for case, key in keys.items():
            name = slug(case)
            if self.fresh(case, key) or not source.fresh(case, key) or (source.folder / f"{name}.stopped").exists():
                continue
            self.folder.mkdir(parents=True, exist_ok=True)
            self.forget(case)
            for path in files[name] + (files.get(self.start, []) if case == START else []):
                if path.suffix in (".gz", ".gm1", ".erm", ".wog", ".pic") and path.is_file():
                    shutil.copyfile(path, self.folder / path.name)
                elif (path.name in (self.start + ".exports", self.start + ".setups") and
                      path.is_dir() and not path.is_symlink()):
                    shutil.copytree(path, self.folder / path.name, symlinks=True)
            (self.folder / f"{name}.key").write_text(key)

    def keep(self, work, case, key, records, refused, stopped=None):
        """Moves the files of a case out of the folder of the run."""
        self.folder.mkdir(parents=True, exist_ok=True)
        self.forget(case)
        name = slug(case)
        for path in work.glob(f"{self.start if case == START else name}.*"):
            if stopped and pictures.cut_off(path):      # the game ended while it wrote this one
                path.unlink()
            elif path.suffix == ".raw":
                pictures.pack(path, self.folder / path.with_suffix(".pic").name)
            else:
                path.rename(self.folder / path.name)
        (self.folder / f"{name}.records.gz").write_bytes(gzip.compress(records.encode("cp1251", "replace"), 3))
        if refused:
            (self.folder / f"{name}.refused").write_text("\n".join(refused))
        if stopped:
            folder = self.folder / f"{name}.run"
            folder.mkdir()
            for entry in list(work.iterdir()):
                if entry.name in ("screen.bmp", "debug", "era.log", "stdout.txt"):
                    entry.rename(folder / entry.name)
            (self.folder / f"{name}.stopped").write_text(stopped)
        (self.folder / f"{name}.key").write_text(key)

    def forget(self, case):
        for path in [*self.folder.glob(f"{slug(case)}.*"),
                     *(self.folder.glob(f"{self.start}.*") if case == START else ())]:
            shutil.rmtree(path) if path.is_dir() else path.unlink()

    def read(self, case):
        """The sections of a case, None if it was not played."""
        path = self.folder / f"{slug(case)}.records.gz"
        return read_records(gzip.decompress(path.read_bytes()).decode("cp1251")) if path.exists() else None

    def note(self, case, kind):
        path = self.folder / f"{slug(case)}.{kind}"
        return path.read_text() if path.exists() else None

    def play(self, cases, keys, prepare, start):
        """Runs the game for the cases, and for the start if that has a key. After a
        case that stops it, it starts again with the next."""
        work, left = self.folder.with_name(self.folder.name + ".run"), list(cases)
        for case in keys:               # a game that does not start must not leave an older result
            if not self.fresh(case, keys[case]):
                self.forget(case)
        while True:
            shutil.rmtree(work, ignore_errors=True)
            work.mkdir(parents=True)
            prepare(work, left)
            start(work)
            path = work / "records.txt"
            text = path.read_text(encoding="cp1251", errors="replace") if path.exists() else ""
            stop, parts = stop_of(text, self.who), by_case(text)
            if stop and stop[0] == START:
                raise Problem(f"{stop[1]}\n  its records: {work}")
            refused = refusals(work / "era.log")
            # A run can start from a placed map, a saved game or an
            # already recorded start. Keep errors belonging to that run
            # even if we will not replace the record of map start.
            if self.start == "start" and (START not in keys or self.fresh(START, keys[START])):
                refused.extend(error for section in read_records(parts[START]) for error in section.failed)
            for case, records in parts.items():
                if case in keys and not self.fresh(case, keys[case]):
                    self.keep(work, case, keys[case], records, refused, stop[1] if stop and stop[0] == case else None)
            names = [c.name for c in left]
            left = left[1 + names.index(stop[0]):] if stop else []
            if not left:
                shutil.rmtree(work)
                return


def file_hash(path):
    with path.open("rb") as source:
        return hashlib.file_digest(source, "sha256").hexdigest()


def digest(*parts):
    return hashlib.sha256(b"".join(part if isinstance(part, bytes) else repr(part).encode() for part in parts)).hexdigest()


def game_save(scenario, name):
    """Keep replay snapshots out of the multiplayer load picker. See hotseat/menu.h."""
    if scenario.player_menu and name.endswith(".gm1"):
        name = name[:-4] + ".tmp"
    return "Games/" + name


def settings_of(scenario, side):
    start = [a for case in scenario.cases if case.name == START for a in case.answers]
    menu = [c for case in scenario.cases if case.name == START for c in case.event]
    loading = menu[-1:] == ["picture loading"]
    if loading:
        if scenario.pictures != "windows" or scenario.campaigns or scenario.player_menu:
            raise Problem(f"{scenario.name}: picture loading requires a single map with pictures windows")
        menu.pop()
    if menu and (scenario.pictures != "windows" or any(c.split()[0] not in ("inown", "inwindow") for c in menu)):
        raise Problem(f"{scenario.name}: map start takes inown and inwindow followed by optional picture loading")
    # 36 wog asks for the last density. Only explicit launcher choices
    # supply one to the original. A clean profile must exercise its default.
    density = scenario.modules.get("wog_garrisons")
    saved = side.start == "base" and scenario.pictures == "windows" and density in ("1", "2", "3")
    return [f"scenario {scenario.map}" if scenario.chapter else "scenario Case.h3m",
            *(f"{k} {v}" for k, v in scenario.settings.items()),
            *([f"garrisons {density}"] if saved else []),
            *(["playermenu 1"] if scenario.player_menu and side.start == "start" else []),
            *(["chapterbonus 1"] if scenario.second_bonus and side.start == "start" else []),
            *(["answer " + " ".join(start)] if start else []), *pictures_for(scenario, side.start),
            *([f"selection {50 if menu else 51}"] if scenario.pictures == "windows" else []),
            *(["wallpaper last"] if scenario.last_wallpaper and side.start == "start" else []),
            *(["loading 1"] if loading else []),
            *("menu " + c for c in menu)]


def pictures_for(scenario, name):
    """The command for the pictures of a case, or none."""
    return [f"pictures {name} {int(scenario.pictures == 'windows')}"] if scenario.pictures else []


SKINS = "Mods/Random wallpaper/Data/RandomSkin/Random skin.txt"


def fixed_wallpapers(data, *, last=False):
    """Keep all groups and their sizes, using one endpoint of each group.

    RandomSkin reads this list before the game opens its first menu. Its
    first entry is also the key passed to GlobalRedirectFile at 0x412B20.
    The lastwallpaper fixture seeds the five indices above zero. The port's
    onWallpaperIndex selects the same endpoint.
    """
    fixed = []
    for group in data.split(b"*"):
        pictures = [name.strip() for name in group.splitlines() if name.strip()]
        if not pictures:
            raise Problem(f"empty wallpaper group in {SKINS}")
        selected = pictures[-1 if last else 0]
        fixed.append(b"\r\n".join([pictures[0]] + [selected] * (len(pictures) - 1)))
    return b"\r\n*\r\n".join(fixed)


def campaign_hashes(scenario, chapters):
    """Fingerprint both replay drivers' shared header without mounting it as game media."""
    files = [(name, file_hash(path)) for name, path in chapters.items()]
    if scenario.chapter:
        files.append((CHAPTER_DATA.name, file_hash(CHAPTER_DATA)))
    return files


def campaign_files(scenario):
    """Supply chapters missing from an older staged game to both sandboxes.

    The staged files already contribute to sandbox.game_id. Keep any added
    files outside the writable run directory so sandbox.run binds them read-only.
    """
    if not scenario.campaigns:
        return {}
    resources = os.environ.get("ERA_ORACLE_CAMPAIGNS") or os.environ.get("H3ERA_RESOURCES")
    chapters = {name: blob for name, blob in stage.inventory(os.environ["ERA_2306"])
                if name.startswith("Mods/WoG/Maps/") and name.lower().endswith(".h3c")}
    if len(chapters) != 8:
        raise Problem(f"expected eight Chronicles in the release, found {len(chapters)}")
    files = {}
    for name, blob in chapters.items():
        path = sandbox.CACHE / "game" / name
        if not path.is_file():
            if not resources or not (Path(resources) / name).is_file():
                raise Problem(f"missing {name}. Restage the game or set ERA_ORACLE_CAMPAIGNS to the resource root")
            path = (Path(resources) / name).resolve()
            if path.is_relative_to(WORK):
                raise Problem(f"campaign overlays must be outside {WORK}")
            files[name] = path
        if stage.blob_id(path.read_bytes()) != blob:
            raise Problem(f"{path} differs from the original {name}")
    return files


def saved_setup():
    """The release defaults as saved by the original options window."""
    groups = {}
    rows = (ROOT / "include/Game/era_option_rows.h").read_text()
    for number, state in re.findall(r"^\{ \d+, \d+, (\d+), ([01]) \},", rows, re.M):
        groups.setdefault(int(number), []).append(int(state))
    values = [0] * 1000
    for number, choices in groups.items():
        if len(choices) > 1:
            values[number] = choices.index(1)
        else:
            values[number] = choices[0] ^ int(1 <= number <= 4)
    # 0x7787ab calls 0x778c58 and 0x7771e0 for a previous setup,
    # even before the main menu. With 131 off, 144 has state 2.
    values[144] = 2
    return struct.pack("<1000i", *values)


# Nine text categories and six data categories, separate or merged by category.
EXPORT_FILES = {"menu-export": 15, "menu-merged": 9, "menu-bank-export": 15}


def menu_fixture(scenario, side):
    """Files and folders visible to both games, each private to its run.
    A directory has no initial contents unless these are listed beneath it."""
    fixture = {}
    if scenario.difficulty_ini and side.start == "base":
        # The script writes its first summary before map-start ERM commands.
        # Have it read the saved options then, just as on later loads.
        lines = ["[main]", *(f"{k}={v}" for k, v in scenario.difficulty_ini.items()), ""]
        fixture["Runtime/difficulty mod.ini"] = ("difficulty mod.ini", "\r\n".join(lines).encode("ascii"))
    if scenario.name == "translated-ranks":
        data = (HERE / "pictures" / "translated-ranks.json").read_bytes()
        fixture["Mods/WoG/lang/en/check-ranks.json"] = ("check-ranks.json", data)
    if scenario.name in ("translated-artifact", "translated-artifact-inline"):
        external = scenario.name == "translated-artifact"
        settings = {"text_format": "Stats %s / %s / %s / %s", "increase_format": "gain %d",
                    "decrease_format": "loss %d", "external_widget": external,
                    "external_widget_font": "tiny.fnt", "place_below_text": external}
        data = json.dumps({"gem_plugin.artifact_hints.primary_skills": settings}).encode()
        fixture["Mods/WoG/lang/en/check-artifact.json"] = ("check-artifact.json", data)
    if scenario.name == "help-plugin-notes":
        data = (HERE / "pictures" / "help-plugin-notes.json").read_bytes()
        fixture["Mods/WoG/lang/check-plugin-notes.json"] = ("check-plugin-notes.json", data)
    if scenario.name in ("bank-rewards", "menu-bank-export"):
        data = (HERE / "banks" / "bank-rewards.json").read_bytes()
        fixture["Mods/WoG/lang/check-bank-rewards.json"] = ("check-bank-rewards.json", data)
    if scenario.name in EXPORT_FILES:
        fixture["Runtime/Exports"] = (side.start + ".exports", None)
    if fixture:
        return fixture
    if scenario.name in ("wog-options-files", "wog-options-transfer"):
        # The games install different directories. Give the player the same
        # previous setup location and the same files to browse.
        # 0x7786dd-0x778798 falls back to the game directory if the
        # previous file is absent. Start with the actual release setup.
        ini = b"[WoGification]\r\nOptions_File_Path=Z:\\work\\game\\Setups\\\r\n"
        folder = side.start + ".setups" if scenario.name == "wog-options-transfer" else "Setups"
        setup = saved_setup()
        files = {"WoG.ini": ("WoG.ini", ini), "Setups": (folder, {"More": None, "WoGSetupEx.dat": setup})}
        # The port keeps its previous selection beside era.cfg. The
        # original reads it from the exported file named by WoG.ini.
        if side.start == "start":
            files["options.dat"] = ("options.dat", setup)
        return files
    return {}


def menu_files(work, fixture):
    files = {}
    for name, (entry, content) in fixture.items():
        path = files[name] = work / entry
        if isinstance(content, bytes):
            path.write_bytes(content)
        else:
            path.mkdir()
            for child, data in (content or {}).items():
                if data is None:
                    (path / child).mkdir()
                else:
                    (path / child).write_bytes(data)
    return files


def json_difference(path, a, b):
    """Report the first difference in each file, ignoring object order and whitespace."""
    if type(a) is not type(b):
        return f"{path} type: original {type(a).__name__}, port {type(b).__name__}"
    if isinstance(a, dict):
        for key in sorted(a.keys() | b.keys()):
            if key not in a:
                return f"{path}.{key} added"
            if key not in b:
                return f"{path}.{key} missing"
            difference = json_difference(f"{path}.{key}", a[key], b[key])
            if difference:
                return difference
    elif isinstance(a, list):
        if len(a) != len(b):
            return f"{path} length: original {len(a)}, port {len(b)}"
        for index, (left, right) in enumerate(zip(a, b)):
            difference = json_difference(f"{path}[{index}]", left, right)
            if difference:
                return difference
    elif a != b:
        return f"{path}: original {a!r}, port {b!r}"


def compare_exports(scenario, original, port, *, captured=None):
    """Keep the port's actual JSON, including files added since the reference."""
    data = []
    for side in (original, port):
        folder = side.folder / (side.start + ".exports")
        files = {}
        for path in sorted(folder.rglob("*.json")):
            if not path.is_file() or path.is_symlink():
                continue
            name = path.relative_to(folder).as_posix()
            try:
                files[name] = json.loads(path.read_bytes())
            except (ValueError, OSError, RecursionError) as error:
                raise Problem(f"cannot read {name} from {side.who}: {error}") from error
        if len(files) != EXPORT_FILES[scenario.name]:
            if side is original:
                raise Problem(f"incomplete original export for {scenario.name}: {len(files)} JSON files")
            yield f"{side.who} wrote {len(files)} of {EXPORT_FILES[scenario.name]} expected JSON files"
        data.append(files)
    a, b = data
    if captured is not None:
        captured.update(b)
    for name in sorted(a.keys() | b.keys()):
        if name not in a or name not in b:
            yield f"{name} missing from the {'original' if name not in a else 'port'} exports"
            continue
        difference = json_difference(name, a[name], b[name])
        if difference:
            yield difference


def compare_setups(original, port):
    """The exported file includes slots outside the options window."""
    data = []
    for side in (original, port):
        folder = side.folder / (side.start + ".setups")
        files = [p for p in folder.glob("*") if p.name.lower() == "wogsetupex.dat" and p.is_file()]
        if len(files) != 1:
            return [f"{side.who} did not save WoGSetupEx.dat"]
        raw = files[0].read_bytes()
        if len(raw) != 4000:
            return [f"{side.who} wrote {len(raw)} bytes to WoGSetupEx.dat"]
        data.append(struct.unpack("<1000i", raw))
    wrong = [f"setup {i}: original {a}, port {b}" for i, (a, b) in enumerate(zip(*data)) if a != b]
    if data[0][131] != 1 or data[0][144] != 1:
        wrong.append("the original did not save the selected no-forts options")
    return wrong


def compare_map_options(original, port):
    """The original records nonzero options. The port must inspect the full table."""
    if port.keys() != set(range(1000)):
        return ["missing or unexpected port option slots on the running map"]
    return [f"option {n} on the running map: original {original.get(n, 0)}, port {value}"
            for n, value in sorted(port.items()) if value != original.get(n, 0)]


def kept_variables(modules):
    """Request the original's named variables in the same order as carry() reads them."""
    variables = []
    for line in (HERE / "state.tsv").read_text().splitlines()[2:]:
        field, index, variable, *owners = line.split("\t")
        if not owners or any(module in modules for module in owners):
            variables.append(f"{state_field(field)} {index} {variable}\n")
    if "advanced_classes" in modules:
        # Field zero has no saved meaning. Each group becomes four career
        # fields in port/dump.cpp, including a class granted during setup.
        names = ["acm_chosenClass_", "acm_dontAskToChooseClassTillLevel_"]
        names.extend(f"{rank}_{path}_Hero" for rank in ("Master", "Grandmaster")
                     for path in ("Warrior", "Mage", "Adventurer"))
        variables.extend(f"0 {hero * len(names) + i} {name}{hero}\n"
                         for hero in range(156) for i, name in enumerate(names))
    return "".join(variables)


def original_command(line):
    if line.startswith("save42 "):
        return line.replace("save42 ", "save ", 1)
    if line.startswith("heroscreen "):
        # The Commander button has a fixed widget ID in the plugin
        # (wog native dialogs.era+A44D and +A5ED), outside GetButtonID.
        return re.sub(r"(?<= )@Commander(?=\+| |$)", "4445", line)
    return line


def play_original(scenario, cases, side, look=False, *, plugin=None):
    """Plays the cases that are new or changed in the original. With "look" it only
    says whether there are any."""
    settings = settings_of(scenario, side) + [f"option {k} {v}" for k, v in scenario.options.items()]
    settings += ["released 1"] * scenario.released
    settings += [f"place {p}" for p in scenario.places] + [f"setup {c}" for c in prepared(scenario.setup)]
    plugin = plugin or build_plugin(plugin_of(scenario))
    charts = scenario.loose_map()
    kept = kept_variables(scenario.modules)
    # The port draws with the pictures and the plugins of these mods whichever scripts are on.
    shown = picture_mods(scenario)
    mods = sorted([*scenario.mods, *shown], key=MODS.index) if shown else scenario.mods
    mods = [*mods, "Oracle"]
    skins = fixed_wallpapers((sandbox.CACHE / "game" / SKINS).read_bytes(), last=scenario.last_wallpaper) if (
        scenario.pictures and "Random wallpaper" in mods) else None
    # The last line of the list replaces the files of those before it.
    hidden = [path.relative_to(sandbox.CACHE / "game") for m in shown for path in
              (sandbox.CACHE / "game/Mods" / m).glob("[Dd]ata/*") if path.name.lower() in ("s", "buttons")]
    # What GEM's plugins do is done by its module in the port. Its settings are read by plugins of WoG,
    # too: with them a creature bank shows its guards as pictures.
    if "Game Enhancement Mod" in shown and "gem_fixes" not in scenario.modules:
        hidden += [Path("Mods/Game Enhancement Mod") / folder for folder in ("eraplugins", "Lang")]
    ini = None
    if scenario.pictures or scenario.ini:
        ini = (sandbox.CACHE / "game/heroes3.ini").read_bytes().decode("cp1252")
        for line in scenario.ini:
            key = line.partition("=")[0]
            ini, count = re.subn(rf"(?m)^{re.escape(key)}=[^\r\n]*", lambda match: line, ini)
            if count != 1:
                raise Problem(f"heroes3.ini has no {key}")
    def commands_of(case):
        name = slug(case.name)
        return [f"case {case.name}", "load base.gm1", "settle", *prepared(case.setup),
                f"save {name}.before.original.gm1", f"variables {name}.before",
                "answer " + " ".join(case.answers), f"seed {scenario.settings['seed']}",
                *case.rolls, *pictures_for(scenario, name), "begin",
                *(original_command(c) for c in case.event), "finish",
                f"save {name}.after.original.gm1", f"variables {name}.after"]

    # The Difficulty Mod reads Runtime/difficulty mod.ini at each loading. When the setup writes it as
    # the map starts, later cases of such a file need that start in the same run.
    whole = any("difm_SaveOptionsToIni" in c for c in scenario.setup)
    game = sandbox.game_id(WORK)
    chapters = campaign_files(scenario)
    # The port includes the original's key via Side.port_input().
    added = campaign_hashes(scenario, chapters)
    fixture = menu_fixture(scenario, side)
    keys = {START: digest(game, settings, mods, kept, plugin.read_bytes(),
                          *(chart.read_bytes() for chart in charts.values()), *([ini] if ini else []),
                          *(map(str, hidden)), *["in one run"] * whole, *([skins] if skins else []), *added,
                          *fixture.items())}
    keys.update((case.name, digest(keys[START], commands_of(case))) for case in cases)
    if not look and (recordings := os.environ.get("ERA_ORACLE_RECORDINGS")):
        side.reuse(Path(recordings), keys)
    old = [case for case in cases if not side.fresh(case.name, keys[case.name])]
    if look or not old and side.fresh(START, keys[START]):
        return bool(old) or not side.fresh(START, keys[START])
    if whole:
        old = list(cases)
        for case in keys:
            side.forget(case)

    def prepare(work, cases):
        if whole and side.fresh(START, keys[START]):
            raise Problem(f"{scenario.name}: a case stopped the original, and the options of the Difficulty Mod in "
                          f"heroes3.ini are gone, so the cases from \"{cases[0].name}\" on cannot be played")
        # All cases begin from the same save, also those that are played later.
        commands = [] if side.fresh(START, keys[START]) else ["save base.gm1", "variables base"]
        for case in cases:
            commands += commands_of(case)
        (work / "commands.txt").write_text("\n".join(commands) + "\n", encoding="cp1251")
        (work / "settings.txt").write_text("\n".join(settings) + "\n", encoding="cp1251")
        (work / "state.txt").write_text(kept)
        (work / "list.txt").write_bytes("".join(m + "\r\n" for m in mods).encode())
        if ini:
            (work / "heroes3.ini").write_bytes(ini.encode("cp1252"))
        if skins:
            (work / "skins.txt").write_bytes(skins)

    def start(work):
        files = {**chapters, **menu_files(work, fixture), "Mods/list.txt": work / "list.txt", **charts,
                 "Mods/Oracle/EraPlugins/oracle.era": plugin}
        if side.fresh(START, keys[START]):
            files[game_save(scenario, "base.gm1")] = side.folder / "base.gm1"
        if ini:
            files["heroes3.ini"] = work / "heroes3.ini"
        if skins:
            files[SKINS] = work / "skins.txt"
        sandbox.run(work, files, hidden)
        if sandbox.game_id(WORK) != game or campaign_hashes(scenario, chapters) != added:
            raise Problem(f"{scenario.name}: staged game changed during recording, see {work}")

    side.play(old, keys, prepare, start)


def port_archives():
    """The mods whose archives the port opens."""
    source = (ROOT / "src/ResourceManager/resourcemanager.cpp").read_text("cp1252")
    return set(re.findall(r'\{ "([^"]+)", "[^"]+\.(?:pac|zip)" \}', source))


def picture_mods(scenario):
    """The port draws from these archives whichever scripts are on."""
    if not scenario.pictures:
        return []
    archives = port_archives()
    return [mod for mod in RELEASED if mod not in scenario.mods and mod in archives]


def draw_queues():
    """[(address, function, looks)] of the original's functions that draw,
    {place of a single call: (function, looks)} and
    {function of the port: the original's function it draws for}."""
    rows, places, helpers = [], {}, {}
    for line in (HERE / "original/draws.tsv").read_text().splitlines():
        if not line.startswith(("#", "address")):
            address, function, kind, *also = line.split("\t")
            if kind not in ("rule", "looks"):
                raise Problem(f"unknown kind of draw in original/draws.tsv: {kind}")
            helpers.update((helper, function) for helper in " ".join(also).split())
            if address[0] == "=" or "+" in address:
                for place in address.lstrip("=").split(","):
                    places[place] = (function, kind == "looks")
                continue
            rows.append((int(address, 16), function, kind == "looks"))
    return rows, places, helpers


WOG_CODE = 0x639000     # the game's own code ends before this address
GAME, LOOKS, SCRIPT, PLUGIN = range(4)      # as in port/oracle.cpp


def script_links():
    """{module or function of the port: the original's scripts it stands for},
    from era/ports.tsv and what era/parity says about single triggers."""
    links = OrderedDict()
    with open(ROOT / "era/ports.tsv", encoding="utf-8") as file:
        for row in csv.DictReader(file, delimiter="\t"):
            for module in re.findall(r"\w+", row["implementation"]):
                links.setdefault(module, set()).add(row["source"].split("/s/")[-1].replace("/", "\\"))
    modules = {path.stem for path in (ROOT / "era/scripts").glob("*.luau")}
    # C++ sources mix byte literals in several code pages with UTF-8.
    # Only ASCII function names participate in the provenance lookup.
    function = re.compile(rb"^\w[\w:<>*& ,]*?\b([a-z]\w*)\(", re.M)
    defined = {path.stem: {name.decode("ascii") for name in function.findall(path.read_bytes())}
               for path in (ROOT / "src/Game").glob("era_*.cpp")}
    functions = set().union(*defined.values())
    for path in sorted((ROOT / "era/parity").glob("*.tsv")):
        with open(path, encoding="utf-8") as file:
            for row in csv.DictReader(file, delimiter="\t"):
                if "script" not in row:
                    break           # plugins.tsv has no scripts
                words = set(re.findall(r"\b[a-z]\w*\b", row.get("port") or ""))
                named = {"Era::" + word for word in words & functions}
                if not named:       # only the file
                    named = {"Era::" + word for file in words & defined.keys() for word in defined[file]}
                for name in named | words & modules:
                    links.setdefault(name, set()).add(row["script"].replace("/", "\\"))
    return links


def draws_of(sections):
    """The queues of port/oracle.cpp and what the original drew for each."""
    queues, places, helpers = draw_queues()
    starts = [queue[0] for queue in queues]
    kinds = OrderedDict((function, LOOKS if looks else GAME) for _, function, looks in queues)
    kinds.update((function, LOOKS if looks else GAME) for function, looks in places.values())
    lines = []
    for draw in (d for s in sections for d in s.draws):
        caller = int(draw.caller, 16)
        # Behind the function that draws the stack may hold old calls. Only era.dll has one that draws for others.
        callers = [part for part in draw.place.split("<") if "+" in part]
        callers = callers[:2 if callers[:1] == ["era.dll+318dc"] else 1]
        line = draw.place.split("<")[0]
        single = [places[part] for part in [f"{caller:x}", line, *callers] if part in places]
        if single:
            queue = single[0][0]
        elif starts[0] <= caller < WOG_CODE:
            queue = queues[bisect.bisect_right(starts, caller) - 1][1]
        else:
            script, plugin = script_of(draw.place), re.match(r"([^<]*)\+[0-9a-f]+", draw.place)
            queue = script + (f" for {draw.user}" if draw.user else "") or (plugin[1] if plugin else "WoG")
            kinds[queue] = SCRIPT if script else PLUGIN
        lines.append(f"{draw.low} {draw.high} {draw.result}\t{queue}\t{draw.when}|{draw.place or '@' + draw.caller}")
    head = [f"{queue}\t{kind}" for queue, kind in kinds.items()]
    head += [f"{helper}\t={function}" for helper, function in helpers.items()]
    links = sorted(script_links().items())
    head += [f"{name}\t@{script}" for name, scripts in links for script in sorted(scripts) if script in kinds]
    head += [f"{name}\t@{queue}" for queue, kind in kinds.items() if kind == SCRIPT and " for " in queue
             for name, scripts in links if queue.partition(" for ")[2] in scripts]
    steps = [step for section in sections for step in section.battles]
    head += [f"{first} {last}\t#" for first, last in zip(steps[::2], steps[1::2])]
    return "\n".join(head + lines) + "\n"


def write_draws(path, text):
    path.write_text(text, encoding="cp1251", errors="replace")


def port_start(sections):
    """Include the command that ends recording the opening draws."""
    # The first replay after linking asks for the field layout between
    # startup and "draws". Do not let that cache miss hide the last
    # command. Keep the extra section only if it recorded any activity.
    if len(sections) > 1 and sections[1].command == "fields fields.tsv":
        if sections[1] == Section("fields fields.tsv"):
            return sections[:1] + sections[2:3]
        return sections[:3]
    return sections[:2]


def during(sections):
    """The event of a case: what lies between "begin" and "finish"."""
    inside = False
    for section in sections:
        if section.command == "begin":
            inside = True
        elif section.command == "finish":
            return
        elif inside:
            yield section


def save_activity(directory, inputs, work):
    """Keep only listener names and activity for the build that executed them."""
    log = work / "era.log"
    if not log.is_file():
        return
    lines = {line for line in log.read_text(encoding="cp1251", errors="replace").splitlines()
             if re.fullmatch(r"(?:called|changed) on[A-Za-z0-9_]+ [a-z0-9_]+", line)}
    if not lines:
        return
    folder = Path(directory) / inputs["era.pack"] / inputs["EraLuau.dll"]
    folder.mkdir(parents=True, exist_ok=True)
    data = ("\n".join(sorted(lines)) + "\n").encode("ascii")
    (folder / (hashlib.sha256(data).hexdigest() + ".events")).write_bytes(data)


def recorded_commands(original, case, recorded):
    """Additional inputs read from the original outside the save and WoG files."""
    name = slug(case.name)
    # Computers value a pile of Mithril by its place in memory (era_landmarks.cpp, mithrilWorth).
    cells = [f"cells {s.cells}" for s in recorded if s.cells]
    if thinks(case) and not cells:
        raise Problem(f"{case.name}: the original did not say where its map is in memory (\"cells\")")
    return (list(spy_orders(original.folder / f"{name}.before.erm", case.spies)),
            list(spy_orders(original.folder / f"{name}.after.erm", case.spies)),
            usual_answers(recorded), cells)


def play_port(scenario, cases, side, original, look=False, *, continuous=False):
    """The same for the port, whose input is also what the original recorded."""
    program = WORK / "port"
    chapters = campaign_files(scenario)
    files = {**chapters, **scenario.loose_map(),
             "EraOracle.exe": program / "EraOracle.exe", "EraOracle.map": program / "EraOracle.map",
             "EraLuau.dll": ROOT / "build/src/Game/EraLuau.dll",
             "era.pack": scenario.pack}
    if scenario.pictures:
        # The original lists the recorder in Help. Give the port the same
        # read-only directory entry for that article. It never loads plugins.
        files["Mods/Oracle/EraPlugins/oracle.era"] = build_plugin(plugin_of(scenario))
    for path in files.values():
        if not path.is_file():
            raise Problem(f"no {path}; build the target EraOracle first")
    first = original.read(START)
    settings = [*settings_of(scenario, side), "preferences " + first[0].preferences]
    # The game's own options are among the preferences, those of ERA have a point in their names.
    settings += ["ini " + line for line in scenario.ini if "." in line.partition("=")[0]]
    modules = "".join(f"{m} {v or default_setting(m)}\n" for m, v in scenario.modules.items())
    draws = {START: draws_of(first[:1])}
    commands = {START: ["draws", "save start.port.gm1", "load start.port.gm1", "dump start.port",
                        "load base.original.gm1", "carry base.wog", "dump start.original"]}
    later = []
    for case in cases:
        name, recorded = slug(case.name), list(during(original.read(case.name)))
        draws[case.name] = draws_of(recorded)
        spy_before, spy_after, usual, cells = recorded_commands(original, case, recorded)
        before = [f"load {name}.before.original.gm1", f"carry {name}.before.wog",
                  *spy_before, *case.port, f"dump {name}.before"]
        after = [f"load {name}.port.gm1", f"dump {name}.port", f"load {name}.after.original.gm1",
                 f"carry {name}.after.wog", *spy_after, f"dump {name}.original"]
        seed = [f"seed {scenario.settings['seed']}"]
        if continuous:
            # A player's next click can depend on the previous one, e.g. a
            # route not stored in a save. Leave the map open until the last
            # move, then read both games' saves in the usual way.
            if case is cases[0]:
                # The original has settled the computer heroes' levels
                # since base.gm1. Start playing from the first move's
                # actual position, after comparing the initial map.
                commands[START].extend(before)
                before = []
            later.extend([f"case read-{name}", *before, *after])
            before, after, seed = ["scripts"], [], []
        commands[case.name] = [
            f"case {case.name}", *before, "answer " + " ".join(case.port_answers or case.answers),
            *usual, *seed, f"draws {name}.draws", *pictures_for(scenario, name), *cells,
            "begin", *(c for c in case.event if not c.startswith("erm ")), "draws", "finish",
            f"save {name}.port.gm1", *after]
    inputs = {name: file_hash(path) for name, path in files.items()}
    fixture = menu_fixture(scenario, side)
    # ERA only reads Data/objects for mods in its active list. Match that
    # list in the port's game directory, including mods added for pictures.
    game = sandbox.CACHE / "game"
    active = set(scenario.mods).union(picture_mods(scenario))
    hidden = sorted(path.relative_to(game) for path in (game / "Mods").glob("*/[Dd]ata/objects")
                    if path.parents[1].name not in active)
    trace = os.environ.get("ERA_ORACLE_TRACE_DIR")
    common = digest(settings, modules, later, draws[START], original.port_input(START), list(inputs.items()),
                    *fixture.items(), *hidden)
    if trace:
        common = digest(common, str(Path(trace).resolve()))
    keys = {name: digest(common, commands[name], draws[name], original.port_input(name) if name != START else None)
            for name in commands if name != START or any(case.name == START for case in scenario.cases)}
    old = [case for case in cases if not side.fresh(case.name, keys[case.name])]
    if look or not old and (START not in keys or side.fresh(START, keys[START])):
        return bool(old) or START in keys and not side.fresh(START, keys[START])

    def prepare(work, cases):
        if continuous and (len(cases) != len(scenario.cases) - 1 or START not in keys or side.fresh(START, keys[START])):
            raise Problem("a continuous replay needs a fresh game from the map start through the last move")
        for name in ["base"] + [f"{slug(case.name)}.{part}" for case in cases for part in ("before", "after")]:
            shutil.copy(original.folder / f"{name}.wog", work)
        (work / "era.cfg").write_text(modules)
        # The end of the original's start is its first turn.
        write_draws(work / "draws.txt", draws[START])
        lines = [] if fields_are_known() else ["fields fields.tsv"]
        lines += commands[START] if START in keys and not side.fresh(START, keys[START]) else ["draws"]
        for case in cases:
            write_draws(work / f"{slug(case.name)}.draws", draws[case.name])
            lines += commands[case.name]
        lines += later
        (work / "commands.txt").write_text("\n".join(lines) + "\n", encoding="cp1251")
        (work / "settings.txt").write_text("\n".join(settings) + "\n", encoding="cp1251")

    def start(work):
        saves = {**menu_files(work, fixture), game_save(scenario, "base.original.gm1"): original.folder / "base.gm1"}
        for case in old:
            for part in ("before", "after"):
                save = f"{slug(case.name)}.{part}.original.gm1"
                saves[game_save(scenario, save)] = original.folder / save
        sandbox.run(work, {**files, **saves, "era.cfg": work / "era.cfg"}, hidden, exe="EraOracle.exe", trace=bool(trace))
        if trace:
            save_activity(trace, inputs, work)
        if any(file_hash(path) != inputs[name] for name, path in chapters.items()):
            raise Problem(f"{scenario.name}: campaign files changed during replay, see {work}")
        if (work / "fields.tsv").exists() and "\ntown\t" in (work / "fields.tsv").read_text():
            (work / "fields.tsv").replace(FIELDS)

    side.play(old, keys, prepare, start)
    for save in side.folder.glob("*.gm1"):
        save.unlink()                   # the dumps have all that is compared


def sides_of(scenario):
    return (Side(scenario.folder / "original", "the original", "base"),
            Side(scenario.folder / ("port" + scenario.part), "the port", "start"))


def chosen(scenario, wanted):
    return [case for case in scenario.cases if case.name != START and wanted.lower() in case.name.lower()]


def play(scenario, wanted, look=False, both=True):
    """Plays what is not recorded yet, or says whether there is anything."""
    original, port = sides_of(scenario)
    cases = chosen(scenario, wanted)
    began = time.time()
    if play_original(scenario, cases, original, look) and look:
        return True
    if not both:
        if not look:
            print(f"     {scenario.name}: played {time.time() - began:.0f} s in the original")
        return False
    middle = time.time()
    if play_port(scenario, [c for c in cases if not original.note(c.name, "stopped")], port, original, look) and look:
        return True
    if not look:
        print(f"     {scenario.name}: played {middle - began:.0f} s in the original, {time.time() - middle:.0f} s in the port")
        known = {slug(case.name) for case in scenario.cases} | {slug(START), original.start, port.start}
        for side in (original, port) if not wanted else ():     # cases that have another name now
            for path in side.folder.glob("*"):
                if path.name.split(".")[0] not in known:
                    shutil.rmtree(path) if path.is_dir() else path.unlink()
    return False


def usual_answers(sections):
    """What the original's lists got as answers: the port takes the same where a case names none."""
    lists = (say[1] for section in sections for say in section.says if say[1][0] == "choose")
    return [f"usual {answer} " + " ".join(re.sub(r"\{~[^}]*\}|\\n", " ", title)[:200].split())
            for _, _, title, _, answer in lists]


FIELDS = WORK / "fields.tsv"        # the names of the bytes of a hero, player and town


def packed_scripts(data):
    """Walk the byte counts. A script need not end in a newline and can itself contain a header."""
    header = re.compile(rb"(?:lib|mod) (\w+) -?\d+ (\d+)\n")
    at = data.index(b"\n") + 1
    while at < len(data):
        entry = header.match(data, at)
        if not entry or entry.end() + int(entry[2]) > len(data):
            raise Problem(f"bad entry at {at} in the package of scripts")
        at = entry.end() + int(entry[2])
        yield entry, data[entry.end():at]


def pack_is_current(pack):
    """The port plays with every script of this checkout, exactly once."""
    unseen = {path.stem for path in (ROOT / "era/scripts").glob("*.luau")}
    old = []
    for entry, source in packed_scripts(pack.read_bytes()):
        name = entry[1].decode()
        if name not in unseen or (ROOT / f"era/scripts/{name}.luau").read_bytes() != source:
            old.append(name)
        unseen.discard(name)
    old += sorted(unseen)
    if old:
        raise Problem(f"{pack} is not of these scripts, so nothing is played; build the port again. "
                      f"Other than in era/scripts: {', '.join(old[:10])}" + f" and {len(old) - 10} more" * (len(old) > 10))


def same_build(program, engine, pack):
    """The three files name the interface between them. Of different builds the port plays on without scripts."""
    for path in (program, engine, pack):
        if not path.is_file():
            raise Problem(f"no {path}; build the target EraOracle first")
    found = {path.name: [int(n) for n in re.findall(pattern, path.read_bytes()[:size])] for path, pattern, size in
             ((program, rb"H3ERA-SCHEMA:(\d+)", None), (engine, rb"H3ERA-SCHEMA:(\d+)", None),
              (pack, rb"^ERA-LUAU-1 (\d+)\n", 64))}
    if len({n for numbers in found.values() for n in numbers}) != 1 or not all(found.values()):
        raise Problem(f"these files are not of one build, build them together: {found}")


def fields_are_known():
    program = WORK / "port/EraOracle.exe"
    return FIELDS.exists() and FIELDS.stat().st_mtime > program.stat().st_mtime


def writers_of(sections):
    """{name of a value: script line of the original that wrote it last}"""
    names = {}
    if FIELDS.exists():
        for line in FIELDS.read_text().splitlines():
            kind, at, name = line.split("\t")
            names.setdefault((kind, int(at)), []).append(name)
    result = {}
    for kind, index, first, size, place in (w for s in sections for w in s.wrote):
        for at in range(first, first + size):
            for name in names.get((kind, at), []):
                result[f"{kind}.{index}.{name}"] = place
    return result


# ----- comparing ------------------------------------------------------------

def read_dump(path):
    text = gzip.decompress(Path(f"{path}.gz").read_bytes()).decode("cp1251", errors="replace")
    return dict(line.split("=", 1) for line in text.splitlines())


def writers(path):
    """Yield (function, bytes) for each run of bytes one function saved."""
    data = gzip.decompress(path.with_name(path.name + ".raw.gz").read_bytes())
    marks = [line.split(" ", 1) for line in
             gzip.decompress(path.with_name(path.name + ".index.gz").read_bytes()).decode().splitlines()]
    starts = [int(at) for at, _ in marks] + [len(data)]
    for i, (_, function) in enumerate(marks):
        yield function, data[starts[i]:starts[i + 1]]


def readable(symbol):
    """?save@hero@@QAEHXZ -> hero::save. A namespace without a name has that of its file, "?%Z:\\..."."""
    names = symbol.lstrip("?").split("@@")[0].split("@")
    return "::".join(name for name in reversed(names) if not name.startswith("?%"))


# Packed positions in what these functions save: the first and, for a list, how
# far apart they are. Only 10 bits of x and y and 4 of the level mean something,
# the rest is whatever was in memory.
POSITIONS = {"type_obscuring_object::save": (7, None), "type_record_move_hero::save": (6, 4),
             "type_record_erase::save": (1, None), "type_record_show_boat::save": (0, 4),
             "type_record_show_hero::save": (0, 4), "type_record_shroud::save": (3, 8),
             "type_monster_quest::save": (0, None),
             "playerData::save": (19, 145)}         # puzzle_guess of each player


# How many bytes behind the kind of a seer's reward mean something (TSeerData in seerhut.h).
REWARD_BYTES = (0, 4, 4, 1, 1, 8, 5, 8, 4, 4, 6)

CARTOGRAPHERS = bytes([0, 1, 0xBF, 0, 0x40, 0])     # their constant masks in game::Save


def map_points(data, at, lists, *, gate_exits=False, university=False):
    """Locate only the type_point lists. Require the complete game::Save layout."""
    points = []
    for _ in range(lists):
        if at + 2 > len(data):
            return []
        count = int.from_bytes(data[at:at + 2], "little")
        end = at + 2 + 4 * count
        if end > len(data):
            return []
        points.extend(range(at + 2, end, 4))
        at = end
    if gate_exits:
        # game.h declares underground_gate_exits as vector<long>. These are
        # indices into underground_gates, with -1 for a gate without a partner.
        if at + 2 > len(data):
            return []
        at += 2 + 4 * int.from_bytes(data[at:at + 2], "little")
    if university:
        # university_pool follows the two gate lists. Four TSecondarySkill
        # values of four bytes each. None of these are coordinates.
        at += 2 + 16 * int.from_bytes(data[at:at + 2], "little")
    return points if at == len(data) else []


def gates(data):
    """Positions after the cartographers, their owners and mapExtra.
    ERA's own saveLiths can end the run of game::Save after the first 16 lists.
    """
    mask = data.find(CARTOGRAPHERS)
    if mask < 40:
        return []
    for side in range(36, 253, 36):
        for levels in (1, 2):
            at = mask + 6 + 3 + 4 + 2 * side * side * levels
            for count in (18, 16):
                found = map_points(data, at, count, gate_exits=count == 18)
                if found:
                    return found
    return []


def normalize_gate_tail(blocks):
    """The compiler may inline some save_vector calls into game::Save. Read
    the three lists after the ERA extension as a unit and leave the named
    runs intact for diagnostics. A missing boundary keeps all the bytes.
    """
    for index, (function, _) in enumerate(blocks):
        if not function.startswith("?saveLiths@Era@@"):
            continue
        first = end = index + 1
        while end < len(blocks) and readable(blocks[end][0]) in ("game::Save", "save_vector"):
            end += 1
        if end == len(blocks) or readable(blocks[end][0]) != "save_object_vector":
            return
        data = bytearray().join(chunk for _, chunk in blocks[first:end])
        for at in map_points(data, 0, 2, gate_exits=True, university=True):
            data[at + 1] &= 0x03
            data[at + 3] &= 0x3F
        offset = 0
        for i in range(first, end):
            function, chunk = blocks[i]
            blocks[i] = function, bytes(data[offset:offset + len(chunk)])
            offset += len(chunk)
        return


def without_noise(function, data, masks=True):
    """The bytes without those that a game never set: the spare bits of packed
    positions, and values that a neighbour says do not count. Without "masks"
    it also leaves out what the pictures of objects cover, because the port
    always opens the archives of all mods."""
    name, data = readable(function), bytearray(data)
    first, step = POSITIONS.get(name, (len(data), None))
    for at in [*range(first, len(data) - 3, step or len(data)), *(gates(data) if name == "game::Save" else ())]:
        data[at + 1] &= 0x03
        data[at + 3] &= 0x3F
    if name == "TSeerHut::save" and len(data) >= 12 and data[0] < len(REWARD_BYTES):
        used = 4 + REWARD_BYTES[data[0]]
        data[used:12] = bytes(12 - used)
    elif name == "game::Save" and data.find(CARTOGRAPHERS) >= 40:
        at = data.find(CARTOGRAPHERS) - 40
        data[at:at + 32] = bytes(32)        # known_places names them
    elif name == "NewfullMap::saveObjectType" and len(data) == 33 and not masks:
        data[2:8] = data[14:20] = bytes(6)  # the picture and its shadow
    elif name == "town::save" and len(data) > 310:
        at = 6 + int.from_bytes(data[4:6], "little")    # behind the name
        if len(data) in (at + 310, at + 320):           # the second has the head of the next town
            data[3] = 0                     # how the armies in the window are grouped
            for level in range(5):          # places of the guild without a spell
                for slot in range(max(0, data[at + 84 + level]), 6):
                    spell = at + 113 + 4 * (6 * level + slot)
                    data[spell:spell + 4] = bytes(4)
            if data[at + 304:at + 308] == b"\xFF" * 4:
                data[at + 308:at + 310] = bytes(2)      # how many of no creature
    return bytes(data)


def known_places(blocks):
    """{GlobalInfoFlags: players} who know what such a place on the map does. No dump has it."""
    for function, data in blocks:
        at = data.find(CARTOGRAPHERS) - 40 if readable(function) == "game::Save" else -1
        if at >= 0:
            return {kind: data[at + kind] for kind in range(32)}
    return {}


def without_script_event(blocks):
    """WoG keeps an event "ZVSE " without a day or a player at the end of the map's own ones."""
    for i, (function, data) in enumerate(blocks[:-1]):
        if readable(function) == "game::saveString" and data[2:] == b"ZVSE ":
            at = max(k for k in range(i) if readable(blocks[k][0]) == "NewfullMap::saveTimedEventList")
            count = int.from_bytes(blocks[at][1], "little") - 1
            return [*blocks[:at], (blocks[at][0], count.to_bytes(4, "little")), *blocks[at + 1:i], *blocks[i + 2:]]
    return blocks


def same_place(original, port, key):
    """Whether a different number of a square means the same to the game."""
    square, _, what = key.rpartition(".")
    kind = original.get(f"{square}.type")
    if what not in ("info", "subtype") or not square.startswith("map.") or kind != port.get(f"{square}.type"):
        return False
    a, b = int(original[key]), int(port.get(key, 0))
    if what == "info" and kind == "16":     # a bank: 5 unused bits, 21 that count, 6 unused
        return not int(original[f"{square}.flags"]) & 0x1000 or not (a ^ b) & 0x3FFFFE0
    # An artifact with guards or a message: 19 unused bits (CustomMapArtifactInfo). When a script of
    # the original places one, they keep what the last pile (5) or scroll (its spell) left (0x71369C).
    if what == "info" and kind == "5":
        return a < 0 and b < 0 and a >> 19 == b >> 19
    # WoG numbers the pictures of upright garrisons as further kinds. The game only
    # asks for 1, the kind that stops magic.
    return what == "subtype" and kind == "33" and a - 2 == b and b == 0


def take_replay(blocks):
    """Split the saved moves from the rest so a changed count cannot hide unrelated byte differences.

    game::save_recorded_events writes the count and one tag per event. Its virtual
    save can involve several writers. Only the script state follows this log.
    """
    header = "?save_recorded_events@game@@"
    end = len(blocks)
    for start in range(end - 1, -1, -1):
        function, data = blocks[start]
        if function.startswith("?saveState@Era@@"):
            end = start
        if function.startswith(header) and len(data) >= 4:
            break
    else:
        return []
    count = int.from_bytes(data[:4], "little")
    events = []
    for i in range(start, end):
        function, data = blocks[i]
        if function.startswith(header):
            tag = data[4:] if i == start else data
            if len(tag) != 1:
                if not count and not tag and i == start:
                    continue
                raise Problem("invalid type in the saved replay")
            events.append(bytearray(tag))
        elif not events:
            raise Problem("saved replay has data before its first event")
        else:
            # type_point leaves six bits in its first word and two in its
            # second unused. Compare every coordinate and every other field.
            events[-1].extend(without_noise(function, data))
    if count != len(events):
        raise Problem(f"saved replay has {len(events)} events, expected {count}")
    del blocks[start:end]
    return events


def describe_move(event):
    """Names and layouts from event_record.h and event_record.cpp."""
    def point(x, yz):
        # The two signed ten-bit axes and the signed four-bit level.
        return f"{(x ^ 512) - 512}/{((yz & 1023) ^ 512) - 512}/{((yz >> 10) ^ 8) - 8}"

    kind = event[0]
    if kind in (1, 2) and len(event) == 15:
        player, hero, facing, x, yz, u, vw = struct.unpack_from("<BiBHHHH", event, 1)
        verb = "moves" if kind == 1 else "teleports"
        return f"player {player} {verb} hero {hero} from {point(x, yz)} to {point(u, vw)} facing {facing}"
    if kind in (3, 4) and len(event) == 8:
        player, site, old, new = struct.unpack_from("<Bibb", event, 1)
        place = "mine" if kind == 3 else "town"
        return f"player {player} changes {place} {site} from owner {old} to {new}"
    if kind in (5, 6):
        width = len(event) - (8 if kind == 5 else 16)
        if width in (1, 4):
            boat = int.from_bytes(event[2:2 + width], "little")
            occupied, now, old, new = struct.unpack_from("<BBhh", event, 2 + width)
            where = ""
            if kind == 6:
                x, yz, u, vw = struct.unpack_from("<HHHH", event, 8 + width)
                where = f" from {point(u, vw)} to {point(x, yz)}"
            verb = "hides" if kind == 5 else "shows"
            return (f"player {event[1]} {verb} boat {boat}{where}, "
                    f"occupied {occupied} to {now}, hero {old} to {new}")
    if kind == 7 and len(event) == 18:
        player, x, yz, obj, info, index = struct.unpack_from("<BHHiIi", event, 1)
        return f"player {player} erases object {obj} at {point(x, yz)}, index {index}, info {info:#x}"
    if (kind == 8 and len(event) == 8) or (kind == 9 and len(event) == 18):
        player, hero, new, old = struct.unpack_from("<Bibb", event, 1)
        garrison = " (garrison)" if old >= 0 and old & 64 else ""
        if garrison:
            old &= ~64
        action = f"hides hero {hero}"
        if kind == 9:
            x, yz, u, vw, now, was = struct.unpack_from("<HHHHBB", event, 8)
            action = f"shows hero {hero} from {point(u, vw)} to {point(x, yz)}, on boat {was} to {now}"
        return f"player {player} {action}, owner {old}{garrison} to {new}"
    if kind == 10 and len(event) == 3:
        return f"player {event[1]} records defeat of player {event[2]}"
    if kind == 11 and len(event) >= 4:
        count = struct.unpack_from("<H", event, 2)[0]
        if len(event) == 4 + 8 * count:
            first = ""
            if count:
                x, yz, old, new = struct.unpack_from("<HHHH", event, 4)
                first = f", first at {point(x, yz)} from {old:#x} to {new:#x}"
            return f"player {event[1]} changes visibility on {count} squares{first}"
    names = {3: "claim mine", 4: "claim town", 5: "hide boat", 6: "show boat", 8: "hide hero",
             9: "show hero", 10: "defeat", 11: "visibility"}
    return f"{names.get(kind, f'type {kind}')}, {len(event) - 1} bytes"


def replay_differences(a, b):
    if len(a) != len(b):
        yield "replay.count", f"recorded events: original {len(a)}, port {len(b)}"
    for i, (left, right) in enumerate(itertools.zip_longest(a, b), 1):
        if left == right:
            continue
        x = describe_move(left) if left is not None else "none"
        y = describe_move(right) if right is not None else "none"
        if x == y and len(left) != len(right):
            x, y = f"{x}, {len(left)} bytes", f"{y}, {len(right)} bytes"
        elif x == y:
            at = next(j for j, (u, v) in enumerate(zip(left, right)) if u != v)
            x, y = f"{x}, byte {at} = {left[at]}", f"{y}, byte {at} = {right[at]}"
        yield f"replay.{i}", f"recorded event {i}: original {x}, port {y}"


def check_seats(initial, final, seats, active):
    """Two single-player runs could agree without testing any handovers."""
    humans = [i for i in range(8) if initial.get(f"player.{i}.human") == "1"]
    if humans != list(range(seats)):
        yield "hotseat", f"expected local players 0 through {seats - 1}, got {humans}"
    if active is not None and final.get("currentPlayer") != str(active):
        yield "currentPlayer", f"expected player {active} to have the turn, got {final.get('currentPlayer')}"


def check_expected(expected, original, port):
    """Detect no-op fixtures even when both games take the same wrong route."""
    for key, value in expected.items():
        for game, state in (("original", original), ("port", port)):
            if state.get(key) != value:
                yield key, f"expected {key} = {value} in the {game}, found {state.get(key, 'nothing')}"


def compare_menu_dialogs(original, port):
    """Compare prompts and answers separately from those of the running game."""
    for i, (left, right) in enumerate(itertools.zip_longest(original.menu_dialogs, port.menu_dialogs), 1):
        if left != right:
            yield f"menu dialog {i}: original {show_say(left)}, port {show_say(right)}"


def answer_counts(sections, answers):
    """The two observers consume one answer per list or question. OK messages take none."""
    def asks(say):
        return say[0] in ("choose", "checks") or (say[0] == "dialog" and say[1] in ("2", "3", "7", "10"))

    menu = sum(asks(say) for section in sections for say in section.menu_dialogs)
    asked = menu + sum(asks(say) for section in sections for _, say in section.says)
    used = min(asked, len(answers))
    return {"given": len(answers), "menu": menu, "used": used, "unused": len(answers) - used,
            "defaults": asked - used}


def check_says(expected, sections):
    """An empty equipment slot can accept a click in both games without showing anything."""
    for prefix, count in expected.items():
        found = sum(1 for section in sections for _, say in section.says if say[:len(prefix)] == prefix)
        if found != count:
            yield f"opened {found} of kind {' '.join(prefix)}, expected {count}"


# Both sides of both meetings read Orrin's count, even when he is absent.
MEETING_BALLISTAS = {
    "the machine labels outlast two different meetings": ("37", "37"),
    "Shift sends one Ballista to the next meeting": ("37", "36"),
}


# Whether the attacker equipped the book and what rank of Wisdom he has.
BANK_VICTORIES = {
    "reclaim the stockpile": (False, 0),
    "learn the spells": (True, 0),
    "learn the spells with Wisdom": (True, 1),
}


def check_bank_spells(initial, final, equipped, wisdom):
    # HE* targets the selected hero, who can differ between maps. Identify
    # the army given to that hero by the test and require newly learned spells.
    heroes = [key[:-len("army.0")] for key, value in initial.items()
              if key.startswith("hero.") and key.endswith(".army.0") and value == "13 x 300"]
    if len(heroes) != 1:
        yield "bank", f"expected one attacker with 300 Archangels, found {len(heroes)}"
        return
    book = heroes[0] + "worn.17"
    if not initial.get(book, "").startswith("0/" if equipped else "-1/"):
        yield book, "the attacker's spellbook was in the wrong slot before entering the bank"
    skill = heroes[0] + "skill.7"
    if initial.get(skill) != str(wisdom):
        yield skill, f"expected Wisdom rank {wisdom} before entering the bank"
    # With ReMagic, Magic Arrow, Ice Bolt and Lightning Bolt are levels 1, 2 and 3.
    for spell, level in ((15, 1), (16, 2), (17, 3)):
        learned = equipped and level <= 2 + wisdom
        for kind in ("spell", "castable"):
            field = heroes[0] + f"{kind}.{spell}"
            if initial.get(field) != "0" or final.get(field) != str(int(learned)):
                yield field, f"expected the bank to change 0 to {int(learned)}"


def saved_rules(blocks):
    """The full trailer written by Era::saveState, including fields without an ERM counterpart."""
    data = b"".join(chunk for symbol, chunk in blocks if symbol.startswith("?saveState@Era@@"))
    if not data:
        return {}
    if len(data) < 12:
        raise Problem("truncated ERA save header")
    magic, version, count = struct.unpack_from("<4sII", data)
    if magic != b"ERAL" or version != 1 or count > 524288 or len(data) != 12 + count * 8:
        raise Problem("invalid ERA save header")
    result = {}
    fields = state_fields()
    previous = 0
    for key, value in struct.iter_unpack("<Ii", data[12:]):
        field, index = divmod(key, 1 << 24)
        if key <= previous or not value or not 1 <= field < len(fields):
            raise Problem(f"invalid ERA save entry {key:#x} = {value}")
        result[f"saved.{fields[field - 1]}.{index}"] = str(value)
        previous = key
    return result


def initial_fields(original, port, rules):
    """The port writes start.port before carry() registers the watched ERM fields.

    Use the values of the actual port save. The sparse trailer stores only
    nonzero values. A week that has not been rolled has a separate sentinel
    in the original, handled by the existing week check below.
    """
    names = state_fields()
    for key in original:
        if not key.startswith("state.") or key in port:
            continue
        match = re.fullmatch(r"state\.(\d+)\.value\.(\d+)", key)
        if not match or not 1 <= int(match[1]) < len(names):
            raise Problem(f"unknown initial state field {key}")
        field = names[int(match[1]) - 1]
        stored = f"saved.{field}.{match[2]}"
        if field != "WeekSchedule" or stored in rules:
            port[key] = rules.get(stored, "0")


def compare_state(folder, name, before, masks=True, *, seats=0, active=None, outcomes=False,
                  site_file=None, captured=False, bank_spells=None, expected=None):
    original, port = (read_dump(folder / f"{name}.{who}.txt") for who in ("original", "port"))
    old = read_dump(folder / f"{name}.before.txt") if before else {}
    left, right = (without_script_event(list(writers(folder / f"{name}.{who}"))) for who in ("original", "port"))
    rules = saved_rules(right) if outcomes or site_file or not before else {}
    if not before:
        initial_fields(original, port, rules)
    differences, looks = [], Counter()
    if seats:
        # The comparison below already catches any disagreement between
        # games. Check the original against the case's pre- and postconditions.
        differences.extend(check_seats(old if before else original, original, seats, active))
    if expected:
        differences.extend(check_expected(expected, original, port))
    if bank_spells is not None:
        differences.extend(check_bank_spells(old, original, *bank_spells))
    week = f"state.{state_field('WeekSchedule')}."
    for key in list(original) + [k for k in port if k not in original]:
        a, b = original.get(key, "nothing"), port.get(key, "nothing")
        if a != b and key.endswith(".subtype") and key.startswith("map.") and "0" == original.get(
                key.removesuffix("subtype") + "type") == port.get(key.removesuffix("subtype") + "type"):
            looks["NewfullMap::saveMapLayer"] += 4      # a square without an object
        elif a != b and key.endswith(".animated"):
            looks["NewfullMap::saveMapLayer"] += 1
        elif a != b and key.endswith(".portalCount") and original[key.removesuffix("Count")] == "-1":
            looks["town::save"] += 4        # without a creature the number is whatever was in memory
        elif a != b and re.fullmatch(r"bank\.\d+\.creature", key) and original.get(f"{key}s") == port.get(f"{key}s") == "0":
            looks["type_creature_bank::save"] += 4      # no creatures as a reward: their kind means nothing
        elif a != b and same_place(original, port, key):
            looks["NewfullMap::saveMapLayer"] += 4
        elif b == "nothing" and a in ("0", "-1") and not before and key.startswith(week):
            pass                            # the port has no record of the weeks before the first one is drawn
        elif a != b:
            was = f" (was {old.get(key, 'nothing')})" if before else ""
            differences.append((key, f"{key}{was}: original {a}, port {b}"))
    changed = sum(1 for k, v in original.items() if before and old.get(k) != v)
    # Bytes that no named field explains.
    normalize_gate_tail(left)
    normalize_gate_tail(right)
    old_moves, moves = take_replay(left), take_replay(right)
    differences.extend(replay_differences(old_moves, moves))
    known, other = known_places(left), known_places(right)
    # Only inflate a second save when either game reports a change of owner.
    if site_file and (captured or any(k.startswith(("saved.SiteReplay.", "saved.SiteOwner.")) for k in rules)):
        try:
            differences.extend(site_replay.differences(site_file, len(old_moves), right, rules, port))
        except (OSError, ValueError) as exc:
            raise Problem(f"{site_file}: cannot compare site ownership: {exc}") from exc
    if outcomes:
        # Keep port-only state separate from the comparison with the original.
        port.update(rules)
        port.update((f"known.{kind}", str(players)) for kind, players in other.items())
        port.update((f"replay.{i}", event.hex()) for i, event in enumerate(moves, 1))
    for a, b in sorted({(known[k], other.get(k)) for k in known if known[k] != other.get(k)}):
        kinds = " ".join(str(k) for k in known if (known[k], other.get(k)) == (a, b))
        differences.append((f"known.{kinds}", f"known.{kinds}: original {a}, port {b}"))
    unnamed = Counter()
    if [f for f, _ in left] != [f for f, _ in right]:
        a, b = (Counter(f for f, _ in side if "@Era@@" not in f) for side in (left, right))
        for function in a.keys() | b.keys():
            if a[function] != b[function]:
                unnamed[f"{readable(function)} ({a[function]} records in the original, {b[function]} in the port)"] = 0
    else:
        for (function, a), (_, b) in zip(left, right):
            if a == b:
                continue
            a, b = without_noise(function, a, masks), without_noise(function, b, masks)
            if a != b and not function.startswith(UNNAMED_NOISE) and "@Era@@" not in function:
                unnamed[readable(function)] += (sum(x != y for x, y in zip(a, b)) + abs(len(a) - len(b)))
        for function, count in looks.items():
            if unnamed[function] <= count:
                del unnamed[function]
    return differences, unnamed, changed, port


# The original's installation has no HD mod, whose pictures a few windows of the
# Game Enhancement Mod use. The game says so and goes on.
MISSING_PICTURE = re.compile(r'could not find the "bitmap8" resource "HD_')


def drawn_later(original, port):
    """What a box of the port says more, if a plugin of the original writes the same into its box
    after the harness has read it: the four values above the text of an artifact (0x10006890 of the
    Game Enhancement Mod, on 0x4F6C00), and the words below a picture whose kind is the address of a
    name (0x10004D90 of "wog native dialogs.era")."""
    if not original or not port or original[0] != "dialog" or port[0] != "dialog":
        return None
    left, right, more = list(original), list(port), []
    values = re.match(r"((?:\{~>pskil21:0:\d\}-?\d+ ?){4})(?:\\n)+", right[2])
    if values and not left[2].startswith(values[1]):
        more.append(values[1].strip())
        left[2], right[2] = re.sub(r"^(\\n)+", "", left[2]), right[2][values.end():]
    pointer = re.fullmatch(r"\d{6,}:(\d+:\S+\.def:)\s*", left[3])
    words = re.fullmatch(r"\d+:(\d+:\S+\.def:)(.*)", right[3])
    if pointer and words and pointer[1] == words[1]:
        more.append(words[2].strip())
        left[3] = right[3]
    return " | ".join(more) if more and left == right else None


def event_order(sections):
    """Where each dialog, battle action and computer turn ended among the recorded draws."""
    draws, counts = 0, Counter()
    for section in sections:
        for kind, before in section.events:
            counts[kind] += 1
            yield f"{kind} {counts[kind]}", draws + before
        draws += len(section.draws)
    yield "end", draws


def timing_differences(original, port):
    """Diagnostic only. A cosmetic draw can shift every count after it."""
    pairs = itertools.zip_longest(event_order(original), event_order(port), fillvalue=("", ""))
    for number, (a, b) in enumerate(pairs, 1):
        if a != b:
            yield number, a[0], b[0], a[1], b[1]


def compare_says(original, port):
    """[(text, where it was shown in the original, where in the port)], the
    windows of plugins and what the port shows there, what the original draws
    into a box too late to be recorded, and the number of texts"""
    a, b = ([say for section in sections for say in section.says] for sections in (original, port))
    a = [(place, say) for place, say in a if say[0] != "messagebox" or not MISSING_PICTURE.search(say[-1])]
    # ERM error dialogs are visible and take an answer, just like other questions.
    differences, windows, late = [], [], []
    matcher = difflib.SequenceMatcher(None, [say for _, say in a], [say for _, say in b], autojunk=False)
    for kind, i, j, k, l in matcher.get_opcodes():
        if kind == "equal":
            continue
        for n in range(max(j - i, l - k)):
            place, left = a[i + n] if i + n < j else ("", None)
            chain, right = b[k + n] if k + n < l else ("", None)
            if left and right and left[0] == "window" and left[1] in (PLUGIN_WINDOW, right[1]):
                if not any(texts_of(left)):
                    windows.append((place, show_say(right)))
                elif parts := compare_windows(left, right):
                    differences.append((f"window {i + n + 1}, {left[1]}, in the port {show_say(right[:2])}:{parts}",
                                        place, ""))
                continue
            if more := drawn_later(left, right):
                late.append(more)
                continue
            differences.append((f"dialog {i + n + 1 if left else 'extra'}:\n      original {show_say(left)}"
                                f"\n      port     {show_say(right)}", place, "" if left and right else chain))
    return differences, windows, late, len(a)


def compare_computers(case, original, port):
    """Both games have to complete the computer turns, even when both skip the same player."""
    def players(sections):
        return [s.computers for s in sections if s.command == "computers"]

    # Interactive sessions can supply the event directly, with no case file.
    expected = case.computers or [[] for event in case.event if event == "computers"]
    a, b = players(original), players(port)
    if len(a) != len(expected) or len(b) != len(expected):
        yield f"expected {len(expected)} computers commands, original ran {len(a)}, port ran {len(b)}"
        return
    for i, (seats, left, right) in enumerate(zip(expected, a, b), 1):
        if not left or left != right or (seats and left != seats):
            need = str(seats) if seats else "at least one computer"
            yield f"computers command {i}: expected {need}, original played {left}, port played {right}"


def compare_seeds(original, port, replay_inputs=()):
    """Resetting after even one roll restarts the stream. During playback
    the port borrows the results, so equal draws cannot prove equal resets."""
    def fidget(draw):
        # The two clock-driven calls in CycleCombatScreen advance a frame
        # and choose when to fidget next. Only the direct caller qualifies.
        # Keep every draw in timing.tsv, including these. Other calls from
        # battle, even those with the same bounds, still count at a reset.
        caller = draw.caller.partition("<")[0]
        return draw.low == 0 and caller in (
            "004961f2", "0049624b", "?CycleCombatScreen@combatManager@@QAEXXZ")

    def resets(sections):
        for index, section in enumerate(sections):
            previous = idle = 0
            draws = iter(section.draws)
            # Collapse repeated writes at the same raw position only. A
            # reset between even two fidgets is still a separate reset.
            for (n, seed), _ in itertools.groupby(section.seeds):
                idle += sum(fidget(d) for d in itertools.islice(draws, n - previous))
                previous = n
                yield index, section.command, n - idle, seed

    def describe(record):
        if record is None:
            return "none"
        index, command, n, seed = record
        return f"{seed} in command {index+1} ({command}) after {n} draws excluding idle frames"

    if replay_inputs:
        # record.move validates view, pointer, action and picture in that order.
        # The port queues the player's clicks between pointer and action. Require
        # exactly those extra commands and no game activity while queuing them.
        controls = [Section(text) for text in replay_inputs]
        if port[2:2 + len(controls)] != controls:
            return ["the replay did not queue the recorded controls without side effects"]
        original = [*original[:2], *controls, *original[2:]]
    a, b = resets(original), resets(port)
    for i, (left, right) in enumerate(itertools.zip_longest(a, b)):
        if left != right:
            return [f"seed {i+1}: original {describe(left)}, port {describe(right)}"]
    return []


def compare_tables(original, port):
    """[(name, what differs)] of the tables that "tables" writes down (tables.h)."""
    # Names of files are the same in any case.
    a, b = ({name: value.lower() if name.endswith((".sprite", ".sample")) else value
             for s in sections for name, value in s.tables.items()} for sections in (original, port))

    def unread(name):
        """The game reads the bonuses of a specialty only for some kinds
        (hero::applyCreatureStatBonuses), its creatures only for an upgrade,
        and only the first 256 rumours. Help uses the middle specialty text."""
        if re.match(r"text\.RandomTavernText\.(\d+)$", name) and int(name.rsplit(".", 1)[1]) >= 256:
            return True
        kind = re.match(r"specialty\.(\d+)\.(attack|defense|damage|from|to)$", name)
        used = {"from": "6", "to": "6"}.get(kind[2], "47") if kind else ""
        return kind and not any(side.get(f"specialty.{kind[1]}.kind", "?") in [*used, "?"] for side in (a, b))

    return [(name, f"{name}: original {a.get(name, 'none')}, port {b.get(name, 'none')}")
            for name in OrderedDict.fromkeys([*a, *b]) if a.get(name) != b.get(name) and not unread(name)]


def without(pattern, battle, start):
    """The lines without what the pattern finds from line "start" on, and without
    those in which nothing else of a stack changes."""
    result, last = [], {}
    for i, line in enumerate(battle):
        plain = tuple(re.sub(pattern, "", part) for part in line)
        if not line[0].startswith("stack") or last.get(line[0]) != plain:
            result.append(plain if i >= start else line)
        last[line[0]] = plain
    return result


def actions_of(battle):
    return [i for i, line in enumerate(battle) if line[0] == "action"]


def without_leftovers(battle):
    """What the last blow of a battle still changes in the wounds of dead troops means nothing."""
    return without(r"(?<= count=0) lost=\d+", battle, actions_of(battle)[-1]) if actions_of(battle) else battle


def compare_battles(original, port):
    """Actions and stacks in turn. All differences up to the first action, then
    the first one, as others follow from it. Also where they part, counted in
    lines of battle, and the number of actions."""
    a, b = ([tuple(r) for section in sections for r in section.battle] for sections in (original, port))
    a, b = without_leftovers(a), without_leftovers(b)
    actions = actions_of(a)
    before = [OrderedDict(itertools.takewhile(lambda r: r[0] != "action", side)) for side in (a, b)]
    found, obstacles = [], OrderedDict()
    for key in OrderedDict.fromkeys([*before[0], *before[1]]):
        left, right = (side.get(key) for side in before)
        if left == right:
            continue
        text = compare_stacks(key, left, right)
        if key.startswith("obstacle "):     # what makes a row of them differ is one difference
            obstacles.setdefault(text.partition(": ")[2] if left and right else
                                 "only in the " + ("original" if left else "port"), []).append(key.split()[1])
        else:
            found.append(f"battle, before the first action: {text}")
    found += [f"battle, before the first action: obstacles {', '.join(numbers)}: {text}"
              for text, numbers in obstacles.items()]
    if found:
        return found, actions[0] if actions else 0, len(actions)
    for i, (left, right) in enumerate(itertools.zip_longest(a, b, fillvalue=("nothing", ""))):
        if left == right:
            continue
        if left[0] == right[0] and left[0].startswith(("stack", "obstacle ")):
            text = compare_stacks(left[0], left[1], right[1])
        else:
            text = f"original {' '.join(left)}, port {' '.join(right)}"
        return [f"battle, after {bisect.bisect_left(actions, i)} of {len(actions)} actions: {text}"], i, len(actions)
    return [], None, len(actions)


def compare_logs(original, port, until):
    """[(what differs, script line)] of the lines below a battle or the map and of the hints
    under the pointer, up to where the battles part."""
    a, b = ([entry for section in sections for entry in section.log if until is None or entry[3] <= until]
            for sections in (original, port))
    result = []
    for tag, i, j, k, m in difflib.SequenceMatcher(None, [e[:2] for e in a], [e[:2] for e in b], False).get_opcodes():
        if tag != "equal":
            texts = [", ".join(f"{kind} \"{text}\"" for kind, text, _, _ in side) or "none" for side in (a[i:j], b[k:m])]
            result.append((f"line of text: original {texts[0][:400]}, port {texts[1][:400]}",
                           next((place for _, _, place, _ in a[i:j] if place), "")))
    return result


def compare_stacks(key, original, port):
    if original is None or port is None:
        return f"{key}: original {original or 'none'}, port {port or 'none'}"
    fields = [[part.partition("=") for part in side.split(" ")] for side in (original, port)]
    return f"{key} {original.split(' ')[0]}: " + ", ".join(
        f"{p[0]} original {p[2] or 'none'}, port {q[2] or 'none'}" for p, q in zip(*fields) if p != q)


def show_say(say):
    if not say:
        return "none"
    return shorten([part if isinstance(part, str) else shorten(part, 5) for part in say], len(say))


class Scripts:
    """Which trigger a line of a script belongs to, by the ledger's keys."""
    def __init__(self, reference):
        self.copies = {}        # name -> {mod: (script, triggers)}, as mods replace each other's scripts
        self.mods = []
        for mod, script, text in parity.sources(reference):
            name = script.lower()
            if name.startswith("maps/resources/"):
                # The game records Chapter\1\HC1.erm without the mount
                # points. Every scenario of a chapter reuses the filename.
                name = name.removeprefix("maps/resources/").replace("/data/s/", "/")
            else:
                name = name.rsplit("/", 1)[-1]
            copies = self.copies.setdefault(name, {})
            if mod in copies:
                raise Problem(f"ambiguous recording name {name} in {mod}: {copies[mod][0]} and {script}")
            copies[mod] = (script, list(parity.triggers(text)), text.split("\n"))

    def copy(self, place):
        """The mod whose copy of the script is in use, that copy and the line."""
        name, _, line = place.split("<")[0].rpartition(":")
        name = name.replace("\\", "/").lower()
        copies = self.copies.get(name) or self.copies.get(name.rsplit("/", 1)[-1], {})
        mod = next((m for m in reversed(self.mods) if m in copies), None)
        return mod, copies.get(mod), int(line) if mod else 0

    def at(self, place):
        mod, copy, line = self.copy(place)
        if mod is None:
            return None
        script, found, _ = copy
        line, trigger = found[bisect.bisect_right([n for n, _ in found], line) - 1]
        return mod, script, line, trigger

    def foreign(self, place):
        """Whether the line has no command in the copy that should be in use,
        so that the original ran the copy of another mod."""
        mod, copy, line = self.copy(place)
        return mod is not None and not (
            line <= len(copy[2]) and re.search(r"![!#]", copy[2][line - 1]))

    def describe(self, place):
        key = self.at(place)
        return f"{place} in {key[3]}" if key else place


def describe_draw(where, scripts, names):
    if where.startswith("@"):
        return names.at(int(where[1:], 16) - 0x400000)
    if where.startswith("?") and "<" in where or "@@" in where:
        chain = [readable(f) for f in where.split("<") 
                 if not f.startswith(("?drawNumber@Era", "?dispatch@Era", "??$emit"))]
        return " in ".join(OrderedDict.fromkeys(chain[:3]))
    script, *_ = re.findall(r"^[^<]*\.er[mt]:\d+", where) or [""]
    plugins = re.findall(r"([^<]+)\.(?:dll|era)\+([0-9a-f]+)(?:<|$)", where)
    # Between a script and its draw there is only era.dll, which runs the scripts.
    parts = [f"{names.at(int(at, 16), module)} of {module}" for module, at in plugins if not (script and module == "era")]
    return " in ".join([scripts.describe(script)] * bool(script) + parts) or where


class Names:
    """Functions of h3era.exe and the plugins by the maps the project ships,
    one for each file and all in one folder, if there."""
    def __init__(self, path):
        self.folder = Path(path).parent if path else None
        self.files = {}

    def rows(self, module):
        if module not in self.files:
            rows = self.files[module] = []
            path = next((p for p in (self.folder.iterdir() if self.folder else ())
                         if p.name.lower() == module.lower() + ".dbgmap"), None)
            data = path.read_bytes() if path else bytes(4)
            count, at = *struct.unpack_from("<I", data), 4
            for _ in range(count):
                address, size = struct.unpack_from("<2I", data, at)
                rows.append((address, data[at + 8:at + 8 + size].decode("cp1251")))
                at += 8 + size
            rows.sort()
        return self.files[module]

    def at(self, address, module="h3era"):
        rows = self.rows(module)
        i = bisect.bisect_right(rows, (address, "\x7f")) - 1
        name = readable(rows[i][1]) if i >= 0 else module
        if module == "h3era":
            address += 0x400000
        return f"{'the code of WoG' if name == 'wog_start' else name} at {address:x}"


def script_variables(path):
    """v1..10000, flags 1..1000 and w1..200 per hero, in original/oracle.c variables()."""
    data = path.read_bytes()
    if len(data) != 41000 + 4 * 156 * 200:
        raise Problem(f"{path} has a wrong size")
    return data


def spy_orders(path, heroes):
    if heroes:
        data = script_variables(path)
        for hero in heroes:
            # 20 wog - espionage.erm: w50, w51, w55..59. The date means
            # departure while travelling and the last day of orders on duty.
            values = struct.unpack_from("<ii12x5i", data, 41000 + 4 * (200 * hero + 49))
            yield f"spy {hero} " + " ".join(map(str, values))


def changed_variables(folder, name):
    """List every changed variable, including ones whose effects we compare."""
    before, after = (script_variables(folder / f"{name}.{when}.erm") for when in ("before", "after"))
    names = [f"v{i + 1}" for i in range(10000) if before[i * 4:i * 4 + 4] != after[i * 4:i * 4 + 4]]
    names += [f"flag {i + 1}" for i in range(1000) if before[40000 + i] != after[40000 + i]]
    names += [f"w{i % 200 + 1} of hero {i // 200}" for i in range(156 * 200)
              if before[41000 + i * 4:41004 + i * 4] != after[41000 + i * 4:41004 + i * 4]]
    return names


# ----- report ---------------------------------------------------------------

def overwritten_ban(text):
    """WoG common.cpp:3667 has 27 entries beyond Complete's 144 bans.

    A single difference can report several places with the same player
    mask. Never accept a whole group when only some of it overlaps.
    """
    if flags := re.fullmatch(r"known\.([0-9]+(?: [0-9]+)*): original 1, port 0", text):
        return all(int(n) < 27 for n in flags[1].split())
    if item := re.fullmatch(r"artifact\.([0-9]+)\.disabled: original 0, port 1", text):
        return 144 <= int(item[1]) < 171
    return False


class Accepted:
    """The differences that no player notices, by era/parity/accepted.tsv. Its
    last column names those that the harness sees, as "file / case: difference"
    with "*" for any text and " || " between several."""
    def __init__(self):
        self.patterns, self.seen = [], {}
        lines = (ROOT / "era/parity/accepted.tsv").read_text(encoding="utf-8").splitlines()
        if lines[0].split("\t") != ["rule", "original", "port", "note", "seen in"]:
            raise Problem("era/parity/accepted.tsv has other columns than rule, original, port, note, seen in")
        for number, line in enumerate(lines[1:], 2):
            rule, *cells = line.split("\t")
            if len(cells) not in (3, 4):
                raise Problem(f"era/parity/accepted.tsv:{number}: {len(cells) + 1} columns instead of 5")
            for pattern in filter(None, cells[3].split(" || ") if len(cells) == 4 else ()):
                if ": " not in pattern:
                    raise Problem(f'era/parity/accepted.tsv:{number}: "{pattern}" is not "file / case: difference"')
                self.patterns.append((rule, re.compile(".*".join(map(re.escape, pattern.split("*"))), re.S)))
                self.seen[rule] = OrderedDict()

    def rule_of(self, title, text):
        for rule, pattern in self.patterns:
            if pattern.fullmatch(f"{title}: {text}"):
                if rule == "common.cpp:3667 (ArtDisabledSet)" and not overwritten_ban(text):
                    continue
                self.seen[rule][title] = None
                return rule
        return None


class Ledger:
    """The rows of era/parity, by (mod, script, line, trigger)."""
    def __init__(self):
        self.accepted = Accepted()
        self.timing = {}
        self.evidence = {}
        self.outcomes = None
        self.status, self.words, self.places = {}, {}, {}
        for mod, name in parity.LEDGERS.items():
            for (script, line, trigger), row in parity.load(ROOT / f"era/parity/{name}.tsv").items():
                key = mod, script, line, trigger
                self.status[key] = row["status"]
                self.words[key] = set(re.findall(r"\w+", row["port"]))
        for module, scripts in script_links().items():
            for script in scripts:
                self.places.setdefault(module.replace("Era::", ""), set()).add(script.replace("\\", "/").lower())

    def of_port(self, chain, ran):
        """The triggers that a place in the port may stand for, those that ran
        in the original first: by the script or function the rows name."""
        modules = re.findall(r"(\w+)\.luau", chain)
        functions = re.findall(r"\?(\w+)@(?:\w+@)*Era@@", chain)
        for word in OrderedDict.fromkeys([*modules, *functions]):
            if word in ("drawNumber", "dispatch", "roll16"):
                continue
            rows = [k for k, words in self.words.items() if word in words]
            rows = rows or [k for k in self.status if k[1].lower() in self.places.get(word, ()) and k in ran]
            if rows:
                return [k for k in rows if k in ran] or rows
        return []


@dataclass
class Difference:
    text: str
    keys: list = field(default_factory=list)    # the triggers it may belong to
    sure: bool = False                          # the original's trigger is known
    kind: str = ""                              # of a draw: "missing" or "extra", or "failed" for a script
    group: str = ""                             # of a value that no script wrote: those shown together


NOT_PLAYED = "not compared: "       # how the difference of a case begins that a game did not finish


def result_of(left):
    if any(d.text.startswith(NOT_PLAYED) for d in left):
        return "unplayed"
    return "differ" if left else "agree"


def case_results(results, ledger):
    """Keep process and menu failures separate from completed and unplayed cases."""
    cases, checks = {}, {}
    for title, (triggers, left) in sorted(results.items()):
        status = result_of(left)
        row = {"result": status}
        if errors := [d.text for d in left if d.kind == "failed"]:
            row["errors"] = errors
        if left:
            row["first"] = left[0].text
        if status == "unplayed" or title in ledger.evidence:
            if status != "unplayed":
                row.update(ledger.evidence[title], triggers=len(triggers))
            cases[title] = row
        else:
            checks[title] = row
    return {"cases": cases, "other_checks": checks}


def outcome(results, ledger):
    """How many cases agree and differ, and how many of them no result has: a
    case that was not played to its end counts for neither."""
    report = case_results(results, ledger)
    cases = report["cases"]
    counts = Counter(row["result"] for row in cases.values())
    failures = len(report["other_checks"])
    return (f"{counts['agree']} cases agree, {counts['differ']} differ, {counts['unplayed']} were not played, "
            f"{len(cases)} in all" + (f", {failures} other checks failed" if failures else ""))


def of_trigger(text, key):
    return Difference(text, [key] if key else [], bool(key))


def summed_up(differences, limit):
    """Values that no script of the original wrote are shown once or twice for each kind;
    after battles that took different ways they only follow from that."""
    shown, groups, result = 2 if limit < sys.maxsize else limit, OrderedDict(), []
    for difference in differences:
        if difference.group:
            groups.setdefault(difference.group, []).append(difference.text)
    for difference in differences:
        texts = groups.pop(difference.group, ())
        if not difference.group:
            result.append(difference)
        elif texts and difference.group == AFTER_BATTLE:
            result.append(Difference(f"after the battle {len(texts)} values differ too: {'; '.join(texts[:2 * shown])}"
                                     + ("; ..." if len(texts) > 2 * shown else "")))
        elif texts:
            result += [Difference(t) for t in texts[:shown]]
            if len(texts) > shown:
                result.append(Difference(f"and {len(texts) - shown} more of {difference.group}"))
    return result


def report(scenario, name, differences, counts, known, rows, limit):
    """Prints them and returns those that neither "known" nor a row of
    era/parity/accepted.tsv accepts."""
    accepted, unnoticed, open_ = Counter(), Counter(), []
    for difference in differences:
        if difference.kind == "failed":
            open_.append(difference)
            continue
        reason = next((k for k in known
                       if fnmatch.fnmatchcase(difference.text, "*" + k.split(" -- ")[0].strip() + "*")), None)
        rule = None if reason else rows.rule_of(f"{scenario.name} / {name}", difference.text)
        if reason:
            accepted[reason] += 1
        elif rule:
            unnoticed[rule] += 1
        else:
            open_.append(difference)
    open_ = summed_up(open_, limit)
    open_ += [Difference(f"no longer different, remove it: known {k}") for k in known if not accepted[k]]
    print(f"{'FAIL' if open_ else 'ok  '} {scenario.name} / {name}: {counts}")
    for reason, count in accepted.items():
        print(f"    known ({count}): {reason}")
    for rule, count in unnoticed.items():
        print(f"    accepted ({count}): {rule}")
    for difference in open_[:limit]:
        print(f"    {difference.text}")
    if len(open_) > limit:
        print(f"    and {len(open_) - limit} more")
    return open_, accepted, unnoticed


def draw_differences(sections, until, scripts, names, ledger, ran):
    """The rules' draws one by one; for a function of the game the first fault,
    as those after it mostly follow from it. The same goes for all draws after
    the battles took different ways."""
    found, times, ranges, later = OrderedDict(), Counter(), {}, 0
    for kind, (low, high, where, queue), when in (f for s in sections for f in s.faults):
        if until is not None and when > until:
            later += 1
            continue
        rule = queue in ("rules", "WoG") or queue.endswith((".erm", ".ert", ".dll", ".era"))
        place = describe_draw(where, scripts, names)
        key = (kind, place) if rule else queue
        times[key] += 1
        ranges.setdefault(key, OrderedDict())[f"{low}..{high}"] = None
        if key not in found:
            found[key] = of_trigger(place, scripts.at(where)) if kind == "missing" else Difference(
                place, ledger.of_port(where, ran) if queue == "rules" else [])
            found[key].kind = kind
    for key, difference in found.items():
        rule, drawn = isinstance(key, tuple), list(ranges[key])
        difference.text = ("draw " + ", ".join(drawn[:4 if rule else 1]) + (", ..." if rule and len(drawn) > 4 else "")
                           + (" of the original is missing in the port: " if difference.kind == "missing"
                              else " of the port is not in the original: ") + difference.text)
        if times[key] > 1:
            difference.text += f" ({times[key]} times)" if rule else f", then {times[key] - 1} more in {key}"
    # Some rules get a handful of numbers before they decide anything. The original
    # rolls each where it needs it, so nothing can be fed and what follows is not equal.
    # Where no draw of the original is left over, it needed none of them.
    ahead = OrderedDict((key, d) for key, d in found.items() if d.kind == "extra" and "Era::roll16 in " in d.text)
    note = ""
    if ahead and not later and not any(d.kind == "missing" for d in found.values()):
        note = f"the port rolls {sum(times.pop(k) for k in ahead)} numbers ahead; it misses no draw of the original"
        for key in ahead:
            del found[key]
    elif ahead:
        for key in ahead:
            del found[key]
        users = OrderedDict.fromkeys(d.text.split("Era::roll16 in ")[1].split(" ")[0] for d in ahead.values())
        found["ahead"] = Difference(f"the port rolls {sum(times[k] for k in ahead)} numbers ahead, which cannot be "
                                    f"compared with those of the original: Era::roll16 in {', '.join(users)}",
                                    [k for d in ahead.values() for k in d.keys])
    return list(found.values()), later, note


AFTER_BATTLE = "after the battle"


def state_differences(state, writers, scripts, fought):
    """One for each value, so that each is accepted or not on its own; "summed_up" shortens the rest."""
    result = []
    for key, text in state:
        if key in writers:
            place = scripts.describe(writers[key])
            result.append(of_trigger(f"{text}, written by {place}", scripts.at(writers[key])))
        else:
            result.append(Difference(text, group=AFTER_BATTLE if fought else re.sub(r"\d+", "*", key)))
    return result


def scripts_ran(scenario, case, sections):
    """The port counts its modules at the start and at each game that it loads, before the event of a case."""
    running = [count for section in sections for count in section.modules]
    if set(running) != {len(scenario.modules)}:
        raise Problem(f"{case.name}: pictures of the port with {running or 'an unknown number of'} modules instead of "
                      f"{len(scenario.modules)} are not compared: play it again")


def compare_pictures(scenario, case, a, b, sides, *, exact=False):
    first = case.name == START
    enhancements = "gem_fixes" in scenario.modules
    left, right = ([p for s in sections for p in s.pictures] for sections in (a, b))
    # Pairing already catches one-sided omissions. It cannot catch pictures
    # skipped on both sides, or a window driver which never took a frame.
    required = Counter("map " + c[8:] for c in case.event if c.startswith("picture "))
    balance = None
    if scenario.name == "resource-bars" and not first:
        if not enhancements:
            raise Problem("the HD resource fixtures require gem_fixes")
        expected = re.fullmatch(r"gold ([0-9]+) as ([0-9 .M]+)", case.name)
        if not expected or f"erm OW:R0/6/{expected[1]}" not in case.setup:
            raise Problem(f"expected a gold amount and its displayed value in {case.name!r}")
        balance = expected.groups()
        required["map resources"] = required["window TOverviewWindow"] = 1
    if scenario.pictures == "windows" and not scenario.apart:
        if first:
            required.update(("window TMainMenu", "window TGameTypeWindow"))
            if not scenario.chapter:
                required.update(("window TSingleSelectionWindow",))
            if scenario.player_menu:
                required.update(("window TMultiPlayerWindow", "window CHotSeatDlg"))
            if scenario.campaigns:
                required.update(("window t_campaign_type_window", "window t_custom_campaign_window",
                                 "window TCampaignBrief"))
        else:
            # A popup or a right-click description can still be recorded
            # when the screen it belongs to has gone missing on both sides.
            screens = {"heroscreen": "window THeroScreenWindow", "townscreen": "window TTownScreenWindow",
                       "meet": "window TSwapWindow", "battle": "battle", "button 3": "window TOverviewWindow",
                       "button 5": "window of a mod"}  # Quest Log in quest dialog.era
            opened = Counter()
            for command in case.event:
                action = command if command.startswith("button ") else command.partition(" ")[0]
                if action in screens:
                    opened[screens[action]] += 1
                elif action == "inbattle":
                    # H and a left click on the combat text both open the battle log.
                    for click in command.split()[1:]:
                        if click in ("key35", "2005"):
                            opened["window of a mod"] += 1
                elif action == "loadmenu":
                    opened.update(("window TGameTypeWindow", "window TMultiPlayerWindow",
                                   "window CHotSeatDlg", "window TSingleSelectionWindow"))
            required |= opened
            if not required and not left and not right:
                yield "- window", "missing", "neither game took a picture", "", ""
    available = Counter(p.what for p in left) | Counter(p.what for p in right)
    for what in (required - available).elements():
        yield "- " + what, "missing", "neither game took the requested picture", "", ""
    wallpapers = {}
    if first and scenario.last_wallpaper:
        menu = any(c.partition(" ")[0] in ("inown", "inwindow") for c in case.event)
        wallpapers = {"window TGameTypeWindow": "MainMenu/mm_bg_16", "map loading": "Map_Downl/Map_D_40",
                      "window TMultiPlayerWindow": "Men/MuMap4",
                      "window TSingleSelectionWindow": "Lob_Men_Map_Downl/L_M_3" if menu else "Lob_Men/lobby_24"}
    yield from pictures.compare(left, right, [side.folder for side in sides],
                                [side.start if first else slug(case.name) for side in sides],
                                f"{scenario.name} / {case.name}", f"{scenario.name}.{slug(case.name)}", scenario.picture_folder,
                                exact=exact, balance=balance, group_gold=enhancements, wallpapers=wallpapers,
                                mithril=bool(balance) or (scenario.map == "towns" and enhancements and
                                                        case.name in ("the kingdom overview", "the towns of the kingdom overview")))


def refusals(log):
    """What the port's scripts could not do: era.log lists the modules, and has
    a colon after the name of one that failed. A handler that fails during a case
    ("module onEvent: error") is a record of that case, and the pictures of the HD
    mod are missing in the original's installation too (MISSING_PICTURE)."""
    lines = log.read_text(encoding="cp1251", errors="replace").splitlines() if log.exists() else ()
    return list(OrderedDict.fromkeys(line for line in lines if ":" in line and not line.startswith("H3ERA-SCHEMA:")
                                     and not re.match(r"\w+ on[A-Z]\w*: ", line)
                                     and not re.search(r": the picture HD_\S+ is missing", line)))


def startup_input(scenario, original, start):
    """Every replay imports the map's original setup, even without a map start case."""
    return digest(original.port_input(START), list(scenario.modules.items()), start.preferences,
                  sorted(start.defaults.items()), outcomes.random_inputs([start]))


def case_input(startup, original, case, sections):
    """Use the same extra commands as play_port. The executable and pack can change."""
    if case.name == START:
        return startup
    return digest(startup, original.port_input(case.name), outcomes.random_inputs(sections),
                  recorded_commands(original, case, sections))


def check(scenario, wanted, scripts, names, ledger, limit, results, *, exact_pictures=False):
    """Compares what is recorded of the cases, prints what differs and adds to
    "results" for each case its triggers and differences."""
    cases = chosen(scenario, wanted)
    start = [c for c in scenario.cases if c.name == START and wanted.lower() in START]
    if not cases and not start:
        return True
    scripts.mods = scenario.mods
    original, port = sides_of(scenario)
    begun = original.read(START)
    startup = startup_input(scenario, original, begun[0]) if ledger.outcomes and begun else None
    good = True
    seen = []                   # the pictures
    refused = list(OrderedDict.fromkeys(line for case in scenario.cases
                                        for line in (port.note(case.name, "refused") or "").splitlines()))
    if any("schema differ" in line for line in refused):
        raise Problem("EraLuau.dll is not of this build of the port, so none of its scripts ran: build it again")
    if refused:         # one module that does not load takes all rules with it
        print(f"FAIL {scenario.name}: the port's scripts report " + "; ".join(refused[:limit]))
        results[scenario.name] = [], [Difference(f"the port's scripts report {line}") for line in refused]
        good = False
    for case in start + cases:
        title = f"{scenario.name} / {case.name}"
        first = case.name == START
        a, b = original.read(case.name), port.read(case.name)
        why = (original.note(case.name, "stopped") or port.note(case.name, "stopped")
               or (None if a and b and begun else "it was not played yet"))
        if why:
            print(f"FAIL {title}: {why}")
            results[title] = [], [Difference(NOT_PLAYED + why)]
            good = False
            continue
        foreign = OrderedDict.fromkeys(place for s in a for place, _ in s.lines if scripts.foreign(place))
        if foreign:
            raise Problem("the original ran other copies of scripts than the order of the mods means: "
                          + ", ".join(list(foreign)[:5]))
        if scenario.pictures:
            scripts_ran(scenario, case, b)
        # Loading, menu selection, saving and finish run outside during().
        # An error in any of them invalidates the case.
        failures = Counter(text for s in b for text in s.failed)
        a, b = (a[:1], port_start(b)) if first else (list(during(a)), list(during(b)))
        ledger.timing[title] = list(timing_differences(a, b))
        lines = [(scripts.at(place), when) for s in a for place, when in s.lines]
        triggers = list(OrderedDict.fromkeys(key for key, _ in lines if key))
        battle, until, actions = compare_battles(a, b)
        differences, later, ahead = draw_differences(b, until, scripts, names, ledger, set(triggers))
        differences += map(Difference, compare_computers(case, a, b))
        differences += map(Difference, compare_seeds(a, b, case.replay_inputs))
        if first:
            differences += map(Difference, compare_menu_dialogs(a[0], b[0]))
        if first and scenario.pictures == "windows":
            differences += map(Difference, compare_map_options(a[0].options, b[0].options))
        exports = None
        if first and scenario.name in EXPORT_FILES:
            exports = {}
            differences += map(Difference, compare_exports(scenario, original, port, captured=exports))
        if not first and scenario.name == "translated-ranks":
            table = json.loads((HERE / "pictures" / "translated-ranks.json").read_bytes())["wnd.dlg_crexpo"]
            for who, sections in (("original", a), ("port", b)):
                if not any(set(table.values()).issubset(said[2]) for section in sections
                           for _, said in section.says if said[0] == "window"):
                    differences.append(Difference(f"the {who} did not show all 12 translated rank labels together"))
        if not first and scenario.name in ("translated-artifact", "translated-artifact-inline"):
            for who, sections in (("original", a), ("port", b)):
                labels = [said[2] for section in sections for _, said in section.says
                          if said[:2] == ("dialog", "4")]
                if scenario.name == "translated-artifact":
                    if len(labels) != 3 or not all(text.endswith(r"\n\n") for text in labels):
                        differences.append(Difference(f"the {who} did not reserve space below all three descriptions"))
                else:
                    values = ("5", "6 gain 1", "4 loss -1")
                    expected = [f"Stats {value} / 0 / 0 / 0" for value in values]
                    if [label.partition(r"\n\n")[0] for label in labels] != expected:
                        differences.append(Difference(f"the {who} did not compare the three weapons against the club"))
        if case.expected_says:
            for who, sections in (("original", a), ("port", b)):
                for error in check_says(case.expected_says, sections):
                    differences.append(Difference(f"the {who} {error}"))
        if scenario.name == "wealth-meetings" and case.name in MEETING_BALLISTAS:
            counts = MEETING_BALLISTAS[case.name]
            for who, sections in (("original", a), ("port", b)):
                labels = [said[2] for section in sections for _, said in section.says
                          if said[:2] == ("window", "TSwapWindow")]
                if len(labels) != len(counts):
                    differences.append(Difference(f"the {who} opened {len(labels)} of {len(counts)} meetings"))
                for i, (texts, count) in enumerate(zip(labels, counts), 1):
                    if texts.count(count) != 2:
                        differences.append(Difference(f"the {who}, meeting {i}: expected both labels to say {count}"))
        if not first and scenario.name == "bank-rewards":
            phrases = ["Challenge the sentries?"]
            if case.name in BANK_VICTORIES:
                phrases.append("The sentries left")
            if case.name == "reclaim the stockpile":
                phrases.append("The sentries have already fled.")
            for who, sections in (("original", a), ("port", b)):
                for phrase in phrases:
                    if not any(phrase in str(said) for section in sections for _, said in section.says):
                        differences.append(Difference(f"the {who} did not show {phrase!r}"))
        went, found = [place for s in a for place in s.places], iter([place for s in b for place in s.places])
        if not all(place in found for place in went):   # a fault of the harness
            differences.append(Difference(f"the port was sent to another place than the original, {' '.join(went)}"))
        differences += (Difference(f"port error ({count}): {text}", kind="failed")
                        for text, count in failures.items())
        says, windows, late, spoken = compare_says(a, b)
        for text, place, chain in says:
            key = scripts.at(place)
            differences.append(of_trigger(text, key) if key else Difference(text, ledger.of_port(chain, set(triggers))))
        differences += (of_trigger(text, scripts.at(place)) for text, place in compare_logs(a, b, until))
        if battle:
            acts = [i for i, r in enumerate(r for s in a for r in s.battle) if r[0] == "action" and i < until]
            since = acts[-1] if acts else -1
            near = OrderedDict.fromkeys(key for key, when in lines if key and since < when <= until
                                        and not key[1].startswith("lib/"))
            differences += (Difference(text, list(near)) for text in battle)
        if later:
            differences.append(Difference(f"battle: {later} draws after that do not match"))
        shown = Counter()
        captured_frames = []
        frame_details = []
        frames = compare_pictures(scenario, case, a, b, (original, port), exact=exact_pictures) if scenario.pictures else ()
        for what, verdict, details, *files in frames:
            shown[verdict] += 1
            result = verdict
            if ledger.outcomes and verdict in ("differs", "only in the port") and files[1]:
                # A reviewed correction to one picture cannot authorize
                # arbitrary replacement art or a later rendering error.
                result += " " + hashlib.sha256(pictures.read(port.folder / files[1])).hexdigest()
            captured_frames.append((what, result))
            frame_details.append({"name": what, "verdict": verdict, "details": details})
            seen.append((case.name, what, verdict, details, *files))
            if verdict not in ("equal", "alike", "undefined", "accepted"):
                differences.append(Difference(f"picture {what} {verdict}" + f": {details}" * bool(details)))
        differences += state_differences(compare_tables(a, b), {}, scripts, False)
        captured = any(place == site_replay.SET_OWNER for section in a for place, _ in section.lines)
        site_file = None
        if captured or "es_mills_and_gardens" in scenario.modules:
            site_file = original.folder / (original.start + ".gm1" if first else slug(case.name) + ".after.original.gm1")
        state, unnamed, changed, final_state = compare_state(port.folder, port.start if first else slug(case.name), not first,
                                                masks=port_archives().intersection(RELEASED) <= set(scenario.mods),
                                                seats=scenario.settings.get("seats", 2) if HOTSEAT_PLUGIN else 0,
                                                active=case.active, outcomes=bool(ledger.outcomes),
                                                site_file=site_file, captured=captured, expected=case.expected,
                                                bank_spells=BANK_VICTORIES.get(case.name)
                                                if scenario.name == "bank-rewards" else None)
        differences += state_differences(state, writers_of(a), scripts, bool(battle))
        differences += (Difference(f"saved by {function}" + (
            f": {count} bytes differ, those of the fields above among them" if count else ""))
            for function, count in sorted(unnamed.items()))
        # settings_of gives the same answer list to both games on map start.
        answers = {"original": answer_counts(a, case.answers),
                   "port": answer_counts(b, case.answers if first else case.port_answers or case.answers)}
        spoken += sum(len(s.menu_dialogs) for s in a)
        counts = (f"{len(triggers)} triggers, {sum(len(s.draws) for s in a)} draws, {spoken} dialogs, "
                  f"{changed} values changed" + (f", {actions} actions in battle" if actions else "")
                  + "".join(f", {count} pictures {verdict}" for verdict, count in shown.items()))
        for side, count in answers.items():
            if count["unused"]:
                differences.append(Difference(f"{side} used {count['used']}/{count['given']} supplied answers"))
        computers = [str(player) for s in a for player in s.computers]
        if computers:
            counts += ", computer turns " + " ".join(computers)
        times = [sum(s.played for s in sections) / 1000 for sections in (a, b)]
        if any(times):
            counts += ", computers played {:.1f} s in the original, {:.1f} s in the port".format(*times)
            if times[1] > 3 * times[0] + 5:
                differences.append(Difference("the computers of the port need {1:.0f} s, those of the original "
                                              "{0:.0f} s".format(*times)))
        left, known, accepted = report(scenario, case.name, differences, counts, case.known, ledger.accepted, limit)
        ledger.evidence[title] = {
            "draws": sum(len(s.draws) for s in a), "dialogs": spoken, "values_changed": changed,
            "actions": actions, "pictures": shown, "known": known, "accepted": accepted,
            "answers": answers, "frames": frame_details,
        }
        if ledger.outcomes:
            source = case_input(startup, original, case, a)
            ledger.evidence[title]["outcome"] = outcomes.capture(
                ledger.outcomes, source, b, final_state, pictures=captured_frames, exports=exports)
        good = good and not left
        results[title] = triggers, left
        if ahead:
            print(f"    {ahead}")
        for more in late:
            print(f"    the port shows, and the original adds after the harness has read the box: {more}")
        for place, shown in windows:
            print(f"    a window of the original, its texts not compared: {place}\n      the port shows {shown}")
        variables = [] if first else changed_variables(original.folder, slug(case.name))
        if variables:
            print(f"    script variables of the original that changed, not compared: {', '.join(variables[:limit])}"
                  + (f" and {len(variables) - limit} more" if len(variables) > limit else ""))
    if scenario.pictures:
        scenario.picture_folder.mkdir(parents=True, exist_ok=True)
        with open(scenario.picture_folder / f"{scenario.name}.tsv", "w", encoding="utf-8") as table:
            table.write("case\tpicture\tverdict\tdetails\toriginal\tport\trun\n")
            table.writelines("\t".join((*row, scenario.folder.name)) + "\n" for row in seen)
        for side, column, game in (original, 4, "original"), (port, 5, "port"):
            why = pictures.stuck([(row[0], row[1], side.folder / row[column]) for row in seen
                                  if row[column] and row[2] != "invalid"])
            if why:
                print(f"FAIL {scenario.name}: the pictures of the {game} are no evidence: {why}")
                results[f"{scenario.name} / pictures of the {game}"] = [], [Difference(f"no evidence: {why}")]
                good = False
    if not begun:
        return False
    selected = scenario.options
    if scenario.released:
        # Scripts also switch on options without a line in the menu. A visit to
        # WoG Options itself can change a checkbox from off (0) to disabled (2).
        selected = begun[0].defaults
        first = begun[0].before_menu or selected
        live = port.read(START) if begun[0].before_menu else []
        initial = live[0].before_menu if live else {}
        controls = live[0].menu_options if live else {}
        wrong = []
        for n in sorted({*first, *scenario.options}):
            value = scenario.options.get(n, 0)
            # The script mapping can denote a value set by ERA at start
            # (e.g. option 5). Check the actual UI values separately below.
            if value not in (first.get(n, 0), begun[0].options.get(n, 0)):
                wrong.append(f"{n}: original {first.get(n, 0)}, preset {value}")
        print(f"     {sum(bool(v) for v in first.values())} nonzero slots in the original release setup")
        if scenario.pictures == "windows" and 0 not in begun[0].before_menu:
            wrong.append("missing original option values before the menus")
        # Without a map start case the port enters through LoadGame.
        # It never opens the scenario and options windows of a new game.
        if begun[0].before_menu and any(case.name == START for case in scenario.cases):
            expected = set(range(1000))
            if initial.keys() != expected or controls.keys() != expected:
                wrong.append("missing or unexpected port option slots before or after the menus")
            for n, value in sorted(initial.items()):
                if value != first.get(n, 0):
                    wrong.append(f"{n} before menus: original {first.get(n, 0)}, port {value}")
            for n, value in sorted(controls.items()):
                if value != selected.get(n, 0):
                    wrong.append(f"{n} after menus: original {selected.get(n, 0)}, port {value}")
            changed = [f"{n} {first.get(n, 0)}/{selected.get(n, 0)}" for n in sorted({*first, *selected})
                       if first.get(n, 0) != selected.get(n, 0)]
            if changed:
                print("     options changed in the menus of the original: " + ", ".join(changed))
        if scenario.name == "wog-options-transfer":
            wrong.extend(compare_setups(original, port))
        if wrong:
            good = False
            print(f"FAIL {scenario.name}: WoG options differ: " + ", ".join(wrong))
            results[f"{scenario.name} / WoG Options"] = [], [Difference(item) for item in wrong]
    changed = [f"{n} {selected.get(n, 0)}/{on.get(n, 0)}" for on in [begun[0].options]
               for n in sorted({*on, *selected}) if selected.get(n, 0) != on.get(n, 0)]
    if changed:
        print("     options that scripts of the original changed at the start: " + ", ".join(changed))
    sys.stdout.flush()
    return good


def write_tables(folder, results, ledger, summary, *, run=None):
    """differences.tsv, a row for each difference and each trigger it may
    belong to, and compared.tsv, a row for each trigger, those of era/parity
    that did not run at the end. The summary is printed on request."""
    folder.mkdir(parents=True, exist_ok=True)
    if run is not None:
        # Keep the last complete report readable even if interrupted mid-write.
        pending = folder / "results.json.tmp"
        pending.write_text(json.dumps({**run, **case_results(results, ledger)}, indent=2) + "\n", encoding="utf-8")
        pending.replace(folder / "results.json")
    ran, passed, blamed, rows = OrderedDict(), set(), {}, {}
    for title, (triggers, differences) in results.items():
        for key in triggers:
            ran.setdefault(key, []).append(title)
        if not differences:
            passed.update(triggers)
        for difference in differences:
            # More than a few leave open which it is: the scripts have to do.
            keys = difference.keys
            if len(keys) > 6:
                keys = list(OrderedDict.fromkeys((mod, script, 0, "(script)") for mod, script, _, _ in keys))
            if len(keys) > 6 and not difference.sure:
                keys = []       # all scripts that ran point to none
            for key in keys:
                blamed[key] = blamed.get(key, False) or difference.sure
            # What several cases show is one row.
            text = " ".join(re.sub(r"^(dialog|window) \d+", r"\1", difference.text).split())
            for key in keys or [("", "", 0, "")]:
                rows.setdefault((*map(str, key), ledger.status.get(key, ""), "yes" if difference.sure else "maybe" if keys
                                 else "no", text), OrderedDict())[title] = None
    rows = sorted(((*row[:6], shorten(list(titles), 3), row[6]) for row, titles in rows.items()),
                  key=lambda row: (row[0] == "", row[0], row[1].lower(), int(row[2])))
    with open(folder / "timing.tsv", "w", encoding="utf-8") as table:
        table.write("case\tevent\toriginal\tport\tdraws before in original\tdraws before in port\n")
        for title in results:
            for row in ledger.timing.get(title, ()):
                table.write("\t".join((title, *map(str, row))) + "\n")
    with open(folder / "differences.tsv", "w", encoding="utf-8") as table:
        table.write("mod\tscript\tline\ttrigger\tstatus\tits\tcases\tdifference\n")
        table.writelines("\t".join(row) + "\n" for row in rows)
    result = Counter()
    with open(folder / "compared.tsv", "w", encoding="utf-8") as table:
        table.write("mod\tscript\tline\ttrigger\tstatus\tresult\tcases\n")
        for key, titles in sorted(ran.items()):
            found = "differs" if blamed.get(key) else "same" if key in passed else "ran"
            result[found, ledger.status.get(key, "no row")] += 1
            table.write("\t".join([*map(str, key), ledger.status.get(key, ""), found, "; ".join(titles)]) + "\n")
        for key, status in ledger.status.items():
            if key not in ran:
                table.write("\t".join([*map(str, key), status, "not run", ""]) + "\n")
    if not summary:
        return
    print(f"\n{len(ran)} triggers of the original ran, of {len(ledger.status)} in era/parity:")
    for found, meaning in (("same", "in a case without any difference"), ("differs", "a difference is theirs"),
                           ("ran", "only in cases with a difference elsewhere")):
        by_status = Counter({status: n for (f, status), n in result.items() if f == found})
        print(f"{sum(by_status.values()):6} {found:8} {meaning}"
              + (f" ({', '.join(f'{n} {status}' for status, n in by_status.most_common())})" if by_status else ""))
    print(f"{len(rows):6} rows in {folder / 'differences.tsv'}")


def broken_pack(pack, script, text, broken):
    """The package of scripts with one text of one script replaced."""
    for entry, source in packed_scripts(pack):
        if entry[1].decode() != script:
            continue
        count = source.count(text.encode())
        if count != 1:
            raise Problem(f'breaks.tsv: {script} has "{text}" {count} times, not once')
        changed = source.replace(text.encode(), broken.encode())
        return (pack[:entry.start(2)] + b"%d\n" % len(changed) + changed
                + pack[entry.end() + len(source):])
    raise Problem(f"breaks.tsv: no script {script}")


def check_breaks(scripts, names, ledger):
    """Whether each rule that breaks.tsv breaks is noticed."""
    good = True
    pack = Path(Scenario.pack).read_bytes()
    broken_file = WORK / "broken.pack"
    for line in (HERE / "breaks.tsv").read_text().splitlines()[1:]:
        if line.startswith(("#", "cases\t")):
            continue
        cases, case, script, *change = line.split("\t")

        def passes(with_pack):
            scenario = read_scenario(HERE / f"cases/{cases}.txt")
            if case not in (c.name for c in scenario.cases):
                raise Problem(f"breaks.tsv: {cases}.txt has no case {case}")
            # The names of others may begin like it.
            scenario.cases = [c for c in scenario.cases if c.name in (case, START)]
            scenario.pack, output = with_pack, io.StringIO()
            scenario.part = "" if with_pack == Scenario.pack else ".broken"
            with contextlib.redirect_stdout(output):
                play(scenario, case)
                results = {}
                ok = check(scenario, case, scripts, names, ledger, 3, results)
            # A stopped game or a script error gives no evidence that the
            # changed rule affected the result under comparison.
            _, differences = results.get(f"{cases} / {case}", ([], []))
            if scenario.name in results or any(d.text.startswith(NOT_PLAYED) or d.kind == "failed"
                                               for d in differences):
                differences = []
            return ok, output.getvalue(), differences

        broken_file.write_bytes(broken_pack(pack, script, *change))
        try:
            ok, output, _ = passes(Scenario.pack)
            if not ok:
                print(f"FAIL {cases} / {case} does not pass, so it cannot show anything about {script}\n{output}", end="")
                good = False
                continue
            ok, output, differences = passes(broken_file)
        finally:
            broken_file.unlink()
        if ok:
            print(f"FAIL {cases} / {case} passes although {script} says {change[1]}")
        elif not differences:
            print(f"FAIL {cases} / {case} could not check the changed rule of {script}\n{output}", end="")
        else:
            print(f"ok   {cases} / {case} notices that {script} says {change[1]}:\n    {differences[0].text}")
        good = good and not ok and bool(differences)
    return good


# These files come first: the game as people get it, battles, then days, weeks and months.
FIRST = ["released", "released-battles", "era-battles", "wog-battles", "battles", "calendar-era", "calendar-wog"]


def main(*, runner=Path(__file__), as_second=None, description=__doc__):
    parser = argparse.ArgumentParser(description=description, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("scenarios", nargs="*", type=Path)
    parser.add_argument("--reference", type=Path, default=os.environ.get("ERA_2306"),
                        help="checkout of the original scripts (ERA_2306)")
    parser.add_argument("--names", default=os.environ.get("ERA_DEBUGMAP"),
                        help="debugmaps/H3era.dbgmap, to name functions of the original (ERA_DEBUGMAP)")
    parser.add_argument("--case", default="", help="only cases with this in their name")
    parser.add_argument("--jobs", type=int, default=1, help="how many files are played at a time")
    parser.add_argument("--through", default="", help="a command to play each file with, such as \"nice -n 19\"")
    parser.add_argument("--stored", action="store_true", help="play nothing, also if the records are of an older build")
    parser.add_argument("--original", action="store_true",
                        help="play only the original and compare nothing, as while the port is being built")
    parser.add_argument("--pictures", action="store_true",
                        help="take a picture of every window and compare them, also in files that do not ask for it")
    parser.add_argument("--exact-pictures", action="store_true",
                        help="enable --pictures and fail on even one unverified pixel, including with --stored")
    parser.add_argument("--limit", type=int, default=40, help="differences shown for a case, 0 for every value")
    parser.add_argument("--report", type=Path, default=WORK / "report",
                        help="folder for results.json and comparison tables")
    parser.add_argument("--outcomes", action="store_true",
                        help="also save the port's results for comparison across builds with outcomes.py")
    parser.add_argument("--breaks", action="store_true",
                        help="check that the cases notice the broken rules of breaks.tsv")
    parser.add_argument("--play", action="store_true", help=argparse.SUPPRESS)      # the part of one file in --jobs
    if as_second:
        parser.add_argument("--second", action="store_true", help="play field cases as player 1")
    args = parser.parse_args()
    if args.exact_pictures:
        if args.original or args.breaks:
            parser.error("--exact-pictures needs a comparison of both games")
        args.pictures = True
    # Different paths with the same stem share a run, its scratch
    # directories and report rows. --second also writes one file per stem.
    seen = {}
    for path in args.scenarios:
        if path.stem in seen:
            parser.error(f"{path} and {seen[path.stem]} share the recording name {path.stem!r}")
        seen[path.stem] = path
    if as_second and args.second:
        if not args.scenarios or args.play or args.breaks:
            parser.error("--second needs explicit scenarios for map field")
        args.scenarios = [as_second(path) for path in args.scenarios]
    if args.play:
        play(read_scenario(args.scenarios[0], args.pictures), args.case, both=not args.original)
        return
    if not args.reference:
        parser.error("set ERA_2306 or give --reference")
    os.environ["ERA_2306"] = str(args.reference)  # --play children also check the pinned campaign files
    scripts, names, ledger = Scripts(Path(args.reference)), Names(args.names), Ledger()
    if args.outcomes:
        if args.original or args.breaks or args.stored:
            parser.error("--outcomes requires a comparison of both current builds")
        ledger.outcomes = args.report / "outcomes"
    if not (args.stored or args.original):
        same_build(WORK / "port/EraOracle.exe", ROOT / "build/src/Game/EraLuau.dll", Path(Scenario.pack))
        pack_is_current(Path(Scenario.pack))
    if args.breaks:
        raise SystemExit(0 if check_breaks(scripts, names, ledger) else 1)
    paths = args.scenarios or sorted((runner.parent / "cases").glob("*.txt"),
                                     key=lambda p: (FIRST.index(p.stem) if p.stem in FIRST else len(FIRST), p.stem))
    if args.case:
        paths = [path for path in paths if any(line.startswith("case ") and args.case.lower() in line[5:].lower()
                                                for _, line in lines_of(path))]
        if not paths:
            parser.error(f"no cases match {args.case!r}")
    results, good = OrderedDict(), True
    run = {"stored": args.stored, "files": len(paths), "filter": args.case,
           "pictures": args.pictures, "exact_pictures": args.exact_pictures}
    if not (args.original or args.stored):
        if args.outcomes:
            run["inputs"] = case_inputs(paths)
        run["sha256"] = {p.name: file_hash(p) for p in (WORK / "port/EraOracle.exe", ROOT / "build/src/Game/EraLuau.dll",
                                                        Path(Scenario.pack))}
    began = time.time()
    if not args.stored:
        WORK.mkdir(parents=True, exist_ok=True)
        if args.jobs > 1:  # no two workers should try to compile the same plugin
            variants = set()
            for path in paths:
                try:
                    variants.add(plugin_of(read_scenario(path, args.pictures)))
                except Problem:
                    continue  # the file itself will report the problem below
            for variant in sorted(variants):
                build_plugin(variant)

    def record(path):
        """Plays what is missing of a file, in a process of its own, and returns what that said."""
        if args.stored or not play(read_scenario(path, args.pictures), args.case, look=True,
                                   both=not args.original):
            return ""
        done = subprocess.run([*args.through.split(), sys.executable, str(runner), "--play", str(path), "--case", args.case,
                               *["--pictures"] * args.pictures, *["--original"] * args.original],
                              capture_output=True, encoding="utf-8", errors="replace", check=False)
        if done.returncode:
            print(done.stdout, done.stderr, end="", file=sys.stderr, flush=True)
            raise Problem(f"the recording process exited with status {done.returncode}")
        return done.stdout

    with ThreadPoolExecutor(args.jobs) as jobs:
        waiting = {jobs.submit(record, path): path for path in paths}
        for number, job in enumerate(as_completed(waiting), 1):
            path = waiting[job]
            try:
                print(job.result(), end="", flush=True)
                if args.original:
                    scenario = read_scenario(path, args.pictures)
                    original, _ = sides_of(scenario)
                    for case in scenario.cases:
                        if args.case.lower() not in case.name.lower():
                            continue
                        reason = original.note(case.name, "stopped")
                        if not reason and (not original.has_saves(case.name) or
                                           not (original.folder / f"{slug(case.name)}.records.gz").is_file()):
                            reason = "incomplete original recording"
                        if reason:
                            print(f"FAIL {scenario.name} / {case.name}: {reason}")
                            good = False
                    continue
                good = check(read_scenario(path, args.pictures), args.case, scripts, names, ledger, args.limit or sys.maxsize,
                             results, exact_pictures=args.exact_pictures) and good
            except Problem as problem:      # the other files can still tell something
                print(f"FAIL {path.stem}: {problem}", flush=True)
                try:
                    names_of = [case.name for case in read_scenario(path, args.pictures).cases
                                if args.case.lower() in case.name.lower()]
                except Problem:         # that was the reason
                    names_of = ["(its cases)"]
                for name in names_of:
                    print(f"FAIL {path.stem} / {name}: it was not played yet", flush=True)
                    results[f"{path.stem} / {name}"] = [], [Difference(f"{NOT_PLAYED}{problem}")]
                good = False
            if not args.original:
                run.update(files_checked=number, success=good and number == len(paths))
                write_tables(args.report, results, ledger, number == len(paths), run=run)
    for rule, titles in ledger.accepted.seen.items() if not args.original else ():
        if titles:
            print(f"accepted: {rule}: in {shorten(list(titles), 3)}")
        elif not args.scenarios and not args.case:
            print(f"accepted, but not seen any more: {rule}")
    if not args.original:
        print(outcome(results, ledger))
    print(f"{len(paths)} files in {(time.time() - began) / 60:.1f} minutes")
    raise SystemExit(0 if good else 1)


if __name__ == "__main__":
    main()

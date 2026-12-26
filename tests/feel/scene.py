"""The scenes of the comparisons, and the check of the port's pictures alone.

A scene is a replay (src/Platform/Hosted/InputReplay.h) in scenes/. Comments of
the form "# name: value" at its top say what it needs:

    # saves: NAME ...          saved games, each made by saves/NAME.replay
    # settings: Name=1, ...    settings that differ from games.SETTINGS
    # vary: Name=0, ...        the schedule comparison plays the scene with
                               each such line's settings
    # arguments: /s0 /i0       the program's switches (these by default)
    # allow: shot-name 12 why  so many pixels may differ, and why
"""
import hashlib
import pathlib
import re
import shutil

import games

HERE = pathlib.Path(__file__).resolve().parent
# "scene/shot hash" of each of the port's pictures that equalled the
# original's when "feel -- pictures --save-reference" ran. A second hash is
# the picture of a build with HOMM3_FIX_BUGS where one of the fixes changes
# it: the tavern's rumour is another one (SetCannedRumour).
HASHES = HERE / "pictures.txt"


class Scene:
    def __init__(self, path):
        self.path = pathlib.Path(path)
        self.name = self.path.stem
        self.saves, self.settings, self.arguments, self.allowed = [], {}, ["/s0", "/i0"], {}
        self.variants = []
        for line in self.path.read_text().splitlines():
            match = re.fullmatch(r"# (saves|settings|vary|arguments|allow): (.*)", line)
            if not match:
                continue
            kind, value = match.groups()
            if kind == "saves":
                self.saves = value.split()
            elif kind == "arguments":
                self.arguments = value.split()
            elif kind in ("settings", "vary"):
                values = {}
                for pair in value.split(","):
                    name, number = pair.split("=")
                    values[name.strip()] = int(number)
                if kind == "vary":
                    self.variants.append(values)
                else:
                    self.settings.update(values)
            else:
                shot, count, reason = value.split(None, 2)
                self.allowed[shot] = (int(count), reason)
        self.shots = re.findall(r"^\S+ shot (\S+)", self.path.read_text(), re.M)

    def start(self, game, display, port, folder):
        saves = [saved_game(name, port, folder, games.Display if display else games.NoDisplay)
                 for name in self.saves]
        return game.start(self.name, display, replay=self.path, settings=self.settings,
                          saves=saves, arguments=self.arguments)


def saved_game(name, port, folder, display=games.Display):
    """The saved game folder/NAME.GM1, which the port makes at first by the
    replay saves/NAME.replay: a save holds the map's texts and so does not
    belong in the repository."""
    path = pathlib.Path(folder) / (name + ".GM1")
    recipe = Scene(HERE / "saves" / (name + ".replay"))
    if path.exists() and path.stat().st_mtime > recipe.path.stat().st_mtime:
        return path
    path.parent.mkdir(parents=True, exist_ok=True)
    with display() as screen:
        run = recipe.start(port, screen.name, port, folder)
        run.wait(300)
    made = [file for file in (run.folder / "user" / "Games").iterdir()
            if file.name.upper() == path.name.upper()]
    if not made:
        raise games.Failure("%s did not save the game, see %s" % (recipe.path, run.folder))
    shutil.copyfile(made[0], path)
    return path


def picture_hash(run, shot):
    """Of the pixels of the port's picture, or None without one."""
    path = run.shots / (shot + ".bmp")
    return hashlib.sha256(path.read_bytes()[54:]).hexdigest()[:20] if path.exists() else None


def check(port, saves, fixes=False):
    """The port's pictures against HASHES, those of a build with the optional
    fixes if `fixes`; needs neither the original nor a display. Returns the
    number that differ."""
    lines = [line.split() for line in HASHES.read_text().splitlines()]
    stored = {name: hashes[-1 if fixes else 0] for name, *hashes in lines}
    bad = 0
    for path in sorted((HERE / "scenes").glob("*.replay")):
        scene = Scene(path)
        run = scene.start(port, None, port, saves)
        status = run.wait(900)
        if status:
            print("%s ended with %d, see %s" % (scene.name, status, run.folder))
            bad += 1
        wrong = [shot for shot in scene.shots if scene.name + "/" + shot in stored
                 and picture_hash(run, shot) != stored[scene.name + "/" + shot]]
        known = sum(name.startswith(scene.name + "/") for name in stored)
        print("%-12s %3d pictures, %d differ from the expected ones: %s"
              % (scene.name, known, len(wrong), " ".join(wrong) or "none"), flush=True)
        bad += len(wrong)
    return bad

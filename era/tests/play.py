"""Play and reload a short English Complete scenario through the Linux launcher."""
import argparse
from contextlib import contextmanager
import json
import os
import re
from pathlib import Path
import shutil
import struct
import subprocess as sp
import sys
import tempfile
import time
import zlib


# English Complete at 800x600. Only this one map is exposed to the picker.
MAP = "A Viking We Shall Go Allied.h3m"
PRESETS = {"Vanilla": 164, "ERA": 254, "WoG": 344, "Advanced Classes": 432}
MEDIA = {"data": {".lod", ".snd", ".vid"}, "mp3": {".mp3"}, "maps": {".h3m"}}
DLLS = {"binkw32.dll", "mss32.dll", "smackw32.dll", "ifc20.dll"}


def require(ok, message):
    if not ok:
        raise RuntimeError(message)


def stage_media(assets, target):
    target.mkdir()
    for entry in assets.iterdir():
        name = entry.name.casefold()
        if name in DLLS and entry.is_file():
            (target / entry.name).symlink_to(entry)
        elif name in MEDIA and entry.is_dir():
            folder = target / {"data": "Data", "mp3": "Mp3", "maps": "Maps"}[name]
            folder.mkdir()
            for item in entry.iterdir():
                if name == "maps" and item.name.casefold() != MAP.casefold():
                    continue
                if item.suffix.casefold() in MEDIA[name] and item.is_file():
                    (folder / item.name).symlink_to(item)
    require((target / "Maps").is_dir() and any((target / "Maps").iterdir()), f"Missing {MAP}")


def command(*args, timeout=15, cwd=None, env=None):
    return sp.check_output(list(map(str, args)), timeout=timeout, cwd=cwd, env=env)


def mouse(x, y, window=None):
    args = ["--window", window] if window else []
    command("xdotool", "mousemove", *args, x, y)
    time.sleep(.15)


def click(x, y, window=None):
    mouse(x, y, window)
    command("xdotool", "mousedown", 1)
    time.sleep(.12)
    command("xdotool", "mouseup", 1)
    time.sleep(.6)


def key(name, delay=1):
    command("xdotool", "key", name)
    time.sleep(delay)


def focus(title):
    windows = command("xdotool", "search", "--sync", "--onlyvisible", "--name", title, timeout=30)
    window = windows.decode().splitlines()[0]
    command("xdotool", "windowfocus", window)
    return window


def capture(path):
    # The game runs in an 800x600 Wine desktop at the top left of Xvfb.
    # Leave the launcher and the unused part of the display out of captures.
    command("magick", "import", "-silent", "-window", "root", "-crop", "800x600+0+0",
            "-strip", path)


def sample():
    # Sample the 800x550 playfield, excluding the moving cursor's status
    # line, the rest of the virtual screen and the launcher behind it.
    pixels = command("magick", "import", "-silent", "-window", "root", "-depth", 8, "rgb:-")
    require(len(pixels) == 1240 * 850 * 3, "Unexpected Xvfb screen format")
    # Each RGB pixel occupies three bytes. Sample every fourth pixel and row.
    stride = 1240 * 3
    return b"".join(pixels[row * stride:row * stride + 800 * 3:12] for row in range(0, 550, 4))


def changed(a, b):
    return sum(abs(x - y) > 24 for x, y in zip(a, b)) / len(a)


def portrait_sheet(archive):
    # Read the expected frame independently of the game's resource search.
    with archive.open("rb") as f:
        magic, _, count = struct.unpack("<4sII", f.read(12))
        require(magic == b"LOD\0" and count <= 100000, f"Bad LOD archive {archive}")
        f.seek(92)
        for _ in range(count):
            name, offset, size, _, packed = struct.unpack("<16sIIII", f.read(32))
            if name.split(b"\0", 1)[0].lower() != b"twcrport.def":
                continue
            require(max(size, packed) <= 8 * 1024 * 1024, "Unexpected portrait table size")
            f.seek(offset)
            data = f.read(packed or size)
            if packed:
                data = zlib.decompressobj().decompress(data, size + 1)
            require(len(data) == size, f"Truncated portrait table in {archive}")
            return data
    raise RuntimeError(f"No TwCrPort.def in {archive}")


def check_portrait(archive, unit, image):
    data = portrait_sheet(archive)
    # Complete and WoG use a single group, with two frames before unit 0.
    # Header + RGB palette + group header, then 13-byte names and offsets.
    require(struct.unpack_from("<4I", data) == (71, 58, 64, 1), "Unexpected portrait format")
    count, = struct.unpack_from("<I", data, 16 + 768 + 4)
    require(0 <= unit < count - 2, f"Missing portrait for creature {unit}")
    frame, = struct.unpack_from("<I", data, 800 + 13 * count + 4 * (unit + 2))
    header = struct.unpack_from("<8I", data, frame)
    require(header[1:] == (1, 58, 64, 58, 64, 0, 0), f"Unexpected portrait frame {unit}")
    body = frame + 32
    # TQuickCreatureWindow starts at (96,0) for this map click. Its icon
    # is at (99,26) within that window. Compare all opaque pixels.
    actual = command("magick", image, "-crop", "58x64+195+26", "-depth", 8, "rgb:-")
    require(len(actual) == 58 * 64 * 3, "Unexpected popup crop size")
    compared = 0
    for y in range(64):
        pos = body + struct.unpack_from("<I", data, body + y * 4)[0]
        row = bytearray()
        while len(row) < 58:
            color, length = struct.unpack_from("<BB", data, pos)
            pos += 2
            length += 1
            if color == 255:
                require(pos + length <= len(data), "Truncated literal in portrait")
                row.extend(data[pos:pos + length])
                pos += length
            else:
                row.extend([color] * length)
        require(len(row) == 58, "Bad portrait row length")
        for x, color in enumerate(row):
            if color < 8:  # Transparent and shadow pixels depend on the dialog beneath.
                continue
            src, dst = 16 + color * 3, (y * 58 + x) * 3
            # The game reduces each channel to five or six bits before display.
            require(all(abs(data[src + c] - actual[dst + c]) <= 7 for c in range(3)),
                    f"Wrong portrait for creature {unit} at ({x},{y}) in {image}")
            compared += 1
    require(compared > 0, f"Empty portrait for creature {unit}")
    print(f"Creature {unit} matched {compared} portrait pixels in {archive.name}", flush=True)


def popup(x, y, path):
    mouse(x, y)
    time.sleep(.4)
    before = sample()
    command("xdotool", "mousedown", 3)
    try:
        time.sleep(.8)
        opened = sample()
        capture(path)
    finally:
        command("xdotool", "mouseup", 3)
    time.sleep(.7)
    closed = sample()
    delta = changed(before, opened)
    require(delta > .04 and changed(before, closed) < delta / 2,
            f"Right-click did not open and dismiss a popup at {x},{y} ({path}, changed {delta:.2f})")


@contextmanager
def playing(app, preset, output):
    with (output / "game.log").open("ab") as log:
        proc = sp.Popen([app / "Play.sh"], stdout=log, stderr=log)
        try:
            launcher = focus("ERA Launcher")
            time.sleep(1)
            if preset is not None:
                click(PRESETS[preset], 52, launcher)
            click(113, 590, launcher)
            focus("Heroes of Might and Magic III")
            time.sleep(5)
            yield
        except BaseException:
            # Startup errors may be outside the game window.
            command("magick", "import", "-silent", "-window", "root", output / "failed.png")
            raise
        finally:
            # The outer process always creates a private Wine prefix and
            # display. Never close windows in the caller's Wine session.
            proc.terminate()
            try:
                proc.wait(timeout=5)
            except sp.TimeoutExpired:
                proc.kill()
                proc.wait()
            command("wineserver", "-k")
            command("wineserver", "-w")


def intro_ready(pixels):
    # sample() returns one red value for each 4x4 patch of the playfield.
    def red(x, y):
        return pixels[(y // 4) * 200 + x // 4]

    return (red(4, 4) > 160 and red(596, 4) > 160 and red(180, 180) < 12 and
            red(620, 180) < 12 and red(180, 204) < 12 and red(368, 368) > 96)


def select_entry():
    # The submenu fades in and discards input during the transition.
    # This point selects Single Scenario and is inert on the picker.
    time.sleep(1)
    click(625, 48)
    retry = time.monotonic() + 2
    # Creating the list can take longer than the menu transition. Wait
    # for the gold Begin and Back buttons below the blue scenario details.
    deadline = time.monotonic() + 35
    while True:
        pixels = sample()
        gold = sum(pixels[(y // 4) * 200 + x // 4] > 170
                   for y in range(536, 549, 4) for x in range(420, 748, 4))
        if gold > 200 and pixels[(332 // 4) * 200 + 500 // 4] < 60:
            break
        require(time.monotonic() < deadline, "Scenario picker did not become ready")
        if time.monotonic() >= retry:
            click(625, 48)
            retry = time.monotonic() + 2
        time.sleep(.25)
    time.sleep(.25)
    click(486, 551)  # Begin with the only map or save


def new_scenario(out):
    click(632, 73)   # New Game
    select_entry()
    # The scenario intro has a black inner border and an illuminated OK
    # button. Wait for it before pressing Enter, even on a cold Wine start.
    deadline = time.monotonic() + 35
    while not intro_ready(sample()):
        require(time.monotonic() < deadline, "Scenario introduction did not appear")
        time.sleep(.25)
    key("Return", 3)
    capture(out / "day-one.png")


def first_turn(out):
    new_scenario(out)
    popup(238, 150, out / "neutral.png")
    popup(637, 485, out / "army.png")
    click(305, 343)  # Set a path to the ore and walk it
    click(305, 343)
    time.sleep(2)
    capture(out / "ore.png")
    key("Return")
    key("Escape")


def open_fort_panel(x, y, border_y, name):
    # The Fort and Recruit Goblins each draw a bright horizontal rule
    # at a different height. Click only until the expected panel appears.
    deadline = time.monotonic() + 20
    retry = 0
    start = (border_y // 4) * 200
    while True:
        pixels = sample()
        if sum(v > 153 for v in pixels[start + 148 // 4:start + 620 // 4]) > 105:
            time.sleep(.25)
            return
        require(time.monotonic() < deadline, f"{name} did not open")
        if time.monotonic() >= retry:
            click(x, y)
            retry = time.monotonic() + 2
        time.sleep(.25)


def recruit(out, saved_map):
    click(641, 187)  # Load Game
    select_entry()
    # The loading bar can still be active long after a fast reload would
    # have finished. Wait for the saved map to reappear before selecting Oslo.
    deadline = time.monotonic() + 35
    while changed(saved_map, sample()) > .2:
        require(time.monotonic() < deadline, "Adventure map did not return after reload")
        time.sleep(.25)
    time.sleep(.4)
    capture(out / "restored.png")
    click(766, 226)
    click(766, 226)  # Oslo
    time.sleep(2)
    open_fort_panel(493, 194, 148, "Fort")
    open_fort_panel(76, 84, 384, "Recruit Goblins")
    click(301, 344)  # Maximum
    capture(out / "purchase.png")
    click(380, 345)
    key("Escape")
    capture(out / "garrison.png")
    key("Escape")


def end_turn(out, number):
    key("e")
    key("Return", 15)
    focus("Heroes of Might and Magic III")
    capture(out / f"day-two-{number}.png")


def windows(path):
    return "Z:" + str(path).replace("/", "\\")


def snapshot(profile, day, out, number):
    # Quick Savings uses the weekday. The other presets overwrite AUTOSAVE.
    quick = profile / "Games" / f"{day}_End.GM1"
    source = quick if quick.exists() else profile / "Games" / "AUTOSAVE.GM1"
    require(source.is_file(), f"Missing end-of-turn save for day {day}")
    shutil.copyfile(source, out / f"turn-{number}.GM1")


def inspect(probe, profile, out, number):
    # Inspect the copy, so neither the reader's lock nor its diagnostics
    # interfere with the next launcher session or mask a runtime failure.
    reader = profile.parent.parent / "reader"
    games = reader / "Games"
    games.mkdir(parents=True, exist_ok=True)
    if (profile / "era.cfg").exists():
        shutil.copyfile(profile / "era.cfg", reader / "era.cfg")
    slot = f"turn-{number}.GM1"
    shutil.copyfile(out / slot, games / slot)
    env = dict(os.environ, H3ERA_PROFILE=windows(reader))
    env["H3ERA_RESOURCES"] = windows(env["H3ERA_RESOURCES"])
    data = command("wine", probe, "--check-save", slot, timeout=40,
                   cwd=env["H3ERA_ASSETS_DIR"], env=env).decode("utf-8", "replace")
    (out / f"turn-{number}.txt").write_text(data)
    return dict(line.split("=", 1) for line in data.splitlines() if "=" in line)


def numbers(state, name):
    return list(map(int, state[name].split(",")))


def coverage(directory, out, name, enabled):
    log = directory / "era.log"
    modules, calls, changes = set(), set(), set()
    if log.exists():
        shutil.copyfile(log, out / f"{name}-era.log")
        for line in log.read_text(errors="replace").splitlines():
            if line in enabled:
                modules.add(line)
                continue
            fields = line.split()
            require(len(fields) == 3 and fields[0] in ("called", "changed")
                    and fields[1].startswith("on") and fields[2] in enabled,
                    f"Unexpected {name} log entry: {line}")
            kind, event, module = fields
            calls.add((module, event))
            if kind == "changed":
                changes.add((module, event))
    require(modules == enabled, f"Missing {name} modules: {enabled - modules}")
    summary = ["module\tevent\tresult"]
    for module, event in sorted(calls):
        result = "changed" if (module, event) in changes else "unchanged"
        summary.append(f"{module}\t{event}\t{result}")
    (out / f"{name}-handlers.tsv").write_text("\n".join(summary) + "\n")
    return calls, changes


def play(args, preset):
    out = args.output / preset.replace(" ", "-")
    out.mkdir()
    home = Path(os.environ["HOME"]) / out.name
    os.environ["H3ERA_HOME"] = str(home)
    with playing(args.app, preset, out):
        first_turn(out)
        saved_map = sample()
        end_turn(out, 1)
    config = json.loads((home / "launcher.json").read_text())
    selected = config["profiles"][config["active"]]
    require(selected["name"] == preset, f"Wrong profile selected for {preset}")
    profile, = (home / "profiles").iterdir()
    snapshot(profile, 1, out, 1)
    initial = inspect(args.probe, profile, out, 1)
    require(initial["date"] == "1,1,1" and initial["player"] == "0", "Wrong turn in first save")
    require(int(initial["advanced"]) == (preset == "Advanced Classes"), "Wrong class mode")
    require(numbers(initial, "hero0")[1:4] == [84, 35, 0] and numbers(initial, "stock")[2] >= 25,
            "The hero did not collect the ore")
    require(int(initial["monsters"]) > 0, "Empty map")
    # The first click is two squares west and four north of Oslo.
    unit, _ = numbers(initial, "monster.82.30.0")
    if args.test_creature is not None:
        require(unit == args.test_creature, f"Expected creature {args.test_creature}, found {unit}")
    archive = args.resources / "Mods/WoG/Data/hmm35wog.pac"
    if preset == "Vanilla":
        data = Path(os.environ["H3ERA_ASSETS_DIR"]) / "Data"
        archive, = (p for p in data.iterdir() if p.name.casefold() == "h3ab_spr.lod")
    check_portrait(archive, unit, out / "neutral.png")
    with playing(args.app, preset, out):
        recruit(out, saved_map)
        end_turn(out, 2)
        snapshot(profile, 1, out, 2)
        days = range(2, 9 if args.week else 3)
        for day in days:
            key("e")
            key("Return", 10 if day < days[-1] else 5)
            snapshot(profile, (day - 1) % 7 + 1, out, day + 1)
            if day == 7:
                capture(out / "next-week.png")
                key("Return", 2)  # Dismiss the weekly growth announcement
    final = inspect(args.probe, profile, out, 2)
    require(initial["hero0"] == final["hero0"] and initial["hero0.army"] == final["hero0.army"],
            "Unexpected change to the wandering hero on reload")
    for field in ("mode", "date", "player", "advanced", "monsters", "expanded"):
        require(initial[field] == final[field], f"{field} changed on reload")
    stock = numbers(initial, "stock")
    quantity = numbers(initial, "town0")[3]
    stock[6] -= 40 * quantity
    require(quantity > 0 and numbers(final, "town0")[3] == 0, "Goblin supply was not exhausted")
    require(f"84:{quantity}" in final["town0.army"].split(","), "Missing recruited Goblins")
    require(numbers(final, "stock") == stock, "Purchase changed the wrong resource or cost")
    previous = final
    for day in days:
        state = inspect(args.probe, profile, out, day + 1)
        date = [1, (day - 1) // 7 + 1, (day - 1) % 7 + 1]
        require(numbers(state, "date") == date and state["player"] == "0",
                f"Expected human turn {day}, got {state['date']} for player {state['player']}")
        require(state["town0.army"] == final["town0.army"], f"Garrison changed on day {day}")
        require(numbers(state, "stock")[6] >= numbers(previous, "stock")[6] + 500,
                f"Missing Village Hall income on day {day}")
        require(numbers(state, "hero0")[:4] == numbers(final, "hero0")[:4],
                f"Hero changed or moved without orders on day {day}")
        effect, monday = numbers(state, "magicWeek")
        if preset == "Advanced Classes" and day == 8:
            require(0 <= effect <= 46 and monday == day, "Missing or stale magic week")
        else:
            require(effect == monday == 0, f"Unexpected magic week on day {day}")
        supply = numbers(state, "town0")[3]
        require(supply == 0 if day <= 7 else supply > 0, f"Unexpected Goblin growth on day {day}")
        previous = state
    require(numbers(previous, "hero0")[4] > numbers(final, "hero0")[4],
            "Daily movement did not refresh")
    enabled = {name for name, _ in selected["entries"]}
    calls, changes = coverage(profile, out, "game", enabled)
    coverage(home / "reader", out, "reader", enabled)
    for module, event in (("quick_savings", "onSave"), ("wog_world", "onWorldChange"),
                          ("advanced_classes", "onScenario")):
        if module in enabled:
            require((module, event) in changes, f"{module} did not change {event} in {preset}")
    print(f"{preset} passed through day {days[-1]} with {initial['monsters']} neutral stacks, "
          f"{quantity} recruits, {len(calls)} handlers called and {len(changes)} changing results",
          flush=True)


def check_choices(image, count):
    """Check the visible English choice rows without assuming a fixed panel size."""
    pixels = command("magick", image, "-depth", 8, "rgb:-")
    require(len(pixels) == 800 * 600 * 3, f"Unexpected game window in {image}")
    # iOk6432.def has a light 63-pixel top edge and a dark bottom edge.
    # The cancel button is centered at x=400 and uses a different sprite.
    red = pixels[::3]
    buttons = []
    for edge in re.finditer(rb"[\x90-\xff]{63}[\x00-\x5f]", red):
        top = edge.start()
        y, x = divmod(top, 800)
        bottom = top + 31 * 800
        if 130 <= x < 368 and 60 <= y < 540 and max(red[bottom:bottom + 64]) < 48:
            buttons.append((x, y))
    require(len(buttons) == count and len({x for x, _ in buttons}) == 1,
            f"Expected one column of {count} checkmarks in {image}, found {buttons}")

    # The longest label should end opposite the left edge of the buttons.
    # Allow for the first and last glyphs' bearings and descenders.
    right = 0
    for x, y in buttons:
        ink = [(u, v) for v in range(y, y + 32) for u in range(x + 64, 800 - x + 5)
               if min(pixels[3 * (800 * v + u):3 * (800 * v + u + 1)]) > 200]
        require(ink, f"Missing label beside checkmark at {x},{y} in {image}")
        xs, ys = zip(*ink)
        gap = min(xs) - (x + 64)
        require(10 <= gap <= 15, f"Gap of {gap}px beside checkmark at {x},{y} in {image}")
        require(abs((min(ys) + max(ys) + 1) / 2 - (y + 16)) <= 3,
                f"Label does not line up with checkmark at {x},{y} in {image}")
        right = max(right, max(xs) + 1)
    require(abs(buttons[0][0] + right - 800) <= 5, f"Off-center choices in {image}")
    return [(x + 32, y + 16) for x, y in buttons]


def rename_town(out):
    def region(rect):
        return command("magick", "import", "-silent", "-window", "root",
                       "-crop", rect, "-depth", 8, "rgb:-")

    # The town caption is below the animated panorama. Keep the pointer
    # outside both the caption and the entry field for the comparisons.
    caption = "147x20+85+387"
    field = "380x28+210+294"
    old = region(caption)
    click(101, 397)
    mouse(715, 272)
    blank = region(field)
    command("xdotool", "type", "--delay", 110, "Bergen")
    time.sleep(.5)
    capture(out / "rename.png")
    require(changed(blank, region(field)) > .01, "Rename town did not display typed text")
    key("Return")
    capture(out / "renamed.png")
    require(changed(old, region(caption)) > .04, "Town name did not update after confirmation")


def hero_menus(out, adventure):
    click(637, 222)
    click(637, 222)  # Open the selected hero on the adventure map
    mouse(715, 272)
    time.sleep(.5)
    hero = sample()
    capture(out / "hero.png")
    require(changed(hero, adventure) > .3, "Hero screen did not open")
    key("w")
    capture(out / "class-points.png")
    require(changed(hero, sample()) > .08, "Class points did not open")
    key("Return")
    require(changed(hero, sample()) < .05, "Class points did not close")
    key("e")
    capture(out / "training.png")
    check_choices(out / "training.png", 3)
    key("2")  # Equipment
    capture(out / "equipment.png")
    check_choices(out / "equipment.png", 2)
    key("Escape")
    require(changed(hero, sample()) < .05, "Commander equipment did not close")
    key("Escape")
    require(changed(adventure, sample()) < .1, "Hero screen did not close")


def play_menus(args):
    out = args.output / "Menus"
    out.mkdir()
    home = Path(os.environ["HOME"]) / out.name
    home.mkdir()
    os.environ["H3ERA_HOME"] = str(home)
    # This profile exercises optional shortcuts that the presets do not enable.
    entries = [["advanced_classes", 9], ["gem_town", 1], ["trainer_tile_hint", 0],
               ["trainer", 1], ["quick_savings", 1], ["wog_rename_town", 1],
               ["wog_commanders", 1]]
    settings = dict(active=0, game=str(args.app), assets=os.environ["H3ERA_ASSETS_DIR"],
                    wine="wine", wine_display="desktop",
                    profiles=[dict(id=1, name="Menus", entries=entries)])
    (home / "launcher.json").write_text(json.dumps(settings))
    with playing(args.app, None, out):
        new_scenario(out)
        profile, = (home / "profiles").iterdir()
        key("s", 2)
        adventure = sample()
        hero_menus(out, adventure)
        key("alt+F2", 2)
        capture(out / "roster.png")
        roster = sample()
        check_choices(out / "roster.png", 8)
        shutil.copyfile(profile / "Games" / "1.GM1", out / "turn-0.GM1")
        key("8")
        capture(out / "more.png")
        more = sample()
        check_choices(out / "more.png", 8)
        require(changed(roster, more) > .006,
                "The eighth entry did not open More options")
        key("Escape")
        require(changed(adventure, sample()) < .1, "Trainer roster did not close")
        click(766, 226)
        click(766, 226)  # Enter Oslo before its visiting hero moves
        time.sleep(2)
        rename_town(out)
        key("grave")
        capture(out / "commands.png")
        commands = check_choices(out / "commands.png", 3)
        x, y = commands[2]
        popup(x + 60, y, out / "market-help.png")  # Right-click the label
        mouse(715, 272)
        key("3")  # Time Market
        key("1")  # First known skill
        capture(out / "market.png")
        offer = sample()
        buttons = check_choices(out / "market.png", 2)
        click(*buttons[0])  # One attempt using the visible checkmark
        capture(out / "paid.png")
        # Forgetting the last rank replaces the offer with an OK-only
        # message. Otherwise the same dialog offers another attempt.
        key("Return" if changed(offer, sample()) > .1 else "Escape")
        key("Escape")
        require(changed(adventure, sample()) < .1, "Town did not close after one attempt")
        end_turn(out, 1)
    enabled = {name for name, _ in entries}
    _, changes = coverage(profile, out, "game", enabled)
    expected = {("advanced_classes", "onOfficerCareer"), ("wog_commanders", "onCommanderStats"),
                ("trainer", "onScreenInput"), ("trainer", "onEditDialog"),
                ("gem_town", "onScreenInput"), ("quick_savings", "onSave"),
                ("advanced_classes", "onTownMenu"), ("advanced_classes", "onTownCommand"),
                ("advanced_classes", "onTimeMarket"), ("wog_rename_town", "onRename")}
    require(expected <= changes, f"Missing menu actions: {expected - changes}")
    snapshot(profile, 1, out, 1)
    before, after = [inspect(args.probe, profile, out, i) for i in (0, 1)]
    require(before["date"] == after["date"] == "1,1,1", "Unexpected day after town visit")
    stock = numbers(before, "stock")
    stock[6] -= 1000
    require(numbers(after, "stock") == stock, "Time Market charged the wrong amount")
    coverage(home / "reader", out, "reader", enabled)
    print("Menus passed with 26 aligned choices, a WoG town rename and one 1,000-gold attempt", flush=True)


def creature_fixture(args, root):
    # Exercise the real map conversion and sprite lookup with a known guard.
    # Only the temporary copy has a deterministic wandering monster choice.
    era = Path(__file__).resolve().parents[1]
    scripts = root / "scripts"
    scripts.mkdir()
    for path in (era / "scripts").glob("*.luau"):
        shutil.copyfile(path, scripts / path.name)
    world = scripts / "wog_world.luau"
    original = world.read_text(encoding="utf-8")
    (scripts / "world_rules.luau").write_text(
        original.replace("--!strict\n", "--!strict\n--@library\n", 1), encoding="utf-8")
    world.write_text(f"""--!strict
--@setting 127
local api = require("./api")
local rules = require("./world_rules")
local function change(e: api.WorldChange, r: api.WorldChangeResult, setting: number)
    if e.object == 54 then
        r.action, r.target, r.count = "unit", {args.test_creature}, math.max(1, e.count)
    else
        rules.onWorldChange(e, r, setting)
    end
end
return {{onWorldPlan=rules.onWorldPlan, onWorldChange=change,
        onMapOptions=rules.onMapOptions, onArtifact=rules.onArtifact}}
""", encoding="utf-8")
    app = root / "fixture"
    app.mkdir()
    for file in ("H3ERA.EXE", "EraLuau.dll", "Play.sh", "era-launcher"):
        shutil.copy2(args.app / file, app / file)
    args.probe = Path(shutil.copy2(args.probe, app / "EraIntegration.exe"))
    sp.run([sys.executable, era / "pack.py", "--source", scripts, "--output", app / "era.pack"],
           check=True, timeout=120)
    args.app = app
    os.environ["H3ERA_GAME_DIR"] = str(app)
    print(f"Test-only WoG placement with creature {args.test_creature}", flush=True)


def isolated(args):
    # Only the subprocess started under xvfb-run reaches this point.
    root = Path(os.environ["HOME"])
    require(Path(os.environ["WINEPREFIX"]) == root / "wine" and not (root / "wine").exists(),
            "Expected a new private Wine prefix")
    if args.test_creature is not None:
        creature_fixture(args, root)
    stage_media(args.assets, root / "media")
    (root / "alsa.conf").write_text("pcm.!default { type null }\nctl.!default { type null }\n")
    # ReadPrefsFromRegistry uses Music Volume as its first-run marker.
    # An empty prefix otherwise plays the unskippable publisher logos.
    settings = {"Music Volume": 0, "Sound Volume": 0, "First Time": 0, "Show Intro": 0,
                "Main Game Full Screen": 1, "Move Reminder": 1, "Autosave": 1,
                "Walk Speed": 2, "Computer Walk Speed": 3, "Show Route": 1}
    prefs = root / "display.reg"
    prefs.write_text("REGEDIT4\n\n[HKEY_CURRENT_USER\\Software\\H3ERA]\n" +
                     "".join(f'"{key}"=dword:{value:08x}\n' for key, value in settings.items()))
    command("wine", "regedit", "/S", prefs, timeout=90)
    if args.menus:
        play_menus(args)
        return
    for preset in dict.fromkeys(args.preset or PRESETS):
        print(f"Playing {preset}", flush=True)
        play(args, preset)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("app", "assets", "resources", "probe", "output"):
        parser.add_argument("--" + name, type=lambda s: Path(s).resolve(), required=True)
    parser.add_argument("--preset", action="append", choices=PRESETS)
    parser.add_argument("--menus", action="store_true", help="Test the optional Trainer and town menus")
    parser.add_argument("--week", action="store_true", help="Continue through the first weekly growth")
    parser.add_argument("--test-creature", choices=(173, 196), type=int,
                        help="Use a temporary WoG placement rule to reproduce an expansion popup")
    args = parser.parse_args()
    if args.menus and (args.week or args.test_creature is not None or args.preset):
        parser.error("--menus uses its own profile and a single turn")
    if args.test_creature is not None:
        if args.preset and args.preset != ["WoG"]:
            parser.error("--test-creature requires the WoG preset")
        args.preset = ["WoG"]
    if os.environ.get("_ERA_PRIVATE_DISPLAY") == os.environ["HOME"]:
        isolated(args)
        return
    for tool in ("xvfb-run", "magick", "xdotool", "wine", "wineserver"):
        require(shutil.which(tool), f"{tool} missing from PATH")
    for path in (args.app / "Play.sh", args.probe, args.resources / "Mods/WoG/Data/hmm35wog.pac"):
        require(path.is_file(), f"Missing {path}")
    for file in ("EraLuau.dll", "era.pack"):
        require((args.probe.parent / file).read_bytes() == (args.app / file).read_bytes(),
                f"Different {file} in probe and game")
    args.output.mkdir(parents=True)
    with tempfile.TemporaryDirectory(prefix="era-play-") as tmp:
        root = Path(tmp)
        runtime = root / "runtime"
        runtime.mkdir(mode=0o700)
        env = dict(os.environ)
        for name in ("DISPLAY", "WAYLAND_DISPLAY", "DBUS_SESSION_BUS_ADDRESS", "H3ERA_PROFILE",
                     "XDG_DATA_HOME", "XDG_CONFIG_HOME", "XDG_CACHE_HOME", "WINEARCH"):
            env.pop(name, None)
        env.update(HOME=tmp, XDG_RUNTIME_DIR=str(runtime), WINEPREFIX=str(root / "wine"),
                   H3ERA_TRACE_EVENTS="1",
                   WINEDLLOVERRIDES="winemenubuilder.exe=d;mscoree,mshtml=d", WINEDEBUG="-all,err+all",
                   ALSA_CONFIG_PATH=str(root / "alsa.conf"), H3ERA_GAME_DIR=str(args.app),
                   H3ERA_ASSETS_DIR=str(root / "media"), H3ERA_RESOURCES=str(args.resources))
        env["_ERA_PRIVATE_DISPLAY"] = tmp
        try:
            sp.run(["xvfb-run", "-a", "-s", "-screen 0 1240x850x24 -nolisten tcp",
                    sys.executable, str(Path(__file__).resolve()), *sys.argv[1:]], env=env, check=True)
        finally:
            sp.run(["wineserver", "-k"], env=env, timeout=15)


if __name__ == "__main__":
    main()

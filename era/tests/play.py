"""Play and reload a short English Complete scenario through the Linux launcher."""
import argparse
from contextlib import contextmanager
import json
import os
from pathlib import Path
import shutil
import struct
import subprocess as sp
import sys
import tempfile
import time
import traceback
import zipfile
import zlib


# English Complete at 800x600. Only this one map is exposed to the picker.
MAP = "A Viking We Shall Go Allied.h3m"
TABS = {"Vanilla": 164, "ERA": 254, "WoG": 344, "Advanced Classes": 432}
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


def def_portrait(archive, unit):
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
            src = 16 + color * 3
            yield y * 58 + x, data[src:src + 3]


def png_portrait(data):
    require(len(data) >= 33 and data.startswith(b"\x89PNG\r\n\x1a\n") and
            struct.unpack_from(">II", data, 16) == (58, 64), "Unexpected PNG portrait size")
    pixels = sp.check_output(["magick", "png:-", "-depth", "8", "rgba:-"], input=data, timeout=15)
    require(len(pixels) == 58 * 64 * 4, "Unexpected decoded portrait size")
    # ModPicture::Draw uses a 256ths blend for PNGs with an alpha channel
    # or a transparency key. At alpha 255 the background contribution is zero.
    blend = data[25] >= 4 or b"tRNS" in data.partition(b"IDAT")[0]
    for i in range(0, len(pixels), 4):
        if pixels[i + 3] == 255:
            rgb = pixels[i:i + 3]
            if blend:
                rgb = bytes(c * 255 // 256 for c in rgb)
            yield i // 4, rgb


def portrait_frame(resources, unit):
    if resources is None:
        data = Path(os.environ["H3ERA_ASSETS_DIR"]) / "Data"
        archive, = (p for p in data.iterdir() if p.name.casefold() == "h3ab_spr.lod")
        return archive, def_portrait(archive, unit)

    # The private media directory contains only Complete. In the supplied
    # payload these two ZIPs replace individual frames at draw time, even
    # when the DEF comes from a different mod. Ignore backup PNG names.
    modules = resources / "Mods"
    frame = f"data/defs/twcrport.def/0_{unit + 2}.png"
    for path in ("WoG Fix Lite/Data/WogGraphicFix.zip", "WoG Scripts/Data/wog scripts.zip"):
        archive = modules / path
        if archive.is_file():
            with zipfile.ZipFile(archive) as pictures:
                for item in pictures.infolist():
                    if item.filename.replace("\\", "/").casefold() == frame:
                        require(item.file_size <= 1024 * 1024, "Unexpected portrait PNG length")
                        return archive, png_portrait(pictures.read(item))
    archive = modules / "WoG Fix Lite/Data/WF_creatures.pac"
    if not archive.is_file():
        archive = modules / "WoG/Data/hmm35wog.pac"
    return archive, def_portrait(archive, unit)


def check_portrait(resources, unit, image):
    archive, expected = portrait_frame(resources, unit)
    # TQuickCreatureWindow starts at (96,0) for this map click. Its icon
    # is at (99,26) within that window. Compare all opaque pixels.
    actual = command("magick", image, "-crop", "58x64+195+26", "-depth", 8, "rgb:-")
    require(len(actual) == 58 * 64 * 3, "Unexpected popup crop size")
    compared = 0
    for index, rgb in expected:
        # The game reduces each channel to five or six bits before display.
        require(all(abs(rgb[c] - actual[index * 3 + c]) <= 7 for c in range(3)),
                f"Wrong portrait for creature {unit} at ({index % 58},{index // 58}) "
                f"in {image} against {archive.name}")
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
            click(TABS[preset], 52, launcher)
            click(113, 590, launcher)
            focus("Heroes of Might and Magic III")
            if preset == "Vanilla":
                time.sleep(5)
            else:
                scripted_menu(output)
            yield
        except BaseException:
            # Startup errors may be outside the game window. If the screen
            # capture itself failed, keep the original exception.
            try:
                command("magick", "import", "-silent", "-window", "root", output / "failed.png")
            except (OSError, sp.SubprocessError) as error:
                print(f"Cannot capture failed screen: {error}", file=sys.stderr)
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


def red(pixels, x, y):
    # sample() returns one red value for each 4x4 patch of the playfield.
    return pixels[(y // 4) * 200 + x // 4]


def wait_for(name, visible):
    deadline = time.monotonic() + 35
    while True:
        pixels = sample()
        if visible(pixels):
            return pixels
        require(time.monotonic() < deadline, f"{name} did not appear")
        time.sleep(.25)


def framed(pixels, left, top, right, bottom):
    # The English message boxes have black inner edges and a gold bevel.
    return (red(pixels, left, 260) < 12 and red(pixels, right, 340) < 12 and
            red(pixels, 296, top) < 12 and red(pixels, 504, bottom) < 12 and
            red(pixels, left + 8, 300) > 125)


def notice(pixels):
    # Class greetings, forecasts and growth notices use centered
    # frames of different sizes. Find the tick on their single OK button.
    for height in range(192, 449, 64):
        bottom = 300 + height // 2
        if red(pixels, 400, bottom - 44) <= 180 or red(pixels, 396, bottom - 40) <= 180:
            continue
        # "Nothing special this week" fits a 256x320 forecast.
        for width in range(256, 641, 64):
            if framed(pixels, 404 - width // 2, 604 - bottom, 396 + width // 2, bottom - 4):
                return True
    return False


def queue_notice(pixels):
    # Central 320x192 frame and the tick of its one OK button.
    return (framed(pixels, 244, 208, 556, 392) and red(pixels, 400, 352) > 180 and
            red(pixels, 396, 356) > 180)


def scripted_menu(out):
    def ready(pixels):
        # The New Game and Load Game legends lie outside the notifications.
        return (red(pixels, 612, 68) < 20 and red(pixels, 652, 72) < 24 and
                red(pixels, 616, 184) > 200 and red(pixels, 648, 180) > 110)

    # At 800x600 BattleQueue warns on every launch with BQframes.def.
    # It is an optional resource. Never send Return to an unknown dialog.
    wait_for("ERA main menu", ready)
    time.sleep(.5)
    if queue_notice(sample()):
        capture(out / ("queue-reload.png" if (out / "queue.png").exists() else "queue.png"))
        click(400, 350)
        wait_for("Main menu after BattleQueue notice", lambda p: ready(p) and not queue_notice(p))


def intro_ready(pixels):
    # The Viking introduction sits over the adventure map. The original
    # 448px dialog and the ERA 320x256 version share the same center.
    if red(pixels, 4, 4) <= 160 or red(pixels, 596, 4) <= 160:
        return False
    if framed(pixels, 244, 176, 556, 424):
        return red(pixels, 400, 384) > 180 and red(pixels, 396, 388) > 180
    return (red(pixels, 180, 180) < 12 and red(pixels, 620, 180) < 12 and
            red(pixels, 180, 204) < 12 and red(pixels, 368, 368) > 96)


def class_setup(out):
    # The first visit of a fresh profile shows two class introductions.
    previous = None
    for number in (1, 2):
        def welcome(pixels):
            return notice(pixels) and (previous is None or changed(previous, pixels) > .01)

        previous = wait_for(f"Advanced Classes greeting {number}", welcome)
        capture(out / f"welcome-{number}.png")
        key("Return")

    def template(pixels):
        return framed(pixels, 180, 56, 620, 544) and red(pixels, 556, 520) > 150

    def options(pixels):
        # The optional class templates use GameOp.txt window 271. Without
        # them the game opens a ten-row checkbox list in RowsWindow.
        return template(pixels) or (
            red(pixels, 184, 124) < 12 and red(pixels, 604, 340) < 12 and
            red(pixels, 616, 476) > 180 and red(pixels, 404, 460) > 180 and
            red(pixels, 400, 464) > 180)

    pixels = wait_for("Advanced Classes options", options)
    capture(out / "class-options.png")
    if template(pixels):
        click(400, 485)  # Play
    else:
        key("Return")


def select_entry(rules=None):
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
    if rules:
        picker = sample()
        click(680, 115)  # Active rules
        capture(rules / "rule-book.png")
        require(changed(picker, sample()) > .3, "The active rules did not open")
        key("Escape")
        require(changed(picker, sample()) < .03, "The active rules did not close")
    click(486, 551)  # Begin with the only map or save


def first_turn(out, review_rules, advanced):
    click(632, 73)   # New Game
    select_entry(out if review_rules else None)
    if advanced:
        class_setup(out)
    wait_for("Scenario introduction", intro_ready)
    key("Return", 3)
    capture(out / "day-one.png")
    popup(238, 150, out / "neutral.png")
    popup(637, 485, out / "army.png")
    click(305, 343)  # Set a path to the ore or Mithril and walk it
    click(305, 343)
    time.sleep(2)
    capture(out / "ore.png")
    key("Return", 2)
    key("Escape", 2)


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


def end_turn(out, profile, quick, day, number, delay):
    # Quick Savings rotates slots for clicks on End Turn. The E key
    # uses AUTOSAVE. Day eight reuses Monday's slot.
    weekday = (day - 1) % 7 + 1
    # The first human is Red (player 1) on this map.
    slot = f"P1 End {weekday}.GM1" if quick else "AUTOSAVE.GM1"
    source = profile / "Games" / slot
    previous = source.stat().st_mtime_ns if source.exists() else None
    click(711, 372)
    if day == 1:
        capture(out / f"end-turn-{number}.png")
    key("Return", delay)
    focus("Heroes of Might and Magic III")
    if not source.is_file() or source.stat().st_mtime_ns == previous:
        available = sorted(p.name for p in source.parent.glob("*.GM1"))
        raise RuntimeError(f"No fresh {slot} after ending day {day} (found {available})")
    shutil.copyfile(source, out / f"turn-{number}.GM1")
    if day == 1:
        capture(out / f"day-two-{number}.png")


def windows(path):
    return "Z:" + str(path).replace("/", "\\")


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


def saved_rules(state):
    return {entry.split()[0] for entry in state["rules"].split("|")
            if entry and not entry.startswith("#")}


def check_log(directory, out, name, enabled):
    log = directory / "era.log"
    recorded = set()
    if log.exists():
        shutil.copyfile(log, out / f"{name}-era.log")
        for line in log.read_text(errors="replace").splitlines():
            require(line in enabled, f"Unexpected {name} log entry: {line}")
            recorded.add(line)
    require(recorded == enabled, f"Missing {name} rules: {enabled - recorded}")


def compare_loaded(before, after):
    """The data roots and the active profile change. The loaded choices belong to the save."""
    required = {"date", "player", "advanced", "hero0", "hero0.army", "stock", "town0", "town0.army",
                "magicWeek", "expanded", "monsters", "mode", "scriptState", "rules"}
    require(required <= before.keys(), f"Missing checks in reference reader: {sorted(required - before.keys())}")
    for state in (before, after):
        for key in ("profile", "saves", "assets", "resources"):
            state.pop(key, None)
    if before != after:
        fields = [k for k in sorted(before.keys() | after.keys()) if before.get(k) != after.get(k)]
        key = fields[0]
        raise RuntimeError(f"{len(fields)} changed fields. First {key}: {before.get(key)!r} -> {after.get(key)!r}")


def reload_saves(args, preset, home, out):
    source = args.reload / out.name
    require(not (source / "failure.txt").exists(), f"Failed reference run at {source}")
    saves = sorted(source.glob("turn-*.GM1"))
    require(len(saves) >= 3, f"Expected at least three saves under {source}")
    profile = home / "profiles" / "alternate"
    profile.mkdir(parents=True)
    config = profile / "era.cfg"
    alternate = "hero_limit"
    if preset != "Vanilla":
        config.write_text(f"{alternate} 1\n")
    reader = home / "reader"
    for number in range(1, len(saves) + 1):
        turn = f"turn-{number}"
        lines = (source / (turn + ".txt")).read_text().splitlines()
        before = dict(line.split("=", 1) for line in lines if "=" in line)
        require(before.get("mode") == ("vanilla" if preset == "Vanilla" else "modded"),
                f"Wrong profile in {source} {turn}")
        if preset != "Vanilla":
            saved = saved_rules(before)
            require(saved and saved != {alternate}, f"No independent saved rules in {turn}")
        shutil.copyfile(source / (turn + ".GM1"), out / (turn + ".GM1"))
        after = inspect(args.probe, profile, out, number)
        compare_loaded(before, after)
        if preset != "Vanilla":
            require((reader / "era.cfg").read_text() == f"{alternate} 1\n",
                    "Loading a save replaced the launcher profile")
    if (reader / "era.log").exists():
        shutil.copyfile(reader / "era.log", out / "reader-era.log")
    print(f"{preset} restored {len(saves)} saves from {source} with unchanged rules and game state", flush=True)


def ore_display(path):
    # The figure beside the pile icon at the bottom of the 800x600 map.
    data = command("magick", path, "-crop", "36x14+194+579", "-depth", 8, "rgb:-")
    require(len(data) == 36 * 14 * 3, f"Missing ore display in {path}")
    return data


def check_first_pickup(state, ore_changed, enabled):
    require(numbers(state, "hero0")[1:4] == [84, 35, 0], "Hero did not reach the resource")
    ore = numbers(state, "stock")[2]
    bars = numbers(state, "scriptState")[1]
    if bars:
        # Mithril can replace Oslo's starting pile. Of the original 5–10
        # ore, only 5–9 qualify, giving amount // 2 + 1 bars. Starting
        # bonuses can raise the ore balance even without an ore pickup.
        require("mithril" in enabled, "Mithril piles disabled in this save")
        require(3 <= bars <= 5 and not ore_changed and ore >= 20,
                f"Expected Mithril instead of ore, found {bars} bars and {ore} ore")
    else:
        require(ore_changed and ore >= 25, "The hero did not collect the ore")


def training(out, retire):
    click(637, 222)  # Center the map on the hero after leaving town
    adventure = sample()
    click(637, 222)
    mouse(105, 258)
    capture(out / "hero.png")
    hero = sample()
    require(changed(hero, adventure) > .3, "The hero screen did not open")
    if not retire:
        # Tyraxor starts with three stacks of the same kind. The engine
        # must withhold every offer that would leave the party empty.
        click(105, 258)
        capture(out / "cannot-retire.png")
        key("Return")
        require(changed(hero, sample()) < .02, "The only kind of troop could be retired")
        print("Single-species party, checked the last troop restriction", flush=True)
    for confirm in ([False, True] if retire else []):
        click(105, 258)  # Experience icon
        capture(out / ("training.png" if not confirm else "training-again.png"))
        require(changed(hero, sample()) > .04, "No training offers")
        key("1")
        capture(out / ("review.png" if not confirm else "review-again.png"))
        key("Return" if confirm else "Escape")
        capture(out / ("retired.png" if confirm else "declined.png"))
        if not confirm:
            require(changed(hero, sample()) < .02, "Cancel did not return to the same party")
    key("Escape")
    require(changed(adventure, sample()) < .12, "Did not return to the adventure map")


def play(args, preset, home, out):
    with playing(args.app, preset, out):
        config = json.loads((home / "launcher.json").read_text())
        selected = config["profiles"][config["active"]]
        require(selected["name"] == preset, f"Wrong profile selected for {preset}")
        enabled = {name for name, _ in selected["entries"]}
        quick = "quick_savings" in enabled
        profile, = (home / "profiles").iterdir()
        advanced = "advanced_classes" in enabled
        first_turn(out, args.training, advanced)
        saved_map = sample()
        end_turn(out, profile, quick, 1, 1, 15)
    initial = inspect(args.probe, profile, out, 1)
    require(initial["date"] == "1,1,1" and initial["player"] == "0", "Wrong turn in first save")
    saved = saved_rules(initial)
    require(saved == enabled, f"Saved profile differs for {preset}. Changed {saved ^ enabled}")
    require(int(initial["advanced"]) == advanced, "Wrong class mode")
    check_first_pickup(initial, ore_display(out / "day-one.png") != ore_display(out / "ore.png"), enabled)
    require(int(initial["monsters"]) > 0, "Empty map")
    # The first click is two squares west and four north of Oslo.
    unit, _ = numbers(initial, "monster.82.30.0")
    check_portrait(None if preset == "Vanilla" else args.resources, unit, out / "neutral.png")
    original_army = initial["hero0.army"].split(",")
    wage = 0
    if args.training:
        kinds = sorted({int(x.split(":")[0]) for x in original_army} - {-1})
        if len(kinds) > 1:
            for index, slot in enumerate(original_army):
                kind, count = map(int, slot.split(":"))
                if kind == kinds[0]:
                    wage += count
                    original_army[index] = "-1:0"
    with playing(args.app, preset, out):
        recruit(out, saved_map)
        if args.training:
            training(out, wage)
        end_turn(out, profile, quick, 1, 2, 15)
        days = range(2, 9 if args.week else 3)
        for day in days:
            end_turn(out, profile, quick, day, day + 1, 10 if day < days[-1] else 5)
            if day == 7:
                # AI movement can outlast the wait for the save. Do not
                # mistake a new camera position for a change of dialog.
                if advanced:
                    forecast = wait_for("Magic forecast", notice)
                    capture(out / "magic-week.png")
                    key("Return")
                    wait_for("Weekly growth after the forecast",
                             lambda p: notice(p) and changed(forecast, p) > .02)
                else:
                    wait_for("Weekly growth", notice)
                capture(out / "next-week.png")
                key("Return", 2)
                wait_for("Map after weekly growth", lambda p: not notice(p))
    final = inspect(args.probe, profile, out, 2)
    require(initial["hero0"] == final["hero0"] and original_army == final["hero0.army"].split(","),
            "Unexpected change to the wandering hero after reloading or training")
    for field in ("mode", "date", "player", "advanced", "monsters", "expanded"):
        require(initial[field] == final[field], f"{field} changed on reload")
    require(numbers(initial, "scriptState")[1] == numbers(final, "scriptState")[1],
            "Mithril balance changed after reload and recruitment")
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
        require(numbers(state, "stock")[6] >= numbers(previous, "stock")[6] + 500 + wage,
                f"Missing Village Hall income or wages on day {day}")
        require(numbers(state, "hero0")[:4] == numbers(final, "hero0")[:4],
                f"Hero changed or moved without orders on day {day}")
        # Zero is an ordinary week, including in Advanced Classes.
        effect = numbers(state, "magicWeek")[0]
        if advanced and day == 8:
            require(0 <= effect <= 46 and effect not in {23, 24, 25, 26, 27, 28, 43},
                    f"Invalid magic week {effect}")
        else:
            require(effect == 0, f"Unexpected magic week on day {day}")
        supply = numbers(state, "town0")[3]
        require(supply == 0 if day <= 7 else supply > 0, f"Unexpected Goblin growth on day {day}")
        previous = state
    require(numbers(previous, "hero0")[4] > numbers(final, "hero0")[4],
            "Daily movement did not refresh")
    if wage:
        print(f"Retired {wage} troops, checked wages through day {days[-1]}", flush=True)
    require(final["rules"] == initial["rules"], "Saved choices changed after reload")
    check_log(profile, out, "game", enabled)
    check_log(home / "reader", out, "reader", enabled)
    print(f"{preset} passed through day {days[-1]} with {len(enabled)} active rules, "
          f"{initial['monsters']} neutral stacks and {quantity} recruits", flush=True)


def isolated(args):
    # Only the subprocess started under xvfb-run reaches this point.
    root = Path(os.environ["HOME"])
    require(Path(os.environ["WINEPREFIX"]) == root / "wine" and not (root / "wine").exists(),
            "Expected a new private Wine prefix")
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
    failures = []
    for preset in dict.fromkeys(args.preset or TABS):
        print(f"Playing {preset}", flush=True)
        out = args.output / preset.replace(" ", "-")
        out.mkdir()
        home = root / out.name
        home.mkdir()
        os.environ["H3ERA_HOME"] = str(home)
        try:
            if args.reload:
                reload_saves(args, preset, home, out)
            else:
                play(args, preset, home, out)
        except Exception as error:
            # Preserve diagnostics before the private home disappears.
            for path in home.glob("profiles/*/era.*"):
                if path.name in ("era.cfg", "era.log"):
                    shutil.copyfile(path, out / f"game-{path.name}")
            log = home / "reader" / "era.log"
            if log.is_file():
                shutil.copyfile(log, out / "reader-era.log")
            (out / "failure.txt").write_text(traceback.format_exc(), encoding="utf-8")
            print(f"{preset} failed with {error}", file=sys.stderr, flush=True)
            failures.append(preset)
    require(not failures, f"Failed presets {', '.join(failures)}. See each failure.txt under {args.output}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("app", "assets", "resources", "probe", "output"):
        parser.add_argument("--" + name, type=lambda s: Path(s).resolve(), required=True)
    parser.add_argument("--preset", action="append", choices=TABS)
    parser.add_argument("--training", action="store_true", help="Review and retire one stack in WoG")
    parser.add_argument("--week", action="store_true", help="Continue through the first weekly growth")
    parser.add_argument("--reload", type=lambda s: Path(s).resolve(),
                        help="read saves from another play.py output with this build and an alternate profile")
    args = parser.parse_args()
    with (args.app / "era.pack").open("rb") as pack:
        if not pack.readline(128).startswith(b"ERA-LUAU-2 "):
            parser.error("Use an ERA-LUAU-2 rule pack.")
    if args.training:
        if args.reload or (args.preset and args.preset != ["WoG"]):
            parser.error("--training needs the WoG preset and a fresh scenario")
        args.preset = ["WoG"]
    if args.reload and args.week:
        parser.error("--reload uses the existing saves for each requested preset")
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
                   MAGICK_THREAD_LIMIT="1",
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

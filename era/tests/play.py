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
            if preset == "As released":
                click(21, 52, launcher)  # Profiles
                click(902, 224, launcher)  # Fifth card at the default 1024x640
            elif preset is not None:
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


def weekly_notice(pixels):
    # The forecast, Astrologers and WoG creature weeks use centered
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


def garrison_question(pixels):
    # The four radio rows have gold rules between the dark side rails.
    return (red(pixels, 184, 260) < 12 and red(pixels, 604, 340) < 12 and
            red(pixels, 296, 180) > 200 and red(pixels, 504, 332) > 130 and
            red(pixels, 400, 336) > 130)


def class_setup(out):
    previous = None
    for number in (1, 2):
        def welcome(pixels):
            return (framed(pixels, 84, 80, 716, 520) and red(pixels, 396, 484) > 185 and
                    (previous is None or changed(previous, pixels) > .03))

        previous = wait_for(f"Advanced Classes greeting {number}", welcome)
        capture(out / f"welcome-{number}.png")
        key("Return")
    wait_for("Additional Game Options", lambda p: framed(p, 180, 56, 620, 544) and
             red(p, 556, 520) > 150)
    capture(out / "class-options.png")
    # GameOp.txt window 271 is centered at (176, 52). Its Play button
    # starts at (198, 415) within the window. Keep the profile settings.
    click(400, 485)


def released_setup(out):
    # WoG 248 shows two pictures in LineWindow, then WoG 101 opens
    # two RowsWindow pages with 10 and 11 rules. Keep all boxes clear.
    for phase, top, tick in (("before", 124, 432), ("after", 180, 376)):
        def conversion(pixels):
            return (red(pixels, 132, 260) > 180 and red(pixels, 656, 320) < 12 and
                    red(pixels, 296, top) < 12 and red(pixels, 400, tick) > 180 and
                    red(pixels, 396, tick + 8) > 180)

        wait_for(f"WoG {phase} map conversion", conversion)
        capture(out / f"conversion-{phase}.png")
        key("Return")
    for page, tick in ((1, 460), (2, 472)):
        def rules(pixels):
            return (red(pixels, 184, 124) < 12 and red(pixels, 604, 340) < 12 and
                    red(pixels, 616, 476) > 180 and red(pixels, 404, tick) > 180 and
                    red(pixels, 400, tick + 4) > 180)

        wait_for(f"Map rules page {page}", rules)
        capture(out / f"map-rules-{page}.png")
        key("Return")


def check_save_highlight(rows):
    # TSingleSelectionWindow::Update draws the names at (125,122) and
    # (125,147). The selected row uses the gold highlight, the other white.
    # Check the ink of both names before giving the picker any input.
    stride = 184 * 25 * 3
    require(len(rows) == stride * 2, "Unexpected load list crop")
    for row, name, ink in ((0, "1.GM1", (30, 62, 30)), (1, "1_End.GM1", (28, 52, 14))):
        start = stride * row
        pixels = rows[start:start + stride]
        count = sum((r >> 3, g >> 2, b >> 3) == ink for r, g, b in struct.iter_unpack("BBB", pixels))
        require(count > 20, f"Wrong initial selection in Load Game, row {row + 1} ({name})")


def select_entry(load_test=None, rules=None):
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
    if load_test:
        capture(load_test / "first-selection.png")
        check_save_highlight(region("184x50+125+122"))
        key("Return")
    else:
        click(486, 551)  # Begin with the only map or save


def new_scenario(out, preset):
    click(632, 73)   # New Game
    select_entry(rules=out if preset == "Training" else None)
    if preset == "WoG":
        wait_for("Garrison frequency", garrison_question)
        capture(out / "garrison-choice.png")
        key("Return")  # Keep the initially selected density.
    elif preset in ("Advanced Classes", "Menus"):
        class_setup(out)
    elif preset == "As released":
        released_setup(out)
    wait_for("Scenario introduction", intro_ready)
    key("Return", 3)
    capture(out / "day-one.png")


def first_turn(out, preset):
    new_scenario(out, preset)
    popup(238, 150, out / "neutral.png")
    popup(637, 485, out / "army.png")
    if preset == "ERA":
        key("s", 2)  # Save before collecting ore for the next process's Load Game test.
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


def recruit(out, saved_map, check_latest):
    click(641, 187)  # Load Game
    select_entry(out if check_latest else None)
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
    # Quick Savings watches the End Turn button. E still uses AUTOSAVE,
    # even with the script enabled. Day eight reuses Monday's slot.
    weekday = (day - 1) % 7 + 1
    slot = f"{weekday}_End.GM1" if quick else "AUTOSAVE.GM1"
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
    alternate = "es_hero_limit 6\n"
    if preset != "Vanilla":
        config.write_text(alternate)
    reader = home / "reader"
    for number in range(1, len(saves) + 1):
        turn = f"turn-{number}"
        lines = (source / (turn + ".txt")).read_text().splitlines()
        before = dict(line.split("=", 1) for line in lines if "=" in line)
        require(before.get("mode") == ("vanilla" if preset == "Vanilla" else "modded"),
                f"Wrong profile in {source} {turn}")
        if preset != "Vanilla":
            require(before.get("rules") and before["rules"] != alternate.replace("\n", "|"),
                    f"No independent saved rules in {turn}")
        shutil.copyfile(source / (turn + ".GM1"), out / (turn + ".GM1"))
        after = inspect(args.probe, profile, out, number)
        compare_loaded(before, after)
        if preset != "Vanilla":
            require((reader / "era.cfg").read_text() == alternate, "Loading a save replaced the launcher profile")
    if (reader / "era.log").exists():
        shutil.copyfile(reader / "era.log", out / "reader-era.log")
    print(f"{preset} restored {len(saves)} saves from {source} with unchanged rules and game state", flush=True)


def ore_display(path):
    # The figure beside the pile icon at the bottom of the 800x600 map.
    data = command("magick", path, "-crop", "36x14+194+579", "-depth", 8, "rgb:-")
    require(len(data) == 36 * 14 * 3, f"Missing ore display in {path}")
    return data


def check_first_pickup(state, ore_changed):
    require(numbers(state, "hero0")[1:4] == [84, 35, 0], "Hero did not reach the resource")
    ore = numbers(state, "stock")[2]
    bars = numbers(state, "scriptState")[1]
    if bars:
        # Script 42 can convert Oslo's starting pile. Of the original 5–10
        # ore, only 5–9 qualify, giving amount // 2 + 1 bars. Starting
        # bonuses can raise the ore balance even without an ore pickup.
        settings = dict(pair.split() for pair in state["rules"].split("|") if pair and not pair.startswith("#"))
        require(int(settings.get("wog_mithril", 0)) & 2, "Mithril piles disabled in this save")
        require(3 <= bars <= 5 and not ore_changed and ore >= 20,
                f"Expected Mithril instead of ore, found {bars} bars and {ore} ore")
    else:
        require(ore_changed and ore >= 25, "The hero did not collect the ore")


def check_world_stacks(initial, calls, changes, creature):
    # This map starts with 82 wandering stacks and no special dragons.
    # FU681 can leave every stack alone. FU682 replaces eligible creatures
    # with a WoG troop, or 134/135 with the dragons 133/132.
    units = [numbers(initial, key)[0] for key in initial if key.startswith("monster.")]
    require(len(units) == int(initial["monsters"]) == 82, "Missing day-one guards on the Viking map")
    require(("wog_world", "onWorldPlan") in changes, "Missing map conversion plan")
    listener = ("wog_world", "onWorldStack")
    require(listener in calls, "No neutral stacks offered for conversion")
    replaced = sum(unit in (132, 133) or unit > 144 for unit in units)
    require((listener in changes) == bool(replaced),
            f"WorldStack result inconsistent with {replaced} converted guards in the first save")
    if creature is not None:
        require(all(unit == creature for unit in units), f"Expected all {len(units)} guards to use {creature}")
    print(f"Converted {replaced} of {len(units)} neutral stacks", flush=True)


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
        # The rule pack uses native menus and a single end-of-day autosave.
        # The extra setup windows and quick-save slots belonged to the archive.
        scenario = "Training" if args.training else "Rules" if args.rules else preset
        first_turn(out, scenario)
        saved_map = sample()
        end_turn(out, profile, quick, 1, 1, 15)
    initial = inspect(args.probe, profile, out, 1)
    require(initial["date"] == "1,1,1" and initial["player"] == "0", "Wrong turn in first save")
    if args.rules:
        saved = {line.split()[0] for line in initial["rules"].split("|")
                 if line and not line.startswith("#")}
        require(saved == enabled, f"Saved profile differs for {preset}. Changed {saved ^ enabled}")
    else:
        require(int(initial["advanced"]) == (preset == "Advanced Classes"), "Wrong class mode")
    check_first_pickup(initial, ore_display(out / "day-one.png") != ore_display(out / "ore.png"))
    require(int(initial["monsters"]) > 0, "Empty map")
    # The first click is two squares west and four north of Oslo.
    unit, _ = numbers(initial, "monster.82.30.0")
    if args.test_creature is not None:
        require(unit == args.test_creature, f"Expected creature {args.test_creature}, found {unit}")
    check_portrait(None if preset == "Vanilla" else args.resources, unit, out / "neutral.png")
    if scenario == "ERA":
        # Both are real day-one saves. The second sorts later, and only it
        # has the ore. Give them distinct dates even on coarse filesystems.
        games = profile / "Games"
        for name, stamp in (("1.GM1", 1700000000), ("1_End.GM1", 1700000060)):
            os.utime(games / name, (stamp, stamp))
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
        recruit(out, saved_map, scenario == "ERA")
        if args.training:
            training(out, wage)
        end_turn(out, profile, quick, 1, 2, 15)
        days = range(2, 9 if args.week else 3)
        for day in days:
            end_turn(out, profile, quick, day, day + 1, 10 if day < days[-1] else 5)
            if day == 7:
                # AI movement can outlast the wait for the save. Do not
                # mistake a new camera position for a change of dialog.
                if scenario == "Advanced Classes":
                    forecast = wait_for("Magic forecast", weekly_notice)
                    capture(out / "magic-week.png")
                    key("Return")
                    wait_for("Weekly growth after the forecast",
                             lambda p: weekly_notice(p) and changed(forecast, p) > .02)
                else:
                    wait_for("Weekly growth", weekly_notice)
                capture(out / "next-week.png")
                key("Return", 2)
                wait_for("Map after weekly growth", lambda p: not weekly_notice(p))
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
        # CurrentMagicWeek holds the effect only. The game no longer
        # records a day stamp. A drawn effect of zero means an ordinary week.
        effect = numbers(state, "magicWeek")[0]
        if scenario == "Advanced Classes" and day == 8:
            require(0 <= effect <= 46 and effect not in {23, 24, 25, 26, 27, 28, 43},
                    f"Invalid magic week {effect}")
        else:
            require(effect == 0, f"Unexpected magic week on day {day}")
        supply = numbers(state, "town0")[3]
        require(supply == 0 if day <= 7 else supply > 0, f"Unexpected Goblin growth on day {day}")
        previous = state
    require(numbers(previous, "hero0")[4] > numbers(final, "hero0")[4],
            "Daily movement did not refresh")
    if args.rules:
        if wage:
            print(f"Retired {wage} troops, checked wages through day {days[-1]}", flush=True)
        require(final["rules"] == initial["rules"], "Saved choices changed after reload")
        coverage(profile, out, "game", enabled)
        coverage(home / "reader", out, "reader", enabled)
        print(f"{preset} passed through day {days[-1]} with {len(enabled)} active rules, "
              f"{initial['monsters']} neutral stacks and {quantity} recruits", flush=True)
        return
    calls, changes = coverage(profile, out, "game", enabled)
    require((("advanced_classes", "onTurn") in changes) ==
            (preset == "Advanced Classes" and args.week),
            f"Wrong magic forecast dispatch in {preset}")
    coverage(home / "reader", out, "reader", enabled)
    if "wog_world" in enabled:
        check_world_stacks(initial, calls, changes, args.test_creature)
    for module, event in (("quick_savings", "onSave"),
                          ("wog_map_rules", "onMapCharter"), ("advanced_classes", "onScenario")):
        if module in enabled:
            require((module, event) in changes, f"{module} did not change {event} in {preset}")
    print(f"{preset} passed through day {days[-1]} with {initial['monsters']} neutral stacks, "
          f"{quantity} recruits, {len(calls)} handlers called and {len(changes)} changing results",
          flush=True)


def region(rect):
    return command("magick", "import", "-silent", "-window", "root",
                   "-crop", rect, "-depth", 8, "rgb:-")


def credit_scroll(out, visit):
    # The upper 490 rows of the 328x580 panel are initially bare wallpaper.
    # Measure the top of the ink entering that part of the panel. Keep the
    # pointer off the text throughout the measurement.
    mouse(230, 350)
    if visit == 1:
        key("c", .6)
    else:
        click(640, 417)
        mouse(230, 350)
    area = "328x490+460+10"
    backdrop = region(area)
    require(len(backdrop) == 328 * 490 * 3, "Unexpected credits panel size")
    capture(out / f"credits-{visit}-start.png")
    deadline = time.monotonic() + 18
    first = None
    samples = []
    while time.monotonic() < deadline:
        time.sleep(.4)
        start = time.monotonic()
        current = region(area)
        end = time.monotonic()
        stride = 328 * 3
        top = next((y for y in range(490) if current[y * stride:(y + 1) * stride]
                    != backdrop[y * stride:(y + 1) * stride]), None)
        if top is None:
            continue
        samples.append((start, end, top))
        if first is None:
            first = (start, top)
        elif first[1] - top >= 80:
            break
    (out / f"credits-{visit}.tsv").write_text("start\tfinish\trow\n" + "".join(
        f"{a:.4f}\t{b:.4f}\t{y}\n" for a, b, y in samples))
    capture(out / f"credits-{visit}-scroll.png")
    require(first and top is not None and first[1] - top >= 80, "Credits did not scroll into the panel")
    distance, elapsed = first[1] - top, end - first[0]
    # Two frames at the sample boundaries. A slow machine can take longer.
    require((distance - 2) * .015 < elapsed, f"Credits advanced {distance} pixels in {elapsed:.3f}s")
    print(f"Credits visit {visit} advanced {distance} pixels in {elapsed:.3f}s", flush=True)


def play_credits(args, out):
    with playing(args.app, "ERA", out):
        for visit in (1, 2):
            credit_scroll(out, visit)
            if visit == 1:
                key("Escape")
            else:
                click(232, 350)
            scripted_menu(out)
            capture(out / f"credits-{visit}-back.png")
        menu = sample()
        key("h")
        wait_for("High scores", lambda p: changed(menu, p) > .3)
        capture(out / "scores.png")
        key("Escape")
        scripted_menu(out)
        capture(out / "scores-back.png")


def rename_town(out):
    # The town caption is below the animated panorama. Keep the pointer
    # outside both the caption and the entry field for the comparisons.
    caption = "78x20+85+387"  # GEM's button begins at x=163.
    field = "220x24+290+289"  # Centered input in WoG's line window.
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
    capture(out / "bonus-table.png")
    require(changed(hero, sample()) > .3, "Bonus table did not open")
    popup(428, 326, out / "commander-abilities.png")  # Commander in acmlist.txt
    key("Return")
    require(changed(hero, sample()) < .05, "Bonus table did not close")
    key("Escape")
    require(changed(adventure, sample()) < .1, "Hero screen did not close")


def trainer_menus(out, adventure):
    key("alt+F2", 2)
    capture(out / "roster.png")
    roster = sample()
    require(changed(adventure, roster) > .3, "Trainer roster did not open")
    # Trainer.txt window 550 has a row of faction controls and two rows
    # of creatures. Change faction, then return to the original page.
    click(674, 59)
    capture(out / "next-faction.png")
    next_page = sample()
    require(changed(roster, next_page) > .01, "Trainer faction did not change")
    click(589, 59)
    require(changed(roster, sample()) < .01, "Trainer did not restore the previous faction")
    click(728, 46)  # Commander, window 551
    capture(out / "commander.png")
    commander = sample()
    require(changed(roster, commander) > .15, "Trainer commander screen did not open")
    click(202, 173)  # Open the WoG commander screen through the portrait.
    capture(out / "commander-stats.png")
    require(changed(commander, sample()) > .15, "WoG commander screen did not open")
    key("Return")
    require(changed(commander, sample()) < .05, "WoG commander screen did not close")
    key("Escape")
    require(changed(roster, sample()) < .02, "Trainer commander screen did not close")
    key("Escape")
    require(changed(adventure, sample()) < .1, "Trainer roster did not close")


def time_market(out):
    town = sample()
    key("grave")
    capture(out / "commands.png")
    commands = sample()
    require(changed(town, commands) > .07, "GEM town menu did not open")
    # Window 500 starts at (0,222). Two 40px workshop rows and their 16px
    # gaps put the 64px Market of Time row at y=366. Test the center
    # of both controls, beyond their original 30px and 32px heights.
    popup(140, 398, out / "market-help.png")
    click(47, 398)
    capture(out / "market.png")
    require(changed(commands, sample()) > .15, "Market of Time did not open")

    # Ss_Popup.txt window 233 starts at (240,88). The first OK lists
    # known skills. Select the first one, look at its rank for free,
    # then pay for exactly one attempt before leaving with Cancel.
    dialog = "272x200+264+200"
    welcome = region(dialog)
    click(327, 428)
    skills = region(dialog)
    require(changed(welcome, skills) > .02, "Market did not list the hero's skills")
    click(286, 256)
    capture(out / "market-skill.png")
    require(changed(skills, region(dialog)) > .005, "Market did not mark the first skill")
    click(327, 428)
    capture(out / "market-offer.png")
    offer = region(dialog)
    require(changed(skills, offer) > .02, "Market did not describe the selected skill")
    click(327, 428)
    capture(out / "paid.png")
    require(changed(offer, region(dialog)) > .001, "Market did not show the paid attempt")
    click(473, 428)
    require(changed(town, sample()) < .1, "Market did not return to town")


def play_menus(args, home, out):
    # This profile exercises optional shortcuts that the presets do not enable.
    entries = [["advanced_classes", 9], ["gem_town", 1], ["trainer_tile_hint", 0],
               ["trainer", 1], ["quick_savings", 1], ["wog_rename_town", 1],
               ["wog_commanders", 1]]
    settings = dict(active=0, game=str(args.app), assets=os.environ["H3ERA_ASSETS_DIR"],
                    wine="wine", wine_display="desktop",
                    profiles=[dict(id=1, name="Menus", entries=entries)])
    (home / "launcher.json").write_text(json.dumps(settings))
    with playing(args.app, None, out):
        new_scenario(out, "Menus")
        profile, = (home / "profiles").iterdir()
        key("s", 2)
        adventure = sample()
        hero_menus(out, adventure)
        trainer_menus(out, adventure)
        shutil.copyfile(profile / "Games" / "1.GM1", out / "turn-0.GM1")
        click(766, 226)
        click(766, 226)  # Enter Oslo before its visiting hero moves
        time.sleep(2)
        rename_town(out)
        time_market(out)
        key("Escape")
        require(changed(adventure, sample()) < .1, "Town did not close after one attempt")
        end_turn(out, profile, True, 1, 1, 15)
    enabled = {name for name, _ in entries}
    _, changes = coverage(profile, out, "game", enabled)
    expected = {("advanced_classes", "onOfficerCareer"), ("wog_commanders", "onCommanderStats"),
                ("advanced_classes", "onBonusTable"),
                ("advanced_classes", "onHeroSheet"), ("advanced_classes", "onWindow"),
                ("trainer", "onScreenCommand"), ("trainer", "onEditDialog"),
                ("gem_town", "onScreenCommand"), ("quick_savings", "onSave"),
                ("advanced_classes", "onScreenControls"), ("advanced_classes", "onTownCommand"),
                ("advanced_classes", "onTimeMarket"), ("wog_rename_town", "onRename")}
    require(expected <= changes, f"Missing menu actions: {expected - changes}")
    before, after = [inspect(args.probe, profile, out, i) for i in (0, 1)]
    require(before["date"] == after["date"] == "1,1,1", "Unexpected day after town visit")
    stock = numbers(before, "stock")
    stock[6] -= 1000
    require(numbers(after, "stock") == stock, "Time Market charged the wrong amount")
    coverage(home / "reader", out, "reader", enabled)
    print("Class and commander panels, Trainer, town rename and a 1,000-gold market attempt passed",
          flush=True)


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
    directives = "\n".join(line for line in original.splitlines() if line.startswith("--@"))
    world.write_text(f"""--!strict
{directives}
local api = require("./api")
local rules = require("./world_rules")
local function stack(e: api.WorldStack, r: api.WorldStackResult)
    r.unit, r.count = {args.test_creature}, math.max(1, e.count)
end
local handlers = table.clone(rules)
handlers.onWorldStack = stack
return handlers
""", encoding="utf-8")
    app = root / "fixture"
    app.mkdir()
    for file in ("H3ERA.EXE", "EraLuau.dll", "Play.sh", "era-launcher"):
        shutil.copy2(args.app / file, app / file)
    args.probe = Path(shutil.copy2(args.probe, app / "EraIntegration.exe"))
    sp.run([sys.executable, era / "archive_pack.py", "--source", scripts, "--output", app / "era.pack"],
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
    failures = []
    presets = ["Credits"] if args.credits else ["Menus"] if args.menus else args.preset or TABS
    for preset in dict.fromkeys(presets):
        print(f"Playing {preset}", flush=True)
        out = args.output / preset.replace(" ", "-")
        out.mkdir()
        home = root / out.name
        home.mkdir()
        os.environ["H3ERA_HOME"] = str(home)
        try:
            if args.credits:
                play_credits(args, out)
            elif args.reload:
                reload_saves(args, preset, home, out)
            elif args.menus:
                play_menus(args, home, out)
            else:
                play(args, preset, home, out)
        except Exception as error:
            # Preserve the selected scripts and any error reported before
            # the coverage checks. These private homes disappear on exit.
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
    parser.add_argument("--preset", action="append", choices=[*TABS, "As released"])
    parser.add_argument("--credits", action="store_true", help="Time the ERA credits and reopen the high scores")
    parser.add_argument("--menus", action="store_true", help="Test the optional Trainer and town menus")
    parser.add_argument("--training", action="store_true", help="Review and retire one stack in WoG")
    parser.add_argument("--week", action="store_true", help="Continue through the first weekly growth")
    parser.add_argument("--test-creature", choices=(173, 196), type=int,
                        help="Use a temporary WoG placement rule to reproduce an expansion popup")
    parser.add_argument("--reload", type=lambda s: Path(s).resolve(),
                        help="read saves from another play.py output with this build and an alternate profile")
    args = parser.parse_args()
    with (args.app / "era.pack").open("rb") as pack:
        args.rules = pack.readline().startswith(b"ERA-LUAU-2 ")
    if args.training:
        if not args.rules or args.reload or (args.preset and args.preset != ["WoG"]):
            parser.error("--training needs the new WoG preset and a fresh scenario")
        args.preset = ["WoG"]
    if args.rules and (args.credits or args.menus or args.test_creature or "As released" in (args.preset or [])):
        parser.error("This test needs the archived scripts.")
    if args.credits and (args.menus or args.week or args.test_creature is not None or args.reload or args.preset):
        parser.error("--credits uses the ERA preset and only visits the main menu")
    if args.reload and (args.menus or args.week or args.test_creature is not None):
        parser.error("--reload uses the existing saves for each requested preset")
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
                   H3ERA_TRACE_EVENTS="1", MAGICK_THREAD_LIMIT="1",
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

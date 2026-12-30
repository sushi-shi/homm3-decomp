#!/usr/bin/env python3
"""Run the game's scripted tests and compare them with references.

    gametest.py run [SUITE...] --game HEROES3.EXE [--only GLOB] [--jobs N]
    gametest.py approve [SUITE] [GLOB] [--results DIR]
    gametest.py record SUITE --game HEROES3.EXE
    gametest.py compare-hd [PICTURES SET]

A test is a script for the game's test driver (tests/game/scripts, see
docs/hd-testing.md), run once for each variant of its suite
(tests/game/suites.toml). Every run gets a private copy of the game
installation made of hard links, its own Wine prefix (one per worker),
its own virtual display and no sound, and ends with the game's exit
code. The pictures and state the script dumps are compared with the
approved references, which live outside the repository; their hashes
are in tests/game/references/<suite>.tsv, so a run can tell whether
the references it sees are the approved ones.

A script can go on from a saved game that another script makes (a line
"saved-game NAME"). The runner plays that one first, with the same game,
and keeps the saved game among the run's results, where it can also be
taken for the HD mod to go on from.

A variant can also name a set of pictures recorded from the HD mod
itself; every picture of the run is then compared with the mod's picture
of the same step, outside the rectangles tests/game/hd-accepted.toml
accepts.

The runner owns the virtual display, so it also saves what the display
shows when a script asks for it (`dump screen`), after the game's window
has scaled the picture.

The paths of the installation, the HD data folder, the references, the
HD mod's pictures and the working folder come from the command line, the
environment (HOMM3_TEST_INSTALL, HOMM3_TEST_HD_DATA,
HOMM3_TEST_REFERENCES, HOMM3_TEST_HD_REFERENCES, HOMM3_TEST_WORK) or
~/.config/homm3/tests.toml, in that order.

Sound stays off three ways, as the owner asked: the prefix has no audio
driver (HKCU\\Software\\Wine\\Drivers Audio=""), the DLL overrides
disable every Wine audio driver, and no sound server is reachable.
"""

import argparse
import array
import concurrent.futures
import datetime
import difflib
import fcntl
import fnmatch
import gzip
import hashlib
import html
import json
import os
import queue
import re
import select
import shutil
import signal
import struct
import subprocess
import sys
import threading
import time
import tomllib
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
TESTS = ROOT / "tests" / "game"
SUITES_FILE = TESTS / "suites.toml"
ACCEPTED_FILE = TESTS / "hd-accepted.toml"
SCRIPTS = TESTS / "scripts"
MANIFESTS = TESTS / "references"
# The scripts that make saved games for others, and the suite they are.
SAVES = SCRIPTS / "saves"
SAVES_SUITE = "saves"
# "saved-game mod/NAME" loads the game the HD mod saved at the end of the
# test NAME, from the folder saved-games/mod of the mod's pictures.
MOD_SAVES = "mod/"
CONFIG_FILE = Path.home() / ".config" / "homm3" / "tests.toml"

# Every Wine audio driver off, no Mono or Gecko prompt, no menu entries.
DLL_OVERRIDES = ("winemenubuilder.exe=d;mscoree=d;mshtml=d;"
                 "winepulse.drv=d;winealsa.drv=d;wineoss.drv=d;"
                 "winecoreaudio.drv=d")

# The game's preferences, the same for every run: no intro videos, the
# first start already done, full screen (the 16-bit DirectDraw display
# needs it under a virtual display), default volumes, which nothing
# plays.
GAME_PREFERENCES = {
    "Animate SpellBook": 1, "Autosave": 1, "Bink Video": 0,
    "Blackout Computer": 0, "Combat Army Info Level": 0,
    "Combat Auto Creatures": 1, "Combat Auto Spells": 1,
    "Combat Ballista": 1, "Combat Catapult": 1, "Combat First Aid Tent": 1,
    "Combat Shade Level": 0, "Combat Speed": 0, "Computer Walk Speed": 3,
    "First Time": 0, "Last Music Volume": 5, "Last Sound Volume": 5,
    "Main Game Full Screen": 1, "Main Game Show Menu": 1, "Main Game X": 0,
    "Main Game Y": 0, "Move Reminder": 1, "Music Volume": 5,
    "Quick Combat": 0, "Show Combat Grid": 0, "Show Combat Mouse Hex": 0,
    "Show Intro": 0, "Show Route": 1, "Sound Volume": 5, "Test Blit": 0,
    "Test Decomp": 0, "Test Read": 0, "Town Outlines": 1,
    "Video Subtitles": 1, "Walk Speed": 2, "Window Scroll Speed": 1,
    "Network Default Name": "Player", "Unique System ID": "TST",
}
GAME_KEY = ("HKEY_LOCAL_MACHINE\\Software\\Wow6432Node\\New World Computing"
            "\\Heroes of Might and Magic\xae III\\1.0")

# Folders of _HD3_Data the engine reads. Settings is copied, since the
# game writes its settings file there; the rest are hard links.
HD_FOLDERS = ("Common", "Compability", "Lang", "Packs", "Templates")

# Files the driver writes that are not results to compare.
DRIVER_FILES = {"driver.log", "failure.bmp", "failure-windows.txt"}

# A picture of the display (`dump screen NAME`) is NAME.screen.bmp. The
# driver asks for it with NAME.screen-request, which the runner deletes when
# the picture is written, and reads NAME.screen-refusal when there is none.
SCREEN_PICTURE = ".screen.bmp"
SCREEN_REQUEST = ".screen-request"
SCREEN_REFUSAL = ".screen-refusal"
# Seconds the display must show the same picture before it is saved, how
# often it is looked at, and how long it may go on changing. The driver
# gives up after 60 (kScreenTimeout, testdriver.cpp).
SCREEN_STILL = 0.4
SCREEN_POLL = 0.05
SCREEN_LIMIT = 30

# "saved-game NAME" in a script loads the game that saves/NAME.test left.
# common/save-game.test types this name, which the game puts after the one
# it proposes; the run that loads it gets it under this name as the only
# saved game, and common/load-game.test loads it.
SAVED_GAME = "prepared.GM1"

# The status of a run whose only fault is that it differs from the HD mod.
UNLIKE_HD = "unlike HD"

EXIT_NAMES = {0: "passed", 1: "assertion failed", 2: "script error",
              3: "wait timed out"}

# Runs kept in the working folder; older results are deleted.
KEEP_RESULTS = 3
# Wine prefixes in the pool, each a few megabytes over the template.
MAX_WORKERS = 4


# --------------------------------------------------------------------------
# Configuration


def load_config(args):
    config = {}
    if CONFIG_FILE.exists():
        with open(CONFIG_FILE, "rb") as file:
            config = tomllib.load(file)
    def pick(option, variable, key, default=None):
        value = getattr(args, option, None) or os.environ.get(variable) \
            or config.get(key) or default
        return Path(value).expanduser() if value else None
    args.install = pick("install", "HOMM3_TEST_INSTALL", "install")
    args.hd_data = pick("hd_data", "HOMM3_TEST_HD_DATA", "hd-data")
    args.references = pick("references", "HOMM3_TEST_REFERENCES",
                           "references")
    args.hd_references = pick("hd_references", "HOMM3_TEST_HD_REFERENCES",
                              "hd-references")
    args.work = pick("work", "HOMM3_TEST_WORK", "work",
                     Path.home() / ".cache" / "homm3-tests")


def load_suites():
    with open(SUITES_FILE, "rb") as file:
        suites = tomllib.load(file)
    for name, suite in suites.items():
        suite["name"] = name
        suite.setdefault("hd", False)
        suite.setdefault("tests", [])
        suite.setdefault("skipped", {})
        suite.setdefault("variants", [{"name": "800x600",
                                       "display": "800x600"}])
    return suites


def windows_path(path):
    return "Z:" + str(path).replace("/", "\\")


# --------------------------------------------------------------------------
# Pictures. The driver writes the screen buffer as a top-down BMP with
# its own pixel format, and the runner the display in the same form; a
# frame's identity is the hash of that format and the pixels. PNG copies,
# decoded to 8 bits a channel, are for people.


class Frame:
    def __init__(self, width, height, bits, masks, pixels):
        self.width, self.height, self.bits = width, height, bits
        self.masks = masks
        self.pixels = pixels

    @property
    def format(self):
        return "%dx%d %d %x %x %x" % ((self.width, self.height, self.bits)
                                      + tuple(self.masks))

    @property
    def digest(self):
        hasher = hashlib.sha256(self.format.encode() + b"\n")
        hasher.update(self.pixels)
        return hasher.hexdigest()

    def key_pixels(self, areas=()):
        """How many pixels show the sprites' transparent colour, pure cyan
        (0, 255, 255), outside the given areas (x, y, width, height), and
        the first one. The game draws that colour on purpose only where a
        suite says so (key-colour-areas)."""
        key = self.masks[1] | self.masks[2]
        values = array.array("I" if self.bits == 32 else "H", self.pixels)
        for x, y, width, height in areas:
            right = min(x + width, self.width)
            for row in range(y, min(y + height, self.height)):
                start = row * self.width
                for index in range(start + x, start + right):
                    if values[index] == key:
                        values[index] = 0
        count = values.count(key)
        if not count:
            return 0, None
        first = values.index(key)
        return count, (first % self.width, first // self.width)

    def blacken(self, areas):
        """Make the areas (x, y, width, height) black."""
        size = self.bits // 8
        pixels = bytearray(self.pixels)
        for x, y, width, height in areas:
            left, right = min(x, self.width), min(x + width, self.width)
            for row in range(y, min(y + height, self.height)):
                start = row * self.width
                pixels[(start + left) * size:(start + right) * size] \
                    = bytes((right - left) * size)
        self.pixels = bytes(pixels)

    def rgb(self):
        """The pixels as 8-bit red, green and blue."""
        if self.bits == 32:
            rgb = bytearray(self.width * self.height * 3)
            rgb[0::3] = self.pixels[2::4]
            rgb[1::3] = self.pixels[1::4]
            rgb[2::3] = self.pixels[0::4]
            return bytes(rgb)
        table = _channel_table(tuple(self.masks))
        values = array.array("H", self.pixels)
        return b"".join(map(table.__getitem__, values))


_tables = {}


def _channel(value, mask):
    if not mask:
        return 0
    shift = (mask & -mask).bit_length() - 1
    bits = bin(mask).count("1")
    level = (value & mask) >> shift
    if bits > 8:
        return level >> (bits - 8)
    # Repeat the bits, so that every 16-bit value maps to its own colour.
    return (level << (8 - bits)) | (level >> (2 * bits - 8)) \
        if bits < 8 else level


def _channel_table(masks):
    if masks not in _tables:
        red, green, blue = masks
        _tables[masks] = [bytes((_channel(v, red), _channel(v, green),
                                 _channel(v, blue))) for v in range(65536)]
    return _tables[masks]


def read_bmp(path):
    data = Path(path).read_bytes()
    offset = struct.unpack_from("<I", data, 10)[0]
    width, height = struct.unpack_from("<ii", data, 18)
    bits = struct.unpack_from("<H", data, 28)[0]
    masks = struct.unpack_from("<III", data, 54)
    top_down = height < 0
    height = abs(height)
    row_bytes = width * bits // 8
    stride = (row_bytes + 3) & ~3
    rows = [data[offset + y * stride: offset + y * stride + row_bytes]
            for y in range(height)]
    if not top_down:
        rows.reverse()
    return Frame(width, height, bits, list(masks), b"".join(rows))


def write_bmp(path, frame):
    """Write a frame as the driver does."""
    row_bytes = frame.width * frame.bits // 8
    padding = b"\0" * (-row_bytes % 4)
    size = (row_bytes + len(padding)) * frame.height
    header = struct.pack("<2sIII", b"BM", 66 + size, 0, 66) \
        + struct.pack("<IiiHHIIiiII", 40, frame.width, -frame.height, 1,
                      frame.bits, 3, size, 2835, 2835, 0, 0) \
        + struct.pack("<III", *frame.masks)
    rows = [frame.pixels[y * row_bytes:(y + 1) * row_bytes]
            for y in range(frame.height)] if padding else [frame.pixels]
    with open(path, "wb") as file:
        file.write(header)
        for row in rows:
            file.write(row + padding)


# The channels of a 32-bit frame, as in the driver's pictures.
MASKS_32 = [0xff0000, 0xff00, 0xff]


def read_xwd(data):
    """The frame in an X window dump (XWDFile.h), the form of the Xvfb
    screen file. All numbers of the header are big-endian:

        0     25 numbers, header_size, file_version, ...
        100   the window's name, up to header_size
              the colour map, ncolors entries of 12 bytes
              the rows, bytes_per_line each

    A display of 15 or 16 bits keeps its pixels; one with more becomes a
    32-bit frame with 8 bits a channel and the unused byte cleared."""
    if len(data) < 100:
        raise ValueError("the X window dump has no header")
    (header_size, version, pixmap_format, depth, width, height, _, byte_order,
     _, _, _, bits, row_bytes, _, red, green, blue, _, _, colors) \
        = struct.unpack_from(">20I", data)
    z_pixmap = 2
    if version != 7 or pixmap_format != z_pixmap or bits not in (16, 24, 32) \
            or not (red and green and blue):
        raise ValueError("cannot read an X window dump of version %d, format"
                         " %d, depth %d, %d bits, masks %x %x %x" % (
                             version, pixmap_format, depth, bits, red, green,
                             blue))
    start = header_size + 12 * colors
    used = width * bits // 8
    if used > row_bytes or len(data) < start + row_bytes * height:
        raise ValueError("the X window dump is cut short: %d bytes for %dx%d"
                         % (len(data), width, height))
    pixels = data[start:start + row_bytes * height] if used == row_bytes \
        else b"".join(data[at:at + used] for at in range(
            start, start + row_bytes * height, row_bytes))
    big_endian = byte_order == 1
    if bits == 24:
        # Three bytes a pixel become four.
        wide = bytearray(width * height * 4)
        for channel in range(3):
            wide[2 - channel if big_endian else channel::4] \
                = pixels[channel::3]
        pixels, big_endian = bytes(wide), False
    values = array.array("H" if bits == 16 else "I", pixels)
    if big_endian != (sys.byteorder == "big"):
        values.byteswap()
    masks = [red, green, blue]
    if bits == 16:
        return Frame(width, height, 16, masks, values.tobytes())
    if masks == MASKS_32:
        clean = bytearray(values.tobytes())
        clean[3::4] = bytes(width * height)
        return Frame(width, height, 32, MASKS_32, bytes(clean))
    colours = {value: _channel(value, red) << 16 | _channel(value, green) << 8
               | _channel(value, blue) for value in set(values)}
    return Frame(width, height, 32, MASKS_32, array.array(
        "I", map(colours.__getitem__, values)).tobytes())


def frame_from_rgb(width, height, fmt, rgb):
    """Rebuild a frame from its PNG copy and its format string."""
    size, bits, red, green, blue = fmt.split()
    bits = int(bits)
    masks = [int(red, 16), int(green, 16), int(blue, 16)]
    if bits == 32:
        pixels = bytearray(width * height * 4)
        pixels[2::4] = rgb[0::3]
        pixels[1::4] = rgb[1::3]
        pixels[0::4] = rgb[2::3]
        return Frame(width, height, bits, masks, bytes(pixels))
    values = array.array("H")
    shifts = []
    for mask in masks:
        shifts.append(((mask & -mask).bit_length() - 1,
                       bin(mask).count("1")))
    for i in range(0, len(rgb), 3):
        value = 0
        for channel, (shift, count) in enumerate(shifts):
            value |= (rgb[i + channel] >> (8 - count)) << shift
        values.append(value)
    return Frame(width, height, bits, masks, values.tobytes())


def write_png(path, width, height, rgb):
    raw = b"".join(b"\0" + rgb[y * width * 3:(y + 1) * width * 3]
                   for y in range(height))

    def chunk(kind, data):
        return (struct.pack(">I", len(data)) + kind + data
                + struct.pack(">I", zlib.crc32(kind + data)))
    Path(path).write_bytes(
        b"\x89PNG\r\n\x1a\n"
        + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0,
                                     0))
        + chunk(b"IDAT", zlib.compress(raw, 6)) + chunk(b"IEND", b""))


def read_png(path):
    """Read an 8-bit RGB PNG with filter 0 rows, as write_png makes."""
    data = Path(path).read_bytes()
    at = 8
    idat = b""
    width = height = 0
    while at < len(data):
        length, kind = struct.unpack_from(">I4s", data, at)
        body = data[at + 8:at + 8 + length]
        if kind == b"IHDR":
            width, height = struct.unpack_from(">II", body)
        elif kind == b"IDAT":
            idat += body
        at += 12 + length
    raw = zlib.decompress(idat)
    row = width * 3
    rgb = b"".join(raw[y * (row + 1) + 1:(y + 1) * (row + 1)]
                   for y in range(height))
    return width, height, rgb


def write_difference(path, width, height, reference, new):
    """The reference darkened, with every changed pixel in magenta."""
    out = bytearray(len(reference))
    out[:] = bytes(c >> 2 for c in reference)
    changed = 0
    for i in range(0, min(len(reference), len(new)), 3):
        if reference[i:i + 3] != new[i:i + 3]:
            out[i:i + 3] = b"\xff\x00\xff"
            changed += 1
    write_png(path, width, height, bytes(out))
    return changed


# --------------------------------------------------------------------------
# Manifests: <variant>/<test>/<file>, hash, and for a picture its format.


def manifest_path(suite):
    return MANIFESTS / (suite + ".tsv")


def read_manifest(suite):
    entries = {}
    path = manifest_path(suite)
    if path.exists():
        for line in path.read_text().splitlines():
            if not line or line.startswith("#"):
                continue
            fields = line.split("\t")
            entries[fields[0]] = {"hash": fields[1],
                                  "format": fields[2] if len(fields) > 2
                                  else "text"}
    return entries


def write_manifest(suite, entries):
    lines = ["# Approved references of the %s suite: file, SHA-256 and, for"
             % suite,
             "# a picture, the screen format the hash covers"
             " (tools/gametest.py).", ""]
    for key in sorted(entries):
        entry = entries[key]
        lines.append("\t".join([key, entry["hash"], entry["format"]]))
    MANIFESTS.mkdir(parents=True, exist_ok=True)
    manifest_path(suite).write_text("\n".join(lines) + "\n")


# --------------------------------------------------------------------------
# Wine prefixes


def wine_environment(prefix, extra=None):
    env = dict(os.environ)
    for name in ("WAYLAND_DISPLAY", "PIPEWIRE_REMOTE", "PULSE_SERVER",
                 "WINEDEBUG", "WINEDLLOVERRIDES", "HOMM3_TEST_SCRIPT",
                 "HOMM3_TEST_OUTPUT", "WINEARCH"):
        env.pop(name, None)
    runtime = Path(prefix).parent / "runtime"
    runtime.mkdir(mode=0o700, exist_ok=True)
    env.update({
        "WINEPREFIX": str(prefix),
        "WINEDEBUG": os.environ.get("HOMM3_TEST_WINEDEBUG", "-all"),
        "WINEDLLOVERRIDES": DLL_OVERRIDES,
        # No sound server: an address that leads nowhere, and a private
        # runtime folder without the session's sockets.
        "PULSE_SERVER": "unix:/nonexistent",
        "SDL_AUDIODRIVER": "dummy",
        "XDG_RUNTIME_DIR": str(runtime),
        "DISPLAY": "",
    })
    if extra:
        env.update(extra)
    return env


def registry_file(path):
    lines = ["REGEDIT4", "",
             "[HKEY_CURRENT_USER\\Software\\Wine\\Drivers]", '"Audio"=""', "",
             "[HKEY_CURRENT_USER\\Software\\Wine\\WineDbg]",
             '"ShowCrashDialog"=dword:00000000', "",
             "[%s]" % GAME_KEY]
    for name, value in sorted(GAME_PREFERENCES.items()):
        if isinstance(value, int):
            lines.append('"%s"=dword:%08x' % (name, value))
        else:
            lines.append('"%s"="%s"' % (name, value))
    Path(path).write_bytes(("\r\n".join(lines) + "\r\n\r\n")
                           .encode("latin-1"))


def make_prototype(prefixes):
    """The template prefix: a fresh prefix with the game's preferences."""
    proto = prefixes / "proto"
    if (proto / ".ready").exists():
        return proto
    shutil.rmtree(proto, ignore_errors=True)
    proto.mkdir(parents=True)
    env = wine_environment(proto)
    print("Making a Wine prefix in %s" % proto, file=sys.stderr)
    subprocess.run(["wineboot", "-i"], env=env, stdout=subprocess.DEVNULL,
                   stderr=subprocess.DEVNULL, check=True, timeout=600)
    registry = prefixes / "game.reg"
    registry_file(registry)
    subprocess.run(["wine", "regedit", "/S", windows_path(registry)],
                   env=env, stdout=subprocess.DEVNULL,
                   stderr=subprocess.DEVNULL, check=True, timeout=600)
    subprocess.run(["wineserver", "-w"], env=env, timeout=600)
    (proto / ".ready").touch()
    return proto


def worker_prefix(prefixes, proto, number):
    """A worker's prefix: the template's Windows folder as hard links, its
    own users folder, and the registry copied fresh before every run."""
    prefix = prefixes / ("w%d" % number)
    if not (prefix / ".ready").exists():
        shutil.rmtree(prefix, ignore_errors=True)
        (prefix / "drive_c").mkdir(parents=True)
        for entry in (proto / "drive_c").iterdir():
            if entry.name == "windows":
                subprocess.run(["cp", "-al", str(entry),
                                str(prefix / "drive_c")], check=True)
            else:
                subprocess.run(["cp", "-a", str(entry),
                                str(prefix / "drive_c")], check=True)
        subprocess.run(["cp", "-a", str(proto / "dosdevices"), str(prefix)],
                       check=True)
        (prefix / ".ready").touch()
    for name in ("system.reg", "user.reg", "userdef.reg",
                 ".update-timestamp"):
        if (proto / name).exists():
            shutil.copy2(proto / name, prefix / name)
    return prefix


def processes_of(prefix):
    """Our processes whose environment names the prefix."""
    marker = b"WINEPREFIX=" + str(prefix).encode() + b"\0"
    found = []
    for entry in Path("/proc").iterdir():
        if not entry.name.isdigit():
            continue
        try:
            if marker in (entry / "environ").read_bytes():
                found.append(int(entry.name))
        except OSError:
            pass
    return found


def stop_prefix(prefix, env):
    """End every process of the prefix, the Wine server included."""
    try:
        subprocess.run(["wineserver", "-k"], env=env, timeout=30,
                       stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    except subprocess.TimeoutExpired:
        pass
    for _ in range(50):
        left = [pid for pid in processes_of(prefix) if pid != os.getpid()]
        if not left:
            return
        for pid in left:
            try:
                os.kill(pid, signal.SIGKILL)
            except OSError:
                pass
        time.sleep(0.1)


# --------------------------------------------------------------------------
# Virtual displays


class Display:
    """A virtual display. Its screen is a file in the given folder."""

    def __init__(self, size, folder):
        self.folder = folder
        folder.mkdir(parents=True, exist_ok=True)
        read_end, write_end = os.pipe()
        self.process = subprocess.Popen(
            ["Xvfb", "-displayfd", str(write_end), "-screen", "0",
             "%sx24" % size, "-nolisten", "tcp", "-noreset",
             "-fbdir", str(folder)],
            pass_fds=(write_end,), stdout=subprocess.DEVNULL,
            stderr=subprocess.DEVNULL, start_new_session=True)
        os.close(write_end)
        number = b""
        deadline = time.time() + 30
        while not number.endswith(b"\n") and time.time() < deadline:
            ready, _, _ = select.select([read_end], [], [], 1)
            if ready:
                chunk = os.read(read_end, 16)
                if not chunk:
                    break
                number += chunk
        os.close(read_end)
        if not number.strip():
            self.close()
            raise RuntimeError("Xvfb did not start")
        self.name = ":" + number.decode().strip()
        self.screen = folder / "Xvfb_screen0"

    def save(self, path):
        """Copy what the display shows, in the X window dump format."""
        if self.screen.exists():
            shutil.copyfile(self.screen, path)

    def still_picture(self, stop):
        """What the display shows, as a frame, once it has not changed for
        SCREEN_STILL seconds: the window's last picture may still be on its
        way through Wine or OpenGL. The pointer is part of it. ValueError
        when the display goes on changing until the time stop."""
        last = None
        while True:
            now = time.monotonic()
            picture = self.screen.read_bytes()
            if picture != last:
                last, since = picture, now
            elif now - since >= SCREEN_STILL:
                return read_xwd(picture)
            if now >= stop:
                raise ValueError("the display never showed the same picture"
                                 " for %g s" % SCREEN_STILL)
            time.sleep(SCREEN_POLL)

    def close(self):
        if self.process.poll() is None:
            self.process.terminate()
            try:
                self.process.wait(10)
            except subprocess.TimeoutExpired:
                self.process.kill()
                self.process.wait()
        shutil.rmtree(self.folder, ignore_errors=True)


# --------------------------------------------------------------------------
# One run of one test


def write_hd_settings(settings_folder, overrides):
    """The player's settings file: the shipped defaults, the game's
    preferences (the HD edition keeps them in this file) and the
    variant's values. Only numbers, numbers joined by x and lists of
    numbers may stand without quotes: another word reads as a comment."""
    defaults = settings_folder / "#default#sod.ini"
    lines = defaults.read_text(encoding="latin-1").splitlines()
    values = {name: str(value)
              for name, value in {**GAME_PREFERENCES, **overrides}.items()}
    for name, value in values.items():
        if not re.fullmatch(r"-?\d+(x\d+|, ?-?\d+)*", value):
            values[name] = '"%s"' % value
    out = []
    for line in lines:
        if line.startswith("<") and ">" in line:
            name = line[1:line.index(">")]
            if name in values:
                value = values.pop(name)
                comment = ""
                if "{" in line:
                    comment = " " + line[line.index("{"):]
                line = "<%s> = %s%s" % (name, value, comment)
        out.append(line)
    out += ["<%s> = %s" % item for item in values.items()]
    (settings_folder / "sod.ini").write_text("\r\n".join(out) + "\r\n",
                                             encoding="latin-1")


# Files at least this large are hard links into the installation (the
# archives, videos and music, which the game only reads); smaller ones
# are copied, so that a run that writes a file in place, or a person who
# copies a file over one in a run's folder, cannot change the
# installation every run shares.
LINK_SIZE = 1 << 20


def copy_tree(source, target, only=None):
    """Copy a folder, hard-linking only the large files. With only, the
    folder's own files are restricted to those names (subfolders stay)."""
    target.mkdir(parents=True, exist_ok=True)
    for entry in source.iterdir():
        destination = target / entry.name
        if entry.is_dir():
            copy_tree(entry, destination)
        elif only is not None and entry.name.lower() not in only:
            continue
        elif entry.stat().st_size >= LINK_SIZE:
            os.link(entry, destination)
        else:
            shutil.copy2(entry, destination)


def install_fingerprint(install, folder):
    """Check that the installation is the one the first run saw: every
    file with its size and hash, kept beside the references. A file that
    changed (one written in place through a hard link by some run, for
    example) stops the run with its name: restore it from the original
    copy, or delete the fingerprint if the change was meant."""
    folder.mkdir(parents=True, exist_ok=True)
    record = folder / ("install-%s.json" % hashlib.sha256(
        str(install).encode()).hexdigest()[:12])
    old = json.loads(record.read_text()) if record.exists() else {}
    new = {}
    changed = []
    for folder, _, files in os.walk(install):
        for name in files:
            path = Path(folder) / name
            key = str(path.relative_to(install))
            info = path.stat()
            entry = old.get(key)
            if entry and entry[0] == info.st_size and entry[1] == info.st_mtime_ns:
                new[key] = entry
                continue
            digest = hashlib.sha256(path.read_bytes()).hexdigest()
            new[key] = [info.st_size, info.st_mtime_ns, digest]
            if entry and entry[2] != digest:
                changed.append(key)
    if old:
        changed += sorted(set(old) - set(new))
        changed += ["(new) " + key for key in sorted(set(new) - set(old))]
    if changed:
        sys.exit("gametest: the installation %s is not what the earlier runs"
                 " used; changed: %s\nRestore it, or delete %s if the change"
                 " was meant." % (install, ", ".join(changed[:10]), record))
    if new != old:
        # Replaced in one step: another runner may be reading it.
        fresh = record.with_suffix(".%d" % os.getpid())
        fresh.write_text(json.dumps(new))
        fresh.replace(record)


def prepare_install(run_dir, install, game, hd_data, settings, maps,
                    hd_files, saved_game):
    target = run_dir / "install"
    for entry in install.iterdir():
        destination = target / entry.name
        if entry.name.lower() in ("heroes3.exe",):
            continue
        if entry.is_dir():
            only = None
            if entry.name.lower() == "maps" and maps is not None:
                only = {name.lower() for name in maps}
            copy_tree(entry, destination, only)
        elif entry.stat().st_size >= LINK_SIZE:
            target.mkdir(parents=True, exist_ok=True)
            os.link(entry, destination)
        else:
            target.mkdir(parents=True, exist_ok=True)
            shutil.copy2(entry, destination)
    (target / "Games").mkdir(exist_ok=True)
    if saved_game is not None:
        shutil.copy2(saved_game, target / "Games" / SAVED_GAME)
    shutil.copy2(game, target / "HEROES3.EXE")
    if hd_data is not None:
        data = target / "_HD3_Data"
        data.mkdir()
        for name in HD_FOLDERS:
            if (hd_data / name).exists():
                copy_tree(hd_data / name, data / name)
        for name in hd_files:
            shutil.copy2(hd_data.parent / name, target / name)
        shutil.copytree(hd_data / "Settings", data / "Settings")
        write_hd_settings(data / "Settings", settings)
    return target


def expand_script(path, depth=0):
    """The script with every "include NAME" line replaced by the lines of
    scripts/NAME.test, so that scripts can share their first steps, and
    "saved-game NAME" by the steps that load it, or with "list" behind the
    name by those that only open the list it is in."""
    if depth > 8:
        sys.exit("gametest: includes nest too deep in %s" % path)
    lines = []
    for line in Path(path).read_text().splitlines():
        words = line.split("#", 1)[0].split()
        included = None
        if words[:1] == ["include"] and len(words) == 2:
            included = words[1]
        elif words[:1] == ["saved-game"] and len(words) == 2:
            included = "common/load-game"
        elif words[:1] == ["saved-game"] and words[2:] == ["list"]:
            included = "common/load-list"
        if included:
            lines.append("# " + line.strip())
            lines.append(expand_script(SCRIPTS / (included + ".test"),
                                       depth + 1).rstrip("\n"))
        elif words[:1] == ["saved-revision"]:
            # For keep_saved_game, not for the driver.
            lines.append("# " + line.strip())
        else:
            lines.append(line)
    return "\n".join(lines) + "\n"


def saved_game_of(script):
    """The NAME of a script's "saved-game NAME" or "saved-game NAME list"
    line, or None."""
    for line in Path(script).read_text().splitlines():
        words = line.split("#", 1)[0].split()
        if words[:1] == ["saved-game"]:
            if len(words) != 2 and words[2:] != ["list"]:
                sys.exit("gametest: %s: saved-game takes one name and,"
                         " at most, the word list" % script)
            return words[1]
    return None


def answer_screen_request(request, display, masks, deadline):
    """Save the picture of the display the driver waits for. When there is
    none the driver fails its script with the reason."""
    name = request.name.removesuffix(SCREEN_REQUEST)
    try:
        frame = display.still_picture(min(
            deadline, time.monotonic() + SCREEN_LIMIT))
        frame.blacken(masks)
        write_bmp(request.with_name(name + SCREEN_PICTURE), frame)
    except (OSError, ValueError) as error:
        request.with_name(name + SCREEN_REFUSAL).write_text("%s\n" % error)
    request.unlink(missing_ok=True)


def wait_for_game(process, display, out, masks, timeout):
    """The game's exit code. Until it ends, answer the driver's requests
    for pictures of the display. Raises TimeoutExpired as process.wait."""
    deadline = time.monotonic() + timeout
    while True:
        try:
            return process.wait(SCREEN_POLL)
        except subprocess.TimeoutExpired:
            if time.monotonic() >= deadline:
                raise
        for request in out.glob("*" + SCREEN_REQUEST):
            answer_screen_request(request, display, masks, deadline)


def empty_result(job):
    """The result record of a test that has not run."""
    return {"suite": job["suite"], "variant": job["variant"],
            "test": job["test"], "status": "error", "exit": None,
            "seconds": 0, "problems": [],
            "check_key_colour": job["key_colour"],
            "key_colour_areas": job["key_colour_areas"],
            "hd_set": job["hd_set"]}


def run_test(job, prefix, timeout):
    """Run one test variant; return its result record."""
    run_dir = job["dir"]
    shutil.rmtree(run_dir, ignore_errors=True)
    out = run_dir / "out"
    out.mkdir(parents=True)
    script = run_dir / "script.test"
    script.write_text(expand_script(job["script"]))
    started = time.time()
    install = prepare_install(run_dir, job["install"], job["game"],
                              job["hd_data"], job["settings"], job["maps"],
                              job["hd_files"], job["saved_game"])
    env = wine_environment(prefix, {
        "HOMM3_TEST_SCRIPT": windows_path(script),
        "HOMM3_TEST_OUTPUT": windows_path(out),
    })
    result = empty_result(job)
    display = None
    try:
        display = Display(job["display"], run_dir / "display")
        env["DISPLAY"] = display.name
        with open(run_dir / "wine.log", "wb") as log:
            process = subprocess.Popen(
                ["nice", "-n", "19", "wine", "HEROES3.EXE"], cwd=install,
                env=env, stdout=log, stderr=subprocess.STDOUT,
                stdin=subprocess.DEVNULL, start_new_session=True)
            try:
                result["exit"] = wait_for_game(
                    process, display, out, job["screen_masks"], timeout)
            except subprocess.TimeoutExpired:
                result["problems"].append("no exit within %d s" % timeout)
                # A message box or an error the driver cannot see.
                display.save(run_dir / "hung-screen.xwd")
    except Exception as error:  # a display or Wine that does not start
        result["problems"].append(str(error))
    finally:
        stop_prefix(prefix, env)
        if display:
            display.close()
    result["seconds"] = round(time.time() - started, 1)
    collect_games(install, job["install"], out,
                  {Path(SAVED_GAME)} if job["saved_game"] else set())
    # Without a seed every run makes another map.
    if re.search(r"^\s*map-seed\b", script.read_text(), re.MULTILINE):
        collect_random_maps(install, job["install"], out)
    shutil.rmtree(install, ignore_errors=True)
    judge_exit(result, run_dir)
    if job["makes_saved_game"]:
        keep_saved_game(result, out, job["makes_saved_game"])
    return result


def collect_games(install, original, out, given):
    """Keep the saved games the run wrote, in their folders: the HD edition
    has one for each map. Not those the installation has or the runner has
    given."""
    before = given | {path.relative_to(original / "Games")
                      for path in (original / "Games").rglob("*")}
    for path in (install / "Games").rglob("*"):
        name = path.relative_to(install / "Games")
        if path.is_file() and name not in before:
            (out / "games" / name).parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(path, out / "games" / name)


def collect_random_maps(install, original, out):
    """Keep the random maps the run made, as random-map.h3m, random-map-2.h3m
    and so on in the order they were made: their own names hold the time."""
    before = {path.name for path in (original / "random_maps").glob("*")}
    made = sorted((path for path in (install / "random_maps").glob("*.h3m")
                   if path.name not in before),
                  key=lambda path: path.stat().st_mtime_ns)
    # A generator that gave up leaves an empty file.
    made = [path for path in made if gzip.decompress(path.read_bytes())]
    for number, path in enumerate(made, 1):
        shutil.copy2(path, out / ("random-map%s.h3m" % (
            "-%d" % number if number > 1 else "")))


def random_map_contents(path):
    """What a random map file holds, without the map's name: the HD edition
    puts the time into it. Before the name stand the format, a flag, the
    size and whether there is an underground (docs/formats)."""
    contents = gzip.decompress(Path(path).read_bytes())
    name = 4 + 1 + 4 + 1
    length, = struct.unpack_from("<I", contents, name)
    return contents[:name] + contents[name + 4 + length:]


def keep_saved_game(result, out, target):
    """Keep the saved game a script of scripts/saves made for the tests
    that load it."""
    if result["status"] != "ran":
        return
    found = [path for path in (out / "games").rglob("*")
             if path.name.lower().endswith(SAVED_GAME.lower())]
    if len(found) != 1:
        result["status"] = "failed"
        result["problems"].append(
            "made %d saved games named ...%s, not one"
            % (len(found), SAVED_GAME))
        return
    target.parent.mkdir(parents=True, exist_ok=True)
    shutil.copy2(found[0], target)
    revision = re.search(r"^# saved-revision (\d+)$",
                         (out.parent / "script.test").read_text(),
                         re.MULTILINE)
    if revision:
        set_save_revision(target, int(revision.group(1)))


def set_save_revision(path, revision):
    """Let a saved game say it is of another revision of the format, behind
    the 8 bytes of its mark (docs/formats/saves.md): as a file an older
    edition of the game wrote. Its contents stay those of this one, so only
    the refusal can be tested with it."""
    contents = bytearray(read_saved_game(path))
    struct.pack_into("<I", contents, 8, revision)
    path.write_bytes(gzip.compress(bytes(contents)))


def judge_exit(result, run_dir):
    log = run_dir / "out" / "driver.log"
    lines = log.read_text(errors="replace").splitlines() \
        if log.exists() else []
    quit_line = next((line for line in reversed(lines) if "] quit " in line),
                     None)
    wine_log = (run_dir / "wine.log").read_text(errors="replace") \
        if (run_dir / "wine.log").exists() else ""
    if "Unhandled" in wine_log or "Backtrace:" in wine_log:
        result["problems"].append("crashed (see wine.log)")
        result["status"] = "crashed"
        return
    if quit_line is None:
        if not result["problems"]:
            result["problems"].append("ended without the driver's quit"
                                      " (exit %s)" % result["exit"])
        result["status"] = "crashed" if result["exit"] is not None \
            else "hung"
        return
    code = result["exit"]
    if code == 0:
        result["status"] = "ran"
    else:
        result["status"] = "failed"
        reason = next((line for line in lines if "] line " in line), None)
        result["problems"].append(EXIT_NAMES.get(code, "exit %s" % code)
                                  + (": " + reason.split("] ", 1)[1]
                                     if reason else ""))


# --------------------------------------------------------------------------
# Comparing a run with the references


def compare(result, run_dir, references, manifest, suite, hd_root, accepted):
    """Compare a run's dumps with the manifest and with the HD mod's
    pictures; record new, changed and unlike files. A test passes when it
    ran and everything matches."""
    out = run_dir / "out"
    prefix = "%s/%s/" % (result["variant"], result["test"])
    produced = {}
    for path in sorted(out.iterdir()) if out.exists() else []:
        if path.name in DRIVER_FILES or not path.is_file():
            continue
        if path.suffix == ".bmp":
            frame = read_bmp(path)
            # Only at 32 bits: 16-bit pixels round art near cyan to it. The
            # display is no proof either: it shows such pixels widened, and
            # filters make colours of their own.
            if result.get("check_key_colour") and frame.bits == 32 \
                    and not path.name.endswith(SCREEN_PICTURE):
                count, first = frame.key_pixels(
                    result.get("key_colour_areas", ()))
                if count:
                    result["problems"].append(
                        "%s: %d pixels of the transparent colour 00ffff,"
                        " the first at %d,%d" % ((path.name, count) + first))
                    result["key_colour"] = True
            produced[path.stem + ".png"] = {"hash": frame.digest,
                                            "format": frame.format,
                                            "source": path, "frame": frame}
        elif path.suffix == ".txt":
            produced[path.name] = {"hash": hashlib.sha256(
                path.read_bytes()).hexdigest(), "format": "text",
                "source": path}
        elif path.suffix == ".h3m":
            produced[path.name] = {"hash": hashlib.sha256(
                random_map_contents(path)).hexdigest(), "format": "map",
                "source": path}
    result["artifacts"] = []
    for name, item in produced.items():
        key = prefix + name
        entry = manifest.get(key)
        record = {"key": key, "name": name, "hash": item["hash"],
                  "format": item["format"], "source": str(item["source"])}
        if entry is None:
            record["state"] = "new"
        elif entry["hash"] == item["hash"]:
            record["state"] = "same"
        else:
            record["state"] = "changed"
        if record["state"] != "same":
            preview(record, item, run_dir, references, suite, entry)
        result["artifacts"].append(record)
    if result["status"] == "ran":
        for key in manifest:
            if key.startswith(prefix) and key[len(prefix):] not in produced:
                result["artifacts"].append({"key": key, "name":
                                            key[len(prefix):],
                                            "state": "missing"})
    if hd_root is not None and result.get("hd_set"):
        compare_run_with_hd(
            result, hd_root, accepted,
            {name: (item["frame"].width, item["frame"].height,
                    item["frame"].rgb())
             for name, item in produced.items() if "frame" in item},
            {name: item["source"].read_text()
             for name, item in produced.items() if item["format"] == "text"},
            {name: random_map_contents(item["source"])
             for name, item in produced.items() if item["format"] == "map"},
            run_dir / "preview")
        result["problems"] += [hd_problem(record)
                               for record in unlike_hd(result)]
    states = {a["state"] for a in result["artifacts"]}
    if result["status"] == "ran":
        if "changed" in states or "missing" in states \
                or result.get("key_colour"):
            result["status"] = "failed"
        elif "new" in states:
            result["status"] = "unapproved"
        elif unlike_hd(result):
            result["status"] = UNLIKE_HD
        else:
            result["status"] = "passed"


def preview(record, item, run_dir, references, suite, entry):
    """PNG copies of a new or changed picture, the reference and their
    difference, for the index."""
    if "frame" not in item:
        return
    frame = item["frame"]
    rgb = frame.rgb()
    shown = run_dir / "preview"
    shown.mkdir(exist_ok=True)
    record["png"] = str(shown / record["name"])
    write_png(record["png"], frame.width, frame.height, rgb)
    if entry is None or references is None:
        return
    reference = references / suite / record["key"]
    if not reference.exists():
        record["note"] = "the reference file is missing"
        return
    width, height, old = read_png(reference)
    record["reference"] = str(reference)
    if (width, height) != (frame.width, frame.height):
        record["note"] = "size %dx%d, reference %dx%d" % (
            frame.width, frame.height, width, height)
        return
    stored = frame_from_rgb(width, height, entry["format"], old)
    if stored.digest != entry["hash"]:
        record["note"] = "the reference file is not the approved one"
    record["difference"] = str(shown / ("diff-" + record["name"]))
    record["pixels"] = write_difference(record["difference"], width,
                                        height, old, rgb)


# --------------------------------------------------------------------------
# Comparing with the HD mod's own pictures. A set, <WxH>-mode<N> in the
# hd-references folder, holds what the mod showed when it played our
# scripts at that size and renderer mode: the pictures and window lists of
# `start` directly, those of any other script in a folder of its name.

# Different pixels are gathered in cells of this many pixels, and touching
# cells make one region.
CELL = 32

# HD+ writes the two counters of its password protection behind a random
# map's end, where nothing reads on; this is what 0 looks like in them.
HD_MAP_TAIL = bytes.fromhex("4f2801007a500200")

HD_SAME = "identical"
HD_ACCEPTED = "identical outside accepted differences"
HD_DIFFERS = "differs"


def load_accepted():
    """The accepted differences: rectangles of pictures and text of window
    lists that need not be the mod's, each with the reason."""
    if not ACCEPTED_FILE.exists():
        return {"pictures": [], "windows": []}
    with open(ACCEPTED_FILE, "rb") as file:
        data = tomllib.load(file)
    for kind, fields in (("pictures", ("areas",)), ("windows", ("hd",
                                                                "ours"))):
        for entry in data.setdefault(kind, []):
            if not entry.get("files") or not entry.get("reason", "").strip() \
                    or any(field not in entry for field in fields):
                sys.exit("gametest: an entry of [[%s]] in %s needs files,"
                         " reason and %s: %s" % (kind, ACCEPTED_FILE,
                                                 " and ".join(fields), entry))
            for area in entry.get("areas", []):
                if len(area) != 4 or min(area[2:]) <= 0:
                    sys.exit("gametest: %s is not an area [X, Y, W, H] in %s"
                             % (area, ACCEPTED_FILE))
    return data


def accepted_for(entries, key):
    return [entry for entry in entries
            if any(fnmatch.fnmatchcase(key, glob) for glob in entry["files"])]


def join_regions(cells):
    """Join touching cells (diagonals too) into regions, largest first:
    [different pixels, x, y, width, height]."""
    left, found = dict(cells), []
    while left:
        group = [left.popitem()]
        at = 0
        while at < len(group):
            (cx, cy), _ = group[at]
            at += 1
            for near in [(cx + dx, cy + dy) for dx in (-1, 0, 1)
                         for dy in (-1, 0, 1)]:
                if near in left:
                    group.append((near, left.pop(near)))
        boxes = [box for _, box in group]
        x0, y0 = min(b[0] for b in boxes), min(b[1] for b in boxes)
        x1, y1 = max(b[2] for b in boxes), max(b[3] for b in boxes)
        found.append([sum(b[4] for b in boxes), x0, y0, x1 - x0 + 1,
                      y1 - y0 + 1])
    return sorted(found, reverse=True)


def compare_pixels(width, height, theirs, ours, areas):
    """Compare two pictures of 8-bit RGB rows. Returns the regions that
    differ outside the areas, the number of different pixels in each area,
    a picture of it all: the mod's, darkened, with the differences in
    magenta, those inside an area in green; and the largest difference of
    a colour level outside the areas, which tells a filter's rounding from
    another picture."""
    cells = {}
    step = 0
    inside = [0] * len(areas)
    shown = bytearray(c >> 2 for c in theirs)
    row = width * 3
    for y in range(height):
        start = y * row
        a, b = theirs[start:start + row], ours[start:start + row]
        if a == b:
            continue
        here = [(number, area[0], area[0] + area[2])
                for number, area in enumerate(areas)
                if area[1] <= y < area[1] + area[3]]
        for x in range(width):
            i = x * 3
            if a[i:i + 3] == b[i:i + 3]:
                continue
            number = next((number for number, left, right in here
                           if left <= x < right), None)
            if number is not None:
                inside[number] += 1
                shown[start + i:start + i + 3] = b"\x00\xc0\x00"
                continue
            shown[start + i:start + i + 3] = b"\xff\x00\xff"
            step = max(step, abs(a[i] - b[i]), abs(a[i + 1] - b[i + 1]),
                       abs(a[i + 2] - b[i + 2]))
            box = cells.setdefault((x // CELL, y // CELL), [x, y, x, y, 0])
            box[0], box[1] = min(box[0], x), min(box[1], y)
            box[2], box[3] = max(box[2], x), max(box[3], y)
            box[4] += 1
    return join_regions(cells), inside, bytes(shown), step


def compare_picture_with_hd(key, width, height, rgb, reference, accepted,
                            shown):
    """Compare one picture with the mod's. key is the mod's picture's path
    in the hd-references folder; the preview of ours and the picture of
    the differences go to the folder shown."""
    record = {"key": key, "picture": str(reference), "regions": [],
              "accepted": []}
    their_width, their_height, theirs = read_png(reference)
    if (width, height) != (their_width, their_height):
        record["verdict"] = HD_DIFFERS
        record["note"] = "ours is %dx%d, HD's %dx%d" % (
            width, height, their_width, their_height)
        return record
    if rgb == theirs:
        record["verdict"] = HD_SAME
        return record
    areas = [(area, entry["reason"])
             for entry in accepted_for(accepted["pictures"], key)
             for area in entry["areas"]]
    record["regions"], inside, difference, record["step"] = compare_pixels(
        width, height, theirs, rgb, [area for area, _ in areas])
    record["accepted"] = [{"area": area, "pixels": pixels, "reason": reason}
                          for (area, reason), pixels in zip(areas, inside)]
    record["verdict"] = HD_DIFFERS if record["regions"] else HD_ACCEPTED
    shown.mkdir(parents=True, exist_ok=True)
    name = Path(key).name
    record["ours"] = str(shown / name)
    write_png(record["ours"], width, height, rgb)
    record["difference"] = str(shown / ("hd-" + name))
    write_png(record["difference"], width, height, difference)
    return record


def compare_windows_with_hd(key, text, reference, accepted):
    """Compare a window list with the mod's, line by line, after putting
    our text for the mod's where hd-accepted.toml says so."""
    record = {"key": key, "picture": str(reference), "regions": [],
              "accepted": []}
    theirs = Path(reference).read_text()
    if text == theirs:
        record["verdict"] = HD_SAME
        return record
    for entry in accepted_for(accepted["windows"], key):
        if entry["hd"] in theirs:
            theirs = theirs.replace(entry["hd"], entry["ours"])
            record["accepted"].append({"hd": entry["hd"], "ours":
                                       entry["ours"], "reason":
                                       entry["reason"]})
    record["lines"] = [line for line in difflib.ndiff(
        theirs.splitlines(), text.splitlines()) if line[0] in "+-"]
    record["verdict"] = HD_DIFFERS if record["lines"] else HD_ACCEPTED
    return record


def hd_problem(record):
    """One line about a difference from the mod's picture."""
    text = "%s differs from HD's" % record["key"]
    if record.get("note"):
        return text + ": " + record["note"]
    if "lines" in record:
        return text + ": " + "; ".join(record["lines"])
    regions = record["regions"]
    return text + (": %d pixels by up to %d levels in %d regions, the largest"
                   " %s" % (sum(region[0] for region in regions),
                            record["step"], len(regions),
                            ", ".join("%d,%d %dx%d" % tuple(region[1:])
                                      for region in regions[:3])))


def compare_map_with_hd(key, contents, reference):
    """A random map from the same seed is the mod's to the last byte."""
    record = {"key": key, "picture": str(reference), "verdict": HD_SAME,
              "regions": [], "accepted": []}
    theirs = random_map_contents(reference).removesuffix(HD_MAP_TAIL)
    if contents != theirs:
        first = next((at for at, pair in enumerate(zip(contents, theirs))
                      if pair[0] != pair[1]), min(len(contents), len(theirs)))
        record["verdict"] = HD_DIFFERS
        record["note"] = ("another map: %d bytes, the mod's %d, the first"
                          " different one at %d" % (len(contents),
                                                    len(theirs), first))
    return record


def compare_run_with_hd(result, root, accepted, pictures, texts, maps,
                        shown):
    """Compare a run's pictures {name: (width, height, rgb)}, window lists
    {name: text} and random maps {name: contents} with the mod's of the same
    script. The verdicts go to the result's records; the mod's pictures without one of ours, and
    ours without one of the mod's, are listed."""
    folder = Path(result["hd_set"])
    if result["test"] != "start":
        folder = folder / result["test"]
    recorded = {path.name for path in (root / folder).glob("*")
                if path.suffix in (".png", ".txt", ".h3m")} \
        if (root / folder).is_dir() else set()
    result["hd_folder"] = str(folder)
    made = set(pictures) | set(texts) | set(maps)
    result["hd_not_recorded"] = sorted(made - recorded)
    result["hd_not_made"] = sorted(recorded - made)
    result["hd"] = []
    for name in sorted(recorded & made):
        key = (folder / name).as_posix()
        if name in maps:
            record = compare_map_with_hd(key, maps[name], root / key)
        elif name in texts:
            record = compare_windows_with_hd(key, texts[name],
                                             root / key, accepted)
        else:
            record = compare_picture_with_hd(key, *pictures[name], root / key,
                                             accepted, shown)
        result["hd"].append(record)


def read_saved_game(path):
    """The contents of a saved game. Its checksum covers only the end
    (docs/formats/saves.md), so gzip would refuse it."""
    return zlib.decompressobj(-zlib.MAX_WBITS).decompress(
        Path(path).read_bytes()[10:])


def saved_game_note(ours, theirs):
    """When the mod's pictures were made from another saved game than ours,
    how much of it differs. A few hundred bytes are no other game: places
    for spells a town does not have, whose memory the game never set."""
    if not theirs.is_file():
        return None
    ours, theirs = read_saved_game(ours), read_saved_game(theirs)
    if ours == theirs:
        return None
    if len(ours) != len(theirs):
        return ("the mod played another saved game: %d bytes, ours %d"
                % (len(theirs), len(ours)))
    return ("the mod played another saved game: %d of %d bytes differ"
            % (sum(a != b for a, b in zip(ours, theirs)), len(ours)))


def unlike_hd(result):
    return [record for record in result.get("hd", [])
            if record["verdict"] == HD_DIFFERS]


# --------------------------------------------------------------------------
# The index of new and changed pictures


def picture_row(cells):
    """Pictures side by side, each with a label over it."""
    return "<table><tr>" + "".join(
        "<td>%s<br><a href='file://%s'><img src='file://%s'></a></td>" % (
            html.escape(label), html.escape(path), html.escape(path))
        for label, path in cells) + "</tr></table>"


def hd_index(results, note):
    """The part of the index about the HD mod's pictures: a table of every
    picture with its verdict, then ours, the mod's and the difference of
    each one that is not identical."""
    results = [result for result in results if "hd" in result]
    if not results and not note:
        return []
    parts = ["<h1>Compared with the HD mod</h1>"]
    if note:
        return parts + ["<p>%s</p>" % html.escape(note)]
    verdicts = [record["verdict"] for result in results
                for record in result["hd"]]
    parts.append("<p>%s. Magenta: different. Green: different inside an"
                 " accepted rectangle (tests/game/hd-accepted.toml).</p>"
                 % ", ".join("%d %s" % (verdicts.count(verdict), verdict)
                             for verdict in (HD_SAME, HD_ACCEPTED,
                                             HD_DIFFERS)))
    parts.append("<table class=hd><tr><th>HD's file<th>test<th>verdict"
                 "<th>pixels<th>regions: pixels in x,y width x height</tr>")
    details = []
    for result in results:
        test = "/".join(filter(None, (result["suite"], result["variant"],
                                      result["test"])))
        for record in result["hd"]:
            regions = record["regions"]
            where = "; ".join("%d in %d,%d %dx%d" % tuple(region)
                              for region in regions[:8])
            if len(regions) > 8:
                where += "; and %d more" % (len(regions) - 8)
            where = "; ".join(filter(None, [record.get("note"), where]
                                     + record.get("lines", [])))
            anchor = "hd-%d" % len(details)
            details.append((anchor, test, record))
            link = "file://" + record["picture"] \
                if record["verdict"] == HD_SAME else "#" + anchor
            parts.append(
                "<tr class='%s'><td><a href='%s'>%s</a><td>%s<td>%s<td>%s"
                "<td>%s</tr>" % (
                    record["verdict"].split()[0], html.escape(link),
                    html.escape(record["key"]), html.escape(test),
                    record["verdict"],
                    sum(region[0] for region in regions) or "",
                    html.escape(where)))
        if result.get("hd_saved_game"):
            parts.append("<tr class=none><td><td>%s<td colspan=3>%s</tr>" % (
                html.escape(test), html.escape(result["hd_saved_game"])))
        for label, names in (("HD's picture has none of ours",
                              result["hd_not_made"]),
                             ("not recorded on HD",
                              result["hd_not_recorded"])):
            if names:
                parts.append("<tr class=none><td>%s<td>%s<td>%s<td><td>"
                             "</tr>" % (html.escape(", ".join(names)),
                                        html.escape(test), label))
    parts.append("</table>")
    for anchor, test, record in details:
        if record["verdict"] == HD_SAME:
            continue
        parts.append("<h2 id=%s>%s &mdash; %s (%s)</h2>" % (
            anchor, html.escape(record["key"]), record["verdict"],
            html.escape(test)))
        if "ours" in record:
            parts.append(picture_row([
                ("ours", record["ours"]), ("HD", record["picture"]),
                ("%d pixels differ, by up to %d levels" % (sum(
                    region[0] for region in record["regions"]),
                    record["step"]), record["difference"])]))
        for line in record.get("lines", []):
            parts.append("<p><code>%s</code></p>" % html.escape(line))
        if record["accepted"]:
            parts.append("<ul>")
            for item in record["accepted"]:
                what = "%d,%d %dx%d, %d pixels" % (*item["area"],
                                                   item["pixels"]) \
                    if "area" in item else "%s / ours %s" % (item["hd"],
                                                              item["ours"])
                parts.append("<li>accepted: %s: %s</li>" % (
                    html.escape(what), html.escape(item["reason"])))
            parts.append("</ul>")
    return parts


def write_index(results_dir, results, hd_note=None):
    rows = []
    for result in results:
        for item in result.get("artifacts", []):
            if item["state"] in ("same",):
                continue
            rows.append((result, item))
    parts = ["<!DOCTYPE html><meta charset=utf-8><title>Game tests</title>",
             "<style>body{font:14px sans-serif;background:#222;color:#ddd}"
             "img{max-width:32vw;image-rendering:pixelated}"
             "td{vertical-align:top;padding:4px}"
             "h2{font-size:15px;margin:24px 0 4px}"
             "a{color:#8cf}.hd td,.hd th{text-align:left;border-top:1px"
             " solid #444}.differs td{color:#f8a}.none td{color:#888}"
             "</style>",
             "<h1>New and changed results</h1>",
             "<p>Approve with <code>tools/gametest.py approve SUITE "
             "GLOB</code>; a changed picture fails until approved.</p>"]
    if not rows:
        parts.append("<p>Nothing new or changed.</p>")
    for result, item in rows:
        parts.append("<h2>%s %s &mdash; %s</h2>" % (
            html.escape(result["suite"]), html.escape(item["key"]),
            html.escape(item["state"] + (": " + item["note"]
                                         if item.get("note") else ""))))
        if "png" in item:
            cells = []
            if "reference" in item:
                cells.append(("reference", item["reference"]))
            cells.append(("this run", item["png"]))
            if "difference" in item:
                cells.append(("%d pixels differ" % item["pixels"],
                              item["difference"]))
            parts.append(picture_row(cells))
        elif item.get("source"):
            parts.append("<p><a href='file://%s'>%s</a></p>" % (
                html.escape(item["source"]), html.escape(item["source"])))
    parts += hd_index(results, hd_note)
    (results_dir / "index.html").write_text("\n".join(parts))


# --------------------------------------------------------------------------
# Commands


def make_job(suite, variant, test, script, maps):
    """One run of a script with a variant's display and settings."""
    return {"suite": suite["name"], "variant": variant["name"],
            "test": test, "display": variant["display"],
            "settings": variant.get("settings", {}), "hd": suite["hd"],
            "key_colour": not suite.get("allow-key-colour", False),
            "key_colour_areas": variant.get("key-colour-areas", []),
            "hd_set": variant.get("hd-reference"),
            "screen_masks": variant.get("screen-masks", []),
            "hd_files": variant.get("hd-files", []),
            "maps": None if maps == "all" else maps, "script": script,
            "saved_game": None, "makes_saved_game": None}


def plan(args, suites):
    """The (suite, variant, test) runs selected on the command line."""
    if getattr(args, "script", None):
        # try: one script, with the settings of one variant of a suite.
        suite_name, _, variant_name = args.variant.partition("/")
        suite = suites.get(suite_name)
        variants = [v for v in (suite or {}).get("variants", [])
                    if v["name"] == variant_name or not variant_name]
        if not variants:
            sys.exit("gametest: no variant %s" % args.variant)
        script = Path(args.script).resolve()
        job = make_job(suite, variants[0], script.stem, script,
                       suite.get("maps", "all"))
        job.update({"key_colour": False, "key_colour_areas": [],
                    "hd_set": None})
        return [job], []
    names = args.suites or [name for name, suite in suites.items()
                            if suite.get("kind", "game") == "game"]
    jobs = []
    skipped = []
    for name in names:
        if name not in suites:
            sys.exit("gametest: no suite %s in %s" % (name, SUITES_FILE))
        suite = suites[name]
        if name == SAVES_SUITE:
            jobs += [save_job(suites, path.stem)
                     for path in sorted(SAVES.glob("*.test"))
                     if selected(args, name, suite["variants"][0]["name"],
                                 path.stem)]
            continue
        for variant in suite["variants"]:
            for entry in suite["tests"]:
                # A test is a script name, or a table naming the script
                # and the variants it runs in.
                maps = suite.get("maps")
                if isinstance(entry, dict):
                    test = entry["name"]
                    if variant["name"] not in entry.get(
                            "variants", [variant["name"]]):
                        continue
                    maps = entry.get("maps", maps)
                else:
                    test = entry
                if test not in variant.get("tests", [test]) \
                        or not selected(args, name, variant["name"], test):
                    continue
                jobs.append(make_job(suite, variant, test,
                                     SCRIPTS / (test + ".test"), maps))
            for test, why in suite["skipped"].items():
                skipped.append({"suite": name, "variant": variant["name"],
                                "test": test, "status": "skipped",
                                "problems": [why]})
    return jobs, skipped


def selected(args, suite, variant, test):
    label = "%s/%s/%s" % (suite, variant, test)
    return not args.only or any(fnmatch.fnmatch(label, pattern)
                                for pattern in args.only)


def save_job(suites, name):
    """The run of scripts/saves/NAME.test, which makes a saved game."""
    suite = suites[SAVES_SUITE]
    maps = suite.get("script-maps", {}).get(name, suite.get("maps", "all"))
    return make_job(suite, suite["variants"][0], name,
                    SAVES / (name + ".test"), maps)


def plan_saved_games(jobs, skipped, suites, results_dir, hd_references):
    """Give each job the file of the saved game it loads or makes, and
    return the runs that make them, which come first: those selected and
    those the other jobs need. A job whose saved game the HD mod should have
    made, and which is not there, goes to the skipped ones."""
    saves = {job["test"]: job for job in jobs
             if job["suite"] == SAVES_SUITE and job["script"].parent == SAVES}
    others = [job for job in jobs if saves.get(job["test"]) is not job]
    for job in list(others):
        name = saved_game_of(job["script"])
        if not name:
            continue
        if not job["hd"]:
            sys.exit("gametest: %s loads the saved game %s, but saved games"
                     " are made with the HD data" % (job["script"], name))
        if name.startswith(MOD_SAVES):
            job["saved_game"] = hd_references and hd_references \
                / "saved-games" / (name + ".GM1")
            if not job["saved_game"] or not job["saved_game"].is_file():
                others.remove(job)
                skipped.append({
                    "suite": job["suite"], "variant": job["variant"],
                    "test": job["test"], "status": "skipped", "problems": [
                        "no saved game %s of the HD mod's" % name]})
            continue
        if name not in saves:
            saves[name] = save_job(suites, name)
        job["saved_game"] = results_dir / "saved-games" / (name + ".GM1")
    for name, job in saves.items():
        job["makes_saved_game"] = results_dir / "saved-games" / (
            name + ".GM1")
    return list(saves.values()), others


def command_run(args):
    load_config(args)
    suites = load_suites()
    if args.install is None or not args.install.is_dir():
        sys.exit("gametest: give the game installation with --install,"
                 " HOMM3_TEST_INSTALL or %s" % CONFIG_FILE)
    game = Path(args.game).resolve()
    if not game.is_file():
        sys.exit("gametest: no game at %s" % game)
    jobs, skipped = plan(args, suites)
    for job in jobs:
        if not job["script"].exists():
            sys.exit("gametest: no script %s" % job["script"])
    stamp = datetime.datetime.now().strftime("%Y%m%d-%H%M%S")
    results_dir = results_root(args.work) / (stamp + "-" + args.label)
    save_jobs, jobs = plan_saved_games(jobs, skipped, suites, results_dir,
                                       args.hd_references)
    for job in save_jobs + jobs:
        if job["hd"] and (args.hd_data is None
                          or not args.hd_data.is_dir()):
            sys.exit("gametest: the %s suite needs the HD data folder"
                     " (--hd-data, HOMM3_TEST_HD_DATA)" % job["suite"])
        for name in job["hd_files"]:
            if not (args.hd_data.parent / name).is_file():
                sys.exit("gametest: %s/%s needs HD's %s beside %s" % (
                    job["suite"], job["variant"], name, args.hd_data))
        if not job["script"].exists():
            sys.exit("gametest: no script %s" % job["script"])
    accepted = load_accepted()
    hd_note = None
    if args.command != "try" and any(job["hd_set"] for job in jobs):
        hd_note = hd_references_missing(args.hd_references)
        if hd_note:
            args.hd_references = None
            print(hd_note, file=sys.stderr)
    install_fingerprint(args.install, args.references or args.work)
    commit = tree_commit()
    print("Tree %s at %s; game %s, built %s" % (
        ROOT, commit, game, time.strftime(
            "%Y-%m-%d %H:%M", time.localtime(game.stat().st_mtime))),
        file=sys.stderr)
    for job in save_jobs + jobs:
        job.update({"dir": results_dir / job["suite"] / job["variant"]
                    / job["test"], "game": game, "install": args.install,
                    "hd_data": args.hd_data if job["hd"] else None})
    prefixes = args.work / "prefixes"
    prefixes.mkdir(parents=True, exist_ok=True)
    with open(prefixes / ".lock", "w") as lock:
        fcntl.flock(lock, fcntl.LOCK_EX)
        proto = make_prototype(prefixes)
    workers = queue.Queue()
    locks = []
    # The pool has MAX_WORKERS prefixes. One is ours while we hold its
    # lock, so runners started side by side share the pool; a runner
    # that finds every prefix taken waits for one.
    wanted = min(max(1, args.jobs), MAX_WORKERS)
    waited = False
    while not locks:
        for number in range(MAX_WORKERS):
            if len(locks) == wanted:
                break
            handle = open(prefixes / ("w%d.lock" % number), "w")
            try:
                fcntl.flock(handle, fcntl.LOCK_EX | fcntl.LOCK_NB)
            except BlockingIOError:
                handle.close()
                continue
            locks.append(handle)
            workers.put(worker_prefix(prefixes, proto, number))
        if not locks:
            if not waited:
                print("Waiting for a Wine prefix of the pool",
                      file=sys.stderr)
                waited = True
            time.sleep(5)
    manifests = {}
    results = []
    print("Running %d test runs with %d workers; results in %s"
          % (len(save_jobs) + len(jobs), workers.qsize(), results_dir),
          file=sys.stderr)

    def work(job):
        if job["saved_game"] and not job["saved_game"].is_file():
            result = empty_result(job)
            result["status"] = "failed"
            result["problems"].append(
                "its saved game was not made: see %s" % (
                    results_dir / SAVES_SUITE))
        else:
            prefix = workers.get()
            try:
                result = run_test(job, prefix, args.timeout)
            finally:
                workers.put(prefix)
        suite = job["suite"]
        if args.command == "try":
            # Nothing to compare: keep everything for the person trying.
            print("%s: %s, output in %s" % (job["test"], result["status"],
                                           job["dir"] / "out"),
                  file=sys.stderr)
            for problem in result["problems"]:
                print("    " + problem, file=sys.stderr)
            return result
        if suite not in manifests:
            manifests[suite] = read_manifest(suite)
        compare(result, job["dir"], args.references, manifests[suite],
                suite, args.hd_references, accepted)
        if job["saved_game"] and result.get("hd") \
                and results_dir in job["saved_game"].parents:
            result["hd_saved_game"] = saved_game_note(
                job["saved_game"], args.hd_references / "saved-games"
                / job["saved_game"].name)
        if result["status"] == "passed":
            # A pass keeps only the pictures beside the HD mod's that the
            # index shows; results.json has its record. A saved game it
            # made is in saved-games.
            for path in job["dir"].iterdir():
                if path.name == "preview" and path.is_dir():
                    continue
                if path.is_dir():
                    shutil.rmtree(path, ignore_errors=True)
                else:
                    path.unlink(missing_ok=True)
            if not any(job["dir"].iterdir()):
                job["dir"].rmdir()
        else:
            job["dir"].mkdir(parents=True, exist_ok=True)
            (job["dir"] / "result.json").write_text(json.dumps(result,
                                                                indent=1))
        line = "%-10s %s/%s/%s (%.0f s)" % (
            result["status"], job["suite"], job["variant"], job["test"],
            result["seconds"])
        for problem in result["problems"]:
            line += "\n           " + problem
        if result.get("hd_saved_game"):
            line += "\n           note: " + result["hd_saved_game"]
        changed = [a["name"] for a in result.get("artifacts", [])
                   if a["state"] in ("new", "changed", "missing")]
        if changed:
            line += "\n           " + ", ".join(
                "%s %s" % (a["state"], a["name"])
                for a in result["artifacts"]
                if a["state"] in ("new", "changed", "missing"))
        print(line, file=sys.stderr)
        return result

    # The saved games first: list waits until all of them are made.
    with concurrent.futures.ThreadPoolExecutor(workers.qsize()) as pool:
        results = list(pool.map(work, save_jobs))
        results += list(pool.map(work, jobs))
    if save_jobs:
        print("Saved games: %s" % (results_dir / "saved-games"),
              file=sys.stderr)
    if args.command == "try":
        return 0 if all(r["status"] == "ran" for r in results) else 1
    results_dir.mkdir(parents=True, exist_ok=True)
    (results_dir / "results.json").write_text(json.dumps(
        {"game": str(game), "root": str(ROOT), "commit": commit,
         "built": game.stat().st_mtime, "hd_note": hd_note,
         "results": results + skipped}, indent=1))
    write_index(results_dir, results, hd_note)
    latest = results_root(args.work) / "latest"
    latest.unlink(missing_ok=True)
    latest.symlink_to(results_dir.name)
    prune_results(args.work, KEEP_RESULTS)
    if args.approve_all:
        approve(results_dir, args.references, None, None, replace=True)
        for result in results:
            if result.get("exit") == 0 and result["status"] in (
                    "unapproved", "failed"):
                result["status"] = UNLIKE_HD if unlike_hd(result) \
                    else "passed"
                for item in result.get("artifacts", []):
                    item["state"] = "same"
    print_summary(results + skipped)
    print("Index of new and changed pictures: %s"
          % (results_dir / "index.html"), file=sys.stderr)
    return 0 if all(r["status"] in ("passed", "skipped")
                    for r in results + skipped) else 1


def hd_references_missing(folder):
    """Why nothing is compared with the HD mod's pictures, or None."""
    if folder is None:
        return ("Not compared with the HD mod's pictures: no hd-references"
                " in %s" % CONFIG_FILE)
    if not (folder / "index.tsv").is_file():
        return ("Not compared with the HD mod's pictures: %s has no"
                " index.tsv" % folder)
    return None


def read_picture(path):
    """(width, height, 8-bit RGB) of a picture the driver or this runner
    wrote."""
    if Path(path).suffix == ".bmp":
        frame = read_bmp(path)
        return frame.width, frame.height, frame.rgb()
    return read_png(path)


def folder_results(pictures, hd_set):
    """Results for a folder of pictures laid out like the set: those of
    `start` directly, those of any other script in a folder of its name."""
    folders = [("start", pictures)] + [
        (path.name, path) for path in sorted(pictures.iterdir())
        if path.is_dir()]
    return [({"suite": "", "variant": "", "test": test, "hd_set": hd_set,
              "artifacts": []}, folder) for test, folder in folders]


def command_compare_hd(args):
    """Compare pictures that exist with the mod's again: those the last
    run kept, or a folder of them laid out like one of the mod's sets."""
    load_config(args)
    missing = hd_references_missing(args.hd_references)
    if missing:
        sys.exit("gametest: " + missing)
    accepted = load_accepted()
    data = None
    if args.pictures:
        if not args.set or not (args.hd_references / args.set).is_dir():
            sys.exit("gametest: name one of HD's sets: " + ", ".join(sorted(
                path.name for path in args.hd_references.glob("*-mode*"))))
        out = Path(args.results or args.work / "compare-hd")
        runs = folder_results(Path(args.pictures), args.set)
    else:
        out = Path(args.results) if args.results else \
            (results_root(args.work) / "latest").resolve()
        data = json.loads((out / "results.json").read_text())
        runs = [(result, out / result["suite"] / result["variant"]
                 / result["test"] / "out") for result in data["results"]
                if "hd" in result]
    results = []
    for result, folder in runs:
        if data and not folder.is_dir():
            # A test that passed keeps only the pictures shown before.
            for record in result["hd"]:
                if "ours" in record:
                    record.update(compare_picture_with_hd(
                        record["key"], *read_png(record["ours"]),
                        args.hd_references / record["key"], accepted,
                        Path(record["ours"]).parent))
        else:
            files = sorted(folder.glob("*.*")) if folder.is_dir() else []
            compare_run_with_hd(
                result, args.hd_references, accepted,
                {path.stem + ".png": read_picture(path) for path in files
                 if path.suffix in (".bmp", ".png")
                 and path.name not in DRIVER_FILES},
                {path.name: path.read_text() for path in files
                 if path.suffix == ".txt" and path.name not in DRIVER_FILES},
                {path.name: random_map_contents(path) for path in files
                 if path.suffix == ".h3m"},
                folder.parent / "preview" if data
                else out / "preview" / args.set / result["test"])
        result["problems"] = [
            problem for problem in result.get("problems", [])
            if " differs from HD's: " not in problem] \
            + [hd_problem(record) for record in unlike_hd(result)]
        if data and result["status"] in ("passed", UNLIKE_HD):
            result["status"] = UNLIKE_HD if unlike_hd(result) else "passed"
        results.append(result)
        for record in result["hd"]:
            print(hd_problem(record) if record["verdict"] == HD_DIFFERS
                  else "%s: %s" % (record["key"], record["verdict"]))
    out.mkdir(parents=True, exist_ok=True)
    if data:
        (out / "results.json").write_text(json.dumps(data, indent=1))
    write_index(out, data["results"] if data else results)
    print("Index: %s" % (out / "index.html"), file=sys.stderr)
    return 1 if any(unlike_hd(result) for result in results) else 0


def results_root(work):
    """Each working tree keeps its own results, so that runners of other
    trees never delete them."""
    name = "%s-%s" % (ROOT.name, hashlib.sha256(
        str(ROOT).encode()).hexdigest()[:8])
    return work / "results" / name


def tree_commit():
    try:
        commit = subprocess.run(["git", "-C", str(ROOT), "rev-parse",
                                 "--short", "HEAD"], capture_output=True,
                                text=True, timeout=30).stdout.strip()
        dirty = subprocess.run(["git", "-C", str(ROOT), "status",
                                "--porcelain", "--untracked-files=no"],
                               capture_output=True, text=True,
                               timeout=30).stdout.strip()
    except (OSError, subprocess.TimeoutExpired):
        return "unknown"
    return (commit or "unknown") + (" with changes" if dirty else "")


def prune_results(work, keep):
    """Keep this tree's newest runs; a run that failed, or has not
    finished, is kept for a day whatever its place."""
    runs = sorted(p for p in results_root(work).glob("*-*") if p.is_dir())
    now = time.time()
    for old in runs[:-keep] if keep else runs:
        summary = old / "results.json"
        failed = True
        if summary.exists():
            data = json.loads(summary.read_text())
            failed = any(r["status"] not in ("passed", "skipped")
                         for r in data["results"])
        if failed and now - old.stat().st_mtime < 86400:
            continue
        shutil.rmtree(old, ignore_errors=True)


def disk_usage(path):
    """Bytes under path, each hard-linked file counted once."""
    seen = set()
    total = 0
    for folder, _, files in os.walk(path):
        for name in files:
            try:
                info = os.lstat(os.path.join(folder, name))
            except OSError:
                continue
            if (info.st_dev, info.st_ino) in seen:
                continue
            seen.add((info.st_dev, info.st_ino))
            total += info.st_blocks * 512
    return total


def command_clean(args):
    """Delete this tree's old results, or with --all all of them and,
    when no runner is using it, the pool of Wine prefixes."""
    load_config(args)
    if args.all:
        shutil.rmtree(results_root(args.work), ignore_errors=True)
        prefixes = args.work / "prefixes"
        handles = []
        try:
            for number in range(MAX_WORKERS):
                handle = open(prefixes / ("w%d.lock" % number), "w")
                handles.append(handle)
                fcntl.flock(handle, fcntl.LOCK_EX | fcntl.LOCK_NB)
            for entry in prefixes.iterdir():
                if entry.is_dir():
                    shutil.rmtree(entry, ignore_errors=True)
        except (BlockingIOError, FileNotFoundError):
            print("The Wine prefixes are in use; kept.", file=sys.stderr)
        finally:
            for handle in handles:
                handle.close()
    else:
        prune_results(args.work, 1)
    command_disk(args)
    return 0


def command_disk(args):
    load_config(args)
    for label, path in (("working folder", args.work),
                        ("references", args.references)):
        if path and path.exists():
            print("%-15s %7.1f MB  %s" % (label, disk_usage(path) / 1e6,
                                          path))
    return 0


# The columns of the table after a run. `check` prints the same.
SUMMARY_HEADINGS = ("tests", "passed", "failed", "unlike HD", "skipped",
                    "pictures", "as HD")


def summary_columns(result):
    """What one result adds to each column. A picture waits for approval
    when it is new or changed."""
    status = result["status"]
    return (1, status == "passed",
            status not in ("passed", "skipped", UNLIKE_HD),
            status == UNLIKE_HD, status == "skipped",
            sum(1 for a in result.get("artifacts", [])
                if a["state"] in ("new", "changed")
                and a.get("format") != "text"),
            len(result.get("hd", [])) - len(unlike_hd(result)))


def hd_column(results, suite, same):
    """How many of the files compared with the mod's are as the mod's."""
    compared = sum(len(result.get("hd", [])) for result in results
                   if result["suite"] == suite)
    return "%d/%d" % (same, compared) if compared else "-"


def print_summary(results):
    table = {}
    for result in results:
        row = table.setdefault(result["suite"], [0] * 7)
        for column, value in enumerate(summary_columns(result)):
            row[column] += value
    print("%-12s %6s %7s %7s %9s %8s %9s %8s" % (("suite",)
                                                 + SUMMARY_HEADINGS))
    for suite, row in table.items():
        print("%-12s %6d %7d %7d %9d %8d %9d %8s" % (
            (suite,) + tuple(row[:6])
            + (hd_column(results, suite, row[6]),)))


def approve(results_dir, references, suite_filter, patterns,
            replace=False):
    """Make the new and changed results of the runs whose script passed
    the approved references, and drop those the script no longer makes.
    With replace (record) every test run gets exactly the results it
    produced."""
    data = json.loads((results_dir / "results.json").read_text())
    by_suite = {}
    dropped = {}
    for result in data["results"]:
        if result.get("exit") != 0 or result["status"] in ("crashed",
                                                           "hung"):
            continue
        # The scripts that make saved games write nothing to approve.
        if result["suite"] == SAVES_SUITE:
            continue
        if suite_filter and result["suite"] != suite_filter:
            continue
        if replace:
            dropped.setdefault(result["suite"], []).append(
                "%s/%s/" % (result["variant"], result["test"]))
            by_suite.setdefault(result["suite"], [])
        for item in result.get("artifacts", []):
            if item["state"] not in ("new", "changed", "missing"):
                continue
            label = "%s/%s" % (result["suite"], item["key"])
            if patterns and not any(fnmatch.fnmatch(label, p)
                                    for p in patterns):
                continue
            by_suite.setdefault(result["suite"], []).append(item)
    if not by_suite:
        print("Nothing to approve.", file=sys.stderr)
    for suite, items in by_suite.items():
        manifest = read_manifest(suite)
        for prefix in dropped.get(suite, []):
            produced = {item["key"] for result in data["results"]
                        for item in result.get("artifacts", [])
                        if item["state"] != "missing"}
            for key in [k for k in manifest if k.startswith(prefix)
                        and k not in produced]:
                del manifest[key]
                (references / suite / key).unlink(missing_ok=True)
                print("dropped %s/%s" % (suite, key), file=sys.stderr)
        for item in items:
            target = references / suite / item["key"]
            if item["state"] == "missing":
                if manifest.pop(item["key"], None):
                    target.unlink(missing_ok=True)
                    print("dropped %s/%s" % (suite, item["key"]),
                          file=sys.stderr)
                continue
            target.parent.mkdir(parents=True, exist_ok=True)
            if item["format"] in ("text", "map"):
                shutil.copy2(item["source"], target)
            else:
                frame = read_bmp(item["source"])
                write_png(target, frame.width, frame.height, frame.rgb())
            manifest[item["key"]] = {"hash": item["hash"],
                                     "format": item["format"]}
            print("approved %s/%s" % (suite, item["key"]), file=sys.stderr)
        write_manifest(suite, manifest)


def command_approve(args):
    load_config(args)
    results_dir = Path(args.results) if args.results else \
        results_root(args.work) / "latest"
    if args.references is None:
        sys.exit("gametest: give the references folder")
    approve(results_dir.resolve(), args.references, args.suite,
            args.patterns)
    return 0


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    sub = parser.add_subparsers(dest="command", required=True)
    for name in ("run", "record", "try"):
        command = sub.add_parser(name)
        if name == "try":
            command.add_argument("script", help="a script file to run once")
            command.add_argument("--variant", default="unchanged/800x600",
                                 help="SUITE/VARIANT whose settings to use")
        else:
            command.add_argument("suites", nargs="*" if name == "run"
                                 else 1, metavar="SUITE")
        command.add_argument("--game", required=True,
                             help="the built HEROES3.EXE")
        command.add_argument("--install", help="the game installation")
        command.add_argument("--hd-data", help="HD's _HD3_Data folder")
        command.add_argument("--references", help="the references folder")
        command.add_argument("--hd-references",
                             help="the pictures recorded from the HD mod")
        command.add_argument("--work", help="where runs and prefixes go")
        command.add_argument("--only", action="append",
                             help="SUITE/VARIANT/TEST glob; repeatable")
        command.add_argument("--jobs", type=int, default=2,
                             help="games run side by side (default 2)")
        command.add_argument("--timeout", type=int, default=300,
                             help="seconds a game may run (default 300)")
        command.add_argument("--label", default=name)
    approve_parser = sub.add_parser("approve")
    approve_parser.add_argument("suite", nargs="?")
    approve_parser.add_argument("patterns", nargs="*", metavar="GLOB",
                                help="SUITE/VARIANT/TEST/FILE globs")
    approve_parser.add_argument("--results", help="a results folder"
                                " (default: the latest run)")
    approve_parser.add_argument("--references")
    approve_parser.add_argument("--work")
    clean = sub.add_parser("clean", help="delete old results; --all also"
                           " the Wine prefixes")
    clean.add_argument("--all", action="store_true")
    clean.add_argument("--work")
    clean.add_argument("--references")
    hd = sub.add_parser("compare-hd", help="compare pictures that exist"
                        " with the HD mod's again, after a change of"
                        " hd-accepted.toml for example")
    hd.add_argument("pictures", nargs="?", help="a folder of pictures laid"
                    " out like SET (default: the latest run's)")
    hd.add_argument("set", nargs="?", metavar="SET",
                    help="the mod's set, such as 1024x768-mode5")
    hd.add_argument("--results", help="a results folder (default: the latest"
                    " run), or where the index of PICTURES goes")
    hd.add_argument("--hd-references", help="the HD mod's pictures")
    hd.add_argument("--work")
    disk = sub.add_parser("disk", help="the disk the tests use")
    disk.add_argument("--work")
    disk.add_argument("--references")
    args = parser.parse_args()
    if args.command == "approve":
        return command_approve(args)
    if args.command == "clean":
        return command_clean(args)
    if args.command == "disk":
        return command_disk(args)
    if args.command == "compare-hd":
        return command_compare_hd(args)
    args.approve_all = args.command == "record"
    if args.command != "try":
        args.script = None
    return command_run(args)


if __name__ == "__main__":
    sys.exit(main())

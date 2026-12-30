#!/usr/bin/env python3
"""Run the game's scripted tests and compare them with references.

    gametest.py run [SUITE...] --game HEROES3.EXE [--only GLOB] [--jobs N]
    gametest.py approve [SUITE] [GLOB] [--results DIR]
    gametest.py record SUITE --game HEROES3.EXE

A test is a script for the game's test driver (tests/game/scripts, see
docs/hd-testing.md), run once for each variant of its suite
(tests/game/suites.toml). Every run gets a private copy of the game
installation made of hard links, its own Wine prefix (one per worker),
its own virtual display and no sound, and ends with the game's exit
code. The pictures and state the script dumps are compared with the
approved references, which live outside the repository; their hashes
are in tests/game/references/<suite>.tsv, so a run can tell whether
the references it sees are the approved ones.

The paths of the installation, the HD data folder, the references and
the working folder come from the command line, the environment
(HOMM3_TEST_INSTALL, HOMM3_TEST_HD_DATA, HOMM3_TEST_REFERENCES,
HOMM3_TEST_WORK) or ~/.config/homm3/tests.toml, in that order.

Sound stays off three ways, as the owner asked: the prefix has no audio
driver (HKCU\\Software\\Wine\\Drivers Audio=""), the DLL overrides
disable every Wine audio driver, and no sound server is reachable.
"""

import argparse
import array
import concurrent.futures
import datetime
import fcntl
import fnmatch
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
SCRIPTS = TESTS / "scripts"
MANIFESTS = TESTS / "references"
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
# its own pixel format; a frame's identity is the hash of that format and
# the pixels. PNG copies, decoded to 8 bits a channel, are for people.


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
        "WINEDEBUG": "-all",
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

    def save(self, path):
        """Copy what the display shows, in the X window dump format."""
        screen = self.folder / "Xvfb_screen0"
        if screen.exists():
            shutil.copyfile(screen, path)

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
    variant's values. Only numbers, and numbers joined by x, may stand
    without quotes: another word reads as a comment."""
    defaults = settings_folder / "#default#sod.ini"
    lines = defaults.read_text(encoding="latin-1").splitlines()
    values = {name: str(value)
              for name, value in {**GAME_PREFERENCES, **overrides}.items()}
    for name, value in values.items():
        if not re.fullmatch(r"-?\d+(x\d+)*", value):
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


def prepare_install(run_dir, install, game, hd_data, settings, maps):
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
    shutil.copy2(game, target / "HEROES3.EXE")
    if hd_data is not None:
        data = target / "_HD3_Data"
        data.mkdir()
        for name in HD_FOLDERS:
            if (hd_data / name).exists():
                copy_tree(hd_data / name, data / name)
        shutil.copytree(hd_data / "Settings", data / "Settings")
        write_hd_settings(data / "Settings", settings)
    return target


def expand_script(path, depth=0):
    """The script with every "include NAME" line replaced by the lines of
    scripts/NAME.test, so that scripts can share their first steps."""
    if depth > 8:
        sys.exit("gametest: includes nest too deep in %s" % path)
    lines = []
    for line in Path(path).read_text().splitlines():
        words = line.split("#", 1)[0].split()
        if words[:1] == ["include"] and len(words) == 2:
            lines.append("# " + line.strip())
            lines.append(expand_script(SCRIPTS / (words[1] + ".test"),
                                       depth + 1).rstrip("\n"))
        else:
            lines.append(line)
    return "\n".join(lines) + "\n"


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
                              job["hd_data"], job["settings"], job["maps"])
    env = wine_environment(prefix, {
        "HOMM3_TEST_SCRIPT": windows_path(script),
        "HOMM3_TEST_OUTPUT": windows_path(out),
    })
    result = {"suite": job["suite"], "variant": job["variant"],
              "test": job["test"], "status": "error", "exit": None,
              "seconds": 0, "problems": [],
              "check_key_colour": job["key_colour"],
              "key_colour_areas": job["key_colour_areas"]}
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
                result["exit"] = process.wait(timeout)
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
    collect_games(install, job["install"], out)
    shutil.rmtree(install, ignore_errors=True)
    judge_exit(result, run_dir)
    return result


def collect_games(install, original, out):
    """Keep the saved games the run wrote."""
    before = {p.name for p in (original / "Games").glob("*")} \
        if (original / "Games").exists() else set()
    for path in (install / "Games").glob("*"):
        if path.is_file() and path.name not in before:
            (out / "games").mkdir(exist_ok=True)
            shutil.copy2(path, out / "games" / path.name)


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


def compare(result, run_dir, references, manifest, suite):
    """Compare a run's dumps with the manifest; record new and changed
    files. A test passes when it ran and everything matches."""
    out = run_dir / "out"
    prefix = "%s/%s/" % (result["variant"], result["test"])
    produced = {}
    for path in sorted(out.iterdir()) if out.exists() else []:
        if path.name in DRIVER_FILES or not path.is_file():
            continue
        if path.suffix == ".bmp":
            frame = read_bmp(path)
            # Only at 32 bits: 16-bit pixels round art near cyan to it.
            if result.get("check_key_colour") and frame.bits == 32:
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
    states = {a["state"] for a in result["artifacts"]}
    if result["status"] == "ran":
        if "changed" in states or "missing" in states \
                or result.get("key_colour"):
            result["status"] = "failed"
        elif "new" in states:
            result["status"] = "unapproved"
        else:
            result["status"] = "passed"


def preview(record, item, run_dir, references, suite, entry):
    """PNG copies of a new or changed picture, the reference and their
    difference, for the index."""
    if item["format"] == "text":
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
# The index of new and changed pictures


def write_index(results_dir, results):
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
             "h2{font-size:15px;margin:24px 0 4px}</style>",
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
            parts.append("<table><tr>" + "".join(
                "<td>%s<br><a href='file://%s'><img src='file://%s'></a>"
                "</td>" % (html.escape(label), html.escape(path),
                           html.escape(path)) for label, path in cells)
                + "</tr></table>")
        elif item.get("source"):
            parts.append("<p><a href='file://%s'>%s</a></p>" % (
                html.escape(item["source"]), html.escape(item["source"])))
    (results_dir / "index.html").write_text("\n".join(parts))


# --------------------------------------------------------------------------
# Commands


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
        variant = variants[0]
        script = Path(args.script).resolve()
        return [{"suite": suite_name, "variant": variant["name"],
                 "test": script.stem, "display": variant["display"],
                 "settings": variant.get("settings", {}),
                 "hd": suite["hd"], "key_colour": False,
                 "key_colour_areas": [],
                 "maps": None if suite.get("maps", "all") == "all"
                 else suite["maps"],
                 "script": script}], []
    names = args.suites or [name for name, suite in suites.items()
                            if suite.get("kind", "game") == "game"]
    jobs = []
    skipped = []
    for name in names:
        if name not in suites:
            sys.exit("gametest: no suite %s in %s" % (name, SUITES_FILE))
        suite = suites[name]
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
                label = "%s/%s/%s" % (name, variant["name"], test)
                if args.only and not any(fnmatch.fnmatch(label, pattern)
                                         for pattern in args.only):
                    continue
                jobs.append({"suite": name, "variant": variant["name"],
                             "test": test, "display": variant["display"],
                             "settings": variant.get("settings", {}),
                             "hd": suite["hd"],
                             "key_colour": not suite.get(
                                 "allow-key-colour", False),
                             "key_colour_areas": variant.get(
                                 "key-colour-areas", []),
                             "maps": None if maps == "all" else maps,
                             "script": SCRIPTS / (test + ".test")})
            for test, why in suite["skipped"].items():
                skipped.append({"suite": name, "variant": variant["name"],
                                "test": test, "status": "skipped",
                                "problems": [why]})
    return jobs, skipped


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
        if job["hd"] and (args.hd_data is None
                          or not args.hd_data.is_dir()):
            sys.exit("gametest: the %s suite needs the HD data folder"
                     " (--hd-data, HOMM3_TEST_HD_DATA)" % job["suite"])
        if not job["script"].exists():
            sys.exit("gametest: no script %s" % job["script"])
    stamp = datetime.datetime.now().strftime("%Y%m%d-%H%M%S")
    results_dir = results_root(args.work) / (stamp + "-" + args.label)
    install_fingerprint(args.install, args.references or args.work)
    commit = tree_commit()
    print("Tree %s at %s; game %s, built %s" % (
        ROOT, commit, game, time.strftime(
            "%Y-%m-%d %H:%M", time.localtime(game.stat().st_mtime))),
        file=sys.stderr)
    for job in jobs:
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
          % (len(jobs), workers.qsize(), results_dir), file=sys.stderr)

    def work(job):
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
                suite)
        if result["status"] == "passed":
            # A pass needs nothing kept; results.json has its record.
            shutil.rmtree(job["dir"], ignore_errors=True)
        else:
            (job["dir"] / "result.json").write_text(json.dumps(result,
                                                                indent=1))
        line = "%-10s %s/%s/%s (%.0f s)" % (
            result["status"], job["suite"], job["variant"], job["test"],
            result["seconds"])
        for problem in result["problems"]:
            line += "\n           " + problem
        changed = [a["name"] for a in result.get("artifacts", [])
                   if a["state"] in ("new", "changed", "missing")]
        if changed:
            line += "\n           " + ", ".join(
                "%s %s" % (a["state"], a["name"])
                for a in result["artifacts"]
                if a["state"] in ("new", "changed", "missing"))
        print(line, file=sys.stderr)
        return result

    with concurrent.futures.ThreadPoolExecutor(workers.qsize()) as pool:
        results = list(pool.map(work, jobs))
    if args.command == "try":
        return 0 if all(r["status"] == "ran" for r in results) else 1
    results_dir.mkdir(parents=True, exist_ok=True)
    (results_dir / "results.json").write_text(json.dumps(
        {"game": str(game), "root": str(ROOT), "commit": commit,
         "built": game.stat().st_mtime, "results": results + skipped},
        indent=1))
    write_index(results_dir, results)
    latest = results_root(args.work) / "latest"
    latest.unlink(missing_ok=True)
    latest.symlink_to(results_dir.name)
    prune_results(args.work, KEEP_RESULTS)
    if args.approve_all:
        approve(results_dir, args.references, None, None, replace=True)
        for result in results:
            if result.get("exit") == 0 and result["status"] in (
                    "unapproved", "failed"):
                result["status"] = "passed"
                for item in result.get("artifacts", []):
                    item["state"] = "same"
    print_summary(results + skipped)
    print("Index of new and changed pictures: %s"
          % (results_dir / "index.html"), file=sys.stderr)
    return 0 if all(r["status"] in ("passed", "skipped")
                    for r in results + skipped) else 1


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


def print_summary(results):
    table = {}
    for result in results:
        row = table.setdefault(result["suite"], [0, 0, 0, 0, 0])
        row[0] += 1
        if result["status"] == "passed":
            row[1] += 1
        elif result["status"] == "skipped":
            row[3] += 1
        else:
            row[2] += 1
        row[4] += sum(1 for a in result.get("artifacts", [])
                      if a["state"] in ("new", "changed")
                      and a["format"] != "text")
    print("%-12s %6s %7s %7s %8s %9s" % ("suite", "tests", "passed",
                                          "failed", "skipped", "pictures"))
    for suite, row in table.items():
        print("%-12s %6d %7d %7d %8d %9d" % ((suite,) + tuple(row)))


def approve(results_dir, references, suite_filter, patterns,
            replace=False):
    """Make the new and changed results of the runs whose script passed
    the approved references. With replace (record) every test run gets
    exactly the results it produced; references it no longer makes go."""
    data = json.loads((results_dir / "results.json").read_text())
    by_suite = {}
    dropped = {}
    for result in data["results"]:
        if result.get("exit") != 0 or result["status"] in ("crashed",
                                                           "hung"):
            continue
        if suite_filter and result["suite"] != suite_filter:
            continue
        if replace:
            dropped.setdefault(result["suite"], []).append(
                "%s/%s/" % (result["variant"], result["test"]))
            by_suite.setdefault(result["suite"], [])
        for item in result.get("artifacts", []):
            if item["state"] not in ("new", "changed"):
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
            target.parent.mkdir(parents=True, exist_ok=True)
            if item["format"] == "text":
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
    args.approve_all = args.command == "record"
    if args.command != "try":
        args.script = None
    return command_run(args)


if __name__ == "__main__":
    sys.exit(main())

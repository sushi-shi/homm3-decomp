"""Runs the original game and the port for the comparisons of tests/feel.

The original runs under Wine with the probe (probe/feelprobe.c) in a
virtual display of its own. Nothing of a run can be heard: the Wine
prefix has no audio driver, the audio drivers are disabled by override and
no sound server is reachable; the probe gives Miles a device that plays
nothing. The port runs with SDL's dummy sound driver.
"""
import contextlib
import hashlib
import json
import os
import pathlib
import re
import shutil
import signal
import subprocess
import time

ORIGINAL_SHA256 = "057c9d88e7206f6669a4615de2c6e02ab6c4e2d570a9e2badf07fe0bd6247274"
WIDTH, HEIGHT = 800, 600

# Scenes use the names of the original. Each entry gives the port's
# TOML key and the value for both games. A few only affect the original.
SETTINGS = {
    "Animate SpellBook": ("display.animate_spellbook", True),
    "Autosave": ("game.autosave", True),
    "Bink Video": ("display.prefer_bink", True),
    "Blackout Computer": ("adventure.blackout_computer", False),
    "Combat Army Info Level": ("combat.army_info", 0),
    "Combat Auto Creatures": ("combat.auto_creatures", True),
    "Combat Auto Spells": ("combat.auto_spells", True),
    "Combat Ballista": ("combat.auto_ballista", True),
    "Combat Catapult": ("combat.auto_catapult", True),
    "Combat First Aid Tent": ("combat.auto_first_aid_tent", True),
    "Combat Shade Level": ("combat.shade_grid", False),
    "Combat Speed": ("combat.speed", 0),
    "Computer Walk Speed": ("adventure.enemy_speed", 3),
    "First Time": ("game.first_run", False),
    "Last Music Volume": (None, 5),
    "Last Sound Volume": (None, 5),
    "Main Game Full Screen": ("display.fullscreen", True),
    "Main Game Show Menu": (None, 1),
    "Main Game X": (None, 0),
    "Main Game Y": (None, 0),
    "Move Reminder": ("adventure.move_reminder", True),
    "Music Volume": ("audio.music_volume", 5),
    "Network Default Name": ("network.player_name", "Player"),
    "Quick Combat": ("adventure.quick_combat", False),
    "Show Combat Grid": ("combat.show_grid", False),
    "Show Combat Mouse Hex": ("combat.show_mouse_hex", False),
    "Show Intro": ("game.show_intro", False),
    "Show Route": ("adventure.show_route", True),
    "Sound Volume": ("audio.sound_volume", 5),
    "Test Blit": ("benchmark.blit", 0),
    "Test Decomp": ("benchmark.decompress", 0),
    "Test Read": ("benchmark.read", 0),
    "Town Outlines": ("display.town_outlines", True),
    "Unique System ID": ("network.system_id", "FEE"),
    "Video Subtitles": ("display.video_subtitles", True),
    "Walk Speed": ("adventure.hero_speed", 2),
    "Window Scroll Speed": ("adventure.scroll_speed", 1),
}
KEY = "New World Computing\\Heroes of Might and Magic\u00ae III\\1.0"


class Failure(Exception):
    pass


def port_settings(path, settings):
    settings = settings or {}
    unknown = settings.keys() - SETTINGS.keys()
    if unknown:
        raise Failure(f"No TOML mapping for {sorted(unknown)}")
    lines = []
    for name, (key, default) in SETTINGS.items():
        if key:
            value = settings.get(name, default)
            if isinstance(default, bool):
                value = bool(value)
            lines.append(f"{key} = {json.dumps(value, ensure_ascii=False)}\n")
    path.write_text("".join(lines), encoding="utf-8")


def registry(path, app_path, settings):
    lines = ["Windows Registry Editor Version 5.00", "",
             "[HKEY_LOCAL_MACHINE\\SOFTWARE\\Wow6432Node\\" + KEY + "]"]
    values = {name: default for name, (_, default) in SETTINGS.items()}
    values["AppPath"] = app_path
    values.update(settings or {})
    for name, value in sorted(values.items()):
        text = "dword:%08x" % value if isinstance(value, int) \
            else '"%s"' % value.replace("\\", "\\\\")
        lines.append('"%s"=%s' % (name, text))
    path.write_bytes("\r\n".join(lines + [""]).encode("utf-16"))


class Display:
    """A virtual display of the game's size, nobody's desktop."""

    def __enter__(self):
        read, write = os.pipe()
        self.process = subprocess.Popen(
            ["Xvfb", "-displayfd", str(write), "-screen", "0", "%dx%dx24" % (WIDTH, HEIGHT),
             "-nolisten", "tcp"], pass_fds=[write], stdout=subprocess.DEVNULL,
            stderr=subprocess.DEVNULL)
        os.close(write)
        with os.fdopen(read) as pipe:
            number = pipe.readline().strip()
        if not number:
            raise Failure("Xvfb does not start")
        self.name = ":" + number
        return self

    def __exit__(self, *_):
        self.process.terminate()
        self.process.wait()


class NoDisplay:
    """For the port alone under a replay: SDL draws into memory."""
    name = None

    def __enter__(self):
        return self

    def __exit__(self, *_):
        pass


def memory_log(folder):
    """The log of a run, in memory: a loaded disk holds up a write for tenths
    of a second, and with it the game that is measured."""
    target = pathlib.Path("/dev/shm" if os.path.isdir("/dev/shm") else folder)
    if target != folder:
        target = target / ("homm3-feel-%d-%s-%s.txt" % (os.getuid(), folder.parent.name, folder.name))
        target.unlink(missing_ok=True)
        (folder / "log.txt").symlink_to(target)
        return target
    return folder / "log.txt"


def quiet_environment(display):
    """The environment of a game: the display given, and no sound."""
    environment = {name: value for name, value in os.environ.items()
                   if not name.startswith(("HOMM3_", "WAYLAND", "PIPEWIRE", "PULSE", "DBUS"))}
    environment.update(DISPLAY=display or "", SDL_AUDIODRIVER="dummy",
                       SDL_VIDEODRIVER="x11" if display else "dummy",
                       PULSE_SERVER="unix:/nonexistent", PIPEWIRE_REMOTE="nonexistent", TZ="UTC",
                       # No graphics card draws on the virtual display.
                       SDL_RENDER_DRIVER="software")
    return environment


class Run:
    """A started game: its log, its pictures, its end."""

    def __init__(self, folder, process, log, shots):
        self.folder, self.process, self.log, self.shots = folder, process, log, shots

    def wait(self, timeout):
        end = time.monotonic() + timeout
        while time.monotonic() < end:
            with contextlib.suppress(subprocess.TimeoutExpired):
                return self.process.wait(1)
            # Wine's debugger then waits for ever.
            if b"wine: Unhandled" in (self.folder / "output.txt").read_bytes():
                self.stop()
                raise Failure("%s crashed, see output.txt" % self.folder)
        self.stop()
        raise Failure("%s did not end within %d s" % (self.folder, timeout))

    def stop(self):
        with contextlib.suppress(ProcessLookupError):
            os.killpg(self.process.pid, signal.SIGKILL)
        self.process.wait()


class Port:
    name = "port"

    def __init__(self, program, data, work):
        self.program, self.data = pathlib.Path(program).resolve(), pathlib.Path(data).resolve()
        self.work = pathlib.Path(work).resolve() / "port"

    def start(self, name, display, replay=None, settings=None, saves=(), arguments=(), extra=None):
        folder = self.work / name
        shutil.rmtree(folder, ignore_errors=True)
        (folder / "user" / "Games").mkdir(parents=True)
        (folder / "shots").mkdir()
        port_settings(folder / "user" / "settings.toml", settings)
        for save in saves:
            shutil.copy(save, folder / "user" / "Games")
        environment = quiet_environment(display)
        log = memory_log(folder)
        environment.update(HOMM3_DATA=str(self.data), HOMM3_USER_DATA=str(folder / "user"),
                           HOMM3_FEEL_LOG=str(log))
        if os.environ.get("FEEL_RANDOM"):
            environment["HOMM3_FEEL_RANDOM"] = "1"
        if replay:
            environment.update(HOMM3_INPUT_REPLAY=str(pathlib.Path(replay).resolve()),
                               HOMM3_SCREENSHOT=str(folder / "shots") + "/")
        environment.update(extra or {})
        with open(folder / "output.txt", "w") as output:
            process = subprocess.Popen([str(self.program), *arguments], cwd=folder, env=environment,
                                       stdout=output, stderr=output, start_new_session=True)
        return Run(folder, process, folder / "log.txt", folder / "shots")

    @staticmethod
    def picture(run, name):
        import numpy
        path = run.shots / (name + ".bmp")
        if not path.exists():
            return None
        data = numpy.fromfile(path, numpy.uint8)[54:].reshape(HEIGHT, WIDTH, 3)[::-1]
        blue, green, red = (data[:, :, i].astype(numpy.uint16) for i in range(3))
        return (red >> 3) << 11 | (green >> 2) << 5 | blue >> 3


class Original:
    name = "original"

    def __init__(self, program, data, probe, work):
        self.data, self.probe = pathlib.Path(data).resolve(), pathlib.Path(probe).resolve()
        self.work = pathlib.Path(work).resolve() / "original"
        self.prefix = pathlib.Path(work).resolve() / "wineprefix"
        self.install = self.work / "install"
        self.work.mkdir(parents=True, exist_ok=True)
        program = pathlib.Path(program)
        if hashlib.sha256(program.read_bytes()).hexdigest() != ORIGINAL_SHA256:
            raise Failure("%s is not the English GOG Complete 4.0" % program)
        self._install(program)
        self._prefix()

    def _install(self, program):
        """A copy of the installation: the game writes into its folder."""
        ready = self.install / "HEROES3.EXE"
        if not ready.exists():
            shutil.rmtree(self.install, ignore_errors=True)
            self.install.mkdir()
            for item in self.data.iterdir():
                name = item.name.lower()
                if name in ("data", "maps", "mp3"):
                    shutil.copytree(item, self.install / item.name, copy_function=shutil.copyfile)
                elif name.endswith((".dll", ".asi")):
                    shutil.copyfile(item, self.install / item.name)
            shutil.copyfile(program, ready)
        for name in ("feelprobe.dll", "launch.exe"):
            shutil.copyfile(self.probe / name, self.install / name)

    def environment(self, display):
        environment = quiet_environment(display)
        environment.update(
            WINEPREFIX=str(self.prefix), WINEDEBUG=os.environ.get("WINEDEBUG", "-all"),
            WINEDLLOVERRIDES="winemenubuilder.exe=d;mscoree=d;mshtml=d;"
                             "winepulse.drv=d;winealsa.drv=d;wineoss.drv=d")
        return environment

    def _wine(self, display, *command):
        subprocess.run(["wine", *command], env=self.environment(display), check=True,
                       stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=300)

    def _prefix(self):
        ready = self.prefix / "feel-ready"
        if ready.exists():
            return
        shutil.rmtree(self.prefix, ignore_errors=True)
        with Display() as display:
            self._wine(display.name, "wineboot", "-i")
            # No audio driver; copies drawn by the processor, as the game's
            # surfaces are in memory.
            for key, name, value in (("Drivers", "Audio", ""), ("Direct3D", "renderer", "gdi"),
                                     ("X11 Driver", "UseXVidMode", "N")):
                self._wine(display.name, "reg", "add", "HKCU\\Software\\Wine\\" + key,
                           "/v", name, "/t", "REG_SZ", "/d", value, "/f")
            self.end(display.name)
        ready.touch()

    def end(self, display):
        subprocess.run(["wineserver", "-k"], env=self.environment(display),
                       stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        subprocess.run(["wineserver", "-w"], env=self.environment(display),
                       stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)

    def start(self, name, display, replay=None, settings=None, saves=(), arguments=(), extra=None):
        folder = self.work / name
        shutil.rmtree(folder, ignore_errors=True)
        (folder / "shots").mkdir(parents=True)
        self.end(display)
        games = self.install / "Games"
        shutil.rmtree(games, ignore_errors=True)
        games.mkdir()
        for save in saves:
            shutil.copy(save, games)
        windows = lambda path: "Z:" + str(path).replace("/", "\\")
        settings_file = folder / "settings.reg"
        registry(settings_file, windows(self.install) + "\\", settings)
        self._wine(display, "regedit", "/S", windows(settings_file))
        environment = self.environment(display)
        environment.update(FEEL_LOG=windows(memory_log(folder)),
                           FEEL_SHOTS=windows(folder / "shots") + "\\")
        if replay:
            environment["FEEL_REPLAY"] = windows(pathlib.Path(replay).resolve())
        environment.update(extra or {})
        with open(folder / "output.txt", "w") as output:
            process = subprocess.Popen(
                ["wine", "launch.exe", "HEROES3.EXE", "feelprobe.dll", *arguments],
                cwd=self.install, env=environment, stdout=output, stderr=output,
                start_new_session=True)
        run = Run(folder, process, folder / "log.txt", folder / "shots")
        stop = run.stop
        run.stop = lambda: (self.end(display), stop())
        return run

    @staticmethod
    def picture(run, name):
        import numpy
        path = run.shots / (name + ".565")
        if not path.exists():
            return None
        header = numpy.fromfile(path, numpy.uint32, 4)
        pixels = numpy.fromfile(path, numpy.uint16, offset=16).reshape(int(header[1]), int(header[0]))
        if header[3] == 0x3E0:
            # A 5:5:5 screen: the lowest green bit is lost, not wrong.
            pixels = (pixels & 0x7FE0) << 1 | pixels & 0x1F
        elif header[3] != 0x7E0:
            raise Failure("the original's screen has the green mask %x" % header[3])
        return pixels


def events(path):
    """The lines of a log as (microseconds, game's clock, name, [arguments])."""
    result = []
    with open(path, errors="replace") as lines:
        for line in lines:
            parts = line.split()
            if len(parts) >= 3 and re.fullmatch(r"\d+", parts[0]):
                result.append((int(parts[0]), int(parts[1]), parts[2], parts[3:]))
    return result

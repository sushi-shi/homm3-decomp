"""Run the original game without network, sound, home directory or display.

Every run sees the prepared copy through an overlay kept in memory, so runs
cannot influence each other and the copy stays as it was prepared.
"""
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import time

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]
CACHE = Path(os.environ.get("ERA_ORACLE_CACHE") or ROOT / "build/oracle/original")
SYSTEM = ("/nix/store", "/run/current-system/sw", "/bin", "/usr", "/lib", "/lib64",
          "/etc/fonts", "/etc/localtime", "/etc/hosts")
# Three separate measures keep a run silent: no driver in the registry, no
# driver library, and no sound socket or device inside the namespace.
OVERRIDES = ("winemenubuilder.exe=d;mscoree,mshtml=d;"
             "winepulse.drv=d;winealsa.drv=d;wineoss.drv=d")


def game_id(work, game=None):
    """Hash the files both games see, including the Complete media and every mod.

    Staging can use hard links. Another program can change their contents
    without replacing the staged path or even changing its size and mtime.
    Use the inode and ctime as well when reusing the hash of one file. Only
    names and contents enter the identity, so copies in other checkouts agree.
    """
    import fcntl

    game = Path(game or CACHE / "game")
    if not game.is_dir():
        raise SystemExit(f"{game} is not prepared; run era/tests/oracle/stage.py first")
    work.mkdir(parents=True, exist_ok=True)
    table = work / "game-inputs.json"

    def stamp(info):
        return [info.st_dev, info.st_ino, info.st_size, info.st_mtime_ns, info.st_ctime_ns]

    def visit(folder, prefix):
        with os.scandir(folder) as entries:
            for entry in sorted(entries, key=lambda e: e.name):
                name = prefix + entry.name
                if entry.is_dir():
                    digest.update(os.fsencode(name) + b"/\0")
                    visit(entry.path, name + "/")
                    continue
                metadata = stamp(entry.stat())
                cached = old.get(name)
                if cached and cached[:-1] == metadata:
                    value = cached[-1]
                else:
                    with open(entry.path, "rb") as source:
                        value = hashlib.file_digest(source, "sha256").hexdigest()
                    if stamp(os.stat(entry.path)) != metadata:
                        raise SystemExit(f"{entry.path} changed while reading it")
                files[name] = [*metadata, value]
                digest.update(os.fsencode(name) + b"\0" + bytes.fromhex(value))

    # Concurrent workers and the map generator share the first read of the
    # large archives. No cache files are written into the installation.
    with table.with_suffix(".lock").open("a") as lock:
        fcntl.flock(lock, fcntl.LOCK_EX)
        try:
            previous = json.loads(table.read_text())
        except (FileNotFoundError, json.JSONDecodeError):
            previous = {}
        old, files = previous.get("files", {}), {}
        digest = hashlib.sha256(b"staged ERA game\0")
        visit(game, "")
        result = digest.hexdigest()
        if files != old or result != previous.get("sha256"):
            temporary = table.with_suffix(".tmp")
            temporary.write_text(json.dumps({"sha256": result, "files": files}))
            temporary.replace(table)
        return result


def tool(name):
    path = shutil.which(name)
    if path is None:
        raise SystemExit(f"{name} is not on the PATH (see era/tests/oracle/README.md)")
    return str(Path(path).resolve())


def command(mounts, workdir, argv):
    # Resolve the tools here: the store paths are the same inside.
    path = sorted({str(Path(tool(t)).parent) for t in
                   ("wine", "wineserver", "Xvfb", "bwrap", "sh", "cat")})
    result = [tool("bwrap"), "--unshare-all", "--die-with-parent", "--new-session"]
    for directory in SYSTEM:
        if Path(directory).exists():
            result += ["--ro-bind", directory, directory]
    result += ["--proc", "/proc", "--dev", "/dev", "--tmpfs", "/tmp", "--dir", "/run/user",
               "--perms", "1777", "--dir", "/tmp/.X11-unix", *mounts, "--chdir", workdir, "--clearenv"]
    for key, value in {
        "PATH": ":".join(path + ["/run/current-system/sw/bin", "/bin", "/usr/bin"]),
        "HOME": "/work/home", "USER": "oracle", "LANG": "C.UTF-8", "TMPDIR": "/tmp",
        "XDG_RUNTIME_DIR": "/run/user", "WINEPREFIX": "/work/prefix",
        "WINEDLLOVERRIDES": OVERRIDES, "WINEDEBUG": os.environ.get("ORACLE_WINEDEBUG", "-all"),
        "DISPLAY": ":7",
    }.items():
        result += ["--setenv", key, value]
    return result + ["--", *argv]


# The display server announces that it accepts clients through -displayfd.
DISPLAY = ('mkfifo /tmp/ready; Xvfb :7 -displayfd 5 -screen 0 800x600x16 -nolisten tcp 5>/tmp/ready '
           '>/dev/null 2>&1 & read ready </tmp/ready; ')


def prepare_prefix(prefix):
    """Create a Wine prefix with sound disabled and the game's settings."""
    script = DISPLAY + """
set -e
wineboot -i
wine reg add 'HKCU\\Software\\Wine\\Drivers' /v Audio /t REG_SZ /d '' /f
wine reg add 'HKCU\\Software\\Wine\\DllOverrides' /v zdraw /t REG_SZ /d native /f
wineserver -w
"""
    subprocess.run(command(["--bind", str(prefix), "/work/prefix", "--dir", "/work/home"],
                           "/work", ["sh", "-c", script]), check=True, timeout=300)


# A game that hangs notices it by the processor time it uses and ends itself, at
# the latest after 400 seconds of waiting. One that says nothing for longer is stopped.
SILENCE = 600


def run(out, files, hidden=(), cache=None, exe="h3era.exe", arguments=("/S0", "/I0"), *, wide=False, trace=False):
    """Run the original with `out` as its /work/out.

    `files` maps a path in the game directory to a file that replaces or
    joins the prepared ones for this run; the game can write to those in `out`. The folders
    `hidden` are empty. There is no limit on the whole run, as the machine may be slow, only
    on the time without a new record."""
    cache = Path(cache or CACHE)
    if not (cache / "game").is_dir():
        raise SystemExit(f"{cache} is not prepared; run era/tests/oracle/stage.py first")
    mounts = ["--dir", "/work/home",
              "--overlay-src", str(cache / "game"), "--tmp-overlay", "/work/game",
              "--overlay-src", str(cache / "prefix"), "--tmp-overlay", "/work/prefix",
              "--bind", str(out), "/work/out"]
    for name, source in files.items():
        own = Path(source).is_relative_to(out)
        mounts += ["--bind" if own else "--ro-bind", str(source), "/work/game/" + name]
    for name in hidden:
        mounts += ["--tmpfs", f"/work/game/{name}"]
    display = DISPLAY
    if wide:
        display = (DISPLAY.replace("800x600x16", "1280x720x16")
                   + "export H3ERA_WIDE_BATTLES=1 H3ERA_ORACLE_PRIVATE_PREFIX=1; ")
    if trace:
        display += "export H3ERA_TRACE_EVENTS=1; "
    script = display + ('wine "$@" >/work/out/stdout.txt; status=$?; '
                        'cp -r /work/game/Debug /work/out/debug; cp /work/game/era.log /work/out/ 2>/dev/null; exit $status')
    records = Path(out) / "records.txt"
    size, since = -1, time.monotonic()
    with subprocess.Popen(command(mounts, "/work/game", ["sh", "-c", script, "sh", exe, *arguments])) as game:
        while True:
            try:
                return game.wait(5)
            except subprocess.TimeoutExpired:
                now = records.stat().st_size if records.exists() else 0
                if now != size:
                    size, since = now, time.monotonic()
                elif time.monotonic() - since > SILENCE:
                    print(f"{exe} wrote no record for {SILENCE} seconds and was stopped")
                    game.kill()

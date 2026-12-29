"""Prepare the original ERA 2.306 game once, for sandboxed runs from a copy.

    python3 era/tests/oracle/stage.py "$ERA_2306" "$H3_HOME" --resources DIR...
    python3 era/tests/oracle/stage.py "$ERA_2306" --check-plugins

The result is `CACHE/game` (every file of the original that affects play, as
hard links or verified downloads) and `CACHE/prefix` (an initialised Wine
prefix, with links to Wine's own libraries). Runs mount both read-only under a temporary overlay, so nothing here
or in the installations is ever written by the game.
"""
import argparse
import csv
import filecmp
import hashlib
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import urllib.parse
import urllib.request

import sandbox

REVISION = "a7e29ec3258c34e0750dd2654514a0845c085f91"
RAW = "https://raw.githubusercontent.com/ERA-Projects/era-project-eng"
# What the game itself loads. Everything else in the release is an editor, a
# manual, a picture for the mod manager or the HD mod.
ROOT_FILES = {
    "h3era.exe", "era.dll", "mss32.dll", "smackw32.dll", "zdraw.dll", "vfs.dll",
    "kubazip.dll", "libspng.dll", "lua51.dll", "patcher_x86.dll", "default heroes3.ini",
    "msvcp140.dll", "msvcr100.dll", "msvcr110.dll", "msvcr120.dll", "msvcr90.dll",
    "dpwsockx.dll", "w95inf16.dll", "w95inf32.dll",
}
SKIPPED = ("/screens/", "/eraeditor/", "/debugmaps/", "/_hd3_data/", "/documentation/",
           "/help and readme files/", "/data/mapedpatch/", "/data/p/")
SKIPPED_ENDS = (".ico", ".md", ".tut", ".pdf", ".erm~", "logo.png", "unleashedupdater.exe")
MEDIA = ("BINKW32.DLL", "IFC20.dll", "MP3DEC.ASI")
MEDIA_DATA = ("H3ab_bmp.lod", "H3ab_spr.lod", "H3bitmap.lod", "H3sprite.lod",
              "H3ab_ahd.snd", "Heroes3.snd", "H3ab_ahd.vid", "VIDEO.VID")


def wanted(path):
    low = "/" + path.lower()
    if low.startswith("/mods/"):
        return not (any(part in low for part in SKIPPED) or low.endswith(SKIPPED_ENDS))
    return low[1:] in ROOT_FILES


def inventory(reference):
    env = dict(os.environ, GIT_NO_LAZY_FETCH="1", GIT_NO_REPLACE_OBJECTS="1")
    listing = subprocess.check_output(
        ["git", "-C", str(reference), "ls-tree", "-r", "-z", REVISION], env=env)
    for entry in listing.decode("utf-8").split("\0"):
        if entry:
            details, path = entry.split("\t", 1)
            if wanted(path):
                yield path, details.split()[2]


def plugin_paths(label):
    """Expand the inventory's display names, including groups in one mod."""
    if label in ("WoG", "Advanced Classes Mod", "era.dll", "h3era.exe (WoG)"):
        return  # the mod's archives and the two host binaries have rows too
    mod, _, names = label.rpartition("/")
    directory = {"": "WoG", "AfterWoG": "WoG", "GEM": "Game Enhancement Mod",
                 "Spells_Description": "Spells Description", "Random_wallpaper": "Random wallpaper"}.get(mod, mod)
    for name in names.split(", "):
        subdir = "AfterWoG/" if name.lower().endswith(".bin") else ""
        yield f"Mods/{directory}/EraPlugins/{subdir}{name}"


def check_plugins(files, table):
    """Check both directions. A single binary can implement many rows."""
    released = {path.lower(): path for path in files
                if "/eraplugins/" in path.lower() and path.lower().endswith((".era", ".dll", ".bin"))}
    listed = {}
    reader = csv.DictReader(table, delimiter="\t", quoting=csv.QUOTE_NONE)
    for row in reader:
        if (None in row or None in row.values() or not row["plugin"] or not row["what"]
                or row["status"] not in ("fixed", "same", "differs", "none", "dead")):
            raise SystemExit(f"plugins.tsv:{reader.line_num}: malformed or unreviewed plugin row")
        for path in plugin_paths(row["plugin"]):
            listed[path.lower()] = path

    missing = [f"no inventory row for {released[key]}" for key in sorted(released.keys() - listed.keys())]
    stale = [f"no release file for {listed[key]}" for key in sorted(listed.keys() - released.keys())]
    if missing or stale:
        raise SystemExit("\n".join(missing + stale))
    if not released:
        raise SystemExit("no release plugins to check")
    return len(released)


def blob_id(data):
    return hashlib.sha1(b"blob %d\0" % len(data) + data).hexdigest()


def stage(reference, media, resources, game, downloads):
    """Link every wanted file into `game`, checked against the pinned commit."""
    local = {}
    for root in [reference, *resources]:
        for path in root.rglob("*"):
            if ".git" not in path.parts and path.is_file():
                local.setdefault(str(path.relative_to(root)).lower(), []).append(path)
    spelled = {}

    def place(name):
        # Windows paths ignore case, and mods disagree ("Data", "data"). One
        # spelling per directory keeps a Linux directory from appearing twice.
        parts, where = name.split("/"), game
        for i, part in enumerate(parts):
            key = "/".join(parts[:i + 1]).lower()
            where = where / spelled.setdefault(key, part)
        where.parent.mkdir(parents=True, exist_ok=True)
        return where

    for name, blob in inventory(reference):
        source = next((p for p in local.get(name.lower(), ())
                       if blob_id(p.read_bytes()) == blob), None)
        if source is None:
            source = downloads / blob
            if not source.exists():
                url = f"{RAW}/{REVISION}/{urllib.parse.quote(name)}"
                with urllib.request.urlopen(url, timeout=60) as reply:
                    data = reply.read()
                if blob_id(data) != blob:
                    raise SystemExit(f"{name}: the download is not blob {blob}")
                downloads.mkdir(parents=True, exist_ok=True)
                source.write_bytes(data)
                print(f"fetched {name} ({len(data)} bytes)")
        link(source, place(name))
    for name in MEDIA:
        link(media / name, place(name))
    for name in MEDIA_DATA:
        link(media / "Data" / name, place("Data/" + name))
    for name in ("Maps", "Games", "Debug/Era", "Random_Maps", "Mods"):
        (game / name).mkdir(parents=True, exist_ok=True)
    shutil.copyfile(place("default heroes3.ini"), game / "heroes3.ini")


def link(source, target):
    try:
        os.link(source.resolve(), target)
    except OSError:
        shutil.copyfile(source, target)


def share_libraries(prefix):
    """Replace Wine's libraries in a prefix by links to Wine itself. They are
    half a gigabyte of plain copies, and runs mount the prefix read-only."""
    libraries = {}
    for path in (Path(sandbox.tool("wine")).parents[1] / "lib/wine").rglob("*"):
        if path.is_file():
            libraries.setdefault((path.name.lower(), path.stat().st_size), []).append(path)
    for copy in list(prefix.rglob("*")):
        if copy.is_symlink() or not copy.is_file():
            continue
        same = next((path for path in libraries.get((copy.name.lower(), copy.stat().st_size), ())
                     if filecmp.cmp(copy, path, shallow=False)), None)
        if same:
            copy.unlink()
            copy.symlink_to(same)


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("reference", type=Path, help="checkout of ERA Project 2.306")
    parser.add_argument("media", type=Path, nargs="?", help="English Heroes III Complete")
    parser.add_argument("--check-plugins", action="store_true",
                        help="compare plugins.tsv with the pinned tree without staging or running a game")
    parser.add_argument("--resources", type=Path, action="append", default=[],
                        help="another copy of ERA files, for example the installed resources")
    parser.add_argument("--cache", type=Path, default=sandbox.CACHE)
    args = parser.parse_args()
    if args.check_plugins:
        with (Path(__file__).resolve().parents[2] / "parity/plugins.tsv").open(encoding="utf-8") as table:
            count = check_plugins((path for path, _ in inventory(args.reference)), table)
        print(f"plugins.tsv accounts for all {count} release plugin files")
        return
    if not args.media:
        parser.error("media is required when preparing the game")
    cache = args.cache.resolve()
    if (cache / "game").exists() or (cache / "prefix").exists():
        raise SystemExit(f"{cache} is already prepared; delete it to start again")
    cache.mkdir(parents=True, exist_ok=True)
    work = Path(tempfile.mkdtemp(dir=cache, prefix="staging-"))
    try:
        stage(args.reference.resolve(), args.media.resolve(),
              [p.resolve() for p in args.resources], work / "game", cache / "downloads")
        (work / "prefix").mkdir()
        sandbox.prepare_prefix(work / "prefix")
        share_libraries(work / "prefix")
        # Scenarios can use the maps of Complete.
        (cache / "complete").unlink(missing_ok=True)
        (cache / "complete").symlink_to(args.media.resolve())
        (work / "game").rename(cache / "game")
        (work / "prefix").rename(cache / "prefix")
    finally:
        shutil.rmtree(work, ignore_errors=True)
    print(f"prepared {cache}")


if __name__ == "__main__":
    main()

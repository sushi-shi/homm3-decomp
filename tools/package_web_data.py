#!/usr/bin/env python3
"""Puts an installed Heroes III Complete next to the browser build.

    package_web_data.py --game-data /path/to/Heroes3 --output BUNDLE [--link]
                        [--languages /path/to/packs]

BUNDLE is the folder of heroes3.html and the editors' pages. The game's folders
that the programs read (Data, Maps, MP3, Games, Random_Maps, languages and the
HD mod's _HD3_Data, in any letter case) go to BUNDLE/data/ as they are, with the two original editors,
h3maped.exe and h3ccmped.exe, whose pictures the pages of the editors show.
data/index.json lists every file and its size. The page reads the files in pieces with HTTP range requests, so
nothing is packed or loaded whole; any static server that answers range
requests can serve the bundle (web/serve.mjs does). --languages adds a folder
of language packs (docs/localization.md); each takes the place of the
installation's own of that language.

--link makes symbolic links to the installation instead of copies, for a
server on the same computer; nothing is then copied at all. --check only
checks the installation. docs/porting.md describes the design.
"""

import argparse
import json
import os
import shutil
import sys
from pathlib import Path

FOLDERS = ("data", "maps", "mp3", "games", "random_maps", "languages", "_hd3_data")
# Beside the folders, if they are there.
PROGRAMS = ("h3maped.exe", "h3ccmped.exe")
REQUIRED = ("Data/H3bitmap.lod", "Data/H3sprite.lod", "Data/Heroes3.snd")


def installed_files(root: Path) -> list[Path]:
    """The files of the game's folders under root and the editors, relative to it."""
    files = []
    for top in sorted(root.iterdir()):
        if top.name.lower() in PROGRAMS:
            files.append(top.relative_to(root))
        if not top.is_dir() or top.name.lower() not in FOLDERS:
            continue
        for folder, _, names in os.walk(top, followlinks=True):
            for name in sorted(names):
                files.append((Path(folder) / name).relative_to(root))
    return files


def packed_files(packs: Path) -> dict[Path, Path]:
    """{where a pack's file goes: the file}. A pack is a folder with a pack.ini."""
    files = {}
    for settings in sorted(packs.glob("*/pack.ini")):
        for folder, _, names in os.walk(settings.parent, followlinks=True):
            for name in sorted(names):
                file = Path(folder) / name
                files["languages" / file.relative_to(packs)] = file
    if not files:
        raise ValueError(f"{packs} has no language packs (folders with a pack.ini)")
    return files


def check(root: Path, files: list[Path]) -> None:
    present = {file.as_posix().lower() for file in files}
    missing = [path for path in REQUIRED if path.lower() not in present]
    if missing:
        raise ValueError(f"{root} is not a Heroes III installation: no {', '.join(missing)} "
                         "(matched without regard to case)")


def package(files: dict[Path, Path], output: Path, link: bool) -> None:
    data = output / "data"
    if data.is_symlink() or data.is_file():
        data.unlink()
    elif data.exists():
        shutil.rmtree(data)
    data.mkdir(parents=True)
    index = []
    for file, source in files.items():
        target = data / file
        target.parent.mkdir(parents=True, exist_ok=True)
        if link:
            target.symlink_to(source.resolve())
        else:
            shutil.copyfile(source, target)
        status = source.stat()
        index.append({"path": file.as_posix(), "size": status.st_size,
                      "mtime": int(status.st_mtime * 1000)})
    (data / "index.json").write_text(json.dumps({"files": index}, indent=1) + "\n")
    total = sum(entry["size"] for entry in index)
    print(f"{data}: {len(index)} files, {total / 1048576:.0f} MB{' (links)' if link else ''}")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--game-data", required=True,
                        help="the installation (or its Data folder); HOMM3_DATA")
    parser.add_argument("--languages", type=Path, help="a folder of language packs to add")
    parser.add_argument("--output", type=Path, help="the folder of heroes3.html")
    parser.add_argument("--link", action="store_true", help="link to the files instead of copying")
    parser.add_argument("--check", action="store_true", help="only check the installation")
    args = parser.parse_args()
    try:
        if not args.game_data:
            raise ValueError("name the installed game (HOMM3_DATA)")
        root = Path(args.game_data).absolute()
        if root.name.lower() == "data" and not any(p.name.lower() == "data" for p in root.iterdir()):
            root = root.parent
        files = installed_files(root)
        check(root, files)
        if args.check:
            return 0
        if args.output is None:
            parser.error("--output names the folder of heroes3.html")
        packs = packed_files(args.languages.absolute()) if args.languages else {}
        replaced = {file.parts[1].lower() for file in packs}
        bundle = {file: root / file for file in files
                  if not (file.parts[0].lower() == "languages" and file.parts[1].lower() in replaced)}
        package({**bundle, **packs}, args.output, args.link)
    except (OSError, ValueError) as error:
        print(f"package_web_data: {error}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())

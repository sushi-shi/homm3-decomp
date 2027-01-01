"""Assemble data for the Rust launcher and the game without an ERA installation."""
from hashlib import file_digest
import json
from pathlib import Path
import shutil
import sys


# Script 78 shows the two pictures before and after WoGification. These
# are separate files, outside the mod's archives and the s/pic directory.
WOG_DIALOGS = tuple(Path("WoG/Data/zvs/Lib1.res") / name for name in
                    ("txtres.txt", "wogoption.bmp", "wogoption2.bmp"))
DATA_TYPES = {".pac", ".zip", ".vid", ".snd", ".btn", ".txt", ".jpg"}
MOD_FOLDERS = {"data": DATA_TYPES, "lang": {".json", ".txt"}, "mp3": {".mp3"}}


def resource(path):
    if path in WOG_DIALOGS:
        return True
    if path.name == "mod.json" and len(path.parts) == 2:
        return True
    if len(path.parts) == 3 and path.parts[:2] == ("WoG", "Maps"):
        return path.suffix.lower() == ".h3c" or path.name.lower() == "zutorial.tut"
    if len(path.parts) < 3:
        return False
    return path.suffix.lower() in MOD_FOLDERS.get(path.parts[1].lower(), ())


def build(source, theme, target, version):
    target.mkdir(parents=True, exist_ok=True)
    mods = source / "Mods"
    files = {"LICENSE-ERA": source / "LICENSE"}
    for path in sorted(mods.rglob("*")):
        if path.is_file() and resource(path.relative_to(mods)):
            files[path.relative_to(source).as_posix()] = path
    for path in sorted(theme.iterdir()):
        if path.is_file() and (path.name in {"LICENSE", "OFL.txt"} or path.suffix in {".png", ".ttf"}):
            files["theme/" + path.name] = path

    for name in ("theme/era-background.png", "theme/era-emblem.png", "theme/LICENSE",
                 "theme/OFL.txt", "Mods/WoG/Data/hmm35wog.pac",
                 "Mods/WoG/Data/campaigns_data.pac", *(f"Mods/{p.as_posix()}" for p in WOG_DIALOGS),
                 "Mods/ERA Scripts/Data/ERA Scripts.pac", "Mods/Advanced Classes Mod/Data/acm_mod.zip"):
        if name not in files:
            raise ValueError(f"Missing resource {name}")

    if sum(name.startswith("Mods/WoG/Maps/") and name.lower().endswith(".h3c") for name in files) != 8:
        raise ValueError("Expected the eight Heroes Chronicles campaigns")

    hashes = {}
    seen = set()
    for name, path in files.items():
        if path.is_symlink() or name.casefold() in seen:
            raise ValueError(f"Ambiguous source for {name}")
        seen.add(name.casefold())
        dest = target / name
        dest.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(path, dest)
        with dest.open("rb") as stream:
            hashes[name] = file_digest(stream, "sha256").hexdigest()
    manifest = {"format": "h3era-resources-1", "era": version, "launcher": "1.0.5",
                "sha256": hashes}
    (target / "h3era-resources.json").write_text(
        json.dumps(manifest, indent=2, sort_keys=True) + "\n", encoding="utf-8")
    print(f"Prepared {len(files)} resources")


if __name__ == "__main__":
    build(Path(sys.argv[1]), Path(sys.argv[2]), Path(sys.argv[3]), sys.argv[4])

"""Record scalar outcomes with an isolated, user-supplied copy of ERA 2.306."""
import argparse
import hashlib
import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile

from suite import REVISION, FUNCTIONS, GROUPS, HERE, cases, header, read, sources


def verified(path, blob):
    content = path.read_bytes()
    if hashlib.sha1(b"blob %d\0" % len(content) + content).hexdigest() != blob:
        raise ValueError(f"{path}: expected ERA 2.306 git blob {blob}")
    return content


def install_drivers(reference, game):
    """Use byte slices so the original ZVSE2 parser handles syntax and types."""
    scripts = game / "Data/s/lib"
    scripts.mkdir(parents=True, exist_ok=True)
    parts = []
    for module, source, blob in sources():
        original = verified(reference / source, blob)
        if module == "wog_first_money":
            # Include the trigger itself. Record resource deltas around it.
            parts.append(original)
            continue
        if module == "wog_artillery":
            # Run the receiver as a non-interactive battle. The preceding
            # handler clears only the notification flag in this trigger.
            parts.append(b"!?FU(WOG_207_SetUpMysticismManaReduction);\r\n!!IF:V1000/0;")
        if module == "wog_week_of_monsters":
            declaration, = (line for line in original.splitlines()
                            if line.startswith(b"!#DC(WOG_20_INFERNO_WEEK)"))
            parts.append(declaration)
        blocks = re.split(rb"(?m)(?=^!\?)", original)
        for name in FUNCTIONS[module]:
            receiver = name + ";" if name.isdecimal() else f"({name})"
            start = b"!?FU" + receiver.encode("ascii")
            block, = (b for b in blocks if b.startswith(start))
            if name == "WOG_Hero_GetSpecMonster":
                # Feed the caller from MA instead of reading and mutating a live
                # combat stack. Preserve the guard, original call and float-to-int conversion.
                def statement(token):
                    line, = (line.strip() for line in block.splitlines() if line.strip().startswith(token))
                    return line.split(b";", 1)[0] + b";"
                block = b"\r\n".join((
                    start + b";", b"!#VA(heroId:x) (monId:x) (monLvl:x) (currHp:x);",
                    statement(b"!!if&(monId)"), statement(b"!!FU(WOG_39_Hero_GetSpecMonsterStats)"),
                    statement(b"!!VR(newHp:e)"), statement(b"!!VR(hp:y)"),
                    b"!!VRv713:S(damage:y);", b"!!VRv714:S(hp:y);", b"!!en;"))
            elif name == "WOG_202_CalcCounterSpellChance":
                # Supply the hero id directly because there is no combat manager at startup.
                prefix, suffix = block.split(b"!!BA:H(side)/?(hero:y);")
                block = prefix + b"!!VR(hero:y):S(side);" + suffix
            elif name == "WOG_204_FirstAidAfterBattle":
                # Only one damaged stack. Supply the draw, then pass the original
                # healing budget directly to the casualty calculation.
                prefix, _ = block.split(b"!!VRy2:R0/0/6;", 1)
                before, after = prefix.split(b"+1 R49")
                block = before + b"+x2" + after + b"!!FU7004:Px1/y1/0/0/x3/1/x4;\r\n"
            elif name == "7004":
                # Read both the creature HP and the result before changing a real stack.
                prefix, _ = block.split(b"!!BA&x1=(BATTLE_LEFT)", 1)
                block = prefix + b"!!VRv711:Sy8;\r\n!!VRv712:Sy5;\r\n"
            elif name == "WOG_33_CastSpellProcedure":
                # Keep the choice and the non-siege Earthquake retry. Stop
                # before calling the graphical battlefield or casting a spell.
                prefix, rest = block.split(b"!!HEi^battle_hero_0^:Z?", 1)
                _, retry = rest.split(b"!!el&(size)>1;", 1)
                retry, _ = retry.split(b"!!FU(WOG_33_CastSpellProcedure):P(newArray);", 1)
                block = (prefix + b"!!VRv712:S(spellInd:y);\r\n!!VRv713:S(spellID:y);\r\n"
                         b"!!if&(spellID)=(SPELL_EARTHQUAKE)/(size)>1;\r\n"
                         b"!!VR(success:y):S(FALSE);\r\n" + retry +
                         b"!!FU(WOG_33_CastSpellProcedure):P(newArray);\r\n!!en;\r\n")
            elif name == "WOG_33_CastSpellAtRandomPos":
                prefix, _ = block.split(b"!!SN:M(availablePos)/(randomInd)/", 1)
                block = prefix + b"!!VRv711:S(randomInd:y);\r\n!!en;\r\n"
            parts.append(block)
    parts.append((HERE / "drivers.erm.in").read_bytes())
    (scripts / "zz probe.erm").write_bytes(b"\r\n\r\n".join(parts))
    shutil.copyfile(HERE / "init.lua", game / "Data/Lua/init.lua")
    with (game / "cases.txt").open("w", encoding="ascii") as f:
        for name, args in cases():
            group = GROUPS[name]
            if group.command:
                values = "/".join(map(str, args))
                width = len(group.state.split()) + len(group.outputs.split())
                print(f"{width} FU{group.command}:P{values};", file=f)


def collect(game, output):
    status = (game / "probe.txt").read_text(encoding="ascii").splitlines()
    expected = list(cases())
    if status != ["Window", "OnBeforeErm", f"Done {len(expected)}"]:
        raise RuntimeError(f"reference batch did not finish: {status!r}")
    results = (game / "values.txt").read_text(encoding="ascii").splitlines()
    if len(results) != len(expected):
        raise RuntimeError(f"recorded {len(results)} of {len(expected)} cases")
    lines = list(header())
    for (name, args), result in zip(expected, results):
        values = result.split()
        n = len(GROUPS[name].state.split())
        inputs = " ".join([*map(str, args), *values[:n]])
        lines.append("\t".join((name, inputs, " ".join(values[n:]))))
    capture = game / "recorded.tsv"
    capture.write_text("\n".join(lines) + "\n", encoding="ascii")
    read(capture)
    with output.open("xb") as destination:
        destination.write(capture.read_bytes())
    print(f"Recorded {len(results)} reference cases in {output}")

# Stage only the reference VM, its core mod, constants and startup data.
# In particular, never load the user's plugins, Lua scripts or saved games.
WOG = "Mods/WoG/"
PLUGIN = WOG + "EraPlugins/"
BASE = WOG + "Data/"
LIB = BASE + "Scripts/lib/"
CONSTANTS = "Mods/Era Erm Framework/Data/s/lib/9999 era - consts.erm"
SUPPORT = (
    "h3era.exe", "era.dll", "MSS32.DLL", "smackw32.dll", "zdraw.dll",
    "vfs.dll", "kubazip.dll", "libspng.dll", "lua51.dll", "patcher_x86.dll",
    "default heroes3.ini", WOG + "angel.dll", WOG + "zvslib1.dll", WOG + "wog.ico",
    WOG + "mod.json", PLUGIN + "buttons.era", PLUGIN + "AfterWoG/no erm he f redraw.bin",
    PLUGIN + "AfterWoG/no erm ow r redraw.bin", BASE + "Redirections/Missing/era.json",
    BASE + "hmm35wog.pac", BASE + "era_InterfaceAssets.pac", BASE + "wog.snd",
    BASE + "wog.vid", BASE + "noMenuSmk.vid", WOG + "lang/era.json", CONSTANTS,
    LIB + "era/era.lua", LIB + "era/erm.lua", LIB + "era/mem.lua", LIB + "inspect.lua",
    LIB + "bitser.lua",
)


def stage(reference, resources, media, game):
    # A full clone and a sparse checkout with the pinned blobs cached both
    # work. A capture must never silently use a different local binary.
    env = dict(os.environ, GIT_NO_LAZY_FETCH="1", GIT_NO_REPLACE_OBJECTS="1")
    git = ["git", "-C", str(reference)]
    tree = subprocess.check_output(git + ["ls-tree", "-r", REVISION, "--", *SUPPORT], env=env)
    blobs = {}
    for entry in tree.decode("ascii").splitlines():
        details, path = entry.split("\t")
        blobs[path] = details.split()[-1]
    for path in SUPPORT:
        blob = blobs[path]
        src = reference / path
        if resources and not src.is_file() and (resources / path).is_file():
            src = resources / path
        if src.is_file():
            content = verified(src, blob)
        else:
            content = subprocess.check_output(git + ["cat-file", "blob", blob], env=env)
        if path == CONSTANTS:
            dest = game / "Data/s/lib/9999 consts.erm"
        elif path.startswith(LIB):
            dest = game / "Data/Lua/lib" / path[len(LIB):]
        elif path == "default heroes3.ini":
            dest = game / "heroes3.ini"
            content = re.sub(rb"(?m)^(Debug\.AbortOn(?:Erm)?Error\s*=\s*)0;", rb"\g<1>1;", content)
        else:
            dest = game / path
        dest.parent.mkdir(parents=True, exist_ok=True)
        dest.write_bytes(content)
    (game / "Mods/list.txt").write_bytes(b"WoG\r\n")
    for folder in ("Maps", "Games", "Debug"):
        (game / folder).mkdir()
    # The original game opens its LODs for write access, so use private
    # copies. Only this one map is available to the scenario picker.
    for name in ("H3ab_bmp.lod", "H3ab_spr.lod", "H3bitmap.lod", "H3sprite.lod"):
        shutil.copyfile(media / "Data" / name, game / "Data" / name)
    shutil.copyfile(media / "Maps/A Viking We Shall Go Allied.h3m", game / "Maps/Cases.h3m")
    install_drivers(reference, game)


def run_private(root, media):
    # Use an empty Wine prefix, a virtual X server and no host network,
    # home directory, user session, saves or other maps.
    tools = ("bwrap", "wine", "wineserver", "wineboot", "xvfb-run", "xdotool", "timeout")
    for tool in tools:
        if not shutil.which(tool):
            raise FileNotFoundError(tool)
    command = ["bwrap", "--unshare-all", "--die-with-parent", "--new-session"]
    for directory in ("/nix/store", "/run/current-system/sw", "/bin", "/usr", "/lib", "/lib64",
                      "/etc/fonts", "/etc/localtime", "/etc/hosts"):
        if Path(directory).exists():
            command.extend(["--ro-bind", directory, directory])
    command.extend(["--proc", "/proc", "--dev", "/dev", "--tmpfs", "/tmp", "--dir", "/run/user",
                    "--bind", str(root), "/work"])
    for name in ("BINKW32.DLL", "IFC20.dll", "MP3DEC.ASI", "Data/H3ab_ahd.snd",
                 "Data/Heroes3.snd", "Data/H3ab_ahd.vid", "Data/VIDEO.VID"):
        command.extend(["--ro-bind", str(media / name), "/work/game/" + name])
    command.extend(["--chdir", "/work/game", "--clearenv"])
    bins = {str(Path(shutil.which(x)).parent) for x in tools}
    for key, value in {
        "PATH": ":".join(sorted(bins)) + ":/run/current-system/sw/bin:/bin:/usr/bin",
        "HOME": "/work/home", "USER": "reference", "LANG": "C", "TMPDIR": "/tmp",
        "XDG_RUNTIME_DIR": "/run/user", "WINEPREFIX": "/work/prefix",
        "WINEDLLOVERRIDES": "winemenubuilder.exe=d;mscoree,mshtml=d", "WINEDEBUG": "-all",
    }.items():
        command.extend(["--setenv", key, value])
    (root / "home/.cache/fontconfig").mkdir(parents=True)
    shutil.copyfile(HERE / "boot.sh", root / "boot.sh")
    try:
        subprocess.run(command + ["--", "/bin/sh", "/work/boot.sh"], check=True, timeout=100)
    except (subprocess.CalledProcessError, subprocess.TimeoutExpired):
        for log in ("game/probe.txt", "game/Debug/Era/log.txt"):
            if (root / log).exists():
                print((root / log).read_text(errors="replace")[-1400:])
        raise


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("reference", type=Path, help="local era-project-eng Git checkout")
    parser.add_argument("media", type=Path, help="English Heroes III Complete game directory")
    parser.add_argument("--resources", type=Path, help="optional installed ERA resource directory")
    parser.add_argument("--output", type=Path, required=True, help="new file, never overwrites a capture")
    args = parser.parse_args()
    if args.output.exists():
        parser.error(f"{args.output} already exists")
    with tempfile.TemporaryDirectory(prefix="era-reference-") as work:
        root = Path(work).resolve()
        game = root / "game"
        stage(args.reference, args.resources, args.media, game)
        run_private(root, args.media.resolve())
        collect(game, args.output)


if __name__ == "__main__":
    main()

#!/usr/bin/env python3
"""Package the launcher, game and matched scripts without copying player data."""

import argparse
from hashlib import sha256
import json
import os
from pathlib import Path
import re
import shlex
import struct
import subprocess
import sys
import tempfile
from zipfile import ZIP_DEFLATED, BadZipFile, ZipFile, ZipInfo

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
LAUNCHERS = {"linux": "era-launcher", "windows": "era-launcher.exe"}
# The game's program, and the folder where the README's commands put it.
GAMES = {"linux": ("heroes3", ROOT / "build/linux/Game"),
         "windows": ("Heroes III.exe", ROOT / "build/windows")}
COMMENT = b"H3ERA Complete launcher bundle v1"
FONTS = {
    "Hack-Regular.txt": "Hack.txt",
    "UFL.txt": "Ubuntu.txt",
    "OFL.txt": "NotoEmoji.txt",
    "emoji-icon-font-mit-license.txt": "EmojiIcon.txt",
}


def checked_scripts():
    # Reuse the packer's exact layout and SDK checks. Only the already
    # built package may be distributed. A stale package requires another
    # run of pack.py, including its strict Luau check.
    sys.path.insert(0, str(ROOT / "era"))
    try:
        import pack
    finally:
        sys.path.pop(0)
    with tempfile.TemporaryDirectory() as staging:
        return pack.stage(Path(staging))


def pe_machine(name, data):
    if data[:2] == b"MZ" and len(data) >= 64:
        offset = struct.unpack_from("<I", data, 60)[0]
        if data[offset:offset + 4] == b"PE\0\0" and offset + 26 <= len(data):
            machine, flags, magic = struct.unpack_from("<H16xHH", data, offset + 4)
            if not flags & 0x2000 and (machine, magic) in (
                (0x14C, 0x10B), (0x8664, 0x20B), (0xAA64, 0x20B)
            ):
                return machine
    raise ValueError(f"{name} is not the expected Windows binary")


def elf_program(name, data):
    """The processor of a Linux program, and the loader it asks for."""
    if len(data) < 64 or data[:7] != b"\x7fELF\x02\x01\x01":
        raise ValueError(f"{name} must be a 64-bit Linux build")
    machine = struct.unpack_from("<H", data, 18)[0]
    arch = {62: "x86_64", 183: "aarch64"}.get(machine)
    if arch is None:
        raise ValueError(f"{name} must be an x86-64 or AArch64 build")
    offset = struct.unpack_from("<Q", data, 32)[0]
    size, count = struct.unpack_from("<HH", data, 54)
    if size < 56 or not count or offset + size * count > len(data):
        raise ValueError(f"{name} has invalid ELF program headers")
    for pos in range(offset, offset + size * count, size):
        kind, start, length = struct.unpack_from("<I4xQ16xQ", data, pos)
        if kind != 3:  # PT_INTERP
            continue
        raw = data[start:start + length]
        if (len(raw) != length or not raw.startswith(b"/") or not raw.endswith(b"\0")
                or b"\0" in raw[:-1]):
            raise ValueError(f"{name} has an invalid ELF interpreter path")
        return arch, raw[:-1].decode("utf-8")
    return arch, ""


def linux_start(arch, path):
    loader = {"x86_64": "/lib64/ld-linux-x86-64.so.2",
              "aarch64": "/lib/ld-linux-aarch64.so.1"}[arch]
    script = ['#!/bin/sh', 'set -eu', 'cd -- "$(dirname -- "$0")"',
              'export H3ERA_GAME_DIR="${H3ERA_GAME_DIR:-$PWD}"']
    # Preserve the built binary. If a Nix store interpreter is absent on
    # a conventional glibc system, the system loader can run it directly.
    if path.startswith("/nix/store/"):
        script.extend([f'if [ ! -x {shlex.quote(path)} ] && [ -x {loader} ]; then',
                       f'    exec {loader} "$PWD/era-launcher" "$@"', 'fi'])
    script.append('exec "$PWD/era-launcher" "$@"')
    return ("\n".join(script) + "\n").encode()


def package_folder(manifest):
    # A cargo that runs in a sandbox names its registry by the place it has
    # there. The same files are in the user's own registry.
    folder = Path(manifest).parent
    if not folder.exists() and "registry" in folder.parts:
        home = Path(os.environ.get("CARGO_HOME") or Path.home() / ".cargo")
        folder = home.joinpath(*folder.parts[folder.parts.index("registry"):])
    return folder


def cargo_notices(target):
    # Resolve only dependencies of the selected target, from the same
    # locally cached, locked packages as the release build.
    run = subprocess.run(
        ["cargo", "metadata", "--locked", "--offline", "--format-version", "1",
         "--filter-platform", target], cwd=HERE, capture_output=True
    )
    if run.returncode:
        raise ValueError(run.stderr.decode(errors="replace").strip())
    metadata = json.loads(run.stdout)
    graph = metadata["resolve"]
    normal = {node["id"]: [dep["pkg"] for dep in node["deps"]
                           if any(k["kind"] is None for k in dep["dep_kinds"])]
              for node in graph["nodes"]}
    queue, seen = [graph["root"]], set()
    while queue:
        node = queue.pop()
        if node not in seen:
            seen.add(node)
            queue.extend(normal[node])

    index = ["Rust dependencies of the ERA launcher", ""]
    notices, files = {}, {}
    for pkg in sorted(metadata["packages"], key=lambda p: (p["name"], p["version"])):
        if pkg["id"] not in seen or pkg["id"] == graph["root"]:
            continue
        label = f"{pkg['name']} {pkg['version']}"
        index.append(f"{label}  |  {pkg['license'] or pkg['license_file']}")
        source = package_folder(pkg["manifest_path"])
        if pkg["name"] == "epaint_default_fonts":
            for licence, filename in FONTS.items():
                files["licenses/fonts/" + filename] = (source / "fonts" / licence).read_bytes()
        for path in sorted(source.iterdir()):
            if path.is_file() and re.fullmatch(
                r"(?:licen[cs]e|notice|copyright|copying)(?:[-_.][a-z0-9._-]+)?", path.name, re.I
            ):
                text = path.read_text(encoding="utf-8").strip()
                notices.setdefault(text, []).append(f"{label} ({path.name})")

    if len(files) != len(FONTS):
        raise ValueError("cannot find the embedded egui font notices in the locked dependencies")
    for text, labels in notices.items():
        index.extend(["", "=" * 70, *labels, "", text])
    files["licenses/Rust-dependencies.txt"] = ("\n".join(index) + "\n").encode()
    return files


def check_game(platform, name, data, schema):
    if platform == "windows":
        if pe_machine(name, data) != 0x8664:
            raise ValueError(f"{name} must be a 64-bit Windows build")
    elif elf_program(name, data)[1].startswith("/nix/store/"):
        # Nix's SDL3 and FFmpeg are not on another computer either.
        raise ValueError(f"{name} was built with Nix and runs only there, "
                         "package one that was built without it")
    schemas = set(re.findall(rb"H3ERA-SCHEMA:(\d+)\0", data))
    if not schemas:
        raise ValueError(f"{name} is not the game built from this branch")
    if schemas != {schema}:
        raise ValueError(f"{name} and era.pack have different APIs. Rebuild {name}")


def payload(platform, launcher, folder):
    # Named files only. A build folder can hold a player's own files.
    program, usual = GAMES[platform]
    folder = folder or usual
    files = {name: (folder / name).read_bytes() for name in (program, "era.pack")}
    expected, names = checked_scripts()
    if files["era.pack"] != expected:
        raise ValueError("era.pack differs from the current sources. Run era/pack.py again")
    schema = files["era.pack"].split(b"\n", 1)[0].split()[1]
    check_game(platform, program, files[program], schema)

    example = folder / "era.example"
    if example.is_file():
        template = "# Enable one feature per line. Order is immaterial.\n"
        template += "".join(f"# {name}\n" for name in names)
        if example.read_text(encoding="utf-8") != template:
            raise ValueError("regenerate era.example with era/pack.py --profile")
        files["era.example"] = template.encode()

    name = LAUNCHERS[platform]
    app = launcher.read_bytes()
    if b"H3ERA_HOME" not in app:
        raise ValueError(f"use the ERA launcher build for {name}")
    files[name] = app
    if platform == "windows":
        arch = {0x14C: "i686", 0x8664: "x86_64", 0xAA64: "aarch64"}[pe_machine(name, app)]
        target = arch + "-pc-windows-msvc"
    else:
        arch, loader = elf_program(name, app)
        target = f"{arch}-unknown-linux-gnu"
        files["Play.sh"] = linux_start(arch, loader)
    files.update(cargo_notices(target))
    files["PLAYING.md"] = (HERE / "PLAYING.md").read_bytes()
    files["licenses/Project.txt"] = (ROOT / "LICENSE").read_bytes()
    for licence in ("ERA-Projects", "Luau", "Lua"):
        path = f"licenses/{licence}.txt"
        files[path] = (HERE / path).read_bytes()
    files["licenses/fonts/LiberationFonts.txt"] = (HERE / "fonts/OFL.txt").read_bytes()
    zlib = (ROOT / "vendor/zlib-1.1.3/zlib.h").read_bytes().split(b"*/", 1)[0]
    files["licenses/zlib.txt"] = b"Modified for Heroes III Complete.\n\n" + zlib + b"*/\n"
    return files


def bundle(output, files):
    if output.suffix.lower() != ".zip":
        raise ValueError("choose a .zip output path")
    if output.exists():
        with ZipFile(output) as old:
            if old.comment != COMMENT:
                raise ValueError(f"refusing to replace an unrelated archive at {output}")
    sums = "".join(f"{sha256(data).hexdigest()}  {name}\n" for name, data in sorted(files.items()))
    output.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=output.parent) as tmp:
        staged = Path(tmp) / output.name
        with ZipFile(staged, "w") as archive:
            archive.comment = COMMENT
            for name, data in sorted({**files, "SHA256SUMS": sums.encode()}.items()):
                info = ZipInfo(f"H3ERA/{name}")  # Fixed epoch, no host paths or timestamps.
                info.create_system = 3
                programs = (*LAUNCHERS.values(), *(game for game, _ in GAMES.values()), "Play.sh")
                mode = 0o755 if name in programs else 0o644
                info.external_attr = (0o100000 | mode) << 16
                archive.writestr(info, data, compress_type=ZIP_DEFLATED)
        with ZipFile(staged) as archive:
            if problem := archive.testzip():
                raise ValueError(f"failed to verify {problem}")
        staged.replace(output)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--platform", required=True, choices=LAUNCHERS)
    parser.add_argument("--launcher", type=Path, help="override era/launcher/target/release binary")
    parser.add_argument("--game-dir", type=Path,
                        help="override the folder with the game and era.pack")
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    launcher = args.launcher or HERE / "target/release" / LAUNCHERS[args.platform]
    try:
        files = payload(args.platform, launcher, args.game_dir)
        bundle(args.output, files)
    except (OSError, ValueError, BadZipFile) as error:
        parser.error(str(error))
    print(f"{args.output}  {len(files) + 1} files  {args.output.stat().st_size:,} bytes")


if __name__ == "__main__":
    main()

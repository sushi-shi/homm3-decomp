"""homm3.build.resources - compile an image's resource script into its .res.

    python3 -m homm3.build.resources [--out build/exe/heroes3.res]
    homm3 --image h3maped ...      # an editor's script (SCRIPTS)

The pinned VC6 SP3 RC.EXE compiles the resource script; every payload of
the produced .res (type, name, language, bytes and order) is then compared
with the retail `.rsrc` leaves in both directions, and any difference fails
and removes the .res. Retail payload order is the data order in `.rsrc`,
which LINK and CVTRES take from the .res record order, so the script's
statement order is retail's.

Binary resources never become repository inputs. The script is compiled
from a temporary stage beside a copy of it, where every file an ICON,
CURSOR or BITMAP statement names is rebuilt from the user's retail image:
an .ico or .cur container from the RT_GROUP_ICON/RT_GROUP_CURSOR directory
of that name and its RT_ICON/RT_CURSOR payloads, a .bmp from the RT_BITMAP
payload behind a file header (the game's one binary is `heroes3.ico`).
MFC's own resources come from the toolchain's MFC include directory, as an
AppWizard script includes `afxres.rc`. LINK converts the .res with the
pinned CVTRES 5.00.1736, whose objects carry the @comp.id 6/1735 that
retail's Rich header records.
"""
from __future__ import annotations

import argparse
import re
import shutil
import struct
import sys
import tempfile
from pathlib import Path

from homm3.core import common
from homm3.core.images import path as _image_path

ROOT = common.HOMM3_DIR
#: Each image's resource script, relative to the checkout.
SCRIPTS = {"game": "src/Game/heroes3.rc",
           "h3ccmped": "src/CampaignEditor/CampaignEditor.rc",
           "h3maped": "src/Editor/MapEditor.rc"}


def script_of(image: str | None = None) -> Path:
    import os
    from homm3.core.images import DEFAULT_IMAGE, IMAGE_ENV
    return ROOT / SCRIPTS[image or os.environ.get(IMAGE_ENV) or DEFAULT_IMAGE]


SCRIPT = script_of()
OUT = ROOT / _image_path(f"build/exe/{SCRIPT.stem.lower()}.res")
RT_CURSOR, RT_BITMAP, RT_ICON = 1, 2, 3
RT_GROUP_CURSOR, RT_GROUP_ICON = 12, 14
#: A statement whose payload is a file: `name ICON|CURSOR|BITMAP [flags] "file"`.
_FILE_STATEMENT = re.compile(
    r'^[ \t]*(\S+)[ \t]+(ICON|CURSOR|BITMAP)[ \t]+(?:(?:DISCARDABLE|MOVEABLE|FIXED|PURE|'
    r'IMPURE|PRELOAD|LOADONCALL)[ \t]+)*"([^"]+)"', re.M)


def _align4(value: int) -> int:
    return (value + 3) & ~3


def read_res(blob: bytes) -> list[dict]:
    """RES32 records in file order, without the leading null record."""
    def identifier(offset: int):
        if struct.unpack_from("<H", blob, offset)[0] == 0xFFFF:
            return struct.unpack_from("<H", blob, offset + 2)[0], offset + 4
        end = offset
        while blob[end:end + 2] != b"\0\0":
            end += 2
        return blob[offset:end].decode("utf-16le"), end + 2

    records, offset = [], 0
    while offset + 8 <= len(blob):
        size, header = struct.unpack_from("<II", blob, offset)
        rtype, cursor = identifier(offset + 8)
        name, cursor = identifier(cursor)
        language = struct.unpack_from("<IHH", blob, _align4(cursor))[2]
        data = blob[offset + header:offset + header + size]
        if not (rtype == 0 and name == 0):
            records.append({"type": rtype, "name": name, "language": language, "data": data})
        offset = _align4(offset + header + size)
    return records


def retail_resources(data: bytes) -> list[dict]:
    """The PE resource leaves of an image, in payload (data RVA) order."""
    from homm3.verify.link_diff import Pe
    pe = Pe.read(data)
    section = pe.section(".rsrc")
    tree = data[section[3]:section[3] + section[4]]

    def name(value: int):
        if not value & 0x80000000:
            return value
        at = value & 0x7FFFFFFF
        length = struct.unpack_from("<H", tree, at)[0]
        return tree[at + 2:at + 2 + 2 * length].decode("utf-16le")

    leaves = []

    def walk(at: int, path: list) -> None:
        named, ids = struct.unpack_from("<HH", tree, at + 12)
        for index in range(named + ids):
            key, target = struct.unpack_from("<II", tree, at + 16 + 8 * index)
            if target & 0x80000000:
                walk(target & 0x7FFFFFFF, path + [name(key)])
                continue
            rva, size = struct.unpack_from("<II", tree, target)
            rtype, rname = path
            leaves.append({"type": rtype, "name": rname, "language": name(key),
                           "rva": rva, "data": pe.read_at(rva, size)})

    walk(0, [])
    return sorted(leaves, key=lambda leaf: leaf["rva"])


def _one(retail: list[dict], rtype: int, name) -> bytes:
    found = [r["data"] for r in retail if r["type"] == rtype
             and (r["name"] == name or name is None)]
    if len(found) != 1:
        raise ValueError(f"expected one retail resource type {rtype} named {name}, "
                         f"found {len(found)}")
    return found[0]


def icon_container(retail: list[dict], name=None) -> bytes:
    """The .ico RC splits back into the retail RT_ICON + RT_GROUP_ICON
    `name` (the image's only group when None)."""
    group = _one(retail, RT_GROUP_ICON, name)
    reserved, kind, count = struct.unpack_from("<HHH", group, 0)
    if (reserved, kind) != (0, 1) or not count or len(group) != 6 + 14 * count:
        raise ValueError(f"unexpected retail RT_GROUP_ICON directory {group.hex()}")
    entries, images = [], []
    offset = 6 + 16 * count
    for index in range(count):
        width, height, colors, flags, planes, bits, size, ordinal = struct.unpack_from(
            "<BBBBHHIH", group, 6 + 14 * index)
        image = next((r["data"] for r in retail
                      if r["type"] == RT_ICON and r["name"] == ordinal), None)
        if image is None or len(image) != size:
            raise ValueError(f"retail RT_ICON {ordinal} does not match its group entry")
        entries.append(struct.pack("<BBBBHHII", width, height, colors, flags, planes,
                                   bits, size, offset))
        images.append(image)
        offset += size
    return struct.pack("<HHH", 0, 1, count) + b"".join(entries) + b"".join(images)


def cursor_container(retail: list[dict], name) -> bytes:
    """The .cur RC splits back into the retail RT_CURSOR + RT_GROUP_CURSOR
    `name`: each RT_CURSOR payload is its hotspot and then the image."""
    group = _one(retail, RT_GROUP_CURSOR, name)
    reserved, kind, count = struct.unpack_from("<HHH", group, 0)
    if (reserved, kind) != (0, 2) or not count or len(group) != 6 + 14 * count:
        raise ValueError(f"unexpected retail RT_GROUP_CURSOR directory {group.hex()}")
    entries, images = [], []
    offset = 6 + 16 * count
    for index in range(count):
        width, height, _planes, _bits, size, ordinal = struct.unpack_from(
            "<HHHHIH", group, 6 + 14 * index)
        payload = next((r["data"] for r in retail
                        if r["type"] == RT_CURSOR and r["name"] == ordinal), None)
        if payload is None or len(payload) != size:
            raise ValueError(f"retail RT_CURSOR {ordinal} does not match its group entry")
        x, y = struct.unpack_from("<HH", payload, 0)
        image = payload[4:]
        entries.append(struct.pack("<BBBBHHII", width & 0xFF, (height // 2) & 0xFF, 0, 0,
                                   x, y, len(image), offset))
        images.append(image)
        offset += len(image)
    return struct.pack("<HHH", 0, 2, count) + b"".join(entries) + b"".join(images)


def bitmap_file(retail: list[dict], name) -> bytes:
    """The .bmp whose file header RC strips from the retail RT_BITMAP `name`."""
    dib = _one(retail, RT_BITMAP, name)
    header, _w, _h, _planes, bits = struct.unpack_from("<IiiHH", dib, 0)
    used = struct.unpack_from("<I", dib, 32)[0] if header >= 36 else 0
    colors = used or (1 << bits if bits <= 8 else 0)
    return (b"BM" + struct.pack("<IHHI", 14 + len(dib), 0, 0, 14 + header + 4 * colors)
            + dib)


def staged_files(script_text: str, retail: list[dict]) -> dict[str, bytes]:
    """{file named by an ICON, CURSOR or BITMAP statement: its bytes rebuilt
    from the retail resource of that type and name}."""
    out = {}
    for name, kind, path in _FILE_STATEMENT.findall(script_text):
        key = int(name) if name.isdigit() else name.upper()
        build = {"ICON": icon_container, "CURSOR": cursor_container,
                 "BITMAP": bitmap_file}[kind]
        out[path.replace("\\\\", "\\")] = build(retail, key)
    return out


def compare(ours: list[dict], retail: list[dict]) -> list[str]:
    """Every payload mismatch, both directions; empty when exact."""
    problems = []
    if len(ours) != len(retail):
        problems.append(f"payload count {len(ours)} != retail {len(retail)}")
    for index, (a, b) in enumerate(zip(ours, retail)):
        mine = (a["type"], a["name"], a["language"])
        theirs = (b["type"], b["name"], b["language"])
        if mine != theirs:
            problems.append(f"[{index}] identity {mine} != retail {theirs}")
        elif a["data"] != b["data"]:
            first = next((i for i, (x, y) in enumerate(zip(a["data"], b["data"]))
                          if x != y), min(len(a["data"]), len(b["data"])))
            problems.append(f"[{index}] {mine}: bytes differ (sizes "
                            f"{len(a['data'])}/{len(b['data'])}, first at {first:#x})")
    return problems


def compile_resources(script: Path = SCRIPT, out: Path = OUT) -> Path:
    """Compile and gate the script; returns the .res path."""
    from homm3.build.link import run_wine
    from homm3.core.cc_wrap import ensure_wineserver, find_ci, msvc_dir, winepath_w
    from homm3.core.post_link import link_view, read_edits
    rc = find_ci(msvc_dir() / "bin", "rc.exe")
    if rc is None:
        raise ValueError(f"no RC.EXE under {msvc_dir()}/bin")
    retail, _findings = link_view(bytes(common.load_image()[0].data), read_edits())
    leaves = retail_resources(retail)
    out = Path(out)
    out.parent.mkdir(parents=True, exist_ok=True)
    out.unlink(missing_ok=True)
    ensure_wineserver()
    with tempfile.TemporaryDirectory(prefix=".rc-", dir=out.parent) as stage:
        staged = Path(stage) / script.name
        shutil.copyfile(script, staged)
        for name, data in staged_files(script.read_text(encoding="latin-1"), leaves).items():
            target = Path(stage).joinpath(*name.split("\\"))
            target.parent.mkdir(parents=True, exist_ok=True)
            target.write_bytes(data)
        # the Windows headers, then MFC's (afxres.h, afxres.rc and its res\ files)
        folders = [msvc_dir() / "include", find_ci(msvc_dir() / "mfc", "include")]
        includes = [f"/i{winepath_w(folder)}" for folder in folders if folder]
        output, code = run_wine(["wine", str(rc), "/r", *includes,
                                 f"/fo{winepath_w(out)}", staged.name], stage)
    if code or not out.is_file():
        tail = "\n".join(output.strip().splitlines()[-12:])
        raise ValueError(f"RC.EXE produced no .res (exit {code}):\n{tail}")
    problems = compare(read_res(out.read_bytes()), leaves)
    if problems:
        out.unlink(missing_ok=True)
        raise ValueError(f"{script.name} differs from the retail resources:\n  "
                         + "\n  ".join(problems))
    return out


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--src", type=Path, default=SCRIPT)
    parser.add_argument("--out", type=Path, default=OUT)
    args = parser.parse_args(argv)
    try:
        out = compile_resources(args.src, args.out)
    except (ValueError, OSError) as exc:
        print(f"[rc] {exc}", file=sys.stderr)
        return 1
    print(f"[rc] {args.src.name} -> {out} (every payload equals retail)")
    return 0


def logged_main(argv: list[str] | None = None) -> int:
    import shlex
    from homm3.core.usage import append, run_logged
    argv = list(sys.argv[1:] if argv is None else argv)
    command = shlex.join(["python3", "-m", "homm3.build.resources", *argv])
    return run_logged(main, argv, lambda rc, **meta: append(
        ROOT / "build/homm3_usage.log", command, rc, **meta), failure_rc=1)


if __name__ == "__main__":
    sys.exit(logged_main())

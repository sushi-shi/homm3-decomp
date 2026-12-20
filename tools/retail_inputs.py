#!/usr/bin/env python3
"""retail_inputs - the build inputs rebuilt from your own Heroes III programs.

    python3 tools/retail_inputs.py --game HEROES3.EXE [--h3maped h3maped.exe]
                                   [--h3ccmped h3ccmped.exe] [--out retail]

The source tree carries no binary taken from the retail programs. What the
build needs of them is rebuilt here from the executables you own:

  every file an image's resource script names in an ICON, CURSOR or BITMAP
  statement, where the script names it: beside the script for the game
  (`src/Game/heroes3.ico`), in the `res/` folder beside the script for the
  editors, as AppWizard laid out an MFC project (`src/Editor/res/MapEditor.ico`,
  its bitmaps and cursors). An .ico or .cur container is rebuilt from the
  RT_GROUP_ICON or RT_GROUP_CURSOR directory of that name and its RT_ICON
  or RT_CURSOR images, a .bmp from the RT_BITMAP payload behind a file
  header; the resource compiler turns them back into retail's payloads.
  Git ignores them (.gitignore);

and into OUT (default: `retail/` at the top of the tree, which Git ignores):

  imports/*.lib   import libraries for Miles, Smacker, Bink and IFC20.
                  With --vc6-lib, Bink and IFC20 use VC6's short format.
  <image>.stamp   the SHA-256 of the executable the files came from.

Each executable must be the pinned build (IMAGES: size and SHA-256 of the
GOG Complete 4.0 programs); --no-check accepts another. Nothing is read
from a vendor DLL. Standard library only.

"""
from __future__ import annotations

import argparse
import hashlib
import re
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

#: image key -> {"program", "size", "sha256", "script" (tree path of its
#: resource script), "vendor" (the DLLs whose import libraries it needs)}.
IMAGES: dict[str, dict] = {'h3ccmped': {'program': 'h3ccmped.exe',
              'size': 1212416,
              'sha256': '93e98214c1d21d320281f3ef6b8db5bb2ab5a1056b84bf0cf34815d01f7533c1',
              'script': 'src/CampaignEditor/CampaignEditor.rc'},
 'game': {'program': 'HEROES3.EXE',
          'size': 2732032,
          'sha256': '057c9d88e7206f6669a4615de2c6e02ab6c4e2d570a9e2badf07fe0bd6247274',
          'script': 'src/Game/heroes3.rc',
          'vendor': ['BINKW32.DLL', 'MSS32.DLL', 'SMACKW32.DLL', 'IFC20.dll']},
 'h3maped': {'program': 'h3maped.exe',
             'size': 2134016,
             'sha256': '4480fba145c9f885942cc668d4bce430fe39c0fa482d1a6e58f96318ab857a37',
             'script': 'src/Editor/MapEditor.rc'}}

RT_CURSOR, RT_BITMAP, RT_ICON = 1, 2, 3
RT_GROUP_CURSOR, RT_GROUP_ICON = 12, 14
#: A statement whose payload is a file: `name ICON|CURSOR|BITMAP [flags] "file"`.
_FILE_STATEMENT = re.compile(
    r'^[ \t]*(\S+)[ \t]+(ICON|CURSOR|BITMAP)[ \t]+(?:(?:DISCARDABLE|MOVEABLE|FIXED|PURE|'
    r'IMPURE|PRELOAD|LOADONCALL)[ \t]+)*"([^"]+)"', re.M)


# ------------------------------------------------------------------- PE --

class Image:
    """The sections and data directories of a 32-bit PE image."""

    def __init__(self, data: bytes):
        if data[:2] != b"MZ":
            raise ValueError("not an MZ executable")
        pe = struct.unpack_from("<I", data, 0x3C)[0]
        if data[pe:pe + 4] != b"PE\0\0":
            raise ValueError("not a PE image")
        count = struct.unpack_from("<H", data, pe + 6)[0]
        optional = struct.unpack_from("<H", data, pe + 20)[0]
        self.data = data
        self.directories = pe + 24 + 96            # PE32 optional header
        self.sections = []
        for index in range(count):
            at = pe + 24 + optional + 40 * index
            _size, rva, raw_size, raw = struct.unpack_from("<IIII", data, at + 8)
            self.sections.append((rva, raw, raw_size))

    def directory(self, index: int) -> tuple[int, int]:
        return struct.unpack_from("<II", self.data, self.directories + 8 * index)

    def offset(self, rva: int, size: int = 1) -> int:
        for start, raw, raw_size in self.sections:
            if start <= rva and rva + size <= start + raw_size:
                return raw + rva - start
        raise ValueError(f"RVA {rva:#x}+{size:#x} is not file backed")

    def read(self, rva: int, size: int) -> bytes:
        at = self.offset(rva, size)
        return self.data[at:at + size]

    def string(self, rva: int) -> str:
        at = self.offset(rva)
        return self.data[at:self.data.index(b"\0", at)].decode("latin-1")


def resource_leaves(data: bytes) -> list[dict]:
    """The image's resource leaves (type, name, language, rva, data), in
    payload order."""
    image = Image(data)
    root, _size = image.directory(2)
    leaves: list[dict] = []

    def name(value: int):
        if not value & 0x80000000:
            return value
        at = root + (value & 0x7FFFFFFF)
        length = struct.unpack("<H", image.read(at, 2))[0]
        return image.read(at + 2, 2 * length).decode("utf-16le")

    def walk(at: int, path: list) -> None:
        named, ids = struct.unpack("<HH", image.read(root + at + 12, 4))
        for index in range(named + ids):
            key, target = struct.unpack("<II", image.read(root + at + 16 + 8 * index, 8))
            if target & 0x80000000:
                walk(target & 0x7FFFFFFF, path + [name(key)])
                continue
            rva, size = struct.unpack("<II", image.read(root + target, 8))
            rtype, rname = path
            leaves.append({"type": rtype, "name": rname, "language": name(key),
                           "rva": rva, "data": image.read(rva, size)})

    if root:
        walk(0, [])
    return sorted(leaves, key=lambda leaf: leaf["rva"])


def import_table(data: bytes) -> dict[str, list[tuple[str | int, int]]]:
    """{dll: [(name or ordinal, hint)]} in import-table order."""
    image = Image(data)
    at, _size = image.directory(1)
    result: dict[str, list[tuple[str | int, int]]] = {}
    while at:
        original, _stamp, _chain, name, iat = struct.unpack("<5I", image.read(at, 20))
        if not any((original, name, iat)):
            break
        rows = result.setdefault(image.string(name), [])
        table = original or iat
        while True:
            thunk = struct.unpack("<I", image.read(table, 4))[0]
            table += 4
            if not thunk:
                break
            if thunk & 0x80000000:
                rows.append((thunk & 0xFFFF, -1))
            else:
                rows.append((image.string(thunk + 2),
                             struct.unpack("<H", image.read(thunk, 2))[0]))
        at += 20
    return result


# ------------------------------------------------------------ resources --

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


def named_files(script_text: str) -> list[str]:
    """The files the script's ICON, CURSOR and BITMAP statements name, in
    script order (`res\\MapEditor.ico`): the keys of staged_files."""
    return [path.replace("\\\\", "\\")
            for _name, _kind, path in _FILE_STATEMENT.findall(script_text)]




# ------------------------------------------------- long-format libraries --
#
# An import library of the old long format, as linkers before Visual C++ 5.0
# SP3 wrote it: every import is a COFF object of its own, and no member
# carries `@comp.id`. The member layout is LINK 5.10's (/IMPLIB, /DEF), the
# earliest writer at hand, less its `@comp.id`. Its public symbols are the
# import names themselves, so a stdcall name (`_AIL_startup@0`) and a C++
# name reach the image as the DLL spells them, which LIB /DEF cannot do for
# the former.

_IMAGE_REL_I386_DIR32, _IMAGE_REL_I386_DIR32NB = 6, 7
_DATA_4 = 0xC0300040                  # initialized, read/write, 4-aligned
_DATA_2 = 0xC0200040                  # the same, 2-aligned
_COMDAT = 0x1000
_TEXT_2 = 0x60201020                  # code, execute/read, 2-aligned, COMDAT
_SECTION_CLASS, _STATIC, _EXTERNAL = 104, 3, 2


def _coff(sections, symbols) -> bytes:
    """A COFF object. `sections`: (name, flags, data, [(offset, symbol, type)]);
    `symbols`: (name, value, section number, type, class, [aux records])."""
    strings = bytearray(4)

    def short(name: str) -> bytes:
        raw = name.encode("latin-1")
        if len(raw) <= 8:
            return raw.ljust(8, b"\0")
        offset = len(strings)
        strings.extend(raw + b"\0")
        return struct.pack("<II", 0, offset)

    count = sum(1 + len(aux) for *_rest, aux in symbols)
    at = 20 + 40 * len(sections)
    headers, bodies = b"", b""
    for name, flags, data, relocations in sections:
        raw_at = at if data else 0
        at += len(data)
        reloc_at = at if relocations else 0
        at += 10 * len(relocations)
        headers += short(name) + struct.pack("<IIIIIIHHI", 0, 0, len(data), raw_at, reloc_at,
                                              0, len(relocations), 0, flags)
        bodies += data + b"".join(struct.pack("<IIH", offset, symbol, kind)
                                  for offset, symbol, kind in relocations)
    table = b""
    for name, value, number, kind, storage, aux in symbols:
        table += short(name) + struct.pack("<IhHBB", value, number, kind, storage, len(aux))
        table += b"".join(aux)
    struct.pack_into("<I", strings, 0, len(strings))
    return struct.pack("<HHIIIHH", 0x14C, len(sections), 0, at, count, 0, 0) \
        + headers + bodies + table + bytes(strings)


def _section_aux(length: int, relocations: int, number: int = 0, selection: int = 0) -> bytes:
    return struct.pack("<IHHIHBxxx", length, relocations, 0, 0, number, selection)


def _hint_name(hint: int, name: str) -> bytes:
    raw = struct.pack("<H", hint) + name.encode("latin-1") + b"\0"
    return raw + b"\0" * (len(raw) & 1)


def long_members(dll: str, hints: dict[str, int]) -> list[tuple[bytes, list[str]]]:
    """[(object, public symbols)] of `dll`'s long-format library: the import
    descriptor, the null import descriptor, the null thunk, then one object
    per import in name order. A member's import name is its public symbol
    (`_AIL_startup@0`, `__imp__AIL_startup@0`), so the name reaches the
    hint/name table as retail spells it."""
    base = dll.rsplit(".", 1)[0]
    descriptor, null_thunk = f"__IMPORT_DESCRIPTOR_{base}", f"\x7f{base}_NULL_THUNK_DATA"
    out = [(_coff([(".idata$2", _DATA_4, bytes(20), [(0xC, 2, _IMAGE_REL_I386_DIR32NB),
                                                        (0x0, 3, _IMAGE_REL_I386_DIR32NB),
                                                        (0x10, 4, _IMAGE_REL_I386_DIR32NB)]),
                   (".idata$6", _DATA_2, _hint_name(0, dll)[2:], [])],
                  [(descriptor, 0, 1, 0, _EXTERNAL, []),
                   (".idata$2", 0xC0000040, 1, 0, _SECTION_CLASS, []),
                   (".idata$6", 0, 2, 0, _STATIC, []),
                   (".idata$4", 0xC0000040, 0, 0, _SECTION_CLASS, []),
                   (".idata$5", 0xC0000040, 0, 0, _SECTION_CLASS, []),
                   ("__NULL_IMPORT_DESCRIPTOR", 0, 0, 0, _EXTERNAL, []),
                   (null_thunk, 0, 0, 0, _EXTERNAL, [])]), [descriptor]),
           (_coff([(".idata$3", _DATA_4, bytes(20), [])],
                  [("__NULL_IMPORT_DESCRIPTOR", 0, 1, 0, _EXTERNAL, [])]),
            ["__NULL_IMPORT_DESCRIPTOR"]),
           (_coff([(".idata$5", _DATA_4, bytes(4), []), (".idata$4", _DATA_4, bytes(4), [])],
                  [(null_thunk, 0, 1, 0, _EXTERNAL, [])]), [null_thunk])]
    for name in sorted(hints):
        names = _hint_name(hints[name], name)
        imp = f"__imp_{name}"
        out.append((_coff(
            [(".text", _TEXT_2, b"\xff\x25" + bytes(4), [(2, 5, _IMAGE_REL_I386_DIR32)]),
             (".idata$5", _DATA_4 | _COMDAT, bytes(4), [(0, 8, _IMAGE_REL_I386_DIR32NB)]),
             (".idata$4", _DATA_4 | _COMDAT, bytes(4), [(0, 8, _IMAGE_REL_I386_DIR32NB)]),
             (".idata$6", _DATA_2 | _COMDAT, names, [])],
            [(".text", 0, 1, 0, _STATIC, [_section_aux(6, 1, 0, 1)]),
             (name, 0, 1, 0x20, _EXTERNAL, []),
             (".idata$5", 0, 2, 0, _STATIC, [_section_aux(4, 1, 0, 1)]),
             (imp, 0, 2, 0, _EXTERNAL, []),
             (".idata$4", 0, 3, 0, _STATIC, [_section_aux(4, 1, 2, 5)]),
             (".idata$6", 0, 4, 0, _STATIC, [_section_aux(len(names), 0, 2, 5)]),
             (descriptor, 0, 0, 0, _EXTERNAL, [])]), [name, imp]))
    return out


def _member_header(name: str, size: int) -> bytes:
    return (name.ljust(16) + "0".ljust(12) + " " * 12 + "0".ljust(8)
            + str(size).ljust(10) + "`\n").encode("latin-1")


def write_long_library(path: Path, dll: str, hints: dict[str, int]) -> Path:
    """Write `dll`'s long-format import library: the two linker members
    (LINK reads the second, sorted one), then the members, each named for
    the DLL."""
    return _write_archive(path, dll, long_members(dll, hints))


def _write_archive(path: Path, dll: str, members: list[tuple[bytes, list[str]]]) -> Path:
    if len(f"{dll}/") > 16:
        raise ValueError(f"{dll}: member name needs a long-names member")
    symbols = [(name, index) for index, (_body, names) in enumerate(members) for name in names]
    names_blob = b"".join(name.encode("latin-1") + b"\0" for name, _index in symbols)
    first_size = 4 + 4 * len(symbols) + len(names_blob)
    ordered = sorted(symbols, key=lambda item: item[0].encode("latin-1"))
    sorted_blob = b"".join(name.encode("latin-1") + b"\0" for name, _index in ordered)
    second_size = 4 + 4 * len(members) + 4 + 2 * len(symbols) + len(sorted_blob)
    def pad(size: int) -> int:
        return size + (size & 1)
    offset = 8 + 60 + pad(first_size) + 60 + pad(second_size)
    starts = []
    for body, _names in members:
        starts.append(offset)
        offset += 60 + pad(len(body))
    first = struct.pack(f">I{len(symbols)}I", len(symbols),
                        *(starts[index] for _name, index in symbols)) + names_blob
    second = struct.pack(f"<I{len(members)}I", len(members), *starts) \
        + struct.pack(f"<I{len(symbols)}H", len(symbols), *(index + 1 for _n, index in ordered)) \
        + sorted_blob
    out = bytearray(b"!<arch>\n")
    for name, body in [("/", first), ("/", second)] + [(f"{dll}/", body) for body, _ in members]:
        out += _member_header(name, len(body)) + body + (b"\n" if len(body) & 1 else b"")
    path.write_bytes(bytes(out))
    return path


def short_library(path: Path, dll: str, hints: dict[str, int], librarian: Path) -> Path:
    """Let the VC6 librarian generate the three common COFF members of
    this DLL, then use short import records for the client symbols.

    LIB /DEF alone renumbers the hints starting at zero. They are indices
    in the vendor's full export table. The game imports only part of it.
    """
    base = Path(dll).stem
    with tempfile.TemporaryDirectory(dir=path.parent) as tmp:
        definition = Path(tmp) / "exports.def"
        names = sorted(hints)
        definition.write_text(f"LIBRARY {base}\nEXPORTS\n" + "\n".join(names) + "\n",
                              encoding="ascii")
        subprocess.run([str(librarian), "/nologo", "/machine:ix86", "/def:exports.def",
                        f"/name:{dll}", "/out:exports.lib"], cwd=tmp, check=True)
        archive = (Path(tmp) / "exports.lib").read_bytes()
    # The archive has two directory members before the descriptor, null
    # descriptor and null thunk. Retain the librarian's objects verbatim.
    members = []
    offset = 8
    for symbol in (None, None, f"__IMPORT_DESCRIPTOR_{base}",
                   "__NULL_IMPORT_DESCRIPTOR", f"\x7f{base}_NULL_THUNK_DATA"):
        size = int(archive[offset + 48:offset + 58])
        offset += 60
        body = archive[offset:offset + size]
        if symbol:
            if symbol.encode("ascii") + b"\0" not in body:
                raise ValueError(f"{dll}: missing import library member {symbol}")
            members.append((body, [symbol]))
        offset += size + (size & 1)
    for name in names:
        # A C++ static data member has a storage-class digit after @@.
        data = bool(re.match(r"^\?\w+@\w+@@[0-2]", name))
        strings = f"{name}\0{dll}\0".encode("ascii")
        header = struct.pack("<HHHHIIHH", 0, 0xffff, 0, 0x14c, 0,
                             len(strings), hints[name], 4 | data)
        symbols = ["__imp_" + name] if data else [name, "__imp_" + name]
        members.append((header + strings, symbols))
    return _write_archive(path, dll, members)



def vendor_libraries(data: bytes, dlls, directory: Path,
                     librarian: Path | None = None) -> list[Path]:
    """Build import libraries from the game's import names and hints."""
    table = import_table(data)
    directory.mkdir(parents=True, exist_ok=True)
    out = []
    for vendor in dlls:
        dll = next((name for name in table if name.lower() == vendor.lower()), None)
        if dll is None:
            raise ValueError(f"the image imports nothing from {vendor}")
        rows = table[dll]
        if any(isinstance(name, int) for name, _hint in rows):
            raise ValueError(f"{dll}: imports by ordinal")
        library = directory / f"{Path(dll).stem.lower()}.lib"
        hints = {name: max(hint, 0) for name, hint in rows}
        if dll.lower() == "ifc20.dll":
            # The compiler emits the enclosure overload even though the
            # final link discards its caller. The IFC 2.0.3 SDK lists it
            # at index 124 in the vendor's export table.
            hints.setdefault("?ChangeParameters@CImmEnclosure@@QAEHPBUtagRECT@@"
                             "JJKKKKKKPAVCImmEffect@@J@Z", 124)
        if librarian and dll.lower() in ("binkw32.dll", "ifc20.dll"):
            short_library(library, dll, hints, librarian)
        else:
            write_long_library(library, dll, hints)
        out.append(library)
    return out


# ------------------------------------------------------------------ main --

def tree_root() -> Path:
    """The tree this file belongs to: tools/ is at its top."""
    return Path(__file__).resolve().parent.parent


def extract(key: str, exe: Path, out: Path, check: bool = True,
            root: Path | None = None, librarian: Path | None = None) -> list[Path]:
    """Write what image `key` needs of its executable `exe`: the files its
    resource script names beside the script in the tree at `root` (default:
    this tree), the vendor import libraries and the stamp into `out`."""
    spec = IMAGES[key]
    data = exe.read_bytes()
    digest = hashlib.sha256(data).hexdigest()
    if check and (len(data), digest) != (spec["size"], spec["sha256"]):
        raise ValueError(f"{exe} is not the pinned {spec['program']} (size {len(data)}, "
                         f"SHA-256 {digest}; expected {spec['size']}, {spec['sha256']}); "
                         "--no-check accepts it anyway")
    written = []
    script = (root or tree_root()) / spec["script"]
    staged = staged_files(script.read_text(encoding="latin-1"), resource_leaves(data))
    for name, payload in staged.items():
        target = script.parent.joinpath(*name.split("\\"))
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(payload)
        written.append(target)
    if spec.get("vendor"):
        written += vendor_libraries(data, spec["vendor"], out / "imports", librarian)
    out.mkdir(parents=True, exist_ok=True)
    stamp = out / f"{key}.stamp"
    stamp.write_text(f"{digest}  {exe.name}\n")
    written.append(stamp)
    return written


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(
        prog="retail_inputs.py",
        description="Rebuild the build's binary inputs from your own Heroes III programs.")
    for key, spec in IMAGES.items():
        parser.add_argument(f"--{key}", type=Path, metavar=spec["program"],
                            help=f"your {spec['program']}")
    parser.add_argument("--out", type=Path, default=tree_root() / "retail",
                        help="directory of the import libraries and stamps (default: "
                             "retail/ at the top of the tree); the resource files go "
                             "beside their scripts")
    parser.add_argument("--vc6-lib", type=Path,
                        help="VC6 RTM librarian for Bink and IFC20")
    parser.add_argument("--no-check", action="store_true",
                        help="accept executables that are not the pinned builds")
    args = parser.parse_args(argv)
    chosen = {key: getattr(args, key) for key in IMAGES if getattr(args, key, None)}
    if not chosen:
        parser.error("name at least one executable: "
                     + ", ".join(f"--{key}" for key in IMAGES))
    try:
        for key, exe in chosen.items():
            files = extract(key, exe, args.out, check=not args.no_check,
                            librarian=args.vc6_lib.resolve() if args.vc6_lib else None)
            print(f"[retail_inputs] {key}: {len(files)} files from {exe}")
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        print(f"[retail_inputs] ERROR: {error}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())

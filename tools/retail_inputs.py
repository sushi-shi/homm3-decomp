#!/usr/bin/env python3
"""retail_inputs - the pictures and import libraries the build needs.

    python3 tools/retail_inputs.py --game [HEROES3.EXE] [--h3maped [h3maped.exe]]
                                   [--h3ccmped [h3ccmped.exe]] [--out retail]
    python3 tools/retail_inputs.py --identify FILE
    python3 tools/retail_inputs.py --write-manifests --game HEROES3.EXE
                                   --h3maped h3maped.exe --h3ccmped h3ccmped.exe

The source tree carries no binary taken from the retail programs. For each
program named it writes:

  every file the program's resource script names in an ICON, CURSOR or
  BITMAP statement, where the script names it: beside the script for the
  game (`src/Game/heroes3.ico`), in the `res/` folder beside the script for
  the editors, as AppWizard laid out an MFC project
  (`src/Editor/res/MapEditor.ico`, its bitmaps and cursors). Git ignores
  them (.gitignore). Given your own executable, they are its pictures: an
  .ico or .cur container rebuilt from the RT_GROUP_ICON or RT_GROUP_CURSOR
  directory of that name and its RT_ICON or RT_CURSOR images, a .bmp from
  the RT_BITMAP payload behind a file header; the resource compiler turns
  them back into retail's payloads. Without it they are placeholders in
  the formats cmake/resource-formats.tsv lists: grey pictures, icons with
  a dark frame, cursors with a crosshair at their hotspot. They compile to
  resources of the same sizes and headers, so the program differs from one
  built with its own pictures only in their palettes and pixels;

and into OUT (default: `retail/` at the top of the tree, which Git ignores):

  imports/*.lib   for the game, import libraries for Miles, Smacker, Bink
                  and IFC20, from the names and hints cmake/vendor-imports.tsv
                  lists. With --vc6-lib, Bink and IFC20 use VC6's short format.
  <image>.stamp   the SHA-256 of the executable the pictures came from, or
                  `placeholder`.

A given executable must be the pinned build (IMAGES: size and SHA-256 of the
GOG Complete 4.0 programs) and agree with both manifests; --no-check accepts
another, and a disagreement with the manifests is then only a warning.

--identify prints which program a file is: `<image> pinned` for one of the
pinned builds, `<image> unpinned` for another file named like one.
--write-manifests writes both manifests into --manifests from your pinned
executables of all three programs. Nothing is read from a vendor DLL.
Standard library only.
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

#: The manifests the build reads instead of the executables, in the
#: directory --manifests names (cmake/ in the source tree).
IMPORTS_MANIFEST = "vendor-imports.tsv"
FORMATS_MANIFEST = "resource-formats.tsv"
#: Names an import library supplies although no program imports them: the
#: compiler references the IFC 2.0.3 SDK's enclosure overload from a caller
#: the final link discards. The SDK lists it at index 124 of IFC20.dll's
#: export table.
LIBRARY_ONLY = {"ifc20.dll": {
    "?ChangeParameters@CImmEnclosure@@QAEHPBUtagRECT@@JJKKKKKKPAVCImmEffect@@J@Z": 124}}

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


def _kinds(script_text: str) -> dict[str, str]:
    """{file the script names: ICON, CURSOR or BITMAP}, in script order."""
    return {path.replace("\\\\", "\\"): kind
            for _name, kind, path in _FILE_STATEMENT.findall(script_text)}


# ------------------------------------------------------ picture formats --
#
# cmake/resource-formats.tsv describes each file a script names: one row per
# image of an .ico or .cur (`entry` 1, 2, ...) and one for a .bmp. Every
# header field of the file is a column or follows from the columns, so a
# placeholder written from the rows compiles to resources of retail's sizes
# and headers. `height` is the picture's own height (an icon's or a cursor's
# DIB holds twice that: the colour rows, then the mask). `colors` is an
# icon's directory colour count and `hotspot` a cursor's, `-` elsewhere;
# `bytes` is the size of the DIB, which can exceed its header, palette and
# rows (two 24-bit bitmaps carry two bytes more).

_INFO = struct.Struct("<IiiHHIIiiII")              # BITMAPINFOHEADER
FORMAT_COLUMNS = ("image", "file", "kind", "entry", "width", "height", "bits", "planes",
                  "colors", "hotspot", "compression", "image_size", "ppm_x", "ppm_y",
                  "used", "important", "bytes")


def _palette(row: dict) -> int:
    """The colour table's entries."""
    return row["used"] or (1 << row["bits"] if row["bits"] <= 8 else 0)


def _info(dib: bytes, masked: bool) -> dict:
    (size, width, height, planes, bits, compression, image_size, ppm_x, ppm_y, used,
     important) = _INFO.unpack_from(dib)
    if size != _INFO.size:
        raise ValueError(f"a {size}-byte bitmap header (only BITMAPINFOHEADER is described)")
    if masked and height % 2:
        raise ValueError(f"an icon or cursor image of odd DIB height {height}")
    return {"width": width, "height": height // 2 if masked else height, "bits": bits,
            "planes": planes, "compression": compression, "image_size": image_size,
            "ppm_x": ppm_x, "ppm_y": ppm_y, "used": used, "important": important,
            "bytes": len(dib)}


def file_formats(kind: str, blob: bytes) -> list[dict]:
    """The rows (from `kind` on) that describe a picture file. A header
    field the rows cannot reproduce is an error."""
    if kind == "BITMAP":
        row = {"kind": kind, "entry": 1, "colors": None, "hotspot": None,
               **_info(blob[14:], False)}
        header = struct.unpack_from("<2sIHHI", blob)
        if header != (b"BM", len(blob), 0, 0, 14 + _INFO.size + 4 * _palette(row)):
            raise ValueError(f"an unexpected bitmap file header {blob[:14].hex()}")
        return [row]
    reserved, code, count = struct.unpack_from("<HHH", blob)
    if (reserved, code) != (0, {"ICON": 1, "CURSOR": 2}[kind]) or not count:
        raise ValueError(f"an unexpected {kind.lower()} directory {blob[:6].hex()}")
    rows, end = [], 6 + 16 * count
    for index in range(count):
        width, height, colors, zero, first, second, size, offset = struct.unpack_from(
            "<BBBBHHII", blob, 6 + 16 * index)
        image = blob[offset:offset + size]
        row = {"kind": kind, "entry": index + 1, **_info(image, True)}
        if kind == "ICON":
            row.update(colors=colors, hotspot=None)
            derived = (zero, first, second) == (0, row["planes"], row["bits"])
        else:
            row.update(colors=None, hotspot=(first, second))
            derived = (colors, zero) == (0, 0)
        if not derived or (width, height, len(image), offset) != (
                row["width"] & 0xFF, row["height"] & 0xFF, size, end):
            raise ValueError(f"{kind.lower()} entry {index + 1} does not describe its image")
        rows.append(row)
        end += size
    if end != len(blob):
        raise ValueError(f"{len(blob) - end} bytes after the {kind.lower()}'s images")
    return rows


def retail_formats(image: str, script_text: str, data: bytes) -> list[dict]:
    """The manifest rows of the files the script names, from the program."""
    kinds = _kinds(script_text)
    return [{"image": image, "file": path, **row}
            for path, blob in staged_files(script_text, resource_leaves(data)).items()
            for row in file_formats(kinds[path], blob)]


def _pixels(width: int, height: int, bits: int, value) -> bytes:
    """Bottom-up rows of `bits`-bit pixels, each padded to four bytes;
    value(x, y), from the top left, is a palette index or (24-bit) a grey."""
    stride = (width * bits + 31) // 32 * 4
    out = bytearray()
    for y in reversed(range(height)):
        line = bytearray(stride)
        for x in range(width):
            if bits == 24:
                line[3 * x:3 * x + 3] = bytes((value(x, y),) * 3)
            else:
                line[x * bits // 8] |= value(x, y) << (8 - bits - x * bits % 8)
        out += line
    return bytes(out)


def _placeholder_dib(row: dict, grey, clear=None) -> bytes:
    """A DIB of `row`'s format with a grey ramp for a palette: grey(x, y)
    is a pixel's level from 0 to 255 and, for an icon or a cursor, clear(x, y)
    its mask bit (1: the screen shows through)."""
    width, height, bits = row["width"], row["height"], row["bits"]
    if row["compression"] or bits not in (1, 4, 8, 24) or width <= 0 or height <= 0:
        raise ValueError(f"no placeholder for a {width}x{height} {bits}-bit picture of "
                         f"compression {row['compression']}")
    entries = _palette(row)
    levels = [255 * index // max(entries - 1, 1) for index in range(entries)]
    palette = b"".join(bytes((level, level, level, 0)) for level in levels)
    if bits == 24:
        colour = grey
    else:
        def colour(x, y):
            return (grey(x, y) * (len(levels) - 1) + 127) // 255
    masked = clear is not None
    header = _INFO.pack(_INFO.size, width, height * 2 if masked else height, row["planes"],
                        bits, 0, row["image_size"], row["ppm_x"], row["ppm_y"], row["used"],
                        row["important"])
    dib = header + palette + _pixels(width, height, bits, colour)
    if masked:
        dib += _pixels(width, height, 1, clear)
    if len(dib) > row["bytes"]:
        raise ValueError(f"a {row['bytes']}-byte DIB cannot hold a {width}x{height} "
                         f"{bits}-bit picture")
    return dib + bytes(row["bytes"] - len(dib))


def _icon_image(row: dict) -> bytes:
    """Light grey with a dark frame, opaque."""
    width, height = row["width"], row["height"]
    return _placeholder_dib(
        row, lambda x, y: 48 if x in (0, width - 1) or y in (0, height - 1) else 160,
        lambda x, y: 0)


def _cursor_image(row: dict) -> bytes:
    """A black crosshair with a white outline, centred on the hotspot."""
    hx, hy = row["hotspot"]

    def arm(x, y):
        return (x == hx and abs(y - hy) <= 7) or (y == hy and abs(x - hx) <= 7)

    def near(x, y):
        return any(arm(x + dx, y + dy) for dx in (-1, 0, 1) for dy in (-1, 0, 1))

    return _placeholder_dib(row, lambda x, y: 255 if near(x, y) and not arm(x, y) else 0,
                            lambda x, y: 0 if near(x, y) else 1)


def placeholder_file(kind: str, rows: list[dict]) -> bytes:
    """A picture file of the format `rows` describe (one row for a .bmp)."""
    if kind == "BITMAP":
        (row,) = rows
        dib = _placeholder_dib(row, lambda x, y: 160)
        return (b"BM" + struct.pack("<IHHI", 14 + len(dib), 0, 0,
                                    14 + _INFO.size + 4 * _palette(row)) + dib)
    images = [(_icon_image if kind == "ICON" else _cursor_image)(row) for row in rows]
    entries, offset = [], 6 + 16 * len(rows)
    for row, image in zip(rows, images):
        if kind == "ICON":
            colors, first, second = row["colors"], row["planes"], row["bits"]
        else:
            colors, (first, second) = 0, row["hotspot"]
        entries.append(struct.pack("<BBBBHHII", row["width"] & 0xFF, row["height"] & 0xFF,
                                   colors, 0, first, second, len(image), offset))
        offset += len(image)
    return (struct.pack("<HHH", 0, 1 if kind == "ICON" else 2, len(rows))
            + b"".join(entries) + b"".join(images))


def placeholder_files(script_text: str, rows: list[dict]) -> dict[str, bytes]:
    """{file the script names: a placeholder in the format of its `rows`
    (the program's rows of the formats manifest)}."""
    kinds = _kinds(script_text)
    described = {row["file"] for row in rows}
    if described != set(kinds):
        raise ValueError("the formats manifest does not describe the files the script names: "
                         + ", ".join(sorted(described ^ set(kinds))))
    out = {}
    for path, kind in kinds.items():
        mine = [row for row in rows if row["file"] == path]
        if any(row["kind"] != kind for row in mine):
            raise ValueError(f"{path}: the script names a {kind}, the manifest another kind")
        out[path] = placeholder_file(kind, mine)
    return out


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


def _vc6_members(path: Path, dll: str, names: list[str], librarian: Path):
    """The VC6 librarian's descriptor, null descriptor and null thunk."""
    base = Path(dll).stem
    with tempfile.TemporaryDirectory(dir=path.parent) as tmp:
        definition = Path(tmp) / "exports.def"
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
    return members


def short_library(path: Path, dll: str, hints: dict[str, int],
                  librarian: Path | None = None) -> Path:
    """Short COFF records keep the vendor's exact import names and hints.

    LLD needs these records to group the import tables correctly. Use
    the existing descriptor objects unless a VC6 librarian was requested.
    """
    names = sorted(hints)
    members = _vc6_members(path, dll, names, librarian) if librarian else long_members(dll, {})
    for name in names:
        # A C++ static data member has a storage-class digit after @@.
        data = bool(re.match(r"^\?\w+@\w+@@[0-2]", name))
        strings = f"{name}\0{dll}\0".encode("ascii")
        header = struct.pack("<HHHHIIHH", 0, 0xffff, 0, 0x14c, 0,
                             len(strings), hints[name], 4 | data)
        symbols = ["__imp_" + name] if data else [name, "__imp_" + name]
        members.append((header + strings, symbols))
    return _write_archive(path, dll, members)



# ------------------------------------------------------------ manifests --
#
# cmake/vendor-imports.tsv lists, for each program that links vendor DLLs,
# the names its import libraries supply: the DLL as the import table spells
# it, the name and its hint (the export's index in the vendor's export-name
# table), in import-table order; `imported` is `no` for a LIBRARY_ONLY name.

IMPORT_COLUMNS = ("image", "dll", "name", "hint", "imported")
_HEADERS = {
    IMPORTS_MANIFEST: (
        "# GENERATED by retail_inputs.py --write-manifests from the pinned programs.",
        "# The names the vendor import libraries supply (Miles, Smacker, Bink, IFC20):",
        "# the DLL as the program's import table spells it, the name and its hint, the",
        "# export's index in the vendor's export-name table, in import-table order.",
        "# `imported` is `no` for a name the libraries supply that no program imports",
        "# (the IFC 2.0.3 SDK's enclosure overload, which a discarded caller references)."),
    FORMATS_MANIFEST: (
        "# GENERATED by retail_inputs.py --write-manifests from the pinned programs.",
        "# The format of each file a resource script names, one row per image of an",
        "# .ico or .cur (`entry`) and one per .bmp: its BITMAPINFOHEADER fields with",
        "# the picture's own height (an icon's or cursor's DIB holds twice that),",
        "# an icon's directory colour count, a cursor's hotspot and the DIB's size",
        "# in `bytes`. Placeholders written from it compile to resources of the",
        "# program's own sizes and headers. Numbers and formats only, no pixels."),
}
_TEXT_COLUMNS = {"image", "file", "kind", "dll", "name", "imported"}


def program_imports(image: str, data: bytes, dlls) -> list[dict]:
    """The imports manifest's rows of a program that links `dlls`."""
    table = import_table(data)
    rows = []
    for vendor in dlls:
        dll = next((name for name in table if name.lower() == vendor.lower()), None)
        if dll is None:
            raise ValueError(f"the image imports nothing from {vendor}")
        if any(isinstance(name, int) for name, _hint in table[dll]):
            raise ValueError(f"{dll}: imports by ordinal")
        rows += [{"image": image, "dll": dll, "name": name, "hint": hint, "imported": "yes"}
                 for name, hint in table[dll]]
        held = {name for name, _hint in table[dll]}
        rows += [{"image": image, "dll": dll, "name": name, "hint": hint, "imported": "no"}
                 for name, hint in LIBRARY_ONLY.get(dll.lower(), {}).items()
                 if name not in held]
    return rows


def _cell(value) -> str:
    if value is None:
        return "-"
    if isinstance(value, tuple):
        return ",".join(map(str, value))
    return str(value)


def manifest_text(name: str, rows: list[dict]) -> str:
    """The text of manifest `name` (IMPORTS_MANIFEST or FORMATS_MANIFEST)."""
    columns = IMPORT_COLUMNS if name == IMPORTS_MANIFEST else FORMAT_COLUMNS
    lines = list(_HEADERS[name]) + ["\t".join(columns)]
    lines += ["\t".join(_cell(row[column]) for column in columns) for row in rows]
    return "\n".join(lines) + "\n"


def read_manifest(path: Path) -> list[dict]:
    """The rows of a manifest, with its numbers as ints, `-` as None and a
    hotspot as (x, y)."""
    lines = [line for line in path.read_text(encoding="utf-8").splitlines()
             if line and not line.startswith("#")]
    columns = lines[0].split("\t")
    rows = []
    for number, line in enumerate(lines[1:], 2):
        cells = line.split("\t")
        if len(cells) != len(columns):
            raise ValueError(f"{path}: row {number} has {len(cells)} of {len(columns)} cells")
        row = {}
        for column, cell in zip(columns, cells):
            if column in _TEXT_COLUMNS:
                row[column] = cell
            elif cell == "-":
                row[column] = None
            elif column == "hotspot":
                row[column] = tuple(int(part) for part in cell.split(","))
            else:
                row[column] = int(cell)
        rows.append(row)
    return rows


def manifest_texts(executables: dict[str, Path], root: Path,
                   images: dict[str, dict] | None = None) -> dict[str, str]:
    """{manifest name: text} written from the executables of every program
    of `images` (default: IMAGES), whose scripts are in the tree at `root`."""
    images = IMAGES if images is None else images
    if set(executables) != set(images):
        raise ValueError("the manifests describe every program: give "
                         + ", ".join(f"--{key}" for key in images))
    imports, formats = [], []
    for key, spec in images.items():
        data = executables[key].read_bytes()
        _pinned(spec, executables[key], data)
        script = (root / spec["script"]).read_text(encoding="latin-1")
        formats += retail_formats(key, script, data)
        if spec.get("vendor"):
            imports += program_imports(key, data, spec["vendor"])
    return {IMPORTS_MANIFEST: manifest_text(IMPORTS_MANIFEST, imports),
            FORMATS_MANIFEST: manifest_text(FORMATS_MANIFEST, formats)}


def _difference(what: str, ours: list[dict], theirs: list[dict]) -> str | None:
    """None when the rows agree, else where they first differ."""
    if ours == theirs:
        return None
    for index, (mine, other) in enumerate(zip(ours, theirs)):
        if mine != other:
            changed = [key for key in mine if mine[key] != other.get(key)]
            return (f"{what} row {index + 1} differs ({', '.join(changed)}: "
                    f"{[mine[key] for key in changed]} in the executable, "
                    f"{[other.get(key) for key in changed]} in the manifest)")
    return f"{what}: {len(ours)} rows in the executable, {len(theirs)} in the manifest"


def vendor_libraries(rows: list[dict], dlls, directory: Path,
                     librarian: Path | None = None, *, short_imports: bool = False) -> list[Path]:
    """Build the import libraries of `dlls` from a program's rows of the
    imports manifest."""
    directory.mkdir(parents=True, exist_ok=True)
    out = []
    for vendor in dlls:
        mine = [row for row in rows if row["dll"].lower() == vendor.lower()]
        if not mine:
            raise ValueError(f"the imports manifest lists nothing from {vendor}")
        dll = mine[0]["dll"]
        hints = {row["name"]: row["hint"] for row in mine}
        library = directory / f"{Path(dll).stem.lower()}.lib"
        if short_imports or (librarian and dll.lower() in ("binkw32.dll", "ifc20.dll")):
            short_library(library, dll, hints, librarian)
        else:
            write_long_library(library, dll, hints)
        out.append(library)
    return out


# ------------------------------------------------------------------ main --

def tree_root() -> Path:
    """The tree this file belongs to: tools/ is at its top."""
    return Path(__file__).resolve().parent.parent


def _pinned(spec: dict, exe: Path, data: bytes) -> str:
    """The executable's SHA-256; an error unless it is the pinned build."""
    digest = hashlib.sha256(data).hexdigest()
    if (len(data), digest) != (spec["size"], spec["sha256"]):
        raise ValueError(f"{exe} is not the pinned {spec['program']} (size {len(data)}, "
                         f"SHA-256 {digest}; expected {spec['size']}, {spec['sha256']}); "
                         "--no-check accepts it anyway")
    return digest


def identify(path: Path) -> tuple[str, bool]:
    """(image, pinned): the program whose pinned size and SHA-256 the file
    has, else the one whose name it has (case aside), unpinned."""
    size = path.stat().st_size
    for key, spec in IMAGES.items():
        if size == spec["size"] and hashlib.sha256(path.read_bytes()).hexdigest() == \
                spec["sha256"]:
            return key, True
    for key, spec in IMAGES.items():
        if path.name.lower() == spec["program"].lower():
            return key, False
    raise ValueError(f"{path} is none of the pinned programs ("
                     + ", ".join(spec["program"] for spec in IMAGES.values())
                     + ") and is not named like one")


def extract(key: str, exe: Path | None, out: Path, check: bool = True,
            root: Path | None = None, librarian: Path | None = None,
            manifests: Path | None = None) -> list[Path]:
    """Write what image `key` needs: the files its resource script names
    beside the script in the tree at `root` (default: this tree), from its
    executable `exe` or, when None, placeholders; the vendor import libraries
    and the stamp into `out`. The manifests are read from `manifests`
    (default: cmake/ of the tree)."""
    spec = IMAGES[key]
    root = root or tree_root()
    manifests = manifests or root / "cmake"
    script = root / spec["script"]
    text = script.read_text(encoding="latin-1")
    formats = [row for row in read_manifest(manifests / FORMATS_MANIFEST)
               if row["image"] == key]
    imports = [row for row in read_manifest(manifests / IMPORTS_MANIFEST)
               if row["image"] == key] if spec.get("vendor") else []
    if exe is None:
        staged, stamp_text = placeholder_files(text, formats), "placeholder\n"
    else:
        data = exe.read_bytes()
        digest = _pinned(spec, exe, data) if check else hashlib.sha256(data).hexdigest()
        differences = [_difference(FORMATS_MANIFEST, retail_formats(key, text, data), formats)]
        if spec.get("vendor"):
            differences.append(_difference(
                IMPORTS_MANIFEST, program_imports(key, data, spec["vendor"]), imports))
        for difference in filter(None, differences):
            if check:
                raise ValueError(f"{exe}: {difference}")
            print(f"[retail_inputs] warning: {exe}: {difference}", file=sys.stderr)
        staged = staged_files(text, resource_leaves(data))
        stamp_text = f"{digest}  {exe.name}\n"
    # Another build directory of the tree may have written the other kind of
    # pictures beside the script. A file is rewritten only when it differs,
    # and the stamp is touched only then, so that what reads the pictures
    # rebuilds exactly when they changed.
    written, changed = [], False
    for name, payload in staged.items():
        target = script.parent.joinpath(*name.split("\\"))
        changed |= _update(target, payload)
        written.append(target)
    if spec.get("vendor"):
        written += vendor_libraries(imports, spec["vendor"], out / "imports", librarian)
    stamp = out / f"{key}.stamp"
    if changed or not stamp.is_file() or stamp.read_text() != stamp_text:
        out.mkdir(parents=True, exist_ok=True)
        stamp.write_text(stamp_text)
    written.append(stamp)
    return written


def _update(path: Path, data: bytes) -> bool:
    """Write `data` to `path` unless it holds it already; whether it wrote."""
    if path.is_file() and path.read_bytes() == data:
        return False
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(data)
    return True


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(
        prog="retail_inputs.py",
        description="Write the pictures and import libraries the build needs, from your "
                    "own Heroes III programs or as placeholders.")
    for key, spec in IMAGES.items():
        parser.add_argument(f"--{key}", nargs="?", const="", metavar=spec["program"],
                            help=f"{spec['program']}'s files: its own pictures from your "
                                 f"{spec['program']}, placeholders without it")
    parser.add_argument("--out", type=Path, default=tree_root() / "retail",
                        help="directory of the import libraries and stamps (default: "
                             "retail/ at the top of the tree); the resource files go "
                             "beside their scripts")
    parser.add_argument("--manifests", type=Path, default=tree_root() / "cmake",
                        help=f"directory of {IMPORTS_MANIFEST} and {FORMATS_MANIFEST} "
                             "(default: cmake/ at the top of the tree)")
    parser.add_argument("--vc6-lib", type=Path,
                        help="VC6 RTM librarian for Bink and IFC20")
    parser.add_argument("--no-check", action="store_true",
                        help="accept executables that are not the pinned builds")
    parser.add_argument("--identify", type=Path, metavar="FILE",
                        help="print `<image> pinned` or `<image> unpinned` for FILE and exit")
    parser.add_argument("--write-manifests", action="store_true",
                        help="write both manifests into --manifests from the executables "
                             "of all programs")
    args = parser.parse_args(argv)
    chosen = {key: Path(getattr(args, key)) if getattr(args, key) else None
              for key in IMAGES if getattr(args, key, None) is not None}
    try:
        if args.identify:
            key, pinned = identify(args.identify)
            if not pinned:
                print(f"[retail_inputs] {args.identify} is not the pinned "
                      f"{IMAGES[key]['program']}; taking it for {IMAGES[key]['program']} "
                      "by its name", file=sys.stderr)
            print(f"{key} {'pinned' if pinned else 'unpinned'}")
            return 0
        if args.write_manifests:
            if None in chosen.values():
                parser.error("--write-manifests reads the executables: give each one's path")
            args.manifests.mkdir(parents=True, exist_ok=True)
            for name, text in manifest_texts(chosen, tree_root()).items():
                (args.manifests / name).write_text(text, encoding="utf-8")
                print(f"[retail_inputs] wrote {args.manifests / name}")
            return 0
        if not chosen:
            parser.error("name at least one program: "
                         + ", ".join(f"--{key} [{spec['program']}]"
                                     for key, spec in IMAGES.items()))
        for key, exe in chosen.items():
            files = extract(key, exe, args.out, check=not args.no_check,
                            librarian=args.vc6_lib.resolve() if args.vc6_lib else None,
                            manifests=args.manifests)
            print(f"[retail_inputs] {key}: {len(files)} files from "
                  f"{exe if exe else 'the placeholder formats'}")
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        print(f"[retail_inputs] ERROR: {error}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())

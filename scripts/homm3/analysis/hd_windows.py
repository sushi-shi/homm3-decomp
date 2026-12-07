#!/usr/bin/env python3
"""homm3 hdwin - the Windows HD Edition binaries' RTTI and asserts as native evidence.

Heroes III HD Edition for Windows (Ubisoft/DotEmu 2015, Steam app 297000)
ships two Visual C++ 2012 builds of the original source:

  game     `HOMM3 2.0.exe` (2015-04-02): the game as DotEmu carried it, with
           262 RTTI type descriptors, `src\\*.cpp` __FILE__ names and the
           port's DOTEMU_ASSERT(expression) format strings with the file
           name pooled beside each. Its .text is SteamStub-encrypted (the
           `.bind` section), so code, lines and call sites are not read.
  editor   `mapEditor.exe` (2015-03-20): the original 3DO MFC map editor
           (FileVersion 1.20) rebuilt against static MFC, with 861 RTTI type
           descriptors: every polymorphic editor class with its key
           (`.?AV` class, `.?AU` struct), its nesting, its anonymous
           namespace (`?A0x...`: a file-local class), its direct bases
           (the class hierarchy descriptors) and its vtable's slot count.

Visual C++ decorates the class key, so these keys are compiler-recorded
facts of the 2014 source export, as authoritative as Complete's own RTTI
for any type the retail images do not describe; Complete's retail RTTI
still wins where both speak. Nothing here is executed: the PE files are
only parsed, and verified against their pinned size and SHA-256.

  homm3 hdwin rtti [--image game|editor] [--out build/hd-windows]
  homm3 hdwin asserts [--out build/hd-windows]
  homm3 hdwin files

The binaries are found through $HOMM3_HD_WINDOWS_DIR or beside this
checkout or the main checkout as
`homm3-orig/versions/hd-windows-steam-2015/` (or `orig/versions/...`).
"""
from __future__ import annotations

import argparse
import csv
from dataclasses import dataclass, field
import hashlib
import os
from pathlib import Path
import re
import struct
import subprocess
import sys

from homm3.core import common

ROOT = common.HOMM3_DIR
OUT = ROOT / "build/hd-windows"
RELATIVE = "versions/hd-windows-steam-2015"
PINS = {
    "game": ("HOMM3 2.0.exe", 3595896,
             "b494418d26ab8a83dcf2526153b2be72de991f88a01281d0b3b078646d618358"),
    "editor": ("mapEditor.exe", 4516984,
               "3a726749443723b6488fa6a05b33344ada39a588c9a996d4a4d14019d16764f4"),
}
KEYS = {"V": "class", "U": "struct", "T": "union"}
ANONYMOUS = "{anonymous}"
# Library types linked into the builds: the C++ runtime and STL, MFC/ATL
# (VC6's own MFC headers name the older ones), DotEmu's and Steam's layers.
LIBRARY = re.compile(
    r"^(?:std::|stdext::|Concurrency::|ATL::|type_info$|bad_|exception$|"
    r"CMFC|COle|CMDI|CDock|CPane|CTabbed|CDocking|CBase|CBasePane|XEnum|XAccessible|"
    r"IAccessible|IUnknown|_AFX|AFX|_Locimp|DotEmu|Dotemu|dotemu|THEORA|TheoraPlayer|"
    r"SDL|Steam|ISteam|CGameServerPing|CCallback|PakManager|SpriteSheet|SocialManager|"
    r"SystemManager|EventLogger|video$)")


def _mfc_tokens(root: Path) -> set[str]:
    tokens: set[str] = set()
    for folder in root.glob("build/homm3-toolchain-vc6-sp3/msvc/mfc/INCLUDE"):
        for path in folder.rglob("*"):
            if path.is_file() and path.suffix.lower() in (".h", ".inl"):
                tokens.update(re.findall(r"\bC[A-Z]\w+", path.read_text(errors="replace")))
    return tokens


def locate(root: Path | None = None) -> Path | None:
    env = os.environ.get("HOMM3_HD_WINDOWS_DIR")
    if env:
        return Path(env) if Path(env).is_dir() else None
    root = Path(root or ROOT)
    bases = [root.parent]
    common_dir = subprocess.run(["git", "rev-parse", "--path-format=absolute",
                                 "--git-common-dir"], cwd=root,
                                capture_output=True, text=True).stdout.strip()
    if common_dir:
        bases += [Path(common_dir).parent, Path(common_dir).parent.parent]
    for base in bases:
        for folder in ("homm3-orig", "orig"):
            path = base / folder / RELATIVE
            if path.is_dir():
                return path
    return None


def read_image(image: str, root: Path | None = None) -> bytes:
    folder = locate(root)
    name, size, digest = PINS[image]
    if folder is None or not (folder / name).is_file():
        raise SystemExit(f"[hdwin] {name} not found: set $HOMM3_HD_WINDOWS_DIR or put it in "
                         f"../homm3-orig/{RELATIVE}/")
    data = (folder / name).read_bytes()
    if len(data) != size or hashlib.sha256(data).hexdigest() != digest:
        raise SystemExit(f"[hdwin] {folder / name}: not the pinned HD Windows {name}")
    return data


# --------------------------------------------------------------------------
# PE

@dataclass
class Pe:
    data: bytes
    base: int
    sections: list[tuple[str, int, int, int, int]]   # name, va, vsize, raw, rawsize

    @classmethod
    def parse(cls, data: bytes) -> "Pe":
        pe = struct.unpack_from("<I", data, 0x3c)[0]
        if data[pe:pe + 4] != b"PE\0\0":
            raise ValueError("not a PE file")
        nsec, = struct.unpack_from("<H", data, pe + 6)
        optsize, = struct.unpack_from("<H", data, pe + 20)
        base, = struct.unpack_from("<I", data, pe + 24 + 28)
        sections = []
        for i in range(nsec):
            at = pe + 24 + optsize + 40 * i
            name = data[at:at + 8].rstrip(b"\0").decode("latin1")
            vsize, va, rawsize, raw = struct.unpack_from("<IIII", data, at + 8)
            sections.append((name, base + va, vsize, raw, rawsize))
        return cls(data, base, sections)

    def offset(self, va: int) -> int | None:
        for _name, start, vsize, raw, rawsize in self.sections:
            if start <= va < start + max(vsize, rawsize) and va - start < rawsize:
                return raw + va - start
        return None

    def va(self, offset: int) -> int | None:
        for _name, start, _vsize, raw, rawsize in self.sections:
            if raw <= offset < raw + rawsize:
                return start + offset - raw
        return None

    def dword(self, va: int) -> int | None:
        at = self.offset(va)
        if at is None or at + 4 > len(self.data):
            return None
        return struct.unpack_from("<I", self.data, at)[0]

    def cstring(self, va: int) -> str | None:
        at = self.offset(va)
        if at is None:
            return None
        end = self.data.find(b"\0", at, at + 4096)
        return self.data[at:end].decode("latin1") if end >= 0 else None

    def section(self, name: str):
        return next(s for s in self.sections if s[0] == name)


# --------------------------------------------------------------------------
# RTTI

_DESCRIPTOR = re.compile(rb"\.\?A([VUT])([^\x00]{1,400}?)@@\x00")


def demangle(body: str) -> str:
    """`TResourceReward@TSeersHut` -> `TSeersHut::TResourceReward`; an
    anonymous namespace becomes {anonymous}; templates go through
    llvm-undname (raw text kept when it is absent)."""
    if "?$" not in body:
        names: list[str] = []
        for part in body.split("@"):
            if len(part) == 1 and part.isdigit() and int(part) < len(names):
                part = names[int(part)]
            elif part.startswith("?A"):
                part = ANONYMOUS
            names.append(part)
        return "::".join(reversed(names))
    return _undname(body) or body


_UNDNAME: dict[str, str] = {}


def _undname(body: str) -> str | None:
    if body in _UNDNAME:
        return _UNDNAME[body]
    try:
        out = subprocess.run(["llvm-undname"], input=f"??_7{body}@@6B@\n",
                             capture_output=True, text=True, check=False).stdout
    except OSError:
        return None
    lines = out.strip().split("\n")
    text = lines[1] if len(lines) > 1 else ""
    text = text.replace("const ", "", 1).replace("::`vftable'", "")
    _UNDNAME[body] = text or None
    return _UNDNAME[body]


@dataclass
class TypeInfo:
    image: str
    key: str
    name: str
    raw: str
    va: int
    bases: list[str] = field(default_factory=list)
    vtable_slots: int = 0

    @property
    def anonymous(self) -> bool:
        return ANONYMOUS in self.name

    def is_library(self, mfc: set[str]) -> bool:
        outer = self.name.split("<", 1)[0].split("::", 1)[0]
        return bool(LIBRARY.match(self.name.split("<", 1)[0])) or outer in mfc


def rtti(image: str, data: bytes) -> list[TypeInfo]:
    pe = Pe.parse(data)
    types: dict[int, TypeInfo] = {}
    for m in _DESCRIPTOR.finditer(data):
        va = pe.va(m.start())
        if va is None:
            continue
        raw = m.group(2).decode("latin1")
        td = va - 8                                  # pVFTable, spare, name
        types[td] = TypeInfo(image, KEYS[m.group(1).decode()], demangle(raw), raw, td)
    # Complete object locators {0, offset, cdOffset, pTypeDescriptor, pCHD}
    # in .rdata name each vtable (it follows the locator's pointer) and the
    # class hierarchy descriptor {0, attributes, count, pBaseClassArray}.
    _name, start, vsize, raw_at, rawsize = pe.section(".rdata")
    words = struct.unpack_from(f"<{rawsize // 4}I", data, raw_at)
    locators: dict[int, int] = {}                     # COL va -> td
    for i in range(len(words) - 4):
        if words[i] == 0 and words[i + 3] in types and words[i + 1] == 0:
            chd = words[i + 4]
            col = start + 4 * i
            locators[col] = words[i + 3]
            info = types[words[i + 3]]
            if not info.bases:
                info.bases = _direct_bases(pe, chd, types)
    # A vtable is the run after a pointer to a locator; its slots are code
    # pointers up to the next locator pointer or a non-code word.
    text = pe.section(".text")
    in_text = lambda v: text[1] <= v < text[1] + text[2]
    for i, word in enumerate(words):
        if word in locators:
            n = 0
            while i + 1 + n < len(words) and in_text(words[i + 1 + n]):
                n += 1
            info = types[locators[word]]
            info.vtable_slots = max(info.vtable_slots, n)
    return sorted(types.values(), key=lambda t: t.name)


def _direct_bases(pe: Pe, chd: int, types: dict[int, TypeInfo]) -> list[str]:
    count = pe.dword(chd + 8)
    array = pe.dword(chd + 12)
    if not count or count > 64 or array is None:
        return []
    bcds = [pe.dword(array + 4 * i) for i in range(count)]
    entries = []
    for bcd in bcds:
        if bcd is None:
            return []
        td = pe.dword(bcd)
        contained = pe.dword(bcd + 4) or 0
        entries.append((td, contained))
    bases, i = [], 1
    while i < len(entries):
        td, contained = entries[i]
        bases.append(types[td].name if td in types else f"{td:#x}")
        i += contained + 1
    return bases


# --------------------------------------------------------------------------
# Asserts and __FILE__ names

_ASSERT = re.compile(rb"(?<=\x00)(?:\[%s,%d\] \[%s %s\] )?DOTEMU_ASSERT\((.*?)\) failed at %s, "
                     rb"line: %d\n?\x00")
_FILE = re.compile(rb"(?:add_)?src\\[A-Za-z0-9_\\]+\.(?:cpp|c|h)\x00")


@dataclass
class Assert:
    expression: str
    file: str
    line: int | None
    site: int          # the format string's address


def asserts(data: bytes) -> list[Assert]:
    """Each DOTEMU_ASSERT format string with the __FILE__ name the compiler
    pooled just before it. The game's .text is SteamStub-encrypted (the
    `.bind` section), so the line pushed at each site is not readable."""
    pe = Pe.parse(data)
    out: list[Assert] = []
    for m in _ASSERT.finditer(data):
        before = data[max(0, m.start() - 512):m.start()]
        files = list(_FILE.finditer(before))
        file = files[-1].group(0)[:-1].decode("latin1") if files else ""
        out.append(Assert(m.group(1).decode("latin1"), file, None, pe.va(m.start()) or 0))
    return out


def source_files(data: bytes) -> list[str]:
    return sorted({m.group(0)[:-1].decode("latin1") for m in _FILE.finditer(data)})


# --------------------------------------------------------------------------
# Tables

def table_path(image: str, root: Path | None = None) -> Path:
    root = Path(root or ROOT)
    path = root / "build/hd-windows" / f"{image}-rtti.tsv"
    if not path.is_file():
        write_rtti(image, rtti(image, read_image(image, root)), path.parent)
    return path


def rows(image: str, root: Path | None = None) -> list[dict[str, str]]:
    with table_path(image, root).open(newline="") as stream:
        return list(csv.DictReader(stream, delimiter="\t"))


LETTERS = {v: k for k, v in KEYS.items()}


def write_rtti(image: str, types: list[TypeInfo], out: Path, root: Path | None = None) -> None:
    mfc = _mfc_tokens(Path(root or ROOT))
    out.mkdir(parents=True, exist_ok=True)
    with (out / f"{image}-rtti.tsv").open("w", newline="") as stream:
        writer = csv.writer(stream, delimiter="\t", lineterminator="\n")
        writer.writerow(["origin", "key", "name", "bases", "vtable_slots", "descriptor"])
        for t in types:
            writer.writerow(["library" if t.is_library(mfc) else "source", t.key, t.name,
                             "; ".join(t.bases), t.vtable_slots,
                             f".?A{LETTERS[t.key]}{t.raw}@@"])


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(prog="homm3 hdwin", description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = parser.add_subparsers(dest="command", required=True)
    p = sub.add_parser("rtti", help="write and print the RTTI type table")
    p.add_argument("--image", choices=("game", "editor"), action="append")
    p.add_argument("--out", type=Path, default=OUT)
    p.add_argument("--all", action="store_true", help="also print library types")
    p = sub.add_parser("asserts", help="DOTEMU_ASSERT expressions with file and line")
    p.add_argument("--out", type=Path, default=OUT)
    sub.add_parser("files", help="the game's __FILE__ names")
    args = parser.parse_args(argv)
    if args.command == "rtti":
        for image in args.image or ("game", "editor"):
            types = rtti(image, read_image(image))
            write_rtti(image, types, args.out)
            mfc = _mfc_tokens(ROOT)
            for t in types:
                if args.all or not t.is_library(mfc):
                    print(f"{image}\t{t.key}\t{t.name}\t{'; '.join(t.bases)}\t{t.vtable_slots}")
            print(f"[hdwin] {image}: {len(types)} types, "
                  f"{sum(not t.is_library(mfc) for t in types)} source, "
                  f"{sum(t.anonymous for t in types)} in anonymous namespaces", file=sys.stderr)
        return 0
    if args.command == "asserts":
        found = asserts(read_image("game"))
        args.out.mkdir(parents=True, exist_ok=True)
        with (args.out / "game-asserts.tsv").open("w", newline="") as stream:
            writer = csv.writer(stream, delimiter="\t", lineterminator="\n")
            writer.writerow(["file", "line", "expression", "site"])
            for a in sorted(found, key=lambda a: (a.file, a.line or 0)):
                writer.writerow([a.file, a.line if a.line is not None else "", a.expression,
                                 f"{a.site:#x}"])
                print(f"{a.file}:{a.line}\t{a.expression}")
        return 0
    if args.command == "files":
        for name in source_files(read_image("game")):
            print(name)
        return 0
    return 1


if __name__ == "__main__":
    sys.exit(main())

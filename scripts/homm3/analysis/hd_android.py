#!/usr/bin/env python3
"""homm3 hd - the Heroes III HD Edition Android port's symbols as native evidence.

`libhomm3.so` of Heroes III HD for Android (Ubisoft/DotEmu, APK 1.1.6,
2015, armeabi-v7a Thumb-2, g++ with STLport) keeps its dynamic symbol table:
every non-static function and global of the game, with Itanium-mangled C++
names. The port's own `__FILE__` strings (`sk_linux.cpp`, `kblinux.cpp`,
`smackmgr_linux.cpp`, `remote_linux.cpp`) show it was built on top of Loki's
Linux port of the game: an older copy of the original source than Complete
(mostly Dreamcast's interfaces), plus
DotEmu's renderer, Theora player, touch input, achievements and JNI glue.
There are no debug sections (.debug_*, .stab); `.comment` names the compiler.

What the table proves, by kind:

  function  the qualified name, the parameter types with their cv and
            reference layers (Itanium mangling has no return type for a
            non-template function and no `static`), a member's `const`, and
            weak (an inline body emitted out of line: a header-inline method,
            an implicit member, a template instance) against strong (an
            out-of-line definition). A method in a vtable is virtual.
  data      a global's spelling and size. C++ variables at namespace scope
            are not mangled, so their types are not recorded; static data
            members are (`_ZN5Class6memberE`).
  class     a polymorphic class's base classes (its `_ZTI` type_info:
            `__si_class_type_info` one base, `__vmi_class_type_info` several)
            and its virtual slots in order (`_ZTV`).

Itanium mangling has no class key (class/struct/union), and nothing here
gives return types of non-template functions or the types of globals.

Each symbol is put in one origin:

  runtime   STLport, libsupc++/libgcc, EABI helpers, operator new/delete
  port      DotEmu/Android/iOS/SDL/Theora/GL additions (names below)
  game      the rest: the original game source as the port kept it

The HD source is older than Complete and passed through Loki's port, so an
HD name is a lead that the census, the type audits and a human pairing
weigh; Windows retail evidence decides (docs/matching/naming.md).

  homm3 hd symbols [--out build/hd-android]   write symbols.tsv, classes.tsv
  homm3 hd show PATTERN [--origin O]          rows whose name matches PATTERN
  homm3 hd calls NAME                         a function's direct calls (Thumb BL/BLX)
  homm3 hd callers NAME                       the functions that call it directly
  homm3 hd disasm NAME                        its Thumb disassembly, calls and globals named
  homm3 hd refs GLOBAL                        the functions that address a global
  homm3 hd class NAME                         a class's bases and virtual slots

The library is never executed, only parsed. It is found through
$HOMM3_HD_ANDROID_SO, or beside this checkout or the main checkout as
`homm3-orig/versions/hd-android-1.1.6/libhomm3.so` (or `orig/versions/...`),
and verified against its pinned size and SHA-256 (SOURCE.txt beside it).
"""
from __future__ import annotations

import argparse
from bisect import bisect_right
import csv
from dataclasses import dataclass, field
import hashlib
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys

from homm3.core import common

ROOT = common.HOMM3_DIR
OUT = ROOT / "build/hd-android"
RELATIVE = "versions/hd-android-1.1.6/libhomm3.so"
SIZE = 2713116
SHA256 = "759599d3027646e0db9871e06c03ff239452b617770880be8cd5b78e14096a64"

COLUMNS = ["origin", "kind", "bind", "address", "size", "qualified", "params", "const",
           "virtual", "mangled", "demangled"]

# DotEmu's own spellings and the platform layers it added; matched against the
# outermost scope of a qualified name (or the whole name of a free symbol).
PORT = re.compile(
    r"^(?:Java_|JNI_|_JNIEnv|_JavaVM|getJNI|SDL|Mix_|THEORA|Theora|theora|ogg|vorbis|"
    r"protobuf|crash_report|Crash|gl[A-Z]|GL|Dotemu|dotemu|DotEmu|DOTEMU|Android|IOS|"
    r"Pak(?:Manager|Entry)|bitmapPAK|SpriteSheet|FontData|FontManager|TextureAtlas|"
    r"Achievement|SocialManager|SystemManager|EventLogger|HD_|.*_HD$|Touch|touch|"
    r"Swipe|Pinch|Zoom|config_|backbuffer|SoundCache|RectsQueue|Shader|Texture|"
    r"context(?:Req|Use)|graphics_initialized|forceFullUpdate|forceScreenUpdate|"
    r"forceSoundPause|drag_|combat_spriteCrop|createObjArray|destroyObjArray|"
    r"VWClipScaleToScreenBuffer|VWScaleToScreenBuffer|TutAnimatedDlg|faqPage|"
    r"FAQ|Tutorial|PVR|PKM|"
    # Loki's Linux layer under the port (sk_linux.cpp, the skNet* netplay,
    # SDL options, the Mac netcode it carried over)
    r"sk[A-Z]|sknet|mac_|option_|sdl_|screen_(?:width|height)$|middle_button$|"
    # DotEmu's touch, tutorial, social and renderer state
    r"swipe|tip[A-Z]|tap[A-Z]|longPress|check_long_press|MultiTouch|mob[A-Z]|"
    r"ProcessSDLEvents|IsGamePaused|convert_utf8|getAchievement|getShader|is_etc1|"
    r"decoding_thread|emergency_cleanup|init_log|close_log|programUniforms|v3_pixel|"
    r"vidTex|termsWidget|tutorial|UpdateTutorial|lobbyFilter|isRadarSelected|"
    r"(?:selected|previous)Cell|previousSelectTime|MouseSurfaceTex|socialManager$|"
    r"timeInPause|timeSpentInPause|game_paused$|inPause$|dump_profile|"
    r"ForceFullUpdateScreenOnNextCall|VideoAutoUpdate|winsock)")
# A port method or overload inside a game class (`CSprite::Draw_HD`,
# `CDPlayHeroes::DotEmu_ReceiveMsg`, `CNetPlayerInfo::SetName_UTF8`), or one
# taking the port's types.
PORT_MEMBER = re.compile(r"_HD\b|DotEmu|Dotemu|_UTF8\b|SpriteSheet|SDL_|"
                         r"::(?:loadTexture|SetPlayerColor|ScreenDrag|"
                         r"(?:dispose|reload)SomeResources)\b")
# Itanium's builtin type_info objects (`typeinfo for unsigned int*`).
BUILTIN = re.compile(r"^(?:(?:un)?signed |long |short )*(?:bool|char(?:16_t|32_t)?|wchar_t|"
                     r"short|int|long|float|double|void|decimal\d+|decltype\(nullptr\))"
                     r"(?: const)?\*?$|^(?:un)?signed char|^unsigned|^long|^short")
RUNTIME = re.compile(
    r"^(?:std|__cxxabiv1|__gnu_cxx|__cxa|__aeabi|__gxx|__gnu|_+Unwind|__restore|"
    r"restore_core|__(?:u?div|mod)|__bss_start|_edata|_end$|operator (?:new|delete)|"
    r"__dso_handle|__sync|__clear_cache|_GLOBAL_)")


# --------------------------------------------------------------------------
# Locating and reading the library

def locate(root: Path | None = None) -> Path | None:
    env = os.environ.get("HOMM3_HD_ANDROID_SO")
    if env:
        return Path(env) if Path(env).is_file() else None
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
            if path.is_file():
                return path
    return None


def read_library(root: Path | None = None) -> bytes:
    path = locate(root)
    if path is None:
        raise SystemExit("[hd] libhomm3.so not found: set $HOMM3_HD_ANDROID_SO or put it at "
                         f"../homm3-orig/{RELATIVE}")
    data = path.read_bytes()
    if len(data) != SIZE or hashlib.sha256(data).hexdigest() != SHA256:
        raise SystemExit(f"[hd] {path}: not the pinned HD Android 1.1.6 libhomm3.so")
    return data


@dataclass
class Symbol:
    name: str
    value: int
    size: int
    kind: str      # FUNC, OBJECT, NOTYPE
    bind: str      # GLOBAL, WEAK
    demangled: str = ""

    @property
    def address(self) -> int:
        return self.value & ~1 if self.kind == "FUNC" else self.value


@dataclass
class Elf:
    data: bytes
    sections: dict[str, tuple[int, int, int]]      # name -> (addr, offset, size)
    symbols: list[Symbol]
    relocs: dict[int, tuple[int, str]]             # address -> (type, symbol name)
    plt: dict[int, str] = field(default_factory=dict)  # PLT entry address -> import

    def word(self, address: int) -> int | None:
        for addr, offset, size in self.sections.values():
            if addr and addr <= address < addr + size:
                at = offset + address - addr
                if at + 4 > len(self.data):
                    return None                       # .bss has no file bytes
                return struct.unpack_from("<I", self.data, at)[0]
        return None

    def code(self, address: int, size: int) -> bytes:
        addr, offset, _ = self.sections[".text"]
        return self.data[offset + address - addr:offset + address - addr + size]


SYMBOL_KINDS = {0: "NOTYPE", 1: "OBJECT", 2: "FUNC"}
BINDS = {1: "GLOBAL", 2: "WEAK"}


def parse_elf(data: bytes) -> Elf:
    if data[:4] != b"\x7fELF" or data[4] != 1 or data[5] != 1:
        raise ValueError("not a little-endian ELF32 file")
    shoff, = struct.unpack_from("<I", data, 0x20)
    shentsize, shnum, shstrndx = struct.unpack_from("<HHH", data, 0x2e)
    raw = [struct.unpack_from("<10I", data, shoff + i * shentsize) for i in range(shnum)]
    names_at = raw[shstrndx][4]

    def cstr(offset: int) -> str:
        return data[offset:data.index(b"\0", offset)].decode("latin-1")

    sections = {cstr(names_at + s[0]): (s[3], s[4], s[5]) for s in raw}
    _, symoff, symsize = sections[".dynsym"]
    _, stroff, _ = sections[".dynstr"]
    symbols: list[Symbol] = []
    for i in range(symsize // 16):
        st_name, value, size, info, _other, shndx = struct.unpack_from(
            "<IIIBBH", data, symoff + 16 * i)
        symbols.append(Symbol(cstr(stroff + st_name), value, size,
                              SYMBOL_KINDS.get(info & 0xf, str(info & 0xf)),
                              BINDS.get(info >> 4, "LOCAL") if shndx else "UND"))
    relocs: dict[int, tuple[int, str]] = {}
    for section in (".rel.dyn", ".rel.plt"):
        if section not in sections:
            continue
        _, offset, size = sections[section]
        for i in range(size // 8):
            where, info = struct.unpack_from("<II", data, offset + 8 * i)
            relocs[where] = (info & 0xff, symbols[info >> 8].name if info >> 8 else "")
    elf = Elf(data, sections, symbols, relocs)
    # ARM PLT: a 20-byte header, then one 12-byte entry per .rel.plt slot.
    if ".plt" in sections and ".rel.plt" in sections:
        plt_addr = sections[".plt"][0]
        _, offset, size = sections[".rel.plt"]
        for i in range(size // 8):
            _where, info = struct.unpack_from("<II", data, offset + 8 * i)
            elf.plt[plt_addr + 20 + 12 * i] = symbols[info >> 8].name
    return elf


def demangle(names: list[str]) -> list[str]:
    tool = shutil.which("c++filt") or shutil.which("llvm-cxxfilt")
    if not tool:
        return ["" for _ in names]
    result = subprocess.run([tool], input="\n".join(names) + "\n", capture_output=True,
                            text=True, check=True)
    out = result.stdout.split("\n")[:len(names)]
    return [text if text != name else "" for name, text in zip(names, out)]


# --------------------------------------------------------------------------
# Demangled signatures

def _closing_group(text: str) -> tuple[int, int] | None:
    if not text.endswith(")"):
        return None
    depth = 0
    for i in range(len(text) - 1, -1, -1):
        if text[i] == ")":
            depth += 1
        elif text[i] == "(":
            depth -= 1
            if not depth:
                return i, len(text) - 1
    return None


def split_top(text: str, separator: str = ",") -> list[str]:
    parts, depth, start = [], 0, 0
    for i, char in enumerate(text):
        if char in "<(":
            depth += 1
        elif char in ">)":
            depth -= 1
        elif char == separator and not depth:
            parts.append(text[start:i].strip())
            start = i + 1
    tail = text[start:].strip()
    if tail or parts:
        parts.append(tail)
    return parts


@dataclass
class Signature:
    qualified: str
    params: list[str]
    const: bool = False
    template_return: str = ""   # only a template function's mangling has one


def signature(demangled: str) -> Signature | None:
    text = demangled.strip()
    const = False
    for suffix in (" const", " volatile"):
        if text.endswith(suffix):
            const = const or suffix == " const"
            text = text[:-len(suffix)]
    group = _closing_group(text)
    if group is None:
        return None
    open_, close = group
    head = text[:open_].strip()
    params = split_top(text[open_ + 1:close])
    if params == ["void"]:
        params = []
    ret = ""
    # A template function's demangling starts with its return type.
    depth, cut = 0, -1
    for i, char in enumerate(head):
        if char == "<":
            depth += 1
        elif char == ">":
            depth -= 1
        elif char == " " and not depth and "operator" not in head[:i]:
            cut = i
    if cut >= 0:
        ret, head = head[:cut].strip(), head[cut + 1:].strip()
    return Signature(head, params, const, ret)


def outer_scope(qualified: str) -> str:
    depth = 0
    for i, char in enumerate(qualified):
        if char == "<":
            depth += 1
        elif char == ">":
            depth -= 1
        elif not depth and qualified[i:i + 2] == "::":
            return qualified[:i]
    return qualified


def origin_of(qualified: str, mangled: str) -> str:
    head = outer_scope(qualified.removeprefix("vtable for ").removeprefix(
        "typeinfo for ").removeprefix("typeinfo name for ").removeprefix(
        "guard variable for ").removeprefix("VTT for ").removeprefix(
        "non-virtual thunk to ").removeprefix(
        "virtual thunk to "))
    head = head.split("<", 1)[0]
    if RUNTIME.match(head) or RUNTIME.match(mangled) or head.startswith("_ZN") \
            or BUILTIN.match(head) or qualified.startswith("VTT for std"):
        return "runtime"
    if PORT.match(head) or PORT_MEMBER.search(qualified):
        return "port"
    return "game"


# --------------------------------------------------------------------------
# Inventory

@dataclass
class Row:
    origin: str
    kind: str          # function, data, vtable, typeinfo, typeinfo_name, guard, thunk
    bind: str
    address: int
    size: int
    qualified: str
    params: list[str] | None
    const: bool
    virtual: str       # "Class[slot]" of every vtable naming it
    mangled: str
    demangled: str

    def cells(self) -> list[str]:
        return [self.origin, self.kind, self.bind, f"{self.address:#x}", str(self.size),
                self.qualified, "" if self.params is None else "; ".join(self.params),
                "const" if self.const else "", self.virtual, self.mangled, self.demangled]


def _special(demangled: str) -> tuple[str, str] | None:
    for prefix, kind in (("vtable for ", "vtable"), ("typeinfo for ", "typeinfo"),
                         ("typeinfo name for ", "typeinfo_name"),
                         ("guard variable for ", "guard"), ("VTT for ", "vtt"),
                         ("non-virtual thunk to ", "thunk"),
                         ("virtual thunk to ", "thunk")):
        if demangled.startswith(prefix):
            return kind, demangled[len(prefix):]
    return None


class Library:
    """The parsed library: rows, vtables, type_info bases, address lookup."""

    def __init__(self, data: bytes):
        self.elf = parse_elf(data)
        defined = [s for s in self.elf.symbols if s.bind in ("GLOBAL", "WEAK")]
        for symbol, text in zip(defined, demangle([s.name for s in defined])):
            symbol.demangled = text
        self.defined = defined
        self.by_name = {s.name: s for s in defined}
        functions = sorted((s for s in defined if s.kind == "FUNC"), key=lambda s: (s.address, s.name))
        self._starts = [s.address for s in functions]
        self._functions = functions
        self.vtables = self._vtables()
        self.bases = self._bases()
        virtual: dict[str, list[str]] = {}
        for cls, slots in self.vtables.items():
            for i, name in enumerate(slots):
                if name:
                    virtual.setdefault(name, []).append(f"{cls}[{i}]")
        self.rows = [self._row(s, virtual) for s in defined]

    def function_at(self, address: int) -> Symbol | None:
        i = bisect_right(self._starts, address) - 1
        if i >= 0:
            symbol = self._functions[i]
            if symbol.address <= address < symbol.address + max(symbol.size, 1):
                return symbol
        return None

    def _pointer(self, address: int) -> str:
        """The symbol a data word points to: its relocation, else its value."""
        reloc = self.elf.relocs.get(address)
        if reloc and reloc[1]:
            return reloc[1]
        value = self.elf.word(address)
        if not value:
            return ""
        symbol = self.function_at(value & ~1)
        if symbol is not None and symbol.address == value & ~1:
            return symbol.name
        for s in self.defined:
            if s.kind == "OBJECT" and s.value == value:
                return s.name
        return ""

    def _vtables(self) -> dict[str, list[str]]:
        out = {}
        for s in self.defined:
            if s.kind != "OBJECT" or not s.name.startswith("_ZTV") or not s.demangled:
                continue
            cls = s.demangled.removeprefix("vtable for ")
            words = [self._pointer(s.value + 4 * i) for i in range(s.size // 4)]
            # [offset-to-top, type_info, slots...]; a secondary group starts
            # again with an offset word and the same type_info.
            slots, i = [], 2
            while i < len(words):
                if words[i].startswith("_ZTI"):
                    slots.append("")          # the secondary group's offset word
                    i += 1
                    continue
                slots.append(words[i])
                i += 1
            while slots and slots[-1] == "":
                slots.pop()
            out[cls] = slots
        return out

    def _bases(self) -> dict[str, list[str]]:
        out = {}
        for s in self.defined:
            if s.kind != "OBJECT" or not s.name.startswith("_ZTI") or not s.demangled:
                continue
            cls = s.demangled.removeprefix("typeinfo for ")
            kind = self._pointer(s.value)
            if not kind:
                # A RELATIVE word into the library's own (local) copy of the
                # type_info class's vtable: the layout's size decides.
                kind = {8: "class_type_info", 12: "si_class_type_info"}.get(
                    s.size, "vmi_class_type_info")
            if "si_class_type_info" in kind:
                base = self._pointer(s.value + 8)
                out[cls] = [base]
            elif "vmi_class_type_info" in kind:
                count = self.elf.word(s.value + 12) or 0
                if count > 16 or s.size != 16 + 8 * count:
                    continue                          # not a class's type_info
                out[cls] = [self._pointer(s.value + 16 + 8 * i) for i in range(count)]
            else:
                out[cls] = []
        names = {s.name: s.demangled.removeprefix("typeinfo for ") for s in self.defined
                 if s.name.startswith("_ZTI")}
        return {cls: [names.get(b, b) for b in bases] for cls, bases in out.items()}

    def _row(self, s: Symbol, virtual: dict[str, list[str]]) -> Row:
        text = s.demangled or s.name
        special = _special(text)
        if special:
            kind, qualified = special
            return Row(origin_of(qualified, s.name), kind, s.bind, s.address, s.size,
                       qualified, None, False, "", s.name, text)
        if s.kind == "FUNC":
            sig = signature(text) if s.demangled else None
            qualified = sig.qualified if sig else text
            origin = origin_of(qualified, s.name)
            if origin == "game" and PORT_MEMBER.search(text):
                origin = "port"
            return Row(origin, "function", s.bind, s.address, s.size,
                       qualified, sig.params if sig else None, bool(sig and sig.const),
                       ",".join(virtual.get(s.name, [])), s.name, text)
        return Row(origin_of(text, s.name), "data", s.bind, s.address, s.size, text,
                   None, False, "", s.name, text)

    # -- calls -------------------------------------------------------------

    def calls(self, symbol: Symbol) -> list[tuple[int, str]]:
        """(site, callee) for each Thumb BL/BLX and ARM BL in the body."""
        import capstone
        md = capstone.Cs(capstone.CS_ARCH_ARM,
                         capstone.CS_MODE_THUMB if symbol.value & 1 else capstone.CS_MODE_ARM)
        out = []
        for insn in md.disasm(self.elf.code(symbol.address, symbol.size), symbol.address):
            if insn.mnemonic not in ("bl", "blx") or not insn.op_str.startswith("#"):
                continue
            target = int(insn.op_str[1:], 0)
            name = self.elf.plt.get(target)
            if name is None:
                callee = self.function_at(target)
                name = callee.name if callee else f"{target:#x}"
            out.append((insn.address, name))
        return out

    def callers(self, names: set[str]) -> dict[str, list[str]]:
        """callee -> the functions whose bodies call it directly."""
        out: dict[str, list[str]] = {}
        for symbol in self._functions:
            if not symbol.size:
                continue
            for _site, callee in self.calls(symbol):
                if callee in names and symbol.name not in out.setdefault(callee, []):
                    out[callee].append(symbol.name)
        return out

    def data_uses(self, symbol: Symbol) -> list[str]:
        """The globals a function addresses. PIC Thumb code builds an address
        as `ldr rN, [pc, #lit]` then `add rN, pc`: the sum is the global itself
        or its GOT slot (whose relocation or value names it); or it adds the
        GOT base that way and loads `ldr rD, [rBase, rOff]` with the slot's
        offset from another literal."""
        out: list[str] = []
        for note in self._notes(symbol).values():
            if note and note not in out:
                out.append(note)
        return out

    def _notes(self, symbol: Symbol) -> dict[int, str]:
        import capstone
        md = capstone.Cs(capstone.CS_ARCH_ARM,
                         capstone.CS_MODE_THUMB if symbol.value & 1 else capstone.CS_MODE_ARM)
        literal: dict[str, int] = {}
        address: dict[str, int] = {}
        got = self.elf.sections.get(".got", (0, 0, 0))
        notes: dict[int, str] = {}

        def name_of(target: int) -> str:
            if got[0] <= target < got[0] + got[2]:
                return self._pointer(target)
            holder = self.data_at(target)
            return holder.name if holder else ""

        for insn in md.disasm(self.elf.code(symbol.address, symbol.size), symbol.address):
            ops = [o.strip() for o in insn.op_str.split(",")]
            if insn.mnemonic.startswith("ldr") and len(ops) == 3 and ops[1] == "[pc" \
                    and ops[2].startswith("#"):
                where = ((insn.address + 4) & ~3) + int(ops[2].rstrip("]")[1:], 0)
                value = self.elf.word(where)
                if value is not None:
                    literal[ops[0]] = value
                    address.pop(ops[0], None)
                continue
            if insn.mnemonic == "add" and len(ops) == 2 and ops[1] == "pc" \
                    and ops[0] in literal:
                target = (literal.pop(ops[0]) + insn.address + 4) & 0xffffffff
                address[ops[0]] = target
                notes[insn.address] = name_of(target)
                continue
            if insn.mnemonic.startswith("ldr") and len(ops) == 3 and ops[1].startswith("[") \
                    and not ops[2].startswith("#"):
                base, index = ops[1][1:], ops[2].rstrip("]")
                for a, b in ((base, index), (index, base)):
                    if a in address and b in literal:
                        target = (address[a] + literal[b]) & 0xffffffff
                        notes[insn.address] = name_of(target)
                        break
            if ops and ops[0] in literal and not insn.mnemonic.startswith(("cmp", "str", "tst")):
                literal.pop(ops[0], None)
        return notes

    def disasm(self, symbol: Symbol) -> list[str]:
        """The body's instructions, calls and PC-relative globals named."""
        import capstone
        md = capstone.Cs(capstone.CS_ARCH_ARM,
                         capstone.CS_MODE_THUMB if symbol.value & 1 else capstone.CS_MODE_ARM)
        pending: dict[str, int] = {}
        notes = self._notes(symbol)
        out = []
        for insn in md.disasm(self.elf.code(symbol.address, symbol.size), symbol.address):
            note = ""
            ops = [o.strip() for o in insn.op_str.split(",")]
            if insn.mnemonic in ("bl", "blx") and insn.op_str.startswith("#"):
                target = int(insn.op_str[1:], 0)
                name = self.elf.plt.get(target)
                callee = self.function_at(target) if name is None else None
                note = self.pretty(name or (callee.name if callee else ""))
            elif insn.mnemonic.startswith("ldr") and len(ops) == 3 and ops[1] == "[pc" \
                    and ops[2].startswith("#"):
                where = ((insn.address + 4) & ~3) + int(ops[2].rstrip("]")[1:], 0)
                value = self.elf.word(where)
                if value is not None:
                    pending[ops[0]] = value
                    note = f"={value:#x}"
            elif insn.address in notes:
                note = self.pretty(notes[insn.address]) or "?"
            out.append(f"+{insn.address - symbol.address:#06x}  {insn.mnemonic:<8} "
                       f"{insn.op_str}" + (f"  ; {note}" if note else ""))
        return out

    def data_at(self, address: int) -> Symbol | None:
        for s in self.defined:
            if s.kind == "OBJECT" and s.value <= address < s.value + max(s.size, 1):
                return s
        return None

    def data_refs(self, name: str) -> list[str]:
        """The functions that address the global `name` (see data_uses)."""
        return [s.name for s in self._functions if s.size and name in self.data_uses(s)]

    def pretty(self, name: str) -> str:
        symbol = self.by_name.get(name)
        return symbol.demangled or name if symbol else name


_LIBRARY: Library | None = None


def library(root: Path | None = None) -> Library:
    global _LIBRARY
    if _LIBRARY is None:
        _LIBRARY = Library(read_library(root))
    return _LIBRARY


def table_path(root: Path | None = None) -> Path:
    """build/hd-android/symbols.tsv, written on first use."""
    root = Path(root or ROOT)
    path = root / "build/hd-android/symbols.tsv"
    if not path.is_file():
        write(library(root), path.parent)
    return path


def rows(root: Path | None = None) -> list[dict[str, str]]:
    with table_path(root).open(newline="") as stream:
        return list(csv.DictReader(stream, delimiter="\t"))


def write(lib: Library, out: Path) -> None:
    out.mkdir(parents=True, exist_ok=True)
    with (out / "symbols.tsv").open("w", newline="") as stream:
        writer = csv.writer(stream, delimiter="\t", lineterminator="\n")
        writer.writerow(COLUMNS)
        for row in sorted(lib.rows, key=lambda r: (r.origin, r.kind, r.qualified)):
            writer.writerow(row.cells())
    with (out / "classes.tsv").open("w", newline="") as stream:
        writer = csv.writer(stream, delimiter="\t", lineterminator="\n")
        writer.writerow(["origin", "class", "bases", "slots"])
        for cls in sorted(set(lib.bases) | set(lib.vtables)):
            slots = [lib.pretty(n) if n else "-" for n in lib.vtables.get(cls, [])]
            writer.writerow([origin_of(cls, ""), cls, "; ".join(lib.bases.get(cls, [])),
                             " | ".join(slots)])


def summary(lib: Library) -> str:
    from collections import Counter
    counts = Counter((r.origin, r.kind, r.bind) for r in lib.rows)
    lines = ["| origin | kind | bind | symbols |", "|---|---|---|---:|"]
    for key, count in sorted(counts.items()):
        lines.append(f"| {key[0]} | {key[1]} | {key[2]} | {count} |")
    return "\n".join(lines)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(prog="homm3 hd", description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = parser.add_subparsers(dest="command", required=True)
    p = sub.add_parser("symbols", help="write symbols.tsv and classes.tsv")
    p.add_argument("--out", type=Path, default=OUT)
    p = sub.add_parser("show", help="rows whose qualified name matches a regex")
    p.add_argument("pattern")
    p.add_argument("--origin", choices=("game", "port", "runtime"))
    p = sub.add_parser("calls", help="a function's direct calls")
    p.add_argument("name", help="mangled or demangled (qualified) name")
    p = sub.add_parser("disasm", help="a function's Thumb disassembly, calls and globals named")
    p.add_argument("name", help="mangled or demangled (qualified) name")
    p = sub.add_parser("callers", help="the functions that call a function directly")
    p.add_argument("name", help="mangled or demangled (qualified) name")
    p = sub.add_parser("refs", help="the functions that address a global")
    p.add_argument("name", help="the global's (mangled) symbol name")
    p = sub.add_parser("class", help="a class's bases and virtual slots")
    p.add_argument("name")
    args = parser.parse_args(argv)
    lib = library()
    if args.command == "symbols":
        write(lib, args.out)
        print(summary(lib))
        print(f"[hd] wrote {args.out / 'symbols.tsv'} and classes.tsv")
        return 0
    if args.command == "show":
        pattern = re.compile(args.pattern)
        for row in lib.rows:
            if (not args.origin or row.origin == args.origin) and pattern.search(row.qualified):
                print("\t".join([row.origin, row.kind, row.bind, f"{row.address:#x}",
                                 str(row.size), row.demangled, row.virtual]))
        return 0
    if args.command in ("calls", "callers", "disasm"):
        matches = [s for s in lib.defined if s.kind == "FUNC" and (
            s.name == args.name or s.demangled == args.name or
            (signature(s.demangled) and signature(s.demangled).qualified == args.name))]
        if not matches:
            print(f"[hd] no function {args.name}", file=sys.stderr)
            return 1
        if args.command == "disasm":
            for symbol in matches:
                print(f"{symbol.demangled or symbol.name}  @{symbol.address:#x} size {symbol.size}")
                for line in lib.disasm(symbol):
                    print("  " + line)
            return 0
        if args.command == "callers":
            found = lib.callers({s.name for s in matches})
            for symbol in matches:
                print(f"{symbol.demangled or symbol.name}  @{symbol.address:#x}")
                for caller in found.get(symbol.name, []):
                    print(f"  {lib.pretty(caller)}")
            return 0
        for symbol in matches:
            print(f"{symbol.demangled or symbol.name}  @{symbol.address:#x} size {symbol.size}"
                  f" {symbol.bind}")
            for site, callee in lib.calls(symbol):
                print(f"  +{site - symbol.address:#06x}  {lib.pretty(callee)}")
        return 0
    if args.command == "refs":
        for caller in lib.data_refs(args.name):
            print(lib.pretty(caller))
        return 0
    if args.command == "class":
        print(f"bases: {', '.join(lib.bases.get(args.name, [])) or '-'}")
        for i, name in enumerate(lib.vtables.get(args.name, [])):
            print(f"  [{i}] {lib.pretty(name) if name else '-'}")
        return 0
    return 1


if __name__ == "__main__":
    sys.exit(main())

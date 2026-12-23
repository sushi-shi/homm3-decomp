#!/usr/bin/env python3
"""gog_patch - make the changes GOG's HEROES3.EXE has over a built one.

    python3 tools/gog_patch.py HEROES3.EXE
    python3 tools/gog_patch.py HEROES3.EXE --out HEROES3-GOG.EXE [--compare GOG.EXE]

The original game looks for its CD when it starts. GOG removed that check
from the finished executable. Given one file, the tool makes the same
change in it: SetupCDDrive returns CD_ROM_NOT_REQUIRED (7) at once. It
finds the function by its first instructions, so it also works after you
have changed other code.

With --out it makes every change listed in cmake/gog-edits.tsv: 461 bytes,
most of them in the headers and the import table. They fit only the
original link (`nix run .#exact`), and the result is GOG's file byte for
byte. --compare checks that against your own copy.

Standard library only.
"""
from __future__ import annotations

import argparse
import struct
import sys
from dataclasses import dataclass, field
from pathlib import Path

EDITS = Path(__file__).resolve().parents[1] / "cmake/gog-edits.tsv"


@dataclass
class Edits:
    spans: list[tuple[int, bytes, bytes]] = field(default_factory=list)  # offset, retail, link
    dll_names: dict[str, str] = field(default_factory=dict)              # link (lower) -> retail
    link_names: dict[str, str] = field(default_factory=dict)             # retail -> link
    zero_hints: set[str] = field(default_factory=set)                    # dll (lower)
    timestamp: int | None = None
    orphans: list[tuple[int, str]] = field(default_factory=list)


def parse_edits(text: str) -> Edits:
    """The table of edits: `#` comments, a header row, tab-separated rows."""
    lines = [line for line in text.splitlines() if line.strip() and not line.startswith("#")]
    header = lines[0].split("\t") if lines else []
    rows = [dict(zip(header, line.split("\t"))) for line in lines[1:]]
    edits = Edits()
    for row in rows:
        kind = row["kind"]
        if kind == "bytes":
            retail, link = bytes.fromhex(row["retail"]), bytes.fromhex(row["link"])
            size = int(row["size"])
            if not len(retail) == len(link) == size:
                raise ValueError(f"post-link edit {row['offset']}: size {size} disagrees "
                                 "with its byte strings")
            edits.spans.append((int(row["offset"], 16), retail, link))
        elif kind == "import-dll-name":
            edits.dll_names[row["link"].lower()] = row["retail"]
            edits.link_names[row["retail"]] = row["link"]
        elif kind == "import-hints":
            edits.zero_hints.add(row["offset"].lower())
        elif kind == "import-timestamp":
            edits.timestamp = int(row["retail"], 16)
        elif kind == "import-orphan":
            edits.orphans.append((int(row["offset"], 16), row["retail"]))
        else:
            raise ValueError(f"unknown post-link edit kind {kind!r}")
    return edits


# ------------------------------------------------------------------ PE ---

def _sections(data: bytes) -> list[tuple[int, int, int, int]]:
    """[(rva, vsize, raw, rawsize)] of a PE32 image."""
    pe = struct.unpack_from("<I", data, 0x3C)[0]
    count = struct.unpack_from("<H", data, pe + 6)[0]
    optional = struct.unpack_from("<H", data, pe + 20)[0]
    rows = []
    for i in range(count):
        at = pe + 24 + optional + 40 * i
        vsize, rva, rawsize, raw = struct.unpack_from("<IIII", data, at + 8)
        rows.append((rva, vsize, raw, rawsize))
    return rows


def _offset(data: bytes, rva: int) -> int | None:
    sections = _sections(data)
    for start, vsize, raw, rawsize in sections:
        if start <= rva < start + max(vsize, rawsize):
            return raw + rva - start if rva - start < rawsize else None
    first = min((raw for _s, _v, raw, size in sections if size), default=len(data))
    return rva if rva < first else None


def _rva_of(data: bytes, offset: int) -> int | None:
    for start, _vsize, raw, rawsize in _sections(data):
        if raw <= offset < raw + rawsize:
            return start + offset - raw
    first = min((raw for _s, _v, raw, size in _sections(data) if size), default=len(data))
    return offset if offset < first else None


def _cstring(data: bytes, at: int) -> bytes:
    return data[at:data.index(b"\0", at)]


def _descriptors(data: bytes):
    """Yield (file offset of the descriptor, dll name, name offset) per import."""
    pe = struct.unpack_from("<I", data, 0x3C)[0]
    rva, _size = struct.unpack_from("<II", data, pe + 24 + 96 + 8)
    at = _offset(data, rva) if rva else None
    while at is not None:
        lookup, _stamp, _chain, name, thunks = struct.unpack_from("<5I", data, at)
        if not (lookup or name or thunks):
            return
        name_at = _offset(data, name)
        yield at, _cstring(data, name_at).decode("latin-1"), name_at
        at += 20


# ------------------------------------------------------ every GOG edit ---

def apply(linked: bytes, edits: Edits) -> tuple[bytes, list[str]]:
    """(LINK's image with the post-link edits made, findings). The inverse
    of `link_view` plus the import rules it compares semantically: each
    `bytes` row must hold its `link` bytes and receives `retail`; a DLL name
    is respelled in place, the hints of a zero-hint DLL are zeroed, every
    descriptor gets the stated TimeDateStamp, and an orphan name is written
    where LINK left zeros. A row that does not find LINK's bytes is reported
    and left alone."""
    out = bytearray(linked)
    findings = []
    for offset, was, link in edits.spans:
        held = linked[offset:offset + len(link)]
        if held == was:
            continue                                    # already the shipped bytes
        if held != link:
            findings.append(f"post-link edit {offset:#x}: image holds {held.hex()}, "
                            f"not LINK's {link.hex()}")
            continue
        out[offset:offset + len(was)] = was
    rules = bool(edits.dll_names or edits.zero_hints or edits.timestamp is not None)
    for at, dll, name_at in list(_descriptors(linked)) if rules else []:
        spelled = edits.dll_names.get(dll.lower())
        if spelled is not None:
            if len(spelled) != len(dll):
                findings.append(f"post-link DLL name {dll}: {spelled} differs in length")
            else:
                out[name_at:name_at + len(dll)] = spelled.encode("latin-1")
        if edits.timestamp is not None:
            struct.pack_into("<I", out, at + 4, edits.timestamp)
        if dll.lower() in edits.zero_hints or (spelled or "").lower() in edits.zero_hints:
            lookup, _s, _c, _n, thunks = struct.unpack_from("<5I", linked, at)
            entry = _offset(linked, lookup or thunks)
            while entry is not None:
                value = struct.unpack_from("<I", linked, entry)[0]
                if not value:
                    break
                if not value & 0x80000000:
                    hint = _offset(linked, value)
                    if hint is not None:
                        out[hint:hint + 2] = b"\0\0"
                entry += 4
    for rva, name in edits.orphans:
        text = name.encode() + b"\0"
        at = _offset(linked, rva)
        if at is None:
            findings.append(f"post-link orphan {rva:#x}: outside the image")
        elif linked[at:at + len(text)] not in (bytes(len(text)), text):
            findings.append(f"post-link orphan {rva:#x}: image holds "
                            f"{linked[at:at + len(text)].hex()}, not zeros")
        else:
            out[at:at + len(text)] = text
    return bytes(out), findings


def first_differences(a: bytes, b: bytes, limit: int = 4) -> list[str]:
    """Up to `limit` runs where two images differ, each named by section
    (`.text+0x10c1c0`) or `header`, plus a size note."""
    sections = []
    try:
        pe = struct.unpack_from("<I", a, 0x3C)[0]
        count = struct.unpack_from("<H", a, pe + 6)[0]
        optional = struct.unpack_from("<H", a, pe + 20)[0]
        for i in range(count):
            at = pe + 24 + optional + 40 * i
            name = a[at:at + 8].rstrip(b"\0").decode("latin-1")
            _vsize, _rva, rawsize, raw = struct.unpack_from("<IIII", a, at + 8)
            sections.append((name, raw, rawsize))
    except struct.error:
        pass

    def where(offset: int) -> str:
        for name, raw, rawsize in sections:
            if raw <= offset < raw + rawsize:
                return f"{name}+{offset - raw:#x}"
        return f"header+{offset:#x}"

    runs, i, n = [], 0, min(len(a), len(b))
    while i < n and len(runs) < limit:
        if a[i] != b[i]:
            j = i
            while j < n and a[j] != b[j]:
                j += 1
            runs.append(f"{where(i)} ({j - i} B)")
            i = j
        else:
            i += 1
    if len(a) != len(b):
        runs.append(f"size {len(a):#x} vs {len(b):#x}")
    return runs


# -------------------------------------------------------- the CD check ---

#: SetupCDDrive as VC6 compiles it: push ebp; mov ebp, esp; sub esp, 0x23c;
#: push ebx; push esi; push edi; mov edi, <the name of the file it opens>.
DISC_CHECK = bytes.fromhex("558bec81ec3c020000535657bf")
DISC_CHECK_FILE = b"DATA\\H3BITMAP.LOD\0"
#: mov eax, 7 (CD_ROM_NOT_REQUIRED); ret
NO_DISC = bytes.fromhex("b807000000c3")


def _find_disc_check(data: bytes, start: bytes) -> list[int]:
    """The file offsets of functions that begin with `start`, continue as
    SetupCDDrive does and load the name of DISC_CHECK_FILE."""
    pe = struct.unpack_from("<I", data, 0x3C)[0]
    base = struct.unpack_from("<I", data, pe + 24 + 28)[0]
    rest = DISC_CHECK[len(start):]
    found, at = [], data.find(start + rest)
    while at >= 0:
        operand = at + len(DISC_CHECK)
        name = _offset(data, struct.unpack_from("<I", data, operand)[0] - base)
        if name is not None and data.startswith(DISC_CHECK_FILE, name):
            found.append(at)
        at = data.find(start + rest, at + 1)
    return found


def remove_disc_check(data: bytes) -> bytes:
    """The game without its CD check; unchanged when that is already gone.
    ValueError when SetupCDDrive is not there as VC6 compiles it."""
    found = _find_disc_check(data, DISC_CHECK[:len(NO_DISC)])
    if len(found) == 1:
        at = found[0]
        return data[:at] + NO_DISC + data[at + len(NO_DISC):]
    if not found and len(_find_disc_check(data, NO_DISC)) == 1:
        return data
    raise ValueError("SetupCDDrive no longer starts like the original")


# ------------------------------------------------------- command line ---

def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("exe", type=Path, help="the built HEROES3.EXE")
    parser.add_argument("--out", type=Path, help="write GOG's file here (needs the original link)")
    parser.add_argument("--compare", type=Path, metavar="GOG.EXE",
                        help="with --out: check the result against this file")
    args = parser.parse_args(argv)
    if args.compare and not args.out:
        parser.error("--compare needs --out")
    built = args.exe.read_bytes()
    if not args.out:
        try:
            patched = remove_disc_check(built)
        except ValueError as error:
            # Only a change to that function gets here, so the build goes on.
            print(f"gog_patch: left the CD check in {args.exe}: {error}", file=sys.stderr)
            return 0
        if patched != built:
            args.exe.write_bytes(patched)
        return 0
    patched, findings = apply(built, parse_edits(EDITS.read_text()))
    if findings:
        print(f"gog_patch: {args.exe} is not the original link: {findings[0]}", file=sys.stderr)
        return 1
    args.out.write_bytes(patched)
    if args.compare and patched != args.compare.read_bytes():
        print(f"gog_patch: {args.out} differs from {args.compare}: "
              + "; ".join(first_differences(patched, args.compare.read_bytes())), file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

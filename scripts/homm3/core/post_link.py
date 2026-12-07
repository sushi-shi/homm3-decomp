"""homm3.core.post_link - the edits made to a retail image after LINK wrote it.

config/retail/post-link-edits.tsv states every byte of the pinned GOG
HEROES3.EXE that no LINK run produces (header fields, the SafeDisc marker,
the three no-CD code edits, bytes beyond .text's end, import-table spelling,
hints, timestamps and an orphan name), each with the byte LINK wrote. Three
views of the image follow from it:

  shipped     the pinned exe as is: census, byte accounting, data coverage
              and placements describe these bytes.
  link_view   every `bytes` row and the orphan reverted to LINK's bytes:
              the target of `homm3 verify link-diff` (homm3.verify.link_diff),
              which compares the import rules semantically.
  linked_view link_view with the import rules reverted as well (the DLL
              name as the import library spells it, zero descriptor
              timestamps, each zeroed hint as the pinned import library
              gives it): every byte as LINK wrote it. The target of the
              file comparison (`homm3 verify exe-diff`, the README's
              per-segment figures).
  code view   only the `bytes` rows inside a reviewed function extent
              (config/retail/functions.tsv) reverted: the image the delinker
              carves function targets from and sema reads its .text from
              (`link_exe`), so the three no-CD functions are scored against
              the bodies LINK wrote.

`apply` goes the other way: it turns LINK's output into the shipped image
(`homm3 link --post-link`), the end-to-end check the reconstruction aims at.

An image without the table has no post-link edits: every view is the pinned
exe.
"""
from __future__ import annotations

import struct
from dataclasses import dataclass, field
from pathlib import Path

from homm3.core import common
from homm3.core.images import path as _image_path

EDITS = common.HOMM3_DIR / _image_path("config/retail/post-link-edits.tsv")


@dataclass
class Edits:
    spans: list[tuple[int, bytes, bytes]] = field(default_factory=list)  # offset, retail, link
    dll_names: dict[str, str] = field(default_factory=dict)              # link (lower) -> retail
    link_names: dict[str, str] = field(default_factory=dict)             # retail -> link
    zero_hints: set[str] = field(default_factory=set)                    # dll (lower)
    timestamp: int | None = None
    orphans: list[tuple[int, str]] = field(default_factory=list)


def read_edits(path: Path = EDITS) -> Edits:
    from homm3.core.tsv import read as read_tsv
    edits = Edits()
    if not path.is_file():
        return edits                     # an image whose retail LINK wrote as is
    for row in read_tsv(path)[2]:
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


# --------------------------------------------------------------- views ---

def link_view(retail: bytes, edits: Edits) -> tuple[bytes, list[str]]:
    """(retail with every bytes-edit reverted to LINK's bytes, findings for
    rows that no longer describe retail)."""
    out = bytearray(retail)
    findings = []
    for offset, was, link in edits.spans:
        if retail[offset:offset + len(was)] != was:
            findings.append(f"post-link edit {offset:#x}: retail holds "
                            f"{retail[offset:offset + len(was)].hex()}, not {was.hex()}")
        out[offset:offset + len(link)] = link
    for rva, name in edits.orphans:
        text = name.encode() + b"\0"
        at = _offset(retail, rva)
        if at is None or retail[at:at + len(text)] != text:
            findings.append(f"post-link orphan {rva:#x}: retail does not spell {name}")
            continue
        out[at:at + len(text)] = bytes(len(text))
    return bytes(out), findings


def library_hints(dlls: set[str]) -> dict[tuple[str, str], int]:
    """{(dll, lower case; import name): hint} of the pinned import libraries
    of `dlls` (`<stem>.LIB` in the toolchain's lib/): the hints LINK writes."""
    from homm3.core.cc_wrap import find_ci, msvc_dir
    from homm3.verify.linker_structures import _import_members
    out: dict[tuple[str, str], int] = {}
    for dll in sorted(dlls):
        library = find_ci(msvc_dir() / "lib", f"{Path(dll).stem}.lib")
        if library is None:
            continue
        for (owner, name), (_dll, hint, _library) in _import_members(library).items():
            if owner == dll.lower() and hint is not None:
                out[(owner, name)] = hint
    return out


def linked_view(retail: bytes, edits: Edits,
                hints: dict[tuple[str, str], int] | None = None) -> tuple[bytes, list[str]]:
    """(retail as LINK wrote it, findings): `link_view` with the import
    rules reverted too. A respelled DLL name gets the import library's
    spelling, every descriptor a zero TimeDateStamp (after checking that
    retail holds the stated one), and each hint of a zero-hint DLL the
    value its pinned import library carries (`hints`, by default
    `library_hints`); a hint the library does not give is a finding and
    stays zero."""
    view, findings = link_view(retail, edits)
    if not (edits.link_names or edits.zero_hints or edits.timestamp is not None):
        return view, findings
    out = bytearray(view)
    zeroed = {dll for _at, dll, _name in _descriptors(retail)
              if dll.lower() in edits.zero_hints
              or edits.link_names.get(dll, dll).lower() in edits.zero_hints}
    if hints is None:
        hints = library_hints({edits.link_names.get(dll, dll) for dll in zeroed})
    for at, dll, name_at in _descriptors(retail):
        linked = edits.link_names.get(dll, dll)
        if linked != dll:
            if len(linked) != len(dll):
                findings.append(f"post-link DLL name {dll}: {linked} differs in length")
            else:
                out[name_at:name_at + len(dll)] = linked.encode("latin-1")
        lookup, stamp, _chain, _name, thunks = struct.unpack_from("<5I", retail, at)
        if edits.timestamp is not None:
            if stamp != edits.timestamp:
                findings.append(f"post-link timestamp of {dll}: retail holds {stamp:#x}")
            struct.pack_into("<I", out, at + 4, 0)
        if dll not in zeroed:
            continue
        entry = _offset(retail, lookup or thunks)
        while entry is not None:
            value = struct.unpack_from("<I", retail, entry)[0]
            if not value:
                break
            record = None if value & 0x80000000 else _offset(retail, value)
            if record is not None:
                name = _cstring(retail, record + 2).decode("latin-1")
                hint = hints.get((linked.lower(), name))
                if retail[record:record + 2] != b"\0\0":
                    findings.append(f"post-link hint of {dll}!{name}: retail holds "
                                    f"{struct.unpack_from('<H', retail, record)[0]}, not 0")
                elif hint is None:
                    findings.append(f"post-link hint of {dll}!{name}: no pinned "
                                    "import library gives it")
                else:
                    struct.pack_into("<H", out, record, hint)
            entry += 4
    return bytes(out), findings


def function_spans(retail: bytes, edits: Edits,
                   functions: list[dict]) -> list[tuple[int, bytes, bytes]]:
    """The `bytes` rows that lie inside one reviewed function extent
    (`functions`: [{rva, size}]); a row that straddles an extent's edge is
    an error, since it would cut a function's target in two views."""
    starts = sorted((f["rva"], f["rva"] + f["size"]) for f in functions)
    inside = []
    for offset, was, link in edits.spans:
        rva = _rva_of(retail, offset)
        if rva is None:
            continue
        end = rva + len(was)
        for start, stop in starts:
            if start < end and rva < stop:
                if not (start <= rva and end <= stop):
                    raise ValueError(f"post-link edit {offset:#x} straddles the "
                                     f"function extent {start:#x}..{stop:#x}")
                inside.append((offset, was, link))
                break
    return inside


def code_view(retail: bytes, edits: Edits, functions: list[dict]) -> bytes:
    """Retail with exactly the in-function `bytes` rows reverted to LINK's
    bytes: the image function targets are carved from."""
    out = bytearray(retail)
    for offset, was, link in function_spans(retail, edits, functions):
        if retail[offset:offset + len(was)] != was:
            raise ValueError(f"post-link edit {offset:#x}: retail holds "
                             f"{retail[offset:offset + len(was)].hex()}, not {was.hex()}")
        out[offset:offset + len(link)] = link
    return bytes(out)


def link_exe() -> Path:
    """The executable function targets and sema read: the pinned exe with
    its in-function post-link edits reverted (`code_view`), written beside
    the candidate as `<exe>.link<suffix>` and rewritten when its bytes
    differ. The pinned exe itself when the image has no such edit."""
    from homm3.retail_labels.censuses import functions
    pinned = common.resolve_exe()
    edits = read_edits()
    if not edits.spans:
        return pinned
    retail = pinned.read_bytes()
    view = code_view(retail, edits, functions())
    if view == retail:
        return pinned
    out = common.HOMM3_DIR / _image_path("build/exe") / f"{pinned.stem}.link{pinned.suffix}"
    if not out.is_file() or out.read_bytes() != view:
        out.parent.mkdir(parents=True, exist_ok=True)
        temporary = out.with_name(out.name + ".tmp")
        temporary.write_bytes(view)
        temporary.replace(out)
    return out


# ------------------------------------------------------- LINK -> shipped ---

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


def load_code_image():
    """(Image, info) like common.load_image, reading `link_exe`'s bytes:
    the function bodies LINK wrote (sema's target .text)."""
    from homm3.core.image import Image
    image, info = common.load_image()
    path = link_exe()
    if Path(path) != Path(info["path"]):
        image = Image(str(path))
    return image, info

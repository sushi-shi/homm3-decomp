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

homm3.core.gog_patch goes the other way: `apply` turns LINK's output into the
shipped image (`homm3 link --post-link`), the end-to-end check the
reconstruction aims at. The source tree carries that module as a tool.

An image without the table has no post-link edits: every view is the pinned
exe.
"""
from __future__ import annotations

import struct
from dataclasses import dataclass, field
from pathlib import Path

from homm3.core import common
from homm3.core.gog_patch import (Edits, _cstring, _descriptors, _offset, _rva_of,  # noqa: F401
                                  apply, first_differences, parse_edits)
from homm3.core.images import path as _image_path

EDITS = common.HOMM3_DIR / _image_path("config/retail/post-link-edits.tsv")


def read_edits(path: Path = EDITS) -> Edits:
    """The table's edits; none for an image whose retail LINK wrote as is."""
    return parse_edits(path.read_text()) if path.is_file() else Edits()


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





def load_code_image():
    """(Image, info) like common.load_image, reading `link_exe`'s bytes:
    the function bodies LINK wrote (sema's target .text)."""
    from homm3.core.image import Image
    image, info = common.load_image()
    path = link_exe()
    if Path(path) != Path(info["path"]):
        image = Image(str(path))
    return image, info

"""homm3.build.import_libraries - the vendor import libraries the toolchain lacks.

    python3 -m homm3.build.import_libraries [--out-dir build/exe/imports]

Retail imports mss32.dll, binkw32.dll, smackw32.dll and IFC20.dll, whose SDK
import libraries are not pinned. They are rebuilt from the retail import
table, which is ground truth for what the original libraries produced: each
hint/name string (`_AIL_startup@0`, `?Close@CImmProject@@QAEXXZ`) and each
hint. No SDK binary is copied; nothing here needs the vendor DLLs.

How (HoMM1's method, homm1.graph.implib): the vendor built each library
alongside its DLL, so the library is the `/IMPLIB` of a stub DLL whose
exports decorate to exactly the retail names. `LIB /DEF` cannot do it: for
`_AIL_startup@0` it either prefixes another underscore to the public symbol
or records an undecorating (NOPREFIX) import name. A `__declspec(dllexport)
__stdcall` function with the matching argument bytes exports
`_AIL_startup@0` under that public symbol with an as-is import name.
IFC20's exports are C++ members, which `LIB /DEF` records exactly (public
symbol and import name are the mangled name), so IFC20's library is the
`LIB /DEF` of its sorted export table.

Hints: a hint is the export's index in the DLL's sorted export-name table,
so the vendor's library carried the index each name had in the real DLL's
full export list, and retail's import table stores those values. The stub
reproduces them with filler exports that sort strictly between the real
names, one per unclaimed index; nothing references a filler, so none
reaches the image. Every produced library is re-read and its import names,
hints and DLL name are checked against retail.

The linker that wrote each library is a reviewed fact,
config/retail/import-libraries.tsv. Retail's mss32 and smackw32 libraries
were of the old long format, written by a tool that left no `@comp.id`;
`write_long_library` writes those (its hints are explicit, so it needs no
stub and no filler exports).
"""
from __future__ import annotations

import argparse
import re
import struct
import sys
from pathlib import Path

from homm3.core import common
from homm3.core.pe_layout import Layout

ROOT = common.HOMM3_DIR
FORMATS = ROOT / "config/retail/import-libraries.tsv"
VENDOR_DLLS = ('BINKW32.DLL', 'MSS32.DLL', 'SMACKW32.DLL', 'IFC20.dll')
#: `linker` value of config/retail/import-libraries.tsv for a library this
#: module writes itself in the long format without `@comp.id`.
LONG_FORMAT = "long-format"

#: `_name@n` = __stdcall with n argument bytes.
STDCALL = re.compile(r"^_(?P<name>[A-Za-z_][A-Za-z0-9_]*)@(?P<bytes>\d+)$")
#: Filler identifiers: valid in C and in a .def, sorting between real names.
_IDENT = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ_abcdefghijklmnopqrstuvwxyz"


def import_table(data: bytes) -> dict[str, list[tuple[str | int, int]]]:
    """{dll: [(hint/name string or ordinal, hint)]} in import-table order."""
    layout = Layout.parse(data)

    def offset(rva: int, size: int = 1) -> int:
        for section in layout.sections:
            if section.rva <= rva and rva + size <= section.rva + section.raw_size:
                return section.raw_offset + rva - section.rva
        raise ValueError(f'import RVA {rva:#x}+{size:#x} is not file backed')

    def string(rva: int) -> str:
        start = offset(rva)
        section = next(s for s in layout.sections if s.rva <= rva < s.rva + s.raw_size)
        end = data.find(b'\0', start, section.raw_offset + section.raw_size)
        if end < 0:
            raise ValueError('unterminated import name')
        return data[start:end].decode('ascii')

    pe, = struct.unpack_from('<I', data, 0x3c)
    directory, size = struct.unpack_from('<II', data, pe + 24 + 104)
    if not directory:
        return {}
    result: dict[str, list[tuple[str | int, int]]] = {}
    for displacement in range(0, size - 19, 20):
        original, timestamp, chain, name, iat = struct.unpack_from(
            '<5I', data, offset(directory + displacement, 20))
        if not any((original, timestamp, chain, name, iat)):
            return result
        names = result.setdefault(string(name), [])
        table = original or iat
        while True:
            thunk, = struct.unpack_from('<I', data, offset(table, 4))
            table += 4
            if not thunk:
                break
            if thunk & 0x80000000:
                names.append((thunk & 0xffff, -1))
            else:
                hint, = struct.unpack_from('<H', data, offset(thunk, 2))
                names.append((string(thunk + 2), hint))
    raise ValueError('unterminated import directory')


def named_imports(data: bytes) -> dict[str, list[str | int]]:
    return {dll: [name for name, _hint in rows] for dll, rows in import_table(data).items()}


def formats() -> dict[str, str]:
    """{dll lower: linker} from the reviewed table."""
    from homm3.core.tsv import read as read_tsv
    return {row["dll"].lower(): row["linker"] for row in read_tsv(FORMATS)[2]}


# --------------------------------------------------------------------- stub --

def _gap_base(a: str | None, b: str) -> str:
    """An identifier `base` with a < base + <digits> < b (bytewise)."""
    ident = sorted(_IDENT)
    if a is None:
        for j in range(len(b)):
            lower = [c for c in ident if c < b[j]]
            if lower:
                return b[:j] + lower[-1]
        raise ValueError(f"no filler name sorts below {b!r}")
    i = 0
    while i < len(a) and i < len(b) and a[i] == b[i]:
        i += 1
    if i >= len(b):
        raise ValueError(f"{a!r} does not sort below {b!r}")
    middle = [c for c in ident if (i >= len(a) or c > a[i]) and c < b[i]]
    if middle:
        base = a[:i] + middle[0]
    else:
        after = [c for c in ident if c > (a[i + 1] if i + 1 < len(a) else "")]
        base = a[:i + 1] + after[0]
    if not a < base < b:
        raise ValueError(f"cannot split {a!r} .. {b!r}")
    return base


def export_table(hints: dict[str, int], prefix: str = "") -> list[tuple[str, bool]]:
    """[(export name, filler)] in sorted order, padded so each real name sits
    at its retail hint. With a `prefix` every name carries (C++ names' `?`),
    fillers are built after it, so LIB keeps them undecorated and they sort
    among the real names."""
    real = sorted(hints)
    values = [hints[name] for name in real]
    if values != sorted(values) or len(set(values)) != len(values):
        raise ValueError("retail hints are not ascending in sorted-name order")
    table: list[tuple[str, bool]] = []
    previous, position = None, 0
    for name, hint in zip(real, values):
        missing = hint - position
        if missing:
            cut = len(prefix)
            base = prefix + _gap_base(previous and previous[cut:], name[cut:])
            width = len(str(missing - 1))
            table += [(f"{base}{i:0{width}d}", True) for i in range(missing)]
            position += missing
        table.append((name, False))
        previous = name
        position += 1
    flat = [name for name, _filler in table]
    if any(x >= y for x, y in zip(flat, flat[1:])):
        raise ValueError("export table is not strictly sorted")
    return table


def stub_sources(dll: str, hints: dict[str, int], data_exports: set[str]) -> tuple[str, list[str]]:
    """(C stub source, .def EXPORTS entries) for a DLL exporting `hints`."""
    lines = [f"/* GENERATED by homm3.build.import_libraries: stub exports of {dll}. */"]
    entries = []
    for index, (name, filler) in enumerate(export_table(hints)):
        match = STDCALL.match(name)
        if filler:
            body = f"stub_filler_{index}"
            lines.append(f"void {body}(void) {{}}")
            entries.append(f"{name}={body}")
        elif match:
            count, rest = divmod(int(match["bytes"]), 4)
            if rest:
                raise ValueError(f"{dll}: {name} has a non-dword argument size")
            arguments = ", ".join(f"int a{i}" for i in range(count)) or "void"
            lines.append(f"__declspec(dllexport) void __stdcall "
                         f"{match['name']}({arguments}) {{}}")
        elif name.startswith("?"):
            body = f"stub_export_{index}"
            if name in data_exports:
                lines.append(f"int {body} = 0;")
                entries.append(f"{name}={body} DATA")
            else:
                lines.append(f"void {body}(void) {{}}")
                entries.append(f"{name}={body}")
        else:
            raise ValueError(f"{dll}: cannot export {name!r}")
    return "\n".join(lines) + "\n", entries


# ------------------------------------------------------------------- verify --

def long_hint_name(body: bytes) -> tuple[int, str] | None:
    """(hint, import name) of a long-format import member, from its
    `.idata$6` section; None for any other member."""
    from homm3.compare.canonicalize import CoffObject
    if len(body) < 20 or struct.unpack_from("<H", body)[0] != 0x14C:
        return None
    try:
        obj = CoffObject(body)
    except (ValueError, struct.error):
        return None
    for section in obj.sections:
        if section.name == ".idata$6" and section.raw_size > 2:
            data = body[section.raw_offset:section.raw_offset + section.raw_size]
            hint, = struct.unpack_from("<H", data)
            return hint, data[2:].split(b"\0", 1)[0].decode("latin-1")
    return None


def verify_library(library: Path, dll: str, hints: dict[str, int]) -> None:
    """Fail unless every retail import is a member of `dll` whose import
    name is the retail string and whose hint is retail's."""
    from homm3.verify.library_code import archive_members
    got = {}
    for member, body in archive_members(library):
        if body[:4] != b"\0\0\xff\xff":
            # an old long-format member (LINK 5): its .idata$6 holds the hint
            # and the import name, and the member is named for its DLL
            hint_name = long_hint_name(body)
            if hint_name is not None and member.lower() == dll.lower():
                hint, name = hint_name
                if name in hints:
                    got[name] = hint
            continue
        _version, _machine, _stamp, _size, hint, flags = struct.unpack_from("<HHHHIIHH", body)[2:]
        symbol, owner = body[20:].split(b"\0")[:2]
        kind = (flags >> 2) & 7
        name = symbol.decode("latin-1")
        if kind == 2:
            name = name[1:] if name[:1] in ("_", "@", "?") else name
        elif kind == 3:
            name = name.lstrip("_@?").split("@", 1)[0]
        if owner.decode("latin-1") != dll:
            raise ValueError(f"{library.name}: member names {owner!r}, not {dll}")
        if name in hints:
            got[name] = hint
    bad = {n: (hints[n], got.get(n)) for n in hints if got.get(n) != hints[n]}
    if bad:
        raise ValueError(f"{library.name}: import names or hints differ from retail: "
                         + ", ".join(f"{n} {w}/{g}" for n, (w, g) in list(bad.items())[:8]))


# -------------------------------------------------------------- long format --
#
# An import library of the old long format, as linkers before Visual C++ 5.0
# SP3 wrote it: every import is a COFF object of its own, and no member
# carries `@comp.id`. Retail's Rich header counts 69 objects without one: 21
# Victor members, cguid and dxguid, and mss32's and smackw32's libraries in
# this format (31 + 11 imports, a descriptor and a null thunk each). The
# member layout is LINK 5.10's (/IMPLIB, /DEF), the earliest writer at hand,
# less its `@comp.id`.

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
    members = long_members(dll, hints)
    if len(f"{dll}/") > 16:
        raise ValueError(f"{dll}: member name needs a long-names member")
    symbols = [(name, index) for index, (_body, names) in enumerate(members) for name in names]
    names_blob = b"".join(name.encode("latin-1") + b"\0" for name, _index in symbols)
    first_size = 4 + 4 * len(symbols) + len(names_blob)
    ordered = sorted(symbols, key=lambda item: item[0].encode("latin-1"))
    sorted_blob = b"".join(name.encode("latin-1") + b"\0" for name, _index in ordered)
    second_size = 4 + 4 * len(members) + 4 + 2 * len(symbols) + len(sorted_blob)
    pad = lambda size: size + (size & 1)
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


# -------------------------------------------------------------------- build --

def _linker(name: str) -> Path:
    from homm3.core.cc_wrap import compiler_dir, find_ci, msvc_dir
    root = msvc_dir() if name == "msvc6.0" else compiler_dir(name)
    path = find_ci(root / "bin", "link.exe")
    if path is None:
        raise ValueError(f"no LINK.EXE for {name}")
    return path


def synthesize(dll: str, hints: dict[str, int], data_exports: set[str],
               linker: str, directory: Path) -> Path:
    from homm3.build.link import run_wine
    from homm3.core.cc_wrap import find_ci, msvc_dir, winepath_w
    stem = Path(dll).stem.lower()
    if linker == LONG_FORMAT:
        library = directory / f"{stem}.lib"
        staged = directory / f"{stem}.lib.tmp"
        write_long_library(staged, dll, hints)
        verify_library(staged, dll, hints)
        staged.replace(library)
        return library
    work = directory / f"{stem}-stub"
    work.mkdir(parents=True, exist_ok=True)
    library = directory / f"{stem}.lib"
    staged = work / f"{stem}.lib"
    staged.unlink(missing_ok=True)
    definition = work / "stub.def"
    if all(name.startswith("?") for name in hints):
        # Decorated C++ names: LIB /DEF keeps them as they are.
        definition.write_text(f"LIBRARY {Path(dll).stem}\nEXPORTS\n" + "".join(
            f"    {name}{' DATA' if name in data_exports else ''}\n"
            for name, _filler in export_table(hints, prefix="?")))
        output, code = run_wine(["wine", str(_linker(linker)), "-lib", "/NOLOGO",
                                 "/MACHINE:IX86", f"/DEF:{winepath_w(definition)}",
                                 f"/NAME:{dll}", f"/OUT:{winepath_w(staged)}"], work)
    else:
        source, entries = stub_sources(dll, hints, data_exports)
        (work / "stub.c").write_text(source)
        definition.write_text(f"LIBRARY {Path(dll).stem}\nEXPORTS\n"
                              + "".join(f"    {e}\n" for e in entries))
        cl = find_ci(msvc_dir() / "bin", "cl.exe")
        (work / "stub.obj").unlink(missing_ok=True)
        output, code = run_wine(["wine", str(cl), "/nologo", "/c", "/Fostub.obj", "stub.c"], work)
        if code or not (work / "stub.obj").is_file():
            raise ValueError(f"{dll}: stub compile failed:\n{output[-2000:]}")
        # The stub's /OUT name is the DLL name LINK records in the descriptor
        # and as every member's name: retail's spelling.
        output, code = run_wine(["wine", str(_linker(linker)), "/NOLOGO", "/DLL", "/NOENTRY",
                                 "/NODEFAULTLIB", f"/DEF:{winepath_w(definition)}",
                                 f"/OUT:{winepath_w(work / dll)}",
                                 f"/IMPLIB:{winepath_w(staged)}", "stub.obj"], work)
    if code or not staged.is_file():
        raise ValueError(f"{dll}: import library build failed:\n{output[-2000:]}")
    verify_library(staged, dll, hints)
    staged.replace(library)
    return library


def build_vendor_libraries(data: bytes, directory: Path) -> list[Path]:
    """One import library per vendor DLL, named as retail spells the DLL
    (mss32.dll, binkw32.dll, smackw32.dll, IFC20.dll): LINK orders the IAT
    by that name, case-sensitively."""
    table = import_table(data)
    linkers = formats()
    directory.mkdir(parents=True, exist_ok=True)
    out = []
    for vendor in VENDOR_DLLS:
        dll = next(name for name in table if name.lower() == vendor.lower())
        rows = table[dll]
        if any(isinstance(name, int) for name, _hint in rows):
            raise ValueError(f"{dll}: ordinal imports need a reviewed symbol")
        hints = {name: hint for name, hint in rows}
        # C++ data members mangle with a storage digit after `@@`.
        data_exports = {name for name in hints if re.match(r"^\?\w+@\w+@@[0-2]", name)}
        out.append(synthesize(dll, hints, data_exports, linkers[dll.lower()], directory))
    return out


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--out-dir", type=Path, default=ROOT / "build/exe/imports")
    args = parser.parse_args(argv)
    try:
        libraries = build_vendor_libraries(common.load_image()[0].data, args.out_dir)
    except (ValueError, OSError) as exc:
        print(f"[implib] {exc}", file=sys.stderr)
        return 1
    for library in libraries:
        print(f"[implib] {library} (import names and hints equal retail)")
    return 0


def logged_main(argv: list[str] | None = None) -> int:
    import shlex
    from homm3.core.usage import append, run_logged
    argv = list(sys.argv[1:] if argv is None else argv)
    command = shlex.join(["python3", "-m", "homm3.build.import_libraries", *argv])
    return run_logged(main, argv, lambda rc, **meta: append(
        ROOT / "build/homm3_usage.log", command, rc, **meta), failure_rc=1)


if __name__ == "__main__":
    sys.exit(logged_main())

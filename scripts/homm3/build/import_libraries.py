"""homm3.build.import_libraries - the vendor import libraries the toolchain lacks.

    python3 -m homm3.build.import_libraries [--out-dir build/exe/imports]
    python3 -m homm3.build.import_libraries --write-manifests

Retail imports mss32.dll, binkw32.dll, smackw32.dll and IFC20.dll, whose SDK
import libraries are not pinned. They are rebuilt from the checked-in ABI
manifests config/retail/imports/<dll>.def (HoMM2's imports/*.def): each
names the DLL as retail spells it and lists, in export-name order, the
exports the game links (`_AIL_startup@0`, `?Close@CImmProject@@QAEXXZ`,
`DATA` for a data export), with a `; gap N` comment line for every N
exports of the vendor's table that the manifest does not name. An export's
position in that table is its hint, so the manifest states the hints
without storing them. The link reads no retail image for its libraries;
with the retail image at hand the manifests are checked against its import
table (`manifest_findings`): every import retail holds must stand in the
manifest at retail's hint. A manifest may name more of the vendor's table
than retail holds, where the vendor's own DLL evidences the names (IFC20:
the whole C++ table of IFC20.dll 2.0.3), so that source `/OPT:REF` dropped
can refer to an export the image does not import. `--write-manifests`
writes from the retail table the manifests that disagree with it and
leaves the others. No SDK binary is copied; nothing here needs the vendor
DLLs.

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

from homm3.build.retail_inputs import long_members, write_long_library  # noqa: F401
from homm3.core import common
from homm3.core.pe_layout import Layout

ROOT = common.HOMM3_DIR
FORMATS = ROOT / "config/retail/import-libraries.tsv"
#: The checked-in ABI manifests, one `<dll stem, lower case>.def` per DLL.
MANIFESTS = ROOT / "config/retail/imports"
#: `; gap N`: N exports of the vendor's table the game does not import.
_GAP = re.compile(r"^gap (\d+)$")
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


# ---------------------------------------------------------------- manifests --

def manifest_path(dll: str) -> Path:
    return MANIFESTS / f"{Path(dll).stem.lower()}.def"


def read_manifest(path: Path) -> tuple[str, dict[str, int], set[str]]:
    """(DLL name, {export: hint}, data exports) of an ABI manifest: a module
    definition file whose EXPORTS are in export-name order, one name a line
    (`DATA` after a data export), with `; gap N` comment lines for exports
    the manifest does not name. The hint of a name is its position."""
    dll, exports, position = None, False, 0
    hints: dict[str, int] = {}
    data_exports: set[str] = set()
    for number, raw in enumerate(path.read_text(encoding="ascii").splitlines(), 1):
        text, _semicolon, comment = raw.partition(";")
        words = text.split()
        if not words:
            gap = _GAP.match(comment.strip())
            if gap and exports:
                position += int(gap[1])
            continue
        if words[0].upper() == "LIBRARY" and len(words) == 2 and dll is None:
            dll = words[1]
        elif words == ["EXPORTS"] and dll is not None:
            exports = True
        elif exports and (len(words) == 1 or words[1:] == ["DATA"]):
            if words[0] in hints:
                raise ValueError(f"{path.name}:{number}: {words[0]} is listed twice")
            hints[words[0]] = position
            position += 1
            if len(words) == 2:
                data_exports.add(words[0])
        else:
            raise ValueError(f"{path.name}:{number}: expected LIBRARY, EXPORTS, "
                             "an export name or a `; gap N` line")
    if dll is None or not hints:
        raise ValueError(f"{path.name}: no LIBRARY or no exports")
    names = list(hints)
    if names != sorted(names):
        raise ValueError(f"{path.name}: exports are not in export-name order")
    return dll, hints, data_exports


def manifest_text(dll: str, hints: dict[str, int], data_exports: set[str]) -> str:
    """The manifest of `dll` whose named exports sit at `hints`."""
    lines = [f"; REVIEWED - {dll} as the game links it: the exports its import library",
             "; supplied, in the export-name order of the vendor's table. `; gap N` stands",
             "; for N exports the game does not import (their names are not evidenced);",
             "; an export's position is its hint. Names and positions are those of the",
             "; retail import table (homm3.build.import_libraries --write-manifests).",
             f"LIBRARY {dll}", "EXPORTS"]
    position = 0
    for name in sorted(hints):
        if hints[name] < position:
            raise ValueError(f"{dll}: hints are not ascending in export-name order")
        if hints[name] > position:
            lines.append(f"; gap {hints[name] - position}")
        lines.append(name + (" DATA" if name in data_exports else ""))
        position = hints[name] + 1
    return "\n".join(lines) + "\n"


def retail_exports(data: bytes, vendor: str) -> tuple[str, dict[str, int], set[str]]:
    """(DLL name, {import: hint}, data imports) of `vendor` in a retail image."""
    table = import_table(data)
    dll = next(name for name in table if name.lower() == vendor.lower())
    rows = table[dll]
    if any(isinstance(name, int) for name, _hint in rows):
        raise ValueError(f"{dll}: ordinal imports need a reviewed symbol")
    hints = {name: hint for name, hint in rows}
    # C++ data members mangle with a storage digit after `@@`.
    return dll, hints, {name for name in hints if re.match(r"^\?\w+@\w+@@[0-2]", name)}


def holds_retail(manifest: tuple[str, dict[str, int], set[str]],
                 retail: tuple[str, dict[str, int], set[str]]) -> bool:
    """Whether a manifest names the DLL as retail does and holds every
    import of retail's table at retail's hint, a data import as data. The
    manifest may name more of the vendor's table than retail imports."""
    dll, hints, data_exports = manifest
    want_dll, want_hints, want_data = retail
    return (dll == want_dll
            and all(hints.get(name) == hint for name, hint in want_hints.items())
            and want_data == data_exports & set(want_hints))


def manifest_findings(data: bytes) -> list[str]:
    """Where the manifests and a retail image's import table disagree."""
    findings = []
    for vendor in VENDOR_DLLS:
        want = retail_exports(data, vendor)
        if not holds_retail(read_manifest(manifest_path(vendor)), want):
            findings.append(f"{manifest_path(vendor).name}: differs from the retail "
                            f"import table of {want[0]}")
    return findings


def write_manifests(data: bytes) -> list[Path]:
    """Write from the retail table the manifests that disagree with it (or
    do not exist); one that holds retail's imports stays, with any further
    vendor exports it names."""
    MANIFESTS.mkdir(parents=True, exist_ok=True)
    out = []
    for vendor in VENDOR_DLLS:
        retail = retail_exports(data, vendor)
        dll, hints, data_exports = retail
        path = manifest_path(dll)
        try:
            if path.is_file() and holds_retail(read_manifest(path), retail):
                continue
        except ValueError:
            pass
        path.write_text(manifest_text(dll, hints, data_exports), encoding="ascii")
        out.append(path)
    return out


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
# Retail's Rich header counts 69 objects without `@comp.id`: 21 Victor
# members, cguid and dxguid, and mss32's and smackw32's libraries in the old
# long format (31 + 11 imports, a descriptor and a null thunk each).
# homm3.build.retail_inputs writes that format (long_members,
# write_long_library); the clean tree's tools/retail_inputs.py is the same
# file. On a reproducible build it also uses the RTM librarian for the
# two libraries that carry VC6 descriptors.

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


def build_vendor_libraries(data: bytes | None, directory: Path) -> list[Path]:
    """One import library per vendor DLL, from its ABI manifest and named as
    the manifest (and retail) spells the DLL (mss32.dll, binkw32.dll,
    smackw32.dll, IFC20.dll): LINK orders the IAT by that name,
    case-sensitively. `data`, the retail image, is not an input: with it
    the manifests are checked against its import table first."""
    if data is not None:
        findings = manifest_findings(data)
        if findings:
            raise ValueError("; ".join(findings))
    linkers = formats()
    directory.mkdir(parents=True, exist_ok=True)
    out = []
    for vendor in VENDOR_DLLS:
        dll, hints, data_exports = read_manifest(manifest_path(vendor))
        out.append(synthesize(dll, hints, data_exports, linkers[dll.lower()], directory))
    return out


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--out-dir", type=Path, default=ROOT / "build/exe/imports")
    parser.add_argument("--write-manifests", action="store_true",
                        help="write config/retail/imports/*.def from the retail import "
                             "table instead of building the libraries")
    args = parser.parse_args(argv)
    try:
        if args.write_manifests:
            for path in write_manifests(common.load_image()[0].data):
                print(f"[implib] {path.relative_to(ROOT)}")
            return 0
        libraries = build_vendor_libraries(common.load_image()[0].data, args.out_dir)
    except (ValueError, OSError) as exc:
        print(f"[implib] {exc}", file=sys.stderr)
        return 1
    for library in libraries:
        print(f"[implib] {library} (import names and hints equal its manifest and retail)")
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

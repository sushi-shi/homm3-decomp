"""Inventory of every record kind in the Dreamcast NB11 stream, and its readers.

`homm3 dreamcast records` walks the embedded CodeView directory and counts
each subsection, symbol record, type leaf and field-list subleaf actually
present, with the reader that consumes it (or `unread`). `--modules` lists
the compilands in directory order with their section contributions, the
source files their line tables switch to and their compiler record.

This is an index of what the stream can prove, not a source comparison. The
utilization table in docs/reference/native-symbol-coverage.md is built from it.
"""
from __future__ import annotations

from collections import Counter
import json
import sys

from homm3.core import nb11

SCHEMA = "homm3.dreamcast-records.v1"

# CodeView NB11 subsection kinds (cvinfo.h / the CV4 OMF directory).
SUBSECTIONS = {
    0x120: ("sstModule", "nb11.parse: module names; records --modules: section contributions"),
    0x121: ("sstTypes", "unread"), 0x122: ("sstPublic", "unread"),
    0x123: ("sstPublicSym", "unread"), 0x124: ("sstSymbols", "unread"),
    0x125: ("sstAlignSym", "nb11.parse: per-module symbols"),
    0x126: ("sstSrcLnSeg", "unread"),
    0x127: ("sstSrcModule", "nb11.parse: line tables (lines/asm/inline-clues); records --modules: files"),
    0x128: ("sstLibraries", "records --modules"),
    0x129: ("sstGlobalSym", "nb11.parse: S_CONSTANT/S_UDT/S_GDATA32 names"),
    0x12a: ("sstGlobalPub", "nb11.parse: public names"),
    0x12b: ("sstGlobalTypes", "nb11.parse + nb11_types"),
    0x12c: ("sstMPC", "unread"),
    0x12d: ("sstSegMap", "records (segment map)"),
    0x12e: ("sstSegName", "unread"),
    0x12f: ("sstPreComp", "unread"), 0x130: ("sstPreCompMap", "unread"),
    0x131: ("sstOffsetMap16", "unread"), 0x132: ("sstOffsetMap32", "unread"),
    0x133: ("sstFileIndex", "unread (duplicates sstSrcModule file names)"),
    0x134: ("sstStaticSym", "nb11.parse: S_LDATA32/S_LPROC32 references"),
}

SYMBOLS = {
    0x0001: ("S_COMPILE", "nb11.parse module_info (compiler)"),
    0x0005: ("S_SSEARCH", "unread (search chain to the first procedure)"),
    0x0006: ("S_END", "nb11.parse: procedure and scope ends"),
    0x0009: ("S_OBJNAME", "records --modules"),
    0x000a: ("S_ENDARG", "nb11.parse: parameter/local boundary"),
    0x0206: ("S_THUNK32", "records --modules (import thunks)"),
    0x0207: ("S_BLOCK32", "nb11.parse: lexical scopes (asm --blocks scope-depth)"),
    0x0209: ("S_LABEL32", "unread"),
    0x0400: ("S_PROCREF", "unread (index into module symbols)"),
    0x0401: ("S_DATAREF", "unread (index into module symbols)"),
    0x0402: ("S_ALIGN", "unread (padding)"),
    0x1001: ("S_REGISTER", "unread"),
    0x1002: ("S_CONSTANT", "nb11.parse module_info (constant): native_census"),
    0x1003: ("S_UDT", "nb11.parse module_info (typedef): native_census, type names"),
    0x1006: ("S_BPREL32", "unread"),
    0x1007: ("S_LDATA32", "nb11.parse module_info (static): native_census"),
    0x1008: ("S_GDATA32", "nb11.parse module_info (global): native_census"),
    0x1009: ("S_PUB32", "nb11.parse: names"),
    0x100a: ("S_LPROC32", "nb11.parse: procedures"),
    0x100b: ("S_GPROC32", "nb11.parse: procedures"),
    0x100d: ("S_REGREL32", "nb11.parse: parameters/locals (show, audit, diff-locals)"),
    0x1013: ("S_COMPILE2", "nb11.parse module_info (compiler: linker/import records)"),
}

TYPE_LEAVES = {
    0x000a: ("LF_VTSHAPE", "nb11_types; layout (vtable slot count)"),
    0x1001: ("LF_MODIFIER", "nb11_types: cv qualifiers (audit)"),
    0x1002: ("LF_POINTER", "nb11_types (audit)"),
    0x1003: ("LF_ARRAY", "nb11_types (audit)"),
    0x1004: ("LF_CLASS", "nb11_types; access_facts, member_order, layout"),
    0x1005: ("LF_STRUCTURE", "nb11_types; access_facts, member_order, layout"),
    0x1006: ("LF_UNION", "nb11_types; layout"),
    0x1007: ("LF_ENUM", "nb11_types; native_census, enum lanes"),
    0x1008: ("LF_PROCEDURE", "nb11_types: signatures (audit)"),
    0x1009: ("LF_MFUNCTION", "nb11_types: signatures, this-constness (audit, access_facts)"),
    0x1201: ("LF_ARGLIST", "nb11_types (audit)"),
    0x1203: ("LF_FIELDLIST", "nb11_types"),
    0x1204: ("LF_DERIVED", "nb11_types: unread by any check"),
    0x1205: ("LF_BITFIELD", "nb11_types; layout"),
    0x1206: ("LF_METHODLIST", "nb11_types; access_facts"),
}

FIELD_LEAVES = {
    0x0403: ("LF_ENUMERATE", "native_census, enum lanes"),
    0x1400: ("LF_BCLASS", "layout (base order and offsets)"),
    0x1401: ("LF_VBCLASS", "nb11_types"), 0x1402: ("LF_IVBCLASS", "nb11_types"),
    0x1403: ("LF_FRIENDFCN", "unread"), 0x1404: ("LF_INDEX", "nb11_types (continuation)"),
    0x1405: ("LF_MEMBER", "access_facts, member_order, layout (offsets, types)"),
    0x1406: ("LF_STMEMBER", "access_facts, native_census"),
    0x1407: ("LF_METHOD", "access_facts (overload groups)"),
    0x1408: ("LF_NESTTYPE", "native_census (nested type names)"),
    0x1409: ("LF_VFUNCTAB", "layout (vfptr presence)"),
    0x140a: ("LF_FRIENDCLS", "unread"),
    0x140b: ("LF_ONEMETHOD", "access_facts, layout (virtual slot order)"),
    0x140c: ("LF_VFUNCOFF", "unread"),
}


def _symbol_streams(entries):
    for kind, module, view in entries:
        if kind == 0x125:
            yield "module", module, nb11._records(view, 4)
        elif kind in (0x129, 0x12a, 0x134):
            _hash, _address, size = view.unpack("<HHI")
            yield SUBSECTIONS[kind][0], module, nb11._records(nb11._View(view.part(16, size)), 0)


def _field_leaves(record: bytes, counts: Counter) -> None:
    """Walk one LF_FIELDLIST with nb11_types' decoder, counting subleaves."""
    from homm3.core.nb11_types import Types
    for entry in Types({0x1000: record}).get(0x1000).get("entries", []):
        counts[entry.get("leaf", 0)] += 1


def inventory(data: bytes, *, modules: bool = False) -> dict:
    stream, layout = nb11._stream(data)
    entries = nb11._entries(stream)
    subsections = Counter(kind for kind, _module, _view in entries)
    symbols: Counter = Counter()
    where: dict[int, Counter] = {}
    objnames, thunks, compilers = {}, {}, {}
    for scope, module, records in _symbol_streams(entries):
        for _offset, kind, record in records:
            symbols[kind] += 1
            where.setdefault(kind, Counter())[scope] += 1
            if scope != "module":
                continue
            if kind == 0x0009:
                objnames[module] = record.string(8)
            elif kind == 0x0206:
                # S_THUNK32 (ST name): parent, end, next, off, seg, len, ordinal, name.
                offset, segment, length, _ordinal = record.unpack("<IHHB", 16)
                thunks.setdefault(module, []).append(
                    {"name": record.string(25), "segment": segment,
                     "offset": offset, "size": length})
            elif kind == 0x0001:
                machine, = record.unpack("<B", 4)
                compilers[module] = {"machine": machine,
                                     "flags": int.from_bytes(record.part(5, 3), "little"),
                                     "version": record.string(8)}
    types: Counter = Counter()
    fields: Counter = Counter()
    for kind, _module, view in entries:
        if kind != 0x12b:
            continue
        _flags, count = view.unpack("<II")
        base = 8 + count * 4
        for offset in view.unpack(f"<{count}I", 8):
            length, leaf = view.unpack("<HH", base + offset)
            types[leaf] += 1
            if leaf == 0x1203:
                _field_leaves(view.part(base + offset, length + 2), fields)

    def table(counter, names, extra=None):
        rows = []
        for kind, count in sorted(counter.items()):
            name, reader = names.get(kind, (f"0x{kind:04x}", "unread (unknown kind)"))
            row = {"kind": f"0x{kind:04x}", "name": name, "count": count, "read_by": reader}
            if extra is not None and kind in extra:
                row["where"] = dict(sorted(extra[kind].items()))
            rows.append(row)
        return rows

    result = {"schema": SCHEMA,
              "subsections": table(subsections, SUBSECTIONS),
              "symbols": table(symbols, SYMBOLS, where),
              "type_leaves": table(types, TYPE_LEAVES),
              "field_leaves": table(fields, FIELD_LEAVES)}
    segmap = [view for kind, _module, view in entries if kind == 0x12d]
    if segmap:
        view = segmap[0]
        count, _logical = view.unpack("<HH")
        result["segments"] = [
            dict(zip(("flags", "overlay", "group", "frame", "name", "class", "offset", "size"),
                     view.unpack("<HHHHHHII", 4 + i * 20))) for i in range(count)]
    if modules:
        result["modules"] = module_table(entries, objnames, thunks, compilers)
    return result


def module_table(entries, objnames, thunks, compilers) -> list[dict]:
    libraries = []
    for kind, _module, view in entries:
        if kind == 0x128:
            at = 0
            while at < len(view.data):
                name = view.string(at)
                libraries.append(name)
                at += 1 + len(name.encode("latin1"))
    files: dict[int, list[str]] = {}
    for kind, module, view in entries:
        if kind == 0x127:
            count, _segments = view.unpack("<HH")
            for index in range(count):
                file_offset, = view.unpack("<I", 4 + index * 4)
                ranges, _pad = view.unpack("<HH", file_offset)
                name = view.string(file_offset + 4 + ranges * 12)
                files.setdefault(module, []).append(name)
    rows = []
    for kind, module, view in entries:
        if kind != 0x120:
            continue
        _overlay, library, count, _style = view.unpack("<HHHH")
        contributions = [view.unpack("<HHII", 8 + i * 12) for i in range(count)]
        text = [(offset, size) for segment, _pad, offset, size in contributions if segment == 1]
        rows.append({
            "index": module, "name": view.string(8 + count * 12),
            "library": libraries[library] if 0 < library < len(libraries) else "",
            "object": objnames.get(module, ""),
            "text_bytes": sum(size for _offset, size in text),
            "text_start": min((offset for offset, _size in text), default=None),
            "contributions": [{"segment": s, "offset": o, "size": n}
                              for s, _pad, o, n in contributions],
            "files": files.get(module, []),
            "compiler": compilers.get(module),
            "thunks": thunks.get(module, []),
        })
    return rows


def render(result: dict, out=sys.stdout) -> None:
    for title, key in (("Subsections", "subsections"), ("Symbol records", "symbols"),
                       ("Type leaves", "type_leaves"), ("Field-list subleaves", "field_leaves")):
        print(f"{title}:", file=out)
        for row in result[key]:
            where = ""
            if "where" in row:
                where = " [" + ", ".join(f"{k} {v}" for k, v in row["where"].items()) + "]"
            print(f"  {row['kind']} {row['name']:<16} {row['count']:>7}{where}  {row['read_by']}",
                  file=out)
    for segment in result.get("segments", []):
        print(f"segment frame {segment['frame']}: flags {segment['flags']:#06x} "
              f"size {segment['size']:#x}", file=out)
    for row in result.get("modules", []):
        compiler = row["compiler"]["version"] if row["compiler"] else "-"
        start = "-" if row["text_start"] is None else f"{row['text_start']:#08x}"
        print(f"{row['index']:>4} {row['name']:<36} text {start} {row['text_bytes']:>7}  "
              f"{len(row['contributions'])} contributions, {len(row['files'])} files, "
              f"{len(row['thunks'])} thunks  {compiler}", file=out)
        for name in row["files"]:
            print(f"       {name}", file=out)


def add_parser(sub) -> None:
    parser = sub.add_parser("records", help="every NB11 record kind present and its reader")
    parser.add_argument("--modules", action="store_true",
                        help="also list compilands: contributions, line-table files, compiler")
    parser.add_argument("--json", action="store_true", help="machine-readable output")


def run(args) -> int:
    from homm3.core import inputs
    result = inventory(inputs.read_dreamcast_exe(), modules=args.modules)
    if args.json:
        json.dump(result, sys.stdout, indent=2, sort_keys=True)
        print()
    else:
        render(result)
    return 0


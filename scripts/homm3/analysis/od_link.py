"""homm3 odbuild link - link the Chinese SoD 3.1 Heroes3.exe from our /Od objects.

    homm3 odbuild link [--single-pass] [--out build/od-build/exe/Heroes3.candidate.exe] [-- FLAGS]

The original (versions/sod-chs-2000/Heroes3.exe, 2000-07-18 06:03:59 UTC)
was linked incrementally by VC6 RTM LINK.EXE 6.00.8168 without debug
information. This links our objects the same way, with nothing taken from
the original's addresses: no /ORDER file, no edited object.

Inputs, in command-line order (docs/reference/od-structure.md, "Linking the
executable", says which facts are proven and which inferred):

  objects   every game unit's /Od /ZI object (`homm3 odbuild compile`,
            build/od-build/obj), in the SoD project's response file
            (where absent, VC6 file-name order), and the game's resource script
            compiled by RC.EXE (its icon staged from the original's own
            resource);
  libraries the Victor archive, the library line of LIBRARIES (the import
            libraries in the original's import-descriptor order), then the
            zlib archive; Victor and zlib are the release objects Complete
            links (build/objdiff/base, the Complete compile), whose bytes the
            original holds unchanged;
  defaults  what the objects ask for: LIBCPMTD, LIBCMTD, OLDNAMES and
            LIBCIMTD for the debug multithreaded runtime (/MTd).

The four vendor import libraries (mss32, smackw32, binkw32, IFC21) are
rebuilt from the original's import table with homm3.build.import_libraries
(hints included); the toolchain supplies the rest. LINK runs against the
pinned native MSVCRT.DLL (it orders each DLL's thunks with that runtime's
qsort) with its clock frozen at the original's TimeDateStamp. Any .ilk left
by a previous run is discarded. The Chinese project links first with the
English Halfling luck message and then updates the same image with the
Chinese armygrp.obj. --single-pass omits the earlier English contribution.

The candidate and its map go to build/od-build/exe; `homm3 odbuild exe-diff`
compares them with the original.
"""
from __future__ import annotations

import argparse
import datetime
import hashlib
import os
import shutil
import struct
import subprocess
import sys
import tempfile
import time
from pathlib import Path

from homm3.analysis import od_build as ob
from homm3.core import common

ROOT = common.HOMM3_DIR
OUT = ROOT / "build/od-build/exe"
CANDIDATE = OUT / "Heroes3.candidate.exe"
#: The Complete compile's objects, which the Victor and zlib archives take.
LIBRARY_OBJECTS = ROOT / "build/objdiff/base"
#: The RTM LINK.EXE of the original (Rich Linker600 8168, MajorLinkerVersion
#: 6.0): the msvc6-rtm compiler's linker in config/project.toml.
RTM_LINK_SHA256 = "08d3a4c9701c8f6c871b2c48bd74d07422aa1f86e5d9a4ddb2c9bd6a88b857e7"
#: Each game branch owns its resource script. The Chinese branch also
#: carries the recovered VC6 project input list, relative to the object folder.
SCRIPT = ROOT / "src/Game/heroes3.rc"
PROJECT_OBJECTS = ROOT / "config/od_objects.rsp"

#: The libraries between the archives, in the original's import-descriptor
#: order (VERSION, WINMM, mss32, smackw32, DDRAW, WSOCK32, KERNEL32, USER32,
#: GDI32, ADVAPI32, SHELL32, ole32, binkw32, IFC21), which is the order LINK
#: first loaded a member of each: the VC6 AppWizard line (kernel32 ...
#: odbccp32) with the game's own libraries around it, as in Complete's line,
#: and IFC21 where Complete has IFC20. uuid.lib and dxguid.lib supply GUIDs
#: only.
LIBRARIES = [
    "version.lib", "winmm.lib", "mss32.lib", "smackw32.lib", "ddraw.lib",
    "wsock32.lib",
    "kernel32.lib", "user32.lib", "gdi32.lib", "winspool.lib", "comdlg32.lib",
    "advapi32.lib", "shell32.lib", "ole32.lib", "oleaut32.lib", "uuid.lib",
    "odbc32.lib", "odbccp32.lib",
    "binkw32.lib", "ifc21.lib", "dxguid.lib",
]
#: Archives built from the Complete compile's units, by manifest `library`
#: key, and where each stands: Victor's code precedes the first import thunk
#: (VERSION's at 0x742aa0) and its KERNEL32 and GDI32 names stand in those
#: DLLs' only (first) hint/name runs, so it was searched before version.lib;
#: zlib's code (0x743080) follows the last IFC21 thunk (0x743076), so it
#: was searched after ifc21.lib.
ARCHIVES_BEFORE = ["victor"]
ARCHIVES_AFTER = ["zlib"]
#: The vendor DLLs whose import libraries are rebuilt from the original's
#: import table, and the linker that wrote each (config/retail/
#: import-libraries.tsv for the three Complete shares; IFC21 like IFC20:
#: the Rich header counts the same four Linker600 8168 objects).
VENDOR = {"mss32.dll": "long-format", "smackw32.dll": "long-format",
          "binkw32.dll": "msvc6-rtm", "IFC21.dll": "msvc6-rtm"}
#: The options. No /DEBUG: the original has no debug directory, no CodeView
#: record and no PDB path. /INCREMENTAL:YES: its 10,468 incremental jumps
#: from 0x401005 and the padded contributions. The Windows subsystem, the
#: image base and the 4.0 versions are LINK's defaults. /NODEFAULTLIB:LIBC:
#: the /ML Victor and zlib objects ask for the single-threaded release
#: runtime, which the original does not contain.
FLAGS = ["/NOLOGO", "/SUBSYSTEM:WINDOWS", "/MACHINE:I386", "/INCREMENTAL:YES",
         "/NODEFAULTLIB:LIBC"]


def die(message: str) -> None:
    print(f"[odbuild link] ERROR: {message}", file=sys.stderr)
    raise SystemExit(1)


def od_stamp(data: bytes) -> int:
    pe = struct.unpack_from("<I", data, 0x3C)[0]
    return struct.unpack_from("<I", data, pe + 8)[0]


def frozen_clock(stamp: int) -> dict[str, str]:
    """LINK's environment with its clock at `stamp` (UTC)."""
    library = os.environ.get("HOMM3_FAKETIME_LIB")
    if not library or not Path(library).is_file():
        die("HOMM3_FAKETIME_LIB unset - run inside `nix develop .#build`")
    at = datetime.datetime.fromtimestamp(stamp, datetime.timezone.utc)
    return {**os.environ, "LD_PRELOAD": library, "TZ": "UTC",
            "FAKETIME": at.strftime("%Y-%m-%d %H:%M:%S"),
            "FAKETIME_DONT_FAKE_MONOTONIC": "1"}


def file_name(unit: dict) -> str:
    """The unit's original file name where the build knows it (the retail
    source spelling of config/retail/source-paths.tsv and compile-paths.tsv:
    `random_map.cpp` for rmg, `TerrainPlacement.cpp` for rmg_terrain), else
    its source file's name."""
    retail = unit.get("retail_source")
    return (retail.replace("\\", "/").rsplit("/", 1)[-1] if retail
            else Path(unit["source"]).name)


def source_order(units: list[dict]) -> list[dict]:
    """The game units in the project's order: by file name, as the VC6 file
    view sorts it, case aside (`bitmap16.cpp` < `bitmap8.cpp` < `bitmap816.cpp`)."""
    return sorted(units, key=lambda unit: (file_name(unit).lower(), unit["unit"]))


def manifest_units() -> tuple[list[dict], dict[str, list[str]]]:
    """(game units in source order, {library: [units in manifest order]})."""
    from homm3 import manifest
    retail = {}
    for unit, _source, arguments, _flags in ob.compile_jobs(ROOT):
        if "--retail-source" in arguments:
            retail[unit] = arguments[arguments.index("--retail-source") + 1]
    game, libraries = [], {}
    for unit in manifest.units(ROOT / "config/units.toml"):
        if unit.get("library"):
            libraries.setdefault(unit["library"], []).append(unit["unit"])
        else:
            game.append({**unit, "retail_source": retail.get(unit["unit"])})
    if PROJECT_OBJECTS.is_file():
        # LINK reads this response file directly. Its object sequence also
        # tells exe-diff which object supplies each shared COMDAT.
        files = PROJECT_OBJECTS.read_text(encoding="ascii").splitlines()
        by_file = {u["unit"] + ".obj": u for u in game}
        if sorted(files) != sorted(by_file):
            die("config/od_objects.rsp must list each game object once")
        return [by_file[f] for f in files], libraries
    return source_order(game), libraries


def rtm_link() -> Path:
    from homm3.core.cc_wrap import compiler_dir, find_ci
    link = find_ci(compiler_dir("msvc6-rtm") / "bin", "link.exe")
    if link is None or hashlib.sha256(link.read_bytes()).hexdigest() != RTM_LINK_SHA256:
        die(f"the msvc6-rtm LINK.EXE is not {RTM_LINK_SHA256[:16]}...")
    return link


def library_objects(libraries: dict[str, list[str]]) -> None:
    """Compile the archived units' objects the Complete way where missing."""
    missing = [f"build/objdiff/base/{unit}.obj" for units in libraries.values()
               for unit in units if not (LIBRARY_OBJECTS / f"{unit}.obj").is_file()]
    if missing:
        result = subprocess.run(["ninja", *missing], cwd=ROOT)
        if result.returncode:
            die("could not compile the archived units: " + " ".join(missing))


def archive(link: Path, name: str, units: list[str], out: Path) -> Path:
    """`name`.lib of the Complete compile's objects, members in the order
    Complete's archive has them (the same library project)."""
    from homm3.build import link as complete_link, link_order
    paths = {unit: LIBRARY_OBJECTS / f"{unit}.obj" for unit in units}
    keys = link_order.unit_keys(paths)
    members = [paths[u] for u in sorted(units, key=lambda u: keys.get(u, (1 << 32,))[0])]
    library = out / f"{name}.lib"
    complete_link.build_library(link, library, members, out)
    return library


def vendor_libraries(data: bytes, out: Path) -> dict[str, Path]:
    """The vendor import libraries, names and hints from the original's
    import table, written by the linker each was written with."""
    from homm3.build import import_libraries as il
    folder = out / "imports"
    folder.mkdir(parents=True, exist_ok=True)
    built = {}
    for vendor, linker in VENDOR.items():
        dll, hints, data_exports = il.retail_exports(data, vendor)
        library = il.synthesize(dll, hints, data_exports, linker, folder)
        built[library.name.lower()] = library
    return built


def resources(data: bytes, out: Path) -> Path:
    from homm3.build import resources as res
    return res.compile_script(SCRIPT, out / "heroes3.res", res.retail_resources(data))


def localized_link(invoke, out: Path, objects: list[Path]):
    """Rebuild the one changed translation using VC6's own incremental state.

    Only the literal in armygrp.cpp changes. Keep both paths and every
    other input stable. Never replace an object in the scoring directory.
    See docs/versions/sod-3.1-chs.md, Halfling luck.
    """
    # Keep compiler receipts and the PCH separate from the scored objects.
    prior = out.parent / "before-localization" / "obj"
    failed = ob.compile_units(ROOT, prior, ["armygrp"], before_luck_translation=True)
    if failed:
        die("could not compile the English first pass: " + ", ".join(failed))
    localized = ob.OUT / "obj/armygrp.obj"
    with tempfile.TemporaryDirectory(dir=out.parent) as tmp:
        stage = Path(tmp)
        for obj in objects:
            shutil.copy2(prior / obj.name if obj == localized else obj, stage / obj.name)
        first, rc = invoke(stage)
        if rc or not out.is_file() or not out.with_suffix(".ilk").is_file():
            return first + "\nNo incremental image for the translation.\n", rc or 1
        original = out.read_bytes()
        # LINK compares modification times at one-second resolution.
        target = stage / localized.name
        if int(time.time()) == int(target.stat().st_mtime):
            time.sleep(1)
        shutil.copyfile(localized, target)
        second, rc = invoke(stage)
        if not rc and out.is_file() and out.read_bytes() == original:
            return first + second + "\nLINK skipped the Chinese translation.\n", 1
        return first + second, rc


def link(out: Path = CANDIDATE, extra: list[str] | None = None,
         without: list[str] | None = None, *, single_pass: bool = False) -> int:
    from homm3.build import link as complete_link
    from homm3.core.cc_wrap import ensure_wineserver, find_ci, winepath_w
    if shutil.which("wine") is None:
        die("wine not found - run inside `nix develop .#build`")
    if not Path(os.environ.get("WINEPREFIX", "")).is_dir():
        os.environ["WINEPREFIX"] = str(ROOT / "build/wineprefix")
    os.environ.setdefault("WINEDEBUG", "fixme-all,err-kerberos")
    ensure_wineserver()
    data = ob.read_od_image()
    game, libraries = manifest_units()
    objects_dir = ob.OUT / "obj"
    objects = [objects_dir / f"{unit['unit']}.obj" for unit in game]
    absent = [p.name for p in objects if not p.is_file()]
    if absent:
        die(f"{len(absent)} game objects missing in {objects_dir} (run `homm3 odbuild "
            f"compile`): {' '.join(absent[:6])}")
    link_exe = rtm_link()
    out = Path(out).resolve()
    work = out.parent
    work.mkdir(parents=True, exist_ok=True)
    mapfile = out.with_suffix(".map")
    for stale in (out, mapfile, out.with_suffix(".ilk"), out.with_suffix(".pdb")):
        stale.unlink(missing_ok=True)
    library_objects(libraries)
    archives = {name: archive(link_exe, name, units, work) for name, units in libraries.items()}
    vendor = vendor_libraries(data, work)
    lib_dir = link_exe.parent.parent / "lib"
    line = []
    for name in [*[f"{a}.lib" for a in ARCHIVES_BEFORE], *LIBRARIES,
                 *[f"{a}.lib" for a in ARCHIVES_AFTER]]:
        stem = name[:-4]
        path = archives.get(stem) or vendor.get(name.lower()) or find_ci(lib_dir, name)
        if path is None:
            die(f"missing library {name}")
        line.append(path)
    try:
        res = resources(data, work)
    except (ValueError, OSError) as exc:
        die(f"resources: {exc}")
    flags = [f for f in FLAGS if f.upper() not in {w.upper() for w in without or ()}]
    rsp = [f'/OUT:"{winepath_w(out)}"', f'/MAP:"{winepath_w(mapfile)}"', *flags,
           f'/LIBPATH:"{winepath_w(lib_dir)}"', *(extra or [])]
    command_dir = work
    inputs = []
    if PROJECT_OBJECTS.is_file():
        command_dir = objects_dir
        inputs.append(f"@{winepath_w(PROJECT_OBJECTS)}")
    else:
        rsp += [f'"{winepath_w(p)}"' for p in objects]
    rsp += [f'"{winepath_w(p)}"' for p in [res, *line]]
    rsp_path = work / (out.stem + ".rsp")
    rsp_path.write_text("\n".join(rsp) + "\n")
    linker = complete_link.native_crt_linker(link_exe, name="link-rtm-native-crt.exe",
                                             folder=work / "native-crt")
    command = ["wine", str(linker), *inputs, f"@{winepath_w(rsp_path)}"]
    env = frozen_clock(od_stamp(data))

    def invoke(folder):
        return complete_link.run_wine(command, folder, env=env)

    incremental = next((f.upper() for f in reversed([*flags, *(extra or [])])
                        if f.upper().startswith("/INCREMENTAL:")), "")
    if PROJECT_OBJECTS.is_file() and not single_pass and incremental == "/INCREMENTAL:YES":
        # Freeze the PE clock only. The linker must see the changed object.
        env["NO_FAKE_STAT"] = "1"
        print("[odbuild link] English first pass, then incremental Chinese armygrp.obj update")
        output, rc = localized_link(invoke, out, objects)
    else:
        output, rc = invoke(command_dir)
    if not complete_link.runtime_intact():
        die("wine replaced the native linker runtime during the link; relink")
    log = out.with_suffix(".link.log")
    log.write_text(output)
    unresolved = complete_link.unresolved_symbols(output)
    (work / (out.stem + ".unresolved.txt")).write_text("".join(f"{n}\n" for n in unresolved))
    shown = out.relative_to(ROOT) if out.is_relative_to(ROOT) else out
    if rc or not out.is_file() or unresolved:
        sys.stderr.write(f"[odbuild link] FAILED: {shown} (exit {rc}, {len(unresolved)} "
                         f"unresolved; see {log.name})\n")
        sys.stderr.write("\n".join(output.strip().splitlines()[-20:]) + "\n")
        return rc or 1
    warnings = [ln for ln in output.splitlines() if "warning LNK" in ln]
    print(f"[odbuild link] {len(objects)} objects + resources, {len(line)} libraries -> "
          f"{shown} ({out.stat().st_size:,} B) + {mapfile.name}; "
          f"{len(warnings)} warnings (see {log.name})")
    return 0


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(prog="homm3 odbuild link", description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--out", type=Path, default=CANDIDATE)
    parser.add_argument("--single-pass", action="store_true",
                        help="link the current objects without replaying the luck translation")
    parser.add_argument("--without", action="append", default=[], metavar="FLAG",
                        help="leave one of the line's options out (experiments)")
    parser.add_argument("flags", nargs=argparse.REMAINDER,
                        help="extra LINK options after `--` (experiments)")
    args = parser.parse_args(argv)
    extra = args.flags[1:] if args.flags[:1] == ["--"] else args.flags
    return link(args.out, extra, args.without, single_pass=args.single_pass)


if __name__ == "__main__":
    raise SystemExit(main())

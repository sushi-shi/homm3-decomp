#!/usr/bin/env python3
"""homm3.build.link - link the recompiled base objs into a candidate EXE (+ .map).

Runs VC6 SP3 `link.exe` (LINK 6.00.8447 - the generation that built
retail HEROES3.EXE) under wine over our base `.obj`s. Images with a table
use the ICF comparator in homm3.build.icf_order unless --stock-icf or
--stock-order is set. --stock-order uses two passes of unmodified LINK,
first observing the folds, then placing the actual winners with /ORDER.
--probe-layout tries relative moves on copies of the input objects.
These modes default to separate directories beside the normal candidate.
The game links with the real CRT and vendor imports. Every link
requires a successful exit and no unresolved or duplicate symbols. A clean
link alone does not establish runtime correctness. The `.map`
gives every function's link-assigned address and its source object, which is
what lets us reverse-engineer the retail object order later (intra-TU order =
source-definition order; cross-TU order = object link order).

What it does:
  1. assemble the obj list (a dir of <unit>.obj, explicit --obj, or an --order
     file giving the exact link order to test), winepath-translate every path,
     and write a `@response` file (link's argv limit under wine is short);
  2. run `wine link.exe @rsp`; require a successful exit, an
     executable, and no unresolved or duplicate symbol diagnostics;
  3. save the unresolved-externals punch list next to the EXE (the
     drive-to-linkable worklist).

VC6 note (divergence from the Gruntz/VC5 template): no MSDIS stub is needed.
VC6 LINK.EXE's static imports are only mspdb60/msvcrt/kernel32 (verified by
walking its import table); MSDIS110.DLL is loaded dynamically and only by the
`/dump /disasm` path. MSPDB60.DLL ships next to link.exe in the toolchain.

The game links as retail did (config/retail facts, docs/vc6/runtime-link.md):
the objects in retail object order (homm3.build.link_order), the resources
of src/Game/heroes3.rc (homm3.build.resources, gated against retail), the units a
`library` key archives (victor, zlib) as libraries, the retail library
line (RETAIL_LIBRARIES) and the objects' own default libraries (LIBCMT,
LIBCPMT, OLDNAMES), with
  /SUBSYSTEM:WINDOWS /BASE:0x400000 /INCREMENTAL:NO /OPT:REF
  /NODEFAULTLIB:LIBC   (the /ML victor and zlib objects ask for LIBC)
No /ENTRY: LINK's default for a Windows subsystem is the CRT's
WinMainCRTStartup, and naming it would pull wincrt0.obj ahead of the rest.

An editor image links with its own retail line the same way: the image's
objects in retail object order, the units a `library` key archives, and the
library line, flags and library paths of its reviewed
config/retail/<image>/link-line.tsv (docs/reference/editor-link.md), and its
resource script (homm3.build.resources.SCRIPTS) once the file exists; it
imports no vendor DLLs. Each image writes its
candidate to `candidate()`: build/exe/HEROES3.candidate.EXE for the game,
build/<image>/exe/<image>.candidate.exe for another image.

`--study` keeps the layout study of images without a retail line and of
experiments: objects in name order, /OPT:NOREF /OPT:NOICF (every COMDAT
kept, so the map is complete) and /NODEFAULTLIB with explicit libraries.

The candidate is LINK's output. The pinned GOG image also carries edits
made after linking (config/retail/post-link-edits.tsv, homm3.core.post_link);
`--post-link` applies them to the existing candidate, writes
build/exe/HEROES3.shipped.EXE and prints whether it equals the pinned exe.

Run inside `nix develop .#build`:
    homm3 link [-- <extra link flags>]
    homm3 link --study --order ORDER.txt
    homm3 link --stock-order
    homm3 link --stock-order --post-link
    homm3 link --post-link
"""
from __future__ import annotations

import argparse
import hashlib
import os
import re
import shutil
import signal
import struct
import subprocess
import sys
import tempfile
from dataclasses import dataclass, field
from pathlib import Path

from homm3.core.cc_wrap import (HOMM3_DIR, anchor_wine_prefix, ensure_wineserver,
                                find_ci, msvc_dir, winepath_w)
from homm3.core.images import path as _image_path


def die(msg: str) -> None:
    print(f"[link] ERROR: {msg}", file=sys.stderr)
    sys.exit(1)


def run_wine(cmd: list, cwd, env: dict | None = None):
    """Run a wine command hang-proof; return (output, rc). Mirrors cc_wrap:
    wine can leave a finished-but-unreaped grandchild holding stdio open, so log
    to a temp FILE (no pipe to block on), own process group, bounded wait."""
    timeout = float(os.environ.get("HOMM3_LINK_TIMEOUT", "300"))
    with tempfile.TemporaryFile() as logf:
        proc = subprocess.Popen(cmd, cwd=str(cwd), stdin=subprocess.DEVNULL,
                                stdout=logf, stderr=subprocess.STDOUT,
                                start_new_session=True, env=env)
        try:
            proc.wait(timeout=timeout)
            rc = proc.returncode
        except subprocess.TimeoutExpired:
            try:
                os.killpg(os.getpgid(proc.pid), signal.SIGKILL)
            except (ProcessLookupError, PermissionError):
                pass
            proc.wait()
            rc = 124
        logf.seek(0)
        return logf.read().decode("latin1", "replace"), rc


#: The retail library line, before the objects' default libraries. Retail
#: import descriptors are LINK's pull order, one library after another:
#: VERSION, WINMM, mss32, smackw32, DDRAW, WSOCK32, KERNEL32, USER32, GDI32,
#: ADVAPI32, SHELL32, ole32, binkw32, IFC20 (config/retail facts in
#: docs/reference/executable-libraries.md). KERNEL32 through ole32 follow
#: the VC6 AppWizard line (kernel32 user32 gdi32 winspool comdlg32 advapi32
#: shell32 ole32 oleaut32 uuid odbc32 odbccp32); the game's own libraries
#: surround it. GUID_NULL is UUID.LIB's and the DirectPlay identifiers
#: DXGUID.LIB's.
#:
#: victor.lib and zlib.lib come LAST, as the library projects the game
#: depends on (the editors' lines end the same way: nafxcw, version, then
#: victor, zlib, Libraries). Three retail facts, each read from the image:
#: - `.text` holds the 26 import thunks of VERSION, DDRAW, WSOCK32 and IFC20
#:   (0x6034f0..0x60358b) between the last object (winmgr) and victor's
#:   first member (0x603590), zlib's behind it (0x604830): plain `.text` is
#:   member load order, so every import library was searched before victor.
#: - the hint/name area (member load order as well) has one run per DLL in
#:   line order, then a second KERNEL32 run and a second GDI32 run: the
#:   imports only victor's members reference (GlobalFree, GlobalUnlock,
#:   GlobalHandle, IsBadReadPtr, _lclose, _lread, _llseek, OpenFile;
#:   DeleteObject, DeleteDC, SelectObject, CreateCompatibleDC) are in those
#:   second runs, KERNEL32's ahead of LIBCMT's and LIBCPMT's own: victor
#:   loaded after KERNEL32.LIB and GDI32.LIB had been searched once and
#:   before the default libraries.
#: - a relink of the same objects with the two libraries moved to the end
#:   takes the `imports` region from 257 to 228 and the import pull order
#:   from 227 to 241 of retail's 264 names in sequence.
RETAIL_LIBRARIES = [
    "version.lib", "winmm.lib", "mss32.lib", "smackw32.lib", "ddraw.lib",
    "wsock32.lib",
    "kernel32.lib", "user32.lib", "gdi32.lib", "winspool.lib", "comdlg32.lib",
    "advapi32.lib", "shell32.lib", "ole32.lib", "oleaut32.lib", "uuid.lib",
    "odbc32.lib", "odbccp32.lib",
    "binkw32.lib", "ifc20.lib", "dxguid.lib",
    "victor.lib", "zlib.lib",
]

#: Retail links LIBCMT only; the /ML victor and zlib objects name LIBC.
RETAIL_FLAGS = ["/OPT:REF", "/NODEFAULTLIB:LIBC"]

#: An editor image's reviewed retail line (relative to config/retail/<image>).
LINE_TABLE = "link-line.tsv"
_LINE_KINDS = ("library", "flag", "libpath", "merge")


@dataclass
class LinkLine:
    """One image's retail link line: the libraries after the objects (before
    their default libraries), the flags, the directories LINK searches before
    the toolchain's lib/, the archives that also hold another archive's
    members ({archive: [merged archive, ...]}, file names), and whether the
    image links the game's resource script and vendor import libraries."""
    libraries: list[str]
    flags: list[str]
    libpaths: list[str] = field(default_factory=list)
    merges: dict[str, list[str]] = field(default_factory=dict)
    resources: bool = False
    vendor: bool = False


def read_line(path: Path) -> LinkLine:
    """An image's link-line.tsv: `kind  value  evidence` rows in line order;
    `library` and `libpath` values keep their order, every row needs its
    evidence, a `libpath` names a directory relative to the checkout, and a
    `merge` row `A.lib B.lib` archives B's members into A after A's own."""
    from homm3.core.tsv import read as read_tsv
    line = LinkLine([], [])
    for row in read_tsv(path)[2]:
        kind, value = row["kind"], row["value"].strip()
        if kind not in _LINE_KINDS:
            raise ValueError(f"{path.name}: unknown kind {kind!r}")
        if not value or not row.get("evidence", "").strip():
            raise ValueError(f"{path.name}: {kind} row needs a value and its evidence")
        if kind == "merge":
            archive, *merged = value.split()
            if not merged:
                raise ValueError(f"{path.name}: merge {archive} names no archive to merge")
            line.merges.setdefault(archive, []).extend(merged)
            continue
        {"library": line.libraries, "flag": line.flags, "libpath": line.libpaths}[kind].append(value)
    return line


def retail_line(image: str | None = None) -> LinkLine | None:
    """The selected image's retail link line; None for an image without a
    reviewed config/retail/<image>/link-line.tsv (a layout study)."""
    from homm3.core.images import DEFAULT_IMAGE
    key = image or os.environ.get("HOMM3_IMAGE") or DEFAULT_IMAGE
    if key == DEFAULT_IMAGE:
        return LinkLine(list(RETAIL_LIBRARIES), list(RETAIL_FLAGS), resources=True, vendor=True)
    table = HOMM3_DIR / _image_path("config/retail", key) / LINE_TABLE
    if not table.is_file():
        return None
    from homm3.build.resources import SCRIPTS
    line = read_line(table)
    # an editor links its resource script once it has one
    line.resources = key in SCRIPTS and (HOMM3_DIR / SCRIPTS[key]).is_file()
    return line


def candidate(image: str | None = None) -> str:
    """The checkout-relative path of an image's linked candidate."""
    from homm3.core.images import DEFAULT_IMAGE
    key = image or os.environ.get("HOMM3_IMAGE") or DEFAULT_IMAGE
    if key == DEFAULT_IMAGE:
        return "build/exe/HEROES3.candidate.EXE"
    return _image_path(f"build/exe/{key}.candidate.exe", key)


def retail_clock() -> dict[str, str]:
    """The environment that runs LINK with its clock frozen at retail's
    TimeDateStamp (0x39b83835, 2000-09-08 00:52:05 UTC): libfaketime from
    the build shell. LINK stamps the header with CRT time(), which is UTC."""
    import datetime
    from homm3.core.common import load_image
    library = os.environ.get("HOMM3_FAKETIME_LIB")
    if not library or not Path(library).is_file():
        die("HOMM3_FAKETIME_LIB unset - run inside `nix develop .#build`")
    data = load_image()[0].data
    pe = struct.unpack_from("<I", data, 0x3C)[0]
    stamp = struct.unpack_from("<I", data, pe + 8)[0]
    at = datetime.datetime.fromtimestamp(stamp, datetime.timezone.utc)
    return {**os.environ, "LD_PRELOAD": library, "TZ": "UTC",
            "FAKETIME": at.strftime("%Y-%m-%d %H:%M:%S"),
            "FAKETIME_DONT_FAKE_MONOTONIC": "1"}


#: LINK sorts each DLL's import thunks with its C runtime's qsort, so the
#: runtime decides the IAT order within a DLL. Wine's builtin msvcrt and the
#: Windows runtime pick different pivots; retail was linked on Windows. The
#: game links against the VC6 SP3 MSVCRT.DLL (6.00.8397) from the pinned SP3
#: media (config/project.toml [toolchain.linker_runtime]).
NATIVE_CRT_LINKER = "link-native-crt.exe"
#: The same with retail's fold survivors stated (homm3.build.icf_order).
ICF_LINKER = "link-icf.exe"
#: Per image: the fold survivors the link states (homm3.build.icf_order).
ICF_SURVIVORS = "config/retail/icf-survivors.tsv"


def _wine_server_of(prefix: Path) -> None:
    """Stop the wineserver of `prefix` so the next one maps the runtime."""
    server = shutil.which("wineserver")
    if server:
        subprocess.run([server, "-k"], env={**os.environ, "WINEPREFIX": str(prefix)},
                       check=False, stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL,
                       stderr=subprocess.DEVNULL)


def linker_runtime() -> Path:
    """The pinned native MSVCRT.DLL, staged in build/linker-runtime/ from the
    pinned VC6 SP3 media and hash-checked."""
    import hashlib
    from homm3.core.project import Project
    spec = Project(HOMM3_DIR).specification.get("toolchain", {}).get("linker_runtime", {})
    if not spec:
        die("config/project.toml has no [toolchain.linker_runtime]")
    staged = HOMM3_DIR / "build/linker-runtime/MSVCRT.DLL"

    def pinned(path: Path) -> bool:
        return path.is_file() and hashlib.sha256(path.read_bytes()).hexdigest() == spec["sha256"]

    if pinned(staged):
        return staged
    media = Path(os.environ.get("HOMM3_SP3_MEDIA") or HOMM3_DIR / spec["media"]).resolve()
    if not media.is_dir():
        from homm3.init.vc6_rtm import _main_worktree
        main = _main_worktree()
        if main is not None:
            media = (main / spec["media"]).resolve()
    staged.parent.mkdir(parents=True, exist_ok=True)
    from homm3.worktree import LINKER_RUNTIME, worktrees
    try:
        checkouts = [Path(entry["worktree"]) for entry in worktrees(HOMM3_DIR)]
    except (OSError, RuntimeError, subprocess.SubprocessError):
        checkouts = []
    for checkout in checkouts:          # another checkout staged it already
        if checkout.resolve() != HOMM3_DIR.resolve() and pinned(checkout / LINKER_RUNTIME):
            shutil.copyfile(checkout / LINKER_RUNTIME, staged)
            return staged
    for cab in sorted(media.glob("*.cab")):
        subprocess.run(["7z", "e", "-y", f"-o{staged.parent}", str(cab), spec["member"]],
                       check=False, stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL,
                       stderr=subprocess.DEVNULL)
        extracted = staged.parent / Path(spec["member"]).name
        if extracted.is_file() and pinned(extracted):
            extracted.replace(staged)
            return staged
    die(f"the pinned linker runtime ({spec['member']}, sha256 {spec['sha256']}) "
        f"is not in {media}; set HOMM3_SP3_MEDIA to the SP3 cab directory")


def _system_runtime(prefix: Path) -> Path:
    windows = prefix / "drive_c/windows"
    system = windows / "syswow64" if (windows / "syswow64").is_dir() else windows / "system32"
    return system / "msvcrt.dll"


_DARWIN_WINESERVER = r"wineserver(32|64)?"


def _darwin_server_env(data: bytes) -> dict[str, str]:
    """Read only the prefix and zone from a Darwin KERN_PROCARGS2 result."""
    # argc, executable path, NUL padding, argc arguments, environment.
    # An argument can itself look like an environment assignment.
    if len(data) < 4:
        raise ValueError("short wineserver process record")
    argc, = struct.unpack_from("=i", data)
    executable, end, rest = data[4:].partition(b"\0")
    if not end or not 0 < argc <= len(rest):
        raise ValueError("invalid wineserver process record")
    if not re.fullmatch(_DARWIN_WINESERVER, os.fsdecode(os.path.basename(executable))):
        return {}  # PID reused between discovery and the sysctl.
    fields = rest.lstrip(b"\0").split(b"\0", argc)
    if len(fields) != argc + 1:
        raise ValueError("truncated wineserver arguments")
    env = {}
    for entry in fields[-1].split(b"\0"):
        if not entry:
            break
        key, sep, value = entry.partition(b"=")
        if sep and key in (b"WINEPREFIX", b"TZ"):
            env[key.decode("ascii")] = os.fsdecode(value)
    return env


def _darwin_server_pids() -> list[int]:
    # Ask for PIDs only. macOS ps cannot delimit environment values with spaces.
    found = subprocess.run(["/usr/bin/pgrep", "-u", str(os.geteuid()), "-x",
                            _DARWIN_WINESERVER], stdout=subprocess.PIPE)
    if found.returncode == 1:  # no matching process
        return []
    found.check_returncode()
    return [int(pid) for pid in found.stdout.split()]


def _darwin_server_zones(prefix: Path) -> list[str | None]:
    import ctypes
    import errno

    pids = _darwin_server_pids()
    if not pids:
        return []
    libc = ctypes.CDLL(None, use_errno=True)
    buf = ctypes.create_string_buffer(os.sysconf("SC_ARG_MAX"))
    selected = prefix.resolve()
    zones = []
    for pid in pids:
        mib = (ctypes.c_int * 3)(1, 49, pid)  # CTL_KERN, KERN_PROCARGS2
        size = ctypes.c_size_t(len(buf))
        if libc.sysctl(mib, 3, buf, ctypes.byref(size), None, 0):
            error = ctypes.get_errno()
            # Darwin can also return EPERM for a PID that just exited.
            if error == errno.ESRCH or pid not in _darwin_server_pids():
                continue
            raise OSError(error, "cannot inspect wineserver time zone")
        env = _darwin_server_env(buf[:size.value])
        if env.get("WINEPREFIX") and Path(env["WINEPREFIX"]).resolve() == selected:
            zones.append(env.get("TZ"))
    return zones


def _server_zones(prefix: Path) -> list[str | None]:
    """The TZ of every running wineserver of `prefix`."""
    if sys.platform == "darwin":
        return _darwin_server_zones(prefix)

    zones = []
    for proc in Path("/proc").iterdir():
        if not proc.name.isdigit():
            continue
        try:
            if not (proc / "exe").resolve().name.startswith("wineserver"):
                continue
            environ = dict(item.split("=", 1) for item in
                           (proc / "environ").read_bytes().decode("latin-1").split("\0")
                           if "=" in item)
        except OSError:
            continue
        if Path(environ.get("WINEPREFIX", "")).resolve() == prefix.resolve():
            zones.append(environ.get("TZ"))
    return zones


def utc_wineserver(prefix: Path) -> None:
    """Make the prefix's wineserver run in UTC: the native runtime's time()
    converts LINK's clock through the server's zone, and the header
    TimeDateStamp must be retail's UTC value."""
    if any(zone != "UTC" for zone in _server_zones(prefix)):
        _wine_server_of(prefix)
    server = shutil.which("wineserver")
    if server:
        subprocess.run([server, "-p60"], env={**os.environ, "WINEPREFIX": str(prefix), "TZ": "UTC"},
                       check=False, stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL,
                       stderr=subprocess.DEVNULL)


def install_linker_runtime(prefix: Path, runtime: Path) -> None:
    """Put the native runtime in the prefix's 32-bit system directory,
    restarting its wineserver when the file changes."""
    import filecmp
    target = _system_runtime(prefix)
    if not (target.is_file() and filecmp.cmp(target, runtime, shallow=False)):
        _wine_server_of(prefix)
        shutil.copyfile(runtime, target)


def runtime_intact() -> bool:
    """True while the prefix still holds the pinned native runtime."""
    import filecmp
    prefix = Path(os.environ.get("WINEPREFIX") or HOMM3_DIR / "build/wineprefix")
    target = _system_runtime(prefix)
    return target.is_file() and filecmp.cmp(target, linker_runtime(), shallow=False)


def native_crt_linker(link: Path, icf_survivors: bool = False) -> Path:
    """A copy of LINK.EXE that loads the pinned native MSVCRT.DLL; with
    `icf_survivors`, LINK.EXE's bytes with the ICF tie-break of
    `homm3.build.icf_order` (a copy of its own name).

    MSVCRT is a KnownDLL, so wine loads it from the prefix's 32-bit system
    directory: the native file goes there and a Wine AppDefaults override
    selects it for NATIVE_CRT_LINKER alone; every other program keeps the
    builtin runtime. The wineserver maps KnownDLLs when it starts, so it is
    restarted when the file changes (the prefix is this worktree's own).
    """
    import filecmp
    runtime = linker_runtime()
    prefix = Path(os.environ.get("WINEPREFIX") or HOMM3_DIR / "build/wineprefix")
    folder = HOMM3_DIR / "build/exe/native-crt"
    folder.mkdir(parents=True, exist_ok=True)
    for path in link.parent.iterdir():
        if path.name.lower() in ("mspdb60.dll", "msobj10.dll", "msdis110.dll", "cvtres.exe"):
            copy = folder / path.name
            if not (copy.is_file() and filecmp.cmp(copy, path, shallow=False)):
                shutil.copyfile(path, copy)
    name = ICF_LINKER if icf_survivors else NATIVE_CRT_LINKER
    body = link.read_bytes()
    if icf_survivors:
        from homm3.build.icf_order import patch_linker
        body = patch_linker(body)
    copy = folder / name
    if not (copy.is_file() and copy.read_bytes() == body):
        copy.write_bytes(body)
    key = rf"HKEY_CURRENT_USER\Software\Wine\AppDefaults\{name}\DllOverrides"
    output, _rc = run_wine(["wine", "reg", "query", key, "/v", "msvcrt"], folder)
    if "native" not in output:
        run_wine(["wine", "reg", "add", key, "/v", "msvcrt", "/d", "native", "/f"], folder)
    # Install the runtime last: starting a wine process can update the prefix
    # and restore wine's placeholder.
    install_linker_runtime(prefix, runtime)
    utc_wineserver(prefix)
    return copy


#: The directory, beside the candidate, of the vendor import libraries the
#: game link builds (homm3.build.import_libraries).
VENDOR_IMPORTS = "imports"


def link_options(base: str) -> list[str]:
    """The options of every link besides its output names: retail's
    subsystem and image base, and no incremental link."""
    return ["/NOLOGO", "/SUBSYSTEM:WINDOWS", f"/BASE:{base}", "/INCREMENTAL:NO"]


def game_objects(objs_dir: Path | None = None) -> tuple[dict[str, Path], dict[str, list[str]]]:
    """({unit: object} linked as objects, {library: [units]} archived), in
    manifest order; a unit's `library` key names its archive. Reads the
    selected image's manifest at call time."""
    from homm3 import manifest
    objs_dir = Path(objs_dir or _image_path("build/objdiff/base"))
    objects: dict[str, Path] = {}
    libraries: dict[str, list[str]] = {}
    for unit in manifest.units(HOMM3_DIR / _image_path("config/units.toml")):
        name = unit["unit"]
        if unit.get("library"):
            libraries.setdefault(unit["library"], []).append(name)
        else:
            objects[name] = objs_dir / f"{name}.obj"
    return objects, libraries


def build_library(link: Path, library: Path, members: list[Path], cwd: Path) -> None:
    """Archive `members` (in order) into `library` with the pinned LIB."""
    library.unlink(missing_ok=True)
    rsp = library.with_suffix(".lib.rsp")
    rsp.write_text("\n".join(["/NOLOGO", f'/OUT:"{winepath_w(library)}"',
                               *[f'"{winepath_w(m)}"' for m in members]]) + "\n")
    # `-lib` must be LINK's first argument; in a response file it is an option.
    output, rc = run_wine(["wine", str(link), "-lib", f"@{winepath_w(rsp)}"], cwd)
    if rc or not library.is_file():
        die(f"LIB failed for {library.name} (exit {rc}):\n{output.strip()}")


def retail_inputs(out_dir: Path, link: Path, objs_dir: Path | None = None,
                  merges: dict[str, list[str]] | None = None) -> tuple[list[Path], list[Path]]:
    """(objects in retail order, archived libraries) of an image's link; an
    archive named in `merges` also holds the merged archives' members, after
    its own (a library project that depends on another)."""
    from homm3.build import link_order
    objects, libraries = game_objects(objs_dir)
    missing = [str(p) for p in objects.values() if not p.is_file()]
    if missing:
        die("missing objects: " + ", ".join(missing[:5]))
    units, _how = link_order.order(objects)
    objs_dir = Path(objs_dir or _image_path("build/objdiff/base"))
    ordered: dict[str, list[Path]] = {}
    for name, members in libraries.items():
        paths = {unit: objs_dir / f"{unit}.obj" for unit in members}
        keys = link_order.unit_keys(paths)
        ordered[f"{name}.lib".lower()] = [paths[u] for u in sorted(
            members, key=lambda unit: keys.get(unit, (1 << 32,))[0])]
    merged = {archive.lower(): [m.lower() for m in more] for archive, more in (merges or {}).items()}
    for archive, more in merged.items():
        unknown = [name for name in [archive, *more] if name not in ordered]
        if unknown:
            die(f"merge {archive}: no archived units for {', '.join(unknown)}")
    archives = []
    for name, members in libraries.items():
        library = out_dir / f"{name}.lib"
        inputs = ordered[library.name.lower()] + [path for other in merged.get(
            library.name.lower(), ()) for path in ordered[other]]
        build_library(link, library, inputs, out_dir)
        archives.append(library)
    return [objects[u] for u in units], archives


def collect_objs(args) -> list:
    """Resolve the obj list + their link ORDER. Priority:
       --order FILE  (one obj stem or path per line; blank/`#` ignored) - the
                     order is significant, this is how we test a hypothesised
                     retail link order;
       --obj ...     explicit paths, in the given order;
       --objs-dir    every *.obj in the dir, sorted by name (stable default).
    """
    objs_dir = Path(args.objs_dir)
    if args.order:
        objs = []
        for line in Path(args.order).read_text().splitlines():
            stem = line.strip()
            if not stem or stem.startswith("#"):
                continue
            path = Path(stem)
            if not path.suffix:
                path = objs_dir / f"{stem}.obj"
            if not path.exists():
                die(f"order entry not found: {stem} ({path})")
            objs.append(path)
        return objs
    if args.obj:
        return [Path(o) for o in args.obj]
    if not objs_dir.is_dir():
        die(f"--objs-dir not found: {objs_dir}")
    return sorted(objs_dir.glob("*.obj"))


def unresolved_symbols(output: str) -> list[str]:
    """Keep LINK's decorated identity, not the first word of its display name."""
    names = set()
    for line in output.splitlines():
        if "unresolved external symbol " not in line:
            continue
        name = line.split("unresolved external symbol ", 1)[1].strip()
        # C++ diagnostics print: "return type readable signature" (?decorated).
        decorated = re.search(r'\s\(([^\s]+)\)$', name)
        names.add(decorated[1] if decorated else name)
    return sorted(names)


def link_succeeded(output: str, rc: int, exists: bool) -> bool:
    return (exists and rc == 0 and not unresolved_symbols(output)
            and not re.search(r"\bLNK(?:2005|4006|4088)\b", output))


def shipped(out: Path) -> Path:
    """Where `--post-link` writes the shipped image made from candidate `out`."""
    return out.with_name(out.name.replace(".candidate", ".shipped", 1)
                         if ".candidate" in out.name else out.stem + ".shipped" + out.suffix)


def post_link_step(out: Path, *, strict: bool = False) -> int:
    """LINK's candidate -> the shipped image (homm3.core.post_link.apply),
    with a one-line verdict against the pinned exe."""
    from homm3.core import common, post_link
    if not out.is_file():
        die(f"{out}: no candidate; link first (`ninja candidate`)")
    image, findings = post_link.apply(out.read_bytes(), post_link.read_edits())
    target = shipped(out)
    pinned = common.resolve_exe().read_bytes()
    if strict:
        from homm3.compare.canonicalize import _atomic_write
        if target.is_symlink() or target.resolve() == common.resolve_exe().resolve():
            die(f"not a private shipped image: {target}")
        if image == pinned and not findings:
            _atomic_write(target, image)
    else:
        target.write_bytes(image)
    shown = target.relative_to(HOMM3_DIR) if target.is_relative_to(HOMM3_DIR) else target
    if image == pinned and not (strict and findings):
        print(f"[post-link] {shown} EQUALS the pinned {common.BUILD_EXE.name}")
    else:
        runs = post_link.first_differences(image, pinned)
        print(f"[post-link] {shown} differs from the pinned {common.BUILD_EXE.name}: "
              f"first at {', '.join(runs)}; {len(findings)} edit row(s) without "
              "LINK's bytes")
    for finding in findings[:8]:
        print(f"[post-link]   {finding}")
    return int(strict and (image != pinned or bool(findings)))


def _check_stock_image(out: Path) -> bool:
    """Compare LINK's actual output before applying any release edits."""
    from homm3.core import common, post_link
    original = common.load_image()[0].data
    expected, findings = post_link.linked_view(original, post_link.read_edits())
    if findings:
        die(f"the original link image could not be established: {findings[0]}")
    if not out.is_file():
        die(f"no stock link output at {out}")
    data = out.read_bytes()
    if data != expected:
        count = abs(len(data) - len(expected)) + sum(a != b for a, b in zip(data, expected))
        print(f"[stock-order] {count:,} bytes differ from the original link", file=sys.stderr)
        return False
    print(f"[stock-order] all {len(data):,} bytes match the original link "
          f"(SHA-256 {hashlib.sha256(data).hexdigest()})")
    return True


def _stock_outputs(out: Path, mapf: Path, base: Path, linker: Path, retail: Path,
                   *, extra_inputs=()) -> None:
    """Keep both passes and their maps separate from the user's inputs."""
    folder = out.parent / (out.stem + ".order")
    if any(p.is_symlink() for p in (out.parent, folder, folder / "inputs", folder / "ordered")):
        raise ValueError("stock object staging directories must not be symlinks")
    if out.suffix.lower() != ".exe" or mapf.suffix.lower() != ".map":
        raise ValueError("stock link outputs must be an .exe and a .map")
    first = folder / "first.exe"
    outputs = [out, mapf, shipped(out), first, first.with_suffix(".map")]
    for image in (out, first):
        outputs.extend(image.with_suffix(ext)
                       for ext in (".objs.rsp", ".link.log", ".unresolved.txt"))
    if any(p.is_symlink() for p in outputs):
        raise ValueError("stock link outputs must not be symlinks")
    protected = {retail.resolve(), linker.resolve(), *(Path(p).resolve() for p in extra_inputs)}
    roots = (base.resolve(), linker.resolve().parent.parent,
             (HOMM3_DIR / "build/exe/native-crt").resolve(), (HOMM3_DIR / "config").resolve())
    if len({p.resolve() for p in outputs}) != len(outputs):
        raise ValueError("stock link outputs overlap")
    for path in outputs:
        resolved = path.resolve()
        if resolved in protected or any(resolved.is_relative_to(root) for root in roots):
            raise ValueError(f"{path} would overwrite a link input")


def _invoke(linker: Path, out: Path, mapf: Path, options: list[str], objs: list[Path],
            libraries: list[str], *, study: bool = False) -> int:
    """Run one link, retaining its inputs, map and diagnostics together."""
    out.parent.mkdir(parents=True, exist_ok=True)
    for path in (out, mapf):
        path.unlink(missing_ok=True)
    lines = [f'/OUT:"{winepath_w(out)}"', f'/MAP:"{winepath_w(mapf)}"', *options]
    lines += [f'"{winepath_w(o.absolute())}"' for o in objs]
    lines += [f'"{winepath_w(Path(lib)) if os.path.exists(lib) else lib}"'
              for lib in libraries]
    rsp = out.with_suffix(".objs.rsp")
    rsp.write_text("\n".join(lines) + "\n")
    output, rc = run_wine(["wine", str(linker), f"@{winepath_w(rsp)}"],
                          out.parent, env=None if study else retail_clock())
    if not study and not runtime_intact():
        die("wine replaced the native linker runtime during the link; relink")
    log = out.with_suffix(".link.log")
    log.write_text(output)
    unresolved = unresolved_symbols(output)
    punch = out.with_suffix(".unresolved.txt")
    punch.write_text("\n".join(unresolved) + ("\n" if unresolved else ""))
    if not link_succeeded(output, rc, out.exists()):
        sys.stderr.write(f"[link] FAILED: {out} (link exit {rc}; see {log.name})\n")
        sys.stderr.write("\n".join(output.strip().splitlines()[-20:]) + "\n")
        return rc or 1
    warns = sum(1 for ln in output.splitlines() if "LNK4006" in ln)
    print(f"[link] {len(unresolved)} unresolved externals -> {punch.name}, "
          f"{warns} dup-symbol warnings")
    return 0


def _stock_link(linker, out, mapf, options, objs, libraries, base, receipts, survivors):
    """Observe stock ICF, then order its survivors with the very same LINK."""
    from homm3.build import icf_order, stock_order
    from homm3.core.project import Project
    from homm3.vc6 import _toolchain

    digest = hashlib.sha256(linker.read_bytes()).hexdigest()
    if digest != _toolchain.PINNED["LINK.EXE"][0]:
        raise ValueError("stock LINK copy differs from the pinned VC6 SP3 executable")
    print(f"[stock-order] LINK.EXE SHA-256 {digest}")
    folder = out.parent / (out.stem + ".order")
    first = folder / "first.exe"
    if not any(flag.upper() == "/VERBOSE" for flag in options):
        options = [*options, "/VERBOSE"]
    inputs, moves = stock_order.read_moves(HOMM3_DIR / "config/retail/stock-order.tsv", objs)
    objs = stock_order.prepare(objs, inputs, folder / "inputs")
    rc = _invoke(linker, first, first.with_suffix(".map"), options, objs, libraries)
    if rc:
        return rc
    objs, order = stock_order.ordered_inputs(
        objs, first, icf_order.read_table(survivors), inputs, moves, folder / "ordered")
    ordered = [*options, f'/ORDER:@"{winepath_w(order)}"']
    complete = False
    try:
        rc = _invoke(linker, out, mapf, ordered, objs, libraries)
        if rc:
            return rc
        if not mapf.is_file() or not mapf.stat().st_size:
            raise ValueError(f"stock link produced no map at {mapf}")
        if stock_order.checked_inputs(Project(HOMM3_DIR), base) != receipts:
            raise ValueError("stock link inputs changed while linking")
        complete = True
        return 0
    finally:
        # An interrupted or unverified link must not feed --post-link.
        if not complete:
            out.unlink(missing_ok=True)


def main(argv: list[str] | None = None) -> int:
    from homm3.core.images import DEFAULT_IMAGE, IMAGE_ENV
    ap = argparse.ArgumentParser(description="VC6 link.exe wrapper (candidate link).")
    ap.add_argument("--out", help="output path (defaults to the image's candidate)")
    ap.add_argument("--map", dest="mapfile", default=None,
                    help="map path (default: <out> with .map suffix).")
    ap.add_argument("--objs-dir", default=_image_path("build/objdiff/base"))
    ap.add_argument("--stock-icf", action="store_true",
                    help="use unmodified LINK and unmarked inputs on the retail line")
    ap.add_argument("--stock-order", action="store_true",
                    help="Complete game: use unmodified LINK and the reviewed /ORDER layout")
    ap.add_argument("--probe-layout", type=Path, metavar="FILE",
                    help="diagnostic only: try .text and .bss order on object copies "
                         "(docs/reference/link-layout.md)")
    ap.add_argument("--study", action="store_true",
                    help="the layout study: name order (or --order/--obj), "
                         "/OPT:NOREF /OPT:NOICF, /NODEFAULTLIB + explicit libraries")
    ap.add_argument("--obj", action="append", help="explicit obj (repeatable; study).")
    ap.add_argument("--order", help="file listing obj stems/paths in link order (study).")
    ap.add_argument("--lib", action="append", default=[],
                    help="extra import/static lib to pass to link (repeatable).")
    ap.add_argument("--base", default=None, help="image base (/BASE).")
    ap.add_argument("--opt-ref", dest="keep_all", action="store_false", default=True,
                    help="study: let the linker strip/fold unreferenced COMDATs.")
    ap.add_argument("--post-link", action="store_true",
                    help="do not link: make the shipped image out of the existing "
                         "candidate (--out) by applying config/retail/post-link-edits.tsv "
                         "and compare it with the pinned exe.")
    ap.add_argument("flags", nargs=argparse.REMAINDER,
                    help="extra link flags after `--`.")
    args = ap.parse_args(argv)
    if args.stock_order:
        if os.environ.get(IMAGE_ENV, DEFAULT_IMAGE) != DEFAULT_IMAGE:
            ap.error("--stock-order is available for the Complete game only")
        if args.probe_layout or args.study or args.order or args.obj or args.stock_icf:
            ap.error("--stock-order requires the retail link line without a layout probe")
    default_output = args.out is None
    if default_output:
        target = HOMM3_DIR / candidate()
        if args.stock_order:
            target = target.parent / "stock-order" / target.name
        elif args.probe_layout or args.stock_icf:
            folder = "probe" if args.probe_layout else "stock"
            if args.probe_layout and args.stock_icf:
                folder = "probe-stock"
            target = target.parent / folder / target.name
        args.out = str(target)
    if args.post_link:
        if args.stock_order and not _check_stock_image(Path(args.out)):
            return 1
        return post_link_step(Path(args.out), strict=args.stock_order)
    extra = args.flags[1:] if args.flags and args.flags[0] == "--" else args.flags
    if any(re.match(r"^[-/]force(?:[:=]|$)", flag, re.I) for flag in extra):
        ap.error("/FORCE is unsupported: the game must link without unresolved or duplicate symbols")
    if args.stock_order and any(re.match(r"^(?:@|[-/](?:order|out|map)(?:[:=]|$))", flag, re.I)
                                for flag in extra):
        ap.error("--stock-order supplies its own response file, outputs and /ORDER")
    # An image without a reviewed retail line, and explicit object lists,
    # stay layout studies.
    try:
        line = retail_line()
    except (ValueError, OSError) as exc:
        die(f"retail link line: {exc}")
    study = bool(args.study or args.order or args.obj or line is None)
    if study and (args.probe_layout or args.stock_icf or args.stock_order):
        ap.error("--probe-layout, --stock-icf and --stock-order require the retail link line")
    if args.base is None:
        from homm3.core import common
        args.base = hex(common.load_image()[0].image_base)

    if shutil.which("wine") is None:
        die("wine not found - run inside `nix develop .#build`.")
    msvc = msvc_dir()
    if args.stock_order:
        from homm3.vc6 import _toolchain
        link = _toolchain.resolve("LINK.EXE")
    else:
        link = find_ci(msvc / "bin", "link.exe")
    if not link:
        die(f"link.exe not found under {msvc}/bin - run `homm3 init` first.")
    anchor_wine_prefix(root=HOMM3_DIR)

    out = Path(args.out).absolute()
    mapf = Path(args.mapfile).absolute() if args.mapfile else out.with_suffix(".map")
    out.parent.mkdir(parents=True, exist_ok=True)
    if args.stock_order:
        from homm3.build import stock_order
        from homm3.core import common
        from homm3.core.project import Project
        base = Path(args.objs_dir).resolve()
        try:
            _stock_outputs(out, mapf, base, link, common.resolve_exe(), extra_inputs=args.lib)
            if default_output:
                # Never consume a previous success after a failed discovery.
                for path in (out, shipped(out)):
                    path.unlink(missing_ok=True)
                if not args.mapfile:
                    mapf.unlink(missing_ok=True)
            receipts = stock_order.checked_inputs(Project(HOMM3_DIR), base)
        except (ValueError, OSError) as exc:
            die(f"stock order: {exc}")
    os.environ.setdefault("WINEDEBUG", "fixme-all,err-kerberos")
    ensure_wineserver()

    vendor = {}
    if os.environ.get(IMAGE_ENV, DEFAULT_IMAGE) == DEFAULT_IMAGE:
        from homm3.build.import_libraries import build_vendor_libraries
        from homm3.core.common import load_image
        vendor = {path.name.lower(): path for path in build_vendor_libraries(
            load_image()[0].data, out.parent / VENDOR_IMPORTS)}

    rsp_lines = link_options(args.base)
    if study:
        objs = collect_objs(args)
        if not objs:
            die("no objects to link.")
        libraries = list(args.lib) + [str(p) for p in vendor.values()]
        for name in ("LIBCMT.LIB", "LIBCPMT.LIB", "KERNEL32.LIB", "USER32.LIB",
                     "GDI32.LIB", "ADVAPI32.LIB", "WINMM.LIB", "VERSION.LIB",
                     "WSOCK32.LIB", "DDRAW.LIB", "DINPUT.LIB", "DXGUID.LIB",
                     "UUID.LIB", "OLE32.LIB", "SHELL32.LIB", "OLDNAMES.LIB"):
            library = find_ci(msvc / "lib", name)
            if library is None:
                die(f"missing toolchain library {name}")
            libraries.append(str(library))
        rsp_lines += ["/NODEFAULTLIB", "/ENTRY:WinMainCRTStartup"]
        rsp_lines += ["/OPT:NOREF", "/OPT:NOICF"] if args.keep_all else ["/OPT:REF"]
    else:
        objs, archives = retail_inputs(out.parent, link, Path(args.objs_dir), line.merges)
        if args.probe_layout:
            from homm3.build.layout_probe import probe_inputs
            try:
                objs = probe_inputs(objs, args.probe_layout, out.parent / "probe-objects")
            except (ValueError, OSError) as exc:
                die(f"{args.probe_layout}: {exc}")
        built = {path.name.lower(): path for path in archives}
        searched = [HOMM3_DIR / folder for folder in line.libpaths] + [msvc / "lib"]
        libraries = list(args.lib)
        for name in line.libraries:
            library = built.get(name.lower()) or vendor.get(name.lower()) or next(
                (found for folder in searched for found in [find_ci(folder, name)] if found),
                None)
            if library is None:
                die(f"missing library {name}")
            libraries.append(str(library))
        rsp_lines += line.flags + [f'/LIBPATH:"{winepath_w(folder)}"' for folder in searched]
        if line.resources:
            from homm3.build import resources
            try:
                res = resources.compile_resources(
                    out=out.parent / f"{resources.SCRIPT.stem.lower()}.res")
            except (ValueError, OSError) as exc:
                die(f"resources: {exc}")
            objs = objs + [res]
    survivors = HOMM3_DIR / _image_path(ICF_SURVIVORS)
    icf_survivors = not (study or args.stock_icf or args.stock_order) and survivors.is_file()
    if icf_survivors:
        from homm3.build import icf_order
        marked = out.parent / "icf-marked"
        try:
            objs, libraries, search = icf_order.marked_inputs(
                objs, libraries, icf_order.read_table(survivors), marked, searched)
        except (ValueError, OSError) as exc:
            die(f"{survivors.relative_to(HOMM3_DIR)}: {exc}")
        if search:      # a marked default library: found ahead of the toolchain's
            rsp_lines.insert(1, f'/LIBPATH:"{winepath_w(marked)}"')
    rsp_lines += list(extra)
    linker = link if study else native_crt_linker(link, icf_survivors)
    if args.stock_order:
        try:
            rc = _stock_link(linker, out, mapf, rsp_lines, objs, libraries,
                             base, receipts, survivors)
        except (ValueError, OSError, struct.error, IndexError) as exc:
            die(f"stock order: {exc}")
    else:
        rc = _invoke(linker, out, mapf, rsp_lines, objs, libraries, study=study)
    if rc:
        return rc
    shown = out.relative_to(HOMM3_DIR) if out.is_relative_to(HOMM3_DIR) else out
    mode = "study" if study else "retail line"
    if not study:
        mode += ", stated ICF" if icf_survivors else ", stock ICF"
    if args.probe_layout:
        mode += ", diagnostic layout"
    if args.stock_order:
        mode += ", /ORDER"
    print(f"[link] {len(objs)} objs ({mode}) -> {shown} ({out.stat().st_size} B) + {mapf.name}")
    if args.stock_order and not _check_stock_image(out):
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())

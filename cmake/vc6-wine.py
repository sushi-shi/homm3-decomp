#!/usr/bin/env python3
"""vc6-wine.py - run a Visual C++ 6.0 tool under Wine for CMake on Linux.

    vc6-wine.py cl|link|lib|rc [arguments...]

cmake/vc6-wine.cmake writes one shim per tool into the build directory
(`cl`, `link`, `lib`, `rc`) that calls this file with the toolchain's
directories in the environment:

  VC6WINE_MSVC_DIR  the VC98 directory whose bin/ holds the tool;
  VC6WINE_INCLUDE   ;-separated directories for INCLUDE (headers, also the
                    resource compiler's search path);
  VC6WINE_LIB       ;-separated directories for LIB (the linker's search path).

The Windows tools cannot read Linux paths: an argument that is an absolute
Linux path, or an option followed by one (`/Fo/home/...`, `-I/nix/...`,
`/OUT:/tmp/...`, `@/.../link.rsp` and every such path inside the response
file), is rewritten to Wine's Z: drive, which maps the Linux root. Relative
paths need nothing: Wine starts the tool in the same directory.

Wine sometimes fails silently under load: a run that exits 0 without
writing its output, or fails without printing anything, is retried twice. Standard library only.
"""
from __future__ import annotations

import os
import re
import shlex
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

TOOLS = {"cl": "cl.exe", "link": "link.exe", "lib": "lib.exe", "rc": "rc.exe"}
_OPTION_PATH = re.compile(r"^((?:[-/][A-Za-z]+:?))(/.+)$")
_ROOTS = None
#: What Wine itself prints around a tool's own output.
_NOISE = re.compile(r"^(?:libEGL warning:|pci id for fd|MESA-LOADER:|[0-9a-f]{4}:(?:err|fixme|warn):|\s*$)")


def _roots() -> set[str]:
    """The top-level directories of the Linux root: a path starts with one."""
    global _ROOTS
    if _ROOTS is None:
        try:
            _ROOTS = {entry.name for entry in os.scandir("/") if entry.is_dir()}
        except OSError:
            _ROOTS = set()
    return _ROOTS


def _is_path(text: str) -> bool:
    parts = text.split("/")
    return (text.startswith("/") and len(parts) > 2 and parts[1] in _roots())


def windows(path: str) -> str:
    return "Z:" + path.replace("/", "\\")


def translate(argument: str) -> str:
    """One argument with its Linux path (if any) in Wine's spelling."""
    quoted = len(argument) > 1 and argument[0] == argument[-1] == '"'
    text = argument[1:-1] if quoted else argument
    if _is_path(text):
        text = windows(text)
    else:
        match = _OPTION_PATH.match(text)
        if match and _is_path(match[2]):
            text = match[1] + windows(match[2])
    return f'"{text}"' if quoted else text


def response_file(argument: str, scratch: list[Path]) -> str:
    """`@file`: a translated copy of the response file."""
    name = argument[1:]
    path = Path(name)
    try:
        text = path.read_text(encoding="latin-1")
    except OSError:
        return "@" + translate(name)
    tokens = re.findall(r'(?:[^\s"]+|"[^"]*")+', text)
    fd, filename = tempfile.mkstemp(prefix=".vc6wine-", suffix=".rsp",
                                    dir=path.parent if path.parent.is_dir() else None)
    os.close(fd)
    copy = Path(filename)
    copy.write_text("\n".join(translate(token) for token in tokens) + "\n",
                    encoding="latin-1")
    scratch.append(copy)
    return "@" + translate(str(copy.resolve()))


def outputs(tool: str, arguments: list[str]) -> list[Path]:
    """Files the tool must produce, where the command line names them."""
    found = []
    for argument in arguments:
        lower = argument.lower()
        if tool == "cl" and lower.startswith(("/fo", "-fo")) and not lower.endswith(("\\", "/")):
            found.append(argument[3:])
        elif tool in ("link", "lib") and lower.startswith(("/out:", "-out:")):
            found.append(argument[5:])
        elif tool == "rc" and lower.startswith(("/fo", "-fo")):
            found.append(argument[3:])
    return [Path(name.strip('"')) for name in found if name]


# VC6 uses the absolute source name in diagnostic strings. It also uses
# the name and compilation time when it names an anonymous namespace.
# The same spellings work from any checkout through the build's Wine prefix.
PROJECT = r"C:\Dev\Heroes 3 Exp 2"
SOURCE_NAMES = {'artifact.cpp': 'Artifact.cpp',
 'bitmap16.cpp': 'Bitmap16.cpp',
 'bitmap24.cpp': 'Bitmap24.cpp',
 'creaturetype.cpp': 'CreatureType.cpp',
 'cspriteframe.cpp': 'CSpriteFrame.cpp',
 'customcampaign.cpp': 'CustomCampaign.cpp',
 'font.cpp': 'Font.cpp',
 'forcefeedback.cpp': 'ForceFeedback.cpp',
 'gzinflatebuf.cpp': 'GzBuf.cpp',
 'herodefs.cpp': 'HeroDefs.cpp',
 'objecttype.cpp': 'ObjectType.cpp',
 'objnames.cpp': 'AdvObjectTypeTraits.cpp',
 'remote.cpp': 'Remote.cpp',
 'resourcemanager.cpp': 'ResourceManager.cpp',
 'rmg.cpp': 'random_map.cpp',
 'rmg_support.cpp': 'LinePlacement.cpp',
 'rmg_terrain.cpp': 'TerrainPlacement.cpp',
 'seerhut.cpp': 'SeersHut.cpp',
 'seerhuttext.cpp': 'seerhut.cpp',
 'singleselectionwindow.cpp': 'SingleSelectionWindow.cpp',
 'spelldefs.cpp': 'SpellDefs.cpp',
 'textresource.cpp': 'TextResource.cpp',
 'textscroller.cpp': 'text_scroller.cpp',
 'wingraph.cpp': 'WINGRAPH.CPP'}
BUILD_TIMES = {'artifact.cpp': '01:23:23',
 'creaturetype.cpp': '01:25:05',
 'forcefeedback.cpp': '01:26:05',
 'herodefs.cpp': '01:26:44',
 'objecttype.cpp': '01:27:51',
 'objnames.cpp': '01:22:55',
 'rmg.cpp': '01:28:34',
 'rmg_terrain.cpp': '01:31:05',
 'spelldefs.cpp': '01:29:48'}
INCLUDE_DIRS = {
    "game": r"C:\Program Files\Microsoft Visual Studio\VC98\INCLUDE",
    "msvc5.0": r"C:\Program Files\DevStudio\VC\INCLUDE",
    "msvc6-rtm": r"C:\Program Files\Microsoft Visual Studio RTM\VC98\INCLUDE",
}


def header_deps(source: Path, includes: list[Path]) -> list[Path]:
    """VC6 predates /showIncludes. Follow project includes on both sides of #if."""
    include = re.compile(rb'^\s*#\s*include\s*[<"]([^>"]+)[>"]', re.MULTILINE)
    entries = {}

    def lookup(folder: Path, name: str):
        # Wine accepts backslashes and mismatched case on Linux.
        for part in name.replace("\\", "/").split("/"):
            if part in (".", ".."):
                folder = folder if part == "." else folder.parent
                continue
            if folder not in entries:
                entries[folder] = ({p.name.lower(): p for p in folder.iterdir()}
                                   if folder.is_dir() else {})
            folder = entries[folder].get(part.lower())
            if folder is None:
                return None
        return folder if folder.is_file() else None

    seen = {source}
    pending = [source]
    while pending:
        parent = pending.pop()
        for item in include.findall(parent.read_bytes()):
            for folder in (parent.parent, *includes):
                path = lookup(folder, os.fsdecode(item))
                if path is not None:
                    if path not in seen:
                        seen.add(path)
                        pending.append(path)
                    break
    return sorted(seen - {source})


def depfile(obj: Path, args: list[str]) -> None:
    def escape(path: Path) -> str:
        return str(path).replace("$", "$$").replace(" ", "\\ ").replace("#", "\\#")

    roots = [Path(arg[2:]).resolve() for arg in args if arg.startswith(("-I", "/I"))]
    headers = header_deps(Path(args[-1]).resolve(), roots)
    Path(str(obj) + ".d").write_text(escape(obj) + ": " + " ".join(map(escape, headers)) + "\n")


def wine_run(command: list[str], env=None) -> tuple[int, str]:
    # The Wine server can outlive the tool and inherit its stdout.
    # Waiting for the pipe to close would block until the server exits.
    with tempfile.TemporaryFile() as log:
        run = subprocess.run(command, env=env, stdin=subprocess.DEVNULL,
                             stdout=log, stderr=subprocess.STDOUT)
        log.seek(0)
        return run.returncode, log.read().decode("latin-1", "replace")


def initialize(runtime: Path) -> int:
    """Set up a new private prefix. Only LINK uses the original Microsoft CRT."""
    def setup(*command: str) -> None:
        code, text = wine_run(list(command))
        if code:
            sys.exit(f"vc6-wine: {command[0]} failed ({code})\n{text}")

    prefix = Path(os.environ["WINEPREFIX"])
    marker = prefix / ".heroes3"
    if prefix.is_symlink() or prefix != Path.cwd() / "vc6-wine" / "prefix":
        sys.exit("vc6-wine: expected a private build directory")
    if prefix.exists() and not marker.is_file():
        sys.exit(f"vc6-wine: refusing to change an existing prefix at {prefix}")
    if not prefix.exists():
        prefix.mkdir()
        marker.touch()
    if not (prefix / "system.reg").is_file():
        setup("wineboot", "-i")
        setup("wineserver", "-w")

    # Wine loads the 32-bit system libraries from SysWOW64 on a 64-bit prefix.
    system = prefix / "drive_c/windows"
    target = system / ("syswow64" if (system / "syswow64").is_dir() else "system32")
    dll = target / "msvcrt.dll"
    if dll.is_symlink() or dll.stat().st_nlink != 1 or prefix not in dll.resolve().parents:
        sys.exit(f"vc6-wine: unexpected system library path {dll}")
    if dll.read_bytes() != runtime.read_bytes():
        shutil.copyfile(runtime, dll)
    # Exit 2 means the private server is still running from configure
    # or the previous build. The registry command starts a client now,
    # before the first compiler or linker runs under the fixed clock.
    code, message = wine_run(["wineserver", "-p120"])
    if code not in (0, 2):
        sys.exit(f"vc6-wine: wineserver failed ({code})\n{message}")
    setup("wine", "reg", "add", r"HKCU\Software\Wine\AppDefaults\link.exe\DllOverrides",
          "/v", "msvcrt", "/d", "native", "/f")
    return 0


def expose(spelling: str, original: Path, replaces: Path | None = None) -> None:
    """Make `spelling` in the prefix's C: drive name `original`. A link
    there to `replaces` (the same file or folder with other line numbers)
    is moved over; one to anything else is an error."""
    path = Path(os.environ["WINEPREFIX"], "drive_c", spelling[3:].replace("\\", "/"))
    path.parent.mkdir(parents=True, exist_ok=True)
    try:
        path.symlink_to(original)
    except FileExistsError:
        if path.resolve() == original.resolve():
            return
        if not (replaces is not None and path.is_symlink()
                and path.resolve() == replaces.resolve()):
            sys.exit(f"vc6-wine: {spelling} already maps to a different file")
        swap = path.with_name(path.name + ".vc6wine")
        swap.unlink(missing_ok=True)
        swap.symlink_to(original)
        os.replace(swap, path)


# The line numbers of the matching tree (`homm3 clean`'s
# cmake/line-numbers.tsv). VC6 writes each statement's line into its
# intermediate code in one byte below line 128 and three from there, and
# orders some of an object's functions by their offsets in that code; the
# decomp tree's annotation lines and evidence comments, which this tree
# does not carry, put some lines past 128. Each row gives a line of a file
# the number it has there, by a `#line` directive ahead of it.
LINE_TABLE = "cmake/line-numbers.tsv"
SEARCHED = ("include/", "vendor/")


def read_line_table(path: Path) -> dict[str, tuple[str, list[tuple[int, int]]]]:
    files: dict[str, tuple[str, list[tuple[int, int]]]] = {}
    if path.is_file():
        for raw in path.read_text().splitlines():
            if raw and not raw.startswith("#"):
                relative, digest, line, number = raw.split("\t")
                files.setdefault(relative, (digest, []))[1].append((int(line), int(number)))
    return files


def renumber(data: bytes, rows: list[tuple[int, int]]) -> bytes:
    """`data` with `#line <number>` ahead of each row's line
    (homm3.clean.lines.apply)."""
    lines = data.split(b"\n")
    for line, number in sorted(rows, reverse=True):
        lines.insert(line - 1, b"#line %d" % number)
    return b"\n".join(lines)


def renumbered_tree(root: Path) -> tuple[Path, set[str]]:
    """A mirror of the tree in the build directory: the files of the line
    table renumbered, every other file and folder a link to the tree's own;
    and the table's files it renumbered. Compiles run in parallel, so it is
    made under a lock, and made again only when a named file, a folder that
    holds one or the table changes. A file edited since `homm3 clean` keeps
    its own numbers."""
    import fcntl
    import hashlib
    import json
    base = Path(os.environ["WINEPREFIX"]).parent / "lines"
    mirror = base / "tree"
    base.mkdir(parents=True, exist_ok=True)
    table = read_line_table(root / LINE_TABLE)
    # The folders CL searches are mirrored whole; a source it is given by
    # name (src/) needs only its own copy.
    folders = sorted({str(parent) for relative in table if relative.startswith(SEARCHED)
                      for parent in Path(relative).parents if str(parent) != "."})

    def stat(path: Path) -> list[int]:
        info = path.stat()
        return [info.st_mtime_ns, info.st_size]

    state = {"table": stat(root / LINE_TABLE) if table else [],
             "files": {relative: stat(root / relative) for relative in table
                       if (root / relative).is_file()},
             "folders": {folder: sorted(os.listdir(root / folder)) for folder in folders}}
    with open(base / ".lock", "w") as lock:
        fcntl.flock(lock, fcntl.LOCK_EX)
        stamp = base / "state.json"
        if mirror.is_dir() and stamp.is_file() and json.loads(stamp.read_text()) == state:
            return mirror, set(json.loads((base / "renumbered.json").read_text()))
        building = base / "tree.new"
        if building.exists():
            shutil.rmtree(building)
        building.mkdir()
        renumbered = set()

        def copy(relative: str) -> bool:
            data = (root / relative).read_bytes()
            digest, rows = table[relative]
            if hashlib.sha256(data).hexdigest()[:16] != digest:
                print(f"vc6-wine: {relative} changed since it was generated; "
                      "it keeps its own line numbers", file=sys.stderr)
                return False
            (building / relative).parent.mkdir(parents=True, exist_ok=True)
            (building / relative).write_bytes(renumber(data, rows))
            renumbered.add(relative)
            return True

        for relative in table:
            if not relative.startswith(SEARCHED) and (root / relative).is_file():
                copy(relative)
        for folder in folders:
            (building / folder).mkdir(parents=True, exist_ok=True)
            for name in state["folders"][folder]:
                relative = f"{folder}/{name}"
                if relative in folders:
                    continue
                if not (relative in table and (root / relative).is_file() and copy(relative)):
                    (building / relative).symlink_to(root / relative)
        if mirror.exists():
            old = base / "tree.old"
            if old.exists():
                shutil.rmtree(old)
            os.replace(mirror, old)
            os.replace(building, mirror)
            shutil.rmtree(old)
        else:
            os.replace(building, mirror)
        (base / "renumbered.json").write_text(json.dumps(sorted(renumbered)))
        stamp.write_text(json.dumps(state))
    return mirror, renumbered


def game_compile(arguments: list[str], env: dict[str, str], msvc: Path) -> str:
    root = Path(__file__).resolve().parents[1]
    source = Path(arguments.pop()).resolve()
    sdk = INCLUDE_DIRS[env["VC6WINE_PROFILE"]]
    expose(sdk, msvc.resolve() / "include")
    mirror, renumbered = renumbered_tree(root)
    for folder in ("include", "vendor"):
        if (mirror / folder).is_dir():
            expose(PROJECT + "\\" + folder, mirror / folder, replaces=root / folder)
        else:
            expose(PROJECT + "\\" + folder, root / folder, replaces=mirror / folder)
    # The SDK comes first. CMake supplies the other directories in project order.
    includes = [sdk]
    flags = []
    for arg in arguments:
        if arg.startswith(("-I", "/I")):
            relative = Path(arg[2:]).resolve().relative_to(root)
            includes.append(PROJECT + "\\" + str(relative).replace("/", "\\"))
        elif not arg.startswith("/Fd"):
            if arg.startswith("/Fp"):
                # The producer and private /YX files take their source's name.
                # Preserve the shared file and its timestamps for the readers.
                env["NO_FAKE_STAT"] = "1"
                pch = Path(arg[3:])
                if pch.stem == source.stem:
                    pch.unlink(missing_ok=True)
            flags.append(arg)
    env["INCLUDE"] = ";".join(includes)
    if env["VC6WINE_PROFILE"] == "game":
        name = SOURCE_NAMES.get(source.name, source.name)
        spelling = PROJECT + "\\Game\\" + name
        relative = source.relative_to(root).as_posix()
        if relative in renumbered:
            expose(spelling, mirror / relative, replaces=source)
        else:
            expose(spelling, source, replaces=mirror / relative)
    else:
        spelling = PROJECT + "\\" + str(source.relative_to(root)).replace("/", "\\")
    arguments[:] = flags + [spelling]
    return "2000-09-01 " + BUILD_TIMES.get(source.name, "00:00:00")


def freeze(env: dict[str, str], time: str) -> None:
    env.update(TZ="UTC", LD_PRELOAD=env["VC6WINE_FAKETIME"], FAKETIME=time,
               FAKETIME_DONT_FAKE_MONOTONIC="1")


def main() -> int:
    if len(sys.argv) == 3 and sys.argv[1] == "init":
        return initialize(Path(sys.argv[2]))
    if len(sys.argv) < 2 or sys.argv[1] not in TOOLS:
        print(f"usage: {Path(sys.argv[0]).name} {'|'.join(TOOLS)} [arguments...]",
              file=sys.stderr)
        return 2
    tool, arguments = sys.argv[1], sys.argv[2:]
    msvc = Path(os.environ.get("VC6WINE_MSVC_DIR", ""))
    executable = next((entry for entry in (msvc / "bin").iterdir()
                       if entry.name.lower() == TOOLS[tool]), None) \
        if (msvc / "bin").is_dir() else None
    if executable is None:
        print(f"vc6-wine: no {TOOLS[tool]} in {msvc / 'bin'} (VC6WINE_MSVC_DIR)",
              file=sys.stderr)
        return 2
    environment = dict(os.environ)
    environment.setdefault("WINEDEBUG", "-all")
    for variable in ("INCLUDE", "LIB"):
        directories = [d for d in environment.get(f"VC6WINE_{variable}", "").split(";") if d]
        environment[variable] = ";".join(windows(d) if d.startswith("/") else d
                                         for d in directories)
    original = list(arguments)
    if tool == "cl" and environment.get("VC6WINE_PROFILE"):
        freeze(environment, game_compile(arguments, environment, msvc))
    if (tool == "link" and environment.get("VC6WINE_FAKETIME")
            and any(p.name.upper() == "HEROES3.EXE" for p in outputs(tool, arguments))):
        freeze(environment, "2000-09-08 00:52:05")
    scratch: list[Path] = []
    try:
        command = ["wine", str(executable)] + [
            response_file(a, scratch) if a.startswith("@") else translate(a)
            for a in arguments]
        expected = outputs(tool, arguments)
        if os.environ.get("VC6WINE_VERBOSE"):
            print("vc6-wine:", shlex.join(command), file=sys.stderr)
        for attempt in range(3):
            for path in expected:
                if tool == "cl" and path.is_file():
                    path.unlink()
            code, text = wine_run(command, environment)
            produced = all(path.is_file() for path in expected)
            silent = not text.strip() or text.lstrip().startswith(("wine:", "err:"))
            lost = produced is False if code == 0 else silent
            if not lost:
                break
        sys.stdout.write("".join(line for line in text.splitlines(True)
                                 if not _NOISE.match(line)))
        if code == 0 and not produced:
            print(f"vc6-wine: {TOOLS[tool]} exited 0 without writing "
                  + ", ".join(str(p) for p in expected if not p.is_file()), file=sys.stderr)
            return 1
        if code == 0 and tool == "cl" and expected:
            depfile(expected[0], original)
        return code
    finally:
        for path in scratch:
            path.unlink(missing_ok=True)


if __name__ == "__main__":
    sys.exit(main())

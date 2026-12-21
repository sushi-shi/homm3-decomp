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
writing its output, or fails without printing anything, is retried twice.
Standard library only.
"""
from __future__ import annotations

import os
import re
import shlex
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


def main() -> int:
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
            depfile(expected[0], arguments)
        return code
    finally:
        for path in scratch:
            path.unlink(missing_ok=True)


if __name__ == "__main__":
    sys.exit(main())

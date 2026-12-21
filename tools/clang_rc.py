#!/usr/bin/env python3
"""Compile the Windows resources for Heroes III and its editors with llvm-rc."""

import argparse
import re
import subprocess
import tempfile
from pathlib import Path


def toolbar(match: re.Match) -> str:
    """Convert a VC6 TOOLBAR block to a raw MFC resource for llvm-rc."""
    resource, width, height, body = match.groups()
    commands = []
    for line in body.splitlines():
        item = line.split()
        if not item:
            continue
        if item == ["SEPARATOR"]:
            commands.append("0")
        elif len(item) == 2 and item[0] == "BUTTON" and item[1].isdigit():
            commands.append(item[1])
        else:
            raise ValueError(f"Unknown item in toolbar {resource}: {line}")

    # RT_TOOLBAR (241) is an array of WORDs. The version, button dimensions
    # and item count precede the command IDs, with a zero for each separator.
    fields = ["1", width, height, str(len(commands)), *commands]
    return f"{resource} 241 DISCARDABLE\nBEGIN\n    {', '.join(fields)}\nEND"


def prepare(source: Path, folder: Path) -> Path:
    text = source.read_text(encoding="cp1252")
    # llvm-rc on Unix treats the backslashes in picture names literally.
    text = text.replace('"res\\\\', '"res/')
    text = re.sub(
        r"^(\d+)\s+TOOLBAR\s+DISCARDABLE\s+(\d+),\s*(\d+)\s+BEGIN\s+(.*?)^END\b",
        toolbar, text, flags=re.MULTILINE | re.DOTALL,
    )
    path = folder / source.name
    path.write_text(text, encoding="cp1252")
    return path


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--rc", default="llvm-rc")
    parser.add_argument("--sdk", type=Path, required=True)
    parser.add_argument("--input", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()

    mfc = args.sdk / "mfc" / "include"
    args.output.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=args.output.parent) as temp:
        folder = Path(temp)
        source = prepare(args.input, folder)
        if (mfc / "afxres.rc").is_file():
            prepare(mfc / "afxres.rc", folder)
        result = folder / "output.res"
        compiler = subprocess.run([
            args.rc, "/C1252", "/I", args.input.parent, "/I", mfc,
            "/I", args.sdk / "include", "/FO", result, source,
        ])
        if compiler.returncode == 0:
            result.replace(args.output)
        return compiler.returncode


if __name__ == "__main__":
    raise SystemExit(main())

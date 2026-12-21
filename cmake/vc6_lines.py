"""Line numbers shared by the standalone VC6 driver and homm3 clean --verify."""
from __future__ import annotations

import hashlib
import re
from pathlib import Path

TABLE = "cmake/line-numbers.tsv"
LINE = re.compile(r"^\s*#\s*line\s+(\d+)\s*$")
LINE_BYTES = re.compile(LINE.pattern.encode("ascii"))


def read_table(path: Path) -> dict[str, tuple[str, list[tuple[int, int]]]]:
    """Group each file's (source line, target number) rows with its digest."""
    files: dict[str, tuple[str, list[tuple[int, int]]]] = {}
    for raw in path.read_text().splitlines():
        if not raw or raw.startswith("#"):
            continue
        relative, sha, line, want = raw.split("\t")
        files.setdefault(relative, (sha, []))[1].append((int(line), int(want)))
    return files


def digest(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()[:16]


def apply(data: bytes, rows: list[tuple[int, int]]) -> bytes:
    """Restore removed line breaks in the compiler's copy of this file.

    A new #line can itself add a record to VC6's intermediate code and
    change function order. Use it only for a backwards jump or a target
    beyond the 16-bit line field, where expanding the gap can be expensive.
    """
    if not rows:
        return data
    targets = dict(rows)
    lines = data.split(b"\n")
    current = 1
    for index in range(max(targets)):
        text = lines[index]
        want = targets.get(index + 1, current)
        if current < want <= 0xffff:
            lines[index] = b"\n" * (want - current) + text
        elif want != current:
            lines[index] = b"#line %d\n" % want + text
        # A directive in the source sets the number of the following line.
        directive = LINE_BYTES.match(text)
        current = int(directive[1]) if directive else want + 1
    return b"\n".join(lines)

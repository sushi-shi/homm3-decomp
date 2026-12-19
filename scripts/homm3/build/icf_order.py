"""Read and write the retail fold groups used by the ICF diagnostics.

A representative identifies each group in a map. Multiple copies can
give the same position in the linked image. LINK never reads this table.
"""
from __future__ import annotations

from dataclasses import dataclass
from pathlib import Path


@dataclass(frozen=True)
class Survivor:
    """A group at a retail address and one possible surviving member."""
    retail: int
    module: str          # `unit.obj`, or `LIB.lib(member.obj)` as /VERBOSE prints it
    symbol: str
    size: int
    relocs: int


def read_table(path: Path) -> list[Survivor]:
    rows = []
    for line in Path(path).read_text().splitlines():
        if not line.strip() or line.startswith("#") or line.startswith("retail\t"):
            continue
        retail, module, symbol, size, relocs = line.split("\t")[:5]
        rows.append(Survivor(int(retail, 16), module, symbol, int(size), int(relocs)))
    return rows


def write_table(path: Path, rows: list[Survivor], header: str) -> None:
    lines = [header.rstrip("\n"), "retail\tmodule\tsymbol\tsize\trelocs"]
    lines += [f"{r.retail:#x}\t{r.module}\t{r.symbol}\t{r.size}\t{r.relocs}"
              for r in sorted(rows, key=lambda r: (r.retail, r.module, r.symbol))]
    Path(path).write_text("\n".join(lines) + "\n")

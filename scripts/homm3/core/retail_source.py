"""homm3.core.retail_source - the path and second retail compiled a unit at.

VC6 names an anonymous namespace `?%<path><number>@`: the source path as
spelled on CL's command line, and a number drawn from the compile second and
that path (docs/vc6/anonymous-namespace-names.md). The name is part of
decorated symbols and of RTTI type-descriptor strings, which are image bytes.
A unit whose retail object left such a name in the image is therefore
compiled the way retail compiled it: from retail's path spelling, with the
compiler's clock frozen at the recovered second.

config/retail/[<image>/]source-paths.tsv is the reviewed record: one row per
unit with the retail path, the compile second, the number retail's name
holds and the address of a retail string that proves both. It is also the
record of the original file names (`Editor\\Map Editor.cpp`,
`Editor\\TerrainPlacement.cpp`).

    python3 -m homm3.core.retail_source            # check the selected image's table
    HOMM3_IMAGE=h3maped python3 -m homm3.core.retail_source --recover

`--recover` lists every anonymous-namespace scope found in the retail image
with the second(s) its number inverts to; without it the table is checked
against the image (every row proven at its address, every scope in a row).

homm3.build.configure passes a row to homm3.core.cc_wrap, which stages the
source under the retail spelling inside the Wine prefix (`stage`) and runs CL
with the frozen clock (`frozen_clock`).
"""
from __future__ import annotations

import datetime
import os
import re
import zlib
from dataclasses import dataclass
from pathlib import Path

from homm3.core.images import path as _image_path

TABLE = "config/retail/source-paths.tsv"
HEADER = ["unit", "retail_source", "compiled", "number", "evidence"]
#: A drive-absolute DOS path to a C or C++ source, as the IDE passed it to CL.
_PATH = re.compile(r"[A-Za-z]:(\\[^\\/:*?\"<>|@\t\r\n]+)+\.[A-Za-z]+")
_STAMP = "%Y-%m-%dT%H:%M:%SZ"
_MASK = 0xFFFFFFFF
_MULTIPLIER, _INCREMENT = 214013, 2531011      # the MSVC CRT's rand()
_INVERSE = pow(_MULTIPLIER, -1, 1 << 32)


# ------------------------------------------------------------ generator ---

def _path_term(path: str) -> int:
    """CRC-32 of the spelling without zlib's final complement."""
    return zlib.crc32(path.encode("latin-1")) ^ _MASK


def number(path: str, second: int) -> str:
    """The digits CL appends to `path` when it compiles at `second` (UTC
    seconds since 1970): `srand(time ^ crc)` and two `rand()` draws, the
    second draw printed first."""
    state = (second ^ _path_term(path)) & _MASK
    state = (state * _MULTIPLIER + _INCREMENT) & _MASK
    first = (state >> 16) & 0x7FFF
    state = (state * _MULTIPLIER + _INCREMENT) & _MASK
    return f"{(state >> 16) & 0x7FFF}{first}"


def seconds(path: str, digits: str) -> list[int]:
    """Every second below 2**31 at which `path` gets the number `digits`.

    The decimal concatenation is ambiguous only at its split point. For each
    split the first draw fixes bits 16..30 of the generator's state, the
    second draw selects among the 2**16 low halves, and inverting the first
    step gives the seed. Bit 31 of the seed reaches neither draw."""
    found = set()
    for cut in range(1, len(digits)):
        high, low = digits[:cut], digits[cut:]
        if (len(high) > 1 and high[0] == "0") or (len(low) > 1 and low[0] == "0"):
            continue
        second_draw, first_draw = int(high), int(low)
        if first_draw > 0x7FFF or second_draw > 0x7FFF:
            continue
        for half in range(1 << 16):
            state = (first_draw << 16) | half
            following = (state * _MULTIPLIER + _INCREMENT) & _MASK
            if (following >> 16) & 0x7FFF != second_draw:
                continue
            seed = ((state - _INCREMENT) * _INVERSE) & _MASK
            found.add((seed ^ _path_term(path)) & 0x7FFFFFFF)
    return sorted(found)


# ---------------------------------------------------------------- table ---

@dataclass(frozen=True)
class RetailSource:
    unit: str
    path: str            # the spelling on retail's CL command line
    compiled: int        # UTC seconds since 1970
    number: str          # the digits retail's name holds
    evidence: int        # VA of a retail type descriptor that holds the name

    @property
    def scope(self) -> str:
        """What stands between `?%` and `@` in retail's names."""
        return self.path + self.number


def parse_compiled(text: str) -> int:
    at = datetime.datetime.strptime(text, _STAMP)
    return int(at.replace(tzinfo=datetime.timezone.utc).timestamp())


def format_compiled(second: int) -> str:
    return datetime.datetime.fromtimestamp(
        second, datetime.timezone.utc).strftime(_STAMP)


def table_path(root: Path, image: str | None = None) -> Path:
    return Path(root) / _image_path(TABLE, image)


def read(path: Path) -> dict[str, RetailSource]:
    """The table's rows by unit; an absent table is no rows. Every row must
    be self-consistent: the generator gives `number` for the path and second."""
    from homm3.core import tsv
    path = Path(path)
    if not path.is_file():
        return {}
    _banner, header, rows = tsv.read(path)
    if header != HEADER:
        raise ValueError(f"{path}: header must be {' '.join(HEADER)}")
    result: dict[str, RetailSource] = {}
    for row in rows:
        unit, spelling = row["unit"], row["retail_source"]
        if unit in result:
            raise ValueError(f"{path}: duplicate unit {unit}")
        if _PATH.fullmatch(spelling) is None:
            raise ValueError(f"{path}: {unit}: not a drive-absolute source path: {spelling!r}")
        try:
            compiled = parse_compiled(row["compiled"])
        except ValueError:
            raise ValueError(f"{path}: {unit}: compiled must be UTC "
                             f"YYYY-MM-DDThh:mm:ssZ: {row['compiled']!r}") from None
        if not row["number"].isdigit() or number(spelling, compiled) != row["number"]:
            raise ValueError(
                f"{path}: {unit}: CL names {spelling!r} compiled at {row['compiled']} "
                f"{number(spelling, compiled)}, not {row['number']!r}")
        result[unit] = RetailSource(unit, spelling, compiled, row["number"],
                                    tsv.rint(row["evidence"]))
    return result


def load(root: Path, image: str | None = None) -> dict[str, RetailSource]:
    return read(table_path(root, image))


# ------------------------------------------------------ compiling as retail ---

def staged_path(prefix: Path, spelling: str) -> Path:
    """Where `spelling` resolves inside the Wine prefix `prefix`."""
    if _PATH.fullmatch(spelling) is None:
        raise ValueError(f"not a drive-absolute source path: {spelling!r}")
    drive = Path(prefix) / "dosdevices" / (spelling[0].lower() + ":")
    return drive.joinpath(*spelling[3:].split("\\"))


def stage(prefix: Path, spelling: str, source: Path) -> Path:
    """Make the DOS path `spelling` name `source` in the Wine prefix.

    The retail directory is created as real directories under the prefix's
    drive, and the file is a symbolic link to the source: CL opens the path
    it was given, which is the only way the spelling reaches the names it
    generates. The link is replaced atomically, so concurrent compiles of
    different units, and a prefix another checkout used before, are safe."""
    source = Path(source).resolve()
    target = staged_path(prefix, spelling)
    drive = Path(prefix) / "dosdevices" / (spelling[0].lower() + ":")
    if not drive.exists():
        raise FileNotFoundError(f"the Wine prefix has no drive {spelling[:2]} ({drive})")
    try:
        if target.is_symlink() and Path(os.readlink(target)) == source:
            return target
    except OSError:
        pass
    target.parent.mkdir(parents=True, exist_ok=True)
    if target.exists() and not target.is_symlink():
        raise FileExistsError(f"{target} exists and is not a staged link")
    scratch = target.with_name(f".{target.name}.{os.getpid()}.staging")
    scratch.unlink(missing_ok=True)
    scratch.symlink_to(source)
    os.replace(scratch, target)
    return target


def is_staged(prefix: Path, spelling: str, source: Path) -> bool:
    target = staged_path(prefix, spelling)
    return target.is_symlink() and Path(os.readlink(target)) == Path(source).resolve()


def frozen_clock(second: int, library: str | None = None) -> dict[str, str]:
    """The environment that runs a Wine tool with its wall clock frozen at
    `second`: libfaketime from the build shell, as homm3.build.link freezes
    LINK. CL reads the CRT's time(), which is UTC."""
    library = library or os.environ.get("HOMM3_FAKETIME_LIB")
    if not library or not Path(library).is_file():
        raise RuntimeError("HOMM3_FAKETIME_LIB unset - run inside `nix develop .#build`")
    at = datetime.datetime.fromtimestamp(second, datetime.timezone.utc)
    return {"LD_PRELOAD": library, "TZ": "UTC",
            "FAKETIME": at.strftime("%Y-%m-%d %H:%M:%S"),
            "FAKETIME_DONT_FAKE_MONOTONIC": "1"}


# ------------------------------------------------------------- evidence ---

_SCOPE = re.compile(rb"\?%([A-Za-z]:\\[^@\0]*?\.[A-Za-z]+)(\d+)@")
_DESCRIPTOR = re.compile(rb"\.\?A[TUVW][^\0]*\0")


def retail_scopes(image) -> dict[tuple[str, str], list[int]]:
    """{(path, number): [VA of each type descriptor naming it]} in a retail
    image (a homm3.core.image.Image)."""
    data = bytes(image.data)
    found: dict[tuple[str, str], list[int]] = {}
    for section in image.sections:
        start = section.raw_offset
        for match in _DESCRIPTOR.finditer(data, start, start + section.size):
            for scope in _SCOPE.finditer(match[0]):
                key = (scope[1].decode("latin-1"), scope[2].decode())
                address = image.image_base + section.rva + match.start() - start - 8
                if address not in found.setdefault(key, []):
                    found[key].append(address)
    return found


def check(rows: dict[str, RetailSource], image) -> list[str]:
    """What the table and the retail image disagree on (empty: proven)."""
    scopes = retail_scopes(image)
    problems = []
    by_scope = {(row.path, row.number): row for row in rows.values()}
    for key, row in by_scope.items():
        if key not in scopes:
            problems.append(f"{row.unit}: retail holds no ?%{row.scope}@")
        elif row.evidence not in scopes[key]:
            problems.append(f"{row.unit}: no type descriptor naming it at "
                            f"0x{row.evidence:x} (first: 0x{min(scopes[key]):x})")
    for key in scopes:
        if key not in by_scope:
            problems.append(f"retail ?%{key[0]}{key[1]}@ (0x{min(scopes[key]):x}) has no row")
    return problems


def main(argv: list[str] | None = None) -> int:
    import argparse
    from homm3.core import common
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--recover", action="store_true",
                        help="list the retail image's scopes and their seconds")
    parser.add_argument("--window", nargs=2, metavar=("FROM", "TO"),
                        default=["1999-01-01T00:00:00Z", "2003-12-31T00:00:00Z"],
                        help="the build window that selects among the seconds")
    arguments = parser.parse_args(argv)
    image = common.load_image()[0]
    if arguments.recover:
        low, high = (parse_compiled(text) for text in arguments.window)
        for (spelling, digits), places in sorted(
                retail_scopes(image).items(), key=lambda item: min(item[1])):
            inside = [s for s in seconds(spelling, digits) if low <= s <= high]
            when = ",".join(format_compiled(s) for s in inside) or "-"
            print("\t".join((spelling, when, digits, f"0x{min(places):x}",
                             str(len(places)))))
        return 0
    rows = load(common.HOMM3_DIR)
    problems = check(rows, image)
    for problem in problems:
        print(f"[retail-source] {problem}")
    print(f"[retail-source] {len(rows)} unit(s), "
          + ("proven by the retail image" if not problems else f"{len(problems)} problem(s)"))
    return 1 if problems else 0


if __name__ == "__main__":
    raise SystemExit(main())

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

Every other unit is compiled under fixed spellings too (`presentation`,
`include_spellings`), because what CL is told decides more than names: the
front end orders RTTI groups and per-class function batches by the heap
address of each class, which moves with every string it stored earlier
(docs/vc6/emission-order.md), and a name with a fresh namespace number gives
another `.bss` layout. A unit with a row in
config/retail/[<image>/]compile-paths.tsv gets that row's spelling (retail's
directory where a sibling unit proves it); any other unit is presented as the
checkout under retail's project root, `C:\\Dev\\Heroes 3 Exp 2\\<tree path>`.
Include directories follow config/retail/include-paths.tsv or the same tree
rule. None of these seconds or tree spellings is retail's; they make every
checkout compile the same object.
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
#: A drive-absolute DOS directory.
_DIRECTORY = re.compile(r"[A-Za-z]:(\\[^\\/:*?\"<>|@\t\r\n]+)+")
#: Retail's project directory: every proven source path starts with it.
PROJECT_ROOT = "C:\\Dev\\Heroes 3 Exp 2"
COMPILE_TABLE = "config/retail/compile-paths.tsv"
COMPILE_HEADER = ["unit", "source", "basis"]
#: The same with the second the unit's clock is frozen at: empty for
#: FIXED_SECOND, or a second recovered from retail's .bss order (the
#: anonymous namespace's number orders the namespace's statics) inside the
#: window the image's proven neighbours leave (docs/vc6/anonymous-namespace-names.md).
COMPILE_HEADER_SECONDS = ["unit", "source", "compiled", "basis"]
#: One table for all images: the include directories are the toolchain's and
#: the tree's, whichever image compiles.
INCLUDE_TABLE = "config/retail/include-paths.tsv"
INCLUDE_HEADER = ["directory", "spelling", "basis"]
#: Headers that stood beside the sources of a retail project directory and
#: that a source compiled there reads by its plain name: quoted includes
#: search the source's own directory first. Per image: each editor kept its
#: own copy of a shared header (the campaign editor's RawStream.h).
HEADER_TABLE = "config/retail/header-paths.tsv"
HEADER_HEADER = ["spelling", "header", "basis"]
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


# ------------------------------------------- every unit, every checkout ---

#: The second the clock is frozen at for a unit whose retail second is not
#: known. Not retail's: a constant, so that an anonymous namespace gets the
#: same number, and its statics the same `.bss` layout, in every compile.
FIXED_SECOND = 967766400        # 2000-09-01T00:00:00Z


@dataclass(frozen=True)
class Presentation:
    """What CL is told about one unit: the spelling of its source, the second
    of its clock, and where the two come from (`retail`: proven by the image,
    source-paths.tsv; `table`: compile-paths.tsv; `tree`: the checkout under
    PROJECT_ROOT)."""
    source: str
    compiled: int
    basis: str


def tree_spelling(root: Path, path: Path) -> str:
    """`path` of the checkout `root` as CL is told it: under retail's project
    root, whatever directory the checkout is in."""
    relative = Path(os.path.abspath(path)).relative_to(Path(os.path.abspath(root)))
    return "\\".join((PROJECT_ROOT, *relative.parts))


def read_compile_paths(path: Path) -> dict[str, tuple[str, str]]:
    """{unit: (spelling, basis)} of a compile-paths table; absent: none."""
    return {unit: (spelling, basis)
            for unit, (spelling, _second, basis) in _read_compile_rows(path).items()}


def read_compile_seconds(path: Path) -> dict[str, int]:
    """{unit: second} of the rows of a compile-paths table that freeze
    their clock at a second of their own (column `compiled`)."""
    return {unit: second for unit, (_spelling, second, _basis)
            in _read_compile_rows(path).items() if second is not None}


def _read_compile_rows(path: Path) -> dict[str, tuple[str, int | None, str]]:
    from homm3.core import tsv
    path = Path(path)
    if not path.is_file():
        return {}
    _banner, header, rows = tsv.read(path)
    if header not in (COMPILE_HEADER, COMPILE_HEADER_SECONDS):
        raise ValueError(f"{path}: header must be {' '.join(COMPILE_HEADER)} "
                         f"or {' '.join(COMPILE_HEADER_SECONDS)}")
    result: dict[str, tuple[str, int | None, str]] = {}
    for row in rows:
        if row["unit"] in result:
            raise ValueError(f"{path}: duplicate unit {row['unit']}")
        if _PATH.fullmatch(row["source"]) is None:
            raise ValueError(f"{path}: {row['unit']}: not a drive-absolute "
                             f"source path: {row['source']!r}")
        if not row["basis"].strip():
            raise ValueError(f"{path}: {row['unit']}: a row states its basis")
        compiled = row.get("compiled", "").strip()
        result[row["unit"]] = (row["source"],
                               parse_compiled(compiled) if compiled else None,
                               row["basis"])
    return result


def read_include_paths(path: Path) -> dict[str, str]:
    """{directory: spelling} of the include-paths table; absent: none. A
    directory is a tree path or `toolchain:<compiler>/include`."""
    from homm3.core import tsv
    path = Path(path)
    if not path.is_file():
        return {}
    _banner, header, rows = tsv.read(path)
    if header != INCLUDE_HEADER:
        raise ValueError(f"{path}: header must be {' '.join(INCLUDE_HEADER)}")
    result: dict[str, str] = {}
    for row in rows:
        if row["directory"] in result:
            raise ValueError(f"{path}: duplicate directory {row['directory']}")
        if _DIRECTORY.fullmatch(row["spelling"]) is None:
            raise ValueError(f"{path}: {row['directory']}: not a drive-absolute "
                             f"directory: {row['spelling']!r}")
        result[row["directory"]] = row["spelling"]
    if len(set(result.values())) != len(result):
        raise ValueError(f"{path}: two directories share a spelling")
    return result


def read_header_paths(path: Path) -> dict[str, str]:
    """{spelling: tree header} of a header-paths table; absent: none."""
    from homm3.core import tsv
    path = Path(path)
    if not path.is_file():
        return {}
    _banner, header, rows = tsv.read(path)
    if header != HEADER_HEADER:
        raise ValueError(f"{path}: header must be {' '.join(HEADER_HEADER)}")
    result: dict[str, str] = {}
    for row in rows:
        spelling = row["spelling"]
        if _PATH.fullmatch(spelling) is None:
            raise ValueError(f"{path}: not a drive-absolute header path: {spelling!r}")
        if spelling.lower() in (key.lower() for key in result):
            raise ValueError(f"{path}: duplicate spelling {spelling}")
        if not row["basis"]:
            raise ValueError(f"{path}: {spelling}: no basis")
        result[spelling] = row["header"]
    return result


def headers_beside(root: Path, spelling: str, image: str | None = None
                   ) -> list[tuple[str, str]]:
    """[(spelling, tree header)] of the header-paths rows in the directory of
    the source spelling `spelling`: what a compile from that spelling stages
    beside its source (homm3.core.cc_wrap --beside)."""
    directory = spelling.rsplit("\\", 1)[0].lower()
    table = Path(root) / _image_path(HEADER_TABLE, image)
    result = []
    for name, header in sorted(read_header_paths(table).items()):
        if name.rsplit("\\", 1)[0].lower() != directory:
            continue
        if not (Path(root) / header).is_file():
            raise ValueError(f"{_image_path(HEADER_TABLE, image)}: {name}: "
                             f"no header {header}")
        result.append((name, header))
    return result


def presentations(root: Path, units: list[dict], image: str | None = None
                  ) -> dict[str, Presentation]:
    """Every manifest unit's presentation: its proven row, else its
    compile-paths row, else the tree spelling of its source."""
    proven = load(root, image)
    table = read_compile_paths(Path(root) / _image_path(COMPILE_TABLE, image))
    seconds = read_compile_seconds(Path(root) / _image_path(COMPILE_TABLE, image))
    names = {unit["unit"] for unit in units}
    for label, rows in ((TABLE, proven), (COMPILE_TABLE, table)):
        unknown = sorted(set(rows) - names)
        if unknown:
            raise ValueError("%s names no manifest unit: %s" % (
                _image_path(label, image), ", ".join(unknown)))
    both = sorted(set(proven) & set(table))
    if both:
        raise ValueError("%s repeats proven units: %s" % (
            _image_path(COMPILE_TABLE, image), ", ".join(both)))
    result = {}
    for unit in units:
        name = unit["unit"]
        if name in proven:
            result[name] = Presentation(proven[name].path, proven[name].compiled, "retail")
        elif name in table:
            result[name] = Presentation(table[name][0], seconds.get(name, FIXED_SECOND), "table")
        else:
            result[name] = Presentation(
                tree_spelling(root, Path(root) / unit["source"]), FIXED_SECOND, "tree")
    return result


def inferred_sources(root: Path) -> dict[str, str]:
    """{spelling, lower-cased: the unit's tree source} over every image's
    compile-paths table. A scope `?%<spelling><number>@` of such a unit is
    declared by that repository source, whatever directory it is presented
    in (homm3.core.msvc_names.anonymous_namespaces)."""
    import tomllib
    root = Path(root)
    result: dict[str, str] = {}
    for table in sorted((root / "config/retail").glob("**/compile-paths.tsv")):
        image = table.parent.name if table.parent.name != "retail" else None
        manifest = root / ("config/units.toml" if image is None
                           else f"config/units.{image}.toml")
        if not manifest.is_file():
            continue
        sources = {unit["unit"]: unit["source"]
                   for unit in tomllib.loads(manifest.read_text())["unit"]}
        for unit, (spelling, _basis) in read_compile_paths(table).items():
            if unit in sources:
                result[spelling.lower()] = sources[unit]
    return result


def include_spellings(root: Path, directories: list[Path], toolchain: dict[Path, str]
                      ) -> list[tuple[str, Path]]:
    """[(spelling, directory)] for CL's include path, in order. `toolchain`
    names the compilers' own include directories (`{path: "msvc6.0"}`), which
    lie outside the checkout. A directory with a row in include-paths.tsv
    takes that spelling; any other tree directory its tree spelling."""
    table = read_include_paths(Path(root) / INCLUDE_TABLE)
    result = []
    for directory in directories:
        directory = Path(directory)
        if directory in toolchain:
            key = f"toolchain:{toolchain[directory]}/include"
            if key not in table:
                raise ValueError(f"{INCLUDE_TABLE} has no row for {key}")
            result.append((table[key], directory))
            continue
        try:
            key = Path(os.path.abspath(directory)).relative_to(
                Path(os.path.abspath(root))).as_posix()
        except ValueError:
            raise ValueError(f"include directory {directory} is outside the "
                             "checkout and is no toolchain's") from None
        result.append((table.get(key) or tree_spelling(root, directory), directory))
    return result


def _link(target: Path, destination: Path) -> None:
    """Make `target` a symbolic link to `destination`, atomically."""
    try:
        if target.is_symlink() and Path(os.readlink(target)) == destination:
            return
    except OSError:
        pass
    target.parent.mkdir(parents=True, exist_ok=True)
    if target.exists() and not target.is_symlink():
        raise FileExistsError(f"{target} exists and is not a staged link")
    scratch = target.with_name(f".{target.name}.{os.getpid()}.staging")
    scratch.unlink(missing_ok=True)
    scratch.symlink_to(destination)
    os.replace(scratch, target)


def _drive_path(prefix: Path, spelling: str) -> Path:
    if _DIRECTORY.fullmatch(spelling) is None:
        raise ValueError(f"not a drive-absolute path: {spelling!r}")
    drive = Path(prefix) / "dosdevices" / (spelling[0].lower() + ":")
    if not drive.exists():
        raise FileNotFoundError(f"the Wine prefix has no drive {spelling[:2]} ({drive})")
    return drive.joinpath(*spelling[3:].split("\\"))


def stage_directory(prefix: Path, spelling: str, directory: Path) -> Path:
    """Make the DOS directory `spelling` name `directory` in the Wine prefix:
    a symbolic link, under real parent directories."""
    target = _drive_path(prefix, spelling)
    _link(target, Path(os.path.abspath(directory)))
    return target


def stage_tree(prefix: Path, root: Path, path: Path) -> str:
    """Present the checkout path `path` under PROJECT_ROOT and return its
    spelling. The link is made at the path's top-level tree directory
    (`src`, `include`, `vendor`), so every file below it, and every header
    beside a source, is reached under the same fixed spelling; below
    `build`, which holds the prefix itself, at the directory given."""
    root = Path(os.path.abspath(root))
    relative = Path(os.path.abspath(path)).relative_to(root)
    if relative.parts[0] == "build":
        linked = relative if (root / relative).is_dir() else relative.parent
    else:
        linked = Path(relative.parts[0])
    if not (root / linked).is_dir():
        raise ValueError(f"{path} is not below a directory of the checkout")
    stage_directory(prefix, tree_spelling(root, root / linked), root / linked)
    return tree_spelling(root, root / relative)


def names(prefix: Path, spelling: str, path: Path) -> bool:
    """Whether the DOS path `spelling` reaches `path` in the Wine prefix."""
    try:
        return os.path.samefile(_drive_path(prefix, spelling), path)
    except (OSError, ValueError):
        return False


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

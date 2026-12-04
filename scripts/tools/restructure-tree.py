#!/usr/bin/env python3
"""restructure-tree.py - move the tree into the original project folders.

One-off migration, kept in the tree only until it has run (delete it in the
commit that carries the move; git history is the archive).

The source archive of the original (a Finder view of `Source Code/`, see
docs/reference/editor-link.md) has four project folders beside `Heroes3.dsw`:
`CampaignEditor`, `Editor`, `Game` and `ResourceManager`. This script moves

    src/<file>                  -> src/{Game,Editor,ResourceManager}/<file>
    src/editor/                 -> src/Editor/
    src/campaign_editor/        -> src/CampaignEditor/
    src/victor*.cpp             -> vendor/victor/
    include/<file>              -> include/{Game,Editor,ResourceManager}/<file>
    include/editor/             -> include/Editor/
    include/campaign_editor/    -> include/CampaignEditor/
    include/{victor,pcx}.h      -> vendor/victor/

and rewrites every tracked reference to a moved path. File names do not
change. `#include "x.h"` spellings do not change either; only the directory
prefix a source spells follows its directory (`"editor/X.h"` becomes
`"Editor/X.h"`, `/Yceditor/stdafx.h` becomes `/YcEditor/stdafx.h`).

    python3 scripts/tools/restructure-tree.py --table     # the placement
    python3 scripts/tools/restructure-tree.py --check     # include resolution
    python3 scripts/tools/restructure-tree.py --apply     # move and rewrite
    python3 scripts/tools/restructure-tree.py --resume    # after an interruption

It is idempotent: on a tree that is already moved every step finds nothing to
do. `--check` resolves every `#include` of every unit of the three images
before and after the move, as CL does under Wine (the including file's
directory, the directories of the files that include it, then the include
list; names without regard to case), and fails when one of them would open
another file. `--apply` runs the same check first, and afterwards
`homm3.build.configure` must be run for each image (build.ninja is tracked).
"""
from __future__ import annotations

import argparse
import os
import re
import subprocess
import sys
import tomllib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]

# ---------------------------------------------------------------- placement ---

#: The ResourceManager archive's members (`library = "Libraries"` in the
#: editors' manifests; retail `Libraries\ResourceManager\ResourceManager.cpp`).
RESOURCE_MANAGER_SOURCES = (
    "resourcemanager", "lodfile", "resource", "sample", "textresource",
    "csprite", "cspriteframe", "csequence", "bitmap16", "bitmap24",
    "bitmap816", "gamecontext", "palette", "font")
#: Units of today's src/ that native evidence puts in the map editor's
#: project: retail `Editor\ObjectType.cpp` and `Editor\TerrainPlacement.cpp`
#: (h3maped source-paths.tsv), Loki's River/Road/LinePlacement.cpp, and with
#: them the generator's two other files (inferred: the generator lived with
#: the editor).
EDITOR_SOURCES = ("objecttype", "rmg_terrain", "rmg_river", "rmg_road",
                  "rmg_support", "rmg", "rmg_voronoi")
#: Headers of today's include/ that declare what a ResourceManager source
#: defines: the fourteen of the same name, and
#:   resourcemanager_archive.h, resourcemanager_sprite_headers.h
#:       resourcemanager.cpp's archive and DEF records;
#:   resrce.h          resource.h's resource class and type domain;
#:   videogamestate.h  gamecontext.h's installed-game values;
#:   hsv.h             palette.h's and bitmap24.cpp's hue sectors;
#:   log.h             gamecontext.cpp's initLogFile.
RESOURCE_MANAGER_HEADERS = tuple(f"{name}.h" for name in RESOURCE_MANAGER_SOURCES) + (
    "resourcemanager_archive.h", "resourcemanager_sprite_headers.h",
    "resrce.h", "videogamestate.h", "hsv.h", "log.h")
#: Headers of today's include/ that declare what an editor source defines:
#:   objecttype.h, rmg.h, rmg_terrain.h   the sources of the same name;
#:   rmg_request.h, rmg_terrain_tile.h, progress_bar.h   the generator's
#:       request, tile and progress interfaces (rmg.cpp);
#:   terrainplacement.h, lineplacement.h  retail `Editor\TerrainPlacement.cpp`
#:       and Loki's LinePlacement.cpp;
#:   Point.h, TilePoint.h, Uncopyable.h, UniqueSet.h   Loki h3maped's
#:       TPoint, TilePoint.cpp, TUncopyable and UniqueSet.h.
EDITOR_HEADERS = (
    "objecttype.h", "rmg.h", "rmg_terrain.h", "rmg_request.h",
    "rmg_terrain_tile.h", "progress_bar.h", "terrainplacement.h",
    "lineplacement.h", "Point.h", "TilePoint.h", "Uncopyable.h",
    "UniqueSet.h")
#: The Victor library's interface and the reconstruction's shared header.
VICTOR_HEADERS = ("victor.h", "pcx.h")
#: Everything else of include/ goes to include/Game/: the headers of the
#: game's own sources, the per-project shared set, and every header several
#: projects read with no evidence of where it lived. The archive view shows
#: AbstractFile.h, AdventureObjectType.h, AdvObjectTypeTraits.h, array.h,
#: Artifact.h and AutoArrayPtr.h in `Game\`.

DIRECTORIES = {"editor": "Editor", "campaign_editor": "CampaignEditor"}
#: The generated Visual C++ 6 project files (homm3.projects): they stand
#: where each project's sources are, and `homm3 projects write` writes them
#: again there and deletes the stale ones.
GENERATED = (".dsp", ".dsw")
VICTOR = "vendor/victor"


def is_victor_source(name: str) -> bool:
    """victor.cpp and victor_*.cpp; not victorylossconditions.cpp."""
    stem, _dot, suffix = name.rpartition(".")
    return suffix == "cpp" and (stem == "victor" or stem.startswith("victor_"))


def destination(path: str) -> str | None:
    """Where the tracked file `path` goes; None when it stays."""
    parts = path.split("/")
    if parts[0] not in ("src", "include") or len(parts) < 2:
        return None
    if path.endswith(GENERATED):
        return None                      # `homm3 projects write` places these
    top, rest = parts[0], parts[1:]
    if len(rest) > 1:
        if rest[0] in DIRECTORIES:
            return "/".join((top, DIRECTORIES[rest[0]], *rest[1:]))
        return None                      # already in a project folder
    name = rest[0]
    stem = name.rpartition(".")[0]
    if top == "src":
        if is_victor_source(name):
            return f"{VICTOR}/{name}"
        if stem in RESOURCE_MANAGER_SOURCES:
            return f"src/ResourceManager/{name}"
        if stem in EDITOR_SOURCES:
            return f"src/Editor/{name}"
        return f"src/Game/{name}"
    if name in VICTOR_HEADERS:
        return f"{VICTOR}/{name}"
    if name in RESOURCE_MANAGER_HEADERS:
        return f"include/ResourceManager/{name}"
    if name in EDITOR_HEADERS:
        return f"include/Editor/{name}"
    return f"include/Game/{name}"


def tracked() -> list[str]:
    out = subprocess.run(["git", "ls-files", "-z"], cwd=ROOT, check=True,
                         capture_output=True).stdout.decode()
    return [name for name in out.split("\0") if name]


def moves(files: list[str]) -> dict[str, str]:
    """{old: new} of every tracked file that moves, checked for collisions
    (names without regard to case, as Wine and a Windows checkout see them)."""
    result = {old: new for old in files if (new := destination(old)) is not None}
    after = [result.get(name, name) for name in files]
    seen: dict[str, str] = {}
    for name in after:
        key = name.lower()
        if key in seen and seen[key] != name:
            raise SystemExit(f"collision: {seen[key]} and {name}")
        seen[key] = name
    return result


#: The include list of each manifest after the move, in place of `include`.
#: Game first: a bare `"hero.h"` or `"resource.h"` spelled by a source means
#: the game's header, as it does today when include/ holds only that one;
#: `include` itself stays for the `"Editor/..."` and `"CampaignEditor/..."`
#: prefixes.
INCLUDE_LIST = ["include/Game", "include/ResourceManager", "include/Editor",
                "include", VICTOR]


# -------------------------------------------------------- include resolution ---

_INCLUDE = re.compile(r'^[ \t]*#[ \t]*include[ \t]*(["<])([^">]+)[">]', re.M)


class Tree:
    """A set of file paths with CL's include lookup: names without regard to
    case as under Wine, or exactly as spelled (`exact`), as Clang reads the
    checkout on Linux."""

    def __init__(self, files: list[str], exact: bool = False):
        self.exact = exact
        self.files = {self.key(name): name for name in files}

    def key(self, name: str) -> str:
        return name if self.exact else name.lower()

    def find(self, directory: str, name: str) -> str | None:
        path = os.path.normpath(os.path.join(directory, name.replace("\\", "/")))
        return self.files.get(self.key(path.replace(os.sep, "/")))

    def resolve(self, quote: str, name: str, stack: list[str],
                includes: list[str]) -> str | None:
        if quote == '"':
            for including in reversed(stack):
                hit = self.find(os.path.dirname(including), name)
                if hit:
                    return hit
        for directory in includes:
            hit = self.find(directory, name)
            if hit:
                return hit
        return None


def _edges(tree: Tree, source: str, includes: list[str], read) -> dict:
    """{(including file, spelled name, directories of its includers): file}
    for everything `source` reaches (every `#if` arm taken)."""
    found: dict = {}
    seen = set()

    def visit(path: str, stack: list[str]) -> None:
        directories = tuple(dict.fromkeys(os.path.dirname(p) for p in reversed(stack)))
        if (path, directories) in seen:
            return
        seen.add((path, directories))
        for quote, name in _INCLUDE.findall(read(path)):
            hit = tree.resolve(quote, name, stack, includes)
            if hit is None:
                continue                 # a toolchain header
            found[(path, name, directories)] = hit
            if hit not in stack:
                visit(hit, [*stack, hit])
    visit(source, [source])
    return found


def manifests() -> list[tuple[str, Path]]:
    out = [("game", ROOT / "config/units.toml")]
    out += [(path.name.split(".")[1], path)
            for path in sorted((ROOT / "config").glob("units.*.toml"))]
    return out


def rename_prefix(name: str) -> str:
    """An include spelling after the move: only a directory prefix follows."""
    head, slash, tail = name.replace("\\", "/").partition("/")
    return DIRECTORIES[head] + slash + tail if slash and head in DIRECTORIES else name


def new_includes(includes: list[str]) -> list[str]:
    """A manifest's include list after the move."""
    if "include" not in includes or "include/Game" in includes:
        return includes
    at = includes.index("include")
    return includes[:at] + INCLUDE_LIST + includes[at + 1:]


def check(files: list[str], table: dict[str, str]) -> list[str]:
    """Every include of every unit that would open another file after the
    move (empty: none). Runs on the tree before the move."""
    if not table:
        return []
    contents: dict[str, str] = {}

    def read(path: str) -> str:
        if path not in contents:
            try:
                contents[path] = (ROOT / path).read_text(encoding="latin-1")
            except OSError:
                contents[path] = ""
        return contents[path]

    interesting = [name for name in files
                   if name.startswith(("src/", "include/", "vendor/"))]
    back = {new: old for old, new in table.items()}

    def read_after(path: str) -> str:
        text = read(back.get(path, path))
        return _INCLUDE.sub(
            lambda m: m[0].replace(m[2], rename_prefix(m[2])), text)

    problems = []
    for image, manifest, exact in [(image, manifest, exact) for exact in (False, True)
                                   for image, manifest in manifests()]:
        before = Tree(interesting, exact)
        after = Tree([table.get(name, name) for name in interesting], exact)
        reader = "Clang" if exact else "CL"
        data = tomllib.loads(manifest.read_text())
        includes = [d for d in data["build"]["includes"] if not d.startswith("build/")]
        includes_after = new_includes(includes)
        for unit in data["unit"]:
            source = unit["source"]
            old = _edges(before, source, includes, read)
            new = _edges(after, table.get(source, source), includes_after, read_after)
            expected = {}
            for (path, name, _dirs), hit in old.items():
                expected.setdefault((table.get(path, path), rename_prefix(name)),
                                    set()).add(table.get(hit, hit))
            got = {}
            for (path, name, _dirs), hit in new.items():
                got.setdefault((path, name), set()).add(hit)
            for key in sorted(set(expected) | set(got)):
                if expected.get(key) != got.get(key):
                    problems.append(
                        f"{reader}: {image}:{unit['unit']}: {key[0]} includes \"{key[1]}\": "
                        f"{sorted(expected.get(key, ['-']))} becomes "
                        f"{sorted(got.get(key, ['-']))}")
    return sorted(set(problems))


# ---------------------------------------------------------------- references ---

#: Tracked files whose text is not rewritten: this script, the generated
#: build.ninja (homm3.build.configure writes it again) and the pristine
#: vendor trees.
def rewritable(name: str) -> bool:
    if name in ("scripts/tools/restructure-tree.py", "build.ninja"):
        return False
    if name.startswith("vendor/"):
        return name == "vendor/README.md" or name.startswith(VICTOR + "/")
    # Unit tests build their own trees (`src/hero.cpp` in a temporary
    # directory, `sources = "editor"` in a pin of their own): the names they
    # spell are theirs. TEST_FILES lists the ones that read the checkout.
    if "/test_" in name and name.startswith("scripts/"):
        return name in TEST_FILES or name in LITERALS
    return True


#: Unit tests that name files of the checkout itself.
TEST_FILES: tuple[str, ...] = (
    "scripts/homm3/clean/test_source.py",
    "scripts/homm3/mac/test_addresses.py",
    "scripts/homm3/retail_labels/test_image_view.py",
    "scripts/homm3/test_land.py",
)


def former(path: str) -> list[str]:
    """Where a file of the new layout stood before the move (the reference
    table also covers a tree that is already moved, so a reference a later
    commit brings in under an old path is still rewritten)."""
    parts = path.split("/")
    name = parts[-1]
    back = {new: old for old, new in DIRECTORIES.items()}
    if path.startswith(VICTOR + "/") and len(parts) == 3:
        return [f"src/{name}"] if name.endswith(".cpp") else \
               [f"include/{name}"] if name in VICTOR_HEADERS else []
    if parts[0] not in ("src", "include") or len(parts) < 3:
        return []
    top, folder, rest = parts[0], parts[1], parts[2:]
    out = []
    if folder in back:
        out.append("/".join((top, back[folder], *rest)))
    if len(rest) == 1 and folder in ("Game", "ResourceManager", "Editor"):
        flat = f"{top}/{name}"
        if destination(flat) == path:
            out.append(flat)
    return out


def references(files: list[str], table: dict[str, str]) -> dict[str, str]:
    """{old path: new path} of every file of the new layout: those that move
    now and those that already stand in their folder."""
    result = dict(table)
    for name in files:
        if name not in table:
            for old in former(name):
                result.setdefault(old, name)
    return result


_PATH = re.compile(r"(?<![\w./\\-])((?:\.\./)*)((?:src|include)/[A-Za-z0-9_./-]*[A-Za-z0-9_/-])")
_PREFIXED = re.compile(r"(?<![\w./\\-])(%s)/(?=[A-Za-z0-9_.-]+\.(?:h|cpp|rc|pch)\b)"
                       % "|".join(sorted(DIRECTORIES, key=len, reverse=True)))
_PCH_FLAG = re.compile(r"(/Y[cu]\"?)(%s)/" % "|".join(sorted(DIRECTORIES, key=len, reverse=True)))
_PCH_STEM = re.compile(r"(?<![\w./-])(%s)_(stdafx)\b" % "|".join(sorted(DIRECTORIES, key=len, reverse=True)))
_SOURCES_PIN = re.compile(r'^(sources = )"(%s)"' % "|".join(DIRECTORIES), re.M)


def identity(path: str) -> str:
    """The digest homm3.core.msvc_names.anonymous_namespaces gives the
    anonymous namespace of the source `path` (`?A0x<digest>@`): reviewed
    tables and the score ledger key rows on it."""
    import hashlib
    return hashlib.sha256(path.encode("utf-8")).hexdigest()[:16]


def rewrite(text: str, table: dict[str, str], unknown: set[str] | None = None) -> str:
    """`text` with every reference to a moved path respelled."""
    def path(match: re.Match) -> str:
        token = match[2]
        if token in table:
            return match[1] + table[token]
        parts = token.rstrip("/").split("/")
        if len(parts) >= 2 and parts[1] in DIRECTORIES:
            parts[1] = DIRECTORIES[parts[1]]
            return match[1] + "/".join(parts) + ("/" if token.endswith("/") else "")
        if (unknown is not None and len(parts) == 2
                and re.search(r"\.(?:cpp|c|h|rc)$", parts[1])):
            unknown.add(token)
        return match[0]
    text = _PATH.sub(path, text)
    text = _PREFIXED.sub(lambda m: DIRECTORIES[m[1]] + "/", text)
    text = _PCH_FLAG.sub(lambda m: m[1] + DIRECTORIES[m[2]] + "/", text)
    text = _PCH_STEM.sub(lambda m: DIRECTORIES[m[1]] + "_" + m[2], text)
    digests = _digests(table)
    return _DIGEST.sub(lambda m: "A0x" + digests.get(m[1], m[1]), text)


_DIGEST = re.compile(r"A0x([0-9a-f]{16})(?![0-9a-f])")
_DIGESTS: dict[int, dict[str, str]] = {}


def _digests(table: dict[str, str]) -> dict[str, str]:
    """{digest of an old source path: digest of its new path}."""
    if id(table) not in _DIGESTS:
        _DIGESTS[id(table)] = {identity(old): identity(new) for old, new in table.items()
                               if old.endswith((".cpp", ".c"))}
    return _DIGESTS[id(table)]


def rewrite_manifest(text: str) -> str:
    """A unit manifest's `includes = [...]` with INCLUDE_LIST for `include`."""
    def block(match: re.Match) -> str:
        if '"include/Game"' in match[0]:
            return match[0]
        lines = "".join(f'  "{name}",\n' for name in INCLUDE_LIST)
        return match[0].replace('  "include",\n', lines, 1)
    return re.sub(r"^includes = \[\n(?:  .*\n)*?\]", block, text, flags=re.M)


#: Files of the map editor's folders the game compiles as its own: the pin's
#: `shared` (homm3.core.images.shared).
def shared_files(files: list[str]) -> list[str]:
    return sorted(name for name in files
                  if (name.startswith("src/Editor/")
                      and name.rpartition("/")[2].rpartition(".")[0] in EDITOR_SOURCES)
                  or (name.startswith("include/Editor/")
                      and name.rpartition("/")[2] in EDITOR_HEADERS))


def rewrite_project(text: str, shared: list[str]) -> str:
    text = _SOURCES_PIN.sub(lambda m: f'{m[1]}"{DIRECTORIES[m[2]]}"', text)
    if "\nshared = [" in text or not shared:
        return text
    rows = "".join(f'  "{name}",\n' for name in shared)
    addition = (
        "# Files of the editor's project that the game compiles too: the random-map\n"
        "# generator and the object types lived with the map editor (retail\n"
        "# `Editor\\ObjectType.cpp`, `Editor\\TerrainPlacement.cpp`). Their plain\n"
        "# VA()/DATA() claims spell the game's addresses, as every shared source's;\n"
        "# the editor's own are VA_AT(h3maped, ...) (homm3.core.images.shared).\n"
        f"shared = [\n{rows}]\n")
    return text.replace('sources = "Editor"\n', 'sources = "Editor"\n' + addition, 1)


VICTOR_README = """# Victor Image Processing Library

The Victor Image Processing Library (Catenary Systems) is third-party code
that retail links statically: a Visual C++ 5.0 archive, whose objects sit
behind the game's own in every image (`HEROES3.EXE` 0x603590..0x604823, and
both editors). The game reads PCX files through it (`pcxinfo`, `allocimage`,
`loadpcx`, `flipimage`, `freeimage`).

No upstream source is available. Unlike every other directory of `vendor/`,
the sources here are **reconstructed from the retail objects**, as the
project's own sources are: they carry `VA()`/`DATA()` claims, are compiled
with Visual C++ 5.0 SP3 (`compiler = "msvc5.0"` in `config/units*.toml`) and
are compared with retail byte for byte. The file names are ours.

- `pcx.h`: the library's interface as the callers see it (`imgdes`,
  `PcxData` and the entry points; the Dreamcast type stream names the
  members).
- `victor.h`: declarations the reconstructed sources share.
- `victor*.cpp`: one file per retail object.

See [docs/vc6/victor-library.md](../../docs/vc6/victor-library.md).
"""

AGENTS_OLD = ("Keep `vendor/` pristine; zlib's address-to-symbol mapping belongs in\n"
              "`config/retail/zlib-map.tsv`.")
AGENTS_NEW = ("Keep `vendor/` pristine, except `vendor/victor/`, whose sources are\n"
              "reconstructed from the retail objects (see its README). zlib's\n"
              "address-to-symbol mapping belongs in `config/retail/zlib-map.tsv`.")


#: homm3.projects places each project file where its sources are, and two of
#: its tests spell places of the checkout. Those tests otherwise build trees
#: of their own, so only these literals change, behind the marker:
#: {file: (marker, [(old, new)])}.
LITERALS = {
    "scripts/homm3/projects/test_projects.py": (
        "def test_command_writes_into_an_untracked_directory_by_default", [
            ("""            "Heroes3.sln", "Heroes3.upgrade.md", "Heroes3.vcxproj", "Heroes3.vcxproj.filters",
            "ResourceManager.vcxproj", "ResourceManager.vcxproj.filters",
            "campaign_editor/Campaign Editor.vcxproj",
            "campaign_editor/Campaign Editor.vcxproj.filters",
            "editor/Map Editor.vcxproj", "editor/Map Editor.vcxproj.filters"])""",
             """            "CampaignEditor/Campaign Editor.vcxproj",
            "CampaignEditor/Campaign Editor.vcxproj.filters",
            "Editor/Map Editor.vcxproj", "Editor/Map Editor.vcxproj.filters",
            "Game/Heroes3.vcxproj", "Game/Heroes3.vcxproj.filters",
            "Heroes3.sln", "Heroes3.upgrade.md",
            "ResourceManager/ResourceManager.vcxproj",
            "ResourceManager/ResourceManager.vcxproj.filters"])""")]),
    "scripts/homm3/projects/test_dsp2vcxproj.py": (
        "class TreeWorkspaceTest", [
            ('.startswith("..\\\\include;")', '.startswith("..\\\\..\\\\include\\\\Game;")'),
            ('"editor/stdafx.h"', '"Editor/stdafx.h"'),
            ('"campaign_editor/stdafx.h"', '"CampaignEditor/stdafx.h"'),
            ('"..\\\\gzinflatebuf.cpp"', '"..\\\\Game\\\\gzinflatebuf.cpp"'),
            ('"..\\\\ResourceManager.vcxproj"',
             '"..\\\\ResourceManager\\\\ResourceManager.vcxproj"'),
            ('"editor\\\\Map Editor.vcxproj"', '"Editor\\\\Map Editor.vcxproj"'),
            ('xml.metadata("ClCompile", "bitmap16.cpp")',
             'xml.metadata("ClCompile", "..\\\\ResourceManager\\\\bitmap16.cpp")'),
            ('xml.metadata("ClCompile", "rmg.cpp")',
             'xml.metadata("ClCompile", "..\\\\Editor\\\\rmg.cpp")')]),
}


def read_text(path: Path) -> tuple[str, str] | None:
    data = path.read_bytes()
    if b"\0" in data:
        return None
    for encoding in ("utf-8", "latin-1"):
        try:
            return data.decode(encoding), encoding
        except UnicodeDecodeError:
            continue
    return None


def apply(files: list[str], table: dict[str, str]) -> int:
    batches: dict[str, list[str]] = {}       # no file changes its name
    for old, new in sorted(table.items()):
        batches.setdefault(new.rpartition("/")[0], []).append(old)
    for directory, names in batches.items():
        (ROOT / directory).mkdir(parents=True, exist_ok=True)
        for at in range(0, len(names), 100):
            subprocess.run(["git", "mv", "-k", *names[at:at + 100], directory + "/"],
                           cwd=ROOT, check=True)
    for folder in DIRECTORIES:               # a case-only rename leaves these
        for top in ("src", "include"):
            leftover = ROOT / top / folder
            if leftover.is_dir() and not any(leftover.rglob("*")):
                leftover.rmdir()
    files = tracked()
    table = references(files, table)
    shared = shared_files(files)
    unknown: set[str] = set()
    changed = []
    rekeyed: list[tuple] = []
    for name in files:
        if not rewritable(name):
            continue
        path = ROOT / name
        if not path.is_file() or path.is_symlink():
            continue
        loaded = read_text(path)
        if loaded is None:
            continue
        text, encoding = loaded
        new = text if name in LITERALS else rewrite(text, table, unknown)
        if name.startswith("config/units") and name.endswith(".toml"):
            new = rewrite_manifest(new)
        if name == "config/project.toml":
            new = rewrite_project(new, shared)
        if name == "AGENTS.md":
            new = new.replace(AGENTS_OLD, AGENTS_NEW)
        if name in LITERALS:
            marker, rules = LITERALS[name]
            head, found, tail = new.partition(marker)
            for before, after in rules:
                if before in tail:
                    tail = tail.replace(before, after)
                elif after not in tail:
                    print(f"[restructure] {name}: {before!r} is not there any more; "
                          "respell that expectation by hand")
            new = head + found + tail
        if new != text:
            path.write_text(new, encoding=encoding)
            changed.append(name)
            if name.startswith("config/match_baseline"):
                # the score ledger: a key rename only, every row printed
                for before, after in zip(text.splitlines(), new.splitlines()):
                    if before != after:
                        rekeyed.append((name, before.split("\t")[:2], after.split("\t")[1]))
    readme = ROOT / VICTOR / "README.md"
    if (ROOT / VICTOR).is_dir() and not readme.exists():
        readme.write_text(VICTOR_README)
        subprocess.run(["git", "add", str(readme)], cwd=ROOT, check=True)
        changed.append(f"{VICTOR}/README.md")
    print(f"[restructure] {len(changed)} file(s) rewritten")
    for name in changed:
        print(f"  {name}")
    for name, (unit, before), after in rekeyed:
        print(f"[restructure] {name}: {unit}: {before} -> {after}")
    for token in sorted(unknown):
        print(f"[restructure] left as written (no such file): {token}")
    print("[restructure] now run, inside `nix develop .#build`:\n"
          "  python3 -m homm3.build.configure                      (game: build.ninja is tracked)\n"
          "  HOMM3_IMAGE=h3maped python3 -m homm3.build.configure\n"
          "  HOMM3_IMAGE=h3ccmped python3 -m homm3.build.configure\n"
          "  homm3 projects write && homm3 projects check           (the .dsp/.dsw files follow the sources;\n"
          "                                                         then `git add -A src` for the new ones)\n"
          "  homm3 claim-comments\n"
          "  for K in game h3maped h3ccmped: HOMM3_IMAGE=$K python3 -m homm3.cleanliness.board\n"
          "    (Victor's sources leave the game's board with vendor/: the build rolls the two\n"
          "     floors down, .cpp-local views and .cpp-local enums)\n"
          "then build the three images in order (`homm3 build`); it stops at the editors'\n"
          "`placements` gate: their config/retail/<image>/placements.tsv spells every\n"
          "anonymous-namespace scope with its path and number, which moved for the\n"
          "tree-spelled shared units. Regenerate and build again:\n"
          "  homm3 --image h3maped placements --write && homm3 --image h3ccmped placements --write\n"
          "  homm3 build\n"
          "Do not judge scores from `delink --unit`/`build --fast` before that: generated\n"
          "claims of the owning image and stale placements name the old scopes.")
    return 0


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    action = parser.add_mutually_exclusive_group(required=True)
    action.add_argument("--table", action="store_true", help="print old -> new")
    action.add_argument("--check", action="store_true",
                        help="compare include resolution before and after")
    action.add_argument("--apply", action="store_true", help="move and rewrite")
    action.add_argument("--resume", action="store_true",
                        help="finish an interrupted --apply (the include check "
                             "cannot read a half-moved tree and is skipped)")
    arguments = parser.parse_args(argv)
    files = tracked()
    table = moves(files)
    if arguments.table:
        for old in sorted(table):
            print(f"{old}\t{table[old]}")
        return 0
    if arguments.resume:
        return apply(files, table)
    problems = check(files, table)
    for problem in problems:
        print(f"[restructure] {problem}")
    print(f"[restructure] {len(table)} file(s) to move; include resolution: "
          + ("unchanged" if not problems else f"{len(problems)} difference(s)"))
    if arguments.check or problems:
        return 1 if problems else 0
    return apply(files, table)


if __name__ == "__main__":
    raise SystemExit(main())

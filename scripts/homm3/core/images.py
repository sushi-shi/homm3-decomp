"""homm3.core.images - the linked programs this repository reconstructs.

The game (`HEROES3.EXE`, config/project.toml `[inputs.retail]`) is the default
image `game`. Every other `[inputs.<key>]` row carrying `image = true` is a
further image keyed by `<key>`; the GOG Complete map editor is `h3maped`.

The selected image (`homm3 --image KEY`, exported to child processes as
`$HOMM3_IMAGE`) decides which retail executable, which config/retail table
set and which generated trees a command reads. The game keeps config/retail/
and build/; another image keeps config/retail/<image>/ and build/<image>/.
This module only reads the pins; homm3.core.paths spells the directories.
"""
from __future__ import annotations

import os
import tomllib
from functools import lru_cache
from pathlib import Path

#: Environment variable carrying the selected image to every child process.
IMAGE_ENV = "HOMM3_IMAGE"
DEFAULT_IMAGE = "game"
#: The game's pin in config/project.toml.
GAME_INPUT = "retail"


def pins(root: Path) -> dict:
    project = Path(root) / "config/project.toml"
    if not project.is_file():
        return {}                         # a bare tree pins only the game
    with project.open("rb") as stream:
        return tomllib.load(stream).get("inputs", {})


def images(root: Path) -> list[str]:
    """The pinned image keys: the game first, then each `image = true` pin."""
    return [DEFAULT_IMAGE] + [key for key, row in pins(root).items()
                              if row.get("image") is True]


def selected(root: Path) -> str:
    """The selected image; an unknown key is an error, never a fallback."""
    key = os.environ.get(IMAGE_ENV) or DEFAULT_IMAGE
    if key == DEFAULT_IMAGE:
        return key
    known = images(root)
    if key not in known:
        raise RuntimeError(f"${IMAGE_ENV}={key!r} is not a pinned image "
                           f"(config/project.toml: {known})")
    return key


def source_dir(image: str, root: Path) -> str:
    """The directory name of an image's own sources and headers, under src/
    and include/: the pin's `sources` (the original's directory, such as
    the map editor's `editor`), else its key."""
    return pins(root).get(input_key(image), {}).get("sources", image)


def foreign_trees(root: Path, image: str | None = None) -> tuple[Path, ...]:
    """The src/ and include/ subdirectories of every image but the selected
    one (or `image`): their VA()/DATA() claims spell another image's
    addresses, so the selected image's scans never read them. A file the
    pin lists as `shared` is the exception (`foreign`, `owner`)."""
    return _foreign_trees(str(Path(root).resolve()), image or selected(root))


def own_trees(image: str, root: Path) -> tuple[Path, ...]:
    """An editor image's own src/ and include/ subdirectories; the game owns
    every file outside the other images' trees, so it has none of its own.
    Whether one file of such a tree is the image's own is `owned`."""
    if image == DEFAULT_IMAGE:
        return ()
    name = source_dir(image, Path(root))
    root = Path(root).resolve()
    return (root / "src" / name, root / "include" / name)


@lru_cache(maxsize=8)
def _foreign_trees(root: str, chosen: str) -> tuple[Path, ...]:
    out = []
    for key in images(Path(root))[1:]:
        if key != chosen:
            name = source_dir(key, Path(root))
            out += [Path(root) / "src" / name, Path(root) / "include" / name]
    return tuple(out)


@lru_cache(maxsize=8)
def _shared(root: str) -> frozenset:
    return frozenset((Path(root) / name).resolve()
                     for row in pins(Path(root)).values() if row.get("image") is True
                     for name in row.get("shared", ()))


def shared(root: Path) -> frozenset:
    """The files of the images' own trees that the game compiles as its own
    (every pin's `shared`): the map editor's project held the random-map
    generator and the object types, which the game links too. Their plain
    VA()/DATA() claims spell the game's addresses, as those of every source
    outside the images' trees; the image's own are VA_AT(<image>, ...)."""
    return _shared(str(Path(root).resolve()))


def owner(path: Path, root: Path) -> str:
    """The image whose addresses the plain claims of `path` spell: the image
    whose tree holds it, unless the pin lists it as `shared`; else the game."""
    path = Path(path).resolve()
    if path in shared(root):
        return DEFAULT_IMAGE
    for key in images(Path(root))[1:]:
        if any(tree in path.parents for tree in own_trees(key, root)):
            return key
    return DEFAULT_IMAGE


def owned(path: Path, root: Path, image: str | None = None) -> bool:
    """Whether `path` is the selected image's (or `image`'s) own file."""
    return owner(path, root) == (image or selected(root))


def foreign(path: Path, root: Path, image: str | None = None) -> bool:
    """Whether `path` is the own file of an image other than the selected
    one (or `image`): in that image's tree (foreign_trees) and not shared."""
    trees = foreign_trees(root, image)
    if not trees:
        return False
    path = Path(path).resolve()
    return any(tree in path.parents for tree in trees) and path not in shared(root)


def own_files(root: Path, top: str, image: str | None = None) -> list[Path]:
    """The files below `top` (`src` or `include`) whose plain claims are the
    selected image's (or `image`'s), sorted: for the game everything that is
    not another image's own, for another image its tree less the shared
    files."""
    root = Path(root)
    image = image or selected(root)
    if image == DEFAULT_IMAGE:
        tree = root / top
        return [path for path in sorted(tree.rglob("*"))
                if not foreign(path, root, image)] if tree.is_dir() else []
    tree = root / top / source_dir(image, root)
    common = shared(root)
    return [path for path in sorted(tree.rglob("*"))
            if path.resolve() not in common] if tree.is_dir() else []


#: Directories of vendor/ whose sources are reconstructed here from retail's
#: objects and carry VA()/DATA() claims like those of src/ (the Victor Image
#: Processing Library: no upstream source; vendor/victor-4.11/README.md). Every
#: other vendor/ tree is pristine, and no scan of ours counts it.
RECONSTRUCTED = ("vendor/victor-4.11",)


def is_source(relative: str) -> bool:
    """Whether the checkout-relative path `relative` is a reconstructed
    source: below src/ or a RECONSTRUCTED directory (zlib's sources are not;
    their claims are config/retail/zlib-map.tsv)."""
    return relative.startswith("src/") or any(
        relative.startswith(tree + "/") for tree in RECONSTRUCTED)


def claim_roots(root: Path, tops: tuple[str, ...] = ("src", "include")) -> list[Path]:
    """The directories whose files may carry claims: `tops` and the
    RECONSTRUCTED directories, those that exist."""
    root = Path(root)
    return [path for path in (*(root / top for top in tops),
                              *(root / tree for tree in RECONSTRUCTED))
            if path.is_dir()]


def input_key(image: str) -> str:
    """The `[inputs.*]` row that pins the image's executable."""
    return GAME_INPUT if image == DEFAULT_IMAGE else image


_PREFIXES = ("build/gen", "build/objdiff", "build/delink", "build/pdb",
             "build/exe", "config/retail")
#: Per-image tables spelled `<stem>.<image>.tsv` beside the game's.
_SUFFIXED = ("config/match_baseline.tsv", "config/generated_code_baseline.tsv",
             "config/link_diff.tsv", "config/link_unplaced.tsv", "config/link_state.tsv",
             "config/forced_link.tsv")


def path(rel: str, image: str | None = None) -> str:
    """Spell a game-relative per-image path for the selected image.

    `build/{gen,objdiff,delink,pdb,exe}...` gain the image directory
    (`build/<image>/gen...`), `config/retail...` its table directory
    (`config/retail/<image>...`), and the ledger and unit manifest their
    image suffix (`config/match_baseline.<image>.tsv`, `config/units.<image>.toml`,
    the link comparison's `config/link_{diff,unplaced,state}.<image>.tsv`, the
    forced link's `config/forced_link.<image>.tsv`).
    The game's spellings are returned unchanged."""
    key = image or os.environ.get(IMAGE_ENV) or DEFAULT_IMAGE
    if key == DEFAULT_IMAGE:
        return rel
    for prefix in _PREFIXES:
        if rel == prefix or rel.startswith(prefix + "/"):
            head, _, tail = prefix.partition("/")
            return f"{head}/{tail}/{key}{rel[len(prefix):]}" if head == "config" \
                else f"build/{key}/{tail}{rel[len(prefix):]}"
    if rel in _SUFFIXED:
        return f"{rel.removesuffix('.tsv')}.{key}.tsv"
    if rel == "config/units.toml":
        return f"config/units.{key}.toml"
    if rel == "build.ninja":
        return f"build/{key}/build.ninja"
    return rel

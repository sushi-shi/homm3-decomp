"""Pinned, user-supplied executable inputs.

Executables are supplied explicitly and staged under ignored build/orig/.
No sibling checkout or implicit source-directory search is needed.
"""
from __future__ import annotations

from dataclasses import dataclass
import hashlib
import os
from pathlib import Path
import sys
import tempfile

from homm3.core import common
from homm3.core import images as _images
from homm3.core.project import Project


class InputError(ValueError):
    """A required input is missing, unreadable, or differs from its pinned bytes."""


@dataclass(frozen=True)
class Executable:
    name: str
    destination: Path
    size: int
    sha256: str
    env_var: str
    option: str


_project = Project(common.HOMM3_DIR)
#: The selected image's executable (homm3.core.images); the game by default.
RETAIL = _project.executable(_images.input_key(common.IMAGE))
#: The game executable, whatever image is selected.
GAME = _project.executable(_images.GAME_INPUT)
DREAMCAST = _project.executable('dreamcast')
MAC = _project.executable('mac')


def _verify(data: bytes, path: Path, *, size: int, sha256: str) -> None:
    if len(data) != size:
        raise InputError(f"{path}: size {len(data)} != pinned {size}")
    digest = hashlib.sha256(data).hexdigest()
    if digest != sha256:
        raise InputError(f"{path}: sha256 {digest} != pinned {sha256}")


def read_verified(executable: Executable, path: Path) -> bytes:
    try:
        data = path.read_bytes()
    except OSError as exc:
        raise InputError(f"cannot read {executable.name} at {path}: {exc}") from exc
    _verify(data, path, size=executable.size, sha256=executable.sha256)
    return data


def is_staged(executable: Executable) -> bool:
    """Cheap availability test (no hashing) for tests that need a real input:
    an explicit environment path or an initialized staged copy exists."""
    return bool(os.environ.get(executable.env_var)) or executable.destination.is_file()


def requires_staged(executable: Executable) -> str:
    """unittest skip reason naming the missing input and how to provide it."""
    return (f"requires the staged {executable.name}; set ${executable.env_var} "
            f"or run `homm3 init {executable.option} /absolute/path/to/EXE`")


def stage_executable(executable: Executable, source: str | Path | None = None) -> Path:
    """CLI path > environment path > verified staged copy; no implicit fallbacks.

    Validate before writing, and replace atomically so interrupted initialization
    cannot leave a partial executable. An explicit valid source can repair a bad
    staged copy; a bad explicit source is rejected even if a good copy exists.
    """
    supplied = source if source is not None else os.environ.get(executable.env_var)
    destination = executable.destination
    if supplied is None:
        if not destination.is_file():
            raise InputError(
                f"{executable.name} not initialized; set ${executable.env_var} "
                f"or run `homm3 init {executable.option} /absolute/path/to/EXE`")
        read_verified(executable, destination)
        return destination

    path = Path(supplied).expanduser().resolve()
    data = read_verified(executable, path)
    temporary = None
    try:
        if destination.is_file() and destination.read_bytes() == data:
            return destination
        destination.parent.mkdir(parents=True, exist_ok=True)
        with tempfile.NamedTemporaryFile(dir=destination.parent, delete=False) as fh:
            temporary = Path(fh.name)
            fh.write(data)
        temporary.replace(destination)
    except OSError as exc:
        raise InputError(f"cannot stage {executable.name} at {destination}: {exc}") from exc
    finally:
        if temporary is not None:
            temporary.unlink(missing_ok=True)
    print(f"[homm3] {executable.name} verified and copied: {path} -> {destination}",
          file=sys.stderr)
    return destination


def read_dreamcast_exe(project: Project | None = None) -> bytes:
    executable = project.executable("dreamcast") if project else DREAMCAST
    return read_verified(executable, stage_executable(executable))


def dreamcast_symbols(project: Project | None = None):
    """Read NB11 records embedded in the verified Dreamcast executable."""
    from homm3.core import nb11
    return nb11.parse(read_dreamcast_exe(project))


LOKI_DYNSYM = "orig/editors/loki-1.0/h3maped.dynsym.tsv"


def loki_dynsym(root: Path | None = None) -> Path | None:
    """The Loki map editor's dynamic-symbol table, or None when absent.

    It is not a staged input: it sits in the `orig/` folder beside the main
    checkout. `HOMM3_LOKI_DYNSYM` names it explicitly; otherwise it is looked
    up beside this checkout and beside the main checkout of a worktree (the
    parent of git's common directory), so no machine path is written down.
    """
    import os
    import subprocess
    env = os.environ.get("HOMM3_LOKI_DYNSYM")
    if env:
        return Path(env) if Path(env).is_file() else None
    root = Path(root or common.HOMM3_DIR)
    bases = [root.parent]
    common_dir = subprocess.run(["git", "rev-parse", "--path-format=absolute",
                                 "--git-common-dir"], cwd=root,
                                capture_output=True, text=True).stdout.strip()
    if common_dir:
        bases.append(Path(common_dir).parent.parent)
    # The originals folder is `orig/` or `homm3-orig/` beside the checkout.
    candidates = [base / folder / LOKI_DYNSYM.removeprefix("orig/")
                  for base in bases for folder in ("orig", "homm3-orig")]
    return next((path for path in candidates if path.is_file()), None)

"""Install the optional, read-only H3ERA resource directory separately from saves."""
import argparse
from hashlib import file_digest
import json
import os
from pathlib import Path
import shutil
import tempfile


MARKER = "h3era-resources.json"


def default_root():
    if os.getenv("H3ERA_RESOURCES"):
        return Path(os.environ["H3ERA_RESOURCES"])
    if os.getenv("H3ERA_HOME"):
        return Path(os.environ["H3ERA_HOME"]) / "resources"
    base = Path(os.getenv("XDG_DATA_HOME", ""))
    if not base.is_absolute():
        base = Path.home() / ".local" / "share"
    return base / "h3era" / "resources"


def inventory(root):
    marker = root / MARKER
    if root.is_symlink() or marker.is_symlink() or not marker.is_file():
        raise ValueError(f"{root} is not a managed resource directory")
    manifest = json.loads(marker.read_text(encoding="utf-8"))
    if (not isinstance(manifest, dict) or manifest.get("format") != "h3era-resources-1"
            or not isinstance(manifest.get("sha256"), dict) or not manifest["sha256"]):
        raise ValueError(f"Invalid manifest at {marker}")
    expected = manifest["sha256"]
    paths = {MARKER}
    for path in expected:
        item = Path(path)
        if item.is_absolute() or ".." in item.parts or not item.parts:
            raise ValueError(f"Invalid resource name {path}")
        paths.add(path)
        paths.update(p.as_posix() for p in item.parents)
    for path in root.rglob("*"):
        if path.is_symlink() or path.relative_to(root).as_posix() not in paths:
            raise ValueError(f"Keeping a local addition at {path}. Choose a new destination")
    for path, digest in expected.items():
        file = root / path
        if not file.is_file():
            raise ValueError(f"Missing resource {file}")
        with file.open("rb") as stream:
            if file_digest(stream, "sha256").hexdigest() != digest:
                raise ValueError(f"Resource changed at {file}. Choose a new destination")
    return manifest


def install(source, dest):
    if not dest.is_absolute() or dest.is_symlink():
        raise ValueError("The resource path must be an absolute directory, not a symlink")
    dest = dest.resolve()
    if dest == source or dest in source.parents or source in dest.parents:
        raise ValueError("Use a destination separate from the Nix store payload")
    dest.parent.mkdir(parents=True, exist_ok=True)
    if dest.exists() and any(dest.iterdir()):
        old = inventory(dest)
        new = json.loads((source / MARKER).read_text(encoding="utf-8"))
        if old == new:
            print(f"Resources already up to date at {dest}")
            return

    # Stage beside the destination so a partial copy never becomes playable.
    with tempfile.TemporaryDirectory(dir=dest.parent, prefix=".era-stage-") as directory:
        stage = Path(directory)
        ready = stage / "ready"
        previous = stage / "previous"
        # copytree preserves Nix's 0555 directory mode. A move across
        # parents needs write permission on the moved directory itself.
        ready.mkdir()
        for item in source.rglob("*"):
            target = ready / item.relative_to(source)
            if item.is_dir():
                target.mkdir(exist_ok=True, parents=True)
            else:
                target.parent.mkdir(exist_ok=True, parents=True)
                shutil.copyfile(item, target)
        info = inventory(ready)
        if dest.exists():
            dest.rename(previous)
        try:
            ready.rename(dest)
        except OSError:
            if previous.exists():
                previous.rename(dest)
            raise
    print(f"Installed {len(info['sha256'])} files in {dest}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("destination", type=Path, nargs="?", default=default_root(),
                        help="absolute resource directory (default: %(default)s)")
    args = parser.parse_args()
    try:
        install(Path(os.environ["H3ERA_RESOURCE_PAYLOAD"]).resolve(), args.destination)
    except (ValueError, OSError) as exc:
        parser.exit(1, f"{parser.prog}: {exc}\n")

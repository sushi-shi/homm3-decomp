"""Stage the user's tables and graphics for headless game integration tests."""
import argparse
from pathlib import Path
import shutil
import struct
from tempfile import NamedTemporaryFile
import zlib

tables = {
    "tiny.fnt", "game.pal", "seerhut.txt", "minename.txt", "arraytxt.txt", "priskill.txt", "skilllev.txt",
    "crbanks.txt", "crgen1.txt", "crgen4.txt",
    "townname.txt", "terrname.txt", "randtvrn.txt", "randsign.txt", "building.txt",
    "advevent.txt", "mineevnt.txt", "artevent.txt", "restypes.txt", "plcolors.txt",
    "objects.txt", "objnames.txt", "artraits.txt", "artslots.txt", "crtraits.txt", "cranim.txt", "sstraits.txt",
    "movement.txt", "ballist.txt", "walls.txt", "sptraits.txt", "herospec.txt", "hotraits.txt", "hctraits.txt", "genrltxt.txt",
}
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("archive", type=Path, help="Complete Data/H3bitmap.lod")
parser.add_argument("folder", type=Path, help="test output directory")
args = parser.parse_args()
with args.archive.open("rb") as f:
    magic, version, count = struct.unpack("<4sII", f.read(12))
    if magic != b"LOD\0" or count > 100000:
        parser.error("expected a Complete LOD archive")
    f.seek(92)
    entries = [struct.unpack("<16sIIII", f.read(32)) for _ in range(count)]
    args.folder.mkdir(exist_ok=True, parents=True)
    for raw, offset, size, kind, packed in entries:
        name = raw.partition(b"\0")[0].decode("ascii", "ignore").lower()
        if name not in tables:
            continue
        if max(packed, size) > 1024 * 1024:
            parser.error(f"unexpected size for {name}")
        f.seek(offset)
        data = f.read(packed or size)
        if packed:
            data = zlib.decompressobj().decompress(data, size + 1)
        if len(data) != size:
            parser.error(f"unexpected length for {name}")
        (args.folder / name).write_bytes(data)
        tables.remove(name)
if tables:
    parser.error(f"missing tables: {sorted(tables)}")


def stage_graphics(archive):
    """Map tests need sprites, and actual battle panels also use the LOD bitmap format."""
    with archive.open("rb") as source:
        magic, version, count = struct.unpack("<4sII", source.read(12))
        if magic != b"LOD\0" or count > 100000:
            parser.error(f"expected a Complete graphics archive: {archive}")
    target = args.folder / archive.name.lower()
    if target.is_symlink() or (target.exists() and target.samefile(archive)):
        parser.error(f"the test directory must be separate from the game: {target}")
    if target.exists():
        previous, current = target.stat(), archive.stat()
        if previous.st_size == current.st_size and previous.st_mtime_ns == current.st_mtime_ns:
            return

    # Replace an older masks-only archive atomically. Never open a previous
    # installation for writing, even if it is linked to the game's copy.
    with NamedTemporaryFile(dir=args.folder, delete=False) as temp:
        staged = Path(temp.name)
    try:
        shutil.copy2(archive, staged)
        staged.replace(target)
    finally:
        staged.unlink(missing_ok=True)


for archive in args.archive.parent.iterdir():
    if archive.name.lower() in {"h3sprite.lod", "h3ab_spr.lod", "h3bitmap.lod", "h3ab_bmp.lod"}:
        stage_graphics(archive)

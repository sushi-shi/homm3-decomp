"""Stage just the user's text tables for headless game integration tests."""
import argparse
from pathlib import Path
import struct
import zlib

tables = {
    "objects.txt", "artraits.txt", "artslots.txt", "crtraits.txt", "cranim.txt", "sstraits.txt",
    "movement.txt", "ballist.txt", "sptraits.txt", "herospec.txt", "hotraits.txt", "hctraits.txt", "genrltxt.txt",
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

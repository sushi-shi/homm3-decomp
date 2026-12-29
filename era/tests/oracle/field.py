"""An empty map for cases: open land, a strip of water, two players.

    python3 era/tests/oracle/field.py COMPLETE/Maps OUTPUT.h3m

Every player has a town and a hero. The scenario adds what else it needs with
"place". The pictures and outlines of the objects come from an installed map.

The map "towns" has more for the first player: a town of every kind with a fort
and one without, in rows of nine.
"""
import gzip
from pathlib import Path
import struct
import sys

SIZE = 72
WATER = 60          # columns from here on are sea
GRASS, SEA = 2, 8
# player, town sprite, town type, town entrance, hero, hero sprite, hero place
PLAYERS = [
    (0, b"AVCcasx0.def", 0, (12, 12), 0, b"AH00_e.def", (14, 14)),
    (1, b"AVCinfx0.def", 3, (52, 12), 48, b"AH06_e.def", (50, 14)),
    # Extra seats are south of the optional rows of towns.
    (2, b"AVCcasx0.def", 0, (12, 52), 1, b"AH00_e.def", (14, 50)),
    (3, b"AVCinfx0.def", 3, (52, 52), 49, b"AH06_e.def", (50, 50)),
    (4, b"AVCcasx0.def", 0, (12, 64), 2, b"AH00_e.def", (14, 66)),
    (5, b"AVCinfx0.def", 3, (52, 64), 50, b"AH06_e.def", (50, 66)),
    (6, b"AVCcasx0.def", 0, (26, 64), 3, b"AH00_e.def", (28, 66)),
    (7, b"AVCinfx0.def", 3, (38, 64), 51, b"AH06_e.def", (36, 66)),
]


# The sprites of a town of each kind, by type. No map has the last one, whose outline is that of the others.
KINDS = [b"AVCcasx0.def", b"AVCramx0.def", b"AVCtowx0.def", b"AVCinfx0.def", b"AVCnecx0.def", b"AVCdunx0.def",
         b"AVCstrx0.def", b"AVCftrx0.def", b"avchforx.def"]
TOWNS = [(kind, fort, (8 + kind % 3 * 7 + 21 * (1 - fort), 26 + kind // 3 * 6)) for fort in (1, 0) for kind in range(9)]


def text(value):
    return struct.pack("<I", len(value)) + value


def template(maps, sprite):
    """The entry of a sprite in the object table of some map."""
    wanted = text(sprite).lower()
    for path in sorted(maps.glob("*.h3m")):
        data = gzip.decompress(path.read_bytes())
        at = data.lower().find(wanted)
        if at >= 0:
            return data[at:at + len(wanted) + 42]
    raise SystemExit(f"no map in {maps} has {sprite.decode()}")


def players(seats=2):
    towns = {owner: (kind, place) for owner, _, kind, place, _, _, _ in PLAYERS[:seats]}
    result = b""
    for owner in range(8):
        if owner not in towns:
            result += bytes(9) + b"\xFF" + bytes(5)      # nobody, and no hero
            continue
        kind, (x, y) = towns[owner]
        # human and computer, no behaviour, no choice of town, its main town
        result += bytes([1, 1, 0, 1]) + struct.pack("<H", 1 << kind) + bytes([0, 1, 0, kind, x, y, 0])
        result += bytes([0, 0xFF]) + bytes(5)               # no other hero
    return result


def terrain():
    tiles = bytearray()
    for y in range(SIZE):
        for x in range(SIZE):
            picture = 49 + (x * 7 + y * 13) % 24 if x < WATER else 21 + (x + y * 3) % 12
            tiles += bytes([GRASS if x < WATER else SEA, picture, 0, 0, 0, 0, 0])
    return bytes(tiles)


def town_template(maps, kind):
    if kind < 8:
        return template(maps, KINDS[kind])
    outline = template(maps, KINDS[0])[len(text(KINDS[0])):]
    return text(KINDS[kind]) + outline[:20] + struct.pack("<I", kind) + outline[24:]


def objects(maps, towns=(), seats=2):
    templates, placed = [], []
    sprites = {}
    for owner, town, _, (x, y), hero, sprite, (hx, hy) in PLAYERS[:seats]:
        for name in (town, sprite):
            if name not in sprites:
                sprites[name] = template(maps, name)
            templates.append(sprites[name])
        # The place of an object is its lower right corner, two right of a town's gate.
        placed.append(bytes([x + 2, y, 0]) + struct.pack("<I", len(templates) - 2) + bytes(5)
                      + struct.pack("<I", 100 + owner) + bytes([owner, 0, 0, 0, 0, 1])
                      + bytes(18) + struct.pack("<I", 0) + b"\xFF" + bytes(3))
        placed.append(bytes([hx + 1, hy, 0]) + struct.pack("<I", len(templates) - 1) + bytes(5)
                      + struct.pack("<I", 200 + owner) + bytes([owner, hero, 0, 0, 0, 0, 0, 0, 0, 0xFF, 0, 0xFF, 0, 0])
                      + bytes(16))
    for number, (kind, fort, (x, y)) in enumerate(towns):
        templates.append(town_template(maps, kind))
        placed.append(bytes([x + 2, y, 0]) + struct.pack("<I", len(templates) - 1) + bytes(5)
                      + struct.pack("<I", 300 + number) + bytes([0, 0, 0, 0, 0, fort])
                      + bytes(18) + struct.pack("<I", 0) + b"\xFF" + bytes(3))
    return (struct.pack("<I", len(templates)) + b"".join(templates)
            + struct.pack("<I", len(placed)) + b"".join(placed))


def build(maps, towns=(), seats=2):
    head = struct.pack("<IBIB", 0x1C, 1, SIZE, 0) + text(b"Field") + text(b"A map for tests.") + bytes([1, 0])
    rules = b"\xFF\xFF" + b"\0"                             # defeat all, lose all, no teams
    heroes = b"\xFF" * 20 + bytes(4) + b"\0" + bytes(31)    # all may appear
    allowed = bytes(18) + bytes(9) + bytes(4)               # no artifact, spell or skill is banned
    data = (head + players(seats) + rules + heroes + allowed + struct.pack("<I", 0) + bytes(156)
            + terrain() + objects(maps, towns, seats) + struct.pack("<I", 0) + bytes(124))
    return gzip.compress(data, mtime=0)


if __name__ == "__main__":
    Path(sys.argv[2]).write_bytes(build(Path(sys.argv[1])))

"""Write a self-contained playable SoD test. No installed map or artwork is copied."""

import gzip
from pathlib import Path
from struct import pack


def string(name):
    data = name.encode('ascii')
    return pack('<I', len(data)) + data


def write_map(
    path: Path,
    *,
    banks=(),
    landmarks=(),
    flag=False,
    random_town=False,
    stacks=14,
    goal=None,
    dwelling=False,
    hero=None,
    barrier=False,
    hero_name=None,
    hero_face=None,
    overflow=False,
    fixed=None,
    fixed_at=(12, 4),
    army=None,
):
    size = 36
    raw = bytearray(pack('<IBIB', 28, 1, size, 0))
    raw += string('Two outposts') + string('A roster test with two towns and random wandering armies.')
    raw += bytes([1, 0])
    first = 8 if hero is None else hero // 16
    towns = [(8, 8, first, 'avchforx.def'), (30, 30, 0, 'AVCcasx0.def')]
    for owner, (x, y, faction, _) in enumerate(towns):
        raw += pack('<BBBBHBB', owner == 0, 1, 0, 0, 1 << faction, 0, 1)
        raw += bytes([int(owner != 0 or hero is None), faction, x - 2, y, 0, 1, 255]) + bytes(5)
    raw += (bytes(9) + b'\xff' + bytes(5)) * 6
    raw += b'\xff' if goal is None else pack('<BBBhI', 1, 1, 0, goal, 1000000)
    available = (1 << 144) - 1
    if overflow and hero is not None:
        raise ValueError('Overflow fixture needs a generated hero')
    placed = range(128, 136) if overflow else ([] if hero is None else [hero])
    for number in placed:
        available &= ~(1 << number)
    raw += b'\xff\0' + available.to_bytes(20, 'little') + bytes(5 + 31)
    raw += bytes(18 + 9 + 4 + 4 + 156)
    for y in range(size):
        cell = [9, 0] if barrier and y == size // 2 else [2, 49]
        raw += bytes([*cell, 0, 0, 0, 0, 0]) * size
    templates, places = [], []

    def template(name, kind, subtype, category, blocked, trigger):
        masks = ((1 << 48) - 1 - blocked).to_bytes(6, 'little') + trigger.to_bytes(6, 'little')
        templates.append(string(name) + masks + pack('<HHiiBB16x', 255, 255, kind, subtype, category, 0))
        return len(templates) - 1

    def place(x, y, index, payload=b''):
        places.append(pack('<BBBI5x', x, y, 0, index) + payload)

    for owner, (x, y, faction, name) in enumerate(towns):
        index = template(name, 98, faction, 1, 0xF8F870000000, 1 << 45)
        place(x, y, index, pack('<IB4xB22xB3x', owner + 1, owner, 1, 255))
    if random_town:
        index = template('avchforx.def', 77, 0, 1, 0xF8F870000000, 1 << 45)
        place(29, 8, index, pack('<IB4xB22xB3x', 30, 255, 1, 255))
    for index, hero in enumerate(placed):
        profession = hero // 8
        picture = template(f'ah{profession:02}_.def', 34, profession, 3, 1 << 46, 1 << 46)
        player = pack('<IBBB', 3 + index, 0, hero, hero_name is not None)
        if hero_name is not None:
            player += string(hero_name)
        player += pack('<BB', 0, hero_face is not None)
        if hero_face is not None:
            player += bytes([hero_face])
        player += bytes([0, army is not None])
        if army is not None:
            player += pack('<hH', army, 6) + pack('<hH', -1, 0) * 6
        place(8 + 2 * index, 9, picture, player + pack('<2xBBb18x', 255, 0, -1))
    if fixed is not None:
        place(*fixed_at, template('avwpike.def', 54, fixed, 2, 1 << 47, 1 << 47), pack('<IHB5x', 31, 5, 2))
    if dwelling:
        place(14, 8, template('AVGbasl0.def', 17, 0, 0, 3 << 46, 1 << 47), b'\xff\0\0\0')
    for i, bank in enumerate(banks):
        kind = {7: 85, 8: 24, 9: 84, 10: 25}.get(bank, 16)
        place(3 + 2 * i, 4, template('AVXbnk10.def', kind, bank if kind == 16 else 0, 0, 3 << 46, 1 << 46))
    if flag:
        place(16, 4, template('avxbnk10.def', 64, 0, 0, 0xC0C0 << 32, 1 << 46))
    for i, index in enumerate(landmarks):
        # The project compiler supplies the sprite, masks and global number.
        place(16 + 4 * i, 4, template('placeholder.def', 63, index, 0, 0, 0))
    # Start clear of both towns. Give every tier enough draws to exercise additions.
    tiers = [
        template(f'AVWmon{level}.def', kind, 0, 2, 1 << 47, 1 << 47)
        for level, kind in enumerate([72, 73, 74, 75, 162, 163, 164], 1)
    ]
    for i, index in enumerate(tiers):
        for j in range(stacks):
            place(3 + 2 * j, 12 + 2 * i, index, pack('<IHB5x', 100 + i * stacks + j, 5, 2))
    raw += pack('<I', len(templates)) + b''.join(templates)
    raw += pack('<I', len(places)) + b''.join(places) + bytes(4 + 124)
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(gzip.compress(raw, mtime=0))


if __name__ == '__main__':
    import sys

    write_map(Path(sys.argv[1]))

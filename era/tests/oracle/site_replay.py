"""Compare the released owner's separate replay with the port's saved script state."""

import re
import struct
import zlib

SET_OWNER = "option 879 - capture mills and gardens.erm:141"
SECTION = b"ERA_RuntimeServices.OwnerReplay.v1"
OWNER = rb"ERA_RuntimeServices\.Owner\.(\d{1,10})"


def point(value):
    # Erm_SetObjectOwner, 0x10004ECA, uses the occupied bits of type_point.
    if value & ~0x7ff03ff:
        raise ValueError(f"invalid site location {value:#x}")
    return value & 1023, value >> 16 & 1023, value >> 26


def native_history(path):
    """WoG's saves may have a stale gzip CRC. Check the framing, size and
    RuntimeServices section itself before interpreting the records.
    """
    raw = path.read_bytes()
    if raw[:4] != b"\x1f\x8b\x08\x00":
        raise ValueError("unexpected WoG save header")
    stream = zlib.decompressobj(-zlib.MAX_WBITS)
    try:
        data = stream.decompress(raw[10:])
    except zlib.error as exc:
        raise ValueError("corrupt WoG save") from exc
    if not stream.eof or len(stream.unused_data) != 8 or int.from_bytes(raw[-4:], "little") != len(data):
        raise ValueError("incomplete WoG save")
    marker = struct.pack("<I", len(SECTION)) + SECTION
    start = data.find(marker)
    if start < 0 or data.find(marker, start + 1) >= 0:
        raise ValueError("expected one OwnerReplay.v1 section")
    at = start + len(marker)
    if at + 20 > len(data):
        raise ValueError("truncated OwnerReplay.v1 header")
    size, version, moves, count, stride = struct.unpack_from("<5I", data, at)
    end = at + 4 + size
    if version != 1 or stride != 16 or size != 16 + count * stride or end > len(data):
        raise ValueError("invalid OwnerReplay.v1 header")
    changes = [(step, point(pos), old, new) for step, pos, old, new in
               struct.iter_unpack("<IIii", data[at + 20:end])]
    owners = {}
    for match in re.finditer(OWNER, data):
        # The key also occurs in the script text. Require a named integer.
        name, value = match.span()
        if name < 4 or int.from_bytes(data[name - 4:name], "little") != value - name:
            continue
        if value + 4 > len(data):
            raise ValueError("truncated site owner")
        where = point(int(match[1]))
        owner = struct.unpack_from("<i", data, value)[0] - 1
        if where in owners or not -1 <= owner < 8:
            raise ValueError(f"invalid owner at {where}")
        if owner != -1:
            owners[where] = owner
    return moves, changes, owners


def port_history(blocks, rules, game):
    """Resolve site numbers by their triggers, as CObject::FindTrigger does."""
    shapes = [data for symbol, data in blocks if symbol.startswith("?saveObjectType@NewfullMap@@")]
    objects = b"".join(data for symbol, data in blocks if symbol.startswith("?saveObject@NewfullMap@@"))

    def entrance(site):
        if site < 0 or 5 * site + 5 > len(objects):
            raise ValueError(f"missing map object {site}")
        x, y, z, kind = struct.unpack_from("<BBBH", objects, 5 * site)
        if kind >= len(shapes) or len(shapes[kind]) != 33:
            raise ValueError(f"missing map template {kind}")
        shape = shapes[kind]
        triggers = int.from_bytes(shape[20:26], "little")
        # Six rows of eight squares. The lower right corner is bit 47.
        for up in range(min(6, shape[1])):
            for left in range(min(8, shape[0])):
                if triggers >> (47 - up * 8 - left) & 1 and f"map.{x-left}.{y-up}.{z}.type" in game:
                    return x - left, y - up, z
        raise ValueError(f"no entrance for map object {site}")

    record = {int(key.rsplit(".", 1)[1]): int(value) for key, value in rules.items()
              if key.startswith("saved.SiteReplay.")}
    count = record.get(0, 0)
    if count < 0 or count > len(record) // 2 or max(record, default=0) > 4 * count:
        raise ValueError("invalid SiteReplay entry count")
    changes = []
    for row in range(0, 4 * count, 4):
        step, site, old, new = (record.get(row + col, 0) - 1 for col in range(1, 5))
        changes.append((step, entrance(site), old, new))
    owners = {}
    for key, value in rules.items():
        if key.startswith("saved.SiteOwner."):
            where = entrance(int(key.rsplit(".", 1)[1]))
            if where in owners or not 1 <= int(value) <= 8:
                raise ValueError(f"invalid owner at {where}")
            owners[where] = int(value) - 1
    return changes, owners


def differences(path, native_moves, blocks, rules, game):
    moves, expected, owners = native_history(path)
    found, actual = port_history(blocks, rules, game)
    if moves != native_moves:
        yield "replay.sites.moves", f"original site replay covers {moves} moves, save has {native_moves}"
    if len(expected) != len(found):
        yield "replay.sites.count", f"site captures: original {len(expected)}, port {len(found)}"
    for i, (a, b) in enumerate(zip(expected, found), 1):
        if a != b:
            yield f"replay.sites.{i}", f"site capture {i} (move, entrance, from, to): original {a}, port {b}"
    for pos in sorted(owners.keys() | actual.keys()):
        old, new = owners.get(pos, -1), actual.get(pos, -1)
        if old != new:
            where = "/".join(map(str, pos))
            yield f"site.owner.{where}", f"site owner at {where}: original {old}, port {new}"

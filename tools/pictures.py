"""pictures - the game's bitmaps (.pcx) and sprites (.def), read and written.

A sprite is an 8-bit picture of several frames:

    kind, width, height, groups; 256 colors of 3 bytes
    a group:  number, frames, two unused; a name of 13 bytes and an offset
              for each frame
    a frame:  size, coding, full width and height,
              width, height, left, top of the part that is stored

    +-------------- full width --+
    |        top                 |   Index 0 is transparent; the first eight
    |      +---- width --+       |   are special colors, which the sprites of
    | left |  stored     |       |   buttons do not use.
    |      +-------------+       |
    +----------------------------+
"""
import struct

import numpy

SPECIAL_COLORS = 8       # the first indices: transparent, shadows, a player's color


def bitmap_pixels(data):
    """A LOD bitmap: size, width, height, then indices and an RGB palette,
    or three bytes a pixel. [(width, height, RGB bytes)]."""
    size, width, height = struct.unpack_from('<3I', data)
    pixels = data[12:12 + size]
    if size == width * height:
        palette = numpy.frombuffer(data[12 + size:12 + size + 768], numpy.uint8).reshape(-1, 3)
        return [(width, height, palette[numpy.frombuffer(pixels, numpy.uint8)].tobytes())]
    if size == 3 * width * height:
        # Three bytes a pixel, blue first.
        colors = numpy.frombuffer(pixels, numpy.uint8).reshape(-1, 3)
        return [(width, height, colors[:, ::-1].tobytes())]
    return []


def def_frame(data, offset, palette):
    """One frame of a DEF on its full canvas, as RGB. Indices below 8 are
    the special colors (transparent, shadows, the player's flag) and stay
    as themselves."""
    size, kind, full_width, full_height, width, height, left, top = \
        struct.unpack_from('<8i', data, offset)
    start = offset + 32
    canvas = bytearray(full_width * full_height)

    def put(x, y, values):
        row = (top + y) * full_width + left + x
        canvas[row:row + len(values)] = values

    for y in range(height):
        x = 0
        if kind == 0:
            put(0, y, data[start + y * width:start + (y + 1) * width])
            continue
        if kind == 1:
            position = start + struct.unpack_from('<I', data, start + 4 * y)[0]
            while x < width:
                code, length = data[position], data[position + 1] + 1
                position += 2
                if code == 0xff:
                    put(x, y, data[position:position + length])
                    position += length
                else:
                    put(x, y, bytes([code]) * length)
                x += length
            continue
        if kind == 2:
            position = start + struct.unpack_from('<H', data, start + 2 * y)[0]
        elif kind == 3:
            position = start + struct.unpack_from('<H', data, start + 2 * (width // 32) * y)[0]
        else:
            return None
        while x < width:
            code, length = data[position] >> 5, (data[position] & 0x1f) + 1
            position += 1
            if code == 7:
                put(x, y, data[position:position + length])
                position += length
            else:
                put(x, y, bytes([code]) * length)
            x += length
    colors = numpy.frombuffer(palette[:768], numpy.uint8).reshape(-1, 3).copy()
    colors[:8] = numpy.arange(8)[:, None]
    rgb = colors[numpy.frombuffer(canvas, numpy.uint8)].tobytes()
    return (full_width, full_height, rgb)


def def_pixels(data):
    """Every frame of a DEF, in directory order."""
    count = struct.unpack_from('<I', data, 12)[0]
    palette = data[16:16 + 768]
    position = 16 + 768
    frames = []
    for _ in range(count):
        frame_count = struct.unpack_from('<I', data, position + 4)[0]
        position += 16 + 13 * frame_count
        for k in range(frame_count):
            frame = def_frame(data, struct.unpack_from('<I', data, position + 4 * k)[0], palette)
            if frame:
                frames.append(frame)
        position += 4 * frame_count
    return frames


def pixels(key, data):
    try:
        return def_pixels(data) if key.endswith('.def') else bitmap_pixels(data)
    except (struct.error, IndexError):
        return []


def write_bitmap(width, height, rgb):
    """The .pcx of a 24-bit picture; its pixels are stored blue first."""
    out = bytearray(rgb)
    out[0::3], out[2::3] = rgb[2::3], rgb[0::3]
    return struct.pack('<3I', len(out), width, height) + bytes(out)


def sprite_frames(data):
    """(kind, 768 bytes of palette, [(group, name, width, height, indices)])."""
    kind, _, _, count = struct.unpack_from('<4I', data)
    palette = data[16:16 + 768]
    # The index itself as its color gives the indices back.
    itself = b''.join(bytes([i, i, i]) for i in range(256))
    position = 16 + 768
    frames = []
    for _ in range(count):
        group, frame_count = struct.unpack_from('<2I', data, position)
        names = position + 16
        offsets = names + 13 * frame_count
        for k in range(frame_count):
            name = data[names + 13 * k:names + 13 * k + 13].split(b'\0', 1)[0].decode('latin-1')
            width, height, colors = def_frame(
                data, struct.unpack_from('<I', data, offsets + 4 * k)[0], itself)
            frames.append((group, name, width, height, colors[::3]))
        position = offsets + 4 * frame_count
    return kind, palette, frames


def packed_row(row):
    """A row in coding 1: runs of (FF, length - 1, indices) for what is drawn
    and (index, length - 1) for the special indices below 8, which the game
    leaves out of a button (CSpriteFrame::Draw). So a drawn color never goes
    into the second kind, however often it repeats."""
    out = bytearray()
    x = 0
    while x < len(row):
        end = x + 1
        if row[x] < SPECIAL_COLORS:
            while end < len(row) and end - x < 256 and row[end] == row[x]:
                end += 1
            out.extend(bytes([row[x], end - x - 1]))
        else:
            while end < len(row) and end - x < 256 and row[end] >= SPECIAL_COLORS:
                end += 1
            out.extend(bytes([0xff, end - x - 1]) + row[x:end])
        x = end
    return bytes(out)


def write_sprite(kind, palette, frames):
    """The .def of one group of frames [(name, width, height, indices)].
    Frames with the same pixels are stored once."""
    width, height = frames[0][1], frames[0][2]
    out = struct.pack('<4I', kind, width, height, 1) + bytes(palette)
    out += struct.pack('<4I', 0, len(frames), 0, 0)
    out += b''.join(struct.pack('<13s', name.encode('latin-1')[:12]) for name, _, _, _ in frames)
    start = len(out) + 4 * len(frames)
    body = b''
    places = {}
    offsets = []
    for _, w, h, indices in frames:
        if indices not in places:
            rows = [packed_row(indices[w * y:w * (y + 1)]) for y in range(h)]
            lines = []
            at = 4 * h
            for row in rows:
                lines.append(at)
                at += len(row)
            data = struct.pack('<%dI' % h, *lines) + b''.join(rows)
            places[indices] = start + len(body)
            body += struct.pack('<8i', len(data), 1, w, h, w, h, 0, 0) + data
        offsets.append(places[indices])
    return out + struct.pack('<%dI' % len(offsets), *offsets) + body

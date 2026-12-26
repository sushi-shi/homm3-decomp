#!/usr/bin/env python3
"""check_glyphs - are the glyphs of a characters.bin those of their
characters?

    python3 tools/check_glyphs.py characters.bin REFERENCE.ttf [font.fnt]

A glyph order that is wrong by one place still shows real characters, so
looking at the screen does not tell. This draws every ideograph with an
independent font and asks, for the ideographs of each lead byte together,
whether the glyphs fit their characters better than characters a few
places before or after. It reads
the file by itself, apart from tools/character_set.py and the game's
reader. Needs Pillow and NumPy.
"""
import struct
import sys

import numpy
from PIL import Image, ImageDraw, ImageFont

SIZE = 24
SHIFTS = tuple(range(-4, 5)) + (-157, -94, -63, 63, 94, 157)


def read(path):
    data = open(path, 'rb').read()
    magic, version, codepage, characters, fonts, glyphs = struct.unpack_from('<4s5I', data)
    assert magic == b'H3CS' and version == 1
    position = 24
    entries = [struct.unpack_from('<3H', data, position + 6 * i) for i in range(characters)]
    position += 6 * characters
    sheets = {}
    for i in range(fonts):
        name, rows, width, left, right, top, shadow, _, offset = \
            struct.unpack_from('<16sBBbbbBHI', data, position + 28 * i)
        sheets[name.rstrip(b'\0').decode()] = (rows, width, offset)
    position += 28 * fonts
    return entries, sheets, data[position:]


def normalized(picture):
    """The ink's bounding box stretched to SIZE by SIZE, mean 0, length 1."""
    ys, xs = numpy.nonzero(picture > 60)
    if not len(ys):
        return None
    ink = picture[ys.min():ys.max() + 1, xs.min():xs.max() + 1]
    scaled = numpy.asarray(Image.fromarray(ink).resize((SIZE, SIZE), Image.BILINEAR), float)
    scaled -= scaled.mean()
    length = numpy.linalg.norm(scaled)
    return scaled.ravel() / length if length else None


def main():
    entries, sheets, words = read(sys.argv[1])
    reference = ImageFont.truetype(sys.argv[2], 48)
    ideographs = [e for e in entries if e[2] != 0xffff and 0x4e00 <= e[1] < 0xa000]
    drawn = []
    for _, unicode, _ in ideographs:
        picture = Image.new('L', (72, 72))
        ImageDraw.Draw(picture).text((8, 0), chr(unicode), 255, reference)
        drawn.append(normalized(numpy.asarray(picture)))
    failed = False
    for font in sys.argv[3:] or sorted(sheets):
        rows, width, offset = sheets[font]
        glyphs = []
        for code, unicode, index in ideographs:
            values = struct.unpack_from('<%dI' % rows, words, 4 * (offset + index * rows))
            glyphs.append(normalized(numpy.array(
                [[255 * (value >> x & 1) for x in range(width)] for value in values], 'uint8')))
        by_lead = {}
        for i, (code, unicode, index) in enumerate(ideographs):
            by_lead.setdefault(code >> 8, []).append(i)
        wrong = []
        margins = []
        for lead, members in sorted(by_lead.items()):
            fits = {}
            for shift in SHIFTS:
                values = [glyphs[i] @ drawn[i + shift] for i in members
                          if 0 <= i + shift < len(drawn)
                          and glyphs[i] is not None and drawn[i + shift] is not None]
                if values:
                    fits[shift] = sum(values) / len(values)
            best = max(fits, key=fits.get)
            margins.append(fits[0] - max(v for k, v in fits.items() if k != 0))
            if best != 0:
                wrong.append('%02X (%d ideographs) fits a shift of %+d' % (lead, len(members), best))
        print('%s: %d ideographs of %d lead bytes; %d lead bytes fit another place better, '
              'smallest margin %.3f' % (font, len(ideographs), len(by_lead), len(wrong), min(margins)))
        for line in wrong[:8]:
            print('  ' + line)
        failed |= bool(wrong)
    return failed


if __name__ == '__main__':
    sys.exit(main())

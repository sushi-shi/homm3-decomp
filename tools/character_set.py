#!/usr/bin/env python3
"""character_set - the characters of a double-byte code page and their
glyphs, as characters.bin of a language pack (docs/localization.md).

The glyphs are a release's own bitmaps. Two layouts are known.

The Traditional Chinese Shadow of Death 3.2 (April 2001) keeps them in the
game's fonts, after the pixels of the 256 Western glyphs. The font's
character 0 gives their place and size:

    abc[0]     bearing, cell width, bearing
    Offset[0]  the first glyph, from the start of the pixels
    glyph      one 32-bit word a row, the leftmost pixel in bit 0

They follow Big5, 157 to a lead byte (0x40-0x7e, then 0xa1-0xfe), from
A1 41 to F9 FE, without the 63 places from A3 C0 to A3 FE that Big5 leaves
unused. The space A1 40 has no glyph: the first is the comma A1 41.
tools/check_glyphs.py compares them with another font.

The Simplified Chinese Shadow of Death 3.1 (July 2000) installs HZK files:
94 glyphs to a lead byte from A1 A1, GB 2312 order, one bit a pixel, the
first in the top bit. HZK12 and HZK24H, which the game loads, run down the
columns:

    12 by 12     column 0: 2 bytes, column 1: 2 bytes, ...
    24 by 24     column 0: 3 bytes, ...

hzk16, which the release installs and its program never opens, runs along
the rows, 2 bytes each. The game drew its medium font with the 12-pixel
glyphs; the port uses the release's 16-pixel ones, the size that the 2001
release has there.

characters.bin gives both one form (include/ResourceManager/charset.h).
"""
import struct

FORMAT_VERSION = 1
NO_GLYPH = 0xffff
BLANK = -1
FONT_HEADER = 0x1020


def pairs(codepage):
    """{code: Unicode} of every pair of bytes the code page assigns."""
    found = {}
    for lead in range(0x81, 0xff):
        for trail in range(0x40, 0xff):
            try:
                text = bytes((lead, trail)).decode('cp%d' % codepage)
            except UnicodeDecodeError:
                continue
            if len(text) == 1 and ord(text) < 0x10000:
                found[lead << 8 | trail] = ord(text)
    return found


def big5_index(code):
    lead, trail = code >> 8, code & 0xff
    if not 0xa1 <= lead <= 0xf9 or not (0x40 <= trail <= 0x7e or 0xa1 <= trail <= 0xfe):
        return None
    if lead == 0xa3 and trail > 0xbf:
        return None
    index = 157 * (lead - 0xa1) + (trail - 0x40 if trail <= 0x7e else trail - 0xa1 + 63) - 1
    if index < 0:
        return None
    return index - 63 if lead > 0xa3 else index


def gb_index(code):
    lead, trail = code >> 8, code & 0xff
    if lead < 0xa1 or trail < 0xa1 or trail > 0xfe:
        return None
    return 94 * (lead - 0xa1) + trail - 0xa1


class Glyphs:
    """The glyphs of one size: rows of bits, the leftmost pixel in bit 0."""

    def __init__(self, width, rows, words):
        self.width = width
        self.rows = rows
        self.words = words

    def __len__(self):
        return len(self.words) // self.rows

    def rows_of(self, index):
        if index == BLANK:
            return (0,) * self.rows
        return self.words[self.rows * index:self.rows * (index + 1)]


def font_glyphs(data):
    """(bearings, Glyphs) after the Western glyphs of a .fnt, or None."""
    height = data[5]
    left, width, right = struct.unpack_from('<3i', data, 32)
    start = FONT_HEADER + struct.unpack_from('<I', data, 32 + 12 * 256)[0]
    count = (len(data) - start) // (4 * height)
    if count <= 0:
        return None
    words = struct.unpack_from('<%dI' % (count * height), data, start)
    return left, right, Glyphs(width, height, words)


def hzk_rows(data, size):
    """An HZK file that runs along the rows."""
    line = (size + 7) // 8
    words = []
    for i in range(len(data) // (line * size) * size):
        word = 0
        for x in range(size):
            if data[i * line + x // 8] >> (7 - x % 8) & 1:
                word |= 1 << x
        words.append(word)
    return Glyphs(size, size, words)


def hzk_glyphs(data, size):
    """An HZK file that runs down the columns."""
    column = (size + 7) // 8
    count = len(data) // (column * size)
    words = []
    for index in range(count):
        glyph = data[index * column * size:(index + 1) * column * size]
        for row in range(size):
            word = 0
            for x in range(size):
                if glyph[x * column + row // 8] >> (7 - row % 8) & 1:
                    word |= 1 << x
            words.append(word)
    return Glyphs(size, size, words)


class Sheet:
    """The glyphs one of the game's fonts uses, and where they lie in a
    line of its text."""

    def __init__(self, font, glyphs, left=1, right=0, top=0, shadow=True):
        self.font = font
        self.glyphs = glyphs
        self.left = left
        self.right = right
        self.top = top
        self.shadow = shadow


class CharacterSet:
    """index_of gives a code's place in the release's glyph order."""

    def __init__(self, codepage, index_of, sheets):
        self.codepage = codepage
        self.sheets = sheets
        self.unicode = pairs(codepage)
        self.codes = []       # (code, Unicode, index or None)
        self.without_glyph = set()
        for code in sorted(self.unicode):
            index = index_of(code)
            drawn = index is not None and all(
                index < len(sheet.glyphs) and any(sheet.glyphs.rows_of(index))
                for sheet in sheets)
            if self.unicode[code] == 0x3000:
                # The space needs no glyph of the release.
                drawn, index = True, BLANK
            if not drawn:
                self.without_glyph.add(code)
            self.codes.append((code, self.unicode[code], index if drawn else None))

    def write(self, path):
        used = sorted({index for _, _, index in self.codes if index is not None})
        place = {index: k for k, index in enumerate(used)}
        out = [struct.pack('<4s5I', b'H3CS', FORMAT_VERSION, self.codepage,
                           len(self.codes), len(self.sheets), len(used))]
        for code, unicode, index in self.codes:
            out.append(struct.pack('<3H', code, unicode,
                                   NO_GLYPH if index is None else place[index]))
        offsets = {}
        words = []
        for sheet in self.sheets:
            glyphs = sheet.glyphs
            if id(glyphs) not in offsets:
                offsets[id(glyphs)] = len(words)
                for index in used:
                    words.extend(glyphs.rows_of(index))
            out.append(struct.pack('<16sBBbbbBHI', sheet.font.encode('ascii'), glyphs.rows,
                                   glyphs.width, sheet.left, sheet.right, sheet.top,
                                   sheet.shadow, 0, offsets[id(glyphs)]))
        out.append(struct.pack('<%dI' % len(words), *words))
        with open(path, 'wb') as file:
            file.write(b''.join(out))


def traditional(read_font):
    """The set of the 2001 Traditional release; read_font(name) gives a font
    of its archives. Its other five fonts have no Chinese glyphs, and the
    release shows none where they are used."""
    sheets = []
    by_font = {}
    for font in ('tiny.fnt', 'smalfont.fnt', 'medfont.fnt', 'bigfont.fnt'):
        found = font_glyphs(read_font(font))
        if not found or len(found[2]) != 13910:
            raise SystemExit('%s: not the Chinese font of the 2001 release' % font)
        left, right, glyphs = found
        by_font[font] = glyphs
        # Fonts of up to 11 rows are drawn without a shadow (0x4ad8ca in
        # the readable sister build).
        sheets.append(Sheet(font, glyphs, left, right, 0, glyphs.rows > 11))
    for font, source, top in OTHER_FONTS:
        sheets.append(Sheet(font, by_font[source], 1, 0, top))
    return CharacterSet(950, big5_index, sheets)


# The game's fonts without Chinese glyphs, the official size to use for each,
# and the shift that puts its base line on theirs. The rows count from the
# top of the line; the Western capitals stand on the base line and the
# Chinese ink reaches a little below it.
#
#                 rows  capitals   glyphs of      ink there   shift   ink
#   Calli10R.fnt   17    4 to 12   MedFont.fnt     3 to 17     -2    1 to 15
#   Times08R.fnt   15    3 to 10   SmalFont.fnt    2 to 12     -1    1 to 11
#   Verd10B.fnt    18    5 to 13   MedFont.fnt     3 to 17     -1    2 to 16
#   HiScore.fnt    25    6 to 19   BigFont.fnt     5 to 19     +1    6 to 20
#   Credits.fnt    31    8 to 24   BigFont.fnt     5 to 19     +6   11 to 25
OTHER_FONTS = (
    ('calli10r.fnt', 'medfont.fnt', -2),
    ('times08r.fnt', 'smalfont.fnt', -1),
    ('verd10b.fnt', 'medfont.fnt', -1),
    ('hiscore.fnt', 'bigfont.fnt', 1),
    ('credits.fnt', 'bigfont.fnt', 6),
)


def simplified(read_file):
    """The set of the 2000 Simplified release; read_file(name) gives a file
    of its folder. The program loads HZK12 and HZK24H alone and draws every
    font under 24 rows with the 12-pixel glyphs, without a shadow; here the
    medium fonts take the 16-pixel glyphs of the same release, and all but
    the smallest have the shadow of the Western letters and of the 2001
    release.

                      rows  capitals   glyphs    first row   ink
        tiny.fnt       11    2 to 8    HZK12          0      0 to 10 *
        smalfont.fnt   16    3 to 11   HZK12          1      1 to 12
        MedFont.fnt    20    4 to 14   hzk16          2      2 to 17
        bigfont.fnt    25    5 to 18   HZK24H         0      0 to 23

    * The last row of a 12-pixel glyph runs into the next line."""
    twelve = hzk_glyphs(read_file('hzk12'), 12)
    sixteen = hzk_rows(read_file('hzk16'), 16)
    large = hzk_glyphs(read_file('HZK24H'), 24)
    return CharacterSet(936, gb_index, [
        Sheet('tiny.fnt', twelve, shadow=False),
        Sheet('smalfont.fnt', twelve, top=1),
        Sheet('medfont.fnt', sixteen, top=2),
        Sheet('bigfont.fnt', large),
        Sheet('calli10r.fnt', sixteen),
        Sheet('times08r.fnt', twelve),
        Sheet('verd10b.fnt', sixteen, top=1),
        Sheet('hiscore.fnt', large),
        Sheet('credits.fnt', large, top=4),
    ])

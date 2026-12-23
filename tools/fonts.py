"""fonts - which of several .fnt files draws a language's letters.

A .fnt draws the bytes of one code page:

    header   32 bytes, the height at byte 5
    spaces   256 of (left, width, right), in pixels
    offsets  256
    pixels   from 0x1020: a byte each, 0 nothing, 1 the shadow, 255 the letter

      left width right
      |  |     |  |
      .  ##    .  |  <- height rows
      .  #x#   .  |
      .  ##x   .  |

Complete's fonts draw the letters of Western Europe (code page 1252), so
French, German, Spanish and Italian text is written with them, in the size
the windows were made for. One of them is damaged: in every English release
the glyphs of bigfont.fnt from 0xDF (sharp s) to 0xFF, the small letters
with accents, are pieces of other data.
"""
import struct

ASCII = range(0x21, 0x7f)


class Font:
    def __init__(self, data, codepage):
        self.data = data
        self.encoding = 'cp%d' % codepage
        self.height = data[5]
        undefined = [c for c in range(0x80, 0x100) if not self.character(c)]
        # What the font shows for a code without a letter: often a box.
        self.box = next((self.glyph(c)[3] for c in undefined if any(self.glyph(c)[3])), None)

    def character(self, code):
        try:
            return bytes([code]).decode(self.encoding)
        except UnicodeDecodeError:
            return ''

    def glyph(self, code):
        """(left, width, right, pixels)."""
        left, width, right = struct.unpack_from('<3i', self.data, 32 + 12 * code)
        start = 0x1020 + struct.unpack_from('<I', self.data, 32 + 12 * 256 + 4 * code)[0]
        return left, width, right, self.data[start:start + max(width, 0) * self.height]

    def draws(self, character):
        """Whether the letter is in the font, whole."""
        if character.isspace():
            return True
        try:
            code, = character.encode(self.encoding)
        except (UnicodeEncodeError, ValueError):
            return False
        pixels = self.glyph(code)[3]
        return 255 in pixels and not set(pixels) - {0, 1, 255} and pixels != self.box

    def shape(self):
        """(height, baseline, height of the capitals, mean step of the
        letters, share of the letters' pixels): what makes text in two
        fonts look alike."""
        _, width, _, pixels = self.glyph(ord('H'))
        rows = [y for y in range(self.height) if 255 in pixels[y * width:(y + 1) * width]]
        steps = [sum(self.glyph(c)[:3]) for c in ASCII]
        lit = sum(self.glyph(c)[3].count(255) for c in ASCII)
        return (self.height, rows[-1], rows[-1] - rows[0] + 1, sum(steps) / len(steps),
                10.0 * lit / (sum(steps) * self.height))


def lacking(font, characters):
    return ''.join(sorted(c for c in characters if not font.draws(c)))


def closest(complete, candidates, characters):
    """(label, font, letters it lacks) for a font of Complete: Complete's own when it draws
    every character, or else the candidate [(label, font)] that lacks the
    fewest, and of those the one most like Complete's."""
    if not lacking(complete, characters):
        return None, complete, ''
    wanted = complete.shape()

    def rank(candidate):
        shape = candidate[1].shape()
        return (len(lacking(candidate[1], characters)),
                sum(abs(a - b) for a, b in zip(shape, wanted)))
    label, font = min([(None, complete)] + candidates, key=rank)
    return label, font, lacking(font, characters)


def smaller(complete, candidates, characters):
    """(label, font): the first candidate that is lower than Complete's and draws every
    character, or None. A release that made its letters smaller made its texts to
    fit them; a field that cannot hold one in Complete's font shows it in
    this one."""
    return next(((label, font) for label, font in candidates
                 if font.height < complete.height and not lacking(font, characters)), None)

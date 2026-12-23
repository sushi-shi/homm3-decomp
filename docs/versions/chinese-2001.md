# The Chinese font code of 2001

The Chinese releases of Heroes III changed the way the game draws text
three times. This is the newest of the three, recovered from the
programs, and how it differs from the one before. The port's own text
layer is in [localization](../localization.md#double-byte-languages).

| Release | Where the glyphs are | How the program finds them |
| --- | --- | --- |
| Traditional RoE, 1999 (`roe-cht-1999`) | one font file for each lead byte, `%02X.fnt` (0x49ec50, 0x49ecb0, 0x49ed70, 0x49f2b0) | a page of fonts loaded by lead byte |
| Simplified AB and SoD 3.1, 2000 (`sod-chs-2000`) | `HZK12` and `HZK24H` beside the program | class `CHZFont`, [recovered on the SoD branch](https://github.com/sushi-shi/homm3-decomp/blob/decomp-sod-chs-3.1/docs/versions/sod-3.1-chs.md) |
| Chronicles, May to August 2001; Traditional SoD 3.2, April 2001 | inside the game's `.fnt` files, after the Western glyphs | `font` itself, below |

## Which programs show it

| Program | Text | Its code |
| --- | --- | --- |
| Chronicles: Warlords, Underworld, Elements, Dragons (`chronicles-cht-2001-*`) | **Simplified**, GB 2312. The folders' names say Traditional; the discs' text files decode as GB 2312 (知识, 攻击技能) and not as Big5 | readable, the source of everything below |
| Shadow of Death 3.2 (`sod-cht-2001-disc`) | Traditional, Big5 | wrapped by SafeDisc: `.text` and `.data` are encrypted. Not read, and the protection was left alone |

**Proven:** the Chronicles code; the layout of the SoD 3.2 font files,
which is what that code reads. **Inferred:** that SoD 3.2 has the same
code with a Big5 index. Its four main fonts hold exactly 13,910 glyphs in
the same place, with the same cell metrics in the font's character 0 and
the same four bytes a row, as the Chronicles fonts hold 8,460 = 90 · 94.
No other reader is known for that layout. **Unknown:** SoD 3.2's lead byte
test and index formula. The order below comes from the glyphs, not from
its code. The map and campaign editors of SoD 3.2 have no text drawing of
the game's `font`, so they say nothing.

Method: every function of the Simplified Warlords was compared with those
of fifteen English and German Chronicles programs, addresses masked. Among
what touches text, only the functions of `font` listed here have no
counterpart. The dialog size calculation (0x4ed580, English 0x4ed960 in
Beastmaster), the text scroller (0x56f160 and 0x56f890) and the text entry's
drawing and scrolling (0x570550 and 0x5707b0) are the English ones byte for
byte, its key handling (0x56fd50) instruction for instruction.

## The font file

Offsets are from the start of the `.fnt`. The Western part is the
[English file](../formats) unchanged but for the metrics and the offset
of character 0.

```text
0x0020  abc[0]      A, B, C: bearing, cell width, bearing of every wide glyph
0x0c20  Offset[0]   the first wide glyph, from the start of the pixels
0x1020  pixels      Western glyphs, one byte a pixel, as before
        + Offset[0] wide glyphs, `height` words of 32 bits each, one bit a
                    pixel, the leftmost pixel in bit 0
```

| Font | Rows | A, B, C | Ink of the ideographs | Western capitals |
| --- | --- | --- | --- | --- |
| `tiny.fnt` | 11 | 1, 11, 0 | rows 0 to 9 | 2 to 8 |
| `smalfont.fnt` | 16 | 1, 12, 0 | 2 to 12 | 3 to 11 |
| `MedFont.fnt` | 20 | 1, 16, 0 | 3 to 17 | 4 to 14 |
| `bigfont.fnt` | 25 | 1, 20, 0 | 5 to 19 | 5 to 18 |

The other five fonts have a cell of 9 and no wide glyphs. A wide
character in them reads past the pixels.

Order of the glyphs:

- Chronicles, GB 2312: `(lead - 0xa1) * 94 + trail - 0xa1` (proven,
  0x4adb0c to 0x4adb20);
- SoD 3.2, Big5: from the comma A1 41, 157 to a lead byte (0x40 to 0x7e,
  then 0xa1 to 0xfe), without the 63 places A3 C0 to A3 FE. The space
  A1 40 has none. Every lead byte of all four fonts fits this order better
  than any shift of it (`tools/check_glyphs.py`, against an independent
  font). A1 40 would give 255 where the first glyph gives 256, a Western
  character, so the space needs no glyph.

## The functions

Addresses are of `chronicles-cht-2001-disc/Warlords.exe`. The code is
written from the machine code in the project's style; it is a reference
and nothing compiles it. `abc[0]` is the wide cell and `isPair` the test
each function makes.

| Function | Address | Changed |
| --- | --- | --- |
| `font::DrawCharacter` | 0x4ad7e0 | wide glyphs from 256 up |
| `font::DrawStringExecute` | 0x4ad9f0 | pairs, no skipped beginning, a stray message box |
| `font::DrawBoundedString` | 0x4adc40 | another line breaker |
| `font::get_string_width` | 0x4adf60 | pairs |
| `font::LineLength` | 0x4adfc0 | **not changed** |
| `font::LineWidth` | 0x4ae0c0 | pairs |
| `font::LongestLineWidth` | 0x4ae140 | pairs |
| `font::longest_word_length` | 0x4ae1e0 | pairs, at least one cell |
| `font::LongestWrappedLineWidth` | 0x4ae270 | another line breaker |
| `font::wrap_text` | 0x4ae350 | a wide character ends a word |

```cpp
// 0x4ad7e0. c is a byte, or 256 + the glyph's number.
void font::DrawCharacter(int c, Bitmap16Bit* bmp, int x, int y, int color) const
{
    int height = fs.height;
    if (c < 256) {
        // As in the English program.
        return;
    }
    int width = fs.abc[0].abcB;
    unsigned char* src = Data + fs.Offset[0] + (c - 256) * height * 4;
    unsigned short* dst = pixel(bmp, x + fs.abc[0].abcA, y);
    int shadow = bmp->GetPitch() / 2 + 1;           // one right, one down
    for (int row = 0; row < height; row++) {
        unsigned long bits = src[0] + (src[1] << 8) + (src[2] << 16) + (src[3] << 24);
        src += 4;
        for (int col = 0; col < width; col++) {
            if (bits & 1) {
                dst[col] = Palette.Palette[color];
                if (height > 11)
                    dst[col + shadow] = Palette.Palette[32];
            }
            bits >>= 1;
        }
        dst += bmp->GetPitch() / 2;
    }
}

// 0x4ad9f0, the loop. The English program first skips what lies left of the
// clip box; this one does not. A byte from { to 0xa0, which neither
// alphabet has, stops the game with a message box, "Message Error".
while (count > 0) {
    unsigned char lead = *text;
    if (lead == '{') {
        highlighted = true;
    } else if (lead == '}') {
        highlighted = false;
    } else {
        int c, width;
        if (lead < 0xa1) {
            if (lead > 'z')
                MessageBoxA(NULL, text, "Message Error", MB_OK);
            c = lead;
            width = GetCharacterWidth(lead);
        } else {
            ++text; --count; ++currPos;
            c = 256 + (lead - 0xa1) * 94 + *text - 0xa1;
            width = fs.abc[0].abcA + fs.abc[0].abcB + fs.abc[0].abcC;
        }
        if (x + width > clipX + clipWidth)
            break;
        DrawCharacter(c, bitmap, x, y, color + highlighted);
        if (cursorPos == currPos)
            DrawCharacter('_', bitmap, x, y, color);
        x += width;
    }
    ++text; --count; ++currPos;
}

// 0x4adc40, one line. `unfinished` counts the Western characters since the
// last place where the line may end: a space, or beside a wide character.
int charWidth = 0, charSize = 0, unfinished = 0, width = 0;
for (unsigned char c = str[pos]; c && c != '\n' && width + charWidth < boxWidth - 2;) {
    width += charWidth;
    pos += charSize;
    charSize = 0;
    c = str[pos];
    if (c == '{' || c == '}') {
        // Retail bug: charWidth keeps the width of the character before, so
        // each brace is measured as that character once more.
        charSize = 1;
    } else if (c > 0xa0) {
        charWidth = wideWidth;
        charSize = 2;
        unfinished = 0;
    } else {
        charWidth = GetCharacterWidth(c);
        charSize = 1;
        unfinished = c == ' ' ? 0 : unfinished + 1;
    }
}
if (str[pos] != '\n' && str[pos] != 0) {
    if (unfinished == 0)
        --pos;
    while (unfinished-- > 0)
        width -= GetCharacterWidth(str[--pos]);
}

// 0x4ae1e0
int best = wideWidth;       // then each Western word; a pair ends a word

// 0x4ae270: as in the drawing, but a line may break anywhere, words too,
// and the whole of boxWidth counts.

// 0x4ae350, the end of a word: a space, a line break, or a pair, which
// belongs to the word that it follows.
```

## What it does, against July 2000

| | Simplified, 2000 | 2001 |
| --- | --- | --- |
| Glyphs | 12 and 24 pixels, one size for the tiny, small and medium fonts | 11, 12, 16 and 20 pixels, one for each font |
| Shadow | none | one pixel right and below, as the Western letters have; none in the tiny font |
| Bits | columns, top bit first | rows, bottom bit first |
| Double-byte test | 0xa0 or 0xa1, depending on the function | above 0xa0 everywhere |
| Spacing | 1 before and 1 after a cell | 1 before |
| 20-pixel font | replaced by the 16-pixel one | its own |
| Western words beside Chinese | broken anywhere | whole |
| Dialogs | at least 612 by 356 | sized by their text, as in English |
| `longest_word_length` | 300 for every text | measured, at least one cell |
| `LineLength` | pairs, and two lines too many | the English one: each byte of a pair counts with its Western width |
| Text entry | takes the two lines off again | the English one: moves over and deletes single bytes |
| Punctuation at the start of a line | allowed | allowed |

## Its faults

Seen in the code, and not repeated by the port:

- `LineLength` measures the halves of a pair as Western letters, so
  centred and scrolling text gets a wrong number of lines;
- a brace is measured as the character before it, which moves centred
  lines and ends them early;
- the shadow is drawn outside the clip box, one pixel past it;
- a line may start with a comma or a stop;
- text entry can delete half of a character, or put the cursor inside one;
- a highlight ends with its line;
- wide characters in the five fonts without them read past the pixels.

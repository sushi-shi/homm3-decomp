#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "platform.h"

#include "font.h"

#include "Platform/Report.h"
#include "bitmap16.h"
#include "resourcemanager.h"
#include "text_compare.h"

// Never called.
// An empty font has no glyph data to count.
font::font() : resource("", RType_font), Data(NULL)
{
    m_dataSize = 0;
}

font::font(const char* name, const font::TFontSpec& fontspec, i32 dsize,
           u8* d)
    : resource(name, RType_font), fs(fontspec)
{
    Data = new u8[dsize];
    m_dataSize = dsize;
    if (Data)
        memcpy(Data, d, dsize);
}

font::~font()
{
    if (Data)
        delete[] Data;
}

// Built-in colors start at palette index 10. A custom color carries
// its palette index in the low byte.
i32 font::GetColor(font::TColor color_scheme, bool highlighted)
{
    i32 color;
    if (!(color_scheme & CUSTOM_COLOR)) {
        color = color_scheme + 9;
        if (highlighted && (color_scheme == PRIMARY || color_scheme == WHITE
                            || color_scheme == HEADING)) {
            color++;
        }
    } else {
        color = color_scheme & ~CUSTOM_COLOR;
    }
    return color;
}

void font::SetPalette(const TPalette16& new_palette)
{
    Palette = new_palette;
}

void font::swap_content(font& other)
{
    TFontSpec spec = fs;
    fs = other.fs;
    other.fs = spec;
    u8* data = Data;
    Data = other.Data;
    other.Data = data;
    i32 size = m_dataSize;
    m_dataSize = other.m_dataSize;
    other.m_dataSize = size;
}

// The shadow 32-bit text gets, by the first four letters of the font's
// name: a glyph's own shadow pixels are not drawn, and every ink pixel
// casts one instead. Fonts not named here keep the 16-bit look, with
// black for the glyph's shadow pixels.
//
//   TINY        the pixel below right darkened to 7/8
//   SMAL, S_TI  the pixel below right darkened to 1/2
//   MEDF, BIGF  the pixel below right black
//   VERD, CHAM  a black outline: the four neighbours of every ink pixel,
//               drawn before the ink. Stack counts and the quest log use
//               these fonts.
enum EGlyphShadow {
    GLYPH_SHADOW_GLYPH,
    GLYPH_SHADOW_SEVEN_EIGHTHS,
    GLYPH_SHADOW_HALF,
    GLYPH_SHADOW_BLACK,
    GLYPH_SHADOW_OUTLINE
};

// Black: the outline, and the shadow pixels that do not darken what lies
// under them.
const TPixel32 kGlyphShadowColor = 0;

static bool FontNameStarts(const char* name, const char* prefix)
{
    return compareIgnoringCase(name, prefix, strlen(prefix)) == 0;
}

static EGlyphShadow GlyphShadow(const char* name)
{
    if (FontNameStarts(name, "TINY"))
        return GLYPH_SHADOW_SEVEN_EIGHTHS;
    if (FontNameStarts(name, "SMAL") || FontNameStarts(name, "S_TI"))
        return GLYPH_SHADOW_HALF;
    if (FontNameStarts(name, "MEDF") || FontNameStarts(name, "BIGF"))
        return GLYPH_SHADOW_BLACK;
    if (FontNameStarts(name, "VERD") || FontNameStarts(name, "CHAM"))
        return GLYPH_SHADOW_OUTLINE;
    return GLYPH_SHADOW_GLYPH;
}

// The shadow that an ink pixel casts on the pixel below right of it.
static void CastGlyphShadow(TPixel32& below, EGlyphShadow shadow)
{
    if (shadow == GLYPH_SHADOW_SEVEN_EIGHTHS)
        below = QuarterPixel32(below) + EighthPixel32(below) + HalfPixel32(below);
    else if (shadow == GLYPH_SHADOW_HALF)
        below = HalfPixel32(below);
    else
        below = kGlyphShadowColor;
}

// The pixel of a 32-bit bitmap, or NULL outside the box.
static TPixel32* PixelInBox(Bitmap16Bit* bmp, i32 x, i32 y, const RECT& box)
{
    return x >= box.left && x < box.right && y >= box.top && y < box.bottom
        ? bmp->GetMap32(x, y) : NULL;
}

// Draw a glyph as DrawCharacter32 does, but pixel by pixel where it lies
// inside a box of the bitmap: a double-byte character or a letter of another
// page can be higher than the line it stands in.
static void DrawClippedGlyph32(const u8* src, i32 width, i32 height,
                               Bitmap16Bit* bmp, i32 x, i32 y, TPixel32 color,
                               EGlyphShadow shadow, const RECT& box)
{
    if (shadow == GLYPH_SHADOW_OUTLINE) {
        for (i32 row = 0; row < height; ++row) {
            for (i32 col = 0; col < width; ++col) {
                if (src[row * width + col] != font::GLYPH_PIXEL_SOLID)
                    continue;
                const i32 neighborCount = 4;
                TPixel32* const neighbor[neighborCount] = {
                    PixelInBox(bmp, x + col, y + row - 1, box),
                    PixelInBox(bmp, x + col, y + row + 1, box),
                    PixelInBox(bmp, x + col - 1, y + row, box),
                    PixelInBox(bmp, x + col + 1, y + row, box)
                };
                for (i32 i = 0; i < neighborCount; ++i)
                    if (neighbor[i])
                        *neighbor[i] = kGlyphShadowColor;
            }
        }
    }

    for (i32 row = 0; row < height; ++row) {
        for (i32 col = 0; col < width; ++col) {
            const u8 pix = src[row * width + col];
            const bool ink = pix == font::GLYPH_PIXEL_SOLID;
            if (pix == font::GLYPH_PIXEL_EMPTY || (!ink && shadow != GLYPH_SHADOW_GLYPH))
                continue;
            if (shadow != GLYPH_SHADOW_GLYPH && shadow != GLYPH_SHADOW_OUTLINE) {
                TPixel32* below = PixelInBox(bmp, x + col + 1, y + row + 1, box);
                if (below)
                    CastGlyphShadow(*below, shadow);
            }
            TPixel32* out = PixelInBox(bmp, x + col, y + row, box);
            if (out)
                *out = ink ? color : kGlyphShadowColor;
        }
    }
}

// Draw one glyph of width x height pixels with its ink at x, y of a 32-bit
// bitmap. A glyph that does not lie inside the bitmap's pixels is left
// out, and shadow pixels outside them are not drawn; a shadow beyond the
// right edge lands at the start of the next row.
void font::DrawCharacter32(const u8* src, i32 width, i32 height,
                           Bitmap16Bit* bmp, i32 x, i32 y,
                           TPixel32 color) const
{
    const i32 pixelSize = i32(sizeof(TPixel32));
    const i32 pitch = bmp->GetPitch();
    u8* const begin = static_cast<u8*>(
        static_cast<void*>(bmp->GetMap32(0, 0)));
    u8* const end = begin + bmp->GetHeight() * pitch;
    u8* dst = static_cast<u8*>(
        static_cast<void*>(bmp->GetMap32(x, y)));
    if (width <= 0 || height <= 0 || dst < begin
        || dst + (height - 1) * pitch + width * pixelSize > end)
        return;

    const EGlyphShadow shadow = GlyphShadow(get_Name());
    const u8* in = src;
    if (shadow == GLYPH_SHADOW_OUTLINE) {
        u8* line = dst;
        for (i32 row = 0; row < height; ++row) {
            for (i32 col = 0; col < width; ++col) {
                if (*in++ != GLYPH_PIXEL_SOLID)
                    continue;
                const i32 neighborCount = 4;
                u8* pixel = line + col * pixelSize;
                u8* const neighbor[neighborCount] = {
                    pixel - pitch, pixel + pitch, pixel - pixelSize, pixel + pixelSize
                };
                for (i32 i = 0; i < neighborCount; ++i) {
                    if (neighbor[i] >= begin && neighbor[i] < end) {
                        *static_cast<TPixel32*>(static_cast<void*>(
                            neighbor[i])) = kGlyphShadowColor;
                    }
                }
            }
            line += pitch;
        }
        in = src;
    }

    for (i32 row = 0; row < height; ++row) {
        TPixel32* out = static_cast<TPixel32*>(static_cast<void*>(dst));
        for (i32 col = 0; col < width; ++col) {
            u8 pix = *in++;
            if (shadow == GLYPH_SHADOW_GLYPH) {
                if (pix != GLYPH_PIXEL_EMPTY)
                    out[col] = pix == GLYPH_PIXEL_SOLID ? color : kGlyphShadowColor;
                continue;
            }
            if (pix != GLYPH_PIXEL_SOLID)
                continue;
            u8* cast = static_cast<u8*>(
                static_cast<void*>(out + col)) + pitch + pixelSize;
            if (shadow != GLYPH_SHADOW_OUTLINE && cast < end) {
                TPixel32* below = static_cast<TPixel32*>(
                    static_cast<void*>(cast));
                CastGlyphShadow(*below, shadow);
            }
            out[col] = color;
        }
        dst += pitch;
    }
}

// The left bearing shifts the ink relative to the pen. For example,
// MEDFONT.FNT stores 'j' with bearings -1 and +1 and width 5.
//
//      x    -1  0  1  2  3  4  5
//     row    #  #  #  #  .     |
//               ^              ^
//              pen          next pen
void font::DrawCharacter(i32 c, Bitmap16Bit* bmp, i32 x, i32 y, i32 color) const
{
    assert(c >= 0 && c < GLYPH_COUNT);
    if (c < 0)
        return;
    if (c >= GLYPH_COUNT)
        return;
    i32 width = fs.abc[c].abcB;
    i32 height = fs.height;
    u8* src = Data + fs.Offset[c];
    if (TrueColorScreen()) {
        DrawCharacter32(src, width, height, bmp, x + fs.abc[c].abcA, y,
                        Palette.Palette32[color]);
        return;
    }
    u8* dst = static_cast<u8*>(
                             static_cast<void*>(bmp->GetMap()))
                         + y * bmp->GetPitch() + 2 * (x + fs.abc[c].abcA);
    for (i32 row = 0; row < height; row++) {
        u16* out = static_cast<u16*>(static_cast<void*>(dst));
        for (i32 col = 0; col < width; col++) {
            u8 pix = *src++;
            if (pix != 0) {
                if (pix == GLYPH_PIXEL_SOLID)
                    *out = Palette.Palette[color];
                else
                    *out = Palette.Palette[32];
            }
            out++;
        }
        dst += bmp->GetPitch();
    }
}

// The cursor is an underscore. The clip arguments are unused.
void font::DrawCursor(Bitmap16Bit* bitmap, i32 x, i32 y, i32 color,
                      i32 clipX, i32 clipY, i32 clipWidth, i32 clipHeight,
                      bool highlighted)
{
    DrawCharacter('_', bitmap, x, y, color + highlighted);
}

i32 font::get_memory_usage() const
{
    return m_dataSize + sizeof(font);
}

namespace {

typedef font::TTextCell TTextCell;
typedef std::vector<TTextCell> TTextCells;

// Braces take no space and are not drawn.
bool isMark(const TTextCell& cell)
{
    return cell.code == '{' || cell.code == '}';
}

// Whether a line that starts at the cell lineStart may end before the cell
// at pos though no space is there: next to a double-byte character. Marks
// in between do not count.
bool mayBreakBefore(const TTextCells& cells, i32 lineStart, i32 pos)
{
    if (cells[pos].code == 0 || isMark(cells[pos]))
        return false;
    i32 before = pos - 1;
    while (before >= lineStart && isMark(cells[before]))
        --before;
    return before >= lineStart
        && CharacterSet::mayBreakBetween(cells[before].code, cells[pos].code);
}

// Whether lines end between two characters of the text, as in a double-byte
// language.
bool breaksBetween(const TTextCells& cells)
{
    if (CharacterSet::selected())
        return true;
    for (u32 i = 0; i < cells.size(); i++)
        if (CharacterSet::isWide(cells[i].code))
            return true;
    return false;
}

// The cell where the next line starts. The space or line break that ends a
// line is passed over. In a double-byte language a line can also end where
// there is neither.
i32 nextLine(const TTextCells& cells, i32 lineStart, i32 pos)
{
    if (pos >= static_cast<i32>(cells.size()) || cells[pos].code == ' '
            || cells[pos].code == '\n' || cells[pos].code == 0 || !breaksBetween(cells))
        return pos + 1;
    return pos > lineStart ? pos : lineStart + 1;
}

// Whether the text is highlighted at the cell end.
bool highlightedAt(const TTextCells& cells, i32 end)
{
    bool highlighted = false;
    for (i32 i = 0; i < end; i++)
        if (isMark(cells[i]))
            highlighted = cells[i].code == '{';
    return highlighted;
}

}

// While a text is set tighter: a pixel less for each space and each double-byte
// character, whose picture has an empty column in front.
i32 g_tighter = 0;

font::TTextWatcher font::s_watcher = NULL;
font::TSmallerFont font::s_smaller = NULL;
font::TMayDivide font::s_mayDivide = NULL;
font::TForeignFont font::s_foreign = NULL;

const CharacterSet::TSheet* font::wideSheet(i32 code) const
{
    const CharacterSet* characters = CharacterSet::setOf(code);
    return characters ? characters->sheet(get_Name()) : NULL;
}

const font* font::foreignFont(i32 code) const
{
    return s_foreign ? s_foreign(*this, CharacterSet::foreignPage(code), code & 0xff) : NULL;
}

// Take the text apart into characters with their widths. A last cell of
// code 0 stands for the end of the text.
void font::decode(const char* text, i32 size, TTextCells& cells) const
{
    cells.clear();
    // An overlong word can leave a line that ends before it starts.
    if (size > 0)
        cells.reserve(size + 1);
    TTextCell cell;
    i32 offset = 0;
    while (offset < size && text[offset]) {
        i32 length = CharacterSet::length(text + offset);
        cell.offset = offset;
        cell.code = static_cast<u8>(text[offset]);
        cell.width = GetCharacterWidth(static_cast<u8>(cell.code));
        if (cell.code == ' ')
            cell.width -= g_tighter;
        if (length > 1) {
            // The byte that names another page goes above the character's two.
            if (length == 2 && cell.code < 0x80)
                cell.code <<= 8;
            for (i32 i = 1; i < length; i++)
                cell.code = cell.code << 8 | static_cast<u8>(text[offset + i]);
            cell.width = GetCharacterWidth('?');
            if (CharacterSet::isWide(cell.code)) {
                const CharacterSet::TSheet* sheet = wideSheet(cell.code);
                if (sheet)
                    cell.width = sheet->advance() - g_tighter;
            } else {
                const font* foreign = foreignFont(cell.code);
                if (foreign)
                    cell.width = foreign->GetCharacterWidth(
                        static_cast<u8>(cell.code));
            }
        }
        cells.push_back(cell);
        offset += length;
    }
    cell.offset = offset;
    cell.code = 0;
    cell.width = 0;
    cells.push_back(cell);
}

i32 font::leftBearing(i32 code) const
{
    return code >= GLYPH_COUNT ? 0 : fs.abc[code].abcA;
}

i32 font::rightBearing(i32 code) const
{
    return code >= GLYPH_COUNT ? 0 : fs.abc[code].abcC;
}

// A double-byte character from the glyphs of the selected language. As in
// the 2001 Chinese build, the shadow falls one pixel to the right and
// below, and the smallest font has none:
//
//     . # # .        . # # .
//     . # . .   ->   . # s s        # text  s shadow
//     . . . .        . . s .
//
// The text goes over the shadow. Both stay inside the clip box. With 32-bit
// pixels the shadow is the one that the font's own glyphs have.
void font::DrawWideCharacter(i32 code, Bitmap16Bit* bmp, i32 x, i32 y, i32 color,
                             i32 clipX, i32 clipY, i32 clipWidth, i32 clipHeight) const
{
    const CharacterSet* characters = CharacterSet::setOf(code);
    const CharacterSet::TSheet* sheet = wideSheet(code);
    code &= 0xffff;
    const u32* rows = sheet ? characters->glyph(*sheet, code) : NULL;
    if (!rows) {
        char subject[64];
        char line[160];
        sprintf(subject, "glyph %04x %.20s", code, get_Name());
        sprintf(line, "code page %d: no glyph in %.20s for the character %04X (U+%04X)",
                characters ? characters->codePage() : 0, get_Name(), code,
                characters ? characters->unicode(code) : 0);
        platform::reportProblem(subject, line);
        DrawCharacter('?', bmp, x, y, color);
        return;
    }
    i32 left = clipX > 0 ? clipX : 0;
    i32 top = clipY > 0 ? clipY : 0;
    i32 right = clipX + clipWidth;
    if (right > bmp->GetWidth())
        right = bmp->GetWidth();
    i32 bottom = clipY + clipHeight;
    if (bottom > bmp->GetHeight())
        bottom = bmp->GetHeight();
    x += sheet->left;
    y += sheet->top;
    if (TrueColorScreen()) {
        // A byte for each pixel, as the fonts of the game have it.
        const i32 columns = 32;
        std::vector<u8> pixels(sheet->rows * columns, GLYPH_PIXEL_EMPTY);
        for (i32 row = 0; row < sheet->rows; row++)
            for (i32 col = 0; col < columns; col++)
                if (rows[row] >> col & 1)
                    pixels[row * columns + col] = GLYPH_PIXEL_SOLID;
        EGlyphShadow shadow = GLYPH_SHADOW_GLYPH;
        if (sheet->shadow) {
            shadow = GlyphShadow(get_Name());
            if (shadow == GLYPH_SHADOW_GLYPH)
                shadow = GLYPH_SHADOW_BLACK;
        }
        const RECT box = { left, top, right, bottom };
        DrawClippedGlyph32(pixels.data(), columns, sheet->rows, bmp, x, y,
                           Palette.Palette32[color], shadow, box);
        return;
    }
    for (i32 pass = sheet->shadow ? 0 : 1; pass < 2; pass++) {
        i32 shift = pass == 0 ? 1 : 0;
        u16 pixel = Palette.Palette[pass == 0 ? 32 : color];
        for (i32 row = 0; row < sheet->rows; row++) {
            i32 outY = y + row + shift;
            if (outY < top || outY >= bottom)
                continue;
            u16* out = static_cast<u16*>(static_cast<void*>(
                static_cast<u8*>(static_cast<void*>(bmp->GetMap()))
                + outY * bmp->GetPitch()));
            u32 bits = rows[row];
            for (i32 outX = x + shift; bits; outX++, bits >>= 1)
                if ((bits & 1) && outX >= left && outX < right)
                    out[outX] = pixel;
        }
    }
}

// The row below the capitals.
i32 font::baseline() const
{
    const u8* pixels = Data + fs.Offset['H'];
    i32 width = fs.abc['H'].abcB;
    for (i32 row = fs.height; row-- > 0;)
        for (i32 col = 0; col < width; col++)
            if (pixels[row * width + col] == GLYPH_PIXEL_SOLID)
                return row + 1;
    return fs.height;
}

// A letter of another code page, from the font of a language that has it. The
// two fonts may differ in height; their letters stand on one line:
//
//      #  #     #
//      ####    # #
//      #  #   #   #
//     ------+--------  baseline
void font::DrawForeignCharacter(i32 code, Bitmap16Bit* bmp, i32 x, i32 y, i32 color,
                                i32 clipX, i32 clipY, i32 clipWidth, i32 clipHeight) const
{
    const font* foreign = foreignFont(code);
    i32 c = code & 0xff;
    if (!foreign) {
        char subject[64];
        char line[160];
        sprintf(subject, "foreign %06x", code);
        sprintf(line, "no installed language draws the letter %02X of code page %d", c,
                CharacterSet::foreignPage(code));
        platform::reportProblem(subject, line);
        DrawCharacter('?', bmp, x, y, color);
        return;
    }
    i32 left = clipX > 0 ? clipX : 0;
    i32 top = clipY > 0 ? clipY : 0;
    i32 right = clipX + clipWidth;
    if (right > bmp->GetWidth())
        right = bmp->GetWidth();
    i32 bottom = clipY + clipHeight;
    if (bottom > bmp->GetHeight())
        bottom = bmp->GetHeight();
    x += foreign->fs.abc[c].abcA;
    y += baseline() - foreign->baseline();
    const u8* pixels = foreign->Data + foreign->fs.Offset[c];
    i32 width = foreign->fs.abc[c].abcB;
    if (TrueColorScreen()) {
        const RECT box = { left, top, right, bottom };
        DrawClippedGlyph32(pixels, width, foreign->fs.height, bmp, x, y,
                           Palette.Palette32[color], GlyphShadow(get_Name()), box);
        return;
    }
    for (i32 row = 0; row < foreign->fs.height; row++, pixels += width) {
        if (y + row < top || y + row >= bottom)
            continue;
        u16* out = static_cast<u16*>(static_cast<void*>(
            static_cast<u8*>(static_cast<void*>(bmp->GetMap()))
            + (y + row) * bmp->GetPitch()));
        for (i32 col = 0; col < width; col++)
            if (pixels[col] && x + col >= left && x + col < right)
                out[x + col] = Palette.Palette[pixels[col] == GLYPH_PIXEL_SOLID ? color : 32];
    }
}

// Braces switch highlighting on and off without drawing a glyph; the
// text starts highlighted when it continues a highlighted run.
// The cursor position counts the braces along with the visible text.
void font::DrawStringExecute(const u8* text, i32 count,
                             Bitmap16Bit* bitmap, i32 x, i32 y,
                             font::TColor color_scheme, i32 clipX, i32 clipY,
                             i32 clipWidth, i32 clipHeight, i32 cursorPos,
                             bool highlighted)
{
    y += fs.baseyoffset;
    if (*text && leftBearing(*text) < 0)
        x -= fs.abc[*text].abcA;

    if (y < clipY)
        return;
    if (y + fs.height > clipY + clipHeight)
        return;

    TTextCells cells;
    decode(static_cast<const char*>(static_cast<const void*>(text)), count, cells);
    const TTextCell* cell = &cells[0];
    const TTextCell* end = cell + cells.size() - 1;

    while (cell != end) {
        if (x + leftBearing(cell->code) >= clipX)
            break;
        x += cell->width;
        ++cell;
    }

    const i32 color = GetColor(color_scheme, false);

    if (count >= 0 && cell == end && cursorPos != -1) {
        DrawCursor(bitmap, x, y, color, clipX, clipY,
                   clipWidth, clipHeight, false);
        return;
    }

    const i32 start = cell->offset;
    for (; cell != end; ++cell) {
        i32 c = cell->code;
        if (c == '{') {
            highlighted = true;
        } else if (c == '}') {
            highlighted = false;
        } else {
            if (x + cell->width > clipX + clipWidth)
                break;
            if (CharacterSet::isWide(c)) {
                DrawWideCharacter(c, bitmap, x, y, color + highlighted,
                                  clipX, clipY, clipWidth, clipHeight);
            } else if (CharacterSet::isForeign(c)) {
                DrawForeignCharacter(c, bitmap, x, y, color + highlighted,
                                     clipX, clipY, clipWidth, clipHeight);
            } else {
                if (c >= 0x80 && CharacterSet::selected())
                    reportUndecoded(text, cell->offset);
                DrawCharacter(c, bitmap, x, y, color + highlighted);
            }
            if (cursorPos == cell->offset - start)
                DrawCursor(bitmap, x, y, color, clipX, clipY,
                           clipWidth, clipHeight, false);
            x += cell->width;
        }
    }

    if (cursorPos == cell->offset - start)
        DrawCursor(bitmap, x, y, color, clipX, clipY,
                   clipWidth, clipHeight, highlighted);
}

// A byte that starts no character of the code page: the Western letter of
// that byte is drawn, which is what an English file means by it.
void font::reportUndecoded(const u8* text, i32 offset) const
{
    char subject[32];
    char line[160];
    sprintf(subject, "byte %02x%02x", text[offset], text[offset + 1]);
    sprintf(line, "code page %d: the byte %02X before %02X is no character, in \"%.80s\"",
            CharacterSet::selected()->codePage(), text[offset], text[offset + 1],
            static_cast<const char*>(static_cast<const void*>(text)));
    platform::reportProblem(subject, line);
}

void font::DrawString(const char* text, Bitmap16Bit* bitmap,
                      i32 x, i32 y, TColor color)
{
    DrawStringExecute(reinterpret_cast<const u8*>(text), strlen(text),
                      bitmap, x, y, color,
                      0, 0, bitmap->GetWidth(), bitmap->GetHeight(), NO_CURSOR, false);
}

// Whether a field shows all of a text, wrapped between words. The first
// line is drawn in a field lower than the font too.
bool font::holds(const char* str, i32 boxWidth, i32 boxHeight) const
{
    return LineLength(str, boxWidth) * fs.height <= boxHeight
        && longest_word_length(str) <= boxWidth;
}

// The row below the lowest pixel of the text's characters.
i32 font::inkBottom(const TTextCells& cells, i32 begin, i32 end) const
{
    i32 bottom = 0;
    for (i32 i = begin; i < end; i++) {
        i32 code = cells[i].code;
        i32 rows = 0;
        if (isMark(cells[i]) || code == ' ' || code == '\n') {
            continue;
        } else if (CharacterSet::isWide(code)) {
            const CharacterSet::TSheet* sheet = wideSheet(code);
            const u32* glyph = sheet
                ? CharacterSet::setOf(code)->glyph(*sheet, code & 0xffff) : NULL;
            for (i32 row = glyph ? sheet->rows : 0; row-- > 0 && rows == 0;)
                if (glyph[row])
                    rows = sheet->top + row + 1 + sheet->shadow;
        } else if (CharacterSet::isForeign(code)) {
            rows = fs.height;
        } else {
            i32 width = fs.abc[code].abcB;
            const u8* pixels = Data + fs.Offset[code];
            for (i32 pixel = fs.height * width; pixel-- > 0 && rows == 0;)
                if (pixels[pixel])
                    rows = pixel / width + 1;
        }
        if (rows > bottom)
            bottom = rows;
    }
    return bottom;
}

// The distance of the lines at which all of a text is in a field, where it is
// too high for the font's own, or 0. Closer than parts of the font's height
// divided by whole the lines run into each other.
//
//     +-- 30 --------+         +-- 30 --------+
//     | Nivel de     |  0      | Nivel de     |  0
//     |              |         | Dificultad   | 14, its lowest pixel in the field
//     +--------------+         +--------------+
//       Dificultad     16
i32 font::closerStep(const char* str, i32 boxWidth, i32 boxHeight, i32 parts, i32 whole) const
{
    if (longest_word_length(str) > boxWidth)
        return 0;
    TTextCells cells;
    decode(str, strlen(str), cells);
    i32 limit = cells.size() - 1;
    i32 lines = 0;
    i32 lastLine = 0;
    for (i32 pos = 0; pos < limit; ++lines) {
        i32 width;
        lastLine = pos;
        pos = nextLine(cells, pos, fitLine(cells, pos, boxWidth, width));
    }
    i32 free = boxHeight - inkBottom(cells, lastLine, limit);
    if (free < 0)
        return 0;
    i32 step = lines > 1 ? free / (lines - 1) : fs.height;
    if (step > fs.height)
        step = fs.height;
    return step * whole >= fs.height * parts ? step : 0;
}

// The text with each word that is wider than a field divided between two lines,
// or nothing where that is not possible. The best place is behind a hyphen of
// the word, then the last syllable of four letters or more, a shorter one,
// and any letter.
//
//     |Donnervogel|   ->   |Donner-|
//             ^ 52         |vogel  |
std::string font::divided(const char* str, i32 boxWidth) const
{
    TTextCells cells;
    decode(str, strlen(str), cells);
    std::string result;
    i32 limit = cells.size() - 1;
    i32 begin = 0;
    while (begin < limit) {
        i32 end = begin;
        i32 width = 0;
        while (end < limit && cells[end].code != ' ' && cells[end].code != '\n'
               && (end == begin || !mayBreakBefore(cells, begin, end))) {
            if (!isMark(cells[end]))
                width += cells[end].width;
            ++end;
        }
        std::string word(str + cells[begin].offset, cells[end].offset - cells[begin].offset);
        i32 start = begin;
        while (width > boxWidth) {
            enum { LETTER, SYLLABLE, LONG_SYLLABLE, HYPHEN, KINDS };
            i32 places[KINDS] = { 0, 0, 0, 0 };
            const i32 hyphen = GetCharacterWidth('-');
            i32 part = 0;
            for (i32 i = start; i < end && part <= boxWidth; ++i) {
                bool behind = i > start && cells[i - 1].code == '-';
                if (i >= start + 2 && i <= end - 2 && !isMark(cells[i])) {
                    if (behind)
                        places[HYPHEN] = i;
                    if (part + hyphen <= boxWidth) {
                        places[LETTER] = i;
                        if (s_mayDivide
                                && s_mayDivide(word, cells[i].offset - cells[begin].offset))
                            places[i <= end - 4 ? LONG_SYLLABLE : SYLLABLE] = i;
                    }
                }
                if (!isMark(cells[i]))
                    part += cells[i].width;
            }
            i32 best = KINDS - 1;
            while (best >= 0 && !places[best])
                --best;
            if (best < 0)
                return std::string();
            const i32 next = places[best];
            result.append(str + cells[start].offset, cells[next].offset - cells[start].offset);
            result += best == HYPHEN ? "\n" : "-\n";
            for (; start < next; ++start)
                if (!isMark(cells[start]))
                    width -= cells[start].width;
        }
        // With the space or line break behind the word.
        begin = end < limit && (cells[end].code == ' ' || cells[end].code == '\n') ? end + 1 : end;
        result.append(str + cells[start].offset, cells[begin].offset - cells[start].offset);
    }
    return result;
}

// Whether two fonts are sizes of one face: medfont2.fnt is a release's own lower
// medfont.fnt (tools/language_pack.py).
static bool sameFace(const font& first, const font& second)
{
    std::string names[2] = { first.get_Name(), second.get_Name() };
    for (i32 i = 0; i < 2; ++i) {
        // A long name has lost its last letter (resource::resource).
        names[i] = names[i].substr(0, names[i].rfind('.'));
        if (names[i].size() > 1 && names[i][names[i].size() - 1] == '2')
            names[i].erase(names[i].size() - 1);
    }
    return compareIgnoringCase(names[0].c_str(), names[1].c_str()) == 0;
}

font& font::sizeWithin(const char* str, i32 width)
{
    for (font* next = this; s_smaller && next && sameFace(*this, *next); next = s_smaller(*next))
        if (next->LongestLineWidth(str) <= width)
            return *next;
    return *this;
}

// Draws a text with closer lines in the first of the fonts that all of it fits,
// then with narrower spaces.
bool font::drawCloser(font* const fonts[], i32 count, const char* str, Bitmap16Bit* bitmap,
                      i32 x, i32 y, i32 boxWidth, i32 boxHeight, font::TColor color_scheme,
                      u32 justification, i32 parts, i32 whole)
{
    bool drawn = false;
    for (i32 i = 0; i < count && !drawn; ++i) {
        for (g_tighter = 0; g_tighter < 2 && !drawn; ++g_tighter) {
            i32 step = fonts[i]->closerStep(str, boxWidth, boxHeight, parts, whole);
            if (step) {
                fonts[i]->drawLines(str, bitmap, x, y, boxWidth, boxHeight, color_scheme,
                                    justification, -1, step);
                drawn = true;
            }
        }
    }
    g_tighter = 0;
    return drawn;
}

// Draws a text that a field cannot hold as the game sets it, in a language
// pack. In the text's own face, and then in each lower one: in the first size
// that holds it, without the blank lines before it, with closer lines. Then with
// lines that nearly touch, and at last with its longest words divided. False
// where all of that is not enough.
//
// Line breaks before a text only move it down in its field:
//
//     +--------------+          +--------------+
//     |              |  \n      |              |  \n
//     |              |  \n      | Your hero    |
//     +--------------+          | may learn    |
//       Your hero               +--------------+
//       may learn
bool font::drawFitted(const char* str, Bitmap16Bit* bitmap, i32 x, i32 y,
                      i32 boxWidth, i32 boxHeight, font::TColor color_scheme,
                      u32 justification)
{
    std::vector<font*> fonts;
    for (font* next = this; next; next = s_smaller(*next))
        fonts.push_back(next);
    const i32 count = fonts.size();
    const char* text = str;
    i32 end;
    for (i32 begin = 0; begin < count; begin = end) {
        end = begin + 1;
        while (end < count && sameFace(*fonts[begin], *fonts[end]))
            ++end;
        for (text = str;; ++text) {
            for (i32 i = begin; i < end; ++i) {
                if (fonts[i]->holds(text, boxWidth, boxHeight)) {
                    fonts[i]->drawLines(text, bitmap, x, y, boxWidth, boxHeight, color_scheme,
                                        justification, -1, 0);
                    return true;
                }
            }
            if (*text != '\n')
                break;
        }
        if (drawCloser(&fonts[begin], end - begin, text, bitmap, x, y, boxWidth, boxHeight,
                       color_scheme, justification, 5, 6))
            return true;
    }
    if (drawCloser(&fonts[0], count, text, bitmap, x, y, boxWidth, boxHeight, color_scheme,
                   justification, 3, 4))
        return true;
    std::string words = fonts.back()->divided(text, boxWidth);
    return !words.empty()
        && drawCloser(&fonts.back(), 1, words.c_str(), bitmap, x, y, boxWidth, boxHeight,
                      color_scheme, justification, 3, 4);
}

void font::DrawBoundedString(const char* str, Bitmap16Bit* bitmap, i32 x,
                             i32 y, i32 boxWidth, i32 boxHeight,
                             font::TColor color_scheme, u32 justification,
                             i32 cursorPos)
{
    if (!str)
        return;
    bool cut = false;
    if (!s_smaller || !*str || cursorPos != -1 || holds(str, boxWidth, boxHeight)
            || !drawFitted(str, bitmap, x, y, boxWidth, boxHeight, color_scheme, justification))
        cut = drawLines(str, bitmap, x, y, boxWidth, boxHeight, color_scheme, justification,
                        cursorPos, 0);
    if (s_watcher && *str)
        s_watcher(str, cut, *this, boxWidth, boxHeight);
}

// The lines are step apart in a text that is known to fit. With 0 the font's
// height is between them, and what is below the field is left out. Returns
// whether something was.
bool font::drawLines(const char* str, Bitmap16Bit* bitmap, i32 x,
                     i32 y, i32 boxWidth, i32 boxHeight,
                     font::TColor color_scheme, u32 justification,
                     i32 cursorPos, i32 step)
{
    const bool fitted = step != 0;
    if (!fitted)
        step = fs.height;
    i32 limit = strlen(str);
    i32 currY = 0;
    i32 pos = 0;
    if (limit == 0) {
        if (cursorPos != -1) {
            DrawCursor(bitmap, x, y, GetColor(color_scheme, false),
                       x, y, boxWidth, boxHeight, false);
        }
        return false;
    }

    if (justification & VERT_CENTER_JUSTIFIED) {
        i32 total;

        justification &= ~VERT_CENTER_JUSTIFIED;
        total = LineLength(str, boxWidth) * step;
        if (total < boxHeight)
            currY = (boxHeight - total) / 2;
        else if (!fitted && boxHeight < step * 2)
            currY = (boxHeight - step) / 2;
    }
    if (justification & BOTTOM_JUSTIFIED) {
        i32 total;

        justification &= ~BOTTOM_JUSTIFIED;
        total = LineLength(str, boxWidth) * step;
        if (total < boxHeight)
            currY = boxHeight - total;
    }
    TTextCells cells;
    decode(str, limit, cells);
    limit = cells.size() - 1;
    bool cut = false;
    while (pos < limit
           && (fitted || currY + step <= boxHeight || currY == 0)) {
        i32 width = 0;
        i32 lineStart = pos;
        while (isMark(cells[pos]))
            ++pos;
        // The original looks up both of these adjustments with a signed char,
        // so that a high byte with a negative bearing, such as 0xee in
        // MEDFONT.FNT or a Cyrillic letter, reads before the table.
        if (cells[pos].code != 0 && leftBearing(cells[pos].code) < 0)
            width -= fs.abc[cells[pos].code].abcA;
        while (cells[pos].code != 0 && cells[pos].code != '\n' && width <= boxWidth) {
            if (!isMark(cells[pos]))
                width += cells[pos].width;
            ++pos;
        }
        // k is before the first cell when a line break starts the text.
        i32 k = pos - 1;
        while (k > lineStart && isMark(cells[k]))
            --k;
        if (pos > 0 && rightBearing(cells[k].code) < 0)
            width -= fs.abc[cells[k].code].abcC;
        if (width > boxWidth) {
            i32 iOrigPixelWidth = width;
            i32 okWidthIndex = 0;
            bool broken = false;
            if (k >= 0 && rightBearing(cells[k].code) < 0)
                width += fs.abc[cells[k].code].abcC;
            pos = k;
            while (pos >= lineStart && cells[pos].code != ' ') {
                if (!isMark(cells[pos])) {
                    width -= cells[pos].width;
                    if (!fitted && currY + 2 * step > boxHeight && width < boxWidth)
                        break;
                    if (okWidthIndex == 0 && width < boxWidth)
                        okWidthIndex = pos;
                    if (width <= boxWidth && mayBreakBefore(cells, lineStart, pos)) {
                        broken = true;
                        break;
                    }
                }
                --pos;
            }
            if (pos <= lineStart && !broken) {
                // Retail bug: this is the width that did not fit. A centered
                // or right-aligned piece of a cut word starts left of the box.
                pos = okWidthIndex;
                width = iOrigPixelWidth;
            }
            if (cells[pos].code == ' ')
                width -= cells[pos].width;
        }
        cut = cut || width > boxWidth;
        i32 currX = 0;
        switch (justification) {
        case LEFT_JUSTIFIED:
            currX = 0;
            break;
        case CENTER_JUSTIFIED:
            currX = (boxWidth - width) / 2;
            break;
        case RIGHT_JUSTIFIED:
            currX = boxWidth - width;
            break;
        }
        // The game starts each line without a highlight. In a double-byte
        // language a line often ends inside one, and it goes on, as it does
        // everywhere in the HD edition.
        bool highlighted = (ResourceManager::HDCorrections() || breaksBetween(cells))
            && highlightedAt(cells, lineStart);
        DrawStringExecute(reinterpret_cast<const u8*>(str + cells[lineStart].offset),
                          cells[pos].offset - cells[lineStart].offset, bitmap, currX + x,
                          currY + y, color_scheme, x, y, boxWidth,
                          fitted ? boxHeight + fs.height : boxHeight,
                          cursorPos, highlighted);
        currY += step;
        i32 next = nextLine(cells, lineStart, pos);
        // Retail bug: a line that ends inside a word loses the letter after
        // it, passed over like a space ("Coste por unida" of "unidad").
        cut = cut || (pos < limit && next > pos
                      && cells[pos].code != ' ' && cells[pos].code != '\n');
        pos = next;
    }
    return cut || pos < limit || (!fitted && fs.height > boxHeight);
}

i32 font::GetCharacterWidth(u8 currChar) const
{
    const TFontSpec::myABC* record = &fs.abc[currChar];
    return record->abcA + record->abcB + record->abcC;
}

i32 font::get_string_width(const char* arg) const
{
    TTextCells cells;
    decode(arg, strlen(arg), cells);
    i32 width = 0;
    for (u32 i = 0; i < cells.size(); i++)
        width += cells[i].width;
    return width;
}

// Fit one line from the cell lineStart. Back up to a space, to a place next
// to a double-byte character, or split an overlong word.
//
// Gives the cell the line ends before, which is lineStart or earlier when
// nothing fits, and the width of the line.
i32 font::fitLine(const TTextCells& cells, i32 lineStart, i32 boxWidth, i32& width) const
{
    i32 pos = lineStart;
    width = 0;
    while (cells[pos].code != 0 && cells[pos].code != '\n' && width <= boxWidth) {
        if (!isMark(cells[pos]))
            width += cells[pos].width;
        pos++;
    }
    if (width > boxWidth) {
        i32 candidate = 0;
        bool broken = false;
        pos--;
        while (pos >= lineStart && cells[pos].code != ' ') {
            if (!isMark(cells[pos])) {
                width -= cells[pos].width;
                if (candidate == 0 && width < boxWidth)
                    candidate = pos;
                if (width <= boxWidth && mayBreakBefore(cells, lineStart, pos)) {
                    broken = true;
                    break;
                }
            }
            pos--;
        }
        if (pos <= lineStart && !broken)
            pos = candidate;
        if (cells[pos].code == ' ')
            width -= cells[pos].width;
    }
    return pos;
}

i32 font::LineLength(const char* str, i32 boxWidth) const
{
    TTextCells cells;
    decode(str, strlen(str), cells);
    i32 limit = cells.size() - 1;
    i32 count = 0;
    i32 pos = 0;
    while (pos < limit) {
        i32 width;
        pos = nextLine(cells, pos, fitLine(cells, pos, boxWidth, width));
        count++;
    }
    return count;
}

// Retail bug: A newline stops the inner loop without advancing idx,
// so the outer loop repeats forever. The game uses this only for
// single lines, so none of its own texts gets here with a newline.
i32 font::LineWidth(const char* text) const
{
    TTextCells cells;
    decode(text, strlen(text), cells);
    i32 idx = 0;
    i32 width = 0;
    while (cells[idx].code != 0) {
        while (cells[idx].code != 0 && cells[idx].code != '\n') {
            if (!isMark(cells[idx]))
                width += cells[idx].width;
            idx++;
        }
#if HOMM3_FIX_BUGS
        if (cells[idx].code == '\n')
            idx++;
#endif
    }
    return width;
}

i32 font::LongestLineWidth(const char* str) const
{
    TTextCells cells;
    decode(str, strlen(str), cells);
    i32 len = cells.size() - 1;
    i32 pos = 0;
    i32 best = 0;
    while (pos < len) {
        i32 lineWidth = 0;
        while (cells[pos].code != 0 && cells[pos].code != '\n') {
            if (!isMark(cells[pos]))
                lineWidth += cells[pos].width;
            pos++;
        }
        if (lineWidth > best)
            best = lineWidth;
        pos++;
    }
    return best;
}

// The widest part of the text that a line cannot break.
i32 font::longest_word_length(const char* str) const
{
    TTextCells cells;
    decode(str, strlen(str), cells);
    i32 pos = 0;
    i32 best = 0;
    while (cells[pos].code != 0) {
        i32 wordWidth = 0;
        while (cells[pos].code == ' ' || cells[pos].code == '\n')
            pos++;
        i32 wordStart = pos;
        while (cells[pos].code != 0 && cells[pos].code != ' ' && cells[pos].code != '\n'
                && !mayBreakBefore(cells, wordStart, pos)) {
            if (!isMark(cells[pos]))
                wordWidth += cells[pos].width;
            pos++;
        }
        if (wordWidth > best)
            best = wordWidth;
    }
    return best;
}

i32 font::LongestWrappedLineWidth(const char* str, i32 boxWidth) const
{
    TTextCells cells;
    decode(str, strlen(str), cells);
    i32 limit = cells.size() - 1;
    i32 pos = 0;
    i32 maxWidth = 0;
    while (pos < limit) {
        i32 width;
        pos = nextLine(cells, pos, fitLine(cells, pos, boxWidth, width));
        if (width > maxWidth)
            maxWidth = width;
    }
    return maxWidth;
}

// Hold spaces until the following word fits. A newline forces a break.
// A word wider than the box is split across lines, one character at a time.
// Next to a double-byte character a word ends without a space.
void font::wrap_text(const char* str, i32 boxWidth,
                     std::vector<std::string>& result)
{
    std::string line;
    i32 p = 0;
    i32 wordEnd;
    i32 wordWidth;
    i32 lineWidth = 0;
    i32 charWidth;
    i32 spaceCount;
    i32 spaceWidth;
    TTextCells cells;
    decode(str, strlen(str), cells);
    line = "";
    result.clear();
    while (cells[p].code != 0) {
        spaceWidth = 0;
        spaceCount = 0;
        charWidth = GetCharacterWidth(' ');
        while (cells[p].code == ' ' || cells[p].code == '\n') {
            if (cells[p].code == '\n') {
                result.push_back(line);
                line = "";
                lineWidth = 0;
                spaceCount = 0;
                spaceWidth = 0;
            } else {
                spaceCount++;
                spaceWidth += charWidth;
            }
            p++;
        }
        wordWidth = 0;
        wordEnd = p;
        while (cells[wordEnd].code != 0 && cells[wordEnd].code != ' '
                && cells[wordEnd].code != '\n' && !mayBreakBefore(cells, p, wordEnd)) {
            wordWidth += wrappedWidth(cells[wordEnd]);
            wordEnd++;
        }
        if (spaceWidth + wordWidth + lineWidth > boxWidth) {
            if (lineWidth > 0) {
                result.push_back(line);
                line = "";
                lineWidth = 0;
            }
            spaceCount = 0;
            spaceWidth = 0;
            // Retail bug: If a single character is wider than the box,
            // this loop keeps appending empty lines. The game's boxes are
            // all wider than its widest character.
            while (wordWidth > boxWidth) {
                while (p != wordEnd) {
                    charWidth = wrappedWidth(cells[p]);
                    if (lineWidth + charWidth > boxWidth)
                        break;
                    line.append(str + cells[p].offset, cells[p + 1].offset - cells[p].offset);
                    lineWidth += charWidth;
                    wordWidth -= charWidth;
                    p++;
                }
                result.push_back(line);
                line = "";
                lineWidth = 0;
            }
        }
        while (spaceCount--)
            line += ' ';
        lineWidth += spaceWidth;
        line.append(str + cells[p].offset, cells[wordEnd].offset - cells[p].offset);
        p = wordEnd;
        lineWidth += wordWidth;
    }
    if (lineWidth > 0)
        result.push_back(line);

    // Each line is drawn by itself, so a highlight that a double-byte
    // language breaks across lines starts again on the next.
    if (breaksBetween(cells)) {
        bool highlighted = false;
        for (u32 i = 0; i < result.size(); i++) {
            bool before = highlighted;
            TTextCells lineCells;
            decode(result[i].c_str(), result[i].size(), lineCells);
            for (u32 j = 0; j < lineCells.size(); j++)
                if (isMark(lineCells[j]))
                    highlighted = lineCells[j].code == '{';
            if (before)
                result[i].insert(0, "{");
        }
    }
}

// The game counts the braces' own widths here, unlike everywhere else.
i32 font::wrappedWidth(const TTextCell& cell) const
{
    return CharacterSet::selected() && isMark(cell) ? 0 : cell.width;
}
// result.clear() erases the entire range of strings.

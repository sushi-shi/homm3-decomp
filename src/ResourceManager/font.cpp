#include <algorithm>
#include <string_view>
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "platform.h"

#include "font.h"
#include "messages.h"

#include "Platform/Report.h"
#include "Platform/Utf8.h"
#include "bitmap16.h"
#include "text_compare.h"

// Never called.
// An empty font has no glyph data to count.
font::font() : resource("", RType_font), Data(NULL)
{
    m_dataSize = 0;
}

font::font(utf8::View name, const font::TFontSpec& fontspec, i32 dsize,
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
    return cell.character == '{' || cell.character == '}';
}

// Whether a line that starts at the cell lineStart may end before the cell
// at pos though no space is there: next to a wide character. Marks
// in between do not count.
bool mayBreakBefore(const TTextCells& cells, i32 lineStart, i32 pos)
{
    if (cells[pos].character == 0 || isMark(cells[pos]))
        return false;
    i32 before = pos - 1;
    while (before >= lineStart && isMark(cells[before]))
        --before;
    return before >= lineStart
        && (cells[before].glyph.wide || cells[pos].glyph.wide)
        && CharacterSet::allowsBreak(cells[before].character, cells[pos].character);
}

// Whether lines end between two characters of the text, as in Chinese.
bool breaksBetween(const TTextCells& cells)
{
    if (CharacterSet::selected())
        return true;
    for (u32 i = 0; i < cells.size(); i++)
        if (cells[i].glyph.wide)
            return true;
    return false;
}

// The cell where the next line starts. The space or line break that ends a
// line is passed over. In Chinese a line can also end where
// there is neither.
i32 nextLine(const TTextCells& cells, i32 lineStart, i32 pos)
{
    if (pos >= static_cast<i32>(cells.size()) || cells[pos].character == ' '
            || cells[pos].character == '\n' || cells[pos].character == 0 || !breaksBetween(cells))
        return pos + 1;
    return pos > lineStart ? pos : lineStart + 1;
}

// Whether the text is highlighted at the cell end.
bool highlightedAt(const TTextCells& cells, i32 end)
{
    bool highlighted = false;
    for (i32 i = 0; i < end; i++)
        if (isMark(cells[i]))
            highlighted = cells[i].character == '{';
    return highlighted;
}

}

// While a text is set tighter: a pixel less for each space and each wide
// character, whose picture has an empty column in front.
i32 g_tighter = 0;

font::TTextWatcher font::s_watcher = NULL;
font::TSmallerFont font::s_smaller = NULL;
font::TGlyphLookup font::s_lookup = nullptr;

// The stock .fnt files use Latin-1 glyph indices plus positions for
// extra symbols. A space here marks a slot that has no usable glyph.
i32 font::originalGlyph(u32 character)
{
    if (character < 0x80 || (character >= 0xa0 && character <= 0xff))
        return character;
    constexpr std::u32string_view punctuation = U"  ‚ƒ„…†‡ˆ‰Š‹Œ   " U" ‘’“”•–—˜™š›œ  Ÿ";
    const auto index = punctuation.find(character);
    return index == punctuation.npos ? 0 : 0x80 + index;
}

font::TGlyph font::glyphOf(u32 character) const
{
    if (character < 0x80)
        return {static_cast<i32>(character)};
    if (s_lookup)
        return s_lookup(*this, character);
    const i32 index = originalGlyph(character);
    return {index ? index : '?'};
}

// Measuring, wrapping, and drawing all use the same glyph. The last cell
// points at the first byte after the text.
void font::decode(utf8::View text, i32 size, TTextCells& cells) const
{
    cells.clear();
    if (size > 0)
        cells.reserve(size + 1);
    size_t at = 0;
    while (at < size) {
        const i32 offset = at;
        const u32 character = text.nextCharacter(at);
        if (at > size || !character) {
            at = offset;
            break;
        }
        const TGlyph glyph = glyphOf(character);
        i32 width;
        if (glyph.wide) {
            const auto* sheet = glyph.wide->sheet(get_Name());
            width = sheet ? sheet->advance() - g_tighter : GetCharacterWidth('?');
        } else {
            const font* face = glyph.foreign ? glyph.foreign : this;
            width = face->GetCharacterWidth(static_cast<u8>(glyph.index));
            if (character == ' ')
                width -= g_tighter;
        }
        cells.push_back({offset, character, width, glyph});
    }
    cells.push_back({static_cast<i32>(at), 0, 0, {}});
}

i32 font::leftBearing(const TGlyph& glyph) const
{
    return glyph.wide || glyph.foreign ? 0 : fs.abc[glyph.index].abcA;
}

i32 font::rightBearing(const TGlyph& glyph) const
{
    return glyph.wide || glyph.foreign ? 0 : fs.abc[glyph.index].abcC;
}

// A wide character from the glyphs of the selected language. As in
// the 2001 Chinese build, the shadow falls one pixel to the right and
// below, and the smallest font has none:
//
//     . # # .        . # # .
//     . # . .   ->   . # s s        # text  s shadow
//     . . . .        . . s .
//
// The text goes over the shadow. Both stay inside the clip box.
void font::DrawWideCharacter(const TGlyph& glyph, Bitmap16Bit* bmp, i32 x, i32 y, i32 color,
                             i32 clipX, i32 clipY, i32 clipWidth, i32 clipHeight) const
{
    const CharacterSet* characters = glyph.wide;
    const CharacterSet::TSheet* sheet = characters->sheet(get_Name());
    const i32 code = glyph.index;
    const u32* rows = sheet ? characters->glyph(*sheet, code) : NULL;
    if (!rows) {
        const auto subject = language::FormatText("glyph %04x %.20s", code, get_Name());
        const auto line = language::FormatText("no glyph in %.20s for U+%04X",
                                               get_Name(), characters->unicode(code));
        platform::reportProblem(subject.c_str(), line.c_str());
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

// A letter from a fallback font in another language pack. The
// two fonts may differ in height; their letters stand on one line:
//
//      #  #     #
//      ####    # #
//      #  #   #   #
//     ------+--------  baseline
void font::DrawForeignCharacter(const TGlyph& glyph, Bitmap16Bit* bmp, i32 x, i32 y, i32 color,
                                i32 clipX, i32 clipY, i32 clipWidth, i32 clipHeight) const
{
    const font* foreign = glyph.foreign;
    const i32 c = glyph.index;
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

// Braces switch highlighting on and off without drawing a glyph.
// The cursor position counts the braces along with the visible text.
void font::DrawStringExecute(utf8::View text, i32 count,
                             Bitmap16Bit* bitmap, i32 x, i32 y,
                             font::TColor color_scheme, i32 clipX, i32 clipY,
                             i32 clipWidth, i32 clipHeight, i32 cursorPos,
                             bool highlighted)
{
    y += fs.baseyoffset;

    if (y < clipY)
        return;
    if (y + fs.height > clipY + clipHeight)
        return;

    TTextCells cells;
    decode(text, count, cells);
    const TTextCell* cell = &cells[0];
    if (cell->character && leftBearing(cell->glyph) < 0)
        x -= leftBearing(cell->glyph);
    const TTextCell* end = cell + cells.size() - 1;

    while (cell != end) {
        if (x + leftBearing(cell->glyph) >= clipX)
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
        u32 c = cell->character;
        if (c == '{') {
            highlighted = true;
        } else if (c == '}') {
            highlighted = false;
        } else {
            if (x + cell->width > clipX + clipWidth)
                break;
            if (cell->glyph.wide) {
                DrawWideCharacter(cell->glyph, bitmap, x, y, color + highlighted,
                                  clipX, clipY, clipWidth, clipHeight);
            } else if (cell->glyph.foreign) {
                DrawForeignCharacter(cell->glyph, bitmap, x, y, color + highlighted,
                                     clipX, clipY, clipWidth, clipHeight);
            } else {
                DrawCharacter(cell->glyph.index, bitmap, x, y, color + highlighted);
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

void font::DrawString(utf8::View text, Bitmap16Bit* bitmap,
                      i32 x, i32 y, TColor color)
{
    DrawStringExecute(text, text.size(),
                      bitmap, x, y, color,
                      0, 0, bitmap->GetWidth(), bitmap->GetHeight(), -1);
}

// Whether a field shows all of a text, wrapped between words. The first
// line is drawn in a field lower than the font too.
bool font::holds(utf8::View str, i32 boxWidth, i32 boxHeight) const
{
    return LineLength(str, boxWidth) * fs.height <= boxHeight
        && longest_word_length(str) <= boxWidth;
}

// The row below the lowest pixel of the text's characters.
i32 font::inkBottom(const TTextCells& cells, i32 begin, i32 end) const
{
    i32 bottom = 0;
    for (i32 i = begin; i < end; i++) {
        const auto& cell = cells[i];
        const i32 code = cell.glyph.index;
        i32 rows = 0;
        if (isMark(cell) || cell.character == ' ' || cell.character == '\n') {
            continue;
        } else if (cell.glyph.wide) {
            const auto* sheet = cell.glyph.wide->sheet(get_Name());
            const u32* glyph = sheet ? cell.glyph.wide->glyph(*sheet, code) : nullptr;
            for (i32 row = glyph ? sheet->rows : 0; row-- > 0 && rows == 0;)
                if (glyph[row])
                    rows = sheet->top + row + 1 + sheet->shadow;
        } else if (cell.glyph.foreign) {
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
i32 font::closerStep(utf8::View str, i32 boxWidth, i32 boxHeight, i32 parts, i32 whole) const
{
    if (longest_word_length(str) > boxWidth)
        return 0;
    TTextCells cells;
    decode(str, str.size(), cells);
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

// A syllable may begin with a group of consonants (Donner-vogel,
// Knochen-drache). Work in characters, including those outside ASCII.
static bool isVowel(char32_t c)
{
    constexpr std::u32string_view vowels =
        U"aeiouyàáâãäåæąèéêëęěìíîïòóôõöøőœùúûüůűýÿаеёиоуыэюя"
        U"AEIOUYÀÁÂÃÄÅÆĄÈÉÊËĘĚÌÍÎÏÒÓÔÕÖØŐŒÙÚÛÜŮŰÝŸАЕЁИОУЫЭЮЯ";
    return vowels.find(c) != vowels.npos;
}

static bool belongTogether(char32_t first, char32_t second)
{
    using namespace std::literals;
    return (U"рлРЛ"sv.find(second) != std::u32string_view::npos
                && U"бвгдкптфхБВГДКПТФХ"sv.find(first) != std::u32string_view::npos)
        || ((second == 'r' || second == 'l') && U"bcdfgkptv"sv.find(first) != std::u32string_view::npos)
        || (second == 'h' && U"cspt"sv.find(first) != std::u32string_view::npos)
        || (second == 'z' && U"csrd"sv.find(first) != std::u32string_view::npos)
        || (second == 'p' && first == 's');
}

static bool mayDivide(std::u32string_view word, size_t at)
{
    if (std::none_of(word.begin(), word.begin() + at, isVowel))
        return false;
    size_t vowel = at;
    while (vowel < word.size() && !isVowel(word[vowel])) {
        const auto c = word[vowel];
        if ((c < 128 && (c < 'a' || c > 'z'))
                || std::u32string_view(U"йъьЙЪЬ").find(c) != word.npos)
            return false;
        ++vowel;
    }
    if (vowel == at || vowel == word.size())
        return false;
    size_t start = vowel - 1;
    if (word[vowel] == 'u' && word[start] == 'q')
        return at == start;
    while (start && belongTogether(word[start - 1], word[start]))
        --start;
    if (start && word.substr(start - 1, 3) == U"sch")
        start -= start > 1 && word[start - 2] == 'd' ? 2 : 1;
    return at == start;
}

// The text with each word that is wider than a field divided between two lines,
// or nothing where that is not possible. The best place is behind a hyphen of
// the word, then the last syllable of four letters or more, a shorter one,
// and any letter.
//
//     |Donnervogel|   ->   |Donner-|
//             ^ 52         |vogel  |
utf8::Text font::divided(utf8::View str, i32 boxWidth) const
{
    TTextCells cells;
    decode(str, str.size(), cells);
    utf8::Text result;
    i32 limit = cells.size() - 1;
    i32 begin = 0;
    while (begin < limit) {
        i32 end = begin;
        i32 width = 0;
        while (end < limit && cells[end].character != ' ' && cells[end].character != '\n'
               && (end == begin || !mayBreakBefore(cells, begin, end))) {
            if (!isMark(cells[end]))
                width += cells[end].width;
            ++end;
        }
        std::u32string word;
        if (width > boxWidth) {
            for (i32 i = begin; i < end; ++i) {
                const auto c = cells[i].character;
                word += c < 128 ? foldCase(static_cast<char>(c)) : c;
            }
        }
        i32 start = begin;
        while (width > boxWidth) {
            enum { LETTER, SYLLABLE, LONG_SYLLABLE, HYPHEN, KINDS };
            i32 places[KINDS] = { 0, 0, 0, 0 };
            const i32 hyphen = GetCharacterWidth('-');
            i32 part = 0;
            for (i32 i = start; i < end && part <= boxWidth; ++i) {
                bool behind = i > start && cells[i - 1].character == '-';
                if (i >= start + 2 && i <= end - 2 && !isMark(cells[i])) {
                    if (behind)
                        places[HYPHEN] = i;
                    if (part + hyphen <= boxWidth) {
                        places[LETTER] = i;
                        if (mayDivide(word, i - begin))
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
                return utf8::Text();
            const i32 next = places[best];
            result.append(str, cells[start].offset, cells[next].offset - cells[start].offset);
            result += best == HYPHEN ? utf8::View("\n") : utf8::View("-\n");
            for (; start < next; ++start)
                if (!isMark(cells[start]))
                    width -= cells[start].width;
        }
        // With the space or line break behind the word.
        begin = end < limit && (cells[end].character == ' ' || cells[end].character == '\n') ? end + 1 : end;
        result.append(str, cells[start].offset, cells[begin].offset - cells[start].offset);
    }
    return result;
}

// Whether two fonts are sizes of one face: medfont2.fnt is a release's own lower
// medfont.fnt (tools/language_pack.py).
static bool sameFace(const font& first, const font& second)
{
    utf8::Text names[2] = { first.get_Name(), second.get_Name() };
    for (i32 i = 0; i < 2; ++i) {
        // A long name has lost its last letter (resource::resource).
        names[i] = names[i].substr(0, names[i].rfind('.'));
        if (names[i].size() > 1 && names[i].bytes().back() == '2')
            names[i].popBack();
    }
    return compareIgnoringCase(names[0].c_str(), names[1].c_str()) == 0;
}

font& font::sizeWithin(utf8::View str, i32 width)
{
    for (font* next = this; s_smaller && next && sameFace(*this, *next); next = s_smaller(*next))
        if (next->LongestLineWidth(str) <= width)
            return *next;
    return *this;
}

// Draws a text with closer lines in the first of the fonts that all of it fits,
// then with narrower spaces.
bool font::drawCloser(font* const fonts[], i32 count, utf8::View str, Bitmap16Bit* bitmap,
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
bool font::drawFitted(utf8::View str, Bitmap16Bit* bitmap, i32 x, i32 y,
                      i32 boxWidth, i32 boxHeight, font::TColor color_scheme,
                      u32 justification)
{
    std::vector<font*> fonts;
    for (font* next = this; next; next = s_smaller(*next))
        fonts.push_back(next);
    const i32 count = fonts.size();
    utf8::View text = str;
    i32 end;
    for (i32 begin = 0; begin < count; begin = end) {
        end = begin + 1;
        while (end < count && sameFace(*fonts[begin], *fonts[end]))
            ++end;
        for (text = str;; text = text.suffix(1)) {
            for (i32 i = begin; i < end; ++i) {
                if (fonts[i]->holds(text, boxWidth, boxHeight)) {
                    fonts[i]->drawLines(text, bitmap, x, y, boxWidth, boxHeight, color_scheme,
                                        justification, -1, 0);
                    return true;
                }
            }
            if (text.empty() || text.bytes().front() != '\n')
                break;
        }
        if (drawCloser(&fonts[begin], end - begin, text, bitmap, x, y, boxWidth, boxHeight,
                       color_scheme, justification, 5, 6))
            return true;
    }
    if (drawCloser(&fonts[0], count, text, bitmap, x, y, boxWidth, boxHeight, color_scheme,
                   justification, 3, 4))
        return true;
    utf8::Text words = fonts.back()->divided(text, boxWidth);
    return !words.empty()
        && drawCloser(&fonts.back(), 1, words, bitmap, x, y, boxWidth, boxHeight,
                      color_scheme, justification, 3, 4);
}

void font::DrawBoundedString(utf8::View str, Bitmap16Bit* bitmap, i32 x,
                             i32 y, i32 boxWidth, i32 boxHeight,
                             font::TColor color_scheme, u32 justification,
                             i32 cursorPos)
{
    if (!str)
        return;
    bool cut = false;
    if (!s_smaller || str.empty() || cursorPos != -1 || holds(str, boxWidth, boxHeight)
            || !drawFitted(str, bitmap, x, y, boxWidth, boxHeight, color_scheme, justification))
        cut = drawLines(str, bitmap, x, y, boxWidth, boxHeight, color_scheme, justification,
                        cursorPos, 0);
    if (s_watcher && !str.empty())
        s_watcher(str, cut, *this, boxWidth, boxHeight);
}

// The lines are step apart in a text that is known to fit. With 0 the font's
// height is between them, and what is below the field is left out. Returns
// whether something was.
bool font::drawLines(utf8::View str, Bitmap16Bit* bitmap, i32 x,
                     i32 y, i32 boxWidth, i32 boxHeight,
                     font::TColor color_scheme, u32 justification,
                     i32 cursorPos, i32 step)
{
    const bool fitted = step != 0;
    if (!fitted)
        step = fs.height;
    i32 limit = str.size();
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
        if (cells[pos].character != 0 && leftBearing(cells[pos].glyph) < 0)
            width -= leftBearing(cells[pos].glyph);
        while (cells[pos].character != 0 && cells[pos].character != '\n' && width <= boxWidth) {
            if (!isMark(cells[pos]))
                width += cells[pos].width;
            ++pos;
        }
        // k is before the first cell when a line break starts the text.
        i32 k = pos - 1;
        while (k > lineStart && isMark(cells[k]))
            --k;
        if (pos > 0 && rightBearing(cells[k].glyph) < 0)
            width -= rightBearing(cells[k].glyph);
        if (width > boxWidth) {
            i32 iOrigPixelWidth = width;
            i32 okWidthIndex = 0;
            bool broken = false;
            if (k >= 0 && rightBearing(cells[k].glyph) < 0)
                width += rightBearing(cells[k].glyph);
            pos = k;
            while (pos >= lineStart && cells[pos].character != ' ') {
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
            if (cells[pos].character == ' ')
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
        // The game starts each line without a highlight. A Chinese line
        // can end inside one, in which case the highlight continues.
        bool highlighted = breaksBetween(cells) && highlightedAt(cells, lineStart);
        DrawStringExecute(str.suffix(cells[lineStart].offset),
                          cells[pos].offset - cells[lineStart].offset, bitmap, currX + x,
                          currY + y, color_scheme, x, y, boxWidth,
                          fitted ? boxHeight + fs.height : boxHeight,
                          cursorPos, highlighted);
        currY += step;
        i32 next = nextLine(cells, lineStart, pos);
        // Retail bug: a line that ends inside a word loses the letter after
        // it, passed over like a space ("Coste por unida" of "unidad").
        cut = cut || (pos < limit && next > pos
                      && cells[pos].character != ' ' && cells[pos].character != '\n');
        pos = next;
    }
    return cut || pos < limit || (!fitted && fs.height > boxHeight);
}

i32 font::GetCharacterWidth(u8 currChar) const
{
    const TFontSpec::myABC* record = &fs.abc[currChar];
    return record->abcA + record->abcB + record->abcC;
}

i32 font::get_string_width(utf8::View arg) const
{
    TTextCells cells;
    decode(arg, arg.size(), cells);
    i32 width = 0;
    for (u32 i = 0; i < cells.size(); i++)
        width += cells[i].width;
    return width;
}

// Fit one line from the cell lineStart. Back up to a space, to a place next
// to a wide character, or split an overlong word.
//
// Gives the cell the line ends before, which is lineStart or earlier when
// nothing fits, and the width of the line.
i32 font::fitLine(const TTextCells& cells, i32 lineStart, i32 boxWidth, i32& width) const
{
    i32 pos = lineStart;
    width = 0;
    while (cells[pos].character != 0 && cells[pos].character != '\n' && width <= boxWidth) {
        if (!isMark(cells[pos]))
            width += cells[pos].width;
        pos++;
    }
    if (width > boxWidth) {
        i32 candidate = 0;
        bool broken = false;
        pos--;
        while (pos >= lineStart && cells[pos].character != ' ') {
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
        if (cells[pos].character == ' ')
            width -= cells[pos].width;
    }
    return pos;
}

i32 font::LineLength(utf8::View str, i32 boxWidth) const
{
    TTextCells cells;
    decode(str, str.size(), cells);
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
i32 font::LineWidth(utf8::View text) const
{
    TTextCells cells;
    decode(text, text.size(), cells);
    i32 idx = 0;
    i32 width = 0;
    while (cells[idx].character != 0) {
        while (cells[idx].character != 0 && cells[idx].character != '\n') {
            if (!isMark(cells[idx]))
                width += cells[idx].width;
            idx++;
        }
#if HOMM3_FIX_BUGS
        if (cells[idx].character == '\n')
            idx++;
#endif
    }
    return width;
}

i32 font::LongestLineWidth(utf8::View str) const
{
    TTextCells cells;
    decode(str, str.size(), cells);
    i32 len = cells.size() - 1;
    i32 pos = 0;
    i32 best = 0;
    while (pos < len) {
        i32 lineWidth = 0;
        while (cells[pos].character != 0 && cells[pos].character != '\n') {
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
i32 font::longest_word_length(utf8::View str) const
{
    TTextCells cells;
    decode(str, str.size(), cells);
    i32 pos = 0;
    i32 best = 0;
    while (cells[pos].character != 0) {
        i32 wordWidth = 0;
        while (cells[pos].character == ' ' || cells[pos].character == '\n')
            pos++;
        i32 wordStart = pos;
        while (cells[pos].character != 0 && cells[pos].character != ' ' && cells[pos].character != '\n'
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

i32 font::LongestWrappedLineWidth(utf8::View str, i32 boxWidth) const
{
    TTextCells cells;
    decode(str, str.size(), cells);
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
// Next to a wide character a word ends without a space.
void font::wrap_text(utf8::View str, i32 boxWidth,
                     std::vector<utf8::Text>& result)
{
    utf8::Text line;
    i32 p = 0;
    i32 wordEnd;
    i32 wordWidth;
    i32 lineWidth = 0;
    i32 charWidth;
    i32 spaceCount;
    i32 spaceWidth;
    TTextCells cells;
    decode(str, str.size(), cells);
    line = "";
    result.clear();
    while (cells[p].character != 0) {
        spaceWidth = 0;
        spaceCount = 0;
        charWidth = GetCharacterWidth(' ');
        while (cells[p].character == ' ' || cells[p].character == '\n') {
            if (cells[p].character == '\n') {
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
        while (cells[wordEnd].character != 0 && cells[wordEnd].character != ' '
                && cells[wordEnd].character != '\n' && !mayBreakBefore(cells, p, wordEnd)) {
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
                    line.append(str, cells[p].offset, cells[p + 1].offset - cells[p].offset);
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
            line += " ";
        lineWidth += spaceWidth;
        line.append(str, cells[p].offset, cells[wordEnd].offset - cells[p].offset);
        p = wordEnd;
        lineWidth += wordWidth;
    }
    if (lineWidth > 0)
        result.push_back(line);

    // Each line is drawn by itself, so a highlight that the text breaks across lines starts again on the next.
    if (breaksBetween(cells)) {
        bool highlighted = false;
        for (u32 i = 0; i < result.size(); i++) {
            bool before = highlighted;
            TTextCells lineCells;
            decode(result[i], result[i].size(), lineCells);
            for (u32 j = 0; j < lineCells.size(); j++)
                if (isMark(lineCells[j]))
                    highlighted = lineCells[j].character == '{';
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

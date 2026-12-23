#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "platform.h"

#include "font.h"

#include "Platform/Report.h"
#include "bitmap16.h"

// Never called.
// An empty font has no glyph data to count.
font::font() : resource("", RType_font), Data(NULL)
{
    m_dataSize = 0;
}

font::font(const char* name, const font::TFontSpec& fontspec, int dsize,
           unsigned char* d)
    : resource(name, RType_font), fs(fontspec)
{
    Data = new unsigned char[dsize];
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
int font::GetColor(font::TColor color_scheme, bool highlighted)
{
    int color;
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
    unsigned char* data = Data;
    Data = other.Data;
    other.Data = data;
    int size = m_dataSize;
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
void font::DrawCharacter(int c, Bitmap16Bit* bmp, int x, int y, int color) const
{
    assert(c >= 0 && c < GLYPH_COUNT);
    if (c < 0)
        return;
    if (c >= GLYPH_COUNT)
        return;
    int width = fs.abc[c].abcB;
    int height = fs.height;
    unsigned char* src = Data + fs.Offset[c];
    unsigned char* dst = static_cast<unsigned char*>(
                             static_cast<void*>(bmp->GetMap()))
                         + y * bmp->GetPitch() + 2 * (x + fs.abc[c].abcA);
    for (int row = 0; row < height; row++) {
        unsigned short* out = static_cast<unsigned short*>(static_cast<void*>(dst));
        for (int col = 0; col < width; col++) {
            unsigned char pix = *src++;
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
void font::DrawCursor(Bitmap16Bit* bitmap, int x, int y, int color,
                      int clipX, int clipY, int clipWidth, int clipHeight,
                      bool highlighted)
{
    DrawCharacter('_', bitmap, x, y, color + highlighted);
}

int font::get_memory_usage() const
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
bool mayBreakBefore(const TTextCells& cells, int lineStart, int pos)
{
    if (cells[pos].code == 0 || isMark(cells[pos]))
        return false;
    int before = pos - 1;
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
    for (unsigned i = 0; i < cells.size(); i++)
        if (CharacterSet::isWide(cells[i].code))
            return true;
    return false;
}

// The cell where the next line starts. The space or line break that ends a
// line is passed over. In a double-byte language a line can also end where
// there is neither.
int nextLine(const TTextCells& cells, int lineStart, int pos)
{
    if (pos >= static_cast<int>(cells.size()) || cells[pos].code == ' '
            || cells[pos].code == '\n' || cells[pos].code == 0 || !breaksBetween(cells))
        return pos + 1;
    return pos > lineStart ? pos : lineStart + 1;
}

// Whether the text is highlighted at the cell end.
bool highlightedAt(const TTextCells& cells, int end)
{
    bool highlighted = false;
    for (int i = 0; i < end; i++)
        if (isMark(cells[i]))
            highlighted = cells[i].code == '{';
    return highlighted;
}

}

font::TTextWatcher font::s_watcher = NULL;
font::TSmallerFont font::s_smaller = NULL;
font::TForeignFont font::s_foreign = NULL;

const CharacterSet::TSheet* font::wideSheet(int code) const
{
    const CharacterSet* characters = CharacterSet::setOf(code);
    return characters ? characters->sheet(get_Name()) : NULL;
}

const font* font::foreignFont(int code) const
{
    return s_foreign ? s_foreign(*this, CharacterSet::foreignPage(code), code & 0xff) : NULL;
}

// Take the text apart into characters with their widths. A last cell of
// code 0 stands for the end of the text.
void font::decode(const char* text, int size, TTextCells& cells) const
{
    cells.clear();
    // An overlong word can leave a line that ends before it starts.
    if (size > 0)
        cells.reserve(size + 1);
    TTextCell cell;
    int offset = 0;
    while (offset < size && text[offset]) {
        int length = CharacterSet::length(text + offset);
        cell.offset = offset;
        cell.code = static_cast<unsigned char>(text[offset]);
        cell.width = GetCharacterWidth(static_cast<unsigned char>(cell.code));
        if (length > 1) {
            // The byte that names another page goes above the character's two.
            if (length == 2 && cell.code < 0x80)
                cell.code <<= 8;
            for (int i = 1; i < length; i++)
                cell.code = cell.code << 8 | static_cast<unsigned char>(text[offset + i]);
            cell.width = GetCharacterWidth('?');
            if (CharacterSet::isWide(cell.code)) {
                const CharacterSet::TSheet* sheet = wideSheet(cell.code);
                if (sheet)
                    cell.width = sheet->advance();
            } else {
                const font* foreign = foreignFont(cell.code);
                if (foreign)
                    cell.width = foreign->GetCharacterWidth(
                        static_cast<unsigned char>(cell.code));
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

int font::leftBearing(int code) const
{
    return code >= GLYPH_COUNT ? 0 : fs.abc[code].abcA;
}

int font::rightBearing(int code) const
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
// The text goes over the shadow. Both stay inside the clip box.
void font::DrawWideCharacter(int code, Bitmap16Bit* bmp, int x, int y, int color,
                             int clipX, int clipY, int clipWidth, int clipHeight) const
{
    const CharacterSet* characters = CharacterSet::setOf(code);
    const CharacterSet::TSheet* sheet = wideSheet(code);
    code &= 0xffff;
    const unsigned long* rows = sheet ? characters->glyph(*sheet, code) : NULL;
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
    int left = clipX > 0 ? clipX : 0;
    int top = clipY > 0 ? clipY : 0;
    int right = clipX + clipWidth;
    if (right > bmp->GetWidth())
        right = bmp->GetWidth();
    int bottom = clipY + clipHeight;
    if (bottom > bmp->GetHeight())
        bottom = bmp->GetHeight();
    x += sheet->left;
    y += sheet->top;
    for (int pass = sheet->shadow ? 0 : 1; pass < 2; pass++) {
        int shift = pass == 0 ? 1 : 0;
        unsigned short pixel = Palette.Palette[pass == 0 ? 32 : color];
        for (int row = 0; row < sheet->rows; row++) {
            int outY = y + row + shift;
            if (outY < top || outY >= bottom)
                continue;
            unsigned short* out = static_cast<unsigned short*>(static_cast<void*>(
                static_cast<unsigned char*>(static_cast<void*>(bmp->GetMap()))
                + outY * bmp->GetPitch()));
            unsigned long bits = rows[row];
            for (int outX = x + shift; bits; outX++, bits >>= 1)
                if ((bits & 1) && outX >= left && outX < right)
                    out[outX] = pixel;
        }
    }
}

// The row below the capitals.
int font::baseline() const
{
    const unsigned char* pixels = Data + fs.Offset['H'];
    int width = fs.abc['H'].abcB;
    for (int row = fs.height; row-- > 0;)
        for (int col = 0; col < width; col++)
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
void font::DrawForeignCharacter(int code, Bitmap16Bit* bmp, int x, int y, int color,
                                int clipX, int clipY, int clipWidth, int clipHeight) const
{
    const font* foreign = foreignFont(code);
    int c = code & 0xff;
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
    int left = clipX > 0 ? clipX : 0;
    int top = clipY > 0 ? clipY : 0;
    int right = clipX + clipWidth;
    if (right > bmp->GetWidth())
        right = bmp->GetWidth();
    int bottom = clipY + clipHeight;
    if (bottom > bmp->GetHeight())
        bottom = bmp->GetHeight();
    x += foreign->fs.abc[c].abcA;
    y += baseline() - foreign->baseline();
    const unsigned char* pixels = foreign->Data + foreign->fs.Offset[c];
    int width = foreign->fs.abc[c].abcB;
    for (int row = 0; row < foreign->fs.height; row++, pixels += width) {
        if (y + row < top || y + row >= bottom)
            continue;
        unsigned short* out = static_cast<unsigned short*>(static_cast<void*>(
            static_cast<unsigned char*>(static_cast<void*>(bmp->GetMap()))
            + (y + row) * bmp->GetPitch()));
        for (int col = 0; col < width; col++)
            if (pixels[col] && x + col >= left && x + col < right)
                out[x + col] = Palette.Palette[pixels[col] == GLYPH_PIXEL_SOLID ? color : 32];
    }
}

// Braces switch highlighting on and off without drawing a glyph.
// The cursor position counts the braces along with the visible text.
void font::DrawStringExecute(const unsigned char* text, int count,
                             Bitmap16Bit* bitmap, int x, int y,
                             font::TColor color_scheme, int clipX, int clipY,
                             int clipWidth, int clipHeight, int cursorPos,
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

    const int color = GetColor(color_scheme, false);

    if (count >= 0 && cell == end && cursorPos != -1) {
        DrawCursor(bitmap, x, y, color, clipX, clipY,
                   clipWidth, clipHeight, false);
        return;
    }

    const int start = cell->offset;
    for (; cell != end; ++cell) {
        int c = cell->code;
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
void font::reportUndecoded(const unsigned char* text, int offset) const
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
                      int x, int y, TColor color)
{
    DrawStringExecute(reinterpret_cast<const unsigned char*>(text), strlen(text),
                      bitmap, x, y, color,
                      0, 0, bitmap->GetWidth(), bitmap->GetHeight(), -1);
}

// Retail bug: The leading abcA and backtracked abcC tests use an unsigned
// byte, but their adjustments use signed char. A high byte with a negative
// bearing, such as 0xee in MEDFONT.FNT, reads before the table.
static int bearingGlyphIndex(int code)
{
#if HOMM3_FIX_BUGS
    return code;
#else
    return static_cast<signed char>(code);
#endif
}

// Whether a field shows all of a text, wrapped between words. The first
// line is drawn in a field lower than the font too.
bool font::holds(const char* str, int boxWidth, int boxHeight) const
{
    int lines = LineLength(str, boxWidth);
    return (lines <= 1 || lines * fs.height <= boxHeight)
        && longest_word_length(str) <= boxWidth;
}

// Align the block vertically, then fit and align each line. Braces
// affect the color but take no space in the line measurement.
void font::DrawBoundedString(const char* str, Bitmap16Bit* bitmap, int x,
                             int y, int boxWidth, int boxHeight,
                             font::TColor color_scheme, unsigned justification,
                             int cursorPos)
{
    if (!str)
        return;
    int limit = strlen(str);
    int currY = 0;
    int pos = 0;
    if (limit == 0) {
        if (cursorPos != -1) {
            DrawCursor(bitmap, x, y, GetColor(color_scheme, false),
                       x, y, boxWidth, boxHeight, false);
        }
        return;
    }

    // The smaller fonts one after the other, until one holds the text.
    if (s_smaller && cursorPos == -1 && !holds(str, boxWidth, boxHeight)) {
        font* smaller = s_smaller(*this);
        while (smaller && !smaller->holds(str, boxWidth, boxHeight))
            smaller = s_smaller(*smaller);
        if (smaller) {
            smaller->DrawBoundedString(str, bitmap, x, y, boxWidth, boxHeight,
                                       color_scheme, justification, cursorPos);
            return;
        }
    }

    if (justification & VERT_CENTER_JUSTIFIED) {
        int total;

        justification &= ~VERT_CENTER_JUSTIFIED;
        total = LineLength(str, boxWidth) * fs.height;
        if (total < boxHeight)
            currY = (boxHeight - total) / 2;
        else if (boxHeight < fs.height * 2)
            currY = (boxHeight - fs.height) / 2;
    }
    if (justification & BOTTOM_JUSTIFIED) {
        int total;

        justification &= ~BOTTOM_JUSTIFIED;
        total = LineLength(str, boxWidth) * fs.height;
        if (total < boxHeight)
            currY = boxHeight - total;
    }
    TTextCells cells;
    decode(str, limit, cells);
    limit = cells.size() - 1;
    bool cut = false;
    while (pos < limit
           && (currY + fs.height <= boxHeight || currY == 0)) {
        int width = 0;
        int lineStart = pos;
        while (isMark(cells[pos]))
            ++pos;
        if (cells[pos].code != 0 && leftBearing(cells[pos].code) < 0)
            width -= fs.abc[bearingGlyphIndex(cells[pos].code)].abcA;
        while (cells[pos].code != 0 && cells[pos].code != '\n' && width <= boxWidth) {
            if (!isMark(cells[pos]))
                width += cells[pos].width;
            ++pos;
        }
        // k is before the first cell when a line break starts the text.
        int k = pos - 1;
        while (k > lineStart && isMark(cells[k]))
            --k;
        if (pos > 0 && rightBearing(cells[k].code) < 0)
            width -= fs.abc[cells[k].code].abcC;
        if (width > boxWidth) {
            int iOrigPixelWidth = width;
            int okWidthIndex = 0;
            bool broken = false;
            if (k >= 0 && rightBearing(cells[k].code) < 0)
                width += fs.abc[bearingGlyphIndex(cells[k].code)].abcC;
            pos = k;
            while (pos >= lineStart && cells[pos].code != ' ') {
                if (!isMark(cells[pos])) {
                    width -= cells[pos].width;
                    if (currY + 2 * fs.height > boxHeight && width < boxWidth)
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
                width -= GetCharacterWidth(' ');
        }
        cut = cut || width > boxWidth;
        int currX = 0;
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
        // language a line often ends inside one, and it goes on.
        bool highlighted = breaksBetween(cells) && highlightedAt(cells, lineStart);
        DrawStringExecute(reinterpret_cast<const unsigned char*>(str + cells[lineStart].offset),
                          cells[pos].offset - cells[lineStart].offset, bitmap, currX + x,
                          currY + y, color_scheme, x, y, boxWidth, boxHeight,
                          cursorPos, highlighted);
        currY += fs.height;
        int next = nextLine(cells, lineStart, pos);
        // Retail bug: a line that ends inside a word loses the letter after
        // it, passed over like a space ("Coste por unida" of "unidad").
        cut = cut || (pos < limit && next > pos
                      && cells[pos].code != ' ' && cells[pos].code != '\n');
        pos = next;
    }
    if (s_watcher)
        s_watcher(str, cut || pos < limit);
}

int font::GetCharacterWidth(unsigned char currChar) const
{
    const TFontSpec::myABC* record = &fs.abc[currChar];
    return record->abcA + record->abcB + record->abcC;
}

long font::get_string_width(const char* arg) const
{
    TTextCells cells;
    decode(arg, strlen(arg), cells);
    long width = 0;
    for (unsigned i = 0; i < cells.size(); i++)
        width += cells[i].width;
    return width;
}

// Fit one line from the cell lineStart. Back up to a space, to a place next
// to a double-byte character, or split an overlong word.
//
// Gives the cell the line ends before, which is lineStart or earlier when
// nothing fits, and the width of the line.
int font::fitLine(const TTextCells& cells, int lineStart, int boxWidth, int& width) const
{
    int pos = lineStart;
    width = 0;
    while (cells[pos].code != 0 && cells[pos].code != '\n' && width <= boxWidth) {
        if (!isMark(cells[pos]))
            width += cells[pos].width;
        pos++;
    }
    if (width > boxWidth) {
        int candidate = 0;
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
            width -= GetCharacterWidth(' ');
    }
    return pos;
}

int font::LineLength(const char* str, int boxWidth) const
{
    TTextCells cells;
    decode(str, strlen(str), cells);
    int limit = cells.size() - 1;
    int count = 0;
    int pos = 0;
    while (pos < limit) {
        int width;
        pos = nextLine(cells, pos, fitLine(cells, pos, boxWidth, width));
        count++;
    }
    return count;
}

// Retail bug: A newline stops the inner loop without advancing idx,
// so the outer loop repeats forever.
int font::LineWidth(const char* text) const
{
    TTextCells cells;
    decode(text, strlen(text), cells);
    int idx = 0;
    int width = 0;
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

int font::LongestLineWidth(const char* str) const
{
    TTextCells cells;
    decode(str, strlen(str), cells);
    int len = cells.size() - 1;
    int pos = 0;
    int best = 0;
    while (pos < len) {
        int lineWidth = 0;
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
int font::longest_word_length(const char* str) const
{
    TTextCells cells;
    decode(str, strlen(str), cells);
    int pos = 0;
    int best = 0;
    while (cells[pos].code != 0) {
        int wordWidth = 0;
        while (cells[pos].code == ' ' || cells[pos].code == '\n')
            pos++;
        int wordStart = pos;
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

int font::LongestWrappedLineWidth(const char* str, int boxWidth) const
{
    TTextCells cells;
    decode(str, strlen(str), cells);
    int limit = cells.size() - 1;
    int pos = 0;
    int maxWidth = 0;
    while (pos < limit) {
        int width;
        pos = nextLine(cells, pos, fitLine(cells, pos, boxWidth, width));
        if (width > maxWidth)
            maxWidth = width;
    }
    return maxWidth;
}

// Hold spaces until the following word fits. A newline forces a break.
// A word wider than the box is split across lines, one character at a time.
// Next to a double-byte character a word ends without a space.
void font::wrap_text(const char* str, int boxWidth,
                     std::vector<std::string>& result)
{
    std::string line;
    int p = 0;
    int wordEnd;
    int wordWidth;
    int lineWidth = 0;
    int charWidth;
    int spaceCount;
    int spaceWidth;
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
            // this loop keeps appending empty lines.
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
        for (unsigned i = 0; i < result.size(); i++) {
            bool before = highlighted;
            TTextCells lineCells;
            decode(result[i].c_str(), result[i].size(), lineCells);
            for (unsigned j = 0; j < lineCells.size(); j++)
                if (isMark(lineCells[j]))
                    highlighted = lineCells[j].code == '{';
            if (before)
                result[i].insert(0, "{");
        }
    }
}

// The game counts the braces' own widths here, unlike everywhere else.
int font::wrappedWidth(const TTextCell& cell) const
{
    return CharacterSet::selected() && isMark(cell) ? 0 : cell.width;
}
// result.clear() erases the entire range of strings.

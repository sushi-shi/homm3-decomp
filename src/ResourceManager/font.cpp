#include "va.h"

#include <assert.h>
#include <string.h>

#include "font.h"

#include "bitmap16.h"

// Dead in retail (never called; SoD 3.1 /Od 0x531c70, unconfirmed in Complete):
// An empty font has no glyph data to count.
//
// Evidence: AB 2.1 added payload counts to both font and TSpreadsheetResource.
// The zero assignment here is inferred from the spreadsheet constructor.
// Chinese SoD omits the count even when loading data. See the version notes.
DC_ADDRESS(0x0a1ba8, 0x5c)
DC_LOC(33, 3)
font::font() : resource("", RType_font), Data(NULL)
{
    m_dataSize = 0;
}

VA_COMPGEN(0x004b5040, 0x21, SCALAR_DELETING_DTOR, font)

VA(0x004b5070, 0x9B)
DC_ADDRESS(0x0a1c04, 0x90)
MAC_ADDRESS(0x0c8cdc, 0xb8)
DC_LOC(41, 7)
font::font(const char* name, const font::TFontSpec& fontspec, int dsize,
           unsigned char* d)
    : resource(name, RType_font), fs(fontspec)
{
    Data = new unsigned char[dsize];
    m_dataSize = dsize;
    if (Data)
        memcpy(Data, d, dsize);
}

VA(0x004b5110, 0x67)
DC_ADDRESS(0x0a1c94, 0x4e)
MAC_ADDRESS(0x0c8d94, 0x7c)
OD_ADDRESS(0x5320d0, 0x83)
DC_LOC(50, 4)
font::~font()
{
    if (Data)
        delete[] Data;
}

// Built-in colors start at palette index 10. A custom color carries
// its palette index in the low byte.
DC_ADDRESS(0x0a1ce4, 0x30)
MAC_ADDRESS(0x0c8e10, 0x3c)
DC_LOC(56, 21)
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

VA(0x004b5180, 0x16)
DC_ADDRESS(0x0a1d14, 0x44)
MAC_ADDRESS(0x0c8e4c, 0x24)
OD_ADDRESS(0x532200, 0x27)
DC_LOC(81, 3)
void font::SetPalette(const TPalette16& new_palette)
{
    Palette = new_palette;
}

// The left bearing shifts the ink relative to the pen. For example,
// MEDFONT.FNT stores 'j' with bearings -1 and +1 and width 5.
//
//      x    -1  0  1  2  3  4  5
//     row    #  #  #  #  .     |
//               ^              ^
//              pen          next pen
VA(0x004b51a0, 0xA9)
DC_ADDRESS(0x0a1d58, 0xd6)
MAC_ADDRESS(0x0c8e70, 0xd0)
DC_LOC(86, 33)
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
DC_ADDRESS(0x0a1e30, 0x2c)
MAC_ADDRESS(0x0c8f40, 0x44)
DC_LOC(123, 3)
void font::DrawCursor(Bitmap16Bit* bitmap, int x, int y, int color,
                      int clipX, int clipY, int clipWidth, int clipHeight,
                      bool highlighted)
{
    DrawCharacter('_', bitmap, x, y, color + highlighted);
}

VA(0x004b5250, 0xC)
MAC_ADDRESS(0x0c8f84, 0xc)
OD_ADDRESS(0x5326a0, 0x21)
int font::get_memory_usage() const
{
    return m_dataSize + sizeof(font);
}

// Braces switch highlighting on and off without drawing a glyph.
// The cursor position counts the braces along with the visible text.
//
// Evidence: Chinese SoD 0x532927 and 0x532982 retain both arms of the
// color switch. The linker jump table supports unsigned char text.
VA(0x004b5260, 0x22E)
DC_ADDRESS(0x0a1e5c, 0x240)
MAC_ADDRESS(0x0c8f90, 0x2a8)
DC_LOC(138, 106)
void font::DrawStringExecute(const unsigned char* text, int count,
                             Bitmap16Bit* bitmap, int x, int y,
                             font::TColor color_scheme, int clipX, int clipY,
                             int clipWidth, int clipHeight, int cursorPos)
{
    y += fs.baseyoffset;
    if (*text && fs.abc[*text].abcA < 0)
        x -= fs.abc[*text].abcA;

    if (y < clipY)
        return;
    if (y + fs.height > clipY + clipHeight)
        return;

    while (count > 0) {
        if (x + fs.abc[*text].abcA >= clipX)
            break;
        x += GetCharacterWidth(*text);
        text++;
        count--;
    }

    const int color = GetColor(color_scheme, false);

    if (count == 0 && cursorPos != -1) {
        DrawCursor(bitmap, x, y, color, clipX, clipY,
                   clipWidth, clipHeight, false);
        return;
    }

    bool highlighted = false;
    int currPos = 0;
    while (count > 0) {
        unsigned char c = *text;
        if (c == '{') {
            highlighted = true;
        } else if (c == '}') {
            highlighted = false;
        } else {
            if (x + GetCharacterWidth(c) > clipX + clipWidth)
                break;
            switch (color_scheme) {
            case PRIMARY:
            case WHITE:
            case HEADING:
            case WHITE_PLAYER:
                DrawCharacter(c, bitmap, x, y, color + highlighted);
                if (cursorPos == currPos)
                    DrawCursor(bitmap, x, y, color, clipX, clipY,
                               clipWidth, clipHeight, false);
                break;
            default:
                DrawCharacter(c, bitmap, x, y, color + highlighted);
                if (cursorPos == currPos)
                    DrawCursor(bitmap, x, y, color, clipX, clipY,
                               clipWidth, clipHeight, false);
                break;
            }
            x += GetCharacterWidth(c);
        }
        text++;
        count--;
        currPos++;
    }

    if (cursorPos == currPos)
        DrawCursor(bitmap, x, y, color, clipX, clipY,
                   clipWidth, clipHeight, highlighted);
}

DC_ADDRESS(0x0a209c, 0x6a)
DC_LOC(246, 3)
void font::DrawString(const char* text, Bitmap16Bit* bitmap,
                      int x, int y, TColor color)
{
    DrawStringExecute(reinterpret_cast<const unsigned char*>(text), strlen(text),
                      bitmap, x, y, color,
                      0, 0, bitmap->GetWidth(), bitmap->GetHeight(), -1);
}

// Align the block vertically, then fit and align each line. Braces
// affect the color but take no space in the line measurement.
//
// Retail bug: The leading abcA and backtracked abcC tests use an unsigned
// byte, but their adjustments use signed char. A high byte with a negative
// bearing, such as 0xee in MEDFONT.FNT, reads before the table.
VA(0x004b5490, 0x308)
DC_ADDRESS(0x0a2108, 0x316)
MAC_ADDRESS(0x0c9238, 0x3c8)
DC_LOC(254, 156)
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
    while (pos < limit && str[pos] != 0
           && (currY + fs.height <= boxHeight || currY == 0)) {
        int width = 0;
        int lineStart = pos;
        while (str[pos] == '{' || str[pos] == '}')
            ++pos;
        if (str[pos] != 0
            && fs.abc[static_cast<unsigned char>(str[pos])].abcA < 0)
            width -= fs.abc[str[pos]].abcA;
        while (str[pos] != 0 && str[pos] != '\n' && width <= boxWidth) {
            if (str[pos] != '{' && str[pos] != '}')
                width += GetCharacterWidth(str[pos]);
            ++pos;
        }
        // Retail bug: A leading newline puts k before the start of str.
        int k = pos - 1;
        while ((str[k] == '{' || str[k] == '}') && k > lineStart)
            --k;
        if (pos > 0 && fs.abc[static_cast<unsigned char>(str[k])].abcC < 0)
            width -= fs.abc[static_cast<unsigned char>(str[k])].abcC;
        if (width > boxWidth) {
            int iOrigPixelWidth = width;
            int okWidthIndex = 0;
            if (fs.abc[static_cast<unsigned char>(str[k])].abcC < 0)
                width += fs.abc[str[k]].abcC;
            pos = k;
            while (str[pos] != ' ' && pos >= lineStart) {
                if (str[pos] != '{' && str[pos] != '}') {
                    width -= GetCharacterWidth(str[pos]);
                    if (currY + 2 * fs.height > boxHeight && width < boxWidth)
                        break;
                    if (okWidthIndex == 0 && width < boxWidth)
                        okWidthIndex = pos;
                }
                --pos;
            }
            if (pos <= lineStart) {
                // Retail bug: this is the width that did not fit. A centered
                // or right-aligned piece of a cut word starts left of the box.
                pos = okWidthIndex;
                width = iOrigPixelWidth;
            }
            if (str[pos] == ' ')
                width -= GetCharacterWidth(' ');
        }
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
        DrawStringExecute(reinterpret_cast<const unsigned char*>(str + lineStart),
                          pos - lineStart, bitmap, currX + x,
                          currY + y, color_scheme, x, y, boxWidth, boxHeight,
                          cursorPos);
        currY += fs.height;
        // Retail bug: this skips the space or newline that ended the line. A
        // word cut because it is wider than the box loses a letter instead.
        ++pos;
    }
}

VA(0x004b57a0, 0x25)
DC_ADDRESS(0x0a2420, 0x18)
MAC_ADDRESS(0x0c9600, 0x28)
OD_ADDRESS(0x5331a0, 0x3b)
DC_LOC(413, 4)
int font::GetCharacterWidth(unsigned char currChar) const
{
    const TFontSpec::myABC* record = &fs.abc[currChar];
    return record->abcA + record->abcB + record->abcC;
}

VA(0x004b57d0, 0x44)
DC_ADDRESS(0x0a2438, 0x34)
MAC_ADDRESS(0x0c9628, 0x68)
OD_ADDRESS(0x5331f0, 0x96)
DC_LOC(420, 6)
long font::get_string_width(const char* arg) const
{
    const char* p = arg;
    long width = 0;
    while (*p)
        width += GetCharacterWidth(*p++);
    return width;
}

// Count wrapped lines. Back up to a space or split an overlong word.
//
// Retail bug: The backward scan reads str[pos] before checking the
// start of the line, as in LongestWrappedLineWidth.
VA(0x004b5820, 0xF2)
DC_ADDRESS(0x0a246c, 0xe6)
MAC_ADDRESS(0x0c9690, 0x14c)
OD_ADDRESS(0x5332b0, 0x204)
DC_LOC(435, 57)
int font::LineLength(const char* str, int boxWidth) const
{
    int limit = strlen(str);
    int count = 0;
    int pos = 0;
    while (pos < limit && str[pos] != 0) {
        int width = 0;
        int lineStart = pos;
        while (str[pos] != 0 && str[pos] != '\n' && width <= boxWidth) {
            if (str[pos] != '{' && str[pos] != '}')
                width += GetCharacterWidth(str[pos]);
            pos++;
        }
        if (width > boxWidth) {
            int candidate = 0;
            pos--;
            while (str[pos] != ' ' && pos >= lineStart) {
                if (str[pos] != '{' && str[pos] != '}') {
                    width -= GetCharacterWidth(str[pos]);
                    if (candidate == 0 && width < boxWidth)
                        candidate = pos;
                }
                pos--;
            }
            if (pos <= lineStart)
                pos = candidate;
            if (str[pos] == ' ')
                width -= GetCharacterWidth(' ');
        }
        pos++;
        count++;
    }
    return count;
}

// Retail bug: A newline stops the inner loop without advancing idx,
// so the outer loop repeats forever. The game uses this only for
// single lines, so none of its own texts gets here with a newline.
VA(0x004b5920, 0x64)
DC_ADDRESS(0x0a2554, 0x74)
MAC_ADDRESS(0x0c97dc, 0xac)
OD_ADDRESS(0x533540, 0xce)
DC_LOC(496, 29)
int font::LineWidth(const char* text) const
{
    int len = strlen(text);
    int idx = 0;
    int width = 0;
    const char* str = text;
    while (idx < len && str[idx] != 0) {
        while (str[idx] != 0 && str[idx] != '\n') {
            if (str[idx] != '{' && str[idx] != '}')
                width += GetCharacterWidth(str[idx]);
            idx++;
        }
    }
    return width;
}

VA(0x004b5990, 0x76)
DC_ADDRESS(0x0a25c8, 0x86)
MAC_ADDRESS(0x0c9888, 0xc4)
OD_ADDRESS(0x533650, 0x106)
DC_LOC(535, 33)
int font::LongestLineWidth(const char* str) const
{
    int len = strlen(str);
    int pos = 0;
    int best = 0;
    while (pos < len && str[pos] != 0) {
        int lineWidth = 0;
        while (str[pos] != 0 && str[pos] != '\n') {
            if (str[pos] != '{' && str[pos] != '}')
                lineWidth += GetCharacterWidth(str[pos]);
            pos++;
        }
        if (lineWidth > best)
            best = lineWidth;
        pos++;
    }
    return best;
}

VA(0x004b5a10, 0x6F)
DC_ADDRESS(0x0a2650, 0x84)
MAC_ADDRESS(0x0c994c, 0xd4)
DC_LOC(572, 21)
int font::longest_word_length(const char* str) const
{
    int best = 0;
    while (*str != 0) {
        int wordWidth = 0;
        while (*str == ' ' || *str == '\n')
            str++;
        while (*str != 0 && *str != ' ' && *str != '\n') {
            if (*str != '{' && *str != '}')
                wordWidth += GetCharacterWidth(*str);
            str++;
        }
        if (wordWidth > best)
            best = wordWidth;
    }
    return best;
}

VA(0x004b5a80, 0x110)
DC_ADDRESS(0x0a26d4, 0xf0)
MAC_ADDRESS(0x0c9a20, 0x158)
OD_ADDRESS(0x5338d0, 0x204)
DC_LOC(602, 60)
int font::LongestWrappedLineWidth(const char* str, int boxWidth) const
{
    int limit = strlen(str);
    int pos = 0;
    int maxWidth = 0;
    while (pos < limit && str[pos] != 0) {
        int width = 0;
        int lineStart = pos;
        while (str[pos] != 0 && str[pos] != '\n' && width <= boxWidth) {
            if (str[pos] != '{' && str[pos] != '}')
                width += GetCharacterWidth(str[pos]);
            pos++;
        }
        if (width > boxWidth) {
            int candidate = 0;
            pos--;
            while (str[pos] != ' ' && pos >= lineStart) {
                if (str[pos] != '{' && str[pos] != '}') {
                    width -= GetCharacterWidth(str[pos]);
                    if (candidate == 0 && width < boxWidth)
                        candidate = pos;
                }
                pos--;
            }
            if (pos <= lineStart)
                pos = candidate;
            if (str[pos] == ' ')
                width -= GetCharacterWidth(' ');
        }
        if (width > maxWidth)
            maxWidth = width;
        pos++;
    }
    return maxWidth;
}

// Hold spaces until the following word fits. A newline forces a break.
// A word wider than the box is split across lines, one character at a time.
//
// Evidence: SoD 3.1 /Od 0x533b60 shares charWidth between spaces and
// individual glyphs. The jump table supports the name wrap_text.
VA(0x004b5b90, 0x3A5)
MAC_ADDRESS(0x0c9b78, 0x270)
OD_ADDRESS(0x533b60, 0x2b9)
void font::wrap_text(const char* str, int boxWidth,
                     std::vector<std::string>& result)
{
    std::string line;
    const char* p;
    const char* wordEnd;
    int wordWidth;
    int lineWidth = 0;
    int charWidth;
    int spaceCount;
    int spaceWidth;
    line = "";
    p = str;
    result.clear();
    while (*p != 0) {
        spaceWidth = 0;
        spaceCount = 0;
        charWidth = GetCharacterWidth(' ');
        while (*p == ' ' || *p == '\n') {
            if (*p == '\n') {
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
        while (*wordEnd != 0 && *wordEnd != ' ' && *wordEnd != '\n') {
            wordWidth += GetCharacterWidth(*wordEnd);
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
                while (*p != 0 && *p != ' ' && *p != '\n') {
                    charWidth = GetCharacterWidth(*p);
                    if (lineWidth + charWidth > boxWidth)
                        break;
                    line += *p;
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
        while (p != wordEnd) {
            line += *p;
            p++;
        }
        lineWidth += wordWidth;
    }
    if (lineWidth > 0)
        result.push_back(line);
}

// result.clear() erases the entire range of strings.
VA_COMPGEN(0x004B6010, 0x175, VECTOR_ERASE, string)

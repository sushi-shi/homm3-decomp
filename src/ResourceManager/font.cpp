// 18 functions in link order.
#include "va.h"

#include <assert.h>
#include <string.h>

#include "font.h"

#include "bitmap16.h"

DC_ADDRESS(0x0a1ba8, 0x5c)
DC_LOC(33, 3)
font::font() : resource("", RType_font), Data(NULL)
{
}

VA_COMPGEN(0x004b5040, 0x21, SCALAR_DELETING_DTOR, font)

// The resource type is 0x50; the neighbouring proven values are
// text 2, bitmap24 0x11 and sfx 0x20.
VA(0x004b5070, 0x9B)
DC_ADDRESS(0x0a1c04, 0x90)
MAC_ADDRESS(0x0c8cdc, 0xb8)  // anchor-global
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

// The decorated DC member signature uses TColor and bool (_N). Both string
// renderers call this ordinary member (inlined); the shared return and
// nested highlight stay.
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
MAC_ADDRESS(0x0c8e4c, 0x24)  // anchor-global
OD_ADDRESS(0x532200, 0x27)
DC_LOC(81, 3)
void font::SetPalette(const TPalette16& new_palette)
{
    // DC82 calls the reference copy assignment; Complete calls the pointer
    // assignment, which copies palette data through that canonical overload.
    Palette = &new_palette;
}

VA(0x004b51a0, 0xA9)
DC_ADDRESS(0x0a1d58, 0xd6)
MAC_ADDRESS(0x0c8e70, 0xd0)
DC_LOC(86, 33)
void font::DrawCharacter(int c, Bitmap16Bit* bmp, int x, int y, int color) const
{
    assert(c >= 0 && c < 256);
    if (c < 0)
        return;
    if (c >= 256)
        return;
    int width = fs.abc[c].abcB;
    int height = fs.height;
    unsigned char* src = Data + fs.Offset[c];
    unsigned char* dst = static_cast<unsigned char*>(
                             static_cast<void*>(bmp->GetMap(0, 0)))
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

// DC proves the ordinary nine-argument member and the underscore draw;
// clip arguments are unused. Inlined at the string-rendering call sites.
// The decorated bool (_N) remains the highlight interface.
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
unsigned int font::getSize() const
{
    return m_dataSize + sizeof(font);
}

VA(0x004b5260, 0x22E)
DC_ADDRESS(0x0a1e5c, 0x240)
MAC_ADDRESS(0x0c8f90, 0x2a8)
DC_LOC(138, 106)
void font::DrawStringExecute(const char* text, int count, Bitmap16Bit* bitmap,
                             int x, int y, font::TColor color_scheme, int clipX,
                             int clipY, int clipWidth, int clipHeight,
                             int cursorPos)
{
    int currPos;
    bool highlighted;
    unsigned char c;

    y += fs.baseyoffset;
    if (*text && fs.abc[static_cast<unsigned char>(*text)].abcA < 0)
        x -= fs.abc[static_cast<unsigned char>(*text)].abcA;

    if (y < clipY)
        return;
    if (y + fs.height > clipY + clipHeight)
        return;

    while (count > 0) {
        if (x + fs.abc[static_cast<unsigned char>(*text)].abcA >= clipX)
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

    highlighted = false;
    currPos = 0;
    while (count > 0) {
        c = *text;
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
    DrawStringExecute(text, strlen(text), bitmap, x, y, color,
                      0, 0, bitmap->GetWidth(), bitmap->GetHeight(), -1);
}

// The layout pass: split `str` into lines that fit boxWidth, place the
// block vertically per the justification bits, and hand each line to
// DrawStringExecute. Locals carry the Dreamcast names (limit,
// lineStart, iOrigPixelWidth, okWidthIndex); `{` and `}` are the
// in-string colour markers and are weightless everywhere.
// Retail bug: two of the three bearing adjustments (the line-start abcA
// and the backtrack abcC) test fs.abc[] through the zero-extended character
// but read the value through the plain (signed) char, so a character of
// 0x80 or above reads before the table. The plain bottom-justification
// `total` is retained, and currY is initialized before strlen, pos after
// it.
VA(0x004b5490, 0x308)
DC_ADDRESS(0x0a2108, 0x316)
MAC_ADDRESS(0x0c9238, 0x3c8)  // anchor-global
DC_LOC(254, 156)
void font::DrawBoundedString(const char* str, Bitmap16Bit* bitmap, int x,
                             int y, int boxWidth, int boxHeight,
                             font::TColor color_scheme, unsigned justification,
                             int cursorPos)
{
    int currY;
    int pos;
    int limit;
    int lineStart;
    int height;
    int width;

    if (!str)
        return;
    currY = 0;
    limit = strlen(str);
    pos = 0;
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
        height = fs.height;
        total = LineLength(str, boxWidth) * height;
        if (total < boxHeight)
            currY = (boxHeight - total) / 2;
        else if (boxHeight < height * 2)
            currY = (boxHeight - height) / 2;
    }
    if (justification & BOTTOM_JUSTIFIED) {
        int total;

        justification &= ~BOTTOM_JUSTIFIED;
        total = LineLength(str, boxWidth) * fs.height;
        if (total < boxHeight)
            currY = boxHeight - total;
    }
    if (limit <= 0)
        return;

    while (pos < limit) {
        int k;
        int currX;

        if (str[pos] == 0)
            return;
        height = fs.height;
        if (currY + height > boxHeight && currY != 0)
            return;
        width = 0;
        lineStart = pos;
        while (str[pos] == '{' || str[pos] == '}')
            ++pos;
        if (str[pos] != 0
            && fs.abc[static_cast<unsigned char>(str[pos])].abcA < 0)
            width = -fs.abc[str[pos]].abcA;
        while (str[pos] != 0 && str[pos] != '\n' && width <= boxWidth) {
            if (str[pos] != '{' && str[pos] != '}')
                width += GetCharacterWidth(str[pos]);
            ++pos;
        }
        k = pos - 1;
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
                    if (currY + 2 * height > boxHeight && width < boxWidth)
                        break;
                    if (okWidthIndex == 0 && width < boxWidth)
                        okWidthIndex = pos;
                }
                --pos;
            }
            if (pos <= lineStart) {
                pos = okWidthIndex;
                width = iOrigPixelWidth;
            }
            if (str[pos] == ' ')
                width -= GetCharacterWidth(' ');
        }
        currX = 0;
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
        DrawStringExecute(str + lineStart, pos - lineStart, bitmap, x + currX,
                          y + currY, color_scheme, x, y, boxWidth, boxHeight,
                          cursorPos);
        currY += fs.height;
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
    const unsigned char* p = reinterpret_cast<const unsigned char*>(arg);
    long width = 0;
    while (*p) {
        // Chinese SoD at 0x53321b includes 0xa0 here. The wrapped
        // line routines skip a second byte only above 0xa0.
        if (*p >= 0xa0) {
            width += GetCharacterWidth(*p++);
            p++;
        } else {
            width += GetCharacterWidth(*p++);
        }
    }
    return width;
}

// Chinese SoD at 0x5332b0 steps over double-byte characters in both
// directions and adds two to the result. OnKeyPress subtracts both.
// Retail bug: the backward scan reads str[pos] before checking the
// start of the line, and the final scan tests the byte after advancing.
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
            if (static_cast<unsigned char>(str[pos]) > 0xa0)
                pos++;
            pos++;
        }
        if (width > boxWidth) {
            int candidate = 0;
            pos--;
            if (static_cast<unsigned char>(str[pos]) > 0xa0)
                pos--;
            while (str[pos] != ' ' && pos >= lineStart) {
                if (str[pos] != '{' && str[pos] != '}') {
                    width -= GetCharacterWidth(str[pos]);
                    if (candidate == 0 && width < boxWidth)
                        candidate = pos;
                }
                pos--;
                if (static_cast<unsigned char>(str[pos]) > 0xa0)
                    pos--;
            }
            if (pos <= lineStart)
                pos = candidate;
            if (str[pos] == ' ')
                width -= GetCharacterWidth(str[pos]);
        }
        pos++;
        if (static_cast<unsigned char>(str[pos]) > 0xa0)
            pos++;
        count++;
    }
    return count + 2;
}

// Retail bug: nothing steps over a newline (LongestLineWidth below has
// the increment), so a text that contains one never leaves the outer loop.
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
            if (static_cast<unsigned char>(str[idx]) > 0xa0)
                idx++;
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
            if (static_cast<unsigned char>(str[pos]) > 0xa0)
                pos++;
            pos++;
        }
        if (lineWidth > best)
            best = lineWidth;
        pos++;
        if (static_cast<unsigned char>(str[pos]) > 0xa0)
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
    const char* p = str;
    while (*p != 0) {
        int wordWidth = 0;
        while (*p == ' ' || *p == '\n')
            p++;
        while (*p != 0 && *p != ' ' && *p != '\n') {
            if (*p != '{' && *p != '}')
                wordWidth += GetCharacterWidth(*p);
            p++;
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
            if (static_cast<unsigned char>(str[pos]) > 0xa0)
                pos++;
            pos++;
        }
        if (width > boxWidth) {
            int candidate = 0;
            pos--;
            if (static_cast<unsigned char>(str[pos]) > 0xa0)
                pos--;
            while (str[pos] != ' ' && pos >= lineStart) {
                if (str[pos] != '{' && str[pos] != '}') {
                    width -= GetCharacterWidth(str[pos]);
                    if (candidate == 0 && width < boxWidth)
                        candidate = pos;
                }
                if (static_cast<unsigned char>(str[pos]) > 0xa0)
                    pos--;
                pos--;
            }
            if (pos <= lineStart)
                pos = candidate;
            if (str[pos] == ' ')
                width -= GetCharacterWidth(str[pos]);
        }
        if (width > maxWidth)
            maxWidth = width;
        pos++;
        if (static_cast<unsigned char>(str[pos]) > 0xa0)
            pos++;
    }
    return maxWidth;
}

// E:\gamedcs\font.cpp - font.obj's tail, and the only member that
// wraps text into lines of at most boxWidth pixels. Local declarations
// follow the Chinese frame at 0x533b60. The blank and the
// characters of a long word share a width slot at [ebp-0x34].
VA(0x004b5b90, 0x3A5)
MAC_ADDRESS(0x0c9b78, 0x270)  // anchor-member (fs.abc[' '] at this+0x1bc), retail-only
OD_ADDRESS(0x533b60, 0x2b9)
void font::fillLinesVector(const char* str, int boxWidth,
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
        // Chinese SoD at 0x533c5a measures one glyph before checking
        // the available width. A line can break without a space.
        if (*wordEnd != 0 && *wordEnd != ' ' && *wordEnd != '\n') {
            wordWidth += GetCharacterWidth(*wordEnd);
            if (static_cast<unsigned char>(*wordEnd) >= 0xa0)
                wordEnd++;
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
            // Quirk: a character wider than boxWidth makes no progress
            // here; the loop would append empty lines without end.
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

// The vector<string> range erase `result.clear()` reaches.
VA_COMPGEN(0x004B6010, 0x175, VECTOR_ERASE, string)

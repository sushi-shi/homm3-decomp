// 18 functions in link order.
#include "va.h"

#include <assert.h>
#include <stdlib.h>
#include <string.h>

#include "font.h"

#include "bitmap16.h"
#include "hzkfont.h"
#include "platform.h"

static int g_cachedDataSize;
static HzkFont* g_hzk12;
static HzkFont* g_hzk16;
static HzkFont* g_hzk24;
static unsigned char* g_cachedData;
static font::TFontSpec* g_cachedSpec;
static int g_hzkLoaded;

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
OD_ADDRESS(0x531d60, 0x2b8)
DC_LOC(41, 7)
font::font(const char* name, const font::TFontSpec& fontspec, int dsize,
           unsigned char* d)
    : resource(name, RType_font), fs(fontspec)
{
    if (!g_hzkLoaded) {
        g_hzk12 = new HzkFont("HZK12", 12, 12);
        g_hzk16 = new HzkFont("HZK12", 12, 12);
        g_hzk24 = new HzkFont("HZK24h", 24, 24);
        g_hzkLoaded = 1;
    }

    // The game reuses the 16-pixel font for requests for a 20-pixel font.
    if (fontspec.height == 16) {
        g_cachedSpec = new TFontSpec;
        memcpy(g_cachedSpec, &fontspec, sizeof(TFontSpec));
        g_cachedDataSize = dsize;
        g_cachedData = new unsigned char[dsize];
        memcpy(g_cachedData, d, dsize);
    }
    if (fontspec.height == 20) {
        memcpy(&fs, g_cachedSpec, sizeof(TFontSpec));
        d = g_cachedData;
        dsize = g_cachedDataSize;
    }
    // Retail bug: get_memory_usage reads m_dataSize, but this constructor
    // leaves it uninitialized. Complete sets it to dsize.
    Data = new unsigned char[dsize];
    if (Data)
        memcpy(Data, d, dsize);
    for (int i = 0xa0; i < 256; i++) {
        fs.abc[i].abcA = 1;
        fs.abc[i].abcB = fontspec.height < 24 ? 12 : 24;
        fs.abc[i].abcC = 1;
    }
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
OD_ADDRESS(0x532230, 0x2ec)
DC_LOC(86, 33)
void font::DrawCharacter(const unsigned char* text, Bitmap16Bit* bmp,
                         int x, int y, int color) const
{
    unsigned char c = *text;
    unsigned char* src = Data + fs.Offset[c];
    unsigned char* dst = static_cast<unsigned char*>(
                             static_cast<void*>(bmp->GetMap(0, 0)))
                         + y * bmp->GetPitch() + 2 * x;
    int width = fs.abc[c].abcB;
    int height = fs.height;
    if (c >= 0xa0) {
        if (fs.height < 16)
            height = width = 12;
        else if (fs.height < 24)
            height = width = 12;
        else
            height = width = 24;
        // SoD 0x532306 reads the offset again here, then uses the HZK
        // bitmap instead of the single-byte glyph.
        unsigned char* src = Data + fs.Offset[c];
        dst += 2;
        const unsigned char* glyph;
        switch (height) {
        case 12:
            glyph = g_hzk12->glyph(text);
            break;
        case 16:
            glyph = g_hzk16->glyph(text);
            break;
        case 24:
            glyph = g_hzk24->glyph(text);
            break;
        }
        for (int row = 0; row < height; row++) {
            unsigned short* out = static_cast<unsigned short*>(static_cast<void*>(dst));
            for (int col = 0; col < width; col++) {
                if (glyph[col * ((width + 7) / 8) + row / 8] & (1 << (7 - row % 8)))
                    *out = Palette.Palette[color];
                out++;
            }
            dst += bmp->GetPitch();
        }
        return;
    }
    dst += 2 * fs.abc[c].abcA;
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
OD_ADDRESS(0x532650, 0x3f)
DC_LOC(123, 3)
void font::DrawCursor(Bitmap16Bit* bitmap, int x, int y, int color,
                      int clipX, int clipY, int clipWidth, int clipHeight,
                      bool highlighted)
{
    unsigned char cursor = '_';
    DrawCharacter(&cursor, bitmap, x, y, color + highlighted);
}

VA(0x004b5250, 0xC)
MAC_ADDRESS(0x0c8f84, 0xc)
OD_ADDRESS(0x5326a0, 0x21)
int font::get_memory_usage() const
{
    return m_dataSize + sizeof(font);
}

// Evidence: the unsigned-char text fits the SoD 3.1 jump table.
VA(0x004b5260, 0x22E)
DC_ADDRESS(0x0a1e5c, 0x240)
MAC_ADDRESS(0x0c8f90, 0x2a8)
OD_ADDRESS(0x5326d0, 0x396)
DC_LOC(138, 106)
void font::DrawStringExecute(const unsigned char* text, int count,
                             Bitmap16Bit* bitmap, int x, int y,
                             font::TColor color_scheme, int clipX, int clipY,
                             int clipWidth, int clipHeight, int cursorPos)
{
    // The localizer left timing calls on two GB2312 strings ("player"
    // and "this morning") and on some strings starting with a lead byte.
    if (strstr(text, "\xcd\xe6\xbc\xd2"))
        GetTickCount();
    if (strstr(text, "\xbd\xf1\xcc\xec\xd4\xe7\xc9\xcf"))
        GetTickCount();
    if (static_cast<unsigned char>(*text) > 0xa0 && strlen(text) != 12)
        GetTickCount();

    y += fs.baseyoffset;
    if (static_cast<unsigned char>(*text) && static_cast<unsigned char>(*text) < 0xa0
        && fs.abc[static_cast<unsigned char>(*text)].abcA < 0)
        x -= fs.abc[static_cast<unsigned char>(*text)].abcA;

    if (y < clipY)
        return;
    if (y + fs.height > clipY + clipHeight)
        return;

    while (count > 0 && x + 1 < clipX) {
        if (static_cast<unsigned char>(*text) < 0xa0) {
            x += GetCharacterWidth(*text);
        } else {
            x += GetCharacterWidth(*text);
            text++;
            count--;
        }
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
                DrawCharacter(reinterpret_cast<const unsigned char*>(text),
                              bitmap, x, y, color + highlighted);
                if (cursorPos == currPos)
                    DrawCursor(bitmap, x, y, color, clipX, clipY,
                               clipWidth, clipHeight, false);
                break;
            default:
                DrawCharacter(reinterpret_cast<const unsigned char*>(text),
                              bitmap, x, y, color + highlighted);
                if (cursorPos == currPos)
                    DrawCursor(bitmap, x, y, color, clipX, clipY,
                               clipWidth, clipHeight, false);
                break;
            }
            x += GetCharacterWidth(c);
        }
        if (static_cast<unsigned char>(*text) >= 0xa0) {
            text++;
            count--;
            currPos++;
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

// The layout pass: split `str` into lines that fit boxWidth, place the
// block vertically per the justification bits, and hand each line to
// DrawStringExecute. Locals carry the Dreamcast names (limit,
// lineStart, iOrigPixelWidth, okWidthIndex); `{` and `}` are the
// in-string colour markers and are weightless everywhere.
// The Chinese layout pass can wrap between characters. It skips the
// trailing byte of a double-byte glyph in both directions.
// Retail bug: the bearing adjustments index the table through a signed
// char for bytes below 0xa0, so 0x80..0x9f read before the table.
//
// Evidence: the declarations and the loop head are the SoD 3.1 /Od body's
// (0x532bc0), whose Chinese text handling is the only difference.
VA(0x004b5490, 0x308)
DC_ADDRESS(0x0a2108, 0x316)
MAC_ADDRESS(0x0c9238, 0x3c8)  // anchor-global
OD_ADDRESS(0x532bc0, 0x4aa)
DC_LOC(254, 156)
void font::DrawBoundedString(const char* str, Bitmap16Bit* bitmap, int x,
                             int y, int boxWidth, int boxHeight,
                             font::TColor color_scheme, unsigned justification,
                             int cursorPos)
{
    // Retail bug: the timing check calls atoi before the null check.
    if (atoi(str) == 5)
        GetTickCount();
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
        if (static_cast<unsigned char>(str[pos]) < 0xa0 && str[pos] != 0
            && fs.abc[str[pos]].abcA < 0)
            width -= fs.abc[str[pos]].abcA;
        while (str[pos] != 0 && str[pos] != '\n' && width <= boxWidth) {
            if (str[pos] != '{' && str[pos] != '}')
                width += GetCharacterWidth(str[pos]);
            if (static_cast<unsigned char>(str[pos]) > 0xa0)
                ++pos;
            ++pos;
        }
        int k = pos - 1;
        if (static_cast<unsigned char>(str[k]) > 0xa0)
            --k;
        if ((str[pos] == 0 || str[pos] == '\n') && width <= boxWidth) {
            // The whole line fits.
        } else {
            pos = k;
            width -= GetCharacterWidth(str[k]);
        }
        while ((str[k] == '{' || str[k] == '}') && k > lineStart)
            --k;
        if (pos > 0 && static_cast<unsigned char>(str[k]) < 0xa0 && fs.abc[str[k]].abcC < 0)
            width -= fs.abc[str[k]].abcC;
        if (width > boxWidth) {
            int iOrigPixelWidth = width;
            int okWidthIndex = 0;
            if (static_cast<unsigned char>(str[k]) < 0xa0 && fs.abc[str[k]].abcC < 0)
                width += fs.abc[str[k]].abcC;
            pos = k;
            if (pos <= lineStart) {
                pos = okWidthIndex;
                width = iOrigPixelWidth;
            }
            if (str[pos] == ' ')
                width -= GetCharacterWidth(str[pos]);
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
        while (str[pos] == '\n')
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

// Chinese SoD at 0x5337b3 returns a fixed dialog width. The original
// word scan survives immediately after the jump to the epilogue.
VA(0x004b5a10, 0x6F)
DC_ADDRESS(0x0a2650, 0x84)
MAC_ADDRESS(0x0c994c, 0xd4)
OD_ADDRESS(0x5337a0, 0xef)
DC_LOC(572, 21)
int font::longest_word_length(const char* p) const
{
    int best = 0;
    return 300;

    // SoD 0x5337bd retains the scan below even though the game skips it.
    while (*p != 0) {
        int wordWidth = 0;
        while (*p == ' ' || *p == '\n')
            p++;
        while (*p != 0 && *p != ' ' && *p != '\n' && static_cast<unsigned char>(*p) < 0xa0) {
            if (*p != '{' && *p != '}')
                wordWidth += GetCharacterWidth(*p);
            if (static_cast<unsigned char>(*p) > 0xa0)
                p++;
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
// produces text rather than measuring it: it word-wraps `str` into
// `result` at `boxWidth` pixels; the space width is `fs.abc[' ']`. NH3API
// corroborates the parameter shape. Line width is added
// before word width is subtracted, and pending spaces count down. The
// declarations follow the SoD 3.1 /Od frame (0x533b60): the blank and the
// characters of a long word share one width local.
//
// Evidence: wrap_text fits the SoD 3.1 jump table.
VA(0x004b5b90, 0x3A5)
MAC_ADDRESS(0x0c9b78, 0x270)  // anchor-member (fs.abc[' '] at this+0x1bc), retail-only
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
            // Retail bug: a character wider than boxWidth makes no progress
            // here; the loop appends empty lines without end.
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

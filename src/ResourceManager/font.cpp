#include <assert.h>
#include <string.h>

#include "font.h"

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

// The shadow 32-bit text gets, by the first four letters of the font's
// name: a glyph's own shadow pixels are not drawn, and every ink pixel
// casts one instead. Fonts not named here keep the 16-bit look, with
// black for the glyph's shadow pixels.
//
//   TINY        the pixel below right darkened to 7/8
//   SMAL, S_TI  the pixel below right darkened to 1/2
//   MEDF, BIGF  the pixel below right black
//   VERD, CHAM  a dark grey outline: the four neighbours of every ink
//               pixel, drawn before the ink
enum EGlyphShadow {
    GLYPH_SHADOW_GLYPH,
    GLYPH_SHADOW_SEVEN_EIGHTHS,
    GLYPH_SHADOW_HALF,
    GLYPH_SHADOW_BLACK,
    GLYPH_SHADOW_OUTLINE
};

const TPixel32 kGlyphOutlineColor = 0x404040;

static bool FontNameStarts(const char* name, const char* prefix)
{
    for (int i = 0; i < 4; ++i) {
        char letter = name[i];
        if (letter >= 'a' && letter <= 'z')
            letter = static_cast<char>(letter - 'a' + 'A');
        if (letter != prefix[i])
            return false;
    }
    return true;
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

// Draw one glyph of width x height pixels with its ink at x, y of a 32-bit
// bitmap. A glyph that does not lie inside the bitmap's pixels is left
// out, and shadow pixels outside them are not drawn; a shadow beyond the
// right edge lands at the start of the next row.
void font::DrawCharacter32(const unsigned char* src, int width, int height,
                           Bitmap16Bit* bmp, int x, int y,
                           TPixel32 color) const
{
    const int pitch = bmp->GetPitch();
    unsigned char* const begin = static_cast<unsigned char*>(
        static_cast<void*>(bmp->GetMap32(0, 0)));
    unsigned char* const end = begin + bmp->GetHeight() * pitch;
    unsigned char* dst = static_cast<unsigned char*>(
        static_cast<void*>(bmp->GetMap32(x, y)));
    if (width <= 0 || height <= 0 || dst < begin
        || dst + (height - 1) * pitch + width * 4 > end)
        return;

    const EGlyphShadow shadow = GlyphShadow(get_Name());
    const unsigned char* in = src;
    if (shadow == GLYPH_SHADOW_OUTLINE) {
        unsigned char* line = dst;
        for (int row = 0; row < height; ++row) {
            for (int col = 0; col < width; ++col) {
                if (*in++ != GLYPH_PIXEL_SOLID)
                    continue;
                unsigned char* pixel = line + col * 4;
                unsigned char* const neighbor[4] = {
                    pixel - pitch, pixel + pitch, pixel - 4, pixel + 4
                };
                for (int i = 0; i < 4; ++i) {
                    if (neighbor[i] >= begin && neighbor[i] < end) {
                        *static_cast<TPixel32*>(static_cast<void*>(
                            neighbor[i])) = kGlyphOutlineColor;
                    }
                }
            }
            line += pitch;
        }
        in = src;
    }

    for (int row = 0; row < height; ++row) {
        TPixel32* out = static_cast<TPixel32*>(static_cast<void*>(dst));
        for (int col = 0; col < width; ++col) {
            unsigned char pix = *in++;
            if (shadow == GLYPH_SHADOW_GLYPH) {
                if (pix != 0)
                    out[col] = pix == GLYPH_PIXEL_SOLID ? color : 0;
                continue;
            }
            if (pix != GLYPH_PIXEL_SOLID)
                continue;
            unsigned char* cast = static_cast<unsigned char*>(
                static_cast<void*>(out + col)) + pitch + 4;
            if (shadow != GLYPH_SHADOW_OUTLINE && cast < end) {
                TPixel32* below = static_cast<TPixel32*>(
                    static_cast<void*>(cast));
                if (shadow == GLYPH_SHADOW_SEVEN_EIGHTHS) {
                    *below = QuarterPixel32(*below)
                        + ((*below >> 3) & 0x1f1f1f) + HalfPixel32(*below);
                } else if (shadow == GLYPH_SHADOW_HALF) {
                    *below = HalfPixel32(*below);
                } else {
                    *below = 0;
                }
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
    if (TrueColorScreen()) {
        DrawCharacter32(src, width, height, bmp, x + fs.abc[c].abcA, y,
                        Palette.Palette32[color]);
        return;
    }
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

// Braces switch highlighting on and off without drawing a glyph; the
// text starts highlighted when it continues a highlighted run.
// The cursor position counts the braces along with the visible text.
void font::DrawStringExecute(const unsigned char* text, int count,
                             Bitmap16Bit* bitmap, int x, int y,
                             font::TColor color_scheme, int clipX, int clipY,
                             int clipWidth, int clipHeight, int cursorPos,
                             bool highlighted)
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

void font::DrawString(const char* text, Bitmap16Bit* bitmap,
                      int x, int y, TColor color)
{
    DrawStringExecute(reinterpret_cast<const unsigned char*>(text), strlen(text),
                      bitmap, x, y, color,
                      0, 0, bitmap->GetWidth(), bitmap->GetHeight(), -1, false);
}

// The leading abcA and backtracked abcC adjustments look up the same
// unsigned byte as their tests. The original used a signed char for the
// adjustments, so a high byte with a negative bearing, such as 0xee in
// MEDFONT.FNT or a Cyrillic letter, read before the table.
static int bearingGlyphIndex(char glyph)
{
    return static_cast<unsigned char>(glyph);
}

// Align the block vertically, then fit and align each line. Braces
// affect the color but take no space in the line measurement.
// A highlighted run that wraps stays highlighted on the next line. The
// original started every line unhighlighted.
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
    bool highlighted = false;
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
            width -= fs.abc[bearingGlyphIndex(str[pos])].abcA;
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
                width += fs.abc[bearingGlyphIndex(str[k])].abcC;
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
                          cursorPos, highlighted);
        for (int brace = lineStart; brace <= pos && brace < limit; ++brace) {
            if (str[brace] == '{')
                highlighted = true;
            else if (str[brace] == '}')
                highlighted = false;
        }
        currY += fs.height;
        ++pos;
    }
}

int font::GetCharacterWidth(unsigned char currChar) const
{
    const TFontSpec::myABC* record = &fs.abc[currChar];
    return record->abcA + record->abcB + record->abcC;
}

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
// so the outer loop repeats forever.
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
            // this loop keeps appending empty lines.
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

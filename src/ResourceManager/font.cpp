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

#include <assert.h>
#include <string.h>

#include "font.h"

#include "bitmap16.h"

font::font() : resource("", RType_font), Data(NULL)
{
}

// The resource type is 0x50.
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
    Palette = &new_palette;
}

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

unsigned int font::getSize() const
{
    return m_dataSize + sizeof(font);
}

void font::DrawCursor(Bitmap16Bit* bitmap, int x, int y, int color,
                      int clipX, int clipY, int clipWidth, int clipHeight,
                      bool highlighted)
{
    DrawCharacter('_', bitmap, x, y, color + highlighted);
}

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

void font::DrawString(const char* text, Bitmap16Bit* bitmap,
                      int x, int y, TColor color)
{
    DrawStringExecute(text, strlen(text), bitmap, x, y, color,
                      0, 0, bitmap->GetWidth(), bitmap->GetHeight(), -1);
}

// The layout pass: split `str` into lines that fit boxWidth, place the
// block vertically per the justification bits, and hand each line to
// DrawStringExecute. Retail bug: two of the three bearing adjustments (the
// line-start abcA and the backtrack abcC) test fs.abc[] through the
// zero-extended character but read the value through the plain (signed)
// char, so a character of 0x80 or above reads before the table.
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

int font::GetCharacterWidth(unsigned char currChar) const
{
    const TFontSpec::myABC* record = &fs.abc[currChar];
    return record->abcA + record->abcB + record->abcC;
}

long font::get_string_width(const char* arg) const
{
    long width = 0;
    for (const char* p = arg; *p;)
        width += GetCharacterWidth(*p++);
    return width;
}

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
            for (;;) {
                pos--;
                if (str[pos] == ' ')
                    break;
                if (pos < lineStart)
                    break;
                if (str[pos] != '{' && str[pos] != '}') {
                    width -= GetCharacterWidth(str[pos]);
                    if (candidate == 0 && width < boxWidth)
                        candidate = pos;
                }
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

// Retail bug: nothing steps over a newline (LongestLineWidth below has
// the increment), so a text that contains one never leaves the outer loop.
int font::LineWidth(const char* text) const
{
    int len = strlen(text);
    int idx = 0;
    int width = 0;
    while (idx < len && text[idx] != 0) {
        while (text[idx] != 0 && text[idx] != '\n') {
            if (text[idx] != '{' && text[idx] != '}')
                width += GetCharacterWidth(text[idx]);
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

int font::LongestWrappedLineWidth(const char* str, int boxWidth) const
{
    int limit = strlen(str);
    int maxWidth = 0;
    int pos = 0;
    while (pos < limit && str[pos] != 0) {
        int width = 0;
        int lineStart = pos;
        while (str[pos] != 0) {
            if (str[pos] == '\n')
                break;
            if (width > boxWidth)
                break;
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

// The space width is `fs.abc[' ']`. Line width is added before word width
// is subtracted, and pending spaces count down. Entry declarations: p,
// wordEnd, wordWidth, lineWidth, spaceCount, spaceWidth.
void font::fillLinesVector(const char* str, int boxWidth,
                           std::vector<std::string>& result)
{
    const char* p;
    const char* wordEnd;
    int wordWidth;
    std::string line;
    int lineWidth = 0;
    int spaceCount;
    int spaceWidth;
    line = "";
    p = str;
    result.clear();
    while (*p != 0) {
        spaceWidth = 0;
        spaceCount = 0;
        int blankWidth = GetCharacterWidth(' ');
        while (*p == ' ' || *p == '\n') {
            if (*p == '\n') {
                result.push_back(line);
                line = "";
                lineWidth = 0;
                spaceCount = 0;
                spaceWidth = 0;
            } else {
                spaceCount++;
                spaceWidth += blankWidth;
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
            // Quirk: a character wider than boxWidth makes no progress
            // here; the loop would append empty lines without end.
            while (wordWidth > boxWidth) {
                while (*p != 0 && *p != ' ' && *p != '\n') {
                    int charWidth = GetCharacterWidth(*p);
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

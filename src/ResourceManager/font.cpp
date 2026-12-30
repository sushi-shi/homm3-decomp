#include <assert.h>
#include <string.h>

#include "font.h"

#include "bitmap16.h"
#include "csprite.h"
#include "expansion.h"
#include "modpicture.h"
#include "palette.h"
#include "resourcemanager.h"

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

// Color tags in installed ERA text become single nonprinting bytes.
//
//     {~Red}no {~Blue}sea{~} here{~}
//     ^ 0x0e   ^ 0x1e    ^ 0x1f  ^ 0x1f
// A wrapped line marks even the ordinary ink of the widget (00000000) with 0x0b.
// The seventeen bytes before the end code came first. Two more colors are the
// bytes 0x01 and 0x02. The rest is 0x03 and three binary digits (see PICTURE).
// The digits 1 1 1 are no color: two more tell where the lines stand that begin
// before the end code, 0 0 left, 0 1 in the middle and 1 0 right. After 1 1 come five
// digits, the place in the table of the colors that a text names by their red, green and blue.
enum { WIDGET_INK = 0x0b, TEXT_COLOR = 0x0e, TEXT_COLOR_END = 0x1f, MORE_COLORS = 2, RARE_COLOR = 0x03, RARE_COLORS = 7 };
enum { ERA_HIGHLIGHT = 0x89, ALIGNMENT = 0x8f, ALIGNMENT_DIGIT = 0x92, ALIGNED = 0x94,
       OWN_COLOR = 0x97, OWN_COLORS = 32 };
enum { NO_MARK = 0, MORE_COLOR = 0x01, RARE_MARK = 0x80, FIRST_RARE = 0x88, NONBREAKING_SPACE = 0xa0,
       // What the digits behind 0x03 say. OWN_SIGN is 1 1 1 and then 1 1.
       COLOR_DIGITS = 3, COLOR_MASK = 7, NO_COLOR = 7, SIDE_DIGITS = 2, OWN_SIGN = 0x1f, OWN_DIGITS = 5,
       LEFT_SIDE = 0, MIDDLE_SIDE, RIGHT_SIDE };

static const u8 s_textColors[TEXT_COLOR_END - TEXT_COLOR + MORE_COLORS + RARE_COLORS][3] = {
    {0xff,0x00,0x00}, {0xff,0xd7,0x00}, {0x32,0xcd,0x32}, {0x1e,0x90,0xff},
    {0xff,0xa5,0x00}, {0xff,0xff,0xff}, {0x00,0xff,0xff}, {0x00,0xff,0x00},
    {0xd6,0xd6,0xd6}, {0x00,0x80,0x00}, {0xda,0xa5,0x20}, {0xc9,0xc9,0xc9},
    {0x80,0x80,0x80}, {0xee,0x82,0xee}, {0xf2,0x02,0x02}, {0xff,0xff,0x00},
    {0x00,0x00,0xff},
    {0xa9,0xa9,0xa9}, {0xdf,0xff,0xfd},
    // The names "r" and "g" of ERA are not its "Red" and "Green".
    {0xf2,0x22,0x3e}, {0xff,0xe7,0x94}, {0x93,0x70,0xd8}, {0x80,0x00,0x00},
    {0x7f,0xff,0x00}, {0x80,0x00,0x80}, {0x90,0xee,0x90}
};

static u8 s_ownColors[OWN_COLORS][3];
static i32 s_ownColorCount;

// Whether an open mark is one of them. It counts up from OWN_COLOR with its digits,
// 1, 1d, 1dd ... 1ddddd, and has all of them from 100000 on.
static bool isOwnColor(i32 mark) { return mark >= OWN_COLOR + OWN_COLORS - 1; }

static bool isTextColor(char c)
{
    return (c >= TEXT_COLOR && c <= TEXT_COLOR_END) || (c >= MORE_COLOR && c <= RARE_COLOR) ||
           (c == WIDGET_INK && ResourceManager::ModsOpen());
}

// A picture in a line stands there as blank space of its width, so that all the
// measuring of lines works as before. First comes its number in the table of
// pictures in binary, then blanks of eight pixels and of one. The start mark
// adds any extra space needed by the font that draws this line.
//
//     start 1 0 1  8 8 1 1 1     picture 5, 19 pixels wide
//     ^ drawn here  <------>
enum { PICTURE = 0x04, PICTURE_PIXEL, PICTURE_BLANK, PICTURE_ZERO, PICTURE_ONE, BLANK_WIDTH = 8 };

// A block takes enough whole lines to hold the cropped frame. An inline
// picture takes one line even when it extends above or below the text.
enum { PICTURE_TOP = 1, PICTURE_BOTTOM = 2, PICTURE_MIRRORED = 4, PICTURE_LINES = 8 };

struct TextPicture {
    std::string name;
    i32 group;
    i32 frame;
    i32 style;
    CSprite* sprite;
    const ModPicture* replacement;
    i32 left, top, width, height, fullWidth;

    // Graph.GetDefFrameCroppingRect (era.dll 0x46D00C) consults the
    // replacement image first. The gold in SMALRES.DEF spans 16x17 in
    // the DEF and 20x16 in the Game Enhancement Mod's PNG.
    void measure(const ModPicture* png)
    {
        replacement = png;
        if (!png) {
            left = sprite->GetCroppedX(group, frame);
            top = sprite->GetCroppedY(group, frame);
            width = sprite->GetCroppedWidth(group, frame);
            height = sprite->GetCroppedHeight(group, frame);
            fullWidth = sprite->GetWidth();
            return;
        }
        fullWidth = left = png->width;
        top = png->height;
        i32 right = 0, bottom = 0;
        for (i32 y = 0; y < png->height; ++y) {
            for (i32 x = 0; x < png->width; ++x) {
                if (!png->pixels[4 * (y * png->width + x) + 3])
                    continue;
                if (x < left)
                    left = x;
                if (y < top)
                    top = y;
                if (x >= right)
                    right = x + 1;
                bottom = y + 1;
            }
        }
        width = right ? right - left : 0;
        height = bottom ? bottom - top : 0;
    }

    // ERA reserves whole nonbreaking spaces and centers the cropped frame in
    // them (era.dll 0x4A2412). A 16-pixel gold pile takes 18 in medfont.fnt,
    // 20 in bigfont.fnt. PictureText runs before the font is known.
    i32 padding(const font& letters) const
    {
        const i32 space = letters.GetCharacterWidth(NONBREAKING_SPACE);
        if (space <= 1)
            return 0;
        return (space - width % space) % space;
    }

    // Rainbow in era.dll rounds the crop height up to a line count at
    // 0x4A2524 and aligns within that whole block at 0x4A2546..0x4A25D0.
    i32 lines(const font& letters) const
    {
        const i32 line = letters.fs.height;
        return (style & PICTURE_LINES) && line ? (height + line - 1) / line : 1;
    }
};
static std::vector<TextPicture> s_textPictures;

// Numbers from here on are letters: WoG's fonts keep the marks of experience
// at 0x14 to 0x1c, where the colors are.
enum { LETTERS = 0x4000 };

static std::string numberText(u32 at)
{
    std::string text(1, char(PICTURE));
    u32 bit = 1;
    while (bit * 2 <= at)
        bit *= 2;
    for (; bit; bit /= 2)
        text += char(at & bit ? PICTURE_ONE : PICTURE_ZERO);
    return text;
}

static void appendBlanks(std::string& text, i32 width)
{
    text.append(width / BLANK_WIDTH, char(PICTURE_BLANK));
    text.append(width % BLANK_WIDTH, char(PICTURE_PIXEL));
}

static u32 readNumber(const u8* code, i32 count)
{
    u32 at = 0;
    for (; count > 0 && (*code == PICTURE_ZERO || *code == PICTURE_ONE); ++code, --count)
        at = at * 2 + (*code == PICTURE_ONE);
    return at;
}

static i32 textAdvance(const font& letters, const char* text)
{
    if (*text != PICTURE)
        return letters.GetCharacterWidth(*text);
    const u32 at = readNumber(reinterpret_cast<const u8*>(text + 1), 8 * sizeof(u32));
    return at < s_textPictures.size() ? s_textPictures[at].padding(letters) : 0;
}

static void appendDigits(std::string& text, i32 number, i32 count)
{
    while (count-- > 0)
        text += static_cast<char>(number >> count & 1 ? PICTURE_ONE : PICTURE_ZERO);
}

std::string font::AlignmentText(EJustify side)
{
    std::string text(1, static_cast<char>(RARE_COLOR));
    appendDigits(text, NO_COLOR, COLOR_DIGITS);
    appendDigits(text, side == CENTER_JUSTIFIED ? MIDDLE_SIDE : side == RIGHT_JUSTIFIED ? RIGHT_SIDE : LEFT_SIDE, SIDE_DIGITS);
    return text;
}

std::string font::ColorText(u32 rgb)
{
    const u8 color[3] = { static_cast<u8>(rgb >> 16),
                                     static_cast<u8>(rgb >> 8), static_cast<u8>(rgb) };
    i32 at = 0;
    while (at < s_ownColorCount && memcmp(s_ownColors[at], color, sizeof(color)))
        ++at;
    if (at == OWN_COLORS)
        return "";
    if (at == s_ownColorCount) {
        memcpy(s_ownColors[at], color, sizeof(color));
        ++s_ownColorCount;
    }
    std::string text(1, static_cast<char>(RARE_COLOR));
    appendDigits(text, OWN_SIGN, OWN_DIGITS);
    appendDigits(text, at, OWN_DIGITS);
    return text;
}

std::string font::LetterText(u8 letter) const
{
    if (!fs.abc[letter].abcB)
        return "";
    std::string text = numberText(LETTERS + letter);
    appendBlanks(text, fs.abc[letter].abcB);
    return text;
}

std::string font::PictureText(const char* name, i32 group, i32 frame, const char* attributes)
{
    if (group < 0 || frame < 0)
        return "";
    i32 style = 0;
    if (strstr(attributes, "top"))
        style |= PICTURE_TOP;
    if (strstr(attributes, "bottom"))
        style |= PICTURE_BOTTOM;
    if (strstr(attributes, "mirror"))
        style |= PICTURE_MIRRORED;
    if (strstr(attributes, "block"))
        style |= PICTURE_LINES;
    const ModPicture* png = ResourceManager::GetModPicture(name, group, frame);
    u32 at = 0;
    while (at < s_textPictures.size() && !(s_textPictures[at].name == name
               && s_textPictures[at].group == group && s_textPictures[at].frame == frame
               && s_textPictures[at].style == style && s_textPictures[at].replacement == png))
        ++at;
    if (at == s_textPictures.size()) {
        if (!ResourceManager::PointToSpriteResource(name))
            return "";
        CSprite* sprite = ResourceManager::GetSprite(name);
        if (!sprite)
            return "";
        if (!sprite->HasFrame(group, frame)) {
            ResourceManager::Dispose(sprite);
            return "";
        }
        TextPicture picture;
        picture.name = name;
        picture.group = group;
        picture.frame = frame;
        picture.style = style;
        picture.sprite = sprite;
        picture.measure(png);
        s_textPictures.push_back(picture);
    }
    const TextPicture& picture = s_textPictures[at];
    if (!picture.width || !picture.height)
        return "";
    std::string text = numberText(at);
    appendBlanks(text, picture.width);
    if (style & PICTURE_LINES) {
        font* letters = ResourceManager::GetFont("medfont.fnt");
        if (letters) {
            text.append(picture.lines(*letters) - 1, '\n');
            ResourceManager::Dispose(letters);
        }
    }
    return text;
}

// Without a vertical alignment the picture is centered in its lines.
static i32 drawTextPicture(const font& letters, u32 at, Bitmap16Bit* bitmap, i32 x, i32 y)
{
    if (at >= s_textPictures.size())
        return 0;
    const TextPicture& picture = s_textPictures[at];
    const i32 extra = picture.padding(letters);
    const i32 height = picture.lines(letters) * letters.fs.height;
    const i32 h = picture.height;
    const bool mirrored = (picture.style & PICTURE_MIRRORED) != 0;
    const i32 top = y + (picture.style & PICTURE_TOP ? 0 :
                         picture.style & PICTURE_BOTTOM ? height - h : (height - h) / 2);
    const i32 skip = top < 0 ? -top : 0;
    // The place inside a mirrored frame counts from its other side.
    const i32 left = mirrored ? picture.fullWidth - picture.left - picture.width : picture.left;
    picture.sprite->Draw(picture.group, picture.frame, left, picture.top + skip, picture.width, h - skip,
                         bitmap, x + extra / 2, top + skip, mirrored, true);
    return extra;
}

static bool s_oldClosingBracket;

bool font::SetOldClosingBracketOpt(bool enabled)
{
    const bool previous = s_oldClosingBracket;
    s_oldClosingBracket = enabled;
    return previous;
}

// Follow braces and colors. The last open one decides how a letter looks.
// Each brace or tag opens one color and alignment pair. A rare color
// is 0x81 at first and moves up with each digit, to 0x88 for the first of them.
static bool followMarkup(std::string& open, char c)
{
    const i32 last = open.empty() ? NO_MARK : static_cast<u8>(open[open.size() - 1]);
    const bool digit = c == PICTURE_ZERO || c == PICTURE_ONE;
    if (digit && last > RARE_MARK && last < FIRST_RARE) {
        open[open.size() - 1] = static_cast<char>(RARE_MARK | (last & COLOR_MASK) * 2 | (c == PICTURE_ONE));
    } else if (digit && last == ALIGNMENT) {
        open[open.size() - 1] = static_cast<char>(ALIGNMENT_DIGIT + (c == PICTURE_ONE ? 1 : 0));
    } else if (digit && (last & ~1) == ALIGNMENT_DIGIT) {
        open[open.size() - 1] = static_cast<char>(ALIGNED + (last & 1) * 2 + (c == PICTURE_ONE ? 1 : 0));
    } else if (digit && last >= OWN_COLOR && !isOwnColor(last)) {
        open[open.size() - 1] = static_cast<char>(OWN_COLOR - 1 + (last - OWN_COLOR + 1) * 2 + (c == PICTURE_ONE));
    } else if (c == RARE_COLOR) {
        open += '\x81';
    } else if (c == '{' || (isTextColor(c) && c != TEXT_COLOR_END)) {
        open += c;
    } else if (c == '}' || c == TEXT_COLOR_END) {
        // Rainbow (0x4A26BD, 0x4A1E8C) restores the preceding pair.
        // Text.OldClosingBracketOpt clears the stack for a plain } only.
        const bool era = ResourceManager::ModsOpen();
        if (c == '}' && era && s_oldClosingBracket)
            open.resize(0);
        else if (!open.empty()) {
            u32 depth = open.size() - 1;
            // Complete treats adjacent highlights as one.
            if (c == '}' && !era && last == '{')
                while (depth && open[depth - 1] == '{')
                    --depth;
            open.resize(depth);
        }
    } else {
        return false;
    }
    return true;
}

// What a line leaves open for the next one. The game ends its highlight with
// the line, so without a color nothing stays open. ERA goes on with it.
static void followLine(std::string& open, const char* text, i32 count)
{
    for (; count > 0 && *text; --count, ++text)
        followMarkup(open, *text);
    if (ResourceManager::ModsOpen())
        return;
    for (u32 i = 0; i < open.size(); ++i)
        if (open[i] != '{')
            return;
    open.resize(0);
}

// The mark that colors a letter: the last open one that is no alignment, else 0.
// The game highlights with the color after that of the text. ERA always takes its "g".
static i32 openInk(const std::string& open)
{
    for (i32 i = i32(open.size()) - 1; i >= 0; --i) {
        const i32 mark = static_cast<u8>(open[i]);
        // Rainbow.Hook_GetCharColor keeps the widget color for 00000000,
        // even inside another color. Opaque black is 000000ff instead.
        if (mark == WIDGET_INK)
            return NO_MARK;
        if (mark < ALIGNMENT || isOwnColor(mark))
            return mark == '{' && ResourceManager::ModsOpen() ? ERA_HIGHLIGHT : mark;
    }
    return NO_MARK;
}

// The color of the letters behind an open color or ERA's highlight.
static u16 inkPixel(i32 ink)
{
    const u8* rgb;
    if (isOwnColor(ink))
        rgb = s_ownColors[ink - OWN_COLOR - OWN_COLORS + 1];
    else if (ink >= FIRST_RARE)
        rgb = s_textColors[ink + TEXT_COLOR_END - TEXT_COLOR + MORE_COLORS - FIRST_RARE];
    else
        rgb = s_textColors[ink + (ink < TEXT_COLOR ? TEXT_COLOR_END - TEXT_COLOR - 1 : -TEXT_COLOR)];
    return TPalette16::Pixel(rgb[0] - !!rgb[0], rgb[1] - !!rgb[1], rgb[2] - !!rgb[2]);
}

// Align a tagged line at the bearing of its first visible letter.
static u32 lineAlignment(std::string open, const char*& text, i32 count, u32 justification)
{
    static const u32 places[4] =
        { font::LEFT_JUSTIFIED, font::CENTER_JUSTIFIED, font::RIGHT_JUSTIFIED, font::LEFT_JUSTIFIED };
    const char* first = text;
    while (count-- > 0 && followMarkup(open, *first))
        ++first;
    // Implicit widget ink, highlights and named colors all precede
    // the initial bearing, e.g. the red W in the Advanced Classes greeting.
    if (first != text && ResourceManager::ModsOpen())
        text = first;
    for (i32 i = i32(open.size()) - 1; i >= 0; --i) {
        const i32 mark = static_cast<u8>(open[i]);
        if (mark >= ALIGNED && mark < OWN_COLOR) {
            text = first;
            return places[mark - ALIGNED];
        }
    }
    return justification;
}

static void appendMark(std::string& text, i32 mark)
{
    if (mark < RARE_MARK) {
        text += static_cast<char>(mark);
        return;
    }
    text += static_cast<char>(RARE_COLOR);
    if (isOwnColor(mark)) {
        appendDigits(text, OWN_SIGN, OWN_DIGITS);
        appendDigits(text, mark - OWN_COLOR - OWN_COLORS + 1, OWN_DIGITS);
        return;
    }
    appendDigits(text, mark < ALIGNMENT ? mark & COLOR_MASK : NO_COLOR, COLOR_DIGITS);
    if (mark >= ALIGNMENT)
        appendDigits(text, mark - ALIGNED, SIDE_DIGITS);
}

// The bytes that open the same marks again.
static std::string markBytes(const std::string& open)
{
    std::string text;
    for (u32 i = 0; i < open.size(); ++i) {
        const i32 mark = static_cast<u8>(open[i]);
        appendMark(text, mark == '{' && ResourceManager::ModsOpen() ? ERA_HIGHLIGHT : mark);
    }
    return text;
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

// The left bearing shifts the ink relative to the pen. For example,
// MEDFONT.FNT stores 'j' with bearings -1 and +1 and width 5.
//
//      x    -1  0  1  2  3  4  5
//     row    #  #  #  #  .     |
//               ^              ^
//              pen          next pen
// ERA draws letters with the opacity 255 of 256, so each part of a color loses its lowest step.
static u16 mixedColor(u16 color)
{
    if (!ResourceManager::ModsOpen())
        return color;
    for (i32 i = 0; i < 3; ++i) {
        const u32 mask = TPalette16::Pixel(i == 0 ? 255 : 0, i == 1 ? 255 : 0, i == 2 ? 255 : 0);
        if (color & mask)
            color = static_cast<u16>(color - (mask & ~mask + 1));
    }
    return color;
}

void font::DrawCharacter(i32 c, Bitmap16Bit* bmp, i32 x, i32 y, i32 color) const
{
    DrawGlyph(c, bmp, x, y, mixedColor(Palette.Palette[color]));
}

void font::DrawGlyph(i32 c, Bitmap16Bit* bmp, i32 x, i32 y, u16 ink) const
{
    assert(c >= 0 && c < GLYPH_COUNT);
    if (c < 0)
        return;
    if (c >= GLYPH_COUNT)
        return;
    i32 width = fs.abc[c].abcB;
    i32 height = fs.height;
    enum { SHADOW_INK = 32 };
    const u16 shadow = mixedColor(Palette.Palette[SHADOW_INK]);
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
                    *out = ink;
                else
                    *out = shadow;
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

// Braces switch highlighting on and off without drawing a glyph.
// The cursor position counts the braces along with the visible text.
void font::DrawStringExecute(const u8* text, i32 count,
                             Bitmap16Bit* bitmap, i32 x, i32 y,
                             font::TColor color_scheme, i32 clipX, i32 clipY,
                             i32 clipWidth, i32 clipHeight, i32 cursorPos,
                             std::string open)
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
        if (*text < ' ')
            followMarkup(open, *text);
        if (*text == PICTURE)
            x += drawTextPicture(*this, readNumber(text + 1, count - 1), bitmap, x, y);
        x += GetCharacterWidth(*text);
        text++;
        count--;
    }

    const i32 color = GetColor(color_scheme, false);

    if (count == 0 && cursorPos != -1) {
        DrawCursor(bitmap, x, y, color, clipX, clipY,
                   clipWidth, clipHeight, false);
        return;
    }

    i32 ink = openInk(open);
    bool highlighted = ink == '{';
    i32 currPos = 0;
    while (count > 0) {
        u8 c = *text;
        if (followMarkup(open, c)) {
            ink = openInk(open);
            highlighted = ink == '{';
        } else if (c >= PICTURE && c <= PICTURE_ONE) {
            if (c == PICTURE) {
                const u32 at = readNumber(text + 1, count - 1);
                if (at >= LETTERS && at < LETTERS + GLYPH_COUNT) {
                    if (ink && !highlighted)
                        DrawGlyph(at - LETTERS, bitmap, x, y, inkPixel(ink));
                    else
                        DrawCharacter(at - LETTERS, bitmap, x, y, color + highlighted);
                } else
                    x += drawTextPicture(*this, at, bitmap, x, y);
            }
            x += GetCharacterWidth(c);
        } else if (ink && !highlighted) {
            if (x + GetCharacterWidth(c) > clipX + clipWidth)
                break;
            DrawGlyph(c, bitmap, x, y, inkPixel(ink));
            if (cursorPos == currPos)
                DrawCursor(bitmap, x, y, color, clipX, clipY,
                           clipWidth, clipHeight, false);
            x += GetCharacterWidth(c);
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
                      i32 x, i32 y, TColor color)
{
    DrawStringExecute(reinterpret_cast<const u8*>(text), strlen(text),
                      bitmap, x, y, color,
                      0, 0, bitmap->GetWidth(), bitmap->GetHeight(), -1, "");
}

// Retail bug: The leading abcA and backtracked abcC tests use an unsigned
// byte, but their adjustments use signed char. A high byte with a negative
// bearing, such as 0xee in MEDFONT.FNT, reads before the table.
static i32 bearingGlyphIndex(char glyph)
{
#if HOMM3_FIX_BUGS
    return static_cast<u8>(glyph);
#else
    return glyph;
#endif
}

// Align the block vertically, then fit and align each line. Braces
// affect the color but take no space in the line measurement.
void font::DrawBoundedString(const char* str, Bitmap16Bit* bitmap, i32 x,
                             i32 y, i32 boxWidth, i32 boxHeight,
                             font::TColor color_scheme, u32 justification,
                             i32 cursorPos)
{
    if (!str)
        return;
    i32 limit = strlen(str);
    i32 currY = 0;
    i32 pos = 0;
    if (limit == 0) {
        if (cursorPos != -1) {
            DrawCursor(bitmap, x, y, GetColor(color_scheme, false),
                       x, y, boxWidth, boxHeight, false);
        }
        return;
    }

    if (justification & VERT_CENTER_JUSTIFIED) {
        i32 total;

        justification &= ~VERT_CENTER_JUSTIFIED;
        total = LineLength(str, boxWidth) * fs.height;
        if (total < boxHeight)
            currY = (boxHeight - total) / 2;
        else if (boxHeight < fs.height * 2)
            currY = (boxHeight - fs.height) / 2;
    }
    if (justification & BOTTOM_JUSTIFIED) {
        i32 total;

        justification &= ~BOTTOM_JUSTIFIED;
        total = LineLength(str, boxWidth) * fs.height;
        if (total < boxHeight)
            currY = boxHeight - total;
    }
    while (pos < limit && str[pos] != 0
           && (currY + fs.height <= boxHeight || currY == 0)) {
        i32 width = 0;
        i32 lineStart = pos;
        while (str[pos] == '{' || str[pos] == '}')
            ++pos;
        if (str[pos] != 0
            && fs.abc[static_cast<u8>(str[pos])].abcA < 0)
            width -= fs.abc[bearingGlyphIndex(str[pos])].abcA;
        while (str[pos] != 0 && str[pos] != '\n' && width <= boxWidth) {
            if (str[pos] != '{' && str[pos] != '}')
                width += textAdvance(*this, str + pos);
            ++pos;
        }
        // Retail bug: A leading newline puts k before the start of str.
        i32 k = pos - 1;
        while ((str[k] == '{' || str[k] == '}') && k > lineStart)
            --k;
        if (pos > 0 && fs.abc[static_cast<u8>(str[k])].abcC < 0)
            width -= fs.abc[static_cast<u8>(str[k])].abcC;
        if (width > boxWidth) {
            i32 iOrigPixelWidth = width;
            i32 okWidthIndex = 0;
            if (fs.abc[static_cast<u8>(str[k])].abcC < 0)
                width += fs.abc[bearingGlyphIndex(str[k])].abcC;
            pos = k;
            while (str[pos] != ' ' && pos >= lineStart) {
                if (str[pos] != '{' && str[pos] != '}') {
                    width -= textAdvance(*this, str + pos);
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
        std::string open;
        followLine(open, str, lineStart);
        i32 currX = 0;
        const char* first = str + lineStart;
        switch (lineAlignment(open, first, pos - lineStart, justification)) {
        case CENTER_JUSTIFIED:
            currX = (boxWidth - width) / 2;
            break;
        case RIGHT_JUSTIFIED:
            currX = boxWidth - width;
            break;
        }
        // DrawStringExecute adjusts a negative bearing when the letter
        // starts the string. Do the same if markup precedes it, after
        // alignment. The W in the centered {WoG Options} has bearing -1.
        if (first != str + lineStart && first < str + pos) {
            const i32 bearing = fs.abc[static_cast<u8>(*first)].abcA;
            if (bearing < 0)
                currX -= bearing;
        }
        DrawStringExecute(reinterpret_cast<const u8*>(str + lineStart),
                          pos - lineStart, bitmap, currX + x,
                          currY + y, color_scheme, x, y, boxWidth, boxHeight,
                          cursorPos, open);
        currY += fs.height;
        // Retail bug: this skips the space or newline that ended the line. A
        // word cut because it is wider than the box loses a letter instead.
        ++pos;
    }
}

i32 font::GetCharacterWidth(u8 currChar) const
{
    if (isTextColor(currChar))
        return 0;
    if (currChar >= PICTURE && currChar <= PICTURE_ONE)
        return currChar == PICTURE_PIXEL ? 1 : currChar == PICTURE_BLANK ? BLANK_WIDTH : 0;
    const TFontSpec::myABC* record = &fs.abc[currChar];
    return record->abcA + record->abcB + record->abcC;
}

i32 font::get_string_width(const char* arg) const
{
    const char* p = arg;
    i32 width = 0;
    while (*p)
        width += textAdvance(*this, p++);
    return width;
}

// Count wrapped lines. Back up to a space or split an overlong word.
//
// Retail bug: The backward scan reads str[pos] before checking the
// start of the line, as in LongestWrappedLineWidth.
i32 font::LineLength(const char* str, i32 boxWidth) const
{
    i32 limit = strlen(str);
    i32 count = 0;
    i32 pos = 0;
    while (pos < limit && str[pos] != 0) {
        i32 width = 0;
        i32 lineStart = pos;
        while (str[pos] != 0 && str[pos] != '\n' && width <= boxWidth) {
            if (str[pos] != '{' && str[pos] != '}')
                width += textAdvance(*this, str + pos);
            pos++;
        }
        if (width > boxWidth) {
            i32 candidate = 0;
            pos--;
            while (str[pos] != ' ' && pos >= lineStart) {
                if (str[pos] != '{' && str[pos] != '}') {
                    width -= textAdvance(*this, str + pos);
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
i32 font::LineWidth(const char* text) const
{
    i32 len = strlen(text);
    i32 idx = 0;
    i32 width = 0;
    const char* str = text;
    while (idx < len && str[idx] != 0) {
        while (str[idx] != 0 && str[idx] != '\n') {
            if (str[idx] != '{' && str[idx] != '}')
                width += textAdvance(*this, str + idx);
            idx++;
        }
#if HOMM3_FIX_BUGS
        if (str[idx] == '\n')
            idx++;
#endif
    }
    return width;
}

i32 font::LongestLineWidth(const char* str) const
{
    i32 len = strlen(str);
    i32 pos = 0;
    i32 best = 0;
    while (pos < len && str[pos] != 0) {
        i32 lineWidth = 0;
        while (str[pos] != 0 && str[pos] != '\n') {
            if (str[pos] != '{' && str[pos] != '}')
                lineWidth += textAdvance(*this, str + pos);
            pos++;
        }
        if (lineWidth > best)
            best = lineWidth;
        pos++;
    }
    return best;
}

i32 font::longest_word_length(const char* str) const
{
    i32 best = 0;
    while (*str != 0) {
        i32 wordWidth = 0;
        while (*str == ' ' || *str == '\n')
            str++;
        while (*str != 0 && *str != ' ' && *str != '\n') {
            if (*str != '{' && *str != '}')
                wordWidth += textAdvance(*this, str);
            str++;
        }
        if (wordWidth > best)
            best = wordWidth;
    }
    return best;
}

i32 font::LongestWrappedLineWidth(const char* str, i32 boxWidth) const
{
    i32 limit = strlen(str);
    i32 pos = 0;
    i32 maxWidth = 0;
    while (pos < limit && str[pos] != 0) {
        i32 width = 0;
        i32 lineStart = pos;
        while (str[pos] != 0 && str[pos] != '\n' && width <= boxWidth) {
            if (str[pos] != '{' && str[pos] != '}')
                width += textAdvance(*this, str + pos);
            pos++;
        }
        if (width > boxWidth) {
            i32 candidate = 0;
            pos--;
            while (str[pos] != ' ' && pos >= lineStart) {
                if (str[pos] != '{' && str[pos] != '}') {
                    width -= textAdvance(*this, str + pos);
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

// The game counts the braces of a highlighted word when it breaks a line, though it draws nothing
// for them. ERA takes them out first (0x4A3358 in era.dll).
static i32 wrappedWidth(const font& letters, const char* text)
{
    return (*text == '{' || *text == '}') && ResourceManager::ModsOpen() ? 0 : textAdvance(letters, text);
}

// Rainbow.TParsedTextLine.ToTaggedText writes a color around the ordinary
// words too. The block ends at its last letter (0x4A30B9). Spaces before
// another color or an inline picture belong outside both blocks.
static std::string taggedLine(const std::string& line, std::string& open)
{
    std::string text = markBytes(open);
    u32 lastWord = 0;
    for (u32 i = 0; i < line.size(); ++i) {
        const char c = line[i];
        const u32 depth = open.size();
        if (followMarkup(open, c) || (c >= PICTURE && c <= PICTURE_ONE)) {
            if (lastWord)
                text.insert(lastWord, 1, static_cast<char>(TEXT_COLOR_END));
            lastWord = 0;
        } else if (open.empty() && c != ' ') {
            if (!lastWord)
                text += static_cast<char>(WIDGET_INK);
            lastWord = text.size() + 1;
        }
        // Rainbow expands the game's braces to its opaque highlight,
        // {~ffe794ff}...{~}. Match the number of attributes actually closed.
        if (c == '{')
            appendMark(text, ERA_HIGHLIGHT);
        else if (c == '}')
            text.append(depth - open.size(), static_cast<char>(TEXT_COLOR_END));
        else
            text += c;
    }
    // When the same block continues on the next line, its last
    // letters are still ahead. The closing tag follows any spaces.
    if (lastWord)
        text += static_cast<char>(TEXT_COLOR_END);
    for (u32 j = open.size(); j && open[j-1] == '{'; --j)
        text += static_cast<char>(TEXT_COLOR_END);
    return text;
}

// Hold spaces until the following word fits. A newline forces a break.
// A word wider than the box is split across lines, one character at a time.
void font::wrap_text(const char* str, i32 boxWidth,
                     std::vector<std::string>& result)
{
    std::string line;
    const char* p;
    const char* wordEnd;
    i32 wordWidth;
    i32 lineWidth = 0;
    i32 charWidth;
    i32 spaceCount;
    i32 spaceWidth;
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
        // Rainbow counts ink through the last non-space character in a
        // span (0x4A30B9). A separator fits only if another word follows.
        if (!*p && ResourceManager::ModsOpen())
            break;
        wordWidth = 0;
        wordEnd = p;
        while (*wordEnd != 0 && *wordEnd != ' ' && *wordEnd != '\n') {
            wordWidth += wrappedWidth(*this, wordEnd);
            wordEnd++;
        }
        if (spaceWidth + wordWidth + lineWidth > boxWidth) {
            if (lineWidth > 0) {
                // Rainbow (0x4A2AE7..0x4A2B5D) remembers the last
                // transition between words and spaces. If the next
                // word starts to fit, the spaces stay on this line.
                if (ResourceManager::ModsOpen() && spaceCount) {
                    const i32 room = boxWidth - lineWidth;
                    if (spaceWidth > room) {
                        if (room > 0)
                            line.append(room / charWidth, ' ');
                    } else {
                        i32 first = 0;
                        for (const char* c = p; c < wordEnd && !first; ++c)
                            first = wrappedWidth(*this, c);
                        if (spaceWidth + first <= room)
                            line.append(spaceCount, ' ');
                    }
                }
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
                    charWidth = wrappedWidth(*this, p);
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

    // Each line is drawn on its own, so it starts with the colors still open.
    std::string open;
    for (u32 i = 0; i < result.size(); ++i) {
        if (ResourceManager::ModsOpen()) {
            result[i] = taggedLine(result[i], open);
            continue;
        }
        std::string next = open;
        followLine(next, result[i].c_str(), result[i].size());
        result[i] = markBytes(open) + result[i];
        open = next;
    }
}

// result.clear() erases the entire range of strings.

#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "platform.h"

#include "font.h"

#include "Platform/Report.h"
#include "bitmap16.h"
#include "csprite.h"
#include "expansion.h"
#include "modpicture.h"
#include "palette.h"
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

typedef font::TMarks TMarks;

// Color tags in installed ERA text become single nonprinting bytes.
//
//     {~Red}no {~Blue}sea{~} here{~}
//     ^ 0x0e   ^ 0x1e    ^ 0x1f  ^ 0x1f
// A wrapped line marks even the ordinary ink of the widget (00000000) with 0x0b.
// The seventeen bytes before the end code came first. Two more colors are the
// bytes 0x01 and 0x02. The rest is 0x03 and three binary digits (see PICTURE).
// The digits 1 1 1 are no color: two more tell where the lines stand that begin
// before the end code, 0 0 left, 0 1 in the middle and 1 0 right. After 1 1 come six
// digits, the place in the table of the colors that a text names by their red, green and blue.
// Five of the seventeen bytes, 0x11 to 0x15, name a code page instead (charset.h).
// Their colors have places in that table too.
// Without the mods these bytes are letters of the font, as in the original.
enum { WIDGET_INK = 0x0b, TEXT_COLOR = 0x0e, TEXT_COLOR_END = 0x1f, MORE_COLORS = 2, RARE_COLOR = 0x03, RARE_COLORS = 7 };
enum { ERA_HIGHLIGHT = 0x89, ALIGNMENT = 0x8f, ALIGNMENT_DIGIT = 0x92, ALIGNED = 0x94,
       OWN_COLOR = 0x97, OWN_COLORS = 64 };
enum { MORE_COLOR = 0x01, RARE_MARK = 0x80, FIRST_RARE = 0x88, NONBREAKING_SPACE = 0xa0,
       // What the digits behind 0x03 say. OWN_SIGN is 1 1 1 and then 1 1.
       COLOR_DIGITS = 3, COLOR_MASK = 7, NO_COLOR = 7, SIDE_DIGITS = 2, OWN_SIGN = 0x1f, OWN_DIGITS = 6,
       LEFT_SIDE = 0, MIDDLE_SIDE, RIGHT_SIDE };
enum { BYTE_COLORS = TEXT_COLOR_END - TEXT_COLOR, NAMED_COLORS = BYTE_COLORS + MORE_COLORS + RARE_COLORS,
       FIRST_CODE_PAGE = 0x11, LAST_CODE_PAGE = 0x15 };

static const u8 s_textColors[NAMED_COLORS][3] = {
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

// The first ones are those whose bytes name code pages.
static u8 s_ownColors[OWN_COLORS][3] = {
    {0x1e,0x90,0xff}, {0xff,0xa5,0x00}, {0xff,0xff,0xff}, {0x00,0xff,0xff}, {0x00,0xff,0x00}
};
static i32 s_ownColorCount = LAST_CODE_PAGE - FIRST_CODE_PAGE + 1;

// Whether an open mark is one of them. It counts up from OWN_COLOR with its digits,
// 1, 1d, 1dd ... 1dddddd, and has all of them from 1000000 on.
static bool isOwnColor(i32 mark) { return mark >= OWN_COLOR + OWN_COLORS - 1; }

static bool isTextColor(i32 c)
{
    return ((c >= TEXT_COLOR && c <= TEXT_COLOR_END) || (c >= MORE_COLOR && c <= RARE_COLOR) || c == WIDGET_INK)
        && ResourceManager::ModsOpen();
}

// A picture in a line stands there as blank space of its width, so that all the
// measuring of lines works as before. First comes its number in the table of
// pictures in binary, then blanks of eight pixels and of one. The start mark
// adds any extra space needed by the font that draws this line.
//
//     start 1 0 1  8 8 1 1 1     picture 5, 19 pixels wide
//     ^ drawn here  <------>
enum { PICTURE = 0x04, PICTURE_PIXEL, PICTURE_BLANK, PICTURE_ZERO, PICTURE_ONE, BLANK_WIDTH = 8 };
static bool isPictureMark(i32 c) { return c >= PICTURE && c <= PICTURE_ONE && ResourceManager::ModsOpen(); }
static bool isPictureStart(i32 c) { return c == PICTURE && ResourceManager::ModsOpen(); }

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

// The extra space of the picture whose number starts at the text.
static i32 picturePadding(const font& letters, const char* text, i32 count)
{
    const u32 at = readNumber(static_cast<const u8*>(static_cast<const void*>(text)), count);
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
    appendDigits(text, OWN_SIGN, COLOR_DIGITS + SIDE_DIGITS);
    appendDigits(text, at, OWN_DIGITS);
    return text;
}

std::string font::NamedColorText(i32 color)
{
    const i32 code = TEXT_COLOR + color;
    if (code >= FIRST_CODE_PAGE && code <= LAST_CODE_PAGE)
        return ColorText(s_textColors[color][0] << 16 | s_textColors[color][1] << 8 | s_textColors[color][2]);
    if (color < BYTE_COLORS)
        return std::string(1, static_cast<char>(code));
    if (color < BYTE_COLORS + MORE_COLORS)
        return std::string(1, static_cast<char>(MORE_COLOR + color - BYTE_COLORS));
    std::string text(1, static_cast<char>(RARE_COLOR));
    appendDigits(text, color - BYTE_COLORS - MORE_COLORS, COLOR_DIGITS);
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
static void drawTextPicture(const font& letters, u32 at, Bitmap16Bit* bitmap, i32 x, i32 y)
{
    if (at >= s_textPictures.size())
        return;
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
static bool followMarkup(TMarks& open, i32 c)
{
    const i32 last = open.empty() ? 0 : open.back();
    const bool digit = c == PICTURE_ZERO || c == PICTURE_ONE;
    const i32 one = c == PICTURE_ONE ? 1 : 0;
    if (digit && last > RARE_MARK && last < FIRST_RARE) {
        open.back() = RARE_MARK | (last & COLOR_MASK) * 2 | one;
    } else if (digit && last == ALIGNMENT) {
        open.back() = ALIGNMENT_DIGIT + one;
    } else if (digit && (last & ~1) == ALIGNMENT_DIGIT) {
        open.back() = ALIGNED + (last & 1) * 2 + one;
    } else if (digit && last >= OWN_COLOR && !isOwnColor(last)) {
        open.back() = OWN_COLOR - 1 + (last - OWN_COLOR + 1) * 2 + one;
    } else if (c == RARE_COLOR && isTextColor(c)) {
        open.push_back(RARE_MARK + 1);
    } else if (c == '{' || (isTextColor(c) && c != TEXT_COLOR_END)) {
        open.push_back(c);
    } else if (c == '}' || c == TEXT_COLOR_END) {
        // Rainbow (0x4A26BD, 0x4A1E8C) restores the preceding pair.
        // Text.OldClosingBracketOpt clears the stack for a plain } only.
        const bool era = ResourceManager::ModsOpen();
        if (c == '}' && era && s_oldClosingBracket)
            open.clear();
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

// The byte at a place of a text, or 0 for a character of more than one byte: its
// second one may look like a brace.
static i32 singleByte(const char* text)
{
    return CharacterSet::length(text) == 1 ? static_cast<u8>(*text) : 0;
}

// What a line leaves open for the next one. The game ends its highlight with
// the line, so without a color nothing stays open. ERA goes on with it, and so
// does a double-byte language, whose lines often end inside one (keepsHighlight).
static void followLine(TMarks& open, const char* text, i32 count, bool keepsHighlight)
{
    i32 size;
    for (i32 at = 0; at < count && (size = CharacterSet::length(text + at)) > 0; at += size)
        followMarkup(open, singleByte(text + at));
    if (keepsHighlight || ResourceManager::ModsOpen())
        return;
    for (u32 i = 0; i < open.size(); ++i)
        if (open[i] != '{')
            return;
    open.clear();
}

// The mark that colors a letter: the last open one that is no alignment, else 0.
// The game highlights with the color after that of the text. ERA always takes its "g".
static i32 openInk(const TMarks& open)
{
    for (i32 i = i32(open.size()) - 1; i >= 0; --i) {
        const i32 mark = open[i];
        // Rainbow.Hook_GetCharColor keeps the widget color for 00000000,
        // even inside another color. Opaque black is 000000ff instead.
        if (mark == WIDGET_INK)
            return 0;
        const bool rareColor = mark >= FIRST_RARE && mark < ALIGNMENT;
        if (mark < RARE_MARK || rareColor || isOwnColor(mark))
            return mark == '{' && ResourceManager::ModsOpen() ? ERA_HIGHLIGHT : mark;
    }
    return 0;
}

// The color of the letters behind an open color or ERA's highlight. The 16-bit one
// loses the lowest step of each part, see mixedColor.
font::TInk font::inkOf(i32 mark)
{
    const u8* rgb;
    if (isOwnColor(mark))
        rgb = s_ownColors[mark - OWN_COLOR - OWN_COLORS + 1];
    else if (mark >= FIRST_RARE)
        rgb = s_textColors[mark - FIRST_RARE + BYTE_COLORS + MORE_COLORS];
    else
        rgb = s_textColors[mark < TEXT_COLOR ? mark - MORE_COLOR + BYTE_COLORS : mark - TEXT_COLOR];
    const TInk ink = {
        TPalette16::Pixel(rgb[0] - !!rgb[0], rgb[1] - !!rgb[1], rgb[2] - !!rgb[2]),
        kPixel32PaletteBits | MakePixel32(rgb[0], rgb[1], rgb[2])
    };
    return ink;
}

// Align a tagged line at the bearing of its first visible letter.
static u32 lineAlignment(TMarks open, const char*& text, i32 count, u32 justification)
{
    static const u32 places[4] =
        { font::LEFT_JUSTIFIED, font::CENTER_JUSTIFIED, font::RIGHT_JUSTIFIED, font::LEFT_JUSTIFIED };
    const char* first = text;
    while (count-- > 0 && followMarkup(open, singleByte(first)))
        ++first;
    // Implicit widget ink, highlights and named colors all precede
    // the initial bearing, e.g. the red W in the Advanced Classes greeting.
    if (first != text && ResourceManager::ModsOpen())
        text = first;
    for (i32 i = i32(open.size()) - 1; i >= 0; --i) {
        const i32 mark = open[i];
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
        appendDigits(text, OWN_SIGN, COLOR_DIGITS + SIDE_DIGITS);
        appendDigits(text, mark - OWN_COLOR - OWN_COLORS + 1, OWN_DIGITS);
        return;
    }
    appendDigits(text, mark < ALIGNMENT ? mark & COLOR_MASK : NO_COLOR, COLOR_DIGITS);
    if (mark >= ALIGNMENT)
        appendDigits(text, mark - ALIGNED, SIDE_DIGITS);
}

// The bytes that open the same marks again.
static std::string markBytes(const TMarks& open)
{
    std::string text;
    for (u32 i = 0; i < open.size(); ++i)
        appendMark(text, open[i] == '{' && ResourceManager::ModsOpen() ? ERA_HIGHLIGHT : open[i]);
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

// ERA draws letters with the opacity 255 of 256, so each part of a 16-bit color loses its
// lowest step. With 32 bits that step cannot be seen, and the letters keep their colors.
static u16 mixedColor(u16 color)
{
    if (!ResourceManager::ModsOpen())
        return color;
    for (i32 i = 0; i < 3; ++i) {
        const u32 mask = TPalette16::Pixel(i == 0 ? 255 : 0, i == 1 ? 255 : 0, i == 2 ? 255 : 0);
        if (color & mask)
            color = static_cast<u16>(color - (mask & (~mask + 1)));
    }
    return color;
}

// The color of the shadows in the palette of a font.
enum { SHADOW_INK = 32 };

font::TInk font::paletteInk(i32 color) const
{
    const TInk ink = { mixedColor(Palette.Palette[color]), Palette.Palette32[color] };
    return ink;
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
    DrawGlyph(c, bmp, x, y, paletteInk(color));
}

void font::DrawGlyph(i32 c, Bitmap16Bit* bmp, i32 x, i32 y, const TInk& ink) const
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
                        ink.pixel32);
        return;
    }
    const u16 shadow = mixedColor(Palette.Palette[SHADOW_INK]);
    u8* dst = static_cast<u8*>(
                             static_cast<void*>(bmp->GetMap()))
                         + y * bmp->GetPitch() + 2 * (x + fs.abc[c].abcA);
    for (i32 row = 0; row < height; row++) {
        u16* out = static_cast<u16*>(static_cast<void*>(dst));
        for (i32 col = 0; col < width; col++) {
            u8 pix = *src++;
            if (pix != 0) {
                if (pix == GLYPH_PIXEL_SOLID)
                    *out = ink.pixel;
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

namespace {

typedef font::TTextCell TTextCell;
typedef std::vector<TTextCell> TTextCells;

// Braces take no space and are not drawn.
bool isMark(const TTextCell& cell)
{
    return cell.code == '{' || cell.code == '}';
}

// The bytes of a picture, a color or an alignment, which belong to what they
// stand before.
bool isTag(const TTextCell& cell)
{
    return isTextColor(cell.code) || isPictureMark(cell.code);
}

// Whether a line that starts at the cell lineStart may end before the cell
// at pos though no space is there: next to a double-byte character. Marks
// and tags in between do not count.
bool mayBreakBefore(const TTextCells& cells, i32 lineStart, i32 pos)
{
    if (cells[pos].code == 0 || isMark(cells[pos]) || isTag(cells[pos]))
        return false;
    i32 before = pos - 1;
    while (before >= lineStart && (isMark(cells[before]) || isTag(cells[before])))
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
        else if (isPictureStart(cell.code))
            cell.width = picturePadding(*this, text + offset + 1, size - offset - 1);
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
void font::DrawWideCharacter(i32 code, Bitmap16Bit* bmp, i32 x, i32 y, const TInk& ink,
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
        DrawGlyph('?', bmp, x, y, ink);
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
                           ink.pixel32, shadow, box);
        return;
    }
    for (i32 pass = sheet->shadow ? 0 : 1; pass < 2; pass++) {
        i32 shift = pass == 0 ? 1 : 0;
        u16 pixel = pass == 0 ? mixedColor(Palette.Palette[SHADOW_INK]) : ink.pixel;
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
void font::DrawForeignCharacter(i32 code, Bitmap16Bit* bmp, i32 x, i32 y, const TInk& ink,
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
        DrawGlyph('?', bmp, x, y, ink);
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
                           ink.pixel32, GlyphShadow(get_Name()), box);
        return;
    }
    const u16 shadow = mixedColor(Palette.Palette[SHADOW_INK]);
    for (i32 row = 0; row < foreign->fs.height; row++, pixels += width) {
        if (y + row < top || y + row >= bottom)
            continue;
        u16* out = static_cast<u16*>(static_cast<void*>(
            static_cast<u8*>(static_cast<void*>(bmp->GetMap()))
            + (y + row) * bmp->GetPitch()));
        for (i32 col = 0; col < width; col++)
            if (pixels[col] && x + col >= left && x + col < right)
                out[x + col] = pixels[col] == GLYPH_PIXEL_SOLID ? ink.pixel : shadow;
    }
}

// Braces and tags change the color without drawing a glyph. "open" holds those
// that are open where the text begins, so that a line can go on inside a highlight.
// The cursor position counts the braces along with the visible text.
void font::DrawStringExecute(const u8* text, i32 count,
                             Bitmap16Bit* bitmap, i32 x, i32 y,
                             font::TColor color_scheme, i32 clipX, i32 clipY,
                             i32 clipWidth, i32 clipHeight, i32 cursorPos,
                             TMarks open)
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
        if (cell->code < ' ')
            followMarkup(open, cell->code);
        if (isPictureStart(cell->code))
            drawTextPicture(*this, readNumber(text + cell->offset + 1, end->offset - cell->offset - 1), bitmap, x, y);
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
    i32 mark = openInk(open);
    bool highlighted = mark == '{';
    for (; cell != end; ++cell) {
        const i32 c = cell->code;
        if (followMarkup(open, c)) {
            mark = openInk(open);
            highlighted = mark == '{';
            continue;
        }
        const TInk ink = mark && !highlighted ? inkOf(mark) : paletteInk(color + highlighted);
        if (isPictureMark(c)) {
            if (c == PICTURE) {
                const u32 at = readNumber(text + cell->offset + 1, end->offset - cell->offset - 1);
                if (at >= LETTERS && at < LETTERS + GLYPH_COUNT)
                    DrawGlyph(at - LETTERS, bitmap, x, y, ink);
                else
                    drawTextPicture(*this, at, bitmap, x, y);
            }
            x += cell->width;
            continue;
        }
        if (x + cell->width > clipX + clipWidth)
            break;
        if (CharacterSet::isWide(c)) {
            DrawWideCharacter(c, bitmap, x, y, ink, clipX, clipY, clipWidth, clipHeight);
        } else if (CharacterSet::isForeign(c)) {
            DrawForeignCharacter(c, bitmap, x, y, ink, clipX, clipY, clipWidth, clipHeight);
        } else {
            if (c >= 0x80 && CharacterSet::selected())
                reportUndecoded(text, cell->offset);
            DrawGlyph(c, bitmap, x, y, ink);
        }
        if (cursorPos == cell->offset - start)
            DrawCursor(bitmap, x, y, color, clipX, clipY,
                       clipWidth, clipHeight, false);
        x += cell->width;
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
                      0, 0, bitmap->GetWidth(), bitmap->GetHeight(), NO_CURSOR, TMarks());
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
        if (isPictureStart(code)) {
            rows = fs.height;
        } else if (isMark(cells[i]) || isTag(cells[i]) || code == ' ' || code == '\n') {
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
                if (i >= start + 2 && i <= end - 2 && !isMark(cells[i]) && !isTag(cells[i])) {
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
    // PictureText has counted the lines of a picture, which stay as they are.
    if (!s_smaller || !*str || cursorPos != NO_CURSOR || (ResourceManager::ModsOpen() && strchr(str, PICTURE))
            || holds(str, boxWidth, boxHeight)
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
        const char* const line = str + cells[lineStart].offset;
        const i32 lineBytes = cells[pos].offset - cells[lineStart].offset;
        TMarks open;
        // The game starts each line without a highlight. In a double-byte
        // language a line often ends inside one, and it goes on, as it does
        // everywhere in the HD edition.
        followLine(open, str, cells[lineStart].offset,
                   ResourceManager::HDCorrections() || breaksBetween(cells));
        i32 currX = 0;
        const char* first = line;
        switch (lineAlignment(open, first, lineBytes, justification)) {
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
        if (first != line && first < line + lineBytes) {
            const i32 letter = singleByte(first);
            if (letter && leftBearing(letter) < 0)
                currX -= leftBearing(letter);
        }
        DrawStringExecute(reinterpret_cast<const u8*>(line),
                          lineBytes, bitmap, currX + x,
                          currY + y, color_scheme, x, y, boxWidth,
                          fitted ? boxHeight + fs.height : boxHeight,
                          cursorPos, open);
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
    if (isTextColor(currChar))
        return 0;
    if (isPictureMark(currChar))
        return currChar == PICTURE_PIXEL ? 1 : currChar == PICTURE_BLANK ? BLANK_WIDTH : 0;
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

// Rainbow.TParsedTextLine.ToTaggedText writes a color around the ordinary
// words too. The block ends at its last letter (0x4A30B9). Spaces before
// another color or an inline picture belong outside both blocks.
static std::string taggedLine(const std::string& line, TMarks& open)
{
    std::string text = markBytes(open);
    u32 lastWord = 0;
    i32 size;
    for (u32 i = 0; i < line.size() && (size = CharacterSet::length(line.c_str() + i)) > 0; i += size) {
        const i32 c = singleByte(line.c_str() + i);
        const u32 depth = open.size();
        if (followMarkup(open, c) || isPictureMark(c)) {
            if (lastWord)
                text.insert(lastWord, 1, static_cast<char>(TEXT_COLOR_END));
            lastWord = 0;
        } else if (open.empty() && c != ' ') {
            if (!lastWord)
                text += static_cast<char>(WIDGET_INK);
            lastWord = text.size() + size;
        }
        // Rainbow expands the game's braces to its opaque highlight,
        // {~ffe794ff}...{~}. Match the number of attributes actually closed.
        if (c == '{')
            appendMark(text, ERA_HIGHLIGHT);
        else if (c == '}')
            text.append(depth - open.size(), static_cast<char>(TEXT_COLOR_END));
        else
            text.append(line, i, size);
    }
    // When the same block continues on the next line, its last
    // letters are still ahead. The closing tag follows any spaces.
    if (lastWord)
        text += static_cast<char>(TEXT_COLOR_END);
    for (u32 j = open.size(); j && open[j - 1] == '{'; --j)
        text += static_cast<char>(TEXT_COLOR_END);
    return text;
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
        // Rainbow counts ink through the last non-space character in a
        // span (0x4A30B9). A separator fits only if another word follows.
        if (cells[p].code == 0 && ResourceManager::ModsOpen())
            break;
        wordWidth = 0;
        wordEnd = p;
        while (cells[wordEnd].code != 0 && cells[wordEnd].code != ' '
                && cells[wordEnd].code != '\n' && !mayBreakBefore(cells, p, wordEnd)) {
            wordWidth += wrappedWidth(cells[wordEnd]);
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
                        for (i32 c = p; c < wordEnd && !first; ++c)
                            first = wrappedWidth(cells[c]);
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

    // Each line is drawn by itself, so it starts with what is still open.
    const bool keepsHighlight = breaksBetween(cells);
    TMarks open;
    for (u32 i = 0; i < result.size(); i++) {
        if (ResourceManager::ModsOpen()) {
            result[i] = taggedLine(result[i], open);
            continue;
        }
        TMarks next = open;
        followLine(next, result[i].c_str(), result[i].size(), keepsHighlight);
        result[i].insert(0, markBytes(open));
        open = next;
    }
}

// The game counts the braces' own widths here, unlike everywhere else. ERA takes
// them out first (0x4A3358 in era.dll).
i32 font::wrappedWidth(const TTextCell& cell) const
{
    return (CharacterSet::selected() || ResourceManager::ModsOpen()) && isMark(cell) ? 0 : cell.width;
}

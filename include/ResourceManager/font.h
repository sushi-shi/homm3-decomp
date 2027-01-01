#ifndef HOMM3_FONT_H
#define HOMM3_FONT_H

#include <string>
#include <vector>

#include "fixed_ints.h"
#include "charset.h"
#include "palette.h"
#include "resource.h"

class Bitmap16Bit;

// The font file starts with TFontSpec followed by the glyph pixels.
class font : public resource {
public:
    enum { MAXFONTPAL = 5, GLYPH_COUNT = 256 };

    // Each Offset is relative to the start of the pixel data.
    struct TFontSpec {
        // A and C are signed bearings. B is the width stored for each row.
        // Advance the pen by A + B + C, even if a bearing is negative.
        //
        //      A      B      C
        //     |.| # # # |. .|
        //     ^             ^
        //     pen           next pen
        struct myABC {
            i32 abcA;
            u32 abcB;
            i32 abcC;
        };

        u8 first;
        u8 last;
        u8 depth;
        char xspace;
        char yspace;
        // Glyph row count (DrawCharacter's outer loop bound).
        u8 height;
        // Signed vertical adjustment applied before clipping.
        char baseyoffset;
        char pad;
        u32 numpal;
        // Addresses in the program that wrote the file. Nothing reads them.
        u32 pal[MAXFONTPAL];
        myABC abc[GLYPH_COUNT];
        u32 Offset[GLYPH_COUNT];
    };
    // Zero leaves the destination alone. Any nonzero value other than
    // solid selects the shadow color.
    enum EGlyphPixel {
        GLYPH_PIXEL_SOLID = 0xff
    };
    // Combine one horizontal and one vertical alignment.
    enum EJustify {
        LEFT_JUSTIFIED = 0,
        TOP_JUSTIFIED = 0,
        CENTER_JUSTIFIED = 1,
        RIGHT_JUSTIFIED = 2,
        VERT_CENTER_JUSTIFIED = 4,
        BOTTOM_JUSTIFIED = 8
    };
    // CUSTOM_COLOR marks a palette index supplied directly by the caller.
    enum TColor {
        LowestColor = 1,
        PRIMARY = 1,
        PRIMARY_HIGHLIGHT = 2,
        PRIMARY_DIM = 3,
        WHITE = 4,
        WHITE_HIGHLIGHT = 5,
        WHITE_DIM = 6,
        HEADING = 7,
        HEADING_HIGHLIGHT = 8,
        HEADING_DIM = 9,
        WHITE_PLAYER = 10,
        WHITE_PLAYER_HIGHLIGHT = 11,
        WHITE_PLAYER_DIM = 12,
        CHAT = 13,
        HighestColor = 14,
        CHAT_HIGHLIGHT = 14,
        CHAT_DIM = 15,
        CUSTOM_COLOR = 256
    };
    // Each scheme has normal, highlighted and dimmed entries in that order.
    enum { DIM_COLOR_OFFSET = PRIMARY_DIM - PRIMARY };
    TFontSpec fs;

private:
    TPalette16 Palette;
    u8* Data;
    i32 m_dataSize;  // Glyph data in bytes, excluding the file header.

public:
    font();
    font(const char* name, const TFontSpec& fontspec, i32 dsize,
         u8* d);
    virtual ~font();
    virtual i32 get_memory_usage() const;
    void SetPalette(const TPalette16& new_palette);
    // Exchange glyphs with another font, as a language switch does. The
    // palette stays: every font takes the game's.
    void swap_content(font& other);
    void DrawCharacter(i32 c, Bitmap16Bit* bmp, i32 x, i32 y, i32 color) const;
    void DrawString(const char* text, Bitmap16Bit* bitmap, i32 x, i32 y, TColor color);
    // The cursor is hidden unless the caller supplies a UTF-8 byte offset.
    void DrawBoundedString(const char* str, Bitmap16Bit* bitmap, i32 x, i32 y,
                           i32 boxWidth, i32 boxHeight, font::TColor color_scheme,
                           u32 justification, i32 cursorPos = -1);
    i32 LineLength(const char* str, i32 boxWidth) const;
    i32 LineWidth(const char* text) const;
    i32 LongestLineWidth(const char* str) const;
    i32 LongestWrappedLineWidth(const char* str, i32 boxWidth) const;
    i32 longest_word_length(const char* str) const;
    i32 GetCharacterWidth(u8 currChar) const;
    i32 get_string_width(const char* arg) const;

    const TPalette16& GetPalette() const { return Palette; }

    void DrawCursor(Bitmap16Bit* bitmap, i32 x, i32 y, i32 color,
                    i32 clipX, i32 clipY, i32 clipWidth, i32 clipHeight,
                    bool highlighted);

    // A glyph belongs to this font, a font from another pack, or a wide
    // character sheet. No font indices or page markers enter the text.
    struct TGlyph {
        i32 index;
        const font* foreign = nullptr;
        const CharacterSet* wide = nullptr;
    };
    using TGlyphLookup = TGlyph (*)(const font& wanted, u32 character);
    static void UseGlyphs(TGlyphLookup lookup) { s_lookup = lookup; }

    // One scalar value with its byte offset in the UTF-8 string.
    struct TTextCell {
        i32 offset;
        u32 character;
        i32 width;
        TGlyph glyph;
    };

private:
    void DrawStringExecute(const char* text, i32 count, Bitmap16Bit* bitmap, i32 x, i32 y, font::TColor color_scheme, i32 clipX, i32 clipY, i32 clipWidth, i32 clipHeight, i32 cursorPos, bool highlighted = false);

    void decode(const char* text, i32 size, std::vector<TTextCell>& cells) const;
    i32 fitLine(const std::vector<TTextCell>& cells, i32 lineStart, i32 boxWidth, i32& width) const;
    i32 wrappedWidth(const TTextCell& cell) const;
    TGlyph glyphOf(u32 character) const;
    i32 leftBearing(const TGlyph& glyph) const;
    i32 rightBearing(const TGlyph& glyph) const;
    void DrawWideCharacter(const TGlyph& glyph, Bitmap16Bit* bmp, i32 x, i32 y, i32 color,
                           i32 clipX, i32 clipY, i32 clipWidth, i32 clipHeight) const;
    void DrawForeignCharacter(const TGlyph& glyph, Bitmap16Bit* bmp, i32 x, i32 y, i32 color,
                              i32 clipX, i32 clipY, i32 clipWidth, i32 clipHeight) const;
    i32 baseline() const;

public:
    void wrap_text(const char* str, i32 boxWidth,
                   std::vector<std::string>& result);

    // Told each text a field draws and whether part of it did not fit, so
    // that a language pack's text can be checked as it is shown. NULL for nobody.
    typedef void (*TTextWatcher)(const char* text, bool cut, const font& with,
                                 i32 boxWidth, i32 boxHeight);
    static void Watch(TTextWatcher watcher) { s_watcher = watcher; }
    // Names a lower font to draw a text in that its field cannot hold in
    // this one, or NULL. It is asked again for that font in turn. A text
    // that none of them holds is set tighter, then with its long words divided.
    // NULL in English, where such a text is cut as in the original.
    typedef font* (*TSmallerFont)(const font& wanted);
    static void UseSmaller(TSmallerFont smaller) { s_smaller = smaller; }
    static i32 originalGlyph(u32 character);
    // The first size of this font's face whose line of a text is no wider than
    // width, for a label beside a picture. This font where no size is.
    font& sizeWithin(const char* str, i32 width);

private:
    static TTextWatcher s_watcher;
    static TSmallerFont s_smaller;
    static TGlyphLookup s_lookup;
    bool holds(const char* str, i32 boxWidth, i32 boxHeight) const;
    i32 inkBottom(const std::vector<TTextCell>& cells, i32 begin, i32 end) const;
    i32 closerStep(const char* str, i32 boxWidth, i32 boxHeight, i32 parts, i32 whole) const;
    std::string divided(const char* str, i32 boxWidth) const;
    static bool drawCloser(font* const fonts[], i32 count, const char* str, Bitmap16Bit* bitmap,
                           i32 x, i32 y, i32 boxWidth, i32 boxHeight, font::TColor color_scheme,
                           u32 justification, i32 parts, i32 whole);
    bool drawFitted(const char* str, Bitmap16Bit* bitmap, i32 x, i32 y,
                    i32 boxWidth, i32 boxHeight, font::TColor color_scheme,
                    u32 justification);
    bool drawLines(const char* str, Bitmap16Bit* bitmap, i32 x, i32 y,
                   i32 boxWidth, i32 boxHeight, font::TColor color_scheme,
                   u32 justification, i32 cursorPos, i32 step);
    i32 GetColor(font::TColor color_scheme, bool highlighted);
};

extern font* smallFont;

#endif

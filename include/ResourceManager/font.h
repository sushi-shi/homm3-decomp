#ifndef HOMM3_FONT_H
#define HOMM3_FONT_H

#include <string>
#include <vector>

#include "fixed_ints.h"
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
        u16* pal[MAXFONTPAL];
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
    void DrawCharacter(i32 c, Bitmap16Bit* bmp, i32 x, i32 y, i32 color) const;
    void DrawString(const char* text, Bitmap16Bit* bitmap, i32 x, i32 y, TColor color);
    // The cursor is hidden unless the caller supplies a character position.
    void DrawBoundedString(const char* str, Bitmap16Bit* bitmap, i32 x, i32 y,
                           i32 boxWidth, i32 boxHeight, font::TColor color_scheme,
                           u32 justification, i32 cursorPos = -1);
    i32 LineLength(const char* str, i32 boxWidth) const;
    i32 LineWidth(const char* text) const;
    i32 LongestLineWidth(const char* str) const;
    i32 LongestWrappedLineWidth(const char* str, i32 boxWidth) const;
    i32 longest_word_length(const char* str) const;
    i32 GetCharacterWidth(u8 currChar) const;
    // The characters that stand for a picture inside a line of text, or "" if
    // there is no such picture. "style" holds the attributes of the original's
    // tag: valign=top, middle or bottom, mirror, and block for a picture that has
    // lines of its own.
    static std::string PictureText(const char* name, i32 group, i32 frame, const char* style = "");
    // The characters that begin a color, 0xrrggbb, or that put the lines after them to
    // one side. Both end with the character 0x1f or a closing brace. "" if no place is
    // left for one more color.
    static std::string ColorText(u32 rgb);
    static std::string AlignmentText(EJustify side);
    // ERA's old closing brace clears every open attribute. Return the previous setting.
    static bool SetOldClosingBracketOpt(bool enabled);
    // A letter of this font whose code the markup of a line uses for itself, or
    // "" if the font has none there.
    std::string LetterText(u8 letter) const;
    i32 get_string_width(const char* arg) const;

    const TPalette16& GetPalette() const { return Palette; }

    void DrawCursor(Bitmap16Bit* bitmap, i32 x, i32 y, i32 color,
                    i32 clipX, i32 clipY, i32 clipWidth, i32 clipHeight,
                    bool highlighted);

private:
    void DrawStringExecute(const u8* text, i32 count, Bitmap16Bit* bitmap, i32 x, i32 y, font::TColor color_scheme, i32 clipX, i32 clipY, i32 clipWidth, i32 clipHeight, i32 cursorPos, std::string open);
    void DrawGlyph(i32 c, Bitmap16Bit* bmp, i32 x, i32 y, u16 ink) const;

public:
    void wrap_text(const char* str, i32 boxWidth,
                   std::vector<std::string>& result);

private:
    i32 GetColor(font::TColor color_scheme, bool highlighted);
};

extern font* smallFont;

#endif

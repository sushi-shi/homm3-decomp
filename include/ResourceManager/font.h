#ifndef HOMM3_FONT_H
#define HOMM3_FONT_H

// Evidence: std::string comes from <vector> here (VC6's <stdexcept> reads
// <xstring>). The editors compile font.cpp without the game's forced
// <string>, and the campaign editor's font object runs no <string> guard
// initializer.
#include <vector>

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
            int abcA;
            unsigned int abcB;
            int abcC;
        };

        unsigned char first;
        unsigned char last;
        unsigned char depth;
        char xspace;
        char yspace;
        // Glyph row count (DrawCharacter's outer loop bound).
        unsigned char height;
        // Signed vertical adjustment applied before clipping.
        char baseyoffset;
        char pad;
        unsigned long numpal;
        unsigned short* pal[MAXFONTPAL];
        myABC abc[GLYPH_COUNT];
        unsigned long Offset[GLYPH_COUNT];
    };
    SIZE(TFontSpec, 0x1020);
    // In a byte-per-pixel glyph, zero leaves the destination alone.
    // Any nonzero value other than solid selects the shadow color.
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
    unsigned char* Data;
    int m_dataSize;  // Glyph data in bytes, excluding the file header.

public:
    font();
    font(const char* name, const TFontSpec& fontspec, int dsize,
         unsigned char* d);  // retail 0x4b5070
    virtual ~font();
    virtual int get_memory_usage() const;
    void SetPalette(const TPalette16& new_palette);
    void DrawCharacter(const unsigned char* text, Bitmap16Bit* bmp, int x, int y, int color) const;
    void DrawString(const char* text, Bitmap16Bit* bitmap, int x, int y, TColor color);
    // The cursor is hidden unless the caller supplies a character position.
    void DrawBoundedString(const char* str, Bitmap16Bit* bitmap, int x, int y,
                           int boxWidth, int boxHeight, font::TColor color_scheme,
                           unsigned justification, int cursorPos = -1);
    int LineLength(const char* str, int boxWidth) const;
    int LineWidth(const char* text) const;
    int LongestLineWidth(const char* str) const;
    int LongestWrappedLineWidth(const char* str, int boxWidth) const;
    int longest_word_length(const char* str) const;
    int GetCharacterWidth(unsigned char currChar) const;
    long get_string_width(const char* arg) const;

    // Loki h3maped 0x081cd460 returns the embedded palette at +0x103c.
    // @dc-declaration-only: 0x238f
    const TPalette16& GetPalette() const { return Palette; }

    void DrawCursor(Bitmap16Bit* bitmap, int x, int y, int color,
                    int clipX, int clipY, int clipWidth, int clipHeight,
                    bool highlighted);

private:
    void DrawStringExecute(const unsigned char* text, int count, Bitmap16Bit* bitmap, int x, int y, font::TColor color_scheme, int clipX, int clipY, int clipWidth, int clipHeight, int cursorPos);

public:
    void wrap_text(const char* str, int boxWidth,
                   std::vector<std::string>& result);

private:
    int GetColor(font::TColor color_scheme, bool highlighted);
};

extern font* smallFont;

#endif  /* HOMM3_FONT_H */

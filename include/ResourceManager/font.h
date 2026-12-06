#ifndef HOMM3_FONT_H
#define HOMM3_FONT_H

#include <vector>

#include "palette.h"
#include "resource.h"

class Bitmap16Bit;

// The 0x1020 span before the palette is the unmodeled font spec table.
class font : public resource {
public:
    struct TFontSpec {
        // The Win32 ABC widths - `int abcA` (left side bearing, SIGNED:
        // it is the `abcA < 0` leading-bearing test in
        // DrawStringExecute), `unsigned abcB` (the inked width
        // DrawCharacter loops over), and `int abcC` (right side bearing).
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
        // The signed vertical bearing DrawStringExecute adds to `y`
        // before clipping.
        char baseyoffset;
        // Aligns numpal at +8 after seven byte fields.
        char pad;
        unsigned long numpal;
        unsigned short* pal[5];
        myABC abc[256];
        // Per-character offsets into `data` (DrawCharacter indexes this
        // at font+0xc3c).
        unsigned long Offset[256];
    };
    // Glyph pixel encoding: 0 draws nothing, SOLID takes the color
    // slot, every other value takes the shadow slot. Name is a
    // bootstrap invention.
    enum EGlyphPixel {
        GLYPH_PIXEL_SOLID = 0xff
    };
    enum EJustify {
        LEFT_JUSTIFIED = 0,
        TOP_JUSTIFIED = 0,
        CENTER_JUSTIFIED = 1,
        RIGHT_JUSTIFIED = 2,
        VERT_CENTER_JUSTIFIED = 4,
        BOTTOM_JUSTIFIED = 8
    };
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
    TFontSpec fs;

private:
    TPalette16 Palette;
    unsigned char* Data;

public:
    int m_dataSize;

    font();
    font(const char* name, const TFontSpec& fontspec, int dsize,
         unsigned char* d);
    virtual ~font();
    virtual unsigned int getSize() const;
    void SetPalette(const TPalette16& new_palette);
    void DrawCharacter(int c, Bitmap16Bit* bmp, int x, int y, int color) const;
    void DrawString(const char* text, Bitmap16Bit* bitmap, int x, int y, TColor color);
    void DrawBoundedString(const char* str, Bitmap16Bit* bitmap, int x, int y, int boxWidth, int boxHeight, font::TColor color_scheme, unsigned justification, int cursorPos);
    int LineLength(const char* str, int boxWidth) const;
    int LineWidth(const char* text) const;
    int LongestLineWidth(const char* str) const;
    int LongestWrappedLineWidth(const char* str, int boxWidth) const;
    int longest_word_length(const char* str) const;
    int GetCharacterWidth(unsigned char currChar) const;
    long get_string_width(const char* arg) const;
    void DrawCursor(Bitmap16Bit* bitmap, int x, int y, int color,
                    int clipX, int clipY, int clipWidth, int clipHeight,
                    bool highlighted);

private:
    void DrawStringExecute(const char* text, int count, Bitmap16Bit* bitmap, int x, int y, font::TColor color_scheme, int clipX, int clipY, int clipWidth, int clipHeight, int cursorPos);

public:
    // The `fs.abc[' ']` triple it reads at this+0x1bc/0x1c0/0x1c4 is what
    // types the receiver as a font and the second parameter as a pixel
    // box width.
    void fillLinesVector(const char* str, int boxWidth,
                         std::vector<std::string>& result);

private:
    int GetColor(font::TColor color_scheme, bool highlighted);
};

// TBottomViewResourceMessage measures its quantity string through this
// pointer's LineWidth and sizes the widget with its `height` byte, then
// renders that same string with 'smalfont.fnt' - so the object is the
// small font. Defined in kb.cpp.
extern font* smallFont;

#endif

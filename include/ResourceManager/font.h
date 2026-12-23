#ifndef HOMM3_FONT_H
#define HOMM3_FONT_H

#include <string>
#include <vector>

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
    unsigned char* Data;
    int m_dataSize;  // Glyph data in bytes, excluding the file header.

public:
    font();
    font(const char* name, const TFontSpec& fontspec, int dsize,
         unsigned char* d);
    virtual ~font();
    virtual int get_memory_usage() const;
    void SetPalette(const TPalette16& new_palette);
    // Exchange glyphs with another font, as a language switch does. The
    // palette stays: every font takes the game's.
    void swap_content(font& other);
    void DrawCharacter(int c, Bitmap16Bit* bmp, int x, int y, int color) const;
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

    const TPalette16& GetPalette() const { return Palette; }

    void DrawCursor(Bitmap16Bit* bitmap, int x, int y, int color,
                    int clipX, int clipY, int clipWidth, int clipHeight,
                    bool highlighted);

    // One character of a string (charset.h): the offset of its first byte,
    // its code and the distance to the next pen position. Measuring,
    // wrapping and drawing all walk these, never the bytes.
    struct TTextCell {
        int offset;
        int code;
        int width;
    };

private:
    void DrawStringExecute(const unsigned char* text, int count, Bitmap16Bit* bitmap, int x, int y, font::TColor color_scheme, int clipX, int clipY, int clipWidth, int clipHeight, int cursorPos, bool highlighted = false);

    void decode(const char* text, int size, std::vector<TTextCell>& cells) const;
    int fitLine(const std::vector<TTextCell>& cells, int lineStart, int boxWidth, int& width) const;
    int wrappedWidth(const TTextCell& cell) const;
    int leftBearing(int code) const;
    int rightBearing(int code) const;
    void reportUndecoded(const unsigned char* text, int offset) const;

    // The double-byte glyphs for this font of the character's page, or NULL.
    const CharacterSet::TSheet* wideSheet(int code) const;
    void DrawWideCharacter(int code, Bitmap16Bit* bmp, int x, int y, int color, int clipX, int clipY, int clipWidth, int clipHeight) const;
    // The font that draws a letter of another page, or NULL.
    const font* foreignFont(int code) const;
    void DrawForeignCharacter(int code, Bitmap16Bit* bmp, int x, int y, int color, int clipX, int clipY, int clipWidth, int clipHeight) const;
    int baseline() const;

public:
    void wrap_text(const char* str, int boxWidth,
                   std::vector<std::string>& result);

    // Told each text a field draws and whether part of it did not fit, so
    // that a language pack's text can be checked as it is shown. NULL for nobody.
    typedef void (*TTextWatcher)(const char* text, bool cut, const font& with,
                                 int boxWidth, int boxHeight);
    static void Watch(TTextWatcher watcher) { s_watcher = watcher; }
    // Names a lower font to draw a text in that its field cannot hold in
    // this one, or NULL. It is asked again for that font in turn. A text
    // that none of them holds is set tighter, then with its long words divided.
    // NULL in English, where such a text is cut as in the original.
    typedef font* (*TSmallerFont)(const font& wanted);
    // Whether a new line may begin before this byte of a word.
    typedef bool (*TMayDivide)(const std::string& word, unsigned at);
    static void UseSmaller(TSmallerFont smaller, TMayDivide mayDivide)
    {
        s_smaller = smaller;
        s_mayDivide = mayDivide;
    }
    // Names the font that draws a letter of another code page in the place of
    // this one, or NULL (charset.h).
    typedef const font* (*TForeignFont)(const font& wanted, int codePage, int letter);
    static void UseForeign(TForeignFont foreign) { s_foreign = foreign; }
    // The first size of this font's face whose line of a text is no wider than
    // width, for a label beside a picture. This font where no size is.
    font& sizeWithin(const char* str, int width);

private:
    static TTextWatcher s_watcher;
    static TSmallerFont s_smaller;
    static TMayDivide s_mayDivide;
    static TForeignFont s_foreign;
    bool holds(const char* str, int boxWidth, int boxHeight) const;
    int inkBottom(const std::vector<TTextCell>& cells, int begin, int end) const;
    int closerStep(const char* str, int boxWidth, int boxHeight, int parts, int whole) const;
    std::string divided(const char* str, int boxWidth) const;
    static bool drawCloser(font* const fonts[], int count, const char* str, Bitmap16Bit* bitmap,
                           int x, int y, int boxWidth, int boxHeight, font::TColor color_scheme,
                           unsigned justification, int parts, int whole);
    bool drawFitted(const char* str, Bitmap16Bit* bitmap, int x, int y,
                    int boxWidth, int boxHeight, font::TColor color_scheme,
                    unsigned justification);
    bool drawLines(const char* str, Bitmap16Bit* bitmap, int x, int y,
                   int boxWidth, int boxHeight, font::TColor color_scheme,
                   unsigned justification, int cursorPos, int step);
    int GetColor(font::TColor color_scheme, bool highlighted);
};

extern font* smallFont;

#endif

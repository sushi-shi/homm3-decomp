#ifndef HOMM3_FONT_H
#define HOMM3_FONT_H

#include <vector>

#include "palette.h"
#include "resource.h"

class Bitmap16Bit;

// resource base + the dtor-proven tail: an embedded TPalette16 at
// 0x103c (destroyed by the implicit member dtor) and the glyph data
// pointer at 0x1258 (deleted when set). The 0x1020 span before the
// palette is the unmodeled font spec table (DC size 5212).
// Vtable 0x63e5f4.
class font : public resource {
public:
    enum { MAXFONTPAL = 5 };

    // DC font::TFontSpec (LF_INTERFACE 0x2378, LF_FIELDLIST 0x2377,
    // size 4128 = 0x1020) - the WHOLE header blob at font+0x1c, not the
    // glyph record. Retail's constructor 0x4b5070 copies it wholesale
    // (`mov ecx,0x408; rep movsd` into this+0x1c) straight out of its
    // by-reference parameter, which is what makes it a member initializer
    // rather than a body assignment: it runs before the Palette member's
    // constructor. Every name and offset below is the Dreamcast field
    // list verbatim; retail corroborates height@+5, baseyoffset@+6,
    // abc@+0x20 and Offset@+0xc20 by use.
    struct TFontSpec {
        // DC font::TFontSpec::myABC (LF_FIELDLIST 0x2372, size 12): the
        // Win32 ABC widths - `int abcA` (left side bearing, SIGNED: it is
        // the `abcA < 0` leading-bearing test in DrawStringExecute),
        // `unsigned abcB` (the inked width DrawCharacter loops over), and
        // `int abcC` (right side bearing).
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
        // before clipping - retail reads it with
        // `movsx eax, byte ptr [esi+0x22]`.
        char baseyoffset;
        // Aligns numpal at +8 after seven byte fields.
        char pad;
        unsigned long numpal;
        unsigned short* pal[MAXFONTPAL];
        myABC abc[256];
        // Per-character offsets into `data` (DrawCharacter indexes this
        // at font+0xc3c).
        unsigned long Offset[256];
    };
    SIZE(TFontSpec, 0x1020);
    // Glyph pixel encoding (byte-derived from DrawCharacter 0x4b51a0):
    // 0 draws nothing, SOLID takes the color slot, every other value
    // takes the shadow slot (palette.data[32]). Name is a bootstrap
    // invention.
    enum EGlyphPixel {
        GLYPH_PIXEL_SOLID = 0xff
    };
    // Dreamcast font::EJustify, verbatim. Retail corroborates the
    // whole roster: DrawBoundedString strips bit 4 for vertical
    // centering, bit 8 for bottom alignment, then switches the
    // remainder on 0/1/2.
    enum EJustify {
        LEFT_JUSTIFIED = 0,
        TOP_JUSTIFIED = 0,
        CENTER_JUSTIFIED = 1,
        RIGHT_JUSTIFIED = 2,
        VERT_CENTER_JUSTIFIED = 4,
        BOTTOM_JUSTIFIED = 8
    };
    // Dreamcast font::TColor, verbatim. Retail corroborates
    // CUSTOM_COLOR: DrawBoundedString's cursor path tests it with
    // `test ah,1` and clears it with `and ah,-2`.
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
    // DC LF_MEMBER `fs`, offset 28.
    TFontSpec fs;

private:
    // DC LF_MEMBER `Palette`, offset 4156 = 0x103c, held BY VALUE - the
    // retail constructor 0x4b5070 runs TPalette16's default constructor
    // on this+0x103c as a member initializer (unwind state 1, funclet
    // 0x62b4d8 destroys exactly this subobject).
    TPalette16 Palette;
    // DC LF_MEMBER `Data`.
    unsigned char* Data;

public:
    // The glyph payload's byte count, byte-proven by get_memory_usage below: the
    // whole class is 0x1260 and the only member past `data` is the dword
    // at 0x125c that the size query adds to it. DC has no such member -
    // its port left the resource size query on a different slot shape.
    int m_dataSize;

    font();
    font(const char* name, const TFontSpec& fontspec, int dsize,
         unsigned char* d);  // retail 0x4b5070
    virtual ~font();
    virtual int get_memory_usage() const;
    void SetPalette(const TPalette16& new_palette);
    void DrawCharacter(const unsigned char* text, Bitmap16Bit* bmp, int x, int y, int color) const;
    void DrawString(const char* text, Bitmap16Bit* bitmap, int x, int y, TColor color);
    void DrawBoundedString(const char* str, Bitmap16Bit* bitmap, int x, int y, int boxWidth, int boxHeight, font::TColor color_scheme, unsigned justification, int cursorPos);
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

    // Original DrawCursor, font.cpp:123; ordinary member, expanded in retail.
    void DrawCursor(Bitmap16Bit* bitmap, int x, int y, int color,
                    int clipX, int clipY, int clipWidth, int clipHeight,
                    bool highlighted);

private:
    void DrawStringExecute(const unsigned char* text, int count, Bitmap16Bit* bitmap, int x, int y, font::TColor color_scheme, int clipX, int clipY, int clipWidth, int clipHeight, int cursorPos);

public:
    // Retail 0x4b5b90, font.obj's tail. The `fs.abc[' ']` triple it reads
    // at this+0x1bc/0x1c0/0x1c4 is what types the receiver as a font and
    // the second parameter as a pixel box width.
    void wrap_text(const char* str, int boxWidth,
                   std::vector<std::string>& result);

private:
    // Original GetColor, font.cpp:56; ordinary member.
    int GetColor(font::TColor color_scheme, bool highlighted);
};

// Retail .bss 0x698a08, a loaded `font*` that four bodies read (0x4514b1
// and 0x4514bf in bottomviewsubwindow, plus 0x473064 / 0x4ee120 /
// 0x4ee47c). TBottomViewResourceMessage measures its quantity string
// through this pointer's LineWidth and sizes the widget with its
// `height` byte, then renders that same string with 'smalfont.fnt' - so
// the object is the small font, but NO roster attests a name for it
// (the Dreamcast dump carries only `medFont`; kb.h's note cites a DC
// ?smallFont@@3PAVfont@@A). Defined in kb.cpp.
extern font* smallFont;

#endif  /* HOMM3_FONT_H */

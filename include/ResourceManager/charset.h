#ifndef HOMM3_CHARSET_H
#define HOMM3_CHARSET_H

#include <stdio.h>

#include "Platform/Utf8.h"
#include <vector>

#include "fixed_ints.h"

// The mapping from Unicode to a release's bitmap glyphs (characters.bin).
// The release's two-byte indices stay inside this table and the font renderer.
class CharacterSet {
public:
    // Where the glyphs of one font lie within a line of its text.
    //
    //      left   cellWidth   right
    //     |....|###########|......|     next pen = pen + advance()
    //     ^pen
    struct TSheet {
        utf8::Text font;
        i32 rows;
        i32 cellWidth;
        i32 left;
        i32 right;
        // From the top of the line to the first row, signed.
        i32 top;
        bool shadow;
        u32 offset;

        i32 advance() const { return left + cellWidth + right; }
    };

    bool load(FILE* file);

    // The set of the selected language, or NULL.
    static const CharacterSet* selected() { return s_selected; }
    static void select(const CharacterSet* characters) { s_selected = characters; }

    u32 unicode(i32 code) const;
    // The code of a Unicode character, or 0.
    i32 fromUnicode(u32 character) const;

    // The sheet for a font of the game, or NULL.
    const TSheet* sheet(utf8::View font) const;
    // The rows of a glyph, one 32-bit word each with the leftmost pixel in
    // bit 0; NULL when the release drew none for this character.
    const u32* glyph(const TSheet& sheet, i32 code) const;
    // Some characters in a sheet have no picture in the release.
    bool draws(i32 code) const;

    // Whether a line may end between two characters, either of them wide.
    // Closing punctuation does not start a line and an opening bracket
    // does not end one.
    static bool allowsBreak(u32 before, u32 after);

private:
    struct TCharacter {
        u16 code;
        u16 unicode;
        u16 glyph;
    };
    enum { NO_GLYPH = 0xffff };

    u32 m_glyphCount;
    std::vector<TCharacter> m_characters;
    // Unicode * 65536 + code, sorted, of the characters above 0x7f.
    std::vector<u32> m_byUnicode;
    std::vector<TSheet> m_sheets;
    std::vector<u32> m_glyphs;

    const TCharacter* find(i32 code) const;

    static const CharacterSet* s_selected;
};

#endif

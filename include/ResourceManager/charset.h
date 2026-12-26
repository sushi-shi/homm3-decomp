#ifndef HOMM3_CHARSET_H
#define HOMM3_CHARSET_H

#include <stdio.h>

#include <string>
#include <vector>

#include "fixed_ints.h"

class Bitmap16Bit;

// A string is bytes in the selected language's code page. In the Western,
// Polish and Russian pages a byte is a character. In a double-byte page,
// such as Big5, a lead byte and a trail byte make one, and the trail byte
// may look like a letter, a brace or a backslash:
//
//     bytes        A7 F0   C0 BB   {    48   69   }
//     characters   (wide)  (wide)  {    H    i    }
//
// So text is never taken apart by bytes: ask for the length of the
// character that starts at a place and step by it.
//
// A map can hold letters that the selected page has not, as a Russian map in
// the English game. Each comes with a byte in front that names its page, and
// the font of an installed language draws it:
//
//     bytes        12 CA   12 E0   20   48         0x12 is code page 1251
//     characters   K       a      ' '   H          (Cyrillic K and a)
//
// A character set comes from a language pack (characters.bin,
// docs/localization.md). It lists the pairs of its code page with their
// Unicode values, and holds a sheet of glyphs for each of the game's
// fonts. With none selected every character is one byte.
class CharacterSet {
public:
    // Where the glyphs of one font lie within a line of its text.
    //
    //      left   cellWidth   right
    //     |....|###########|......|     next pen = pen + advance()
    //     ^pen
    struct TSheet {
        std::string font;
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

    CharacterSet() : m_codePage(0) {}
    bool load(FILE* file);
    i32 codePage() const { return m_codePage; }

    // The set of the selected language, or NULL.
    static const CharacterSet* selected() { return s_selected; }
    static void select(const CharacterSet* characters) { s_selected = characters; }

    // The bytes of the character at text: 2 for a pair of the selected
    // set, 1 for any other byte, 0 at the end of the text.
    static i32 length(const char* text);
    // The character that ends just before position, which is itself the
    // start of a character: the length to step back.
    static i32 lengthBefore(const char* text, i32 position);
    // The longest beginning of text of at most size bytes that ends
    // between two characters.
    static i32 fit(const char* text, i32 size);
    // strncpy that does not split the last character it copies.
    static void copy(char* destination, const char* text, i32 size);
    // Lower case for ASCII letters that are characters of their own.
    static void lower(std::string& text);

    // A pair's code is lead byte * 256 + trail byte. A character of another
    // page has the byte that names the page above that.
    static bool isWide(i32 code) { return (code & 0xffff) >= 0x100; }
    static bool isForeign(i32 code) { return code > 0xffff; }
    static i32 foreignPage(i32 code);
    // The bytes of a character of another page; code is its own in that page.
    static std::string foreign(i32 codePage, i32 code);
    // Names the set of another double-byte page, or NULL, for whoever draws
    // its characters.
    typedef const CharacterSet* (*TSets)(i32 codePage);
    static void useSets(TSets sets) { s_sets = sets; }
    static const CharacterSet* setOf(i32 code);
    u32 unicode(i32 code) const;
    // The code of a Unicode character, or 0.
    i32 fromUnicode(u32 character) const;

    // The sheet for a font of the game, or NULL.
    const TSheet* sheet(const char* font) const;
    // The rows of a glyph, one 32-bit word each with the leftmost pixel in
    // bit 0; NULL when the release drew none for this character.
    const u32* glyph(const TSheet& sheet, i32 code) const;
    // Whether the release has a glyph for the character: a code page can have
    // traditional characters that a simplified Chinese release never drew.
    bool draws(i32 code) const;

    // Whether a line may end between two characters, either of them wide.
    // Closing punctuation does not start a line and an opening bracket
    // does not end one.
    static bool mayBreakBetween(i32 before, i32 after);

private:
    struct TCharacter {
        u16 code;
        u16 unicode;
        u16 glyph;
    };
    enum { NO_GLYPH = 0xffff };

    i32 m_codePage;
    u32 m_glyphCount;
    std::vector<TCharacter> m_characters;
    // Unicode * 65536 + code, sorted, of the characters above 0x7f.
    std::vector<u32> m_byUnicode;
    std::vector<TSheet> m_sheets;
    std::vector<u32> m_glyphs;

    const TCharacter* find(i32 code) const;

    static u32 unicodeOf(i32 code);

    static const CharacterSet* s_selected;
    static TSets s_sets;
};

#endif

#ifndef HOMM3_CODEPAGE_H
#define HOMM3_CODEPAGE_H

#include <string>
#include <vector>

#include "fixed_ints.h"

// The code pages that the texts of maps and languages are written in.
namespace codepage {

enum {
    SIMPLIFIED_CHINESE = 936,
    TRADITIONAL_CHINESE = 950,
    CENTRAL_EUROPE = 1250,
    CYRILLIC = 1251,
    WESTERN = 1252,
    UTF8 = 65001
};

// Whether the game can show text of this page.
bool isKnown(i32 codePage);
bool isDoubleByte(i32 codePage);

// The next character of UTF-8 text, or -1 where the bytes are none; at
// moves past it.
i32 nextCharacter(const char*& at);

// The page of texts that do not name it, or 0 where they do not tell. The
// texts of one map belong together, so give all of them. why says what decided it, for
// the log. Text without a byte above 0x7f tells nothing.
i32 detect(const std::vector<std::string>& texts, std::string& why);

// Whether a word may go on in the next line from this byte: before the
// consonant of a syllable that is not the first, with the consonants that are
// spoken with it (Donner-vogel, Knochen-drache).
bool mayDivide(i32 codePage, const std::string& word, u32 at);

}

#endif

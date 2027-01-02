#ifndef HOMM3_TEXT_IMPORT_ENCODING_H
#define HOMM3_TEXT_IMPORT_ENCODING_H

#include <string>
#include <string_view>
#include <vector>

#include "Platform/Utf8.h"

// Encodings used by original distribution files and older maps.
namespace codepage {

enum {
    SIMPLIFIED_CHINESE = 936,
    TRADITIONAL_CHINESE = 950,
    CENTRAL_EUROPE = 1250,
    CYRILLIC = 1251,
    WESTERN = 1252,
    UTF8 = 65001
};

// Decode a field whose source encoding is known. A broken byte becomes U+FFFD.
utf8::Text decode(std::string_view bytes, i32 page);

i32 systemDefault();
bool isKnown(i32 codePage);
bool isDoubleByte(i32 codePage);

// The page of texts that do not name it, or 0 where they do not tell. The
// texts of one map belong together, so give all of them. why says what decided it, for
// the log. Text without a byte above 0x7f tells nothing.
i32 detect(const std::vector<std::string>& texts, std::string& why);

}

#endif

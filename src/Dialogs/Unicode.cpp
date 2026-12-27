#include "Dialogs/Unicode.h"

#include "Platform/CodePages.h"

namespace dialogs {
namespace {

void append(std::string& utf8, u32 character)
{
    // The code pages have no character beyond three bytes.
    if (character < 0x80) {
        utf8 += static_cast<char>(character);
    } else if (character < 0x800) {
        utf8 += static_cast<char>(0xC0 | character >> 6);
        utf8 += static_cast<char>(0x80 | (character & 0x3F));
    } else {
        utf8 += static_cast<char>(0xE0 | character >> 12);
        utf8 += static_cast<char>(0x80 | (character >> 6 & 0x3F));
        utf8 += static_cast<char>(0x80 | (character & 0x3F));
    }
}

// How many bytes the character at a place has, 0 if they are none.
size_t lengthAt(const std::string& utf8, size_t place)
{
    const u8 first = static_cast<u8>(utf8[place]);
    const size_t length = first < 0x80 ? 1 : first < 0xC2 || first > 0xF4 ? 0 : first < 0xE0 ? 2 : first < 0xF0 ? 3 : 4;
    if (place + length > utf8.size())
        return 0;
    for (size_t next = 1; next < length; ++next)
        if ((static_cast<u8>(utf8[place + next]) & 0xC0) != 0x80)
            return 0;
    return length;
}

}

std::string toUtf8(const std::string& text, i32 codePage)
{
    std::string utf8;
    for (char byte : text) {
        const u32 character = platform::characterOfByte(codePage, static_cast<u8>(byte));
        append(utf8, character ? character : static_cast<u8>(byte));
    }
    return utf8;
}

std::string fromUtf8(const std::string& utf8, i32 codePage)
{
    std::string text;
    for (size_t place = 0; place < utf8.size();) {
        const u8 first = static_cast<u8>(utf8[place]);
        const size_t length = lengthAt(utf8, place);
        if (length == 0) {
            text += utf8[place++];
            continue;
        }
        u32 character = length == 1 ? first : first & (0x7Fu >> length);
        for (size_t next = 1; next < length; ++next)
            character = character << 6 | (static_cast<u8>(utf8[place + next]) & 0x3Fu);
        place += length;
        const i32 byte = platform::byteOfCharacter(codePage, character);
        const bool isControl = character >= 0x80 && character < 0xA0;
        text += byte ? static_cast<char>(byte) : isControl ? static_cast<char>(character) : '?';
    }
    return text;
}

}

// Typed characters in the code page of the game's language.
#include "Platform/CodePages.h"
#include "Platform/Keyboard.h"
#include "Platform/ScreenKeyboard.h"
#include "System.h"

namespace {

i32 g_doubleBytePage = 0;
platform::DoubleByteEncoder g_doubleByteEncoder = nullptr;

}

bool platform::editText(std::u32string& text, i32 longest)
{
    return system::editText(text, longest);
}

void platform::useDoubleBytePage(i32 codePage, DoubleByteEncoder encoder)
{
    g_doubleBytePage = codePage;
    g_doubleByteEncoder = encoder;
}

i32 platform::encodeCharacter(u32 character, i32 codePage, char bytes[kCharacterBytes])
{
    if (!character)
        return 0;
    if (character < 0x80) {
        bytes[0] = static_cast<char>(character);
        return 1;
    }
    if (g_doubleByteEncoder && codePage == g_doubleBytePage) {
        const i32 code = g_doubleByteEncoder(character);
        bytes[0] = static_cast<char>(code >> 8);
        bytes[1] = static_cast<char>(code);
        return code ? 2 : 0;
    }
    if (const i32 byte = platform::byteOfCharacter(codePage, character)) {
        bytes[0] = static_cast<char>(byte);
        return 1;
    }
    return 0;
}

u32 platform::decodeCharacter(u8 byte, i32 codePage)
{
    if (byte < 0x80)
        return byte;
    for (const CodePage& page : kCodePages) {
        if (page.number == codePage)
            return page.upper[byte - 0x80];
    }
    return 0;
}

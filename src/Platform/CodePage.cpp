// Typed characters in the code page of the game's language.
#include "Platform/CodePages.h"
#include "Platform/Keyboard.h"

namespace {

int g_doubleBytePage = 0;
platform::DoubleByteEncoder g_doubleByteEncoder = nullptr;

}

void platform::useDoubleBytePage(int codePage, DoubleByteEncoder encoder)
{
    g_doubleBytePage = codePage;
    g_doubleByteEncoder = encoder;
}

int platform::encodeCharacter(unsigned character, int codePage, char bytes[kCharacterBytes])
{
    if (!character)
        return 0;
    if (character < 0x80) {
        bytes[0] = static_cast<char>(character);
        return 1;
    }
    if (g_doubleByteEncoder && codePage == g_doubleBytePage) {
        const int code = g_doubleByteEncoder(character);
        bytes[0] = static_cast<char>(code >> 8);
        bytes[1] = static_cast<char>(code);
        return code ? 2 : 0;
    }
    if (const int byte = platform::byteOfCharacter(codePage, character)) {
        bytes[0] = static_cast<char>(byte);
        return 1;
    }
    return 0;
}

// Typed characters in the code page of the game's language, and the code page
// of the system's language.
#include "Platform/CodePages.h"
#include "Platform/Keyboard.h"

#include <SDL3/SDL_locale.h>
#include <SDL3/SDL_stdinc.h>

#include <string>

namespace {

// By the languages' ISO 639 codes, as Windows has them.
const struct {
    const char* language;
    i32 codePage;
} kLanguages[] = {
    { "cs", 1250 }, { "hr", 1250 }, { "hu", 1250 }, { "pl", 1250 }, { "ro", 1250 },
    { "sk", 1250 }, { "sl", 1250 }, { "sq", 1250 },
    { "be", 1251 }, { "bg", 1251 }, { "kk", 1251 }, { "mk", 1251 }, { "ru", 1251 },
    { "sr", 1251 }, { "uk", 1251 },
};

i32 g_doubleBytePage = 0;
platform::DoubleByteEncoder g_doubleByteEncoder = nullptr;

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

// The system names the languages that the player wants, the best one first.
i32 platform::systemCodePage()
{
    i32 count = 0;
    SDL_Locale** locales = SDL_GetPreferredLocales(&count);
    const std::string wanted = count > 0 ? locales[0]->language : "";
    SDL_free(locales);
    for (const auto& language : kLanguages)
        if (wanted == language.language)
            return language.codePage;
    return 1252;
}

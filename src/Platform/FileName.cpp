#include "FileName.h"

#include "Platform/File.h"

#include "fixed_ints.h"

#include <algorithm>
#include <cstdint>
#include <optional>

namespace {

// The characters of a text in UTF-8, or nothing if it is something else.
std::optional<std::u32string> charactersOf(const std::string& text)
{
    std::u32string characters;
    for (std::size_t at = 0; at < text.size();) {
        const std::uint8_t lead = static_cast<std::uint8_t>(text[at++]);
        const i32 more = lead < 0x80 ? 0 : lead >= 0xc2 && lead < 0xe0 ? 1
            : lead >= 0xe0 && lead < 0xf0 ? 2 : lead >= 0xf0 && lead < 0xf5 ? 3 : -1;
        if (more < 0 || text.size() - at < static_cast<std::size_t>(more))
            return std::nullopt;
        char32_t character = more == 0 ? lead : lead & (0x3f >> more);
        for (i32 i = 0; i < more; ++i) {
            const std::uint8_t next = static_cast<std::uint8_t>(text[at++]);
            if ((next & 0xc0) != 0x80)
                return std::nullopt;
            character = character << 6 | (next & 0x3f);
        }
        const char32_t least[] = { 0, 0x80, 0x800, 0x10000 };
        if (character < least[more] || character > 0x10ffff
            || (character >= 0xd800 && character < 0xe000))
            return std::nullopt;
        characters += character;
    }
    return characters;
}

bool allBytes(const std::u32string& characters)
{
    return std::all_of(characters.begin(), characters.end(),
                       [](char32_t character) { return character < 0x100; });
}

std::string bytesAsUtf8(const std::string& gameName)
{
    std::string name;
    for (char letter : gameName) {
        const std::uint8_t byte = static_cast<std::uint8_t>(letter);
        if (byte < 0x80) {
            name += letter;
        } else {
            name += static_cast<char>(0xc0 | byte >> 6);
            name += static_cast<char>(0x80 | (byte & 0x3f));
        }
    }
    return name;
}

}

std::string platform::fileNameForText(const std::string& name)
{
    return charactersOf(name) ? name : bytesAsUtf8(name);
}

std::string platform::files::utf8Name(const std::string& gameName)
{
    const auto characters = charactersOf(gameName);
    return characters && !allBytes(*characters) ? gameName : bytesAsUtf8(gameName);
}

std::string platform::files::nameFromUtf8(const std::string& hostName)
{
    const std::optional<std::u32string> characters = charactersOf(hostName);
    if (!characters || !allBytes(*characters))
        return hostName;
    std::string name;
    for (char32_t character : *characters)
        name += static_cast<char>(character);
    return name;
}

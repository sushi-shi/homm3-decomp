#include "Platform/Utf8.h"

#include <SDL3/SDL_stdinc.h>

namespace utf8 {

i32 next(const char*& at)
{
    const char* start = at;
    const u32 value = SDL_StepUTF8(&at, nullptr);
    // An invalid sequence consumes one byte. A literal U+FFFD takes three.
    if (value == SDL_INVALID_UNICODE_CODEPOINT && at == start + 1)
        return -1;
    return static_cast<i32>(value);
}

bool valid(const char* text)
{
    while (*text)
        if (next(text) < 0)
            return false;
    return true;
}

View View::parse(const char* bytes)
{
    View view;
    if (valid(bytes))
        view.m_data = bytes;
    return view;
}

Text Text::fromBytes(std::string bytes)
{
    Text text;
    const auto nul = bytes.find('\0');
    if (nul != std::string::npos)
        bytes.resize(nul);
    if (valid(bytes.c_str())) {
        text.m_bytes = std::move(bytes);
    } else {
        const char* at = bytes.c_str();
        while (*at) {
            const i32 scalar = next(at);
            text.append(scalar < 0 ? 0xfffd : scalar);
        }
    }
    return text;
}

Text Text::lowerAscii(View text)
{
    Text result(text);
    for (char& byte : result.m_bytes)
        if (byte >= 'A' && byte <= 'Z')
            byte += 'a' - 'A';
    return result;
}

Text Text::capitalizeAscii(View text)
{
    Text result(text);
    if (!result.empty() && result.m_bytes[0] >= 'a' && result.m_bytes[0] <= 'z')
        result.m_bytes[0] -= 'a' - 'A';
    return result;
}

View View::suffix(size_t offset) const
{
    View result;
    result.m_data = m_data.substr(fit(m_data, offset));
    return result;
}

Text Text::substr(size_t at, size_t length) const
{
    const size_t start = fit(m_bytes, at);
    const auto rest = std::string_view(m_bytes).substr(start);
    Text result;
    result.m_bytes.assign(rest.substr(0, fit(rest, length)));
    return result;
}

void Text::replace(size_t at, size_t length, View text)
{
    const size_t start = fit(m_bytes, at);
    const auto rest = std::string_view(m_bytes).substr(start);
    m_bytes.replace(start, fit(rest, length), text.bytes());
}

void Text::append(View text, size_t offset, size_t length)
{
    const auto bytes = text.bytes();
    const auto rest = bytes.substr(fit(bytes, offset));
    m_bytes.append(rest.substr(0, fit(rest, length)));
}

void append(std::string& text, u32 character)
{
    // Text is NUL-terminated. A scalar inserted through this API has
    // the same replacement policy as a malformed byte sequence.
    if (!character || (character >= 0xd800 && character <= 0xdfff) || character > 0x10ffff)
        character = 0xfffd;
    char bytes[4];
    text.append(bytes, SDL_UCS4ToUTF8(character, bytes));
}

static bool continuation(char byte)
{
    return (static_cast<u8>(byte) & 0xc0) == 0x80;
}

size_t count(std::string_view text)
{
    return text.size() - std::count_if(text.begin(), text.end(), continuation);
}

size_t prefixBytes(std::string_view text, size_t characters)
{
    if (text.size() <= characters)
        return text.size();
    size_t i = 0;
    while (i < text.size() && characters) {
        do {
            ++i;
        } while (i < text.size() && continuation(text[i]));
        --characters;
    }
    return i;
}

void truncate(std::string& text, size_t characters)
{
    text.resize(prefixBytes(text, characters));
}

i32 length(const char* at)
{
    const char* start = at;
    next(at);
    return static_cast<i32>(at - start);
}

i32 lengthBefore(const char* text, i32 position)
{
    i32 start = position;
    while (start && continuation(text[--start])) {}
    return position - start;
}

size_t fit(std::string_view text, size_t capacity)
{
    if (text.size() <= capacity)
        return text.size();
    while (capacity && continuation(text[capacity]))
        --capacity;
    return capacity;
}

}

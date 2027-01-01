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

void append(std::string& text, u32 character)
{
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

void truncate(std::string& text, size_t characters)
{
    if (text.size() <= characters)
        return;
    const char* at = text.c_str();
    while (characters && *at) {
        next(at);
        --characters;
    }
    text.resize(at - text.c_str());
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

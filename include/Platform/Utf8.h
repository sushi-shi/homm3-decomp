// Text in memory and filenames use UTF-8. Offsets and capacities are in bytes.
#ifndef HOMM3_PLATFORM_UTF8_H
#define HOMM3_PLATFORM_UTF8_H

#include <algorithm>
#include <string>
#include <string_view>

#include "fixed_ints.h"

namespace utf8 {

// Advance one scalar value. Return -1 for an invalid sequence.
i32 next(const char*& at);
bool valid(const char* text);
void append(std::string& text, u32 character);

// Editor limits count Unicode scalar values.
size_t count(std::string_view text);
void truncate(std::string& text, size_t characters);

// Cursor movement and fixed-width fields never split a character.
i32 length(const char* at);
i32 lengthBefore(const char* text, i32 position);
size_t fit(std::string_view text, size_t capacity);

// Fixed-width records include a terminator and zero padding.
template<size_t N>
void copy(char (&destination)[N], std::string_view text)
{
    size_t n = fit(text, N - 1);
    text.copy(destination, n);
    std::fill(destination + n, destination + N, 0);
}

}

#endif

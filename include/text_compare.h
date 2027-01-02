// Comparing names and texts whatever the case of their letters.
//
// Only A to Z are letters here, in every language, and they count as a to z.
// Any other byte is its own number, from 0 to 255. So '_' comes before the
// letters, which is the order of the directories in the LOD archives.
//
//     compareIgnoringCase("H3Bitmap.lod", "h3bitmap.LOD")    0
//     compareIgnoringCase("A_B", "AAB")                      below 0
//     compareIgnoringCase("ab", "abc")                       below 0
//     compareIgnoringCase("\xe9", "\xc9")                    above 0
#ifndef HOMM3_TEXT_COMPARE_H
#define HOMM3_TEXT_COMPARE_H

#include <stddef.h>

#include "fixed_ints.h"
#include "Platform/Utf8.h"

inline i32 foldCase(char letter)
{
    return letter >= 'A' && letter <= 'Z' ? letter - 'A' + 'a' : static_cast<u8>(letter);
}

// Like strcmp: below 0, 0 or above 0 as left comes before right, is equal to
// it or comes after it.
inline i32 compareIgnoringCase(const char* left, const char* right)
{
    while (*left && foldCase(*left) == foldCase(*right)) {
        ++left;
        ++right;
    }
    return foldCase(*left) - foldCase(*right);
}

// Like strncmp: only the first count bytes, or fewer where a text ends.
inline i32 compareIgnoringCase(const char* left, const char* right, size_t count)
{
    while (count > 0 && *left && foldCase(*left) == foldCase(*right)) {
        ++left;
        ++right;
        --count;
    }
    return count > 0 ? foldCase(*left) - foldCase(*right) : 0;
}

inline i32 compareIgnoringCase(utf8::View left, utf8::View right)
{
    return compareIgnoringCase(left.c_str(), right.c_str());
}

inline i32 compareIgnoringCase(utf8::View left, utf8::View right, size_t count)
{
    return compareIgnoringCase(left.c_str(), right.c_str(), count);
}

#endif

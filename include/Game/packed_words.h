#ifndef HOMM3_PACKED_WORDS_H
#define HOMM3_PACKED_WORDS_H

#include "fixed_ints.h"

// Two 16-bit numbers in one: a reward's or a dialog picture's qualifier
// holds a type or level and a quantity.
//
//     31        16 15         0
//     | quantity  |   type    |
inline u16 lowWord(u32 value)
{
    return static_cast<u16>(value & 0xffff);
}

inline u16 highWord(u32 value)
{
    return static_cast<u16>((value >> 16) & 0xffff);
}

inline i32 packWords(u32 low, u32 high)
{
    return static_cast<i32>((low & 0xffff) | ((high & 0xffff) << 16));
}

#endif

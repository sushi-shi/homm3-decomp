#ifndef HOMM3_PACKED_WORDS_H
#define HOMM3_PACKED_WORDS_H

// Two 16-bit numbers in one: a reward's or a dialog picture's qualifier
// holds a type or level and a quantity.
//
//     31        16 15         0
//     | quantity  |   type    |
inline unsigned short lowWord(unsigned long value)
{
    return static_cast<unsigned short>(value & 0xffff);
}

inline unsigned short highWord(unsigned long value)
{
    return static_cast<unsigned short>((value >> 16) & 0xffff);
}

inline long packWords(unsigned long low, unsigned long high)
{
    return static_cast<long>((low & 0xffff) | ((high & 0xffff) << 16));
}

#endif

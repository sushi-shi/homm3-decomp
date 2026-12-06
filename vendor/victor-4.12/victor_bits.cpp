#include <string.h>

#include "victor.h"

const unsigned char g_victorLeadingBits[8] =
    { 0, 0x80, 0xc0, 0xe0, 0xf0, 0xf8, 0xfc, 0xfe };
const unsigned char g_victorTrailingBits[8] =
    { 0x7f, 0x3f, 0x1f, 0x0f, 7, 3, 1, 0 };

void __stdcall victorInsertBits(unsigned char* destination,
                                const unsigned char* source, int offset, int count)
{
    int shift = offset & 7;
    unsigned char mask = g_victorTrailingBits[(shift + count - 1) & 7];
    unsigned char saved = destination[(shift + count - 1) / 8] & mask;
    *destination &= g_victorLeadingBits[shift];
    while (count > 0) {
        unsigned char bits = *source >> shift;
        count += shift - 8;
        *destination |= bits;
        if (count <= 0)
            break;
        *++destination = *source << (8 - shift);
        count -= shift;
        ++source;
    }
    *destination = (*destination & ~mask) | saved;
}

// It left-aligns the source range and clears the trailing bits, advancing
// the destination parameter itself.
void __stdcall victorExtractBits(unsigned char* destination,
                                 const unsigned char* source, int offset, int count)
{
    offset &= 7;
    unsigned char mask = g_victorTrailingBits[(count - 1) & 7];
    while (count > 0) {
        *destination = *source << offset;
        count += offset - 8;
        if (count <= 0)
            break;
        *destination |= *++source >> (8 - offset);
        count -= offset;
        if (count <= 0)
            break;
        ++destination;
    }
    *destination &= ~mask;
}

extern unsigned char g_victorLowBitMasks[9];

void __stdcall victorSetBits(int offset, unsigned char* row, int count, int limit)
{
    if (offset + count > limit)
        count = limit - offset;
    unsigned char* destination = row + offset / 8;
    offset &= 7;
    int first = 8 - offset;
    if (first > count)
        first = count;
    *destination |= g_victorLowBitMasks[first] << (8 - offset - first);
    count -= first;
    if (first + offset == 8)
        ++destination;
    int bytes = count / 8;
    if (bytes) {
        memset(destination, 0xff, bytes);
        destination += bytes;
        count -= bytes * 8;
    }
    if (count)
        *destination |= g_victorLowBitMasks[count] << (8 - count);
}

void __stdcall victorClearBits(unsigned char* destination, int offset, int count)
{
    int shift = offset & 7;
    unsigned char mask = g_victorTrailingBits[(shift + count - 1) & 7];
    unsigned char saved = destination[(shift + count - 1) / 8] & mask;
    *destination &= g_victorLeadingBits[shift];
    while (count > 0) {
        count += shift - 8;
        if (count <= 0)
            break;
        *++destination = 0;
        count -= shift;
    }
    *destination = (*destination & ~mask) | saved;
}

// Nothing linked reads them. Low-bit masks (1 << n) - 1 for n = 0..8.
unsigned char g_victorLowBitMasks[9] = {
    0, 1, 3, 7, 15, 31, 63, 127, 255
};

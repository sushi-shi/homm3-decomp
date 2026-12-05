// Reconstructed Victor bit-range helpers (Catenary Systems). The original
// library object name is unknown; this filename is a provisional semantic
// grouping. Retail links the two helpers after every other Victor function:
// flipimage's member names them after the allocation member's cleanup table
// has named the eight lock members. They reproduce retail register
// allocation only in a unit of their own (with the full victor.cpp before
// them VC5 swaps the insertion's final mask registers). flipimage and
// loadpcx call them out of line.
#include "va.h"

#include <string.h>

#include "victor.h"

// Retail masks preserve bits preceding/following an inclusive bit range.
DATA(0x00644120) const unsigned char g_victorLeadingBits[8] =
    { 0, 0x80, 0xc0, 0xe0, 0xf0, 0xf8, 0xfc, 0xfe };
DATA(0x00644128) const unsigned char g_victorTrailingBits[8] =
    { 0x7f, 0x3f, 0x1f, 0x0f, 7, 3, 1, 0 };

// Retail-only bit-range insertion, called by flipimage. The first and last
// destination bytes retain bits outside the inclusive range. Signed count
// division and the two-stage loop follow retail, including zero counts.
// It advances its destination and source parameters directly, like the
// paired extractor.
VA(0x00604720, 0x84)  // anchor-caller flipimage + paired bit-mask tables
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

// Complete-only bit-range extraction, paired with victorInsertBits by
// flipimage. It left-aligns the source range and clears the trailing bits,
// advancing the destination parameter itself.
VA(0x006047b0, 0x73)  // anchor-caller flipimage + trailing bit-mask table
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

// No retail body (nothing in the period DLLs calls it directly; /OPT:REF
// drops it). repfiles98 0x406198: sets `count` bits from `offset`, clipped
// to a row of `limit` bits. The name is ours.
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

// No retail body (only the resize member's dropped monochrome resampler
// calls it; /OPT:REF drops it). repfiles98 0x40624c: clears an inclusive
// bit range, keeping the bits outside it, the insertion's loop with zero
// for the source. The name is ours.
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

// Victor .data behind the TGA member's "Victor Image" literal: eight bytes
// whose role is unknown (copied from retail 0x68d768), then the low-bit
// masks. Nothing linked reads either. The masks are the bits module's own
// (repfiles98 keeps them behind the leading and trailing masks and its
// set-bit-range helper 0x406198 reads them); the eight bytes stay with them
// (an inferred choice: docs/reference/link-layout.md, "Inferred choices").
DATA(0x0068d768) unsigned char g_victorUnidentifiedBytes[8] = { 0, 2, 0, 0, 2, 1, 0, 0 };
// Low-bit masks (1 << n) - 1 for n = 0..8.
DATA(0x0068d770) unsigned char g_victorLowBitMasks[9] = {
    0, 1, 3, 7, 15, 31, 63, 127, 255
};

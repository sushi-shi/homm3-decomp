// onebit.c - Victor's one-bit row helpers (Catenary Systems), the 1993 DOS
// library's module of that name (STORE1BPPBITS_, ALIGN1BPPBITS_). Retail
// links the two after every other Victor function: flipimage's member names
// them after the allocation member's cleanup table has named the eight lock
// members. flipimage and loadpcx call them out of line.
// Store1bppBits_'s final merge follows VC5's period-64 handle state, the
// number of declarations ahead of the two mask tables
// (docs/vc6/victor-library.md, "The declaration count").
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
OD_ADDRESS(0x00741050, 0x84)
void _export WINAPI Store1bppBits_(unsigned char* des,
                                const unsigned char* sbuff, int stx, int bits2mov)
{
    int shift = stx & 7;
    unsigned char mask = g_victorTrailingBits[(shift + bits2mov - 1) & 7];
    unsigned char saved = des[(shift + bits2mov - 1) / 8] & mask;
    *des &= g_victorLeadingBits[shift];
    while (bits2mov > 0) {
        unsigned char bits = *sbuff >> shift;
        bits2mov += shift - 8;
        *des |= bits;
        if (bits2mov <= 0)
            break;
        *++des = *sbuff << (8 - shift);
        bits2mov -= shift;
        ++sbuff;
    }
    *des = (*des & ~mask) | saved;
}

// Complete-only bit-range extraction, paired with Store1bppBits_ by
// flipimage. It left-aligns the source range and clears the trailing bits,
// advancing the destination parameter itself.
VA(0x006047b0, 0x73)  // anchor-caller flipimage + trailing bit-mask table
OD_ADDRESS(0x007410e0, 0x73)
void _export WINAPI Align1bppBits_(unsigned char* dbuff,
                                 const unsigned char* src, int stx, int bits2mov)
{
    unsigned char mask;
    stx &= 7;
    mask = g_victorTrailingBits[(bits2mov - 1) & 7];
    while (bits2mov > 0) {
        *dbuff = *src << stx;
        bits2mov += stx - 8;
        if (bits2mov <= 0)
            break;
        *dbuff |= *++src >> (8 - stx);
        bits2mov -= stx;
        if (bits2mov <= 0)
            break;
        ++dbuff;
    }
    *dbuff &= ~mask;
}

extern unsigned char g_victorLowBitMasks[9];

// No retail body (nothing in the period DLLs calls it directly; /OPT:REF
// drops it). repfiles98 0x406198: sets `count` bits from `offset`, clipped
// to a row of `limit` bits. The name is ours. The bit within the first
// byte is a local of its own: with `offset &= 7` VC5 keeps one register
// for both and the body is 7 bytes short of the archive's.
OD_ADDRESS(0x00741160, 0xa6)
void victorSetBits(int offset, unsigned char* row, int count, int limit)
{
    unsigned char* destination;
    int bit;
    int first;
    int bytes;
    if (offset + count > limit)
        count = limit - offset;
    destination = row + offset / 8;
    bit = offset & 7;
    first = 8 - bit;
    if (first > count)
        first = count;
    *destination |= g_victorLowBitMasks[first] << (8 - bit - first);
    count -= first;
    if (first + bit == 8)
        ++destination;
    bytes = count / 8;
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
void victorClearBits(unsigned char* destination, int offset, int count)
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

// Victor .data behind the BMP member's row factors: the low-bit masks
// (repfiles98 keeps them behind the leading and trailing masks and its
// set-bit-range helper 0x406198 reads them). Nothing linked reads them.
// Low-bit masks (1 << n) - 1 for n = 0..8.
DATA(0x0068d770) unsigned char g_victorLowBitMasks[9] = {
    0, 1, 3, 7, 15, 31, 63, 127, 255
};

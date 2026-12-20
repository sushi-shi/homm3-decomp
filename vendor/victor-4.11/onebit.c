// Victor monochrome row operations.
#include "va.h"

#include <string.h>

#include "victor.h"

// Mask off the bits on either side of an inclusive range.
const unsigned char g_victorLeadingBits[8] =
    { 0, 0x80, 0xc0, 0xe0, 0xf0, 0xf8, 0xfc, 0xfe };
const unsigned char g_victorTrailingBits[8] =
    { 0x7f, 0x3f, 0x1f, 0x0f, 7, 3, 1, 0 };

// Insert left-aligned bits without disturbing neighboring pixels.
// A run of seven bits starting three bits into the destination spans
// two bytes. Dots mark the bits to keep.
//
//   source        abcdefg.
//   destination   ...abcde fg......
void _export WINAPI Store1bppBits_(unsigned char* des,
                                unsigned char* sbuff, int stx, int bits2mov)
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

// Left-align the selected pixels and clear the unused low bits.
void _export WINAPI Align1bppBits_(unsigned char* dbuff,
                                 unsigned char* src, int stx, int bits2mov)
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

// Never called.
// The TIFF decoders give the run writer a start bit, output row, run width
// and row width.
void drawRepBits_(int bitpos, unsigned char* dbuff, int bits2wrt, int bits2unpack)
{
    unsigned char* destination;
    int first, bytes;
    int bit, shift;
    if (bitpos + bits2wrt > bits2unpack)
        bits2wrt = bits2unpack - bitpos;
    destination = dbuff + bitpos / 8;
    bit = bitpos & 7;
    first = 8 - bit;
    if (bits2wrt < first)
        first = bits2wrt;
    shift = 8 - first - bit;
    *destination |= g_victorLowBitMasks[first] << shift;
    bits2wrt -= first;
    if (bit + first == 8)
        ++destination;
    bytes = bits2wrt / 8;
    if (bytes) {
        memset(destination, 0xff, bytes);
        destination += bytes;
        bits2wrt -= bytes * 8;
    }
    if (bits2wrt)
        *destination |= g_victorLowBitMasks[bits2wrt] << (8 - bits2wrt);
}

// Never called.
// Clear an inclusive range of bits for the monochrome resampler.
void victorClearBits(unsigned char* destination, int offset, int count)
{
    int last;
    int shift = offset & 7;
    unsigned char saved, mask;
    last = shift + count - 1;
    mask = g_victorTrailingBits[last & 7];
    saved = destination[last / 8] & mask;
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

// Low-bit masks for the TIFF run writer, (1 << n) - 1 for n = 0..8.
unsigned char g_victorLowBitMasks[9] = {
    0, 1, 3, 7, 15, 31, 63, 127, 255
};

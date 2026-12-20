// Victor monochrome row operations.
//
// Evidence: The 1993 DOS library names STORE1BPPBITS_ and ALIGN1BPPBITS_ in
// ONEBIT.C.
#include "va.h"

#include <string.h>

#include "victor.h"

// Mask off the bits on either side of an inclusive range.
DATA(0x00644120) const unsigned char g_victorLeadingBits[8] =
    { 0, 0x80, 0xc0, 0xe0, 0xf0, 0xf8, 0xfc, 0xfe };
DATA(0x00644128) const unsigned char g_victorTrailingBits[8] =
    { 0x7f, 0x3f, 0x1f, 0x0f, 7, 3, 1, 0 };

// Insert left-aligned bits without disturbing neighboring pixels.
// A run of seven bits starting three bits into the destination spans
// two bytes. Dots mark the bits to keep.
//
//   source        abcdefg.
//   destination   ...abcde fg......
VA(0x00604720, 0x84)  // anchor-caller flipimage + paired bit-mask tables
OD_ADDRESS(0x00741050, 0x84)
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
VA(0x006047b0, 0x73)  // anchor-caller flipimage + trailing bit-mask table
OD_ADDRESS(0x007410e0, 0x73)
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

// Dead in retail (never called; SoD 3.1 /Od 0x741160, unconfirmed in Complete):
// The TIFF decoders give the run writer a start bit, output row, run width
// and row width.
//
// Evidence: VICDEFS.H names all four parameters. Keeping the bit within the
// first byte separate from bitpos preserves the two registers at repfiles98
// 0x406198.
OD_ADDRESS(0x00741160, 0xa6)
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

// Dead in retail (never called; SoD 3.1 /Od 0x741210, unconfirmed in Complete):
// Clear an inclusive range of bits for the monochrome resampler.
//
// Evidence: The name is inferred from repfiles98 0x40624c.
OD_ADDRESS(0x00741210, 0x5b)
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
DATA(0x0068d770) unsigned char g_victorLowBitMasks[9] = {
    0, 1, 3, 7, 15, 31, 63, 127, 255
};

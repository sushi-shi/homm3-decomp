// Reconstructed Victor bit-range helpers (Catenary Systems). The original
// library object name is unknown; this filename is a provisional semantic
// grouping. Retail links the two helpers after every other Victor function:
// flipimage's member names them after the allocation member's cleanup table
// has named the eight lock members. They reproduce retail register
// allocation only in a unit of their own (with the full victor.cpp before
// them VC5 swaps the insertion's final mask registers). flipimage and
// loadpcx call them out of line.
#include "va.h"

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

// The colour-reduction tables follow the bit masks in retail's .rdata
// (0x644130..0x644450) and nothing linked reads them. Retail pulls this
// member last of the lock members' successors, so its .rdata stands behind
// the masks; the tables are written here, behind the two helpers (an inferred
// choice: docs/reference/link-layout.md, "Inferred choices"). Names are invented.
// Three RGB bits (red = 1, green = 2, blue = 4) -> standard VGA color index.
DATA(0x00644130) extern const unsigned char g_victorRgbToVgaIndex[8] = {
    0, 12, 10, 14, 9, 13, 11, 15
};
// 6x6x6 color-cube index -> palette entry, filled from 225 downward.
DATA(0x00644138) extern const unsigned char g_victorColorCubeIndices[216] = {
    225, 224, 223, 222, 221, 220, 219, 218, 217, 216, 215, 214, 213, 212, 211, 210,
    209, 208, 207, 206, 205, 204, 203, 202, 201, 200, 199, 198, 197, 196, 195, 194,
    193, 192, 191, 190, 189, 188, 187, 186, 185, 184, 183, 182, 181, 180, 179, 178,
    177, 176, 175, 174, 173, 172, 171, 170, 169, 168, 167, 166, 165, 164, 163, 162,
    161, 160, 159, 158, 157, 156, 155, 154, 153, 152, 151, 150, 149, 148, 147, 146,
    145, 144, 143, 142, 141, 140, 139, 138, 137, 136, 135, 134, 133, 132, 131, 130,
    129, 128, 127, 126, 125, 124, 123, 122, 121, 120, 119, 118, 117, 116, 115, 114,
    113, 112, 111, 110, 109, 108, 107, 106, 105, 104, 103, 102, 101, 100, 99, 98,
    97, 96, 95, 94, 93, 92, 91, 90, 89, 88, 87, 86, 85, 84, 83, 82,
    81, 80, 79, 78, 77, 76, 75, 74, 73, 72, 71, 70, 69, 68, 67, 66,
    65, 64, 63, 62, 61, 60, 59, 58, 57, 56, 55, 54, 53, 52, 51, 50,
    49, 48, 47, 46, 45, 44, 43, 42, 41, 40, 39, 38, 37, 36, 35, 34,
    33, 32, 31, 30, 29, 28, 27, 26, 25, 24, 23, 22, 21, 20, 19, 18,
    17, 16, 15, 14, 13, 12, 11, 10
};
// 8x8 ordered-dither thresholds on the 51-step cube scale (0..50).
DATA(0x00644210) extern const unsigned char g_victorOrderedDither[64] = {
    0, 38, 9, 47, 2, 40, 11, 50,
    25, 12, 35, 22, 27, 15, 37, 24,
    6, 44, 3, 41, 8, 47, 5, 43,
    31, 19, 28, 15, 34, 21, 31, 18,
    1, 39, 11, 49, 0, 39, 10, 48,
    27, 14, 36, 23, 26, 13, 35, 23,
    7, 46, 4, 43, 7, 45, 3, 42,
    33, 20, 30, 17, 32, 19, 29, 16
};
// Channel byte -> cube level and remainder (x / 51, x % 51).
DATA(0x00644250) extern const unsigned char g_victorDivide51[256] = {
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2,
    2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2,
    2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2,
    2, 2, 2, 2, 2, 2, 2, 2, 2, 3, 3, 3, 3, 3, 3, 3,
    3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3,
    3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3,
    3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 4, 4, 4, 4,
    4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4,
    4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4,
    4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 5
};
DATA(0x00644350) extern const unsigned char g_victorModulo51[256] = {
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15,
    16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31,
    32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47,
    48, 49, 50, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12,
    13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28,
    29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44,
    45, 46, 47, 48, 49, 50, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9,
    10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25,
    26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41,
    42, 43, 44, 45, 46, 47, 48, 49, 50, 0, 1, 2, 3, 4, 5, 6,
    7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22,
    23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38,
    39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 0, 1, 2, 3,
    4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19,
    20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35,
    36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 0
};

// Victor .data behind the TGA member's "Victor Image" literal: eight bytes
// whose role is unknown (copied from retail 0x68d768), then the low-bit
// masks. Nothing linked reads either; same inferred choice as the tables.
DATA(0x0068d768) unsigned char g_victorUnidentifiedBytes[8] = { 0, 2, 0, 0, 2, 1, 0, 0 };
// Low-bit masks (1 << n) - 1 for n = 0..8.
DATA(0x0068d770) unsigned char g_victorLowBitMasks[9] = {
    0, 1, 3, 7, 15, 31, 63, 127, 255
};

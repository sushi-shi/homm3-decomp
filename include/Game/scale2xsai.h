#ifndef HOMM3_SCALE2XSAI_H
#define HOMM3_SCALE2XSAI_H

// What 2xSaI.cpp needs from its program. The file comes from
// VisualBoyAdvance-M 2.1.4 (GPL, never kept in this tree: flake.nix
// fetches it and cmake/2xsai-hd.sed edits it) and includes this header
// in place of its own program's. It gets its integer types, the globals
// its set-up code names, and the colour test and averages of the HD
// edition's "BSA" filters, which the edit puts in.

typedef unsigned char uint8_t;
typedef unsigned short uint16_t;
typedef int int32_t;
typedef unsigned int uint32_t;

// Named by its set-up functions, which the game never calls.
extern int systemColorDepth;
void hq2x_init(unsigned);

// The length of every 24-bit colour (scalers.h, MakeColorLengths).
extern unsigned long* g_colorLengths;

// Two colours count as one when the first one's length lies from 0x5a5a5a
// below the second one's to just under 0x5a5a5a above it, about 15 of
// 255. Colours of other hues but nearly the same length count as one.
inline bool SameColor(uint32_t a, uint32_t b)
{
    return g_colorLengths[a & 0xffffff] - g_colorLengths[b & 0xffffff] + 0x5a5a5aUL
           < 0xb4b4b4UL;
}

// The average of two or four colours, each channel's own bits shifted out
// before adding: the result can be a step darker than the exact one.
inline uint32_t Average2Colors(uint32_t a, uint32_t b)
{
    return ((a >> 1) & 0x7f7f7f) + ((b >> 1) & 0x7f7f7f);
}

inline uint32_t Average4Colors(uint32_t a, uint32_t b, uint32_t c, uint32_t d)
{
    return ((a >> 2) & 0x3f3f3f) + ((b >> 2) & 0x3f3f3f) + ((c >> 2) & 0x3f3f3f)
           + ((d >> 2) & 0x3f3f3f);
}

// width x height pixels from srcPtr, whose rows are srcPitch bytes apart
// and which has one more pixel readable above and left and two below and
// right; each becomes a 2 x 2 block at dstPtr. deltaPtr is not read.
void _2xSaI32(uint8_t* srcPtr, uint32_t srcPitch, uint8_t* deltaPtr, uint8_t* dstPtr,
              uint32_t dstPitch, int width, int height);

#endif

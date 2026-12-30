#ifndef HOMM3_SCALE2XSAI_H
#define HOMM3_SCALE2XSAI_H

#include "fixed_ints.h"
#include "truecolor.h"

// What 2xSaI.cpp needs from its program. The file comes from
// VisualBoyAdvance-M 2.1.4 (GPL, never kept in this tree: flake.nix
// fetches it and cmake/2xsai-hd.sed edits it) and includes this header
// in place of its own program's. It gets its integer types, the globals
// its set-up code names, and the colour test and averages of the HD
// edition's "BSA" filters, which the edit puts in.

typedef u8 uint8_t;
typedef u16 uint16_t;
typedef i32 int32_t;
typedef u32 uint32_t;

// Named by its set-up functions, which the game never calls.
extern i32 systemColorDepth;
void hq2x_init(u32);

// The length of every 24-bit colour (scalers.h, MakeColorLengths).
extern u32* g_colorLengths;

// Two colours count as one when the first one's length lies from this much
// below the second one's to just under this much above it, about 15 of
// 255. Colours of other hues but nearly the same length count as one.
const u32 SAME_COLOR_DISTANCE = 0x5a5a5a;

inline bool SameColor(uint32_t a, uint32_t b)
{
    return g_colorLengths[a & kPixel32ColorMask] - g_colorLengths[b & kPixel32ColorMask]
               + SAME_COLOR_DISTANCE
           < 2 * SAME_COLOR_DISTANCE;
}

// The average of two or four colours, each channel's own bits shifted out
// before adding: the result can be a step darker than the exact one.
inline uint32_t Average2Colors(uint32_t a, uint32_t b)
{
    return HalfPixel32(a) + HalfPixel32(b);
}

inline uint32_t Average4Colors(uint32_t a, uint32_t b, uint32_t c, uint32_t d)
{
    return QuarterPixel32(a) + QuarterPixel32(b) + QuarterPixel32(c) + QuarterPixel32(d);
}

// width x height pixels from srcPtr, whose rows are srcPitch bytes apart
// and which has one more pixel readable above and left and two below and
// right; each becomes a 2 x 2 block at dstPtr. deltaPtr is not read.
void _2xSaI32(uint8_t* srcPtr, uint32_t srcPitch, uint8_t* deltaPtr, uint8_t* dstPtr,
              uint32_t dstPitch, i32 width, i32 height);

#endif

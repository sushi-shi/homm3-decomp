#ifndef HOMM3_SCALERS_H
#define HOMM3_SCALERS_H

#include "platform.h"

// A picture of 32-bit pixels, 0x00RRGGBB: blue in the lowest byte, the
// top byte without meaning. pitch counts pixels from one row to the next.
struct TPixelPlane {
    unsigned long* bits;
    int width;
    int height;
    int pitch;

    unsigned long* Row(int y) const { return bits + y * pitch; }
};

// How a sharpening pass after the bilinear one weighs a pixel against
// the pixels to its right and below it, a + (2a - right - below) * k.
enum ESharpening {
    SHARPEN_NONE,
    // Each term rounded down on its own, k = 1/8, 1/4 and 1/2: the
    // resizable 16-bit window (Graphics.DD.Scaling 1..3).
    SHARPEN_TERMS_EIGHTH,
    SHARPEN_TERMS_QUARTER,
    SHARPEN_TERMS_HALF,
    // The difference scaled by 16 or 32 of 128, rounded down once: the
    // resizable 32-bit window (Graphics.GDI.Scaling 1, 2, 4).
    SHARPEN_SIXTEENTH_OF_128,
    SHARPEN_THIRTYSECOND_OF_128
};

// Each function fills the rectangle out of target, which shows all of
// source scaled to target's size, and reads only the source pixels that
// rectangle needs. Pixels beyond the source's right and bottom edges
// count as black.

// Every target pixel takes the source pixel at its own position times
// the source size over the target size, rounded down.
void ScaleNearest(const TPixelPlane& source, const TPixelPlane& target,
                  const RECT& out);

// Bilinear in 16.16 fixed point, aligned at the top-left corners: target
// x samples source x * ((W * 65536 + 32768) / SW); the top 8 bits of the
// fraction weigh the right and lower neighbours. Then the sharpening.
void ScaleBilinear(const TPixelPlane& source, const TPixelPlane& target,
                   const RECT& out, ESharpening sharpening);

// 1.8 a - 0.2 (left + right + up + down) in 16.16 fixed point, clamped,
// edges repeated: from source into target, both of the same size.
void SharpenFiveTap(const TPixelPlane& source, const TPixelPlane& target,
                    const RECT& out);

#endif

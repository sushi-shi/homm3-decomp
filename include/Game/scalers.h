#ifndef HOMM3_SCALERS_H
#define HOMM3_SCALERS_H

#include "fixed_ints.h"

// A picture of 32-bit pixels, 0x00RRGGBB: blue in the lowest byte, the
// top byte without meaning. pitch counts pixels from one row to the next.
struct TPixelPlane {
    u32* bits;
    i32 width;
    i32 height;
    i32 pitch;

    u32* Row(i32 y) const { return bits + y * pitch; }
};

// All of source at target's size, bilinear in 16.16 fixed point and aligned
// at the top-left corners: the top 8 bits of a place's fraction weigh the
// right and lower neighbours, and each product is rounded down on its own,
// as the HD mod does it. Pixels beyond the right and bottom edges repeat
// the edge.
void ScaleBilinear(const TPixelPlane& source, const TPixelPlane& target);

// A small picture at a smaller size: source is reduced to all of target.
// Each target pixel is the mean of the 4 x 4 source pixels round its
// place, weighed by the cubic B-spline of their distance across and down;
// pixels beyond the edges repeat the edge.
//
//     weight  1/6 .  2/3  . 1/6        distance  0    2/3
//            .  '  |    |  '  .                  1    1/6
//       ____.______|____|______.____             2    0
//          -2     -1  0  1     2
//
// rgb565: both pictures are RGB565 colours widened with zeros, and the
// target's colours stay so.
void ReduceSoftly(const TPixelPlane& source, const TPixelPlane& target,
                  bool rgb565);

// The pixels of a reduced picture, except those along its edges, sharpened
// in place against their four neighbours: a + strength (4 a - left - right
// - up - down), rounded down. The sum is the HD mod's to the last bit, so
// its small pictures come out the same. With rgb565 it counts in that
// format's steps.
void SharpenInside(const TPixelPlane& picture, double strength, bool rgb565);

#endif

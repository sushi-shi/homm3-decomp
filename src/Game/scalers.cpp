#include "platform.h"
#include <math.h>
#include <string.h>
#include <vector>

#include "scalers.h"

#include "includes.h"
#include "truecolor.h"

namespace {
// 16.16 fixed point: places in the source, counted in 65536ths of a pixel.
const i32 FIXED_BITS = 16;
const i32 FIXED_ONE = 1 << FIXED_BITS;
const i32 FIXED_HALF = FIXED_ONE / 2;
const i32 FIXED_FRACTION = FIXED_ONE - 1;

// The bilinear pass weighs with the top bits of a place's fraction.
const i32 WEIGHT_BITS = 8;
const i32 WEIGHT_MASK = (1 << WEIGHT_BITS) - 1;

const i32 HIGHEST_LEVEL = kPixel32ChannelMask;

// Channels of a pixel, blue first, as they lie in memory.
inline i32 Channel(u32 pixel, i32 shift)
{
    return static_cast<i32>((pixel >> shift) & kPixel32ChannelMask);
}

inline u32 Clamp(i32 value)
{
    if (value < 0)
        return 0;
    if (value > HIGHEST_LEVEL)
        return HIGHEST_LEVEL;
    return static_cast<u32>(value);
}

// One channel moved towards another by weight / 256. Both products are
// rounded down apart, so the result can be a step from the exact one either
// way.
inline i32 Mix(i32 from, i32 to, i32 weight)
{
    return from + ((to * weight) >> WEIGHT_BITS) - ((from * weight) >> WEIGHT_BITS);
}

inline u32 SourcePixel(const TPixelPlane& source, i32 x, i32 y)
{
    return source.Row(min(y, source.height - 1))[min(x, source.width - 1)];
}

// The fixed-point step from one target pixel to the next. The last one lies
// half a source pixel further on than an even division would put it, as in
// the HD mod.
inline u32 Step(i32 sourceSize, i32 targetSize)
{
    return (static_cast<u32>(sourceSize) * FIXED_ONE + FIXED_HALF) / targetSize;
}

u32 BilinearPixel(const TPixelPlane& source, u32 sx,
                  u32 sy)
{
    const i32 x = static_cast<i32>(sx >> FIXED_BITS);
    const i32 y = static_cast<i32>(sy >> FIXED_BITS);
    const i32 wx = static_cast<i32>((sx >> (FIXED_BITS - WEIGHT_BITS)) & WEIGHT_MASK);
    const i32 wy = static_cast<i32>((sy >> (FIXED_BITS - WEIGHT_BITS)) & WEIGHT_MASK);
    const u32 a = SourcePixel(source, x, y);
    const u32 b = SourcePixel(source, x + 1, y);
    const u32 c = SourcePixel(source, x, y + 1);
    const u32 d = SourcePixel(source, x + 1, y + 1);
    u32 result = 0;
    for (i32 shift = 0; shift < kPixel32ColorBits; shift += kPixel32ChannelBits) {
        const i32 top = Mix(Channel(a, shift), Channel(b, shift), wx);
        const i32 bottom = Mix(Channel(c, shift), Channel(d, shift), wx);
        result |= static_cast<u32>(Mix(top, bottom, wy)) << shift;
    }
    return result;
}

}

void ScaleBilinear(const TPixelPlane& source, const TPixelPlane& target)
{
    const u32 stepX = Step(source.width, target.width);
    const u32 stepY = Step(source.height, target.height);
    for (i32 y = 0; y < target.height; ++y) {
        u32* to = target.Row(y);
        for (i32 x = 0; x < target.width; ++x)
            to[x] = BilinearPixel(source, x * stepX, y * stepY);
    }
}

namespace {
const i32 SPLINE_ONE = 0x4000;
const i32 SPLINE_TAPS = 4;
const i32 SPLINE_TAPS_BEFORE = 1;

// The bits an RGB565 colour lacks in each channel.
const i32 RED_LACKING = kPixel32ChannelBits - RED_BITS_565;
const i32 GREEN_LACKING = kPixel32ChannelBits - GREEN_BITS_565;
const i32 BLUE_LACKING = kPixel32ChannelBits - BLUE_BITS_565;

// The weight of the source pixels before, at, and one and two after a
// position in 16.16 source pixels, together about SPLINE_ONE: the
// cubic B-spline of the distance (ReduceSoftly), which has one formula up to
// a whole pixel and another up to two.
void SplineWeights(i32 position, i32 weights[SPLINE_TAPS])
{
    const double fraction = (position & FIXED_FRACTION) / static_cast<double>(FIXED_ONE);
    for (i32 i = 0; i < SPLINE_TAPS; ++i) {
        const double distance = fabs(i - SPLINE_TAPS_BEFORE - fraction);
        double weight = 0.0;
        if (distance < 1.0)
            weight = 2.0 / 3.0 - distance * distance + distance * distance * distance / 2.0;
        else if (distance < 2.0)
            weight = (2.0 - distance) * (2.0 - distance) * (2.0 - distance) / 6.0;
        weights[i] = static_cast<i32>(weight * SPLINE_ONE + 0.5);
    }
}

inline i32 Within(i32 value, i32 size)
{
    return value < 0 ? 0 : value >= size ? size - 1 : value;
}

// One more product of a sum. A sum kept in the processor's own registers
// can carry more bits than a double, and a compiler may add in another
// order: writing each product and each sum to memory forbids both, so
// every compiler gets the same number.
inline void AddProduct(volatile double& sum, i32 level, double weight)
{
    volatile double product = level * weight;
    sum = sum + product;
}

// The middle level sharpened against its neighbours by k:
//
//      0     -k      0
//     -k   4k + 1   -k
//      0     -k      0
//
// The HD mod adds the products row by row, from left to right, in doubles,
// and then drops the fraction. Many of the results are whole numbers on
// paper. Whether the sum ends just below one decides the level shown, and
// with it the order of the sum.
i32 SharpenedLevel(i32 up, i32 left, i32 middle, i32 right, i32 down, i32 most,
                   double neighbourWeight, double middleWeight)
{
    volatile double sum = 0.0;
    AddProduct(sum, up, neighbourWeight);
    AddProduct(sum, left, neighbourWeight);
    AddProduct(sum, middle, middleWeight);
    AddProduct(sum, right, neighbourWeight);
    AddProduct(sum, down, neighbourWeight);
    const double total = sum;
    if (total <= 0.0)
        return 0;
    if (total >= most)
        return most;
    return static_cast<i32>(total);
}
}

void ReduceSoftly(const TPixelPlane& source, const TPixelPlane& target,
                  bool rgb565)
{
    // Blue first.
    const i32 lacking[kColorChannels] = {
        rgb565 ? BLUE_LACKING : 0, rgb565 ? GREEN_LACKING : 0, rgb565 ? RED_LACKING : 0
    };
    const i32 stepX = (source.width << FIXED_BITS) / target.width;
    const i32 stepY = (source.height << FIXED_BITS) / target.height;
    i32 x;
    i32 y;
    i32 channel;

    for (y = 0; y < target.height; ++y) {
        const i32 positionY = FIXED_HALF + y * stepY;
        i32 down[SPLINE_TAPS];
        SplineWeights(positionY, down);
        for (x = 0; x < target.width; ++x) {
            const i32 positionX = FIXED_HALF + x * stepX;
            i32 across[SPLINE_TAPS];
            SplineWeights(positionX, across);
            i32 sums[kColorChannels] = { 0, 0, 0 };
            for (i32 row = 0; row < SPLINE_TAPS; ++row) {
                const u32* from = source.Row(
                    Within((positionY >> FIXED_BITS) + row - SPLINE_TAPS_BEFORE, source.height));
                for (i32 column = 0; column < SPLINE_TAPS; ++column) {
                    const u32 pixel = from[Within(
                        (positionX >> FIXED_BITS) + column - SPLINE_TAPS_BEFORE, source.width)];
                    const i32 weight = across[column] * down[row] / SPLINE_ONE;
                    for (channel = 0; channel < kColorChannels; ++channel)
                        sums[channel] += Channel(pixel, channel * kPixel32ChannelBits) * weight;
                }
            }
            u32 result = 0;
            for (channel = 0; channel < kColorChannels; ++channel) {
                const u32 level = Clamp((sums[channel] + SPLINE_ONE / 2) / SPLINE_ONE);
                result |= ((level >> lacking[channel]) << lacking[channel])
                          << (channel * kPixel32ChannelBits);
            }
            target.Row(y)[x] = result;
        }
    }
}

void SharpenInside(const TPixelPlane& picture, double strength, bool rgb565)
{
    const i32 lacking[kColorChannels] = {
        rgb565 ? BLUE_LACKING : 0, rgb565 ? GREEN_LACKING : 0, rgb565 ? RED_LACKING : 0
    };
    // 4 k + 1, as drawn at SharpenedLevel.
    volatile double middleWeight = strength * 4.0;
    middleWeight = middleWeight + 1.0;
    // The two rows still to be read before they were sharpened.
    std::vector<u32> above(picture.Row(0), picture.Row(0) + picture.width);
    std::vector<u32> current(picture.width);
    for (i32 y = 1; y < picture.height - 1; ++y) {
        u32* to = picture.Row(y);
        const u32* below = picture.Row(y + 1);
        memcpy(&current[0], to, picture.width * sizeof(u32));
        for (i32 x = 1; x < picture.width - 1; ++x) {
            u32 result = 0;
            for (i32 channel = 0; channel < kColorChannels; ++channel) {
                const i32 shift = channel * kPixel32ChannelBits;
                const i32 drop = lacking[channel];
                const i32 level = SharpenedLevel(
                    Channel(above[x], shift) >> drop, Channel(current[x - 1], shift) >> drop,
                    Channel(current[x], shift) >> drop, Channel(current[x + 1], shift) >> drop,
                    Channel(below[x], shift) >> drop, HIGHEST_LEVEL >> drop, -strength,
                    middleWeight);
                result |= static_cast<u32>(level << drop) << shift;
            }
            to[x] = result;
        }
        above.swap(current);
    }
}

#include "platform.h"
#include <math.h>
#include <process.h>
#include <stdlib.h>
#include <string.h>
#include <vector>

#include "scalers.h"

#include "truecolor.h"
#ifdef HOMM3_HAS_2XSAI
#include "scale2xsai.h"

i32 systemColorDepth = kPixel32Bits;
i32 RGB_LOW_BITS_MASK = 0;
void hq2x_init(u32)
{
}
#endif

u32* g_colorLengths = NULL;

namespace {
// 16.16 fixed point: places in the source, counted in 65536ths of a pixel,
// and the weights of SharpenFiveTap.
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

// The fixed-point step from one target pixel to the next.
inline u32 Step(i32 sourceSize, i32 targetSize, EScaleStep step)
{
    const u32 size = static_cast<u32>(sourceSize) * FIXED_ONE;
    return (step == STEP_HALF_PIXEL_MORE ? size + FIXED_HALF : size) / targetSize;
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

// a + (2a - right - below) * k, clamped.
i32 Sharpened(i32 a, i32 right, i32 below, ESharpening sharpening)
{
    switch (sharpening) {
    case SHARPEN_TERMS_EIGHTH:
        return a + (a >> 2) - (below >> 3) - (right >> 3);
    case SHARPEN_TERMS_QUARTER:
        return a + (a >> 1) - (below >> 2) - (right >> 2);
    case SHARPEN_TERMS_HALF:
        return a + a - (below >> 1) - (right >> 1);
    default:
        return a;
    }
}
}

void ScaleNearest(const TPixelPlane& source, const TPixelPlane& target,
                  const RECT& out)
{
    for (i32 y = out.top; y < out.bottom; ++y) {
        const u32* from = source.Row(y * source.height / target.height);
        u32* to = target.Row(y);
        for (i32 x = out.left; x < out.right; ++x)
            to[x] = from[x * source.width / target.width];
    }
}

void ScaleBilinear(const TPixelPlane& source, const TPixelPlane& target,
                   const RECT& out, ESharpening sharpening, EScaleStep step)
{
    const u32 stepX = Step(source.width, target.width, step);
    const u32 stepY = Step(source.height, target.height, step);
    if (sharpening == SHARPEN_NONE) {
        for (i32 y = out.top; y < out.bottom; ++y) {
            u32* to = target.Row(y);
            for (i32 x = out.left; x < out.right; ++x)
                to[x] = BilinearPixel(source, x * stepX, y * stepY);
        }
        return;
    }

    // Each pixel is sharpened against the unsharpened pixels to its right
    // and below it, so one more row and column are interpolated, past the
    // picture's own last ones too.
    const i32 width = out.right - out.left + 1;
    u32* const rows = static_cast<u32*>(malloc(width * 2 * sizeof(u32)));
    if (!rows)
        return;
    u32* above = rows;
    u32* below = rows + width;
    for (i32 first = 0; first < width; ++first)
        above[first] = BilinearPixel(source, (out.left + first) * stepX, out.top * stepY);
    for (i32 y = out.top; y < out.bottom; ++y) {
        for (i32 next = 0; next < width; ++next)
            below[next] = BilinearPixel(source, (out.left + next) * stepX, (y + 1) * stepY);
        u32* to = target.Row(y) + out.left;
        for (i32 i = 0; i < width - 1; ++i) {
            u32 result = 0;
            for (i32 shift = 0; shift < kPixel32ColorBits; shift += kPixel32ChannelBits) {
                const i32 value = Sharpened(Channel(above[i], shift),
                                            Channel(above[i + 1], shift),
                                            Channel(below[i], shift), sharpening);
                result |= Clamp(value) << shift;
            }
            to[i] = result;
        }
        u32* swap = above;
        above = below;
        below = swap;
    }
    free(rows);
}

void SharpenFiveTap(const TPixelPlane& source, const TPixelPlane& target,
                    const RECT& out, ESharpening sharpening)
{
    const i32 NEIGHBOUR = sharpening == SHARPEN_CROSS_QUARTER ? FIXED_ONE / 4 : FIXED_ONE / 5;
    const i32 CENTRE = FIXED_ONE + 4 * NEIGHBOUR;
    for (i32 y = out.top; y < out.bottom; ++y) {
        const u32* row = source.Row(y);
        const u32* up = source.Row(y > 0 ? y - 1 : y);
        const u32* down = source.Row(y + 1 < source.height ? y + 1 : y);
        u32* to = target.Row(y);
        for (i32 x = out.left; x < out.right; ++x) {
            const i32 left = x > 0 ? x - 1 : x;
            const i32 right = x + 1 < source.width ? x + 1 : x;
            u32 result = 0;
            for (i32 shift = 0; shift < kPixel32ColorBits; shift += kPixel32ChannelBits) {
                const i32 around = Channel(row[left], shift) + Channel(row[right], shift)
                                   + Channel(up[x], shift) + Channel(down[x], shift);
                const i32 value = (Channel(row[x], shift) * CENTRE - around * NEIGHBOUR)
                                  >> FIXED_BITS;
                result |= Clamp(value) << shift;
            }
            to[x] = result;
        }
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

bool Have2xSaI()
{
#ifdef HOMM3_HAS_2XSAI
    return true;
#else
    return false;
#endif
}

void Scale2xSaI(const TPixelPlane& source, const TPixelPlane& target,
                const RECT& blocks)
{
#ifdef HOMM3_HAS_2XSAI
    // A copy of the blocks' pixels with more columns and rows before and
    // after them, the edges repeated.
    const i32 MARGIN_BEFORE = 1;
    const i32 MARGIN_AFTER = 2;
    const i32 MARGINS = MARGIN_BEFORE + MARGIN_AFTER;
    // The side of the block of target pixels a source pixel becomes.
    const i32 BLOCK = 2;
    const i32 width = blocks.right - blocks.left;
    const i32 height = blocks.bottom - blocks.top;
    if (width <= 0 || height <= 0)
        return;
    const i32 copyWidth = width + MARGINS;
    u32* const copy = static_cast<u32*>(
        malloc(static_cast<size_t>(copyWidth) * (height + MARGINS) * sizeof(u32)));
    if (!copy)
        return;
    for (i32 row = 0; row < height + MARGINS; ++row) {
        i32 y = blocks.top + row - MARGIN_BEFORE;
        if (y < 0)
            y = 0;
        if (y >= source.height)
            y = source.height - 1;
        const u32* from = source.Row(y);
        u32* to = copy + row * copyWidth;
        for (i32 column = 0; column < copyWidth; ++column) {
            i32 x = blocks.left + column - MARGIN_BEFORE;
            if (x < 0)
                x = 0;
            if (x >= source.width)
                x = source.width - 1;
            to[column] = from[x] & kPixel32ColorMask;
        }
    }
    _2xSaI32(reinterpret_cast<uint8_t*>(copy + MARGIN_BEFORE * copyWidth + MARGIN_BEFORE),
             copyWidth * sizeof(u32), NULL,
             reinterpret_cast<uint8_t*>(target.Row(blocks.top * BLOCK) + blocks.left * BLOCK),
             target.pitch * sizeof(u32), width, height);
    free(copy);
#else
    (void)source;
    (void)target;
    (void)blocks;
#endif
}

// A partial sum, stored so that every compiler adds in the order written.
static inline double Stored(double value)
{
    volatile double stored = value;
    return stored;
}

// A grey's length is its level times 394758, and greys 15 levels apart
// differ by exactly the most that 2xSaI takes for one colour. So the last
// bit of each sum, its order and the fraction dropped at the end decide what
// becomes of the soft edges of grey letters; they are the HD edition's.
static void FillColorLengths(const TPixelPlane& table, const RECT& out)
{
    // The weights of the luma (scalers.h). Green's is 1 - 0.0593 - 0.2627 as
    // doubles subtract it, which is not 0.678.
    const double RED = 0.2627;
    const double BLUE = 0.0593;
    const double GREEN = 0.67799999999999994;
    // (0.5 / (1 - 0.0593))^2 and (0.5 / (1 - 0.2627))^2.
    const double BLUE_DIFFERENCE = 0.2825125340358388;
    const double RED_DIFFERENCE = 0.4598874316977486;
    const double LENGTH_OF_LEVEL = 394758.0;
    for (i32 y = out.top; y < out.bottom; ++y) {
        u32* to = table.Row(y);
        for (i32 x = out.left; x < out.right; ++x) {
            const u32 color = static_cast<u32>(y) * table.pitch + x;
            const double red = static_cast<double>(RedOfPixel32(color));
            const double green = static_cast<double>(GreenOfPixel32(color));
            const double blue = static_cast<double>(BlueOfPixel32(color));
            const double luma
                = Stored(Stored(green * GREEN + red * RED) + blue * BLUE);
            const double blueDifference = blue - luma;
            const double redDifference = red - luma;
            const double length = sqrt(
                Stored(Stored(blueDifference * blueDifference * BLUE_DIFFERENCE + luma * luma)
                       + redDifference * redDifference * RED_DIFFERENCE));
            to[x] = static_cast<u32>(length * LENGTH_OF_LEVEL);
        }
    }
}

bool MakeColorLengths(TScalerThreads& threads)
{
    if (g_colorLengths)
        return true;
    const i32 SIDE = 4096;
    const i32 MINIMUM_ROWS = 256;
    u32* table = static_cast<u32*>(
        VirtualAlloc(NULL, SIDE * SIDE * sizeof(u32), MEM_COMMIT | MEM_RESERVE,
                     PAGE_READWRITE));
    if (!table)
        return false;
    TScalePass pass;
    memset(&pass, 0, sizeof(pass));
    pass.kernel = TScalePass::KERNEL_COLOR_LENGTHS;
    pass.target.bits = table;
    pass.target.width = SIDE;
    pass.target.height = SIDE;
    pass.target.pitch = SIDE;
    RECT all = {0, 0, SIDE, SIDE};
    threads.Run(pass, all, MINIMUM_ROWS);
    g_colorLengths = table;
    return true;
}

void TScalePass::Run(const RECT& out) const
{
    switch (kernel) {
    case KERNEL_NEAREST:
        ScaleNearest(source, target, out);
        break;
    case KERNEL_BILINEAR:
        ScaleBilinear(source, target, out, sharpening, step);
        break;
    case KERNEL_FIVE_TAP:
        SharpenFiveTap(source, target, out, sharpening);
        break;
    case KERNEL_2XSAI:
        Scale2xSaI(source, target, out);
        break;
    case KERNEL_COLOR_LENGTHS:
        FillColorLengths(target, out);
        break;
    }
}

TScalerThreads::TScalerThreads() : m_workers(0), m_pass(NULL), m_stopping(false)
{
}

TScalerThreads::~TScalerThreads()
{
    Stop();
}

void TScalerThreads::Start(i32 threads)
{
    Stop();
    m_stopping = false;
    for (i32 i = 0; i < threads - 1 && i < MAX_WORKERS; ++i) {
        TWorker& worker = m_worker[m_workers];
        worker.owner = this;
        worker.start = CreateEventA(NULL, FALSE, FALSE, NULL);
        worker.done = CreateEventA(NULL, FALSE, FALSE, NULL);
        u32 id;
        worker.thread = worker.start && worker.done
            ? reinterpret_cast<HANDLE>(_beginthreadex(NULL, 0, WorkerMain, &worker, 0, &id))
            : NULL;
        if (!worker.thread) {
            if (worker.start)
                CloseHandle(worker.start);
            if (worker.done)
                CloseHandle(worker.done);
            break;
        }
        ++m_workers;
    }
}

void TScalerThreads::Stop()
{
    m_stopping = true;
    for (i32 i = 0; i < m_workers; ++i)
        SetEvent(m_worker[i].start);
    for (i32 j = 0; j < m_workers; ++j) {
        WaitForSingleObject(m_worker[j].thread, INFINITE);
        CloseHandle(m_worker[j].thread);
        CloseHandle(m_worker[j].start);
        CloseHandle(m_worker[j].done);
    }
    m_workers = 0;
}

unsigned __stdcall TScalerThreads::WorkerMain(void* parameter)
{
    TWorker& worker = *static_cast<TWorker*>(parameter);
    for (;;) {
        WaitForSingleObject(worker.start, INFINITE);
        if (worker.owner->m_stopping)
            return 0;
        worker.owner->m_pass->Run(worker.band);
        SetEvent(worker.done);
    }
}

void TScalerThreads::Run(const TScalePass& pass, const RECT& out, i32 minimumRows)
{
    const i32 rows = out.bottom - out.top;
    if (rows <= 0 || out.right <= out.left)
        return;
    i32 bands = m_workers + 1;
    if (minimumRows < 1)
        minimumRows = 1;
    if (bands > rows / minimumRows)
        bands = rows / minimumRows;
    if (bands <= 1) {
        pass.Run(out);
        return;
    }
    m_pass = &pass;
    HANDLE done[MAX_WORKERS];
    for (i32 i = 0; i < bands - 1; ++i) {
        TWorker& worker = m_worker[i];
        worker.band = out;
        worker.band.top = out.top + rows * i / bands;
        worker.band.bottom = out.top + rows * (i + 1) / bands;
        done[i] = worker.done;
        SetEvent(worker.start);
    }
    RECT last = out;
    last.top = out.top + rows * (bands - 1) / bands;
    pass.Run(last);
    WaitForMultipleObjects(bands - 1, done, TRUE, INFINITE);
}

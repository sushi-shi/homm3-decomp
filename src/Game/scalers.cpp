#include "platform.h"
#include <math.h>
#include <process.h>
#include <stdlib.h>
#include <string.h>

#include "scalers.h"

#ifdef HOMM3_HAS_2XSAI
#include "scale2xsai.h"

int systemColorDepth = 32;
int RGB_LOW_BITS_MASK = 0;
void hq2x_init(unsigned)
{
}
#endif

unsigned long* g_colorLengths = NULL;

namespace {
// Channels of a pixel, blue first, as they lie in memory.
inline int Channel(unsigned long pixel, int shift)
{
    return static_cast<int>((pixel >> shift) & 0xff);
}

inline unsigned long Clamp(int value)
{
    if (value < 0)
        return 0;
    if (value > 255)
        return 255;
    return static_cast<unsigned long>(value);
}

// One channel moved towards another by weight / 256, rounded down.
inline int Mix(int from, int to, int weight)
{
    return from + (((to - from) * weight) >> 8);
}

inline unsigned long SourcePixel(const TPixelPlane& source, int x, int y)
{
    if (x >= source.width || y >= source.height)
        return 0;
    return source.Row(y)[x];
}

// The fixed-point step from one target pixel to the next.
inline unsigned long Step(int sourceSize, int targetSize)
{
    return (static_cast<unsigned long>(sourceSize) * 65536 + 32768) / targetSize;
}

unsigned long BilinearPixel(const TPixelPlane& source, unsigned long sx,
                            unsigned long sy)
{
    const int x = static_cast<int>(sx >> 16);
    const int y = static_cast<int>(sy >> 16);
    const int wx = static_cast<int>((sx >> 8) & 0xff);
    const int wy = static_cast<int>((sy >> 8) & 0xff);
    const unsigned long a = SourcePixel(source, x, y);
    const unsigned long b = SourcePixel(source, x + 1, y);
    const unsigned long c = SourcePixel(source, x, y + 1);
    const unsigned long d = SourcePixel(source, x + 1, y + 1);
    unsigned long result = 0;
    for (int shift = 0; shift < 24; shift += 8) {
        const int top = Mix(Channel(a, shift), Channel(b, shift), wx);
        const int bottom = Mix(Channel(c, shift), Channel(d, shift), wx);
        result |= static_cast<unsigned long>(Mix(top, bottom, wy)) << shift;
    }
    return result;
}

// a + (2a - right - below) * k, clamped.
int Sharpened(int a, int right, int below, ESharpening sharpening)
{
    switch (sharpening) {
    case SHARPEN_TERMS_EIGHTH:
        return a + (a >> 2) - (below >> 3) - (right >> 3);
    case SHARPEN_TERMS_QUARTER:
        return a + (a >> 1) - (below >> 2) - (right >> 2);
    case SHARPEN_TERMS_HALF:
        return a + a - (below >> 1) - (right >> 1);
    case SHARPEN_SIXTEENTH_OF_128:
        return a + (((2 * a - right - below) * 16) >> 7);
    case SHARPEN_THIRTYSECOND_OF_128:
        return a + (((2 * a - right - below) * 32) >> 7);
    default:
        return a;
    }
}
}

void ScaleNearest(const TPixelPlane& source, const TPixelPlane& target,
                  const RECT& out)
{
    for (int y = out.top; y < out.bottom; ++y) {
        const unsigned long* from = source.Row(y * source.height / target.height);
        unsigned long* to = target.Row(y);
        for (int x = out.left; x < out.right; ++x)
            to[x] = from[x * source.width / target.width];
    }
}

void ScaleBilinear(const TPixelPlane& source, const TPixelPlane& target,
                   const RECT& out, ESharpening sharpening)
{
    const unsigned long stepX = Step(source.width, target.width);
    const unsigned long stepY = Step(source.height, target.height);
    if (sharpening == SHARPEN_NONE) {
        for (int y = out.top; y < out.bottom; ++y) {
            unsigned long* to = target.Row(y);
            for (int x = out.left; x < out.right; ++x)
                to[x] = BilinearPixel(source, x * stepX, y * stepY);
        }
        return;
    }

    // Each pixel is sharpened against the unsharpened pixels to its right
    // and below it, so one more row and column are interpolated.
    const int width = out.right - out.left + 1;
    unsigned long* const rows = static_cast<unsigned long*>(malloc(width * 2 * sizeof(unsigned long)));
    if (!rows)
        return;
    unsigned long* above = rows;
    unsigned long* below = rows + width;
    for (int first = 0; first < width; ++first)
        above[first] = BilinearPixel(source, (out.left + first) * stepX, out.top * stepY);
    for (int y = out.top; y < out.bottom; ++y) {
        for (int next = 0; next < width; ++next)
            below[next] = BilinearPixel(source, (out.left + next) * stepX, (y + 1) * stepY);
        unsigned long* to = target.Row(y) + out.left;
        for (int i = 0; i < width - 1; ++i) {
            unsigned long result = 0;
            for (int shift = 0; shift < 24; shift += 8) {
                const int value = Sharpened(Channel(above[i], shift),
                                            Channel(above[i + 1], shift),
                                            Channel(below[i], shift), sharpening);
                result |= Clamp(value) << shift;
            }
            to[i] = result;
        }
        unsigned long* swap = above;
        above = below;
        below = swap;
    }
    free(rows);
}

void SharpenFiveTap(const TPixelPlane& source, const TPixelPlane& target,
                    const RECT& out)
{
    const int CENTRE = 0x1cccc;
    const int NEIGHBOUR = 0x3333;
    for (int y = out.top; y < out.bottom; ++y) {
        const unsigned long* row = source.Row(y);
        const unsigned long* up = source.Row(y > 0 ? y - 1 : y);
        const unsigned long* down = source.Row(y + 1 < source.height ? y + 1 : y);
        unsigned long* to = target.Row(y);
        for (int x = out.left; x < out.right; ++x) {
            const int left = x > 0 ? x - 1 : x;
            const int right = x + 1 < source.width ? x + 1 : x;
            unsigned long result = 0;
            for (int shift = 0; shift < 24; shift += 8) {
                const int around = Channel(row[left], shift) + Channel(row[right], shift)
                                   + Channel(up[x], shift) + Channel(down[x], shift);
                const int value = (Channel(row[x], shift) * CENTRE - around * NEIGHBOUR) >> 16;
                result |= Clamp(value) << shift;
            }
            to[x] = result;
        }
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
    // A copy of the blocks' pixels with one more column and row before
    // them and two after, the edges repeated.
    const int width = blocks.right - blocks.left;
    const int height = blocks.bottom - blocks.top;
    if (width <= 0 || height <= 0)
        return;
    const int copyWidth = width + 3;
    unsigned long* const copy = static_cast<unsigned long*>(
        malloc(static_cast<size_t>(copyWidth) * (height + 3) * sizeof(unsigned long)));
    if (!copy)
        return;
    for (int row = 0; row < height + 3; ++row) {
        int y = blocks.top + row - 1;
        if (y < 0)
            y = 0;
        if (y >= source.height)
            y = source.height - 1;
        const unsigned long* from = source.Row(y);
        unsigned long* to = copy + row * copyWidth;
        for (int column = 0; column < copyWidth; ++column) {
            int x = blocks.left + column - 1;
            if (x < 0)
                x = 0;
            if (x >= source.width)
                x = source.width - 1;
            to[column] = from[x] & 0xffffff;
        }
    }
    _2xSaI32(reinterpret_cast<uint8_t*>(copy + copyWidth + 1), copyWidth * 4, NULL,
             reinterpret_cast<uint8_t*>(target.Row(blocks.top * 2) + blocks.left * 2),
             target.pitch * 4, width, height);
    free(copy);
#else
    (void)source;
    (void)target;
    (void)blocks;
#endif
}

namespace {
// x87 rounding: to nearest, halves to even.
long RoundToEven(double value)
{
    double rounded = floor(value + 0.5);
    if (rounded - value == 0.5 && fmod(rounded, 2.0) != 0.0)
        rounded -= 1.0;
    return static_cast<long>(rounded);
}
}

static void FillColorLengths(const TPixelPlane& table, const RECT& out)
{
    // (0.5 / (1 - 0.0593))^2 and (0.5 / (1 - 0.2627))^2.
    const double BLUE_DIFFERENCE = 0.2825125340358388;
    const double RED_DIFFERENCE = 0.4598874316977486;
    for (int y = out.top; y < out.bottom; ++y) {
        unsigned long* to = table.Row(y);
        for (int x = out.left; x < out.right; ++x) {
            const unsigned long color = static_cast<unsigned long>(y) * table.pitch + x;
            const double red = static_cast<double>((color >> 16) & 0xff);
            const double green = static_cast<double>((color >> 8) & 0xff);
            const double blue = static_cast<double>(color & 0xff);
            const double luma = blue * 0.0593 + red * 0.2627 + green * 0.678;
            const double blueDifference = blue - luma;
            const double redDifference = red - luma;
            const double length = sqrt(redDifference * redDifference * RED_DIFFERENCE
                                       + luma * luma
                                       + blueDifference * blueDifference * BLUE_DIFFERENCE);
            to[x] = static_cast<unsigned long>(RoundToEven(length * 394758.0));
        }
    }
}

bool MakeColorLengths(TScalerThreads& threads)
{
    if (g_colorLengths)
        return true;
    const int SIDE = 4096;
    unsigned long* table = static_cast<unsigned long*>(
        VirtualAlloc(NULL, SIDE * SIDE * sizeof(unsigned long), MEM_COMMIT | MEM_RESERVE,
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
    threads.Run(pass, all, 256);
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
        ScaleBilinear(source, target, out, sharpening);
        break;
    case KERNEL_FIVE_TAP:
        SharpenFiveTap(source, target, out);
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

void TScalerThreads::Start(int threads)
{
    Stop();
    m_stopping = false;
    for (int i = 0; i < threads - 1 && i < MAX_WORKERS; ++i) {
        TWorker& worker = m_worker[m_workers];
        worker.owner = this;
        worker.start = CreateEventA(NULL, FALSE, FALSE, NULL);
        worker.done = CreateEventA(NULL, FALSE, FALSE, NULL);
        unsigned id;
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
    for (int i = 0; i < m_workers; ++i)
        SetEvent(m_worker[i].start);
    for (int j = 0; j < m_workers; ++j) {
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

void TScalerThreads::Run(const TScalePass& pass, const RECT& out, int minimumRows)
{
    const int rows = out.bottom - out.top;
    if (rows <= 0 || out.right <= out.left)
        return;
    int bands = m_workers + 1;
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
    for (int i = 0; i < bands - 1; ++i) {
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

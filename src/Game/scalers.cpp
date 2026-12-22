#include "platform.h"
#include <process.h>
#include <stdlib.h>

#include "scalers.h"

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

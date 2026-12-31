// The watch over see-through drawing (drawprobe.h).
#include "drawprobe.h"

#include <algorithm>

#include "bitmap16.h"
#include "includes.h"

namespace draw_probe {
namespace {

// What the last see-through operation left on a pixel, and whose it was.
struct Mark {
    Mark() : object(0), epoch(0), x(0), y(0), result(0) {}

    uintptr_t object;
    u32 epoch;
    i32 x, y;
    u32 result;
};

// Where the watched pixels begin, of either format of the screen (truecolor.h).
const u8* g_pixels = NULL;
i32 g_width = 0;
i32 g_height = 0;
TReporter g_report = NULL;
std::vector<Mark> g_marks;
u32 g_epoch = 1;
i32 g_paused = 0;

const u8* bytesOf(TScreenPixels pixels)
{
    return reinterpret_cast<const u8*>(pixels.As16());
}

// The color of a watched pixel, without the byte that means nothing.
u32 colorAt(size_t at)
{
    if (TrueColorScreen())
        return reinterpret_cast<const TPixel32*>(g_pixels)[at] & kPixel32ColorMask;
    return reinterpret_cast<const TPixel16*>(g_pixels)[at];
}

u32 halved(u32 pixel)
{
    if (TrueColorScreen())
        return HalfPixel32(pixel);
    return (pixel >> 1)
        & ((Bitmap16Bit::red_mask & Bitmap16Bit::red_mask >> 1)
           | (Bitmap16Bit::green_mask & Bitmap16Bit::green_mask >> 1)
           | (Bitmap16Bit::blue_mask & Bitmap16Bit::blue_mask >> 1));
}

bool shadowed(u32 before, u32 after)
{
    return after == halved(before)
        || after == halved(before) + halved(halved(before));
}

}

void watch(TScreenPixels pixels, i32 width, i32 height, TReporter report)
{
    if (g_pixels == bytesOf(pixels) && g_width == width && g_height == height)
        return;
    g_pixels = bytesOf(pixels);
    g_width = width;
    g_height = height;
    g_report = report;
    g_marks.assign(static_cast<size_t>(width) * height, Mark());
}

void shown() { ++g_epoch; }

void forget() { std::fill(g_marks.begin(), g_marks.end(), Mark()); }

void pause(bool paused) { g_paused += paused ? 1 : -1; }

SeeThrough::SeeThrough(const char* operation, TKind kind, const void* object, i32 x, i32 y,
                       TScreenPixels destination, i32 pitch, i32 left, i32 top,
                       i32 width, i32 height, i32 clipWidth, i32 clipHeight)
    : m_operation(operation), m_kind(kind),
      m_object(object ? reinterpret_cast<uintptr_t>(object)
                      : static_cast<uintptr_t>(width) << 16 | height),
      m_x(x), m_y(y), m_left(0), m_top(0), m_width(0), m_height(0)
{
    const u8* const first = bytesOf(destination);
    if (!g_pixels || g_paused || first < g_pixels
        || first >= g_pixels + static_cast<ptrdiff_t>(pitch) * g_height
        || pitch != g_width * ScreenPixelSize())
        return;
    // The destination may be a window on the watched bitmap.
    const i32 corner = static_cast<i32>((first - g_pixels) / ScreenPixelSize());
    const i32 originX = corner % g_width;
    const i32 originY = corner / g_width;
    const i32 right = min(left + width, clipWidth);
    const i32 bottom = min(top + height, clipHeight);
    m_left = originX + max(left, 0);
    m_top = originY + max(top, 0);
    m_width = min(originX + right, g_width) - m_left;
    m_height = min(originY + bottom, g_height) - m_top;
    m_x += originX;
    m_y += originY;
    if (m_width <= 0 || m_height <= 0) {
        m_width = m_height = 0;
        return;
    }
    m_before.resize(static_cast<size_t>(m_width) * m_height);
    for (i32 row = 0; row < m_height; ++row)
        for (i32 column = 0; column < m_width; ++column)
            m_before[static_cast<size_t>(row) * m_width + column] =
                colorAt(static_cast<size_t>(m_top + row) * g_width + m_left + column);
}

SeeThrough::~SeeThrough()
{
    i32 repeated = 0;
    i32 changed = 0;
    i32 left = g_width, top = g_height, right = -1, bottom = -1;
    for (i32 row = 0; row < m_height; ++row) {
        for (i32 column = 0; column < m_width; ++column) {
            const size_t at =
                static_cast<size_t>(m_top + row) * g_width + m_left + column;
            const u32 before =
                m_before[static_cast<size_t>(row) * m_width + column];
            const u32 after = colorAt(at);
            if (before == after || (m_kind != PROBE_BLEND && !shadowed(before, after)))
                continue;
            ++changed;
            Mark& mark = g_marks[at];
            // Two stacks of one creature may shade a pixel in one frame.
            // The same stack may not, nor either of them in the next.
            if (mark.object == m_object && mark.result == before
                && (mark.epoch != g_epoch
                    || (m_kind != PROBE_MAP_SHADOW && mark.x == m_x && mark.y == m_y))) {
                ++repeated;
                left = min(left, m_left + column);
                right = max(right, m_left + column);
                top = min(top, m_top + row);
                bottom = max(bottom, m_top + row);
            }
            mark.object = m_object;
            mark.epoch = g_epoch;
            mark.x = m_x;
            mark.y = m_y;
            mark.result = after;
        }
    }
    // A restored pixel can have the shaded colour by chance.
    if (repeated >= 8 && repeated * 20 >= changed)
        g_report(m_operation, repeated, left, top, right, bottom);
}

}

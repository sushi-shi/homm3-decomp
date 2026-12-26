// The watch over see-through drawing, in builds that set
// HOMM3_REDRAW_CHECKS (drawprobe.h).
#include "drawprobe.h"

#include <algorithm>

#include "bitmap16.h"

namespace draw_probe {
namespace {

// What the last see-through operation left on a pixel, and whose it was.
struct Mark {
    std::uintptr_t object = 0;
    u32 epoch = 0;
    i32 x = 0, y = 0;
    u16 result = 0;
};

const u16* g_pixels = nullptr;
i32 g_width = 0;
i32 g_height = 0;
TReporter g_report = nullptr;
std::vector<Mark> g_marks;
u32 g_epoch = 1;
i32 g_paused = 0;

u16 halved(u16 pixel)
{
    return static_cast<u16>(
        (pixel >> 1)
        & ((Bitmap16Bit::red_mask & Bitmap16Bit::red_mask >> 1)
           | (Bitmap16Bit::green_mask & Bitmap16Bit::green_mask >> 1)
           | (Bitmap16Bit::blue_mask & Bitmap16Bit::blue_mask >> 1)));
}

bool shadowed(u16 before, u16 after)
{
    return after == halved(before)
        || after == static_cast<u16>(halved(before) + halved(halved(before)));
}

}

void watch(const u16* pixels, i32 width, i32 height, TReporter report)
{
    if (g_pixels == pixels && g_width == width && g_height == height)
        return;
    g_pixels = pixels;
    g_width = width;
    g_height = height;
    g_report = report;
    g_marks.assign(static_cast<std::size_t>(width) * height, Mark());
}

void shown() { ++g_epoch; }

void forget() { std::fill(g_marks.begin(), g_marks.end(), Mark()); }

void pause(bool paused) { g_paused += paused ? 1 : -1; }

SeeThrough::SeeThrough(const char* operation, TKind kind, const void* object, i32 x, i32 y,
                       const u16* destination, i32 pitch, i32 left, i32 top,
                       i32 width, i32 height, i32 clipWidth, i32 clipHeight)
    : m_operation(operation), m_kind(kind),
      m_object(object ? reinterpret_cast<std::uintptr_t>(object)
                      : static_cast<std::uintptr_t>(width) << 16 | height), m_x(x), m_y(y), m_left(0), m_top(0),
      m_width(0), m_height(0)
{
    if (!g_pixels || g_paused || destination < g_pixels
        || destination >= g_pixels + static_cast<std::ptrdiff_t>(g_width) * g_height
        || pitch != g_width * 2)
        return;
    // The destination may be a window on the watched bitmap.
    const i32 corner = static_cast<i32>(destination - g_pixels);
    const i32 originX = corner % g_width;
    const i32 originY = corner / g_width;
    const i32 right = std::min(left + width, clipWidth);
    const i32 bottom = std::min(top + height, clipHeight);
    m_left = originX + std::max(left, 0);
    m_top = originY + std::max(top, 0);
    m_width = std::min(originX + right, g_width) - m_left;
    m_height = std::min(originY + bottom, g_height) - m_top;
    m_x += originX;
    m_y += originY;
    if (m_width <= 0 || m_height <= 0) {
        m_width = m_height = 0;
        return;
    }
    m_before.resize(static_cast<std::size_t>(m_width) * m_height);
    for (i32 row = 0; row < m_height; ++row)
        std::copy_n(g_pixels + static_cast<std::ptrdiff_t>(m_top + row) * g_width + m_left,
                    m_width, m_before.begin() + static_cast<std::ptrdiff_t>(row) * m_width);
}

SeeThrough::~SeeThrough()
{
    i32 repeated = 0;
    i32 changed = 0;
    i32 left = g_width, top = g_height, right = -1, bottom = -1;
    for (i32 row = 0; row < m_height; ++row) {
        for (i32 column = 0; column < m_width; ++column) {
            const std::size_t at =
                static_cast<std::size_t>(m_top + row) * g_width + m_left + column;
            const u16 before =
                m_before[static_cast<std::size_t>(row) * m_width + column];
            const u16 after = g_pixels[at];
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
                left = std::min(left, m_left + column);
                right = std::max(right, m_left + column);
                top = std::min(top, m_top + row);
                bottom = std::max(bottom, m_top + row);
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

// The watch over see-through drawing; POSIX build only (drawprobe.h).
#include "drawprobe.h"

#include <algorithm>

#include "bitmap16.h"

namespace draw_probe {
namespace {

// What the last see-through operation left on a pixel, and whose it was.
struct Mark {
    std::uintptr_t object = 0;
    unsigned epoch = 0;
    int x = 0, y = 0;
    unsigned short result = 0;
};

const unsigned short* g_pixels = nullptr;
int g_width = 0;
int g_height = 0;
TReporter g_report = nullptr;
std::vector<Mark> g_marks;
unsigned g_epoch = 1;
int g_paused = 0;

unsigned short halved(unsigned short pixel)
{
    return static_cast<unsigned short>(
        (pixel >> 1)
        & ((Bitmap16Bit::red_mask & Bitmap16Bit::red_mask >> 1)
           | (Bitmap16Bit::green_mask & Bitmap16Bit::green_mask >> 1)
           | (Bitmap16Bit::blue_mask & Bitmap16Bit::blue_mask >> 1)));
}

bool shadowed(unsigned short before, unsigned short after)
{
    return after == halved(before)
        || after == static_cast<unsigned short>(halved(before) + halved(halved(before)));
}

}

void watch(const unsigned short* pixels, int width, int height, TReporter report)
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

SeeThrough::SeeThrough(const char* operation, TKind kind, const void* object, int x, int y,
                       const unsigned short* destination, int pitch, int left, int top,
                       int width, int height, int clipWidth, int clipHeight)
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
    const int corner = static_cast<int>(destination - g_pixels);
    const int originX = corner % g_width;
    const int originY = corner / g_width;
    const int right = std::min(left + width, clipWidth);
    const int bottom = std::min(top + height, clipHeight);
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
    for (int row = 0; row < m_height; ++row)
        std::copy_n(g_pixels + static_cast<std::ptrdiff_t>(m_top + row) * g_width + m_left,
                    m_width, m_before.begin() + static_cast<std::ptrdiff_t>(row) * m_width);
}

SeeThrough::~SeeThrough()
{
    int repeated = 0;
    int changed = 0;
    int left = g_width, top = g_height, right = -1, bottom = -1;
    for (int row = 0; row < m_height; ++row) {
        for (int column = 0; column < m_width; ++column) {
            const std::size_t at =
                static_cast<std::size_t>(m_top + row) * g_width + m_left + column;
            const unsigned short before =
                m_before[static_cast<std::size_t>(row) * m_width + column];
            const unsigned short after = g_pixels[at];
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

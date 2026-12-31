// The game's surfaces (include/Platform/Surface.h) in memory. Every pixel
// has the screen's format; the front buffer is the window's screen, and a
// change to it is presented when the game next asks for input and finds
// none.
#include "Platform/Surface.h"

#include "Host.h"
#include "Trace.h"
#include "Window.h"

#include <algorithm>
#include <cstdint>
#include <vector>

namespace platform {

struct SurfaceState {
    bool screen = false;
    i32 width = 0;
    i32 height = 0;
    std::vector<std::uint32_t> memory;
    bool keyed = false;
    std::uint32_t key = 0;

    void* pixels() { return screen ? window::screen() : memory.data(); }
    // A row as pixels of 16 or 32 bits.
    template <typename Pixel> Pixel* row(i32 y)
    {
        return reinterpret_cast<Pixel*>(static_cast<char*>(pixels()) + y * pitch());
    }
    i32 pitch() const { return screen ? window::screenPitch() : width * window::pixelSize(); }
    // A change of the screen, all of it or the part given.
    void changed() const { changed({ 0, 0, width, height }); }
    void changed(const RECT& part) const
    {
        if (!screen)
            return;
        window::markDirty();
        trace::event("draw %d %d %d %d 0", static_cast<i32>(part.left),
                     static_cast<i32>(part.top), static_cast<i32>(part.right),
                     static_cast<i32>(part.bottom));
    }
};

namespace {

// Nearest-pixel scaling, as the original's copies had it.
template <typename Pixel>
void stretch(SurfaceState& to, const RECT& toRect, SurfaceState& from, const RECT& fromRect)
{
    i32 toWidth = toRect.right - toRect.left;
    i32 toHeight = toRect.bottom - toRect.top;
    i32 fromWidth = fromRect.right - fromRect.left;
    i32 fromHeight = fromRect.bottom - fromRect.top;
    if (toWidth <= 0 || toHeight <= 0 || fromWidth <= 0 || fromHeight <= 0)
        return;
    for (i32 y = 0; y < toHeight; ++y) {
        i32 outY = toRect.top + y;
        i32 inY = fromRect.top + y * fromHeight / toHeight;
        if (outY < 0 || outY >= to.height || inY < 0 || inY >= from.height)
            continue;
        for (i32 x = 0; x < toWidth; ++x) {
            i32 outX = toRect.left + x;
            i32 inX = fromRect.left + x * fromWidth / toWidth;
            if (outX >= 0 && outX < to.width && inX >= 0 && inX < from.width)
                to.row<Pixel>(outY)[outX] = from.row<Pixel>(inY)[inX];
        }
    }
}

// Moves both rectangles in step until each lies inside its surface.
void clip(RECT& to, const SurfaceState& toSurface, RECT& from, const SurfaceState& fromSurface)
{
    i32 shift = std::max({ -to.left, -from.left, 0 });
    to.left += shift;
    from.left += shift;
    shift = std::max({ -to.top, -from.top, 0 });
    to.top += shift;
    from.top += shift;
    shift = std::max({ to.right - toSurface.width, from.right - fromSurface.width, 0 });
    to.right -= shift;
    from.right -= shift;
    shift = std::max({ to.bottom - toSurface.height, from.bottom - fromSurface.height, 0 });
    to.bottom -= shift;
    from.bottom -= shift;
}

// Two rectangles of one size, each inside its surface. The unused byte of
// a 32-bit pixel is no part of its color.
template <typename Pixel>
void copy(SurfaceState& to, const RECT& target, SurfaceState& from, const RECT& source, bool keyed)
{
    const Pixel mask = static_cast<Pixel>(0x00ffffff);
    const Pixel key = static_cast<Pixel>(from.key & mask);
    const i32 width = target.right - target.left;
    for (i32 y = 0; y < target.bottom - target.top; ++y) {
        Pixel* out = to.row<Pixel>(target.top + y) + target.left;
        const Pixel* in = from.row<Pixel>(source.top + y) + source.left;
        if (!keyed) {
            std::copy_n(in, std::max(width, 0), out);
            continue;
        }
        for (i32 x = 0; x < width; ++x) {
            if ((in[x] & mask) != key)
                out[x] = in[x];
        }
    }
}

template <typename Pixel>
void fill(SurfaceState& surface, u32 color)
{
    for (i32 y = 0; y < surface.height; ++y)
        std::fill_n(surface.row<Pixel>(y), surface.width, static_cast<Pixel>(color));
}

}

Surface openScreen(ColorMasks* masks)
{
    const ScreenFormat& format = window::format();
    if (format.trueColor)
        *masks = { 0xff0000, 0x00ff00, 0x0000ff };
    else
        *masks = { 0xf800, 0x07e0, 0x001f };
    Surface surface = new SurfaceState;
    surface->screen = true;
    surface->width = format.width;
    surface->height = format.height;
    return surface;
}

Surface createSurface(i32 width, i32 height)
{
    Surface surface = new SurfaceState;
    surface->width = width;
    surface->height = height;
    surface->memory.assign((static_cast<std::size_t>(surface->pitch()) * height + 3) / 4, 0);
    return surface;
}

void releaseSurface(Surface surface)
{
    delete surface;
}

void setTransparentColor(Surface surface, u32 color)
{
    surface->keyed = true;
    surface->key = color;
}

SurfacePixels surfacePixels(Surface surface)
{
    return { surface->width, surface->height, surface->pitch(), surface->pixels() };
}

void blitSurface(Surface to, const RECT& toRect, Surface from, const RECT& fromRect, bool keyed)
{
    if (isRectEmpty(&fromRect))
        return;
    if (to->screen)
        window::presentStanding();
    if (toRect.right - toRect.left != fromRect.right - fromRect.left
        || toRect.bottom - toRect.top != fromRect.bottom - fromRect.top) {
        if (keyed)
            host::report("blit", "a scaled copy with a transparent color");
        if (window::format().trueColor)
            stretch<std::uint32_t>(*to, toRect, *from, fromRect);
        else
            stretch<std::uint16_t>(*to, toRect, *from, fromRect);
        to->changed(toRect);
        return;
    }
    RECT target = toRect;
    RECT source = fromRect;
    clip(target, *to, source, *from);
    keyed = keyed && from->keyed;
    if (window::format().trueColor)
        copy<std::uint32_t>(*to, target, *from, source, keyed);
    else
        copy<std::uint16_t>(*to, target, *from, source, keyed);
    to->changed(target);
}

void fillSurface(Surface surface, u32 color)
{
    if (window::format().trueColor)
        fill<std::uint32_t>(*surface, color);
    else
        fill<std::uint16_t>(*surface, color);
    surface->changed();
}

}

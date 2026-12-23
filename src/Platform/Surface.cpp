// The game's surfaces (include/Platform/Surface.h) in memory. Every pixel
// is 5:6:5 RGB; the front buffer is the window's screen, and a change to
// it is presented at the next idle message pump.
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
    long width = 0;
    long height = 0;
    std::vector<std::uint16_t> memory;
    bool keyed = false;
    std::uint16_t key = 0;

    std::uint16_t* row(long y)
    {
        std::uint16_t* pixels = screen ? window::screen() : memory.data();
        return reinterpret_cast<std::uint16_t*>(reinterpret_cast<char*>(pixels) + y * pitch());
    }
    long pitch() const { return screen ? window::screenPitch() : width * 2; }
    // A change of the screen, all of it or the part given.
    void changed() const { changed({ 0, 0, width, height }); }
    void changed(const RECT& part) const
    {
        if (!screen)
            return;
        window::markDirty();
        trace::event("draw %ld %ld %ld %ld 0", static_cast<long>(part.left),
                     static_cast<long>(part.top), static_cast<long>(part.right),
                     static_cast<long>(part.bottom));
    }
};

namespace {

// Nearest-pixel scaling, which DirectDraw's emulation does too.
void stretch(SurfaceState& to, const RECT& toRect, SurfaceState& from, const RECT& fromRect)
{
    long toWidth = toRect.right - toRect.left;
    long toHeight = toRect.bottom - toRect.top;
    long fromWidth = fromRect.right - fromRect.left;
    long fromHeight = fromRect.bottom - fromRect.top;
    if (toWidth <= 0 || toHeight <= 0 || fromWidth <= 0 || fromHeight <= 0)
        return;
    for (long y = 0; y < toHeight; ++y) {
        long outY = toRect.top + y;
        long inY = fromRect.top + y * fromHeight / toHeight;
        if (outY < 0 || outY >= to.height || inY < 0 || inY >= from.height)
            continue;
        for (long x = 0; x < toWidth; ++x) {
            long outX = toRect.left + x;
            long inX = fromRect.left + x * fromWidth / toWidth;
            if (outX >= 0 && outX < to.width && inX >= 0 && inX < from.width)
                to.row(outY)[outX] = from.row(inY)[inX];
        }
    }
}

// Moves both rectangles in step until each lies inside its surface.
void clip(RECT& to, const SurfaceState& toSurface, RECT& from, const SurfaceState& fromSurface)
{
    long shift = std::max({ -to.left, -from.left, 0l });
    to.left += shift;
    from.left += shift;
    shift = std::max({ -to.top, -from.top, 0l });
    to.top += shift;
    from.top += shift;
    shift = std::max({ to.right - toSurface.width, from.right - fromSurface.width, 0l });
    to.right -= shift;
    from.right -= shift;
    shift = std::max({ to.bottom - toSurface.height, from.bottom - fromSurface.height, 0l });
    to.bottom -= shift;
    from.bottom -= shift;
}

}

Surface openScreen(bool fullScreen, ColorMasks* masks)
{
    window::setFullscreen(fullScreen);
    masks->red = window::kRedMask;
    masks->green = window::kGreenMask;
    masks->blue = window::kBlueMask;
    Surface surface = new SurfaceState;
    surface->screen = true;
    surface->width = window::kWidth;
    surface->height = window::kHeight;
    return surface;
}

void closeScreen()
{
    window::setFullscreen(false);
}

Surface createSurface(int width, int height)
{
    Surface surface = new SurfaceState;
    surface->width = width;
    surface->height = height;
    surface->memory.assign(static_cast<std::size_t>(width) * height, 0);
    return surface;
}

void releaseSurface(Surface surface)
{
    delete surface;
}

void setTransparentColor(Surface surface, unsigned color)
{
    surface->keyed = true;
    surface->key = static_cast<std::uint16_t>(color);
}

long lockSurface(Surface surface, SurfacePixels* pixels)
{
    pixels->width = surface->width;
    pixels->height = surface->height;
    pixels->pitch = surface->pitch();
    pixels->pixels = surface->row(0);
    return 0;
}

long unlockSurface(Surface surface)
{
    surface->changed();
    return 0;
}

long blitSurface(Surface to, const RECT& toRect, Surface from, const RECT& fromRect,
                 unsigned long flags)
{
    if (flags & ~static_cast<unsigned long>(blitWait | blitKeyed))
        host::report("blit", "flags 0x%lx", flags);
    if (to->screen)
        window::presentStanding();
    if (toRect.right - toRect.left != fromRect.right - fromRect.left
        || toRect.bottom - toRect.top != fromRect.bottom - fromRect.top) {
        if (flags & blitKeyed)
            host::report("blit", "a scaled copy with a transparent color");
        stretch(*to, toRect, *from, fromRect);
        to->changed(toRect);
        return 0;
    }
    RECT target = toRect;
    RECT source = fromRect;
    clip(target, *to, source, *from);
    bool keyed = (flags & blitKeyed) && from->keyed;
    for (long y = 0; y < target.bottom - target.top; ++y) {
        std::uint16_t* out = to->row(target.top + y) + target.left;
        const std::uint16_t* in = from->row(source.top + y) + source.left;
        for (long x = 0; x < target.right - target.left; ++x) {
            if (!keyed || in[x] != from->key)
                out[x] = in[x];
        }
    }
    to->changed(target);
    return 0;
}

void fillSurface(Surface surface, unsigned color)
{
    for (long y = 0; y < surface->height; ++y)
        std::fill_n(surface->row(y), surface->width, static_cast<std::uint16_t>(color));
    surface->changed();
}

void surfaceSize(Surface surface, long* width, long* height)
{
    *width = surface->width;
    *height = surface->height;
}

}

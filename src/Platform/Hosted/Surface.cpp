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
    i32 width = 0;
    i32 height = 0;
    std::vector<std::uint16_t> memory;
    bool keyed = false;
    std::uint16_t key = 0;

    std::uint16_t* row(i32 y)
    {
        std::uint16_t* pixels = screen ? window::screen() : memory.data();
        return reinterpret_cast<std::uint16_t*>(reinterpret_cast<char*>(pixels) + y * pitch());
    }
    i32 pitch() const { return screen ? window::screenPitch() : width * 2; }
    // A change of the screen, all of it or the part given.
    // The screen changes its width with the display.
    void measure()
    {
        if (screen)
            width = window::width();
    }
    void changed() const { changed({ 0, 0, width, height }); }
    void changed(const RECT& part) const
    {
        if (!screen)
            return;
        window::markDirty((part.right - part.left) * (part.bottom - part.top));
        trace::event("draw %d %d %d %d 0", static_cast<i32>(part.left),
                     static_cast<i32>(part.top), static_cast<i32>(part.right),
                     static_cast<i32>(part.bottom));
    }
};

namespace {

// Nearest-pixel scaling, which DirectDraw's emulation does too.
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
                to.row(outY)[outX] = from.row(inY)[inX];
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

}

Surface openScreen(const ScreenSetup& setup, ColorMasks* masks)
{
    window::setFullscreen(setup.fullScreen);
    masks->red = window::kRedMask;
    masks->green = window::kGreenMask;
    masks->blue = window::kBlueMask;
    Surface surface = new SurfaceState;
    surface->screen = true;
    surface->width = window::width();
    surface->height = window::kHeight;
    return surface;
}

void closeScreen()
{
    window::setFullscreen(false);
}

Surface createSurface(i32 width, i32 height)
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

void setTransparentColor(Surface surface, u32 color)
{
    surface->keyed = true;
    surface->key = static_cast<std::uint16_t>(color);
}

i32 lockSurface(Surface surface, SurfacePixels* pixels)
{
    surface->measure();
    pixels->width = surface->width;
    pixels->height = surface->height;
    pixels->pitch = surface->pitch();
    pixels->pixels = surface->row(0);
    return 0;
}

i32 unlockSurface(Surface surface)
{
    surface->changed();
    return 0;
}

i32 blitSurface(Surface to, const RECT& toRect, Surface from, const RECT& fromRect,
                u32 flags)
{
    if (flags & ~static_cast<u32>(blitWait | blitKeyed))
        host::report("blit", "flags 0x%x", flags);
    to->measure();
    from->measure();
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
    for (i32 y = 0; y < target.bottom - target.top; ++y) {
        std::uint16_t* out = to->row(target.top + y) + target.left;
        const std::uint16_t* in = from->row(source.top + y) + source.left;
        for (i32 x = 0; x < target.right - target.left; ++x) {
            if (!keyed || in[x] != from->key)
                out[x] = in[x];
        }
    }
    to->changed(target);
    return 0;
}

void fillSurface(Surface surface, u32 color)
{
    surface->measure();
    for (i32 y = 0; y < surface->height; ++y)
        std::fill_n(surface->row(y), surface->width, static_cast<std::uint16_t>(color));
    surface->changed();
}

void surfaceSize(Surface surface, i32* width, i32* height)
{
    surface->measure();
    *width = surface->width;
    *height = surface->height;
}

}

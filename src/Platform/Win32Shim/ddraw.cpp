// Temporary: DirectDraw over memory. Every surface is 5:6:5 RGB; the
// primary surface is the platform window's screen, and a blit to it is
// presented at the next idle message pump.
#define NOMINMAX
#include <ddraw.h>

#include "../Host.h"
#include "../Trace.h"
#include "../Window.h"

#include <algorithm>
#include <cstdint>
#include <vector>

namespace {

// The game changed this part of its screen; the next pump shows it.
void changed(const RECT& rect)
{
    platform::window::markDirty();
    platform::trace::event("draw %ld %ld %ld %ld 0", static_cast<long>(rect.left),
                           static_cast<long>(rect.top), static_cast<long>(rect.right),
                           static_cast<long>(rect.bottom));
}

void describeFormat(DDPIXELFORMAT& format)
{
    memset(&format, 0, sizeof(format));
    format.dwSize = sizeof(format);
    format.dwFlags = DDPF_RGB;
    format.dwRGBBitCount = 16;
    format.dwRBitMask = platform::window::kRedMask;
    format.dwGBitMask = platform::window::kGreenMask;
    format.dwBBitMask = platform::window::kBlueMask;
}

struct Clipper final : IDirectDrawClipper {
    ULONG Release() override
    {
        delete this;
        return 0;
    }
    HRESULT SetHWnd(DWORD, HWND) override { return DD_OK; }
};

struct Surface final : IDirectDrawSurface {
    bool primary = false;
    int width = 0;
    int height = 0;
    std::vector<std::uint16_t> memory;
    bool keyed = false;
    std::uint16_t key = 0;

    std::uint16_t* pixels()
    {
        return primary ? platform::window::screen() : memory.data();
    }
    int pitch() const { return primary ? platform::window::screenPitch() : width * 2; }
    std::uint16_t* row(int y) { return reinterpret_cast<std::uint16_t*>(
        reinterpret_cast<char*>(pixels()) + y * pitch()); }

    void describe(DDSURFACEDESC& description)
    {
        DWORD size = description.dwSize;
        memset(&description, 0, sizeof(description));
        description.dwSize = size ? size : sizeof(description);
        description.dwFlags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT | DDSD_PITCH | DDSD_PIXELFORMAT;
        description.dwWidth = width;
        description.dwHeight = height;
        description.lPitch = pitch();
        description.lpSurface = pixels();
        description.ddsCaps.dwCaps = primary ? DDSCAPS_PRIMARYSURFACE
                                             : DDSCAPS_OFFSCREENPLAIN | DDSCAPS_SYSTEMMEMORY;
        describeFormat(description.ddpfPixelFormat);
    }

    ULONG Release() override
    {
        delete this;
        return 0;
    }

    HRESULT Lock(LPRECT rect, LPDDSURFACEDESC description, DWORD, HANDLE) override
    {
        describe(*description);
        if (rect)
            description->lpSurface = row(rect->top) + rect->left;
        return DD_OK;
    }

    HRESULT Unlock(LPVOID) override
    {
        if (primary)
            changed({ 0, 0, width, height });
        return DD_OK;
    }

    HRESULT GetSurfaceDesc(LPDDSURFACEDESC description) override
    {
        describe(*description);
        return DD_OK;
    }

    HRESULT GetPixelFormat(LPDDPIXELFORMAT format) override
    {
        describeFormat(*format);
        return DD_OK;
    }

    HRESULT SetColorKey(DWORD, LPDDCOLORKEY colorKey) override
    {
        keyed = colorKey != nullptr;
        if (colorKey)
            key = static_cast<std::uint16_t>(colorKey->dwColorSpaceLowValue);
        return DD_OK;
    }

    HRESULT SetClipper(IDirectDrawClipper*) override { return DD_OK; }
    HRESULT IsLost() override { return DD_OK; }
    HRESULT Restore() override { return DD_OK; }

    // Copies between rectangles of the same size, clipped to both
    // surfaces as the primary surface's clipper and the game's own
    // rectangles keep them. A fill paints the destination.
    HRESULT Blt(LPRECT destination, IDirectDrawSurface* sourceSurface, LPRECT sourceRect,
                DWORD flags, LPDDBLTFX effects) override
    {
        if (primary)
            platform::window::presentStanding();
        RECT to = destination ? *destination : RECT { 0, 0, width, height };
        if (flags & DDBLT_COLORFILL) {
            if (!effects) {
                platform::host::report("Blt", "a fill without a colour");
                return DDERR_INVALIDPARAMS;
            }
            clip(to, width, height);
            for (LONG y = to.top; y < to.bottom; ++y) {
                std::uint16_t* line = row(y);
                for (LONG x = to.left; x < to.right; ++x)
                    line[x] = static_cast<std::uint16_t>(effects->dwFillColor);
            }
            if (primary)
                changed(to);
            return DD_OK;
        }
        Surface* source = static_cast<Surface*>(sourceSurface);
        if (!source || (flags & ~(DDBLT_WAIT | DDBLT_KEYSRC))) {
            platform::host::report("Blt", "flags 0x%lx", static_cast<unsigned long>(flags));
            return DDERR_INVALIDPARAMS;
        }
        RECT from = sourceRect ? *sourceRect : RECT { 0, 0, source->width, source->height };
        if (to.right - to.left != from.right - from.left
            || to.bottom - to.top != from.bottom - from.top)
            return stretch(to, *source, from);
        // Move both rectangles in step until each lies inside its surface.
        LONG shift;
        if ((shift = std::max<LONG>(-to.left, -from.left)) > 0) {
            to.left += shift;
            from.left += shift;
        }
        if ((shift = std::max<LONG>(-to.top, -from.top)) > 0) {
            to.top += shift;
            from.top += shift;
        }
        if ((shift = std::max<LONG>(to.right - width, from.right - source->width)) > 0) {
            to.right -= shift;
            from.right -= shift;
        }
        if ((shift = std::max<LONG>(to.bottom - height, from.bottom - source->height)) > 0) {
            to.bottom -= shift;
            from.bottom -= shift;
        }
        bool useKey = (flags & DDBLT_KEYSRC) && source->keyed;
        for (LONG y = 0; y < to.bottom - to.top; ++y) {
            std::uint16_t* out = row(to.top + y) + to.left;
            const std::uint16_t* in = source->row(from.top + y) + from.left;
            for (LONG x = 0; x < to.right - to.left; ++x) {
                if (!useKey || in[x] != source->key)
                    out[x] = in[x];
            }
        }
        if (primary)
            changed(to);
        return DD_OK;
    }

    static void clip(RECT& rect, int width, int height)
    {
        rect.left = std::max<LONG>(rect.left, 0);
        rect.top = std::max<LONG>(rect.top, 0);
        rect.right = std::min<LONG>(rect.right, width);
        rect.bottom = std::min<LONG>(rect.bottom, height);
    }

    // Nearest-pixel scaling, which DirectDraw's emulation does too.
    HRESULT stretch(RECT to, Surface& source, RECT from)
    {
        LONG toWidth = to.right - to.left;
        LONG toHeight = to.bottom - to.top;
        LONG fromWidth = from.right - from.left;
        LONG fromHeight = from.bottom - from.top;
        if (toWidth <= 0 || toHeight <= 0 || fromWidth <= 0 || fromHeight <= 0)
            return DD_OK;
        for (LONG y = 0; y < toHeight; ++y) {
            LONG outY = to.top + y;
            LONG inY = from.top + y * fromHeight / toHeight;
            if (outY < 0 || outY >= height || inY < 0 || inY >= source.height)
                continue;
            for (LONG x = 0; x < toWidth; ++x) {
                LONG outX = to.left + x;
                LONG inX = from.left + x * fromWidth / toWidth;
                if (outX >= 0 && outX < width && inX >= 0 && inX < source.width)
                    row(outY)[outX] = source.row(inY)[inX];
            }
        }
        if (primary)
            changed(to);
        return DD_OK;
    }
};

struct DirectDraw final : IDirectDraw {
    ULONG Release() override
    {
        delete this;
        return 0;
    }

    HRESULT CreateClipper(DWORD, IDirectDrawClipper** clipper, void*) override
    {
        *clipper = new Clipper;
        return DD_OK;
    }

    HRESULT CreateSurface(LPDDSURFACEDESC description, IDirectDrawSurface** result,
                          void*) override
    {
        Surface* surface = new Surface;
        if (description->ddsCaps.dwCaps & DDSCAPS_PRIMARYSURFACE) {
            surface->primary = true;
            surface->width = platform::window::kWidth;
            surface->height = platform::window::kHeight;
        } else {
            surface->width = static_cast<int>(description->dwWidth);
            surface->height = static_cast<int>(description->dwHeight);
            surface->memory.assign(static_cast<std::size_t>(surface->width) * surface->height, 0);
        }
        *result = surface;
        return DD_OK;
    }

    HRESULT SetCooperativeLevel(HWND, DWORD flags) override
    {
        platform::window::setFullscreen((flags & DDSCL_FULLSCREEN) != 0);
        return DD_OK;
    }

    HRESULT SetDisplayMode(DWORD, DWORD, DWORD) override { return DD_OK; }
    HRESULT RestoreDisplayMode() override { return DD_OK; }
};

}

HRESULT DirectDrawCreate(GUID*, IDirectDraw** directDraw, void*)
{
    *directDraw = new DirectDraw;
    return DD_OK;
}

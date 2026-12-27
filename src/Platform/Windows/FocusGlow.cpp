#include "FocusGlow.h"

#include "../Hosted/Focus.h"
#include "Platform/Window.h"
#include "SurfaceState.h"

#include <algorithm>
#include <cstring>
#include <mutex>

namespace platform {
namespace {

std::recursive_mutex s_mutex;

// The light's place in the window, and as large as it or larger: what the game
// drew there, and the same with the light.
struct Glow {
    bool shown = false;
    focus::Area area = { 0, 0, 0, 0 };
    i32 width = 0;
    i32 height = 0;
    Surface under = nullptr;
    Surface lit = nullptr;
};
Glow s_glow;

RECT inSurface()
{
    const focus::Area& area = s_glow.area;
    return { 0, 0, area.right - area.left, area.bottom - area.top };
}

// The window may have moved since, with its picture.
RECT onDisplay()
{
    const ScreenPoint origin = windowOrigin(displayWindow());
    RECT rect = inSurface();
    OffsetRect(&rect, origin.x + s_glow.area.left, origin.y + s_glow.area.top);
    return rect;
}

HRESULT copy(IDirectDrawSurface* to, RECT toRect, IDirectDrawSurface* from, RECT fromRect,
             DWORD options = DDBLT_WAIT)
{
    return to->Blt(&toRect, from, &fromRect, options, NULL);
}

// The light is drawn for these pixels only. On others there is none.
bool hasRightPixels(IDirectDrawSurface* display)
{
    DDPIXELFORMAT format = { sizeof(DDPIXELFORMAT) };
    return display->GetPixelFormat(&format) == DD_OK && format.dwRGBBitCount == 16
        && format.dwGBitMask == 0x07e0 && format.dwRBitMask == 0xf800;
}

bool makeRoom(i32 width, i32 height)
{
    if (s_glow.under && width <= s_glow.width && height <= s_glow.height)
        return true;
    closeFocusGlow();
    s_glow.width = std::max(width, s_glow.width);
    s_glow.height = std::max(height, s_glow.height);
    s_glow.under = createSurface(s_glow.width, s_glow.height);
    s_glow.lit = createSurface(s_glow.width, s_glow.height);
    return s_glow.under->directDraw && s_glow.lit->directDraw;
}

void drawGlow()
{
    SurfacePixels under;
    SurfacePixels lit;
    if (lockSurface(s_glow.under, &under) != DD_OK)
        return;
    if (lockSurface(s_glow.lit, &lit) != DD_OK) {
        unlockSurface(s_glow.under);
        return;
    }
    const RECT size = inSurface();
    const i32 toPitch = lit.pitch / static_cast<i32>(sizeof(u16));
    const i32 fromPitch = under.pitch / static_cast<i32>(sizeof(u16));
    for (i32 y = 0; y < size.bottom; ++y)
        std::memcpy(lit.pixels + y * toPitch, under.pixels + y * fromPitch, size.right * sizeof(u16));
    focus::drawFrame(lit.pixels, toPitch, s_glow.area);
    unlockSurface(s_glow.lit);
    unlockSurface(s_glow.under);
    copy(displaySurface(), onDisplay(), s_glow.lit->directDraw, size);
}

void hide()
{
    if (s_glow.shown && displaySurface())
        copy(displaySurface(), onDisplay(), s_glow.under->directDraw, inSurface());
    s_glow.shown = false;
}

void show()
{
    IDirectDrawSurface* display = displaySurface();
    if (!display || !hasRightPixels(display))
        return;
    const focus::Area area = focus::frameArea();
    if (area.left >= area.right || area.top >= area.bottom
        || !makeRoom(area.right - area.left, area.bottom - area.top))
        return;
    s_glow.area = area;
    // It fails while a part of the window is outside the desktop.
    s_glow.shown = copy(s_glow.under->directDraw, inSurface(), display, onDisplay()) == DD_OK;
    if (s_glow.shown)
        drawGlow();
}

}

void showFocusGlow(bool changed)
{
    const std::lock_guard<std::recursive_mutex> lock(s_mutex);
    if (!changed && s_glow.shown == focus::hasFrame())
        return;
    hide();
    if (focus::hasFrame())
        show();
}

void forgetFocusGlow()
{
    const std::lock_guard<std::recursive_mutex> lock(s_mutex);
    s_glow.shown = false;
}

void closeFocusGlow()
{
    const std::lock_guard<std::recursive_mutex> lock(s_mutex);
    s_glow.shown = false;
    for (Surface* surface : { &s_glow.under, &s_glow.lit }) {
        if (*surface)
            releaseSurface(*surface);
        *surface = nullptr;
    }
}

GlowGuard::GlowGuard(bool concerned)
    : m_concerned(concerned)
{
    if (!concerned)
        return;
    s_mutex.lock();
    // The game draws after a window has closed: its light goes first.
    if (s_glow.shown && onWindowThread(displayWindow()) && focus::dropOldFrame())
        hide();
}

GlowGuard::~GlowGuard()
{
    if (m_concerned)
        s_mutex.unlock();
}

void GlowGuard::wrote(const RECT& written, IDirectDrawSurface* from, const RECT& fromRect, DWORD options)
{
    const RECT box = onDisplay();
    RECT common;
    if (!s_glow.shown || !IntersectRect(&common, &box, &written))
        return;
    RECT source = common;
    OffsetRect(&source, fromRect.left - written.left, fromRect.top - written.top);
    RECT place = common;
    OffsetRect(&place, -box.left, -box.top);
    copy(s_glow.under->directDraw, place, from, source, options);
    drawGlow();
}

void GlowGuard::read(IDirectDrawSurface* to, const RECT& toRect, const RECT& taken)
{
    const RECT box = onDisplay();
    RECT common;
    if (!s_glow.shown || !IntersectRect(&common, &box, &taken))
        return;
    RECT place = common;
    OffsetRect(&place, toRect.left - taken.left, toRect.top - taken.top);
    RECT source = common;
    OffsetRect(&source, -box.left, -box.top);
    copy(to, place, s_glow.under->directDraw, source);
}

}

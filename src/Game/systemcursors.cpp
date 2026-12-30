#include "platform.h"
#include <stdlib.h>
#include <string.h>

#include "systemcursors.h"

#include "bitmap16.h"
#include "csprite.h"
#include "hdoptions.h"
#include "hdwindow.h"
#include "presenter.h"
#include "scalers.h"
#include "screengeometry.h"
#include "truecolor.h"

namespace {
// A cursor is at most this many pixels across and down.
const i32 MAX_CURSOR_SIZE = 128;


// The pixels the frame is drawn over, which the cursor leaves
// transparent: cyan in RGB565, and a value no palette colour has at 32
// bits.
const u16 KEY_565 = 0x07ff;
const TPixel32 KEY_32 = 0x0000ffff;

// How opaque a pixel of the cursor is.
const u32 OPACITY_NONE = 0;
const u32 OPACITY_FULL = kPixel32ChannelMask;

// Wine running inside gamescope (the Steam Deck's compositor), told by
// its environment.
bool UnderGamescope()
{
    if (!UnderWine())
        return false;
    const char* const namedDesktops[] = {
        "ENABLE_GAMESCOPE_WSI", "DESKTOP_SESSION", "XDG_CURRENT_DESKTOP", "XDG_SESSION_DESKTOP"
    };
    const char* const presentOnly[] = {
        "SteamGamepadUI", "SteamTenfoot", "GAMESCOPE_WAYLAND_DISPLAY"
    };
    const i32 namedCount = sizeof(namedDesktops) / sizeof(namedDesktops[0]);
    const i32 presentCount = sizeof(presentOnly) / sizeof(presentOnly[0]);
    char value[256];
    for (i32 i = 0; i < namedCount; ++i) {
        const DWORD length = GetEnvironmentVariableA(namedDesktops[i], value, sizeof(value));
        if (length > 0 && length < sizeof(value) && strstr(value, "gamescope"))
            return true;
    }
    for (i32 j = 0; j < presentCount; ++j) {
        if (GetEnvironmentVariableA(presentOnly[j], value, sizeof(value)) > 0)
            return true;
    }
    return false;
}

// The pointer's scale across and down as a fraction: the picture's size
// in the window over the screen's, or above 96 pixels per inch the
// display's pixels per inch over 96.
void PointerScale(i32& acrossOver, i32& acrossUnder, i32& downOver, i32& downUnder)
{
    acrossUnder = gScreen.width;
    downUnder = gScreen.height;
    const RECT picture = gpPresenter->PictureRect();
    acrossOver = picture.right - picture.left;
    downOver = picture.bottom - picture.top;
    if (acrossOver <= 0 || downOver <= 0) {
        acrossOver = gScreen.width;
        downOver = gScreen.height;
    }
    const i32 dpi = PointerDpi();
    if (dpi > USER_DEFAULT_SCREEN_DPI) {
        acrossOver = gScreen.width * dpi / USER_DEFAULT_SCREEN_DPI;
        downOver = gScreen.height * dpi / USER_DEFAULT_SCREEN_DPI;
    }
}

// The frame drawn as the game draws its pointer, then made 32-bit with
// alpha: the key colour transparent and black, everything else opaque.
void DrawFrame(CSprite& sprite, i32 frame, TPixelPlane& color, TPixelPlane& alpha)
{
    Bitmap16Bit picture(color.width, color.height);
    for (i32 y = 0; y < color.height; ++y) {
        if (TrueColorScreen()) {
            TPixel32* row = picture.GetMap32(0, y);
            for (i32 x = 0; x < color.width; ++x)
                row[x] = KEY_32;
        } else {
            u16* row = picture.GetMap(0, y);
            for (i32 x = 0; x < color.width; ++x)
                row[x] = KEY_565;
        }
    }
    sprite.DrawPointer(frame, &picture, 0, 0, false);
    for (i32 row = 0; row < color.height; ++row) {
        u32* to = color.Row(row);
        u32* opacity = alpha.Row(row);
        for (i32 x = 0; x < color.width; ++x) {
            bool key;
            if (TrueColorScreen()) {
                const TPixel32 pixel = picture.GetMap32(0, row)[x];
                key = pixel == KEY_32;
                to[x] = pixel & kPixel32ColorMask;
            } else {
                const u16 pixel = picture.GetMap(0, row)[x];
                key = pixel == KEY_565;
                to[x] = Pixel32FromRGB565(pixel);
            }
            opacity[x] = key ? OPACITY_NONE : OPACITY_FULL;
            if (key)
                to[x] = 0;
        }
    }
}

// After scaling, a pixel's colour is the opaque pixels' colours weighed
// by their opacity: divided by its own opacity it is their colour again,
// so the transparent pixels round the frame add nothing to its edge.
void UndoOpacityWeights(TPixelPlane& color, const TPixelPlane& alpha)
{
    for (i32 y = 0; y < color.height; ++y) {
        u32* pixels = color.Row(y);
        const u32* opacity = alpha.Row(y);
        for (i32 x = 0; x < color.width; ++x) {
            const u32 a = opacity[x] & kPixel32ChannelMask;
            if (a == OPACITY_NONE || a == OPACITY_FULL)
                continue;
            u32 result = 0;
            for (i32 shift = 0; shift < kPixel32ColorBits; shift += kPixel32ChannelBits) {
                u32 channel = ((pixels[x] >> shift) & kPixel32ChannelMask) * OPACITY_FULL / a;
                if (channel > kPixel32ChannelMask)
                    channel = kPixel32ChannelMask;
                result |= channel << shift;
            }
            pixels[x] = result;
        }
    }
}

TPixelPlane NewPlane(i32 width, i32 height)
{
    TPixelPlane plane;
    plane.bits = static_cast<u32*>(
        malloc(static_cast<size_t>(width) * height * sizeof(u32)));
    plane.width = width;
    plane.height = height;
    plane.pitch = width;
    return plane;
}

HCURSOR MakeCursor(CSprite& sprite, i32 frame, POINT hotSpot)
{
    const i32 frameWidth = sprite.GetWidth();
    const i32 frameHeight = sprite.GetHeight();
    if (frameWidth <= 0 || frameHeight <= 0)
        return NULL;

    i32 acrossOver, acrossUnder, downOver, downUnder;
    PointerScale(acrossOver, acrossUnder, downOver, downUnder);
    i32 width = frameWidth * acrossOver / acrossUnder;
    i32 height = frameHeight * downOver / downUnder;
    if (width >= height && width > MAX_CURSOR_SIZE) {
        height = MAX_CURSOR_SIZE * height / width;
        width = MAX_CURSOR_SIZE;
    } else if (height > width && height > MAX_CURSOR_SIZE) {
        width = MAX_CURSOR_SIZE * width / height;
        height = MAX_CURSOR_SIZE;
    }
    if (width < 1)
        width = 1;
    if (height < 1)
        height = 1;

    TPixelPlane color = NewPlane(frameWidth, frameHeight);
    TPixelPlane alpha = NewPlane(frameWidth, frameHeight);
    TPixelPlane scaledColor = NewPlane(width, height);
    TPixelPlane scaledAlpha = NewPlane(width, height);
    HCURSOR cursor = NULL;
    if (color.bits && alpha.bits && scaledColor.bits && scaledAlpha.bits) {
        DrawFrame(sprite, frame, color, alpha);
        RECT all = {0, 0, width, height};
        if (width == frameWidth && height == frameHeight) {
            memcpy(scaledColor.bits, color.bits, static_cast<size_t>(width) * height * sizeof(u32));
            memcpy(scaledAlpha.bits, alpha.bits, static_cast<size_t>(width) * height * sizeof(u32));
        } else {
            // Colour and opacity are scaled apart with the bilinear filter.
            ScaleBilinear(color, scaledColor, all, SHARPEN_NONE);
            ScaleBilinear(alpha, scaledAlpha, all, SHARPEN_NONE);
            UndoOpacityWeights(scaledColor, scaledAlpha);
        }

        // A bottom-up 32-bit picture with its opacity in the top byte,
        // and an empty mask of one bit a pixel.
        BITMAPINFO info;
        memset(&info, 0, sizeof(info));
        info.bmiHeader.biSize = sizeof(info.bmiHeader);
        info.bmiHeader.biWidth = width;
        info.bmiHeader.biHeight = height;
        info.bmiHeader.biPlanes = 1;
        info.bmiHeader.biBitCount = kPixel32Bits;
        info.bmiHeader.biCompression = BI_RGB;
        void* memory = NULL;
        HBITMAP picture = CreateDIBSection(NULL, &info, DIB_RGB_COLORS, &memory, NULL, 0);
        HBITMAP mask = CreateBitmap(width, height, 1, 1, NULL);
        if (picture && mask) {
            u32* pixels = static_cast<u32*>(memory);
            for (i32 y = 0; y < height; ++y) {
                const u32* from = scaledColor.Row(height - 1 - y);
                const u32* opacity = scaledAlpha.Row(height - 1 - y);
                u32* to = pixels + static_cast<size_t>(y) * width;
                for (i32 x = 0; x < width; ++x)
                    to[x] = (from[x] & kPixel32ColorMask)
                        | ((opacity[x] & kPixel32ChannelMask) << kPixel32ColorBits);
            }
            GdiFlush();
            ICONINFO icon;
            icon.fIcon = FALSE;
            icon.xHotspot = hotSpot.x * width / frameWidth;
            icon.yHotspot = hotSpot.y * height / frameHeight;
            icon.hbmMask = mask;
            icon.hbmColor = picture;
            cursor = reinterpret_cast<HCURSOR>(CreateIconIndirect(&icon));
        }
        if (picture)
            DeleteObject(picture);
        if (mask)
            DeleteObject(mask);
    }
    free(color.bits);
    free(alpha.bits);
    free(scaledColor.bits);
    free(scaledAlpha.bits);
    return cursor;
}
}

bool SystemCursorsWanted()
{
    if (!gHDOptions.active)
        return false;
    if (!gHDOptions.systemCursors
        && gHDOptions.presentationMode != GRAPHICS_MODE_GDI_32_RESIZABLE)
        return false;
    return !UnderGamescope();
}

TSystemCursors::TSystemCursors()
{
    memset(m_cursor, 0, sizeof(m_cursor));
}

TSystemCursors::~TSystemCursors()
{
    Clear();
}

HCURSOR TSystemCursors::Get(CSprite& sprite, i32 set, i32 frame, POINT hotSpot)
{
    if (set < 0 || set >= SETS || frame < 0 || frame >= FRAMES)
        return NULL;
    if (!m_cursor[set][frame])
        m_cursor[set][frame] = MakeCursor(sprite, frame, hotSpot);
    return m_cursor[set][frame];
}

void TSystemCursors::Clear()
{
    for (i32 set = 0; set < SETS; ++set) {
        for (i32 frame = 0; frame < FRAMES; ++frame) {
            if (m_cursor[set][frame]) {
                DestroyCursor(m_cursor[set][frame]);
                m_cursor[set][frame] = NULL;
            }
        }
    }
}

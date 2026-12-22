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
const int MAX_CURSOR_SIZE = 128;
const int STANDARD_DPI = 96;

// The pixels the frame is drawn over, which the cursor leaves
// transparent: cyan in RGB565, and a value no palette colour has at 32
// bits.
const unsigned short KEY_565 = 0x07ff;
const TPixel32 KEY_32 = 0x0000ffff;

// Wine running inside gamescope (the Steam Deck's compositor), told by
// its environment.
bool UnderGamescope()
{
    HMODULE ntdll = GetModuleHandleA("ntdll.dll");
    if (!ntdll || !GetProcAddress(ntdll, "wine_get_version"))
        return false;
    const char* const namedDesktops[] = {
        "ENABLE_GAMESCOPE_WSI", "DESKTOP_SESSION", "XDG_CURRENT_DESKTOP", "XDG_SESSION_DESKTOP"
    };
    const char* const presentOnly[] = {
        "SteamGamepadUI", "SteamTenfoot", "GAMESCOPE_WAYLAND_DISPLAY"
    };
    char value[256];
    for (int i = 0; i < 4; ++i) {
        const DWORD length = GetEnvironmentVariableA(namedDesktops[i], value, sizeof(value));
        if (length > 0 && length < sizeof(value) && strstr(value, "gamescope"))
            return true;
    }
    for (int j = 0; j < 3; ++j) {
        if (GetEnvironmentVariableA(presentOnly[j], value, sizeof(value)) > 0)
            return true;
    }
    return false;
}

// The pointer's scale across and down as a fraction: the picture's size
// in the window over the screen's, or above 96 pixels per inch the
// display's pixels per inch over 96.
void PointerScale(int& acrossOver, int& acrossUnder, int& downOver, int& downUnder)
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
    const int dpi = PointerDpi();
    if (dpi > STANDARD_DPI) {
        acrossOver = gScreen.width * dpi / STANDARD_DPI;
        downOver = gScreen.height * dpi / STANDARD_DPI;
    }
}

// The frame drawn as the game draws its pointer, then made 32-bit with
// alpha: the key colour transparent and black, everything else opaque.
void DrawFrame(CSprite& sprite, int frame, TPixelPlane& color, TPixelPlane& alpha)
{
    Bitmap16Bit picture(color.width, color.height);
    for (int y = 0; y < color.height; ++y) {
        if (TrueColorScreen()) {
            TPixel32* row = picture.GetMap32(0, y);
            for (int x = 0; x < color.width; ++x)
                row[x] = KEY_32;
        } else {
            unsigned short* row = picture.GetMap(0, y);
            for (int x = 0; x < color.width; ++x)
                row[x] = KEY_565;
        }
    }
    sprite.DrawPointer(frame, &picture, 0, 0, false);
    for (int row = 0; row < color.height; ++row) {
        unsigned long* to = color.Row(row);
        unsigned long* opacity = alpha.Row(row);
        for (int x = 0; x < color.width; ++x) {
            bool key;
            if (TrueColorScreen()) {
                const TPixel32 pixel = picture.GetMap32(0, row)[x];
                key = pixel == KEY_32;
                to[x] = pixel & 0xffffff;
            } else {
                const unsigned short pixel = picture.GetMap(0, row)[x];
                key = pixel == KEY_565;
                to[x] = (static_cast<unsigned long>(pixel & 0xf800) << 8)
                        | (static_cast<unsigned long>(pixel & 0x07e0) << 5)
                        | (static_cast<unsigned long>(pixel & 0x001f) << 3);
            }
            opacity[x] = key ? 0 : 0xff;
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
    for (int y = 0; y < color.height; ++y) {
        unsigned long* pixels = color.Row(y);
        const unsigned long* opacity = alpha.Row(y);
        for (int x = 0; x < color.width; ++x) {
            const unsigned long a = opacity[x] & 0xff;
            if (a == 0 || a == 0xff)
                continue;
            unsigned long result = 0;
            for (int shift = 0; shift < 24; shift += 8) {
                unsigned long channel = ((pixels[x] >> shift) & 0xff) * 0xff / a;
                if (channel > 0xff)
                    channel = 0xff;
                result |= channel << shift;
            }
            pixels[x] = result;
        }
    }
}

TPixelPlane NewPlane(int width, int height)
{
    TPixelPlane plane;
    plane.bits = static_cast<unsigned long*>(
        malloc(static_cast<size_t>(width) * height * sizeof(unsigned long)));
    plane.width = width;
    plane.height = height;
    plane.pitch = width;
    return plane;
}

HCURSOR MakeCursor(CSprite& sprite, int frame, POINT hotSpot)
{
    const int frameWidth = sprite.GetWidth();
    const int frameHeight = sprite.GetHeight();
    if (frameWidth <= 0 || frameHeight <= 0)
        return NULL;

    int acrossOver, acrossUnder, downOver, downUnder;
    PointerScale(acrossOver, acrossUnder, downOver, downUnder);
    int width = frameWidth * acrossOver / acrossUnder;
    int height = frameHeight * downOver / downUnder;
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
            memcpy(scaledColor.bits, color.bits, static_cast<size_t>(width) * height * 4);
            memcpy(scaledAlpha.bits, alpha.bits, static_cast<size_t>(width) * height * 4);
        } else {
            // Colour and opacity are scaled apart with the bilinear filter.
            ScaleBilinear(color, scaledColor, all, SHARPEN_NONE);
            ScaleBilinear(alpha, scaledAlpha, all, SHARPEN_NONE);
            UndoOpacityWeights(scaledColor, scaledAlpha);
        }

        // A bottom-up 32-bit picture with its opacity in the top byte,
        // and an empty mask.
        BITMAPINFO info;
        memset(&info, 0, sizeof(info));
        info.bmiHeader.biSize = sizeof(info.bmiHeader);
        info.bmiHeader.biWidth = width;
        info.bmiHeader.biHeight = height;
        info.bmiHeader.biPlanes = 1;
        info.bmiHeader.biBitCount = 32;
        info.bmiHeader.biCompression = BI_RGB;
        void* memory = NULL;
        HBITMAP picture = CreateDIBSection(NULL, &info, DIB_RGB_COLORS, &memory, NULL, 0);
        HBITMAP mask = CreateBitmap(width, height, 1, 1, NULL);
        if (picture && mask) {
            unsigned long* pixels = static_cast<unsigned long*>(memory);
            for (int y = 0; y < height; ++y) {
                const unsigned long* from = scaledColor.Row(height - 1 - y);
                const unsigned long* opacity = scaledAlpha.Row(height - 1 - y);
                unsigned long* to = pixels + static_cast<size_t>(y) * width;
                for (int x = 0; x < width; ++x)
                    to[x] = (from[x] & 0xffffff) | ((opacity[x] & 0xff) << 24);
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

HCURSOR TSystemCursors::Get(CSprite& sprite, int set, int frame, POINT hotSpot)
{
    if (set < 0 || set >= SETS || frame < 0 || frame >= FRAMES)
        return NULL;
    if (!m_cursor[set][frame])
        m_cursor[set][frame] = MakeCursor(sprite, frame, hotSpot);
    return m_cursor[set][frame];
}

void TSystemCursors::Clear()
{
    for (int set = 0; set < SETS; ++set) {
        for (int frame = 0; frame < FRAMES; ++frame) {
            if (m_cursor[set][frame]) {
                DestroyCursor(m_cursor[set][frame]);
                m_cursor[set][frame] = NULL;
            }
        }
    }
}

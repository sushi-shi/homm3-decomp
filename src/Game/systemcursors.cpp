#include "platform.h"
#include <string.h>
#include <vector>

#include "systemcursors.h"

#include "bitmap16.h"
#include "csprite.h"
#include "hdoptions.h"
#include "scalers.h"
#include "screengeometry.h"
#include "truecolor.h"
#include "Platform/Window.h"

namespace {
// A pointer is at most this many pixels across and down.
const i32 MAX_CURSOR_SIZE = 128;

// The pixels the frame is drawn over, which the pointer leaves
// transparent: cyan in RGB565, and a value no palette colour has at 32
// bits.
const u16 KEY_565 = 0x07ff;
const TPixel32 KEY_32 = 0x0000ffff;

// How opaque a pixel of the pointer is.
const u32 OPACITY_NONE = 0;
const u32 OPACITY_FULL = kPixel32ChannelMask;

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

// A picture of whole pixels and the memory it lies in.
struct TPlane {
    TPlane(i32 width, i32 height)
        : memory(static_cast<size_t>(width) * height)
    {
        plane.bits = &memory[0];
        plane.width = width;
        plane.height = height;
        plane.pitch = width;
    }
    std::vector<u32> memory;
    TPixelPlane plane;
};

platform::PointerPicture MakeCursor(CSprite& sprite, i32 frame, POINT hotSpot,
                                    i32 pictureWidth, i32 pictureHeight)
{
    const i32 frameWidth = sprite.GetWidth();
    const i32 frameHeight = sprite.GetHeight();
    if (frameWidth <= 0 || frameHeight <= 0)
        return NULL;

    i32 width = frameWidth * pictureWidth / gScreen.width;
    i32 height = frameHeight * pictureHeight / gScreen.height;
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

    TPlane color(frameWidth, frameHeight);
    TPlane alpha(frameWidth, frameHeight);
    DrawFrame(sprite, frame, color.plane, alpha.plane);
    TPlane scaledColor(width, height);
    TPlane scaledAlpha(width, height);
    if (width == frameWidth && height == frameHeight) {
        scaledColor.memory = color.memory;
        scaledAlpha.memory = alpha.memory;
        scaledColor.plane.bits = &scaledColor.memory[0];
        scaledAlpha.plane.bits = &scaledAlpha.memory[0];
    } else {
        // Colour and opacity are scaled apart with the bilinear filter.
        ScaleBilinear(color.plane, scaledColor.plane);
        ScaleBilinear(alpha.plane, scaledAlpha.plane);
        UndoOpacityWeights(scaledColor.plane, scaledAlpha.plane);
    }

    // The opacity goes to the top byte.
    std::vector<u32> pixels(scaledColor.memory.size());
    for (size_t i = 0; i < pixels.size(); ++i)
        pixels[i] = (scaledColor.memory[i] & kPixel32ColorMask)
            | ((scaledAlpha.memory[i] & kPixel32ChannelMask) << kPixel32ColorBits);
    return platform::createPointerPicture(&pixels[0], width, height,
                                          hotSpot.x * width / frameWidth,
                                          hotSpot.y * height / frameHeight);
}
}

bool SystemCursorsWanted()
{
    return gHDOptions.active
        && (gHDOptions.systemCursors
            || gHDOptions.presentationMode == GRAPHICS_MODE_GDI_32_RESIZABLE);
}

TSystemCursors::TSystemCursors()
    : m_pictureWidth(0), m_pictureHeight(0)
{
    memset(m_cursor, 0, sizeof(m_cursor));
}

TSystemCursors::~TSystemCursors()
{
    Clear();
}

platform::PointerPicture TSystemCursors::Get(CSprite& sprite, i32 set, i32 frame, POINT hotSpot)
{
    if (set < 0 || set >= SETS || frame < 0 || frame >= FRAMES)
        return NULL;
    if (m_pictureWidth == 0) {
        const platform::DisplayRoom shown = platform::shownPictureSize();
        m_pictureWidth = shown.width > 0 ? shown.width : gScreen.width;
        m_pictureHeight = shown.height > 0 ? shown.height : gScreen.height;
    }
    if (!m_cursor[set][frame])
        m_cursor[set][frame] = MakeCursor(sprite, frame, hotSpot, m_pictureWidth,
                                          m_pictureHeight);
    return m_cursor[set][frame];
}

bool TSystemCursors::ScaleChanged() const
{
    const platform::DisplayRoom shown = platform::shownPictureSize();
    return m_pictureWidth > 0 && shown.width > 0 && shown.height > 0
        && (shown.width != m_pictureWidth || shown.height != m_pictureHeight);
}

void TSystemCursors::Clear()
{
    for (i32 set = 0; set < SETS; ++set) {
        for (i32 frame = 0; frame < FRAMES; ++frame) {
            if (m_cursor[set][frame]) {
                platform::releasePointerPicture(m_cursor[set][frame]);
                m_cursor[set][frame] = NULL;
            }
        }
    }
    m_pictureWidth = 0;
    m_pictureHeight = 0;
}

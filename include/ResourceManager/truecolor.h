#ifndef HOMM3_TRUECOLOR_H
#define HOMM3_TRUECOLOR_H

#include "fixed_ints.h"

// Every screen bitmap (Bitmap16Bit, the screen buffer among them) holds
// pixels of one format, the same for the whole run:
//
//   16 bits   TPixel16, RGB565 (RGB555 on some DirectDraw displays)
//   32 bits   TPixel32, 0x??RRGGBB: in memory blue, green, red and a
//             byte that means nothing, the layout of a 32-bit DIB or
//             DirectDraw surface
//
// The 32-bit format is the true colour of the HD graphics modes 4 to 6:
// palette colours, 24-bit pictures, shadows and blends keep 8 bits a
// channel. The 16-bit colours the game still computes (gGamePalette's
// 16-bit entries, outline and flag colours, RGBto16) are RGB565 then and
// are widened where they are drawn.
//
// The format is chosen once at start-up, before the first bitmap is
// made, and never changes: the drawing code, which may run on several
// threads at once, reads it without a lock.
typedef u16 TPixel16;
typedef u32 TPixel32;
const i32 kPixel16Bits = 16;
const i32 kPixel32Bits = 32;

// Whether the screen bitmaps hold 32-bit pixels.
bool TrueColorScreen();
// Start-up only: choose the format.
void SetTrueColorScreen(bool trueColor);

// Bytes in one screen pixel: 2 or 4.
inline i32 ScreenPixelSize()
{
    return TrueColorScreen() ? i32(sizeof(TPixel32)) : i32(sizeof(TPixel16));
}

// Where pixels of the screen's format begin in memory: what the sprites
// and pictures draw to. Its pixels can only be reached as one of the two
// formats, after asking TrueColorScreen which one it is. The address of
// pixels of either format turns into it by itself.
class TScreenPixels {
public:
    TScreenPixels(TPixel16* pixels) : m_pixels(pixels) {}
    TScreenPixels(TPixel32* pixels) : m_pixels(pixels) {}

    TPixel16* As16() const { return static_cast<TPixel16*>(m_pixels); }
    TPixel32* As32() const { return static_cast<TPixel32*>(m_pixels); }
    // The pixel this many columns and rows further; pitch counts bytes.
    TScreenPixels At(i32 x, i32 y, i32 pitch) const
    {
        return TScreenPixels(reinterpret_cast<TPixel16*>(
            static_cast<u8*>(m_pixels) + y * pitch + x * ScreenPixelSize()));
    }

private:
    void* m_pixels;
};

// Palette colours carry 0xff in the unused byte, so that no palette
// colour equals the transparent key 1 of Bitmap16Bit::Draw. Blends and
// widened colours leave it zero.
const TPixel32 kPixel32PaletteBits = 0xff000000;

// The colour of a 32-bit pixel without the unused byte: three channels of a
// byte each, from blue in the lowest byte to red.
const TPixel32 kPixel32ColorMask = 0xffffff;
const u32 kPixel32ChannelMask = 0xff;
const i32 kPixel32ChannelBits = 8;
const i32 kColorChannels = 3;
const i32 kPixel32ColorBits = kColorChannels * kPixel32ChannelBits;
const i32 kPixel32GreenShift = kPixel32ChannelBits;
const i32 kPixel32RedShift = 2 * kPixel32ChannelBits;
const TPixel32 kPixel32RedMask = kPixel32ChannelMask << kPixel32RedShift;
const TPixel32 kPixel32GreenMask = kPixel32ChannelMask << kPixel32GreenShift;
const TPixel32 kPixel32BlueMask = kPixel32ChannelMask;

// Black in either format, for the bitmaps' FillRect.
const TPixel16 kBlackPixel = 0;

inline u32 RedOfPixel32(TPixel32 pixel)
{
    return (pixel >> kPixel32RedShift) & kPixel32ChannelMask;
}

inline u32 GreenOfPixel32(TPixel32 pixel)
{
    return (pixel >> kPixel32GreenShift) & kPixel32ChannelMask;
}

inline u32 BlueOfPixel32(TPixel32 pixel)
{
    return pixel & kPixel32ChannelMask;
}

inline TPixel32 MakePixel32(u32 red, u32 green, u32 blue)
{
    return (red << kPixel32RedShift) | (green << kPixel32GreenShift) | blue;
}

// The channels of the 16-bit formats, which share the blue one.
const u32 RED_MASK_565 = 0xf800;
const u32 GREEN_MASK_565 = 0x7e0;
const u32 BLUE_MASK_565 = 0x1f;
const u32 RED_MASK_555 = 0x7c00;
const u32 GREEN_MASK_555 = 0x3e0;
const u32 BLUE_MASK_555 = BLUE_MASK_565;
const i32 RED_BITS_565 = 5;
const i32 GREEN_BITS_565 = 6;
const i32 BLUE_BITS_565 = 5;

// How far each channel of a 16-bit colour moves up to the top of its byte
// in the 32-bit format, and down again on the way back.
//
//     RGB565            rrrrrggggggbbbbb
//     32 bits   rrrrr...gggggg..bbbbb...
const i32 RED_LIFT_565 = 8;
const i32 GREEN_LIFT_565 = 5;
const i32 BLUE_LIFT_565 = 3;
const i32 RED_LIFT_555 = 9;
const i32 GREEN_LIFT_555 = 6;
const i32 BLUE_LIFT_555 = BLUE_LIFT_565;

// An RGB565 colour in the 32-bit format. Each channel moves to the top
// of its byte and the low bits stay zero: white 0xffff becomes 0xf8fcf8.
inline TPixel32 Pixel32FromRGB565(u32 color)
{
    return ((color & RED_MASK_565) << RED_LIFT_565)
        | ((color & GREEN_MASK_565) << GREEN_LIFT_565)
        | ((color & BLUE_MASK_565) << BLUE_LIFT_565);
}

// The same with the low bits filled from the high ones, as Windows and
// graphics cards show such a pixel: white becomes 0xffffff.
inline TPixel32 ShownPixel32FromRGB565(u32 color)
{
    const TPixel32 redBlueLowBits = 0x070007;
    const TPixel32 greenLowBits = 0x000300;
    const TPixel32 pixel = Pixel32FromRGB565(color);
    return pixel | ((pixel >> RED_BITS_565) & redBlueLowBits)
        | ((pixel >> GREEN_BITS_565) & greenLowBits);
}

// Half, quarter and eighth of every channel of a pixel, the steps of the
// shadows and the 50/50 blends. The 16-bit masks depend on the display
// (CSpriteFrame::div2mask, div4mask); these are the 32-bit ones.
const TPixel32 kPixel32HalfMask = 0x7f7f7f;
const TPixel32 kPixel32QuarterMask = 0x3f3f3f;
const TPixel32 kPixel32EighthMask = 0x1f1f1f;

inline TPixel32 HalfPixel32(TPixel32 pixel)
{
    return (pixel >> 1) & kPixel32HalfMask;
}

inline TPixel32 QuarterPixel32(TPixel32 pixel)
{
    return (pixel >> 2) & kPixel32QuarterMask;
}

inline TPixel32 EighthPixel32(TPixel32 pixel)
{
    return (pixel >> 3) & kPixel32EighthMask;
}

#endif

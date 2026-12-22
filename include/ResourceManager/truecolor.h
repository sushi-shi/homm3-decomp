#ifndef HOMM3_TRUECOLOR_H
#define HOMM3_TRUECOLOR_H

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
// threads at once, reads it without a lock. Pointers to screen pixels
// keep the type unsigned short* in the drawing interfaces; in the
// 32-bit format they point at 32-bit pixels.
typedef unsigned short TPixel16;
typedef unsigned int TPixel32;

// Whether the screen bitmaps hold 32-bit pixels.
bool TrueColorScreen();
// Start-up only: choose the format.
void SetTrueColorScreen(bool trueColor);

// Bytes in one screen pixel: 2 or 4.
inline int ScreenPixelSize()
{
    return TrueColorScreen() ? 4 : 2;
}

// Palette colours carry 0xff in the unused byte, so that no palette
// colour equals the transparent key 1 of Bitmap16Bit::Draw. Blends and
// widened colours leave it zero.
const TPixel32 kPixel32PaletteBits = 0xff000000;

// An RGB565 colour in the 32-bit format. Each channel moves to the top
// of its byte and the low bits stay zero: white 0xffff becomes 0xf8fcf8.
inline TPixel32 Pixel32FromRGB565(unsigned int color)
{
    return ((color & 0xf800) << 8) | ((color & 0x7e0) << 5)
        | ((color & 0x1f) << 3);
}

// Half and quarter of every channel of a pixel, the steps of the
// shadows and the 50/50 blends. The 16-bit masks depend on the display
// (CSpriteFrame::div2mask, div4mask); these are the 32-bit ones.
const TPixel32 kPixel32HalfMask = 0x7f7f7f;
const TPixel32 kPixel32QuarterMask = 0x3f3f3f;

inline TPixel32 HalfPixel32(TPixel32 pixel)
{
    return (pixel >> 1) & kPixel32HalfMask;
}

inline TPixel32 QuarterPixel32(TPixel32 pixel)
{
    return (pixel >> 2) & kPixel32QuarterMask;
}

#endif

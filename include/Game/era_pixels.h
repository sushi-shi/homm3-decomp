#ifndef HOMM3_ERA_PIXELS_H
#define HOMM3_ERA_PIXELS_H

#include "bitmap16.h"

class CSprite;

// Pictures that the plugins of the mods compute.
namespace Era {

// The parts of a color from 0 to 255.
struct Rgb {
    int red;
    int green;
    int blue;
};

// The bits of a mask in the lowest place: 0xF800 is 31.
inline unsigned lowestBit(unsigned mask) { return mask & (0u - mask); }
inline int widen(unsigned pixel, unsigned mask)
{
    const unsigned full = mask / lowestBit(mask);
    return ((pixel & mask) / lowestBit(mask) * 255 + full / 2) / full;
}

inline unsigned narrow(int value, unsigned mask)
{
    return (value * (mask / lowestBit(mask) + 1) >> 8) * lowestBit(mask);
}

inline Rgb splitColor(unsigned short pixel)
{
    Rgb parts = { widen(pixel, Bitmap16Bit::red_mask), widen(pixel, Bitmap16Bit::green_mask),
                  widen(pixel, Bitmap16Bit::blue_mask) };
    return parts;
}

inline unsigned short joinColor(const Rgb& parts)
{
    return static_cast<unsigned short>(narrow(parts.red, Bitmap16Bit::red_mask)
        | narrow(parts.green, Bitmap16Bit::green_mask) | narrow(parts.blue, Bitmap16Bit::blue_mask));
}

// The 4-pixel frame from WoG's era_InterfaceAssets.pac. Without all eight
// pieces the original leaves the panel as it is.
void drawPanelEdge(Bitmap16Bit& image);

// A frame on black that is made smaller, with a border of so many black pixels around it.
Bitmap16Bit* smallFrame(CSprite& sprite, int frame, int width, int height, int border = 0);

}

#endif

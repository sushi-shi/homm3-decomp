#ifndef HOMM3_BITMAP16_H
#define HOMM3_BITMAP16_H

#include "fixed_ints.h"
#include "resource.h"
#include "truecolor.h"

class Bitmap816;

// A bitmap either owns its pixel data or references another buffer.
// Pitch counts bytes from one row to the next. The pixels are 16-bit, or
// 32-bit in the true-colour modes (truecolor.h): GetMap steps by the
// pixel size and keeps its 16-bit type, and GetMap32 gives the same
// address as a 32-bit pixel.
class Bitmap16Bit : public resource {
public:
    typedef u16 TPixel;

    virtual ~Bitmap16Bit();
    void clear();
    // PCX triples arrive in blue, green, red order.
    static u32 red_mask;
    static u32 green_mask;
    static u32 blue_mask;

private:
    i32 DataSize;
    i32 ImageSize;
    i32 Width;
    i32 Height;
    i32 Pitch;
    u16* map;
    bool referenced;

public:
    virtual i32 get_memory_usage() const;

    // Exchange pixels with another copy, as a language switch does.
    void swap_content(Bitmap16Bit& other)
    {
        swap_resource_value(DataSize, other.DataSize);
        swap_resource_value(ImageSize, other.ImageSize);
        swap_resource_value(Width, other.Width);
        swap_resource_value(Height, other.Height);
        swap_resource_value(Pitch, other.Pitch);
        swap_resource_value(map, other.map);
        swap_resource_value(referenced, other.referenced);
    }

    Bitmap16Bit(i32 w, i32 h);
    Bitmap16Bit(const char* name, i32 w, i32 h);
    Bitmap16Bit(const char* name, i32 w, i32 h,
                const u16* data, i32 size);
    Bitmap16Bit(const char* name, const char* path);
    void import(i32 w, i32 h, const u16* data, i32 size);
    void reference(i32 w, i32 h, i32 pitch, TScreenPixels data);

    static void SetPixelFormat(u32 red, u32 green, u32 blue);
    void Draw(i32 sx, i32 sy, i32 sw, i32 sh, TScreenPixels dst, i32 dx, i32 dy, i32 dw, i32 dh, i32 dpitch, bool alpha) const;

    void Draw(i32 sx, i32 sy, i32 sw, i32 sh,
              Bitmap16Bit* dst, i32 dx, i32 dy, bool alpha) const;
    void Grab(const u16* src, i32 sx, i32 sy, i32 sw, i32 sh, i32 spitch);

    void Grab(const Bitmap16Bit* src, i32 sx, i32 sy);
    void FillRect(i32 x, i32 y, i32 w, i32 h, u16 color);
    void FrameRect(i32 x, i32 y, i32 w, i32 h, u16 color);
    void Darken(i32 x, i32 y, i32 w, i32 h);
    void Darken(i32 x, i32 y, i32 w, i32 h, Bitmap816* mask,
                i32 sx, i32 sy);
    // Where the mask is nonzero: a quarter of the brightness, or five
    // eighths of the colour and three eighths white. Clipped at every edge.
    void DarkenToQuarter(i32 x, i32 y, i32 w, i32 h, Bitmap816* mask,
                         i32 sx, i32 sy);
    void Lighten(i32 x, i32 y, i32 w, i32 h, Bitmap816* mask,
                 i32 sx, i32 sy);
    void Colorize(i32 x, i32 y, i32 width, i32 height, u16 color);
    void Colorize(float hue, float saturation);
    void Colorize(i32 x, i32 y, i32 w, i32 h, float hue, float saturation);
    void Gray();
    void Gray(i32 x, i32 y, i32 w, i32 h);
    void GrabAndBlur(const Bitmap16Bit* src, i32 sx, i32 sy);

    i32 GetDataSize() const { return DataSize; }
    i32 GetImageSize() const { return ImageSize; }

    i32 GetWidth() const { return Width; }

    i32 GetHeight() const { return Height; }

    i32 GetPitch() const { return Pitch; }

    u16* GetMap(i32 x = 0, i32 y = 0);
    const u16* GetMap(i32 x, i32 y) const;
    TPixel32* GetMap32(i32 x = 0, i32 y = 0);
    const TPixel32* GetMap32(i32 x, i32 y) const;
    // A pixel as 0x00RRGGBB whatever the format, and back. A 16-bit pixel
    // keeps the high bits of each channel.
    u32 GetColor(i32 x, i32 y) const;
    void SetColor(i32 x, i32 y, u32 color);

private:
    i32 importPCXFile(const char* filename);
    void ShadeMasked(i32 x, i32 y, i32 w, i32 h, Bitmap816* mask,
                     i32 sx, i32 sy, bool lighten);
};

inline void Bitmap16Bit::SetPixelFormat(u32 red, u32 green, u32 blue)
{
    red_mask = red;
    green_mask = green;
    blue_mask = blue;
}

inline u16* Bitmap16Bit::GetMap(i32 x, i32 y)
{
    return reinterpret_cast<u16*>(
        reinterpret_cast<u8*>(map) + y * Pitch
        + x * ScreenPixelSize());
}

inline const u16* Bitmap16Bit::GetMap(i32 x, i32 y) const
{
    return reinterpret_cast<const u16*>(
        reinterpret_cast<const u8*>(map) + y * Pitch
        + x * ScreenPixelSize());
}

inline TPixel32* Bitmap16Bit::GetMap32(i32 x, i32 y)
{
    return reinterpret_cast<TPixel32*>(GetMap(x, y));
}

inline const TPixel32* Bitmap16Bit::GetMap32(i32 x, i32 y) const
{
    return reinterpret_cast<const TPixel32*>(GetMap(x, y));
}

inline u32 Bitmap16Bit::GetColor(i32 x, i32 y) const
{
    if (TrueColorScreen())
        return *GetMap32(x, y) & kPixel32ColorMask;
    const u32 pixel = *GetMap(x, y);
    if (green_mask == GREEN_MASK_565)
        return Pixel32FromRGB565(pixel);
    return ((pixel & RED_MASK_555) << RED_LIFT_555)
        | ((pixel & GREEN_MASK_555) << GREEN_LIFT_555)
        | ((pixel & BLUE_MASK_555) << BLUE_LIFT_555);
}

inline void Bitmap16Bit::SetColor(i32 x, i32 y, u32 color)
{
    if (TrueColorScreen())
        *GetMap32(x, y) = color;
    else if (green_mask == GREEN_MASK_565)
        *GetMap(x, y) = static_cast<u16>(
            ((color >> RED_LIFT_565) & RED_MASK_565)
            | ((color >> GREEN_LIFT_565) & GREEN_MASK_565)
            | ((color >> BLUE_LIFT_565) & BLUE_MASK_565));
    else
        *GetMap(x, y) = static_cast<u16>(
            ((color >> RED_LIFT_555) & RED_MASK_555)
            | ((color >> GREEN_LIFT_555) & GREEN_MASK_555)
            | ((color >> BLUE_LIFT_555) & BLUE_MASK_555));
}

inline void Bitmap16Bit::Draw(i32 sx, i32 sy, i32 sw, i32 sh,
                              Bitmap16Bit* dst, i32 dx, i32 dy, bool alpha) const
{
    Draw(sx, sy, sw, sh, dst->GetMap(),
         dx, dy, dst->GetWidth(), dst->GetHeight(), dst->GetPitch(),
         alpha);
}

inline void Bitmap16Bit::Grab(const Bitmap16Bit* src, i32 sx, i32 sy)
{
    Grab(src->GetMap(0, 0), sx, sy, src->GetWidth(), src->GetHeight(),
         src->GetPitch());
}

inline void Bitmap16Bit::Colorize(float hue, float saturation)
{
    Colorize(0, 0, Width, Height, hue, saturation);
}

inline void Bitmap16Bit::Gray()
{
    Gray(0, 0, Width, Height);
}

#endif

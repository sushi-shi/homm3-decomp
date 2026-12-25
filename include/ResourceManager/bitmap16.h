#ifndef HOMM3_BITMAP16_H
#define HOMM3_BITMAP16_H

#include "fixed_ints.h"
#include "resource.h"

class Bitmap816;

// The two green-channel widths of a 16-bit screen. On a mode change
// wingraph passes the old width to Remap. SmackManager::SetPixelFormat
// counts the bits in the green mask to choose a Smacker buffer format.
enum EBitmapGreenBits {
    BITMAP_GREEN_BITS_1555 = 5,
    BITMAP_GREEN_BITS_565 = 6
};

// A bitmap either owns its pixel data or references another buffer.
// Pitch counts bytes from one row to the next.
class Bitmap16Bit : public resource {
public:
    typedef u16 TPixel;
    enum { PixelSize = 2 };

    virtual ~Bitmap16Bit();
    void clear();
    // PCX triples arrive in blue, green, red order.
    static u32 red_mask;
    static u32 green_mask;
    static u32 blue_mask;

    // Whether drawing may reach the margins beside the game's screen. The
    // window manager opens them while the adventure map has the screen, so
    // that a battle or a town clips at 800 pixels as it always did.
    static bool marginsOpen;

private:
    i32 DataSize;
    i32 ImageSize;
    i32 Width;
    i32 Height;
    i32 Pitch;
    u16* map;
    bool referenced;
    // Pixels before x = 0 and after x = Width that belong to the screen.
    i32 Margin;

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
    void reference(i32 w, i32 h, i32 pitch, u16* data);
    // Refer to a surface with a margin on each side of the bitmap.
    void referenceScreen(i32 w, i32 h, i32 pitch, u16* data, i32 margin);

    static void SetPixelFormat(u32 red, u32 green, u32 blue);
    void Draw(i32 sx, i32 sy, i32 sw, i32 sh, u16* dst, i32 dx, i32 dy, i32 dw, i32 dh, i32 dpitch, bool alpha) const;

    void Draw(i32 sx, i32 sy, i32 sw, i32 sh,
              Bitmap16Bit* dst, i32 dx, i32 dy, bool alpha) const;
    void Grab(const u16* src, i32 sx, i32 sy, i32 sw, i32 sh, i32 spitch);

    void Grab(const Bitmap16Bit* src, i32 sx, i32 sy);
    void FillRect(i32 x, i32 y, i32 w, i32 h, u16 color);
    void FrameRect(i32 x, i32 y, i32 w, i32 h, u16 color);
    void Darken(i32 x, i32 y, i32 w, i32 h);
    void Darken(i32 x, i32 y, i32 w, i32 h, Bitmap816* mask,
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

    // The part that drawing may reach, in the terms of the functions that
    // clip to a buffer from 0 to its width.
    i32 GetMargin() const { return marginsOpen ? Margin : 0; }
    u16* CanvasMap() { return map - GetMargin(); }
    const u16* CanvasMap() const { return map - GetMargin(); }
    i32 CanvasX(i32 x) const { return x + GetMargin(); }
    i32 CanvasWidth() const { return Width + 2 * GetMargin(); }

    u16* GetMap(i32 x = 0, i32 y = 0);
    const u16* GetMap(i32 x, i32 y) const;
    void Remap(i32 old_green_bits);

private:
    i32 importPCXFile(const char* filename);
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
        + x * sizeof(*map));
}

inline const u16* Bitmap16Bit::GetMap(i32 x, i32 y) const
{
    return reinterpret_cast<const u16*>(
        reinterpret_cast<const u8*>(map) + y * Pitch
        + x * sizeof(*map));
}

inline void Bitmap16Bit::Draw(i32 sx, i32 sy, i32 sw, i32 sh,
                              Bitmap16Bit* dst, i32 dx, i32 dy, bool alpha) const
{
    Draw(sx, sy, sw, sh, dst->CanvasMap(),
         dst->CanvasX(dx), dy, dst->CanvasWidth(), dst->GetHeight(), dst->GetPitch(),
         alpha);
}

inline void Bitmap16Bit::Grab(const Bitmap16Bit* src, i32 sx, i32 sy)
{
    Grab(src->CanvasMap(), src->CanvasX(sx), sy, src->CanvasWidth(), src->GetHeight(),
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

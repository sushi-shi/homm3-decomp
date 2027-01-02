#ifndef HOMM3_BITMAP816_H
#define HOMM3_BITMAP816_H

#include "Platform/Utf8.h"
#include "fixed_ints.h"
#include "palette.h"
#include "resource.h"

class Bitmap16Bit;

// One byte per pixel indexes a palette. Separate the display colors
// from the original 24-bit colors.
class Bitmap816 : public resource {
public:
    typedef u8 TPixel;
    enum { PixelSize = 1 };

    Bitmap816(i32 w, i32 h);
    // The palette is passed by const reference in each overload.
    Bitmap816(utf8::View name, i32 w, i32 h, u8* data,
              const TPalette16& p16, i32 csize);
    Bitmap816(utf8::View name, i32 rbits, i32 rshift,
              i32 gbits, i32 gshift, i32 bbits, i32 bshift);
    Bitmap816(utf8::View name, utf8::View path,
              i32 rbits, i32 rshift, i32 gbits, i32 gshift,
              i32 bbits, i32 bshift);
    virtual ~Bitmap816();
    void import(i32 w, i32 h, u8* data, const TPalette16& p16,
                i32 size);
    void clear();
    void zBufferDraw(i32 sx, i32 sy, i32 sw, i32 sh, u16* dst,
        i32 dx, i32 dy, i32 dw, i32 dh, i32 dpitch, i32 id) const;
    void Draw(i32 sx, i32 sy, i32 sw, i32 sh, u16* dst, i32 dx,
        i32 dy, i32 dw, i32 dh, i32 dpitch, bool tblit) const;
    void Draw(i32 sx, i32 sy, i32 sw, i32 sh, Bitmap16Bit* dst, i32 dx,
        i32 dy, bool tblit) const;
    void mark_puzzle(bool* visible, i32 dest_x, i32 dest_y);
    void SetPalette(const u16* pal);
    void SetPalette(const TPalette24& pal24);
    void ResetPalette();

    i32 GetDataSize() const { return DataSize; }
    i32 GetImageSize() const { return ImageSize; }

    i32 GetWidth() const { return Width; }

    i32 GetHeight() const { return Height; }

    // Masked Darken steps by Width after locating its first row with Pitch.
    i32 GetPitch() const { return Width; }

    TPalette16& GetPalette() { return Palette; }

    const TPalette16& GetPalette() const { return Palette; }

    TPalette24& GetPalette24() { return Palette24; }

    // Exchange pixels and colors with another copy, as a language switch
    // does.
    void swap_content(Bitmap816& other)
    {
        swap_resource_value(DataSize, other.DataSize);
        swap_resource_value(ImageSize, other.ImageSize);
        swap_resource_value(Width, other.Width);
        swap_resource_value(Height, other.Height);
        swap_resource_value(Pitch, other.Pitch);
        swap_resource_value(map, other.map);
        i32 i;
        for (i = 0; i < PALETTE_COLOR_COUNT; i++)
            swap_resource_value(Palette.Palette[i], other.Palette.Palette[i]);
        for (i = 0; i < TPalette24::Size; i++)
            swap_resource_value(Palette24.Palette[i], other.Palette24.Palette[i]);
    }

    const TPalette24& GetPalette24() const { return Palette24; }

    u8* GetMap(i32 x, i32 y) { return map + y * Pitch + x; }

    const u8* GetMap(i32 x, i32 y) const
    {
        return map + y * Pitch + x;
    }

private:
    i32 importPCXFile(utf8::View filename, i32 rbits, i32 rshift,
        i32 gbits, i32 gshift, i32 bbits, i32 bshift);
    i32 DataSize;
    i32 ImageSize;
    i32 Width;
    i32 Height;
    i32 Pitch;
    TPixel* map;

    TPalette16 Palette;
    TPalette24 Palette24;

public:
    virtual i32 get_memory_usage() const;
    virtual void zBufferDraw(i32 sx, i32 sy, i32 sw, i32 sh,
        u16* zBuffer, i32 dx, i32 dy, i32 id) const;
};

#endif

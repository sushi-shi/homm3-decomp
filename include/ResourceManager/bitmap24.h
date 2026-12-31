#ifndef HOMM3_BITMAP24_H
#define HOMM3_BITMAP24_H

#include "fixed_ints.h"
#include "resource.h"
#include "truecolor.h"

class Bitmap16Bit;

// Each row holds three bytes per pixel with no extra alignment.
class Bitmap24Bit : public resource {
public:
    enum { PixelSize = 3 };

private:
    u32 DataSize;
    i32 ImageSize;
    i32 Width;
    i32 Height;
    u8* map;

public:
    virtual ~Bitmap24Bit();
    virtual i32 get_memory_usage() const;

    // Exchange pixels with another copy, as a language switch does.
    void swap_content(Bitmap24Bit& other)
    {
        swap_resource_value(DataSize, other.DataSize);
        swap_resource_value(ImageSize, other.ImageSize);
        swap_resource_value(Width, other.Width);
        swap_resource_value(Height, other.Height);
        swap_resource_value(map, other.map);
    }

    Bitmap24Bit();
    Bitmap24Bit(const char* name, i32 w, i32 h,
                const u8* data, i32 size);
    Bitmap24Bit(const char* name, const char* path);

    void import(i32 w, i32 h, const u8* data, i32 size);
    void clear();

    i32 GetDataSize() const { return DataSize; }
    i32 GetImageSize() const { return ImageSize; }

    i32 GetWidth() const { return Width; }

    i32 GetHeight() const { return Height; }

    i32 GetPitch() const { return Width * 3; }

    u8* GetMap() { return map; }

    void Draw(i32 sx, i32 sy, i32 sw, i32 sh, Bitmap16Bit* dst,
              i32 dx, i32 dy) const;
    void Draw(i32 sx, i32 sy, i32 sw, i32 sh, TScreenPixels dst,
              i32 dx, i32 dy, i32 dw, i32 dh, i32 dpitch) const;
    void AdjustHSV(i32 x, i32 y, i32 w, i32 h, float hue,
                   float hue_adjust, float saturation_adjust,
                   float value_adjust);

    void AdjustHSV(float hue, float hue_adjust, float saturation_adjust,
                   float value_adjust)
    {
        AdjustHSV(0, 0, GetWidth(), GetHeight(), hue, hue_adjust,
                  saturation_adjust, value_adjust);
    }

private:
    i32 importPCXFile(const char* filename);
};

#endif

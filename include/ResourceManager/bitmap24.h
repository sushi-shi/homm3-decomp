#ifndef HOMM3_BITMAP24_H
#define HOMM3_BITMAP24_H

#include "resource.h"

class Bitmap16Bit;

// Each row holds three bytes per pixel with no extra alignment.
class Bitmap24Bit : public resource {
private:
    unsigned int DataSize;
    int ImageSize;
    int Width;
    int Height;
    unsigned char* map;

public:
    virtual ~Bitmap24Bit();
    virtual int get_memory_usage() const;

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
    Bitmap24Bit(const char* name, int w, int h,
                const unsigned char* data, int size);
    Bitmap24Bit(const char* name, const char* path);

    void import(int w, int h, const unsigned char* data, int size);
    void clear();

    int GetDataSize() const { return DataSize; }
    int GetImageSize() const { return ImageSize; }

    int GetWidth() const { return Width; }

    int GetHeight() const { return Height; }

    int GetPitch() const { return Width * 3; }

    unsigned char* GetMap() { return map; }

    void Draw(int sx, int sy, int sw, int sh, Bitmap16Bit* dst,
              int dx, int dy) const;
    void Draw(int sx, int sy, int sw, int sh, unsigned short* dst,
              int dx, int dy, int dw, int dh, int dpitch) const;
    void AdjustHSV(int x, int y, int w, int h, float hue,
                   float hue_adjust, float saturation_adjust,
                   float value_adjust);

    void AdjustHSV(float hue, float hue_adjust, float saturation_adjust,
                   float value_adjust)
    {
        AdjustHSV(0, 0, GetWidth(), GetHeight(), hue, hue_adjust,
                  saturation_adjust, value_adjust);
    }

private:
    int importPCXFile(const char* filename);
};

#endif

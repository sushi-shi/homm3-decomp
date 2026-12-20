#ifndef HOMM3_BITMAP24_H
#define HOMM3_BITMAP24_H

#include "va.h"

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

    Bitmap24Bit();
    Bitmap24Bit(const char* name, int w, int h,
                const unsigned char* data, int size);
    Bitmap24Bit(const char* name, const char* path);

    void import(int w, int h, const unsigned char* data, int size);
    void clear();

    // Evidence: Loki h3maped 0x08195f38 and 0x08195f4c return +0x1c
    // and +0x20. The return types follow Bitmap16Bit and Bitmap816.
    int GetDataSize() const { return DataSize; }
    int GetImageSize() const { return ImageSize; }

    DC_ADDRESS(0x122b24, 0x4)
    DC_LOC(70, 1)  // DC stub
    int GetWidth() const { return Width; }

    DC_ADDRESS(0x122b28, 0x4)
    DC_LOC(71, 1)  // DC stub
    int GetHeight() const { return Height; }

    // Dreamcast bitmap24.h:72; inlined at both row advances in the raw Draw
    // body.
    DC_ADDRESS(0x0533b0, 0xa)
    DC_LOC(72, 1)
    int GetPitch() const { return Width * 3; }

    // Loki h3maped 0x08195fa4 returns the pixel pointer at +0x2c.
    unsigned char* GetMap() { return map; }

    void Draw(int sx, int sy, int sw, int sh, Bitmap16Bit* dst,
              int dx, int dy) const;
    void Draw(int sx, int sy, int sw, int sh, unsigned short* dst,
              int dx, int dy, int dw, int dh, int dpitch) const;
    void AdjustHSV(int x, int y, int w, int h, float hue,
                   float hue_adjust, float saturation_adjust,
                   float value_adjust);

    DC_ADDRESS(0x122b2c, 0x60)
    DC_LOC(98, 3)
    void AdjustHSV(float hue, float hue_adjust, float saturation_adjust,
                   float value_adjust)
    {
        AdjustHSV(0, 0, GetWidth(), GetHeight(), hue, hue_adjust,
                  saturation_adjust, value_adjust);
    }

private:
    int importPCXFile(const char* filename);
};
SIZE(Bitmap24Bit, 0x30);

#endif  /* HOMM3_BITMAP24_H */

#ifndef HOMM3_BITMAP24_H
#define HOMM3_BITMAP24_H

#include "resource.h"

class Bitmap16Bit;

class Bitmap24Bit : public resource {
public:
    unsigned int m_dataSize;

public:
    int m_imageSize;

    int m_width;
    int m_height;

public:
    unsigned char* m_data;

    virtual ~Bitmap24Bit();
    virtual unsigned int getSize() const;

    Bitmap24Bit();
    Bitmap24Bit(const char* name, int w, int h,
                const unsigned char* data, int size);
    Bitmap24Bit(const char* name, const char* path);

    void import(int w, int h, const unsigned char* data, int size);
    void clear();

    int GetWidth() const { return m_width; }

    int GetHeight() const { return m_height; }

    int GetPitch() const { return m_width * 3; }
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

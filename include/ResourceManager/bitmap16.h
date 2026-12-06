#ifndef HOMM3_BITMAP16_H
#define HOMM3_BITMAP16_H

#include "resource.h"

class Bitmap816;

// The two green-channel widths a 16-bit surface comes in. wingraph's
// mode-change path picks between them with `greenMask == 0x7e0? 6: 5` and
// hands the answer to Remap, which is the only consumer.
enum EBitmapGreenBits {
    BITMAP_GREEN_BITS_1555 = 5,
    BITMAP_GREEN_BITS_565 = 6
};

enum {
    GREEN_MASK_565 = 0x7e0
};

// Bitmap16Bit (resource lineage).
class Bitmap16Bit : public resource {
public:
    typedef unsigned short TPixel;

    // Slot 2 reports the resource's total in-memory extent: the
    // 0x38-byte object plus DataSize.
    virtual ~Bitmap16Bit();
    void clear();
    // PCX bytes are BGR, so its first byte uses blue_mask.
    static unsigned int red_mask;
    static unsigned int green_mask;
    static unsigned int blue_mask;

private:
    int DataSize;
    int ImageSize;
    int Width;
    int Height;
    int Pitch;
    unsigned short* map;
    bool referenced;

public:
    virtual unsigned int getSize() const;
    Bitmap16Bit(int w, int h);
    Bitmap16Bit(const char* name, int w, int h);
    Bitmap16Bit(const char* name, int w, int h,
                const unsigned short* data, int size);
    Bitmap16Bit(const char* name, const char* path);
    void import(int w, int h, const unsigned short* data, int size);
    void reference(int w, int h, int pitch, unsigned short* data);

    static void SetPixelFormat(unsigned int red, unsigned int green, unsigned int blue);
    void Draw(int sx, int sy, int sw, int sh, unsigned short* dst, int dx, int dy, int dw, int dh, int dpitch, bool alpha) const;

    void Draw(int sx, int sy, int sw, int sh,
              Bitmap16Bit* dst, int dx, int dy, bool alpha) const;
    void Grab(const unsigned short* src, int sx, int sy, int sw, int sh, int spitch);

    void Grab(const Bitmap16Bit* src, int sx, int sy);
    // TWO independent callers pin it: textWidget::Draw's back-colour
    // fill.
    void FillRect(int x, int y, int w, int h, unsigned short color);
    void FrameRect(int x, int y, int w, int h, unsigned short color);
    void Darken(int x, int y, int w, int h);
    void Darken(int x, int y, int w, int h, Bitmap816* mask,
                int sx, int sy);
    void Colorize(int x, int y, int width, int height, unsigned short color);
    void Colorize(int x, int y, int w, int h, float hue, float saturation);
    void Gray(int x, int y, int w, int h);
    void GrabAndBlur(const Bitmap16Bit* src, int sx, int sy);

    int GetDataSize() const { return DataSize; }
    int GetImageSize() const { return ImageSize; }

    int GetWidth() const { return Width; }

    int GetHeight() const { return Height; }

    int GetPitch() const { return Pitch; }

    unsigned short* GetMap(int x, int y);
    const unsigned short* GetMap(int x, int y) const;
    void Remap(int old_green_bits);

private:
    int importPCXFile(const char* filename);
};

inline void Bitmap16Bit::SetPixelFormat(unsigned int red, unsigned int green, unsigned int blue)
{
    red_mask = red;
    green_mask = green;
    blue_mask = blue;
}

inline unsigned short* Bitmap16Bit::GetMap(int x, int y)
{
    // Add the byte row stride, then the pixel offset.
    return reinterpret_cast<unsigned short*>(
        reinterpret_cast<unsigned char*>(map) + y * Pitch
        + x * sizeof(*map));
}

inline const unsigned short* Bitmap16Bit::GetMap(int x, int y) const
{
    return reinterpret_cast<const unsigned short*>(
        reinterpret_cast<const unsigned char*>(map) + y * Pitch
        + x * sizeof(*map));
}

inline void Bitmap16Bit::Draw(int sx, int sy, int sw, int sh,
                              Bitmap16Bit* dst, int dx, int dy, bool alpha) const
{
    Draw(sx, sy, sw, sh, dst->GetMap(0, 0),
         dx, dy, dst->GetWidth(), dst->GetHeight(), dst->GetPitch(),
         alpha);
}

// This header forwarding overload calls
// GetMap/GetWidth/GetHeight/GetPitch and then the raw six-argument
// Grab.
inline void Bitmap16Bit::Grab(const Bitmap16Bit* src, int sx, int sy)
{
    Grab(src->GetMap(0, 0), sx, sy, src->GetWidth(), src->GetHeight(),
         src->GetPitch());
}

#endif

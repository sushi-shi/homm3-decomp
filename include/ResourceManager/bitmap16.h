#ifndef HOMM3_BITMAP16_H
#define HOMM3_BITMAP16_H

#include "resource.h"
#include "truecolor.h"

class Bitmap816;

// The two green-channel widths of a 16-bit screen. On a mode change
// wingraph passes the old width to Remap. SmackManager::SetPixelFormat
// counts the bits in the green mask to choose a Smacker buffer format.
enum EBitmapGreenBits {
    BITMAP_GREEN_BITS_1555 = 5,
    BITMAP_GREEN_BITS_565 = 6
};

// A bitmap either owns its pixel data or references another buffer.
// Pitch counts bytes from one row to the next. The pixels are 16-bit, or
// 32-bit in the true-colour modes (truecolor.h): GetMap steps by the
// pixel size and keeps its 16-bit type, and GetMap32 gives the same
// address as a 32-bit pixel.
class Bitmap16Bit : public resource {
public:
    typedef unsigned short TPixel;

    virtual ~Bitmap16Bit();
    void clear();
    // PCX triples arrive in blue, green, red order.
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
    virtual int get_memory_usage() const;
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
    void FillRect(int x, int y, int w, int h, unsigned short color);
    void FrameRect(int x, int y, int w, int h, unsigned short color);
    void Darken(int x, int y, int w, int h);
    void Darken(int x, int y, int w, int h, Bitmap816* mask,
                int sx, int sy);
    // Where the mask is nonzero: a quarter of the brightness, or five
    // eighths of the colour and three eighths white. Clipped at every edge.
    void DarkenToQuarter(int x, int y, int w, int h, Bitmap816* mask,
                         int sx, int sy);
    void Lighten(int x, int y, int w, int h, Bitmap816* mask,
                 int sx, int sy);
    void Colorize(int x, int y, int width, int height, unsigned short color);
    void Colorize(float hue, float saturation);
    void Colorize(int x, int y, int w, int h, float hue, float saturation);
    void Gray();
    void Gray(int x, int y, int w, int h);
    void GrabAndBlur(const Bitmap16Bit* src, int sx, int sy);

    int GetDataSize() const { return DataSize; }
    int GetImageSize() const { return ImageSize; }

    int GetWidth() const { return Width; }

    int GetHeight() const { return Height; }

    int GetPitch() const { return Pitch; }

    unsigned short* GetMap(int x = 0, int y = 0);
    const unsigned short* GetMap(int x, int y) const;
    TPixel32* GetMap32(int x = 0, int y = 0);
    const TPixel32* GetMap32(int x, int y) const;
    void Remap(int old_green_bits);

private:
    int importPCXFile(const char* filename);
    void ShadeMasked(int x, int y, int w, int h, Bitmap816* mask,
                     int sx, int sy, bool lighten);
};

inline void Bitmap16Bit::SetPixelFormat(unsigned int red, unsigned int green, unsigned int blue)
{
    red_mask = red;
    green_mask = green;
    blue_mask = blue;
}

inline unsigned short* Bitmap16Bit::GetMap(int x, int y)
{
    return reinterpret_cast<unsigned short*>(
        reinterpret_cast<unsigned char*>(map) + y * Pitch
        + x * ScreenPixelSize());
}

inline const unsigned short* Bitmap16Bit::GetMap(int x, int y) const
{
    return reinterpret_cast<const unsigned short*>(
        reinterpret_cast<const unsigned char*>(map) + y * Pitch
        + x * ScreenPixelSize());
}

inline TPixel32* Bitmap16Bit::GetMap32(int x, int y)
{
    return reinterpret_cast<TPixel32*>(GetMap(x, y));
}

inline const TPixel32* Bitmap16Bit::GetMap32(int x, int y) const
{
    return reinterpret_cast<const TPixel32*>(GetMap(x, y));
}

inline void Bitmap16Bit::Draw(int sx, int sy, int sw, int sh,
                              Bitmap16Bit* dst, int dx, int dy, bool alpha) const
{
    Draw(sx, sy, sw, sh, dst->GetMap(),
         dx, dy, dst->GetWidth(), dst->GetHeight(), dst->GetPitch(),
         alpha);
}

inline void Bitmap16Bit::Grab(const Bitmap16Bit* src, int sx, int sy)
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

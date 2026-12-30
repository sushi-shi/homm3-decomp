#include <assert.h>
#include <limits>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "bitmap16.h"

#include "bitmap816.h"
#include "hsv.h"
#include "pcx.h"

// SetPixelFormat supplies these masks for the current display mode.
unsigned int Bitmap16Bit::green_mask;
unsigned int Bitmap16Bit::blue_mask;
unsigned int Bitmap16Bit::red_mask;

// The screen format (truecolor.h); 16-bit until the presenter chooses.
static bool s_trueColorScreen = false;

bool TrueColorScreen()
{
    return s_trueColorScreen;
}

void SetTrueColorScreen(bool trueColor)
{
    s_trueColorScreen = trueColor;
}

// Where the channels of a screen pixel lie: the display's 16-bit masks or
// the bytes of a 32-bit pixel.
struct TChannelMasks {
    unsigned int red;
    unsigned int green;
    unsigned int blue;
};

static TChannelMasks ScreenChannels()
{
    TChannelMasks masks;
    if (TrueColorScreen()) {
        masks.red = 0xff0000;
        masks.green = 0xff00;
        masks.blue = 0xff;
    } else {
        masks.red = Bitmap16Bit::red_mask;
        masks.green = Bitmap16Bit::green_mask;
        masks.blue = Bitmap16Bit::blue_mask;
    }
    return masks;
}

// The bias puts the rounded integer in the low 32 bits of the double.
static long ftol(double d)
{
    const unsigned long magic = 0x59c00000;
    d += *static_cast<const float*>(static_cast<const void*>(&magic));
    return *static_cast<long*>(static_cast<void*>(&d));
}

// Windows owns a heap buffer.
Bitmap16Bit::Bitmap16Bit(int w, int h)
    : resource(NULL, RType_null),
      ImageSize(w * h * ScreenPixelSize()), Width(w), Height(h),
      Pitch(w * ScreenPixelSize())
{
    DataSize = ImageSize;

    if (w && h) {
        map = new unsigned short[DataSize / 2];
        referenced = false;
    } else {
        map = NULL;
    }
}

Bitmap16Bit::Bitmap16Bit(const char* name, int w, int h)
    : resource(name, RType_bitmap16),
      ImageSize(w * h * ScreenPixelSize()), Width(w), Height(h),
      Pitch(w * ScreenPixelSize()),
      referenced(false)
{
    assert(w >= 0);
    assert(h >= 0);
    DataSize = ImageSize;

    if (w > 0 && h > 0)
        map = new unsigned short[DataSize / 2];
    else
        map = NULL;
}

Bitmap16Bit::Bitmap16Bit(const char* name, int w, int h,
                         const unsigned short* data, int size)
    : resource(name, RType_bitmap16),
      ImageSize(w * h * ScreenPixelSize()), Width(w), Height(h),
      Pitch(w * ScreenPixelSize())
{
    DataSize = size ? size : ImageSize;
    map = new unsigned short[DataSize / 2];
    if (map)
        memcpy(map, data, DataSize);
    referenced = false;
}

Bitmap16Bit::Bitmap16Bit(const char* name, const char* path)
    : resource(name, RType_bitmap16),
      DataSize(0), ImageSize(0), Width(0), Height(0), Pitch(0), map(NULL)
{
    char fileName[MAX_PATH + 1];
    strcpy(fileName, path);
    strcat(fileName, name);
    importPCXFile(fileName);
    referenced = false;
}

Bitmap16Bit::~Bitmap16Bit()
{
    if (map && !referenced)
        delete[] map;
}

// The two 16-bit formats share the same blue bits.
//
//   1555    A RRRRR GGGGG BBBBB
//   0565    RRRRR GGGGGG BBBBB
//   8888    A0000000 RRRRR000 GGGGG000 BBBBB000   (from 1555)
unsigned long color1555to8888(unsigned short color)
{
    unsigned long result = (color & 0x8000) << 16;
    result |= (color & 0x7c00) << 9;
    result |= (color & 0x3e0) << 6;
    result |= (color & 0x1f) << 3;
    return result;
}

unsigned long color0565to8888(unsigned short color)
{
    unsigned long result = (color & 0xf800) << 8;
    result |= (color & 0x7e0) << 5;
    result |= (color & 0x1f) << 3;
    return result;
}

unsigned short color8888to1555(unsigned long color)
{
    unsigned long result = (color & 0xf8) >> 3;
    result |= (color & 0xf800) >> 6;
    result |= (color & 0xf80000) >> 9;
    result |= (color & 0x80000000) >> 16;
    return static_cast<unsigned short>(result);
}

unsigned short color8888to0565(unsigned long color)
{
    unsigned long result = (color & 0xf8) >> 3;
    result |= (color & 0xfc00) >> 5;
    result |= (color & 0xf80000) >> 8;
    return static_cast<unsigned short>(result);
}

// The 32-bit format has one layout, so only 16-bit pixels are remapped.
void Bitmap16Bit::Remap(int old_green_bits)
{
    if (TrueColorScreen())
        return;

    if (old_green_bits == BITMAP_GREEN_BITS_565)
        assert(green_mask != 0x7e0);
    else
        assert(green_mask == 0x7e0);

    for (int col = 0; col < Width; col++) {
        for (int row = 0; row < Height; row++) {
            unsigned short* pixel = GetMap(col, row);
            unsigned long color;
            if (old_green_bits == BITMAP_GREEN_BITS_565) {
                color = color0565to8888(*pixel);
                *pixel = color8888to1555(color);
            } else {
                color = color1555to8888(*pixel);
                *pixel = color8888to0565(color);
            }
        }
    }
}

int Bitmap16Bit::get_memory_usage() const
{
    return sizeof(*this) + DataSize;
}

void Bitmap16Bit::import(int w, int h, const unsigned short* data, int size)
{
    clear();
    Width = w;
    Height = h;
    Pitch = w * ScreenPixelSize();
    ImageSize = w * h * ScreenPixelSize();
    DataSize = size ? size : ImageSize;
    map = new unsigned short[DataSize / 2];
    if (map)
        memcpy(map, data, DataSize);
    referenced = false;
}

void Bitmap16Bit::reference(int w, int h, int pitch, unsigned short* data)
{
    clear();
    Width = w;
    Height = h;
    Pitch = pitch;
    ImageSize = w * h * ScreenPixelSize();
    DataSize = ImageSize;
    map = data;
    referenced = true;
}

// A borrowed buffer stays with its owner.
void Bitmap16Bit::clear()
{
    Width = 0;
    Height = 0;
    DataSize = 0;
    ImageSize = 0;
    if (map) {
        if (!referenced)
            delete[] map;
        map = NULL;
        referenced = false;
    }
}

int Bitmap16Bit::importPCXFile(const char* filename)
{
    imgdes pcxfile;
    int result;
    PcxData pdat;

    result = pcxinfo(filename, &pdat);
    if (result)
        return 1;

    Width = pdat.width;
    Height = pdat.length;
    Pitch = pdat.width * 2;
    ImageSize = Width * Height * 2;
    DataSize = ImageSize;
    map = new unsigned short[DataSize / 2];
    if (!map)
        return 2;

    result = allocimage(&pcxfile, pdat.width, pdat.length,
                        pdat.BPPixel * pdat.Nplanes);
    result = loadpcx(filename, &pcxfile);
    result = flipimage(&pcxfile, &pcxfile);
    for (int y = 0; y < Height; ++y) {
        // Retail bug: Advance by Width bytes while copying Width words.
        // Adjacent rows overlap by half a scanline.
        unsigned char* src = pcxfile.ibuff + y * pcxfile.buffwidth;
        unsigned char* dst = reinterpret_cast<unsigned char*>(map) + y * Width;
        memcpy(dst, src, Width * sizeof(unsigned short));
    }
    freeimage(&pcxfile);
    return 0;
}

// The pixel loops below are written once for both screen formats: the
// pixel type is TPixel16 or TPixel32, and the masks are the display's or
// the 32-bit format's bytes.

template <class TPixel>
static void CopyRows(const TPixel* src, int spitch, TPixel* dst, int dpitch,
                     int sw, int sh, bool alpha)
{
    // With alpha enabled, pixel value 1 leaves the destination intact.
    if (alpha) {
        for (int row = 0; row < sh; ++row) {
            TPixel* out = dst;
            const TPixel* in = src;
            for (int col = 0; col < sw; ++col) {
                if (*in != static_cast<TPixel>(alpha))
                    *out = *in;
                ++in;
                ++out;
            }
            src = reinterpret_cast<const TPixel*>(
                reinterpret_cast<const unsigned char*>(src) + spitch);
            dst = reinterpret_cast<TPixel*>(
                reinterpret_cast<unsigned char*>(dst) + dpitch);
        }
    } else {
        for (int row = 0; row < sh; ++row) {
            memcpy(dst, src, sw * sizeof(TPixel));
            src = reinterpret_cast<const TPixel*>(
                reinterpret_cast<const unsigned char*>(src) + spitch);
            dst = reinterpret_cast<TPixel*>(
                reinterpret_cast<unsigned char*>(dst) + dpitch);
        }
    }
}

// Clip against the destination. At the left and top edges, skip the
// corresponding source pixels.
void Bitmap16Bit::Draw(int sx, int sy, int sw, int sh,
                       unsigned short* dst, int dx, int dy, int dw,
                       int dh, int dpitch, bool alpha) const
{
    if (dx < 0) {
        sx += -dx;
        sw -= -dx;
        dx = 0;
    }
    if (dy < 0) {
        sy += -dy;
        sh -= -dy;
        dy = 0;
    }
    if (dx + sw > dw)
        sw = dw - dx;
    if (dy + sh > dh)
        sh = dh - dy;
    if (sw <= 0 || sh <= 0)
        return;

    const unsigned short* src = GetMap(sx, sy);
    dst = reinterpret_cast<unsigned short*>(
        reinterpret_cast<unsigned char*>(dst) + dy * dpitch
        + dx * ScreenPixelSize());
    if (TrueColorScreen()) {
        CopyRows(reinterpret_cast<const TPixel32*>(src), Pitch,
                 reinterpret_cast<TPixel32*>(dst), dpitch, sw, sh, alpha);
    } else {
        CopyRows(src, Pitch, dst, dpitch, sw, sh, alpha);
    }
}

// A negative source origin leaves the leading destination pixels alone.
void Bitmap16Bit::Grab(const unsigned short* src, int sx, int sy,
                       int sw, int sh, int spitch)
{
    int dx = 0;
    int dy = 0;
    int w = Width;
    int h = Height;

    if (sx < 0) {
        dx += -sx;
        w -= -sx;
        sx = 0;
    }
    if (sy < 0) {
        dy += -sy;
        h -= -sy;
        sy = 0;
    }
    if (w > sw - sx)
        w = sw - sx;
    if (h > sh - sy)
        h = sh - sy;

    if (w <= 0 || h <= 0)
        return;

    unsigned char* dst = reinterpret_cast<unsigned char*>(GetMap(dx, dy));
    const unsigned char* source = reinterpret_cast<const unsigned char*>(src)
                                + sy * spitch + sx * ScreenPixelSize();
    for (int row = 0; row < h; ++row) {
        memcpy(dst, source, w * ScreenPixelSize());
        dst += Pitch;
        source += spitch;
    }
}

template <class TPixel>
static void FillRows(TPixel* dst, int pitch, int w, int h, TPixel color)
{
    for (int row = 0; row < h; ++row) {
        TPixel* pixel = dst;
        for (int col = 0; col < w; ++col)
            *pixel++ = color;
        dst = reinterpret_cast<TPixel*>(
            reinterpret_cast<unsigned char*>(dst) + pitch);
    }
}

// The rectangle operations clip the right and bottom edges only.
// The final row advance can leave an unused pointer beyond the bitmap.
//
// In the 32-bit format the rectangle is clipped at the left and top as
// well, and the colour is stored as it is, not widened: black and the
// transparent key 1 come out as meant, any other 16-bit colour shows as
// a dark blue-green. The HD edition's true colour fills so, and the game
// keeps its look.
void Bitmap16Bit::FillRect(int x, int y, int w, int h, unsigned short color)
{
    if (TrueColorScreen()) {
        if (x < 0) {
            w += x;
            x = 0;
        }
        if (y < 0) {
            h += y;
            y = 0;
        }
    }
    if (w > Width - x)
        w = Width - x;
    if (h > Height - y)
        h = Height - y;
    if (!w || !h)
        return;

    if (TrueColorScreen()) {
        if (w < 0 || h < 0)
            return;
        FillRows(GetMap32(x, y), Pitch, w, h, static_cast<TPixel32>(color));
    } else {
        FillRows(GetMap(x, y), Pitch, w, h, color);
    }
}

template <class TPixel>
static void FrameRows(TPixel* dst, int pitch, int w, int h, TPixel color)
{
    for (int row = 0; row < h; ++row) {
        TPixel* pixel = dst;
        if (row == 0 || row == h - 1) {
            for (int col = 0; col < w; ++col)
                *pixel++ = color;
        } else {
            pixel[0] = color;
            pixel[w - 1] = color;
        }
        dst = reinterpret_cast<TPixel*>(
            reinterpret_cast<unsigned char*>(dst) + pitch);
    }
}

// Only the first and last pixels of an interior row belong to the frame.
// The 16-bit colour is RGB565 in the 32-bit format and widened.
void Bitmap16Bit::FrameRect(int x, int y, int w, int h,
                            unsigned short color)
{
    if (w > Width - x)
        w = Width - x;
    if (h > Height - y)
        h = Height - y;
    if (!w || !h)
        return;

    if (TrueColorScreen())
        FrameRows(GetMap32(x, y), Pitch, w, h, Pixel32FromRGB565(color));
    else
        FrameRows(GetMap(x, y), Pitch, w, h, color);
}

// Halve the three channels of every pixel together.
template <class TPixel>
static void DarkenRows(TPixel* row, int pitch, int w, int h,
                       unsigned int shift_mask)
{
    for (int iy = 0; iy < h; ++iy) {
        TPixel* pixel = row;
        for (int ix = 0; ix < w; ++ix) {
            *pixel = static_cast<TPixel>((*pixel >> 1) & shift_mask);
            ++pixel;
        }

        row = reinterpret_cast<TPixel*>(
            reinterpret_cast<unsigned char*>(row) + pitch);
    }
}

// The mask of a halved pixel: each channel loses its top bit.
static unsigned int HalvingMask()
{
    if (TrueColorScreen())
        return kPixel32HalfMask;
    return (Bitmap16Bit::red_mask & (Bitmap16Bit::red_mask >> 1))
        | (Bitmap16Bit::green_mask & (Bitmap16Bit::green_mask >> 1))
        | (Bitmap16Bit::blue_mask & (Bitmap16Bit::blue_mask >> 1));
}

// Halve the three channels together. The rectangle is clipped at all four
// edges; the original clipped only the right and bottom edges and wrote
// before the bitmap for a rectangle starting left of or above it.
void Bitmap16Bit::Darken(int x, int y, int w, int h)
{
    if (x < 0) {
        w += x;
        x = 0;
    }
    if (y < 0) {
        h += y;
        y = 0;
    }
    if (w > Width - x)
        w = Width - x;
    if (h > Height - y)
        h = Height - y;

    if (w <= 0 || h <= 0)
        return;

    unsigned int shift_mask = HalvingMask();
    if (TrueColorScreen())
        DarkenRows(GetMap32(x, y), Pitch, w, h, shift_mask);
    else
        DarkenRows(GetMap(x, y), Pitch, w, h, shift_mask);
}

template <class TPixel>
static void DarkenMaskedRows(TPixel* row, int pitch, int w, int h,
                             const Bitmap816* mask, unsigned char* maskRow,
                             unsigned int shift_mask)
{
    for (int iy = 0; iy < h; ++iy) {
        unsigned char* maskPixel = maskRow;
        TPixel* pixel = row;
        for (int ix = 0; ix < w; ++ix) {
            if (*maskPixel) {
                *pixel = static_cast<TPixel>((*pixel >> 1) & shift_mask);
            }
            ++maskPixel;
            ++pixel;
        }
        maskRow += mask->GetPitch();
        row = reinterpret_cast<TPixel*>(
            reinterpret_cast<unsigned char*>(row) + pitch);
    }
}

// Darken where the mask is nonzero. Its first row uses the stored pitch,
// but Bitmap816::GetPitch advances subsequent rows by the image width.
void Bitmap16Bit::Darken(int x, int y, int w, int h, Bitmap816* mask,
                         int sx, int sy)
{
    if (w > Width - x)
        w = Width - x;
    if (h > Height - y)
        h = Height - y;

    if (!w || !h)
        return;

    unsigned int shift_mask = HalvingMask();
    unsigned char* maskRow = mask->GetMap(sx, sy);
    if (TrueColorScreen()) {
        DarkenMaskedRows(GetMap32(x, y), Pitch, w, h, mask, maskRow,
                         shift_mask);
    } else {
        DarkenMaskedRows(GetMap(x, y), Pitch, w, h, mask, maskRow,
                         shift_mask);
    }
}

// A pixel at a quarter of its brightness, or lightened to five eighths of
// its colour and three eighths white, channel by channel. The 16-bit
// channels follow the display's masks.
static unsigned int QuarteringMask()
{
    return (Bitmap16Bit::red_mask & (Bitmap16Bit::red_mask >> 2))
        | (Bitmap16Bit::green_mask & (Bitmap16Bit::green_mask >> 2))
        | (Bitmap16Bit::blue_mask & (Bitmap16Bit::blue_mask >> 2));
}

static unsigned short LightenedPixel(unsigned int pixel)
{
    const unsigned int masks[3] = {
        Bitmap16Bit::red_mask, Bitmap16Bit::green_mask, Bitmap16Bit::blue_mask
    };
    unsigned int result = 0;
    for (int channel = 0; channel < 3; ++channel) {
        const unsigned int mask = masks[channel];
        result |= (((pixel & mask) * 5 + mask * 3) >> 3) & mask;
    }
    return static_cast<unsigned short>(result);
}

static TPixel32 LightenedPixel32(TPixel32 pixel)
{
    TPixel32 result = 0;
    for (int shift = 0; shift < 24; shift += 8) {
        const TPixel32 channel = (pixel >> shift) & 0xff;
        result |= ((channel * 5 + 0xff * 3) >> 3) << shift;
    }
    return result;
}

template <class TPixel>
static void ShadeMaskedRows(TPixel* row, int pitch, int w, int h,
                            const unsigned char* maskRow, int maskPitch,
                            bool lighten)
{
    const unsigned int quarterMask = sizeof(TPixel) == 4
        ? kPixel32QuarterMask : QuarteringMask();
    for (int iy = 0; iy < h; ++iy) {
        const unsigned char* maskPixel = maskRow;
        TPixel* pixel = row;
        for (int ix = 0; ix < w; ++ix) {
            if (*maskPixel) {
                if (!lighten)
                    *pixel = static_cast<TPixel>((*pixel >> 2) & quarterMask);
                else if (sizeof(TPixel) == 4)
                    *pixel = static_cast<TPixel>(LightenedPixel32(*pixel));
                else
                    *pixel = static_cast<TPixel>(LightenedPixel(*pixel));
            }
            ++maskPixel;
            ++pixel;
        }
        maskRow += maskPitch;
        row = reinterpret_cast<TPixel*>(
            reinterpret_cast<unsigned char*>(row) + pitch);
    }
}

void Bitmap16Bit::ShadeMasked(int x, int y, int w, int h, Bitmap816* mask,
                              int sx, int sy, bool lighten)
{
    if (x < 0) {
        w += x;
        sx -= x;
        x = 0;
    }
    if (y < 0) {
        h += y;
        sy -= y;
        y = 0;
    }
    if (w > Width - x)
        w = Width - x;
    if (h > Height - y)
        h = Height - y;
    if (w > mask->GetWidth() - sx)
        w = mask->GetWidth() - sx;
    if (h > mask->GetHeight() - sy)
        h = mask->GetHeight() - sy;
    if (w <= 0 || h <= 0)
        return;

    const unsigned char* maskRow = mask->GetMap(sx, sy);
    if (TrueColorScreen())
        ShadeMaskedRows(GetMap32(x, y), Pitch, w, h, maskRow, mask->GetPitch(), lighten);
    else
        ShadeMaskedRows(GetMap(x, y), Pitch, w, h, maskRow, mask->GetPitch(), lighten);
}

void Bitmap16Bit::DarkenToQuarter(int x, int y, int w, int h, Bitmap816* mask,
                                  int sx, int sy)
{
    ShadeMasked(x, y, w, h, mask, sx, sy, false);
}

void Bitmap16Bit::Lighten(int x, int y, int w, int h, Bitmap816* mask,
                          int sx, int sy)
{
    ShadeMasked(x, y, w, h, mask, sx, sy, true);
}

// In the 32-bit format the area turns grey instead (the brightest channel
// of each pixel in all three): the HD edition's true colour reads the
// 16-bit colour as if it were a 32-bit one and passes its hue and
// saturation on as whole numbers, which leaves a saturation of zero. The
// game keeps that look.
void Bitmap16Bit::Colorize(int x, int y, int width, int height,
                           unsigned short color)
{
    if (TrueColorScreen()) {
        Colorize(x, y, width, height, 0.0f, 0.0f);
        return;
    }

    float redLevel = static_cast<float>(color & Bitmap16Bit::red_mask)
                       / static_cast<float>(Bitmap16Bit::red_mask);
    float greenLevel = static_cast<float>(color & Bitmap16Bit::green_mask)
                        / static_cast<float>(Bitmap16Bit::green_mask);
    float blueLevel = static_cast<float>(color & Bitmap16Bit::blue_mask)
                      / static_cast<float>(Bitmap16Bit::blue_mask);

    float hue;
    float saturation;
    float min;
    float max;

    max = redLevel > greenLevel ? redLevel : greenLevel;
    if (max < blueLevel)
        max = blueLevel;

    min = redLevel > greenLevel ? greenLevel : redLevel;
    if (min > blueLevel)
        min = blueLevel;

    // Only the hue and saturation carry over to the image.
    saturation = max != 0.0 ? (max - min) / max : 0.0f;

    if (saturation == 0.0) {
        hue = 0.0f;
    } else {
        float span = max - min;
        if (redLevel == max)
            hue = (greenLevel - blueLevel) / span;
        else if (greenLevel == max)
            hue = (blueLevel - redLevel) / span + 2.0f;
        else
            hue = (redLevel - greenLevel) / span + 4.0f;
        hue *= 60.0f;
        if (hue < 0.0)
            hue += 360.0f;
    }
    hue /= 360.0f;
    Colorize(x, y, width, height, hue, saturation);
}

template <class TPixel>
static void ColorizeRows(TPixel* row, int pitch, int w, int h,
                         const TChannelMasks& mask, float hue,
                         float saturation)
{
    const unsigned int red_norm =
        std::numeric_limits<int>::max() / mask.red;
    const unsigned int green_norm =
        std::numeric_limits<int>::max() / mask.green;
    const unsigned int blue_norm =
        std::numeric_limits<int>::max() / mask.blue;

    for (int i = 0; i < h; ++i) {
        TPixel* pixel = row;
        for (int j = 0; j < w; ++j) {
            unsigned int r = (*pixel & mask.red) * red_norm;
            unsigned int g = (*pixel & mask.green) * green_norm;
            unsigned int b = (*pixel & mask.blue) * blue_norm;

            const float v = static_cast<float>(__max(__max(r, g), b));
            const float f =
                static_cast<float>(fmod(hue * 6.0f, 1.0));
            const float p = v * (1.0f - saturation);
            const float q = v * (1.0f - saturation * f);
            const float t = v * (1.0f - saturation * (1.0f - f));

            switch (static_cast<int>(hue * 6.0f)) {
            case HSV_RED_SECTOR:
                r = ftol(v);
                g = ftol(t);
                b = ftol(p);
                break;
            case HSV_YELLOW_SECTOR:
                r = ftol(q);
                g = ftol(v);
                b = ftol(p);
                break;
            case HSV_GREEN_SECTOR:
                r = ftol(p);
                g = ftol(v);
                b = ftol(t);
                break;
            case HSV_CYAN_SECTOR:
                r = ftol(p);
                g = ftol(q);
                b = ftol(v);
                break;
            case HSV_BLUE_SECTOR:
                r = ftol(t);
                g = ftol(p);
                b = ftol(v);
                break;
            case HSV_MAGENTA_SECTOR:
                r = ftol(v);
                g = ftol(p);
                b = ftol(q);
                break;
            }

            *pixel = static_cast<TPixel>(
                ((r / red_norm) & mask.red)
                | ((g / green_norm) & mask.green)
                | ((b / blue_norm) & mask.blue));
            ++pixel;
        }
        row = reinterpret_cast<TPixel*>(
            reinterpret_cast<unsigned char*>(row) + pitch);
    }
}

// Keep each pixel's brightness while replacing its hue and saturation.
// Scale the packed channels to a common range before taking their maximum.
void Bitmap16Bit::Colorize(int x, int y, int w, int h, float hue,
                           float saturation)
{
    if (w > Width - x)
        w = Width - x;
    if (h > Height - y)
        h = Height - y;

    if (!w || !h)
        return;

    const TChannelMasks mask = ScreenChannels();
    if (TrueColorScreen())
        ColorizeRows(GetMap32(x, y), Pitch, w, h, mask, hue, saturation);
    else
        ColorizeRows(GetMap(x, y), Pitch, w, h, mask, hue, saturation);
}

template <class TPixel>
static void GrayRows(TPixel* row, int pitch, int w, int h,
                     const TChannelMasks& mask)
{
    const unsigned int red_norm = std::numeric_limits<int>::max() / mask.red;
    const unsigned int green_norm = std::numeric_limits<int>::max() / mask.green;
    const unsigned int blue_norm = std::numeric_limits<int>::max() / mask.blue;
    for (int i = 0; i < h; ++i) {
        TPixel* pixel = row;
        for (int j = 0; j < w; ++j) {
            unsigned int r = (*pixel & mask.red) * red_norm;
            unsigned int g = (*pixel & mask.green) * green_norm;
            unsigned int b = (*pixel & mask.blue) * blue_norm;
            unsigned int gray = __max(__max(r, g), b);
            *pixel = static_cast<TPixel>(
                ((gray / red_norm) & mask.red) |
                ((gray / green_norm) & mask.green) |
                ((gray / blue_norm) & mask.blue));
            ++pixel;
        }
        row = reinterpret_cast<TPixel*>(
            reinterpret_cast<unsigned char*>(row) + pitch);
    }
}

void Bitmap16Bit::Gray(int x, int y, int w, int h)
{
    if (w > Width - x)
        w = Width - x;
    if (h > Height - y)
        h = Height - y;
    if (!w || !h)
        return;

    const TChannelMasks mask = ScreenChannels();
    if (TrueColorScreen())
        GrayRows(GetMap32(x, y), Pitch, w, h, mask);
    else
        GrayRows(GetMap(x, y), Pitch, w, h, mask);
}

// Add one sample's channels to the sums.
template <class TPixel>
static inline void AddSample(TPixel color, const TChannelMasks& mask,
                             unsigned int& r, unsigned int& g,
                             unsigned int& b)
{
    r += color & mask.red;
    g += color & mask.green;
    b += color & mask.blue;
}

// Average the four neighbors in each direction, skipping the center and
// any samples beyond the source edges.
//
//     #
//     #
//     #
//     #
// ####.####   . = center, # = sample
//     #
//     #
//     #
//     #
template <class TPixel>
static void BlurRows(TPixel* dst_row, int pitch, const TPixel* src_row,
                     int sp, int sx, int sy, int sw, int sh, int w, int h,
                     const TChannelMasks& mask)
{
    for (int y = 0; y < h; ++y) {
        TPixel* d = dst_row;
        const TPixel* s = src_row;
        for (int x = 0; x < w; ++x) {
            unsigned int r = 0;
            unsigned int g = 0;
            unsigned int b = 0;
            int spp = sp / static_cast<int>(sizeof(TPixel));
            if (sx + x >= 4 && sx + x < sw - 4 &&
                sy + y >= 4 && sy + y < sh - 4) {
                AddSample(s[-4], mask, r, g, b);
                AddSample(s[-3], mask, r, g, b);
                AddSample(s[-2], mask, r, g, b);
                AddSample(s[-1], mask, r, g, b);
                AddSample(s[1], mask, r, g, b);
                AddSample(s[2], mask, r, g, b);
                AddSample(s[3], mask, r, g, b);
                AddSample(s[4], mask, r, g, b);
                AddSample(*(s - spp * 4), mask, r, g, b);
                AddSample(*(s - spp * 3), mask, r, g, b);
                AddSample(*(s - spp * 2), mask, r, g, b);
                AddSample(*(s - spp), mask, r, g, b);
                AddSample(s[spp], mask, r, g, b);
                AddSample(s[spp * 2], mask, r, g, b);
                AddSample(s[spp * 3], mask, r, g, b);
                AddSample(s[spp * 4], mask, r, g, b);
                r = (r / 16) & mask.red;
                g = (g / 16) & mask.green;
                b = (b / 16) & mask.blue;
            } else {
                int count = 0;
                if (sx + x - 4 >= 0) {
                    AddSample(s[-4], mask, r, g, b);
                    ++count;
                }
                if (sx + x - 3 >= 0) {
                    AddSample(s[-3], mask, r, g, b);
                    ++count;
                }
                if (sx + x - 2 >= 0) {
                    AddSample(s[-2], mask, r, g, b);
                    ++count;
                }
                if (sx + x - 1 >= 0) {
                    AddSample(s[-1], mask, r, g, b);
                    ++count;
                }
                if (sx + x + 1 < sw) {
                    AddSample(s[1], mask, r, g, b);
                    ++count;
                }
                if (sx + x + 2 < sw) {
                    AddSample(s[2], mask, r, g, b);
                    ++count;
                }
                if (sx + x + 3 < sw) {
                    AddSample(s[3], mask, r, g, b);
                    ++count;
                }
                if (sx + x + 4 < sw) {
                    AddSample(s[4], mask, r, g, b);
                    ++count;
                }
                if (sy + y - 4 >= 0) {
                    AddSample(*(s - spp * 4), mask, r, g, b);
                    ++count;
                }
                if (sy + y - 3 >= 0) {
                    AddSample(*(s - spp * 3), mask, r, g, b);
                    ++count;
                }
                if (sy + y - 2 >= 0) {
                    AddSample(*(s - spp * 2), mask, r, g, b);
                    ++count;
                }
                if (sy + y - 1 >= 0) {
                    AddSample(*(s - spp), mask, r, g, b);
                    ++count;
                }
                if (sy + y + 1 < sh) {
                    AddSample(s[spp], mask, r, g, b);
                    ++count;
                }
                if (sy + y + 2 < sh) {
                    AddSample(s[spp * 2], mask, r, g, b);
                    ++count;
                }
                if (sy + y + 3 < sh) {
                    AddSample(s[spp * 3], mask, r, g, b);
                    ++count;
                }
                if (sy + y + 4 < sh) {
                    AddSample(s[spp * 4], mask, r, g, b);
                    ++count;
                }
                r = (r / count) & mask.red;
                g = (g / count) & mask.green;
                b = (b / count) & mask.blue;
            }
            *d++ = static_cast<TPixel>(r | g | b);
            ++s;
        }
        src_row = reinterpret_cast<const TPixel*>(
            reinterpret_cast<const unsigned char*>(src_row) + sp);
        dst_row = reinterpret_cast<TPixel*>(
            reinterpret_cast<unsigned char*>(dst_row) + pitch);
    }
}

void Bitmap16Bit::GrabAndBlur(const Bitmap16Bit* src, int sx, int sy)
{
    int w = Width;
    int h = Height;
    int sw = src->GetWidth();
    int sh = src->GetHeight();
    int sp = src->GetPitch();
    if (w > sw - sx)
        w = sw - sx;
    if (h > sh - sy)
        h = sh - sy;

    const TChannelMasks mask = ScreenChannels();
    if (TrueColorScreen()) {
        BlurRows(GetMap32(), Pitch, src->GetMap32(sx, sy), sp,
                 sx, sy, sw, sh, w, h, mask);
    } else {
        BlurRows(GetMap(), Pitch, src->GetMap(sx, sy), sp,
                 sx, sy, sw, sh, w, h, mask);
    }
}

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
u32 Bitmap16Bit::green_mask;
u32 Bitmap16Bit::blue_mask;
u32 Bitmap16Bit::red_mask;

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
    u32 red;
    u32 green;
    u32 blue;
};

static TChannelMasks ScreenChannels()
{
    TChannelMasks masks;
    if (TrueColorScreen()) {
        masks.red = kPixel32RedMask;
        masks.green = kPixel32GreenMask;
        masks.blue = kPixel32BlueMask;
    } else {
        masks.red = Bitmap16Bit::red_mask;
        masks.green = Bitmap16Bit::green_mask;
        masks.blue = Bitmap16Bit::blue_mask;
    }
    return masks;
}

// The bias puts the rounded integer in the low 32 bits of the double.
static i32 ftol(double d)
{
    const u32 magic = 0x59c00000;
    d += *static_cast<const float*>(static_cast<const void*>(&magic));
    return *static_cast<i32*>(static_cast<void*>(&d));
}

// Windows owns a heap buffer.
Bitmap16Bit::Bitmap16Bit(i32 w, i32 h)
    : resource(NULL, RType_null),
      ImageSize(w * h * ScreenPixelSize()), Width(w), Height(h),
      Pitch(w * ScreenPixelSize())
{
    DataSize = ImageSize;

    if (w && h) {
        map = new u16[DataSize / 2];
        referenced = false;
    } else {
        map = NULL;
    }
}

Bitmap16Bit::Bitmap16Bit(const char* name, i32 w, i32 h)
    : resource(name, RType_bitmap16),
      ImageSize(w * h * ScreenPixelSize()), Width(w), Height(h),
      Pitch(w * ScreenPixelSize()),
      referenced(false)
{
    assert(w >= 0);
    assert(h >= 0);
    DataSize = ImageSize;

    if (w > 0 && h > 0)
        map = new u16[DataSize / 2];
    else
        map = NULL;
}

Bitmap16Bit::Bitmap16Bit(const char* name, i32 w, i32 h,
                         const u16* data, i32 size)
    : resource(name, RType_bitmap16),
      ImageSize(w * h * ScreenPixelSize()), Width(w), Height(h),
      Pitch(w * ScreenPixelSize())
{
    DataSize = size ? size : ImageSize;
    map = new u16[DataSize / 2];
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
u32 color1555to8888(u16 color)
{
    u32 result = (color & 0x8000) << 16;
    result |= (color & 0x7c00) << 9;
    result |= (color & 0x3e0) << 6;
    result |= (color & 0x1f) << 3;
    return result;
}

u32 color0565to8888(u16 color)
{
    u32 result = (color & 0xf800) << 8;
    result |= (color & 0x7e0) << 5;
    result |= (color & 0x1f) << 3;
    return result;
}

u16 color8888to1555(u32 color)
{
    u32 result = (color & 0xf8) >> 3;
    result |= (color & 0xf800) >> 6;
    result |= (color & 0xf80000) >> 9;
    result |= (color & 0x80000000) >> 16;
    return static_cast<u16>(result);
}

u16 color8888to0565(u32 color)
{
    u32 result = (color & 0xf8) >> 3;
    result |= (color & 0xfc00) >> 5;
    result |= (color & 0xf80000) >> 8;
    return static_cast<u16>(result);
}

// The 32-bit format has one layout, so only 16-bit pixels are remapped.
void Bitmap16Bit::Remap(i32 old_green_bits)
{
    if (TrueColorScreen())
        return;

    if (old_green_bits == BITMAP_GREEN_BITS_565)
        assert(green_mask != 0x7e0);
    else
        assert(green_mask == 0x7e0);

    for (i32 col = 0; col < Width; col++) {
        for (i32 row = 0; row < Height; row++) {
            u16* pixel = GetMap(col, row);
            u32 color;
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

i32 Bitmap16Bit::get_memory_usage() const
{
    return sizeof(*this) + DataSize;
}

void Bitmap16Bit::import(i32 w, i32 h, const u16* data, i32 size)
{
    clear();
    Width = w;
    Height = h;
    Pitch = w * ScreenPixelSize();
    ImageSize = w * h * ScreenPixelSize();
    DataSize = size ? size : ImageSize;
    map = new u16[DataSize / 2];
    if (map)
        memcpy(map, data, DataSize);
    referenced = false;
}

void Bitmap16Bit::reference(i32 w, i32 h, i32 pitch, TScreenPixels data)
{
    clear();
    Width = w;
    Height = h;
    Pitch = pitch;
    ImageSize = w * h * ScreenPixelSize();
    DataSize = ImageSize;
    map = data.As16();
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

i32 Bitmap16Bit::importPCXFile(const char* filename)
{
    imgdes pcxfile;
    i32 result;
    PcxData pdat;

    result = pcxinfo(filename, &pdat);
    if (result)
        return 1;

    Width = pdat.width;
    Height = pdat.length;
    Pitch = pdat.width * 2;
    ImageSize = Width * Height * 2;
    DataSize = ImageSize;
    map = new u16[DataSize / 2];
    if (!map)
        return 2;

    result = allocimage(&pcxfile, pdat.width, pdat.length,
                        pdat.BPPixel * pdat.Nplanes);
    result = loadpcx(filename, &pcxfile);
    result = flipimage(&pcxfile, &pcxfile);
    for (i32 y = 0; y < Height; ++y) {
        // Retail bug: Advance by Width bytes while copying Width words.
        // Adjacent rows overlap by half a scanline.
        u8* src = pcxfile.ibuff + y * pcxfile.buffwidth;
        u8* dst = reinterpret_cast<u8*>(map) + y * Width;
        memcpy(dst, src, Width * sizeof(u16));
    }
    freeimage(&pcxfile);
    return 0;
}

// The pixel loops below are written once for both screen formats: the
// pixel type is TPixel16 or TPixel32, and the masks are the display's or
// the 32-bit format's bytes.

template <class TPixel>
static void CopyRows(const TPixel* src, i32 spitch, TPixel* dst, i32 dpitch,
                     i32 sw, i32 sh, bool alpha)
{
    // With alpha enabled, pixel value 1 leaves the destination intact.
    if (alpha) {
        for (i32 row = 0; row < sh; ++row) {
            TPixel* out = dst;
            const TPixel* in = src;
            for (i32 col = 0; col < sw; ++col) {
                if (*in != static_cast<TPixel>(alpha))
                    *out = *in;
                ++in;
                ++out;
            }
            src = reinterpret_cast<const TPixel*>(
                reinterpret_cast<const u8*>(src) + spitch);
            dst = reinterpret_cast<TPixel*>(
                reinterpret_cast<u8*>(dst) + dpitch);
        }
    } else {
        for (i32 row = 0; row < sh; ++row) {
            memcpy(dst, src, sw * sizeof(TPixel));
            src = reinterpret_cast<const TPixel*>(
                reinterpret_cast<const u8*>(src) + spitch);
            dst = reinterpret_cast<TPixel*>(
                reinterpret_cast<u8*>(dst) + dpitch);
        }
    }
}

// Clip against the destination. At the left and top edges, skip the
// corresponding source pixels.
void Bitmap16Bit::Draw(i32 sx, i32 sy, i32 sw, i32 sh,
                       TScreenPixels dst, i32 dx, i32 dy, i32 dw,
                       i32 dh, i32 dpitch, bool alpha) const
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

    const TScreenPixels first = dst.At(dx, dy, dpitch);
    if (TrueColorScreen())
        CopyRows(GetMap32(sx, sy), Pitch, first.As32(), dpitch, sw, sh, alpha);
    else
        CopyRows(GetMap(sx, sy), Pitch, first.As16(), dpitch, sw, sh, alpha);
}

// A negative source origin leaves the leading destination pixels alone.
void Bitmap16Bit::Grab(const u16* src, i32 sx, i32 sy,
                       i32 sw, i32 sh, i32 spitch)
{
    i32 dx = 0;
    i32 dy = 0;
    i32 w = Width;
    i32 h = Height;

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

    u8* dst = reinterpret_cast<u8*>(GetMap(dx, dy));
    const u8* source = reinterpret_cast<const u8*>(src)
                                + sy * spitch + sx * ScreenPixelSize();
    for (i32 row = 0; row < h; ++row) {
        memcpy(dst, source, w * ScreenPixelSize());
        dst += Pitch;
        source += spitch;
    }
}

template <class TPixel>
static void FillRows(TPixel* dst, i32 pitch, i32 w, i32 h, TPixel color)
{
    for (i32 row = 0; row < h; ++row) {
        TPixel* pixel = dst;
        for (i32 col = 0; col < w; ++col)
            *pixel++ = color;
        dst = reinterpret_cast<TPixel*>(
            reinterpret_cast<u8*>(dst) + pitch);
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
void Bitmap16Bit::FillRect(i32 x, i32 y, i32 w, i32 h, u16 color)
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
static void FrameRows(TPixel* dst, i32 pitch, i32 w, i32 h, TPixel color)
{
    for (i32 row = 0; row < h; ++row) {
        TPixel* pixel = dst;
        if (row == 0 || row == h - 1) {
            for (i32 col = 0; col < w; ++col)
                *pixel++ = color;
        } else {
            pixel[0] = color;
            pixel[w - 1] = color;
        }
        dst = reinterpret_cast<TPixel*>(
            reinterpret_cast<u8*>(dst) + pitch);
    }
}

// Only the first and last pixels of an interior row belong to the frame.
// The 16-bit colour is RGB565 in the 32-bit format and widened.
void Bitmap16Bit::FrameRect(i32 x, i32 y, i32 w, i32 h,
                            u16 color)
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
static void DarkenRows(TPixel* row, i32 pitch, i32 w, i32 h,
                       u32 shift_mask)
{
    for (i32 iy = 0; iy < h; ++iy) {
        TPixel* pixel = row;
        for (i32 ix = 0; ix < w; ++ix) {
            *pixel = static_cast<TPixel>((*pixel >> 1) & shift_mask);
            ++pixel;
        }

        row = reinterpret_cast<TPixel*>(
            reinterpret_cast<u8*>(row) + pitch);
    }
}

// The mask of a halved pixel: each channel loses its top bit.
static u32 HalvingMask()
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
void Bitmap16Bit::Darken(i32 x, i32 y, i32 w, i32 h)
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

    u32 shift_mask = HalvingMask();
    if (TrueColorScreen())
        DarkenRows(GetMap32(x, y), Pitch, w, h, shift_mask);
    else
        DarkenRows(GetMap(x, y), Pitch, w, h, shift_mask);
}

template <class TPixel>
static void DarkenMaskedRows(TPixel* row, i32 pitch, i32 w, i32 h,
                             const Bitmap816* mask, u8* maskRow,
                             u32 shift_mask)
{
    for (i32 iy = 0; iy < h; ++iy) {
        u8* maskPixel = maskRow;
        TPixel* pixel = row;
        for (i32 ix = 0; ix < w; ++ix) {
            if (*maskPixel) {
                *pixel = static_cast<TPixel>((*pixel >> 1) & shift_mask);
            }
            ++maskPixel;
            ++pixel;
        }
        maskRow += mask->GetPitch();
        row = reinterpret_cast<TPixel*>(
            reinterpret_cast<u8*>(row) + pitch);
    }
}

// Darken where the mask is nonzero. Its first row uses the stored pitch,
// but Bitmap816::GetPitch advances subsequent rows by the image width.
void Bitmap16Bit::Darken(i32 x, i32 y, i32 w, i32 h, Bitmap816* mask,
                         i32 sx, i32 sy)
{
    if (w > Width - x)
        w = Width - x;
    if (h > Height - y)
        h = Height - y;

    if (!w || !h)
        return;

    u32 shift_mask = HalvingMask();
    u8* maskRow = mask->GetMap(sx, sy);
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
static u32 QuarteringMask()
{
    return (Bitmap16Bit::red_mask & (Bitmap16Bit::red_mask >> 2))
        | (Bitmap16Bit::green_mask & (Bitmap16Bit::green_mask >> 2))
        | (Bitmap16Bit::blue_mask & (Bitmap16Bit::blue_mask >> 2));
}

const u32 LIGHTEN_COLOR_EIGHTHS = 5;
const u32 LIGHTEN_WHITE_EIGHTHS = 3;
const i32 LIGHTEN_EIGHTHS_SHIFT = 3;

static u16 LightenedPixel(u32 pixel)
{
    const u32 masks[kColorChannels] = {
        Bitmap16Bit::red_mask, Bitmap16Bit::green_mask, Bitmap16Bit::blue_mask
    };
    u32 result = 0;
    for (i32 channel = 0; channel < kColorChannels; ++channel) {
        const u32 mask = masks[channel];
        result |= (((pixel & mask) * LIGHTEN_COLOR_EIGHTHS + mask * LIGHTEN_WHITE_EIGHTHS)
                   >> LIGHTEN_EIGHTHS_SHIFT) & mask;
    }
    return static_cast<u16>(result);
}

static TPixel32 LightenedPixel32(TPixel32 pixel)
{
    TPixel32 result = 0;
    for (i32 shift = 0; shift < kPixel32ColorBits; shift += kPixel32ChannelBits) {
        const TPixel32 channel = (pixel >> shift) & kPixel32ChannelMask;
        result |= ((channel * LIGHTEN_COLOR_EIGHTHS
                    + kPixel32ChannelMask * LIGHTEN_WHITE_EIGHTHS)
                   >> LIGHTEN_EIGHTHS_SHIFT) << shift;
    }
    return result;
}

template <class TPixel>
static void ShadeMaskedRows(TPixel* row, i32 pitch, i32 w, i32 h,
                            const u8* maskRow, i32 maskPitch,
                            bool lighten)
{
    const u32 quarterMask = sizeof(TPixel) == sizeof(TPixel32)
        ? kPixel32QuarterMask : QuarteringMask();
    for (i32 iy = 0; iy < h; ++iy) {
        const u8* maskPixel = maskRow;
        TPixel* pixel = row;
        for (i32 ix = 0; ix < w; ++ix) {
            if (*maskPixel) {
                if (!lighten)
                    *pixel = static_cast<TPixel>((*pixel >> 2) & quarterMask);
                else if (sizeof(TPixel) == sizeof(TPixel32))
                    *pixel = static_cast<TPixel>(LightenedPixel32(*pixel));
                else
                    *pixel = static_cast<TPixel>(LightenedPixel(*pixel));
            }
            ++maskPixel;
            ++pixel;
        }
        maskRow += maskPitch;
        row = reinterpret_cast<TPixel*>(
            reinterpret_cast<u8*>(row) + pitch);
    }
}

void Bitmap16Bit::ShadeMasked(i32 x, i32 y, i32 w, i32 h, Bitmap816* mask,
                              i32 sx, i32 sy, bool lighten)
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

    const u8* maskRow = mask->GetMap(sx, sy);
    if (TrueColorScreen())
        ShadeMaskedRows(GetMap32(x, y), Pitch, w, h, maskRow, mask->GetPitch(), lighten);
    else
        ShadeMaskedRows(GetMap(x, y), Pitch, w, h, maskRow, mask->GetPitch(), lighten);
}

void Bitmap16Bit::DarkenToQuarter(i32 x, i32 y, i32 w, i32 h, Bitmap816* mask,
                                  i32 sx, i32 sy)
{
    ShadeMasked(x, y, w, h, mask, sx, sy, false);
}

void Bitmap16Bit::Lighten(i32 x, i32 y, i32 w, i32 h, Bitmap816* mask,
                          i32 sx, i32 sy)
{
    ShadeMasked(x, y, w, h, mask, sx, sy, true);
}

// In the 32-bit format the area turns grey instead (the brightest channel
// of each pixel in all three): the HD edition's true colour reads the
// 16-bit colour as if it were a 32-bit one and passes its hue and
// saturation on as whole numbers, which leaves a saturation of zero. The
// game keeps that look.
void Bitmap16Bit::Colorize(i32 x, i32 y, i32 width, i32 height,
                           u16 color)
{
    if (TrueColorScreen()) {
        const float anyHue = 0.0f;
        const float noSaturation = 0.0f;
        Colorize(x, y, width, height, anyHue, noSaturation);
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
static void ColorizeRows(TPixel* row, i32 pitch, i32 w, i32 h,
                         const TChannelMasks& mask, float hue,
                         float saturation)
{
    const u32 red_norm =
        std::numeric_limits<i32>::max() / mask.red;
    const u32 green_norm =
        std::numeric_limits<i32>::max() / mask.green;
    const u32 blue_norm =
        std::numeric_limits<i32>::max() / mask.blue;

    for (i32 i = 0; i < h; ++i) {
        TPixel* pixel = row;
        for (i32 j = 0; j < w; ++j) {
            u32 r = (*pixel & mask.red) * red_norm;
            u32 g = (*pixel & mask.green) * green_norm;
            u32 b = (*pixel & mask.blue) * blue_norm;

            const float v = static_cast<float>(__max(__max(r, g), b));
            const float f =
                static_cast<float>(fmod(hue * 6.0f, 1.0));
            const float p = v * (1.0f - saturation);
            const float q = v * (1.0f - saturation * f);
            const float t = v * (1.0f - saturation * (1.0f - f));

            switch (static_cast<i32>(hue * 6.0f)) {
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
            reinterpret_cast<u8*>(row) + pitch);
    }
}

// Keep each pixel's brightness while replacing its hue and saturation.
// Scale the packed channels to a common range before taking their maximum.
void Bitmap16Bit::Colorize(i32 x, i32 y, i32 w, i32 h, float hue,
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
static void GrayRows(TPixel* row, i32 pitch, i32 w, i32 h,
                     const TChannelMasks& mask)
{
    const u32 red_norm = std::numeric_limits<i32>::max() / mask.red;
    const u32 green_norm = std::numeric_limits<i32>::max() / mask.green;
    const u32 blue_norm = std::numeric_limits<i32>::max() / mask.blue;
    for (i32 i = 0; i < h; ++i) {
        TPixel* pixel = row;
        for (i32 j = 0; j < w; ++j) {
            u32 r = (*pixel & mask.red) * red_norm;
            u32 g = (*pixel & mask.green) * green_norm;
            u32 b = (*pixel & mask.blue) * blue_norm;
            u32 gray = __max(__max(r, g), b);
            *pixel = static_cast<TPixel>(
                ((gray / red_norm) & mask.red) |
                ((gray / green_norm) & mask.green) |
                ((gray / blue_norm) & mask.blue));
            ++pixel;
        }
        row = reinterpret_cast<TPixel*>(
            reinterpret_cast<u8*>(row) + pitch);
    }
}

void Bitmap16Bit::Gray(i32 x, i32 y, i32 w, i32 h)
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
                             u32& r, u32& g,
                             u32& b)
{
    r += color & mask.red;
    g += color & mask.green;
    b += color & mask.blue;
}

// The samples of a whole cross, see below.
const u32 BLUR_SAMPLES = 16;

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
static void BlurRows(TPixel* dst_row, i32 pitch, const TPixel* src_row,
                     i32 sp, i32 sx, i32 sy, i32 sw, i32 sh, i32 w, i32 h,
                     const TChannelMasks& mask)
{
    for (i32 y = 0; y < h; ++y) {
        TPixel* d = dst_row;
        const TPixel* s = src_row;
        for (i32 x = 0; x < w; ++x) {
            u32 r = 0;
            u32 g = 0;
            u32 b = 0;
            i32 spp = sp / static_cast<i32>(sizeof(TPixel));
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
                r = (r / BLUR_SAMPLES) & mask.red;
                g = (g / BLUR_SAMPLES) & mask.green;
                b = (b / BLUR_SAMPLES) & mask.blue;
            } else {
                i32 count = 0;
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
            reinterpret_cast<const u8*>(src_row) + sp);
        dst_row = reinterpret_cast<TPixel*>(
            reinterpret_cast<u8*>(dst_row) + pitch);
    }
}

void Bitmap16Bit::GrabAndBlur(const Bitmap16Bit* src, i32 sx, i32 sy)
{
    i32 w = Width;
    i32 h = Height;
    i32 sw = src->GetWidth();
    i32 sh = src->GetHeight();
    i32 sp = src->GetPitch();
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

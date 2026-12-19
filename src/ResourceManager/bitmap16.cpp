#include "va.h"

#include <assert.h>
#include <limits>
#include <math.h>
#include <string.h>

#include "bitmap16.h"

#include "bitmap816.h"
#include "hsv.h"
#include "pcx.h"

// SetPixelFormat supplies these masks for the current display mode.
DATA(0x00694d60) unsigned int Bitmap16Bit::green_mask;
DATA(0x00694d64) unsigned int Bitmap16Bit::blue_mask;
DATA(0x00694d68) unsigned int Bitmap16Bit::red_mask;

// The bias puts the rounded integer in the low 32 bits of the double.
DC_ADDRESS(0x050a9c, 0x62)
DC_LOC(59, 5)
static long ftol(double d)
{
    const unsigned long magic = 0x59c00000;
    d += *static_cast<const float*>(static_cast<const void*>(&magic));
    return *static_cast<long*>(static_cast<void*>(&d));
}

VA_COMPGEN(0x0044e020, 0x21, SCALAR_DELETING_DTOR, Bitmap16Bit)

// Windows owns a heap buffer. Dreamcast first tries BMCreateSurface and Lock.
VA(0x0044df70, 0xA3)
DC_ADDRESS(0x050b00, 0x104)
MAC_ADDRESS(0x05be20, 0xc4)
OD_ADDRESS(0x4900d0, 0xd3)
DC_LOC(71, 37)
Bitmap16Bit::Bitmap16Bit(int w, int h)
    : resource(NULL, RType_null),
      ImageSize(w * h * 2), Width(w), Height(h), Pitch(w * 2)
{
    DataSize = ImageSize;

    if (w && h) {
        map = new unsigned short[DataSize / 2];
        referenced = false;
    } else {
        map = NULL;
    }
}

VA(0x0044e050, 0xA5)
DC_ADDRESS(0x050c04, 0x104)
MAC_ADDRESS(0x05bee4, 0xc0)  // in-span, name/type base ctor + vftable 0x63b9c8
OD_ADDRESS(0x490230, 0xd5)
DC_LOC(117, 31)
Bitmap16Bit::Bitmap16Bit(const char* name, int w, int h)
    : resource(name, RType_bitmap16),
      ImageSize(w * h * 2), Width(w), Height(h), Pitch(w * 2),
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

DC_ADDRESS(0x050d08, 0xfa)
DC_LOC(152, 30)
Bitmap16Bit::Bitmap16Bit(const char* name, int w, int h,
                         const unsigned short* data, int size)
    : resource(name, RType_bitmap16),
      ImageSize(w * h * 2), Width(w), Height(h), Pitch(w * 2)
{
    DataSize = size ? size : ImageSize;
    map = new unsigned short[DataSize / 2];
    if (map)
        memcpy(map, data, DataSize);
    referenced = false;
}

DC_ADDRESS(0x050e04, 0xb8)
DC_LOC(187, 16)
Bitmap16Bit::Bitmap16Bit(const char* name, const char* path)
    : resource(name, RType_bitmap16),
      DataSize(0), ImageSize(0), Width(0), Height(0), Pitch(0), map(NULL)
{
    char fileName[261];
    strcpy(fileName, path);
    strcat(fileName, name);
    importPCXFile(fileName);
    referenced = false;
}

VA(0x0044e100, 0x29)
DC_ADDRESS(0x050ebc, 0x76)
MAC_ADDRESS(0x05bfa4, 0x7c)
OD_ADDRESS(0x490590, 0x4e)
DC_LOC(208, 13)
Bitmap16Bit::~Bitmap16Bit()
{
    if (map && !referenced)
        delete[] map;
}

// Remap expands each channel into the high bits of a byte and fills the
// low bits with zeros. The two 16-bit formats share the same blue bits.
//
//   1555    A RRRRR GGGGG BBBBB
//   0565    RRRRR GGGGGG BBBBB
//   8888    A0000000 RRRRR000 GGGGG000 BBBBB000   (from 1555)
//
// Evidence: SoD 3.1 /Od 0x490600..0x490780 builds each result by channel.
// Remap at 0x4907e0 stores the expanded color between calls.
DC_ADDRESS(0x050f34, 0x2c)
DC_LOC(224, 6)
unsigned long color1555to8888(unsigned short color)
{
    unsigned long result = (color & 0x8000) << 16;
    result |= (color & 0x7c00) << 9;
    result |= (color & 0x3e0) << 6;
    result |= (color & 0x1f) << 3;
    return result;
}

DC_ADDRESS(0x050f60, 0x20)
DC_LOC(234, 5)
unsigned long color0565to8888(unsigned short color)
{
    unsigned long result = (color & 0xf800) << 8;
    result |= (color & 0x7e0) << 5;
    result |= (color & 0x1f) << 3;
    return result;
}

DC_ADDRESS(0x050f80, 0x2e)
DC_LOC(243, 7)
unsigned short color8888to1555(unsigned long color)
{
    unsigned long result = (color & 0xf8) >> 3;
    result |= (color & 0xf800) >> 6;
    result |= (color & 0xf80000) >> 9;
    result |= (color & 0x80000000) >> 16;
    return static_cast<unsigned short>(result);
}

DC_ADDRESS(0x050fb0, 0x22)
DC_LOC(253, 6)
unsigned short color8888to0565(unsigned long color)
{
    unsigned long result = (color & 0xf8) >> 3;
    result |= (color & 0xfc00) >> 5;
    result |= (color & 0xf80000) >> 8;
    return static_cast<unsigned short>(result);
}

// Evidence: Loki h3maped keeps both assert texts, `green_mask != 0x7e0` and
// `green_mask == 0x7e0`.
VA(0x0044e130, 0x110)
DC_ADDRESS(0x050fd4, 0xa4)
OD_ADDRESS(0x4907e0, 0xbd)
DC_LOC(262, 28)
void Bitmap16Bit::Remap(int old_green_bits)
{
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

VA(0x0044e240, 0x07)
MAC_ADDRESS(0x05c020, 0xc)  // vtable slot 2: fixed object extent + pixel bytes
OD_ADDRESS(0x4908d0, 0x1c)
int Bitmap16Bit::get_memory_usage() const
{
    return sizeof(*this) + DataSize;
}

DC_ADDRESS(0x051078, 0xda)
DC_LOC(294, 39)
void Bitmap16Bit::import(int w, int h, const unsigned short* data, int size)
{
    clear();
    Width = w;
    Height = h;
    Pitch = w * 2;
    ImageSize = w * h * 2;
    DataSize = size ? size : ImageSize;
    map = new unsigned short[DataSize / 2];
    if (map)
        memcpy(map, data, DataSize);
    referenced = false;
}

VA(0x0044e250, 0x5D)
DC_ADDRESS(0x051154, 0x44)
MAC_ADDRESS(0x05c02c, 0x68)
OD_ADDRESS(0x4909f0, 0x63)
DC_LOC(335, 19)
void Bitmap16Bit::reference(int w, int h, int pitch, unsigned short* data)
{
    clear();
    Width = w;
    Height = h;
    Pitch = pitch;
    ImageSize = w * h * 2;
    DataSize = ImageSize;
    map = data;
    referenced = true;
}

// A borrowed buffer stays with its owner.
//
// Evidence: Mac 0x5c094 has the heap path. Dreamcast also releases surfaces.
DC_ADDRESS(0x051198, 0x90)
MAC_ADDRESS(0x05c094, 0x64)
DC_LOC(358, 25)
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

DC_ADDRESS(0x051228, 0x150)
DC_LOC(472, 65)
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
        //
        // Evidence: Dreamcast 0x51310..0x5132a.
        unsigned char* src = pcxfile.ibuff + y * pcxfile.buffwidth;
        unsigned char* dst = reinterpret_cast<unsigned char*>(map) + y * Width;
        memcpy(dst, src, Width * sizeof(unsigned short));
    }
    freeimage(&pcxfile);
    return 0;
}

// Clip against the destination. At the left and top edges, skip the
// corresponding source pixels.
VA(0x0044e2b0, 0x139)
DC_ADDRESS(0x051378, 0xf0)
MAC_ADDRESS(0x05c0f8, 0x158)  // MAC_ABSTRACTION_FROM(tokens1:172e459daefb,41.2791): canonical getPitch calls replace the two direct row-stride loads; Windows remains exact.
OD_ADDRESS(0x490cc0, 0x1ab)
DC_LOC(541, 81)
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
        + dx * sizeof(unsigned short));

    // With alpha enabled, pixel value 1 leaves the destination intact.
    if (alpha) {
        for (int row = 0; row < sh; ++row) {
            unsigned short* out = dst;
            const unsigned short* in = src;
            for (int col = 0; col < sw; ++col) {
                if (*in != static_cast<unsigned short>(alpha))
                    *out = *in;
                ++in;
                ++out;
            }
            src = reinterpret_cast<const unsigned short*>(
                reinterpret_cast<const unsigned char*>(src) + Pitch);
            dst = reinterpret_cast<unsigned short*>(
                reinterpret_cast<unsigned char*>(dst) + dpitch);
        }
    } else {
        for (int row = 0; row < sh; ++row) {
            memcpy(dst, src, sw * sizeof(unsigned short));
            src = reinterpret_cast<const unsigned short*>(
                reinterpret_cast<const unsigned char*>(src) + Pitch);
            dst = reinterpret_cast<unsigned short*>(
                reinterpret_cast<unsigned char*>(dst) + dpitch);
        }
    }
}

// A negative source origin leaves the leading destination pixels alone.
VA(0x0044e3f0, 0xC9)
DC_ADDRESS(0x051468, 0xa4)
MAC_ADDRESS(0x05c250, 0xf8)  // order-map(DC bitmap16.obj, between Draw and FillRect)
OD_ADDRESS(0x490ee0, 0x128)
DC_LOC(625, 50)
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
                                + sy * spitch + sx * sizeof(unsigned short);
    for (int row = 0; row < h; ++row) {
        memcpy(dst, source, w * sizeof(unsigned short));
        dst += Pitch;
        source += spitch;
    }
}

// The rectangle operations clip the right and bottom edges only.
// The final row advance can leave an unused pointer beyond the bitmap.
VA(0x0044e4c0, 0x7D)
DC_ADDRESS(0x05150c, 0x70)
MAC_ADDRESS(0x05c348, 0xec)  // anchor-caller(textWidget::Draw, FadeToBlack) + order-map(DC bitmap16.obj)
OD_ADDRESS(0x491060, 0xc7)
DC_LOC(679, 22)
void Bitmap16Bit::FillRect(int x, int y, int w, int h, unsigned short color)
{
    if (w > Width - x)
        w = Width - x;
    if (h > Height - y)
        h = Height - y;
    if (!w || !h)
        return;

    unsigned short* dst = GetMap(x, y);
    for (int row = 0; row < h; ++row) {
        unsigned short* pixel = dst;
        for (int col = 0; col < w; ++col)
            *pixel++ = color;
        dst = reinterpret_cast<unsigned short*>(
            reinterpret_cast<unsigned char*>(dst) + Pitch);
    }
}

// Only the first and last pixels of an interior row belong to the frame.
VA(0x0044e540, 0xA3)
DC_ADDRESS(0x05157c, 0x98)
MAC_ADDRESS(0x05c434, 0x11c)
OD_ADDRESS(0x491160, 0xf6)
DC_LOC(705, 32)
void Bitmap16Bit::FrameRect(int x, int y, int w, int h,
                            unsigned short color)
{
    if (w > Width - x)
        w = Width - x;
    if (h > Height - y)
        h = Height - y;
    if (!w || !h)
        return;

    unsigned short* dst = GetMap(x, y);
    for (int row = 0; row < h; ++row) {
        unsigned short* pixel = dst;
        if (row == 0 || row == h - 1) {
            for (int col = 0; col < w; ++col)
                *pixel++ = color;
        } else {
            pixel[0] = color;
            pixel[w - 1] = color;
        }
        dst = reinterpret_cast<unsigned short*>(
            reinterpret_cast<unsigned char*>(dst) + Pitch);
    }
}

// Halve the three channels together. Clear the high bit of each channel
// so a shifted bit cannot spill into it from its neighbor.
VA(0x0044E5F0, 0xA4)
DC_ADDRESS(0x051614, 0x94)
MAC_ADDRESS(0x05c550, 0x1a8)
OD_ADDRESS(0x4912a0, 0x109)
DC_LOC(742, 28)
void Bitmap16Bit::Darken(int x, int y, int w, int h)
{
    if (w > Width - x)
        w = Width - x;
    if (h > Height - y)
        h = Height - y;

    if (!w || !h)
        return;

    unsigned int shift_mask =
        (Bitmap16Bit::red_mask & (Bitmap16Bit::red_mask >> 1))
        | (Bitmap16Bit::green_mask & (Bitmap16Bit::green_mask >> 1))
        | (Bitmap16Bit::blue_mask & (Bitmap16Bit::blue_mask >> 1));
    unsigned short* row = GetMap(x, y);

    for (int iy = 0; iy < h; ++iy) {
        unsigned short* pixel = row;
        for (int ix = 0; ix < w; ++ix) {
            *pixel = static_cast<unsigned short>(
                (*pixel >> 1) & shift_mask);
            ++pixel;
        }

        row = reinterpret_cast<unsigned short*>(
            reinterpret_cast<unsigned char*>(row) + Pitch);
    }
}

// Darken where the mask is nonzero. Its first row uses the stored pitch,
// but Bitmap816::GetPitch advances subsequent rows by the image width.
VA(0x0044e6a0, 0xE0)
DC_ADDRESS(0x0516a8, 0xd4)
MAC_ADDRESS(0x05c6f8, 0x10c)  // MAC_ABSTRACTION_FROM(tokens1:ad3fb507f76d,31.1644): canonical dimension/pitch getters replace the expanded field reads; Windows remains exact.
OD_ADDRESS(0x4913f0, 0x149)
DC_LOC(778, 33)
void Bitmap16Bit::Darken(int x, int y, int w, int h, Bitmap816* mask,
                         int sx, int sy)
{
    if (w > Width - x)
        w = Width - x;
    if (h > Height - y)
        h = Height - y;

    if (!w || !h)
        return;

    unsigned int shift_mask =
        (Bitmap16Bit::red_mask & (Bitmap16Bit::red_mask >> 1))
        | (Bitmap16Bit::green_mask & (Bitmap16Bit::green_mask >> 1))
        | (Bitmap16Bit::blue_mask & (Bitmap16Bit::blue_mask >> 1));
    unsigned char* maskRow = mask->GetMap(sx, sy);
    unsigned short* row = GetMap(x, y);

    for (int iy = 0; iy < h; ++iy) {
        unsigned char* maskPixel = maskRow;
        unsigned short* pixel = row;
        for (int ix = 0; ix < w; ++ix) {
            if (*maskPixel) {
                *pixel = static_cast<unsigned short>(
                    (*pixel >> 1) & shift_mask);
            }
            ++maskPixel;
            ++pixel;
        }
        maskRow += mask->GetPitch();
        row = reinterpret_cast<unsigned short*>(
            reinterpret_cast<unsigned char*>(row) + Pitch);
    }
}

VA(0x0044e780, 0x1BF)
DC_ADDRESS(0x05177c, 0x246)
MAC_ADDRESS(0x05c804, 0x1b0)
OD_ADDRESS(0x4915f0, 0x209)
DC_LOC(815, 49)
void Bitmap16Bit::Colorize(int x, int y, int width, int height,
                           unsigned short color)
{
    float redLevel = static_cast<float>(color & Bitmap16Bit::red_mask)
                       / static_cast<float>(Bitmap16Bit::red_mask);
    float greenLevel = static_cast<float>(color & Bitmap16Bit::green_mask)
                        / static_cast<float>(Bitmap16Bit::green_mask);
    float blueLevel = static_cast<float>(color & Bitmap16Bit::blue_mask)
                      / static_cast<float>(Bitmap16Bit::blue_mask);

    float hue;
    float saturation;
    float value;
    float min;
    float max;

    max = redLevel > greenLevel ? redLevel : greenLevel;
    if (max < blueLevel)
        max = blueLevel;

    min = redLevel > greenLevel ? greenLevel : redLevel;
    if (min > blueLevel)
        min = blueLevel;

    // Dead in retail (never read; SoD 3.1 /Od 0x4916fe, unconfirmed in Complete):
    // Only the hue and saturation carry over to the image.
    value = max;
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

// Keep each pixel's brightness while replacing its hue and saturation.
// Scale the packed channels to a common range before taking their maximum.
VA(0x0044e940, 0x3B8)
DC_ADDRESS(0x0519c4, 0x47c)
MAC_ADDRESS(0x05c9b4, 0x328)  // anchor-caller(the 16-bit Colorize tail call) + order-map(DC bitmap16.obj)
OD_ADDRESS(0x491880, 0x3dd)
DC_LOC(873, 58)
void Bitmap16Bit::Colorize(int x, int y, int w, int h, float hue,
                           float saturation)
{
    if (w > Width - x)
        w = Width - x;
    if (h > Height - y)
        h = Height - y;

    if (!w || !h)
        return;

    const unsigned int red_norm =
        std::numeric_limits<int>::max() / Bitmap16Bit::red_mask;
    const unsigned int green_norm =
        std::numeric_limits<int>::max() / Bitmap16Bit::green_mask;
    const unsigned int blue_norm =
        std::numeric_limits<int>::max() / Bitmap16Bit::blue_mask;

    unsigned short* row = GetMap(x, y);

    for (int i = 0; i < h; ++i) {
        unsigned short* pixel = row;
        for (int j = 0; j < w; ++j) {
            unsigned int r =
                (*pixel & Bitmap16Bit::red_mask) * red_norm;
            unsigned int g =
                (*pixel & Bitmap16Bit::green_mask) * green_norm;
            unsigned int b =
                (*pixel & Bitmap16Bit::blue_mask) * blue_norm;

            const float v = static_cast<float>(
                (r > g ? r : g) > b ? (r > g ? r : g) : b);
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

            *pixel = static_cast<unsigned short>(
                ((r / red_norm) & Bitmap16Bit::red_mask)
                | ((g / green_norm) & Bitmap16Bit::green_mask)
                | ((b / blue_norm) & Bitmap16Bit::blue_mask));
            ++pixel;
        }
        row = reinterpret_cast<unsigned short*>(
            reinterpret_cast<unsigned char*>(row) + Pitch);
    }
}

DC_ADDRESS(0x051e40, 0x148)
DC_LOC(934, 41)
void Bitmap16Bit::Gray(int x, int y, int w, int h)
{
    if (w > Width - x)
        w = Width - x;
    if (h > Height - y)
        h = Height - y;
    if (!w || !h)
        return;

    const unsigned int red_norm = std::numeric_limits<int>::max() / Bitmap16Bit::red_mask;
    const unsigned int green_norm = std::numeric_limits<int>::max() / Bitmap16Bit::green_mask;
    const unsigned int blue_norm = std::numeric_limits<int>::max() / Bitmap16Bit::blue_mask;
    unsigned short* row = GetMap(x, y);
    for (int i = 0; i < h; ++i) {
        unsigned short* pixel = row;
        for (int j = 0; j < w; ++j) {
            unsigned int r = (*pixel & Bitmap16Bit::red_mask) * red_norm;
            unsigned int g = (*pixel & Bitmap16Bit::green_mask) * green_norm;
            unsigned int b = (*pixel & Bitmap16Bit::blue_mask) * blue_norm;
            unsigned int gray = (r > g ? r : g) > b ? (r > g ? r : g) : b;
            *pixel = static_cast<unsigned short>(
                ((gray / red_norm) & Bitmap16Bit::red_mask) |
                ((gray / green_norm) & Bitmap16Bit::green_mask) |
                ((gray / blue_norm) & Bitmap16Bit::blue_mask));
            ++pixel;
        }
        row = reinterpret_cast<unsigned short*>(
            reinterpret_cast<unsigned char*>(row) + Pitch);
    }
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
DC_ADDRESS(0x051f88, 0x5e4)
DC_LOC(979, 274)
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

    unsigned short* dst_row = map;
    const unsigned short* src_row = src->GetMap(sx, sy);
    for (int y = 0; y < h; ++y) {
        unsigned short* d = dst_row;
        const unsigned short* s = src_row;
        for (int x = 0; x < w; ++x) {
            unsigned int r = 0;
            unsigned int g = 0;
            unsigned int b = 0;
            int spp = sp / 2;
            if (sx + x >= 4 && sx + x < sw - 4 &&
                sy + y >= 4 && sy + y < sh - 4) {
                unsigned short color;
                color = s[-4];
                r += color & Bitmap16Bit::red_mask;
                g += color & Bitmap16Bit::green_mask;
                b += color & Bitmap16Bit::blue_mask;

                color = s[-3];
                r += color & Bitmap16Bit::red_mask;
                g += color & Bitmap16Bit::green_mask;
                b += color & Bitmap16Bit::blue_mask;

                color = s[-2];
                r += color & Bitmap16Bit::red_mask;
                g += color & Bitmap16Bit::green_mask;
                b += color & Bitmap16Bit::blue_mask;

                color = s[-1];
                r += color & Bitmap16Bit::red_mask;
                g += color & Bitmap16Bit::green_mask;
                b += color & Bitmap16Bit::blue_mask;

                color = s[1];
                r += color & Bitmap16Bit::red_mask;
                g += color & Bitmap16Bit::green_mask;
                b += color & Bitmap16Bit::blue_mask;

                color = s[2];
                r += color & Bitmap16Bit::red_mask;
                g += color & Bitmap16Bit::green_mask;
                b += color & Bitmap16Bit::blue_mask;

                color = s[3];
                r += color & Bitmap16Bit::red_mask;
                g += color & Bitmap16Bit::green_mask;
                b += color & Bitmap16Bit::blue_mask;

                color = s[4];
                r += color & Bitmap16Bit::red_mask;
                g += color & Bitmap16Bit::green_mask;
                b += color & Bitmap16Bit::blue_mask;

                color = *(s - spp * 4);
                r += color & Bitmap16Bit::red_mask;
                g += color & Bitmap16Bit::green_mask;
                b += color & Bitmap16Bit::blue_mask;

                color = *(s - spp * 3);
                r += color & Bitmap16Bit::red_mask;
                g += color & Bitmap16Bit::green_mask;
                b += color & Bitmap16Bit::blue_mask;

                color = *(s - spp * 2);
                r += color & Bitmap16Bit::red_mask;
                g += color & Bitmap16Bit::green_mask;
                b += color & Bitmap16Bit::blue_mask;

                color = *(s - spp);
                r += color & Bitmap16Bit::red_mask;
                g += color & Bitmap16Bit::green_mask;
                b += color & Bitmap16Bit::blue_mask;

                color = s[spp];
                r += color & Bitmap16Bit::red_mask;
                g += color & Bitmap16Bit::green_mask;
                b += color & Bitmap16Bit::blue_mask;

                color = s[spp * 2];
                r += color & Bitmap16Bit::red_mask;
                g += color & Bitmap16Bit::green_mask;
                b += color & Bitmap16Bit::blue_mask;

                color = s[spp * 3];
                r += color & Bitmap16Bit::red_mask;
                g += color & Bitmap16Bit::green_mask;
                b += color & Bitmap16Bit::blue_mask;

                color = s[spp * 4];
                r += color & Bitmap16Bit::red_mask;
                g += color & Bitmap16Bit::green_mask;
                b += color & Bitmap16Bit::blue_mask;

                r = (r / 16) & Bitmap16Bit::red_mask;
                g = (g / 16) & Bitmap16Bit::green_mask;
                b = (b / 16) & Bitmap16Bit::blue_mask;
            } else {
                int count = 0;
                unsigned short color;
                if (sx + x - 4 >= 0) {
                    color = s[-4];
                    r += color & Bitmap16Bit::red_mask;
                    g += color & Bitmap16Bit::green_mask;
                    b += color & Bitmap16Bit::blue_mask;
                    ++count;
                }
                if (sx + x - 3 >= 0) {
                    color = s[-3];
                    r += color & Bitmap16Bit::red_mask;
                    g += color & Bitmap16Bit::green_mask;
                    b += color & Bitmap16Bit::blue_mask;
                    ++count;
                }
                if (sx + x - 2 >= 0) {
                    color = s[-2];
                    r += color & Bitmap16Bit::red_mask;
                    g += color & Bitmap16Bit::green_mask;
                    b += color & Bitmap16Bit::blue_mask;
                    ++count;
                }
                if (sx + x - 1 >= 0) {
                    color = s[-1];
                    r += color & Bitmap16Bit::red_mask;
                    g += color & Bitmap16Bit::green_mask;
                    b += color & Bitmap16Bit::blue_mask;
                    ++count;
                }
                if (sx + x + 1 < sw) {
                    color = s[1];
                    r += color & Bitmap16Bit::red_mask;
                    g += color & Bitmap16Bit::green_mask;
                    b += color & Bitmap16Bit::blue_mask;
                    ++count;
                }
                if (sx + x + 2 < sw) {
                    color = s[2];
                    r += color & Bitmap16Bit::red_mask;
                    g += color & Bitmap16Bit::green_mask;
                    b += color & Bitmap16Bit::blue_mask;
                    ++count;
                }
                if (sx + x + 3 < sw) {
                    color = s[3];
                    r += color & Bitmap16Bit::red_mask;
                    g += color & Bitmap16Bit::green_mask;
                    b += color & Bitmap16Bit::blue_mask;
                    ++count;
                }
                if (sx + x + 4 < sw) {
                    color = s[4];
                    r += color & Bitmap16Bit::red_mask;
                    g += color & Bitmap16Bit::green_mask;
                    b += color & Bitmap16Bit::blue_mask;
                    ++count;
                }
                if (sy + y - 4 >= 0) {
                    color = *(s - spp * 4);
                    r += color & Bitmap16Bit::red_mask;
                    g += color & Bitmap16Bit::green_mask;
                    b += color & Bitmap16Bit::blue_mask;
                    ++count;
                }
                if (sy + y - 3 >= 0) {
                    color = *(s - spp * 3);
                    r += color & Bitmap16Bit::red_mask;
                    g += color & Bitmap16Bit::green_mask;
                    b += color & Bitmap16Bit::blue_mask;
                    ++count;
                }
                if (sy + y - 2 >= 0) {
                    color = *(s - spp * 2);
                    r += color & Bitmap16Bit::red_mask;
                    g += color & Bitmap16Bit::green_mask;
                    b += color & Bitmap16Bit::blue_mask;
                    ++count;
                }
                if (sy + y - 1 >= 0) {
                    color = *(s - spp);
                    r += color & Bitmap16Bit::red_mask;
                    g += color & Bitmap16Bit::green_mask;
                    b += color & Bitmap16Bit::blue_mask;
                    ++count;
                }
                if (sy + y + 1 < sh) {
                    color = s[spp];
                    r += color & Bitmap16Bit::red_mask;
                    g += color & Bitmap16Bit::green_mask;
                    b += color & Bitmap16Bit::blue_mask;
                    ++count;
                }
                if (sy + y + 2 < sh) {
                    color = s[spp * 2];
                    r += color & Bitmap16Bit::red_mask;
                    g += color & Bitmap16Bit::green_mask;
                    b += color & Bitmap16Bit::blue_mask;
                    ++count;
                }
                if (sy + y + 3 < sh) {
                    color = s[spp * 3];
                    r += color & Bitmap16Bit::red_mask;
                    g += color & Bitmap16Bit::green_mask;
                    b += color & Bitmap16Bit::blue_mask;
                    ++count;
                }
                if (sy + y + 4 < sh) {
                    color = s[spp * 4];
                    r += color & Bitmap16Bit::red_mask;
                    g += color & Bitmap16Bit::green_mask;
                    b += color & Bitmap16Bit::blue_mask;
                    ++count;
                }
                r = (r / count) & Bitmap16Bit::red_mask;
                g = (g / count) & Bitmap16Bit::green_mask;
                b = (b / count) & Bitmap16Bit::blue_mask;
            }
            *d++ = static_cast<unsigned short>(r | g | b);
            ++s;
        }
        src_row = reinterpret_cast<const unsigned short*>(
            reinterpret_cast<const unsigned char*>(src_row) + sp);
        dst_row = reinterpret_cast<unsigned short*>(
            reinterpret_cast<unsigned char*>(dst_row) + Pitch);
    }
}

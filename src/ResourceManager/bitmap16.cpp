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

int Bitmap16Bit::get_memory_usage() const
{
    return sizeof(*this) + DataSize;
}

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
            unsigned int gray = __max(__max(r, g), b);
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

#include <assert.h>
#include <limits>
#include <math.h>
#include <string.h>

#include "bitmap16.h"

#include "bitmap816.h"
#include "hsv.h"
#include "pcx.h"

// Convert using the low word of the biased double representation.
static long ftol(double d)
{
    const unsigned long magic = 0x59c00000;
    d += *static_cast<const float*>(static_cast<const void*>(&magic));
    return *static_cast<long*>(static_cast<void*>(&d));
}

// Complete's class has no surface descriptor/owner and keeps only that
// heap path.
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
    referenced = false;
    if (map)
        memcpy(map, data, DataSize);
}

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

Bitmap16Bit::~Bitmap16Bit()
{
    if (map && !referenced)
        delete[] map;
}

unsigned long color1555to8888(unsigned short color)
{
    return ((((((color & 0xffff8000) << 7 | (color & 0x7c00)) << 3)
              | (color & 0x3e0))
             << 3
             | (color & 0x1f))
            << 3);
}

unsigned long color0565to8888(unsigned short color)
{
    return ((((color & 0xf800) << 3 | (color & 0x7e0)) << 2 | (color & 0x1f))
            << 3);
}

unsigned short color8888to1555(unsigned long color)
{
    return static_cast<unsigned short>(((color >> 9) & 0x7c00)
                                       | ((color >> 6) & 0x3e0)
                                       | ((color >> 3) & 0x1f)
                                       | ((color >> 16) & 0x8000));
}

unsigned short color8888to0565(unsigned long color)
{
    return static_cast<unsigned short>(((color >> 8) & 0xf800)
                                       | ((color >> 5) & 0x7e0)
                                       | ((color >> 3) & 0x1f));
}

void Bitmap16Bit::Remap(int old_green_bits)
{
    if (old_green_bits == BITMAP_GREEN_BITS_565)
        assert(green_mask != GREEN_MASK_565);
    else
        assert(green_mask == GREEN_MASK_565);

    for (int col = 0; col < Width; col++) {
        for (int row = 0; row < Height; row++) {
            unsigned short* pixel = GetMap(col, row);
            if (old_green_bits == BITMAP_GREEN_BITS_565)
                *pixel = color8888to1555(color0565to8888(*pixel));
            else
                *pixel = color8888to0565(color1555to8888(*pixel));
        }
    }
}

unsigned int Bitmap16Bit::getSize() const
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
    referenced = false;
    if (map)
        memcpy(map, data, DataSize);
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
    PcxData pdat;
    imgdes pcxfile;
    if (pcxinfo(filename, &pdat))
        return 1;

    Width = pdat.width;
    Height = pdat.length;
    Pitch = pdat.width * 2;
    ImageSize = Width * Height * 2;
    DataSize = ImageSize;
    map = new unsigned short[DataSize / 2];
    referenced = false;
    if (!map)
        return 2;

    allocimage(&pcxfile, pdat.width, pdat.length,
               pdat.BPPixel * pdat.Nplanes);
    loadpcx(filename, &pcxfile);
    flipimage(&pcxfile, &pcxfile);
    for (int y = 0; y < Height; ++y) {
        memcpy(reinterpret_cast<unsigned char*>(map) + y * Width,
               pcxfile.ibuff + y * pcxfile.buffwidth,
               Width * sizeof(unsigned short));
    }
    freeimage(&pcxfile);
    return 0;
}

// The draw/grab/rectangle family reads dimension and byte pitch through the
// Bitmap16.h getters.
void Bitmap16Bit::Draw(int sx, int sy, int sw, int sh,
                       unsigned short* dst, int dx, int dy, int dw,
                       int dh, int dpitch, bool alpha) const
{
    if (dx < 0) {
        sx -= dx;
        sw += dx;
        dx = 0;
    }
    if (dy < 0) {
        sy -= dy;
        sh += dy;
        dy = 0;
    }
    if (sw + dx > dw)
        sw = dw - dx;
    if (sh + dy > dh)
        sh = dh - dy;

    if (sw > 0 && sh > 0) {
        const unsigned short* src = GetMap(sx, sy);
        dst = reinterpret_cast<unsigned short*>(
            reinterpret_cast<unsigned char*>(dst) + dy * dpitch
            + dx * sizeof(unsigned short));

        // The color-keyed blit that skips source pixels equal to the key
        // 1 (the flag's own value).
        if (alpha) {
            for (int row = 0; row < sh; ++row) {
                const unsigned short* in = src;
                unsigned short* out = dst;
                for (int col = 0; col < sw; ++col) {
                    if (*in != static_cast<unsigned short>(alpha))
                        *out = *in;
                    ++in;
                    ++out;
                }
                src = reinterpret_cast<const unsigned short*>(
                    reinterpret_cast<const unsigned char*>(src) + GetPitch());
                dst = reinterpret_cast<unsigned short*>(
                    reinterpret_cast<unsigned char*>(dst) + dpitch);
            }
        } else {
            for (int row = 0; row < sh; ++row) {
                memcpy(dst, src, sw * sizeof(unsigned short));
                src = reinterpret_cast<const unsigned short*>(
                    reinterpret_cast<const unsigned char*>(src) + GetPitch());
                dst = reinterpret_cast<unsigned short*>(
                    reinterpret_cast<unsigned char*>(dst) + dpitch);
            }
        }
    }
}

void Bitmap16Bit::Grab(const unsigned short* src, int sx, int sy,
                       int sw, int sh, int spitch)
{
    int dx = 0;
    int dstY = 0;
    int w = GetWidth();
    int h = GetHeight();

    if (sx < 0) {
        dx -= sx;
        w += sx;
        sx = 0;
    }
    if (sy < 0) {
        dstY -= sy;
        h += sy;
        sy = 0;
    }
    if (w > sw - sx)
        w = sw - sx;
    if (h > sh - sy)
        h = sh - sy;

    if (w <= 0 || h <= 0)
        return;

    unsigned char* dst = reinterpret_cast<unsigned char*>(GetMap(dx, dstY));
    const unsigned char* source = reinterpret_cast<const unsigned char*>(src)
                                + sy * spitch + sx * sizeof(unsigned short);
    for (int row = 0; row < h; ++row) {
        memcpy(dst, source, w * sizeof(unsigned short));
        dst += GetPitch();
        source += spitch;
    }
}

// FrameRect's sibling, and the same clipped rectangle walk with the
// interior filled instead of outlined.
void Bitmap16Bit::FillRect(int x, int y, int w, int h, unsigned short color)
{
    if (w > GetWidth() - x)
        w = GetWidth() - x;
    if (h > GetHeight() - y)
        h = GetHeight() - y;

    if (w && h) {
        unsigned short* dst = GetMap(x, y);
        for (int row = 0; row < h; ++row) {
            for (int col = 0; col < w; ++col)
                dst[col] = color;
            dst = reinterpret_cast<unsigned short*>(
                reinterpret_cast<unsigned char*>(dst) + GetPitch());
        }
    }
}

// The row step also runs after the last row, forming end+x at the bottom
// edge.
void Bitmap16Bit::FrameRect(int x, int y, int w, int h,
                            unsigned short color)
{
    if (w > GetWidth() - x)
        w = GetWidth() - x;
    if (h > GetHeight() - y)
        h = GetHeight() - y;

    if (w && h) {
        unsigned short* dst = GetMap(x, y);
        for (int row = 0; row < h; ++row) {
            if (row == 0 || row == h - 1) {
                for (int col = 0; col < w; ++col)
                    dst[col] = color;
            } else {
                dst[0] = color;
                dst[w - 1] = color;
            }
            dst = reinterpret_cast<unsigned short*>(
                reinterpret_cast<unsigned char*>(dst) + GetPitch());
        }
    }
}

// The row pointer advances after every row, including the last.
void Bitmap16Bit::Darken(int x, int y, int w, int h)
{
    if (w > GetWidth() - x)
        w = GetWidth() - x;
    if (h > GetHeight() - y)
        h = GetHeight() - y;

    if (w && h) {
        unsigned int shiftMask =
            ((Bitmap16Bit::red_mask >> 1) & Bitmap16Bit::red_mask)
            | ((Bitmap16Bit::green_mask >> 1) & Bitmap16Bit::green_mask)
            | ((Bitmap16Bit::blue_mask >> 1) & Bitmap16Bit::blue_mask);
        unsigned short* row = GetMap(x, y);

        for (int iy = 0; iy < h; ++iy) {
            unsigned short* pixel = row;
            for (int ix = 0; ix < w; ++ix) {
                *pixel = static_cast<unsigned short>(
                    (*pixel >> 1) & shiftMask);
                ++pixel;
            }

            row = reinterpret_cast<unsigned short*>(
                reinterpret_cast<unsigned char*>(row) + GetPitch());
        }
    }
}

// The masked Darken overload: the same halve- and-mask pass as the plain
// one, applied only where the 8-bit companion bitmap has a non-zero byte.
// The mask row stride is its WIDTH, not its Pitch, while the starting row is
// still taken through Pitch.
void Bitmap16Bit::Darken(int x, int y, int w, int h, Bitmap816* mask,
                         int sx, int sy)
{
    if (w > GetWidth() - x)
        w = GetWidth() - x;
    if (h > GetHeight() - y)
        h = GetHeight() - y;

    if (w && h) {
        unsigned int shift_mask =
            ((Bitmap16Bit::red_mask >> 1) & Bitmap16Bit::red_mask)
            | ((Bitmap16Bit::green_mask >> 1) & Bitmap16Bit::green_mask)
            | ((Bitmap16Bit::blue_mask >> 1) & Bitmap16Bit::blue_mask);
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
                reinterpret_cast<unsigned char*>(row) + GetPitch());
        }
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

    float top = redLevel > greenLevel ? redLevel : greenLevel;
    if (top < blueLevel)
        top = blueLevel;

    float bottom = redLevel > greenLevel ? greenLevel : redLevel;
    if (bottom > blueLevel)
        bottom = blueLevel;

    float saturation = top != 0.0 ? (top - bottom) / top : 0.0f;

    float hue;
    if (saturation == 0.0) {
        hue = 0.0f;
    } else {
        float span = top - bottom;
        if (redLevel == top)
            hue = (greenLevel - blueLevel) / span;
        else if (greenLevel == top)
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

// The float Colorize, tail-called by the
// 16-bit-colour overload above. Each pixel's three channels are prescaled to
// a full 31-bit range by INT_MAX/mask, their maximum becomes the HSV value,
// and the hue's sextant selects which of v/p/q/t each channel takes back.
// The integer and float overloads use the same class-owned RGB masks. The
// row walk advances past the last row. The helper's by-value parameter owns
// the double scratch storage.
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

            const unsigned int max =
                (r > g ? r : g) > b ? (r > g ? r : g) : b;
            const float v = static_cast<float>(max);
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
                ((b / blue_norm) & Bitmap16Bit::blue_mask)
                | ((g / green_norm) & Bitmap16Bit::green_mask)
                | ((r / red_norm) & Bitmap16Bit::red_mask));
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
    for (int rowIndex = 0; rowIndex < h; ++rowIndex) {
        unsigned short* pixel = row;
        for (int column = 0; column < w; ++column) {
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
            int spp = sp / 2;
            unsigned int r = 0;
            unsigned int g = 0;
            unsigned int b = 0;
            unsigned int color;
            const int blurRadius = 4;
            if (sx + x >= blurRadius && sx + x < sw - blurRadius &&
                sy + y >= blurRadius && sy + y < sh - blurRadius) {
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

                color = s[-4 * spp];
                r += color & Bitmap16Bit::red_mask;
                g += color & Bitmap16Bit::green_mask;
                b += color & Bitmap16Bit::blue_mask;

                color = s[-3 * spp];
                r += color & Bitmap16Bit::red_mask;
                g += color & Bitmap16Bit::green_mask;
                b += color & Bitmap16Bit::blue_mask;

                color = s[-2 * spp];
                r += color & Bitmap16Bit::red_mask;
                g += color & Bitmap16Bit::green_mask;
                b += color & Bitmap16Bit::blue_mask;

                color = s[-1 * spp];
                r += color & Bitmap16Bit::red_mask;
                g += color & Bitmap16Bit::green_mask;
                b += color & Bitmap16Bit::blue_mask;

                color = s[1 * spp];
                r += color & Bitmap16Bit::red_mask;
                g += color & Bitmap16Bit::green_mask;
                b += color & Bitmap16Bit::blue_mask;

                color = s[2 * spp];
                r += color & Bitmap16Bit::red_mask;
                g += color & Bitmap16Bit::green_mask;
                b += color & Bitmap16Bit::blue_mask;

                color = s[3 * spp];
                r += color & Bitmap16Bit::red_mask;
                g += color & Bitmap16Bit::green_mask;
                b += color & Bitmap16Bit::blue_mask;

                color = s[4 * spp];
                r += color & Bitmap16Bit::red_mask;
                g += color & Bitmap16Bit::green_mask;
                b += color & Bitmap16Bit::blue_mask;

                r = (r / (blurRadius * 4)) & Bitmap16Bit::red_mask;
                g = (g / (blurRadius * 4)) & Bitmap16Bit::green_mask;
                b = (b / (blurRadius * 4)) & Bitmap16Bit::blue_mask;
            } else {
                int count = 0;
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
                    color = s[-4 * spp];
                    r += color & Bitmap16Bit::red_mask;
                    g += color & Bitmap16Bit::green_mask;
                    b += color & Bitmap16Bit::blue_mask;
                    ++count;
                }
                if (sy + y - 3 >= 0) {
                    color = s[-3 * spp];
                    r += color & Bitmap16Bit::red_mask;
                    g += color & Bitmap16Bit::green_mask;
                    b += color & Bitmap16Bit::blue_mask;
                    ++count;
                }
                if (sy + y - 2 >= 0) {
                    color = s[-2 * spp];
                    r += color & Bitmap16Bit::red_mask;
                    g += color & Bitmap16Bit::green_mask;
                    b += color & Bitmap16Bit::blue_mask;
                    ++count;
                }
                if (sy + y - 1 >= 0) {
                    color = s[-1 * spp];
                    r += color & Bitmap16Bit::red_mask;
                    g += color & Bitmap16Bit::green_mask;
                    b += color & Bitmap16Bit::blue_mask;
                    ++count;
                }
                if (sy + y + 1 < sh) {
                    color = s[1 * spp];
                    r += color & Bitmap16Bit::red_mask;
                    g += color & Bitmap16Bit::green_mask;
                    b += color & Bitmap16Bit::blue_mask;
                    ++count;
                }
                if (sy + y + 2 < sh) {
                    color = s[2 * spp];
                    r += color & Bitmap16Bit::red_mask;
                    g += color & Bitmap16Bit::green_mask;
                    b += color & Bitmap16Bit::blue_mask;
                    ++count;
                }
                if (sy + y + 3 < sh) {
                    color = s[3 * spp];
                    r += color & Bitmap16Bit::red_mask;
                    g += color & Bitmap16Bit::green_mask;
                    b += color & Bitmap16Bit::blue_mask;
                    ++count;
                }
                if (sy + y + 4 < sh) {
                    color = s[4 * spp];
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

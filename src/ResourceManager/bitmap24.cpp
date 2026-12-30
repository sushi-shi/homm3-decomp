#include <limits>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "bitmap24.h"

#include "bitmap16.h"
#include "hsv.h"
#include "pcx.h"

// The bias puts the rounded integer in the low 32 bits of the double.
static inline i32 ftol(double d)
{
    const u32 magic = 0x59c00000;
    d += *static_cast<const float*>(static_cast<const void*>(&magic));
    return *static_cast<i32*>(static_cast<void*>(&d));
}

static void RGBToHSV(u32 r, u32 g, u32 b,
                     float* h, float* s, float* v);
static void HSVToRGB(float h, float s, float v,
                     u32* r, u32* g, u32* b);

Bitmap24Bit::Bitmap24Bit()
    : resource(NULL, RType_null),
      DataSize(0), ImageSize(0), Width(0), Height(0), map(NULL)
{
}

Bitmap24Bit::Bitmap24Bit(const char* name, i32 w, i32 h,
                         const u8* data, i32 size)
    : resource(name, RType_bitmap24),
      ImageSize(w * h * 3), Width(w), Height(h)
{
    DataSize = size ? size : ImageSize;
    map = new u8[DataSize];
    if (map)
        memcpy(map, data, DataSize);
}

Bitmap24Bit::Bitmap24Bit(const char* name, const char* path)
    : resource(name, RType_bitmap24),
      DataSize(0), ImageSize(0), Width(0), Height(0), map(NULL)
{
    char fileName[MAX_PATH + 1];
    strcpy(fileName, path);
    strcat(fileName, name);
    importPCXFile(fileName);
}

Bitmap24Bit::~Bitmap24Bit()
{
    if (map)
        delete[] map;
}

void Bitmap24Bit::import(i32 w, i32 h, const u8* data, i32 size)
{
    clear();
    Width = w;
    Height = h;
    ImageSize = w * h * 3;
    DataSize = size ? size : ImageSize;
    map = new u8[DataSize];
    if (map)
        memcpy(map, data, DataSize);
}

void Bitmap24Bit::clear()
{
    Width = 0;
    Height = 0;
    DataSize = 0;
    ImageSize = 0;
    if (map) {
        delete[] map;
        map = NULL;
    }
}

i32 Bitmap24Bit::importPCXFile(const char* filename)
{
    imgdes pcxfile;
    i32 result;
    PcxData pdat;

    result = pcxinfo(filename, &pdat);
    if (result)
        return 1;

    Width = pdat.width;
    Height = pdat.length;
    ImageSize = Width * Height * 3;
    DataSize = ImageSize;
    map = new u8[DataSize];
    if (!map)
        return 2;

    result = allocimage(&pcxfile, pdat.width, pdat.length,
                        pdat.BPPixel * pdat.Nplanes);
    result = loadpcx(filename, &pcxfile);
    result = flipimage(&pcxfile, &pcxfile);

    for (i32 y = 0; y < Height; ++y) {
        u8* src = pcxfile.ibuff + y * pcxfile.buffwidth;
        u8* dst = map + y * Width * 3;
        memcpy(dst, src, Width * 3);
    }

    freeimage(&pcxfile);
    return 0;
}

void Bitmap24Bit::Draw(i32 sx, i32 sy, i32 sw, i32 sh, Bitmap16Bit* dst,
                       i32 dx, i32 dy) const
{
    Draw(sx, sy, sw, sh, dst->GetMap(), dx, dy,
         dst->GetWidth(), dst->GetHeight(), dst->GetPitch());
}

// Convert three BGR bytes to one display pixel while drawing.
//
//            B       G       R
// Source  bbbbbbbb gggggggg rrrrrrrr
// 565     rrrrr gggggg bbbbb          (high bits of each byte)
// 32-bit  bbbbbbbb gggggggg rrrrrrrr  (all of them)
void Bitmap24Bit::Draw(i32 sx, i32 sy, i32 sw, i32 sh, u16* dst,
                       i32 dx, i32 dy, i32 dw, i32 dh, i32 dpitch) const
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

    const u8* src = map + sy * GetPitch() + sx * 3;
    dst = static_cast<u16*>(static_cast<void*>(
        static_cast<u8*>(static_cast<void*>(dst))
        + dy * dpitch + dx * ScreenPixelSize()));

    // A 32-bit pixel takes the three bytes at full depth; its unused byte
    // stays as it was.
    if (TrueColorScreen()) {
        for (i32 y = 0; y < sh; ++y) {
            TPixel32* out = static_cast<TPixel32*>(static_cast<void*>(dst));
            const u8* in = src;
            for (i32 x = 0; x < sw; ++x) {
                *out = (*out & 0xff000000)
                    | (static_cast<TPixel32>(in[2]) << 16)
                    | (static_cast<TPixel32>(in[1]) << 8) | in[0];
                ++out;
                in += 3;
            }
            dst = static_cast<u16*>(static_cast<void*>(
                static_cast<u8*>(static_cast<void*>(dst))
                + dpitch));
            src += GetPitch();
        }
        return;
    }

    // Each multiplier is the bit immediately above the channel's mask.
    const u32 rm1 = (Bitmap16Bit::red_mask << 1) & ~Bitmap16Bit::red_mask;
    const u32 gm1 = (Bitmap16Bit::green_mask << 1) & ~Bitmap16Bit::green_mask;
    const u32 bm1 = (Bitmap16Bit::blue_mask << 1) & ~Bitmap16Bit::blue_mask;

    for (i32 y = 0; y < sh; ++y) {
        u16* out = dst;
        const u8* in = src;
        for (i32 x = 0; x < sw; ++x) {
            u32 red =
                ((in[2] * rm1) >> 8) & Bitmap16Bit::red_mask;
            u32 green =
                ((in[1] * gm1) >> 8) & Bitmap16Bit::green_mask;
            u32 blue =
                ((in[0] * bm1) >> 8) & Bitmap16Bit::blue_mask;
            *out++ = static_cast<u16>(red | green | blue);
            in += 3;
        }
        dst = static_cast<u16*>(static_cast<void*>(
            static_cast<u8*>(static_cast<void*>(dst))
            + dpitch));
        src += GetPitch();
    }
}

i32 Bitmap24Bit::get_memory_usage() const
{
    return DataSize + sizeof(Bitmap24Bit);
}

void Bitmap24Bit::AdjustHSV(i32 x, i32 y, i32 w, i32 h, float hue,
                            float hue_adjust, float saturation_adjust,
                            float value_adjust)
{
    const u32 red_norm =
        std::numeric_limits<i32>::max() / 255;
    const u32 green_norm =
        std::numeric_limits<i32>::max() / 255;
    const u32 blue_norm =
        std::numeric_limits<i32>::max() / 255;

    u8* src = map + y * GetPitch() + x * 3;
    for (i32 row = 0; row < h; ++row) {
        u8* pixel = src;
        for (i32 column = 0; column < w; ++column) {
            u32 r = pixel[2] * red_norm;
            u32 g = pixel[1] * green_norm;
            u32 b = pixel[0] * blue_norm;

            float h;
            float s;
            float v;
            RGBToHSV(r, g, b, &h, &s, &v);

            // Follow the shorter arc around the color wheel. Hue 1 wraps to 0.
            if (hue_adjust >= 0.0f) {
                float delta = hue - h;
                h += hue_adjust * delta;
                if (fabs(delta) > 0.5) {
                    if (delta > 0.0) {
                        h += 1.0f - hue_adjust;
                    } else {
                        h += hue_adjust;
                    }
                    if (h >= 1.0)
                        h -= 1.0;
                }
            }

            if (value_adjust >= 0.0) {
                if (value_adjust <= 1.0f) {
                    v *= value_adjust;
                } else {
                    v = 1.0f - (1.0f - v) / value_adjust;
                }
            }

            if (saturation_adjust >= 0.0f) {
                if (saturation_adjust <= 1.0f) {
                    s *= saturation_adjust;
                } else if (v > 0.75 && s < 0.25) {
                    s *= (1.0f - v) * saturation_adjust * 4.0f;
                } else {
                    s = 1.0f - (1.0f - s) / saturation_adjust;
                }
            }

            HSVToRGB(h, s, v, &r, &g, &b);

            pixel[2] = static_cast<u8>(r / red_norm);
            pixel[1] = static_cast<u8>(g / green_norm);
            pixel[0] = static_cast<u8>(b / blue_norm);
            pixel += 3;
        }

        src += GetPitch();
    }
}

static void RGBToHSV(u32 r, u32 g, u32 b,
                     float* h, float* s, float* v)
{
    static const float redHue = 0.0f;
    static const float greenHue = 1.0f / 3.0f;
    static const float blueHue = 2.0f / 3.0f;

    const u32 max = __max(__max(r, g), b);
    const u32 min = __min(__min(r, g), b);

    *v = static_cast<float>(max) / std::numeric_limits<i32>::max();
    *s = max ? static_cast<float>(max - min) / static_cast<float>(max)
             : 0.0f;

    if (max - min) {
        float delta = static_cast<float>(max - min);
        float rc = static_cast<float>(max - r) / delta;
        float gc = static_cast<float>(max - g) / delta;
        float bc = static_cast<float>(max - b) / delta;

        if (r == max) {
            *h = (bc - gc) / 6.0f + redHue;
        } else if (g == max) {
            *h = (rc - bc) / 6.0f + greenHue;
        } else {
            *h = (gc - rc) / 6.0f + blueHue;
        }

        if (*h < 0.0f)
            *h += 1.0f;
    } else {
        *h = 0.0f;
    }
}

static void HSVToRGB(float h, float s, float v,
                     u32* r, u32* g, u32* b)
{
    if (s != 0.0f) {
        const float f = static_cast<float>(fmod(h * 6.0f, 1.0));

        v *= static_cast<float>(std::numeric_limits<i32>::max());
        const float p = v * (1.0f - s);
        const float q = v * (1.0f - s * f);
        const float t = v * (1.0f - s * (1.0f - f));

        switch (static_cast<i32>(h * 6.0f)) {
        case HSV_RED_SECTOR:
            *r = ftol(v);
            *g = ftol(t);
            *b = ftol(p);
            break;
        case HSV_YELLOW_SECTOR:
            *r = ftol(q);
            *g = ftol(v);
            *b = ftol(p);
            break;
        case HSV_GREEN_SECTOR:
            *r = ftol(p);
            *g = ftol(v);
            *b = ftol(t);
            break;
        case HSV_CYAN_SECTOR:
            *r = ftol(p);
            *g = ftol(q);
            *b = ftol(v);
            break;
        case HSV_BLUE_SECTOR:
            *r = ftol(t);
            *g = ftol(p);
            *b = ftol(v);
            break;
        case HSV_MAGENTA_SECTOR:
            *r = ftol(v);
            *g = ftol(p);
            *b = ftol(q);
            break;
        }
    } else {
        *r = *g = *b = ftol(
            v * static_cast<float>(std::numeric_limits<i32>::max()));
    }
}

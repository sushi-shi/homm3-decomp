#include <limits>
#include <math.h>
#include <string.h>

#include "palette.h"
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "platform.h"

static inline long ftol(double d)
{
    const unsigned long magic = 0x59c00000;
    d += *static_cast<const float*>(static_cast<const void*>(&magic));
    return *static_cast<long*>(static_cast<void*>(&d));
}

static void RGBToHSV(unsigned int r, unsigned int g, unsigned int b,
                     float* h, float* s, float* v);
static void HSVToRGB(float h, float s, float v,
                     unsigned int* r, unsigned int* g, unsigned int* b);

TPalette16::TPalette16()
    : resource(NULL, RType_null)
{
}

// The raw 16-bit table overload.
TPalette16::TPalette16(const unsigned short* data)
    : resource(NULL, RType_null)
{
    memcpy(Palette, data, sizeof(Palette));
}

TPalette16::TPalette16(const TPalette24& p24, int rbits, int rshift,
                       int gbits, int gshift, int bbits, int bshift)
    : resource(NULL, RType_null)
{
    Convert24to16(p24.Palette, rbits, rshift, gbits, gshift,
                  bbits, bshift);
}

TPalette16::TPalette16(const TRGBA* rgba, int rbits, int rshift,
                       int gbits, int gshift, int bbits, int bshift)
    : resource(NULL, RType_null)
{
    ConvertRGBAto16(rgba, rbits, rshift, gbits, gshift, bbits, bshift);
}

TPalette16::TPalette16(const tagRGBQUAD* quad, int rbits, int rshift,
                       int gbits, int gshift, int bbits, int bshift)
    : resource(NULL, RType_null)
{
    ConvertRGBQUADto16(quad, rbits, rshift, gbits, gshift, bbits, bshift);
}

TPalette16::TPalette16(const char* name, const TPalette24& p24,
                       int rbits, int rshift, int gbits, int gshift,
                       int bbits, int bshift)
    : resource(name, RType_palette)
{
    Convert24to16(p24.Palette, rbits, rshift, gbits, gshift,
                  bbits, bshift);
}

TPalette16::TPalette16(const TPalette24& p24)
    : resource(NULL, RType_null)
{
    unsigned short* dst = Palette;
    const unsigned int rm1 = (red_mask + red_mask) & ~red_mask;
    const unsigned int gm1 = (green_mask + green_mask) & ~green_mask;
    const unsigned int blueScale = (blue_mask + blue_mask) & ~blue_mask;
    const unsigned char* src = p24.Palette;
    for (int index = 0; index < 256; ++index) {
        unsigned int red = ((src[3 * index] * rm1) >> 8) & red_mask;
        unsigned int green = ((src[3 * index + 1] * gm1) >> 8) & green_mask;
        unsigned int blue = ((src[3 * index + 2] * blueScale) >> 8) & blue_mask;
        *dst = static_cast<unsigned short>(red | green | blue);
        ++dst;
    }
}

TPalette16::TPalette16(const TRGBA* rgba)
    : resource(NULL, RType_null)
{
    const unsigned int redScale = (red_mask + red_mask) & ~red_mask;
    const unsigned int greenScale = (green_mask + green_mask) & ~green_mask;
    const unsigned int blueScale = (blue_mask + blue_mask) & ~blue_mask;
    unsigned short* destination = Palette;
    for (int index = 0; index < 256; ++index) {
        unsigned int red = ((rgba[index].Red * redScale) >> 8) & red_mask;
        unsigned int green = ((rgba[index].Green * greenScale) >> 8) & green_mask;
        unsigned int blue = ((rgba[index].Blue * blueScale) >> 8) & blue_mask;
        *destination = static_cast<unsigned short>(red | green | blue);
        ++destination;
    }
}

TPalette16::TPalette16(const tagRGBQUAD* quad)
    : resource(NULL, RType_null)
{
    const unsigned int redScale = (red_mask + red_mask) & ~red_mask;
    const unsigned int greenScale = (green_mask + green_mask) & ~green_mask;
    const unsigned int blueScale = (blue_mask + blue_mask) & ~blue_mask;
    unsigned short* destination = Palette;
    for (int index = 0; index < 256; ++index) {
        unsigned int red = ((quad[index].rgbRed * redScale) >> 8) & red_mask;
        unsigned int green = ((quad[index].rgbGreen * greenScale) >> 8) & green_mask;
        unsigned int blue = ((quad[index].rgbBlue * blueScale) >> 8) & blue_mask;
        *destination = static_cast<unsigned short>(red | green | blue);
        ++destination;
    }
}

TPalette16::TPalette16(const char* name, const TPalette24& p24)
    : resource(name, RType_palette)
{
    const unsigned int redScale = (red_mask + red_mask) & ~red_mask;
    const unsigned int greenScale = (green_mask + green_mask) & ~green_mask;
    const unsigned int blueScale = (blue_mask + blue_mask) & ~blue_mask;
    unsigned short* destination = Palette;
    for (int index = 0; index < 256; ++index) {
        unsigned int red = ((p24.Palette[3 * index] * redScale) >> 8) & red_mask;
        unsigned int green = ((p24.Palette[3 * index + 1] * greenScale) >> 8) & green_mask;
        unsigned int blue = ((p24.Palette[3 * index + 2] * blueScale) >> 8) & blue_mask;
        *destination = static_cast<unsigned short>(red | green | blue);
        ++destination;
    }
}

// The pointer-taking copy constructor, and the payload-only assignment behind
// it - both the TPalette24 shapes with the 0x200-byte table in place of the
// 0x300-byte one, and the assignment keeps the resource identity.
TPalette16::TPalette16(const TPalette16* copy)
    : resource(NULL, RType_null)
{
    memcpy(Palette, copy->Palette, sizeof(Palette));
}

TPalette16* TPalette16::operator=(const TPalette16* from)
{
    if (this != from)
        memcpy(Palette, from->Palette, sizeof(Palette));
    return this;
}

TPalette16::~TPalette16()
{
}

void TPalette16::Convert24to16(const unsigned char* p24, int rbits, int rshift,
                               int gbits, int gshift, int bbits, int bshift)
{
    unsigned short* destination = Palette;
    for (int index = 0; index < 256; ++index) {
        unsigned short red = static_cast<unsigned short>(
            (p24[3 * index] >> (8 - rbits)) << rshift);
        unsigned short green = static_cast<unsigned short>(
            (p24[3 * index + 1] >> (8 - gbits)) << gshift);
        unsigned short blue = static_cast<unsigned short>(
            (p24[3 * index + 2] >> (8 - bbits)) << bshift);
        *destination = static_cast<unsigned short>(red | green | blue);
        ++destination;
    }
}

void TPalette16::ConvertRGBAto16(const TRGBA* rgba, int rbits, int rshift,
                                 int gbits, int gshift, int bbits, int bshift)
{
    unsigned short* destination = Palette;
    for (int index = 0; index < 256; ++index) {
        unsigned short red = static_cast<unsigned short>(
            (rgba[index].Red >> (8 - rbits)) << rshift);
        unsigned short green = static_cast<unsigned short>(
            (rgba[index].Green >> (8 - gbits)) << gshift);
        unsigned short blue = static_cast<unsigned short>(
            (rgba[index].Blue >> (8 - bbits)) << bshift);
        *destination = static_cast<unsigned short>(red | green | blue);
        ++destination;
    }
}

void TPalette16::ConvertRGBQUADto16(const tagRGBQUAD* quad, int rbits,
                                    int rshift, int gbits, int gshift,
                                    int bbits, int bshift)
{
    unsigned short* destination = Palette;
    for (int index = 0; index < 256; ++index) {
        unsigned short red = static_cast<unsigned short>(
            (quad[index].rgbRed >> (8 - rbits)) << rshift);
        unsigned short green = static_cast<unsigned short>(
            (quad[index].rgbGreen >> (8 - gbits)) << gshift);
        unsigned short blue = static_cast<unsigned short>(
            (quad[index].rgbBlue >> (8 - bbits)) << bshift);
        *destination = static_cast<unsigned short>(red | green | blue);
        ++destination;
    }
}

void TPalette16::Cycle(int begin, int end, int step)
{
    if (step > 0) {
        for (int i = 0; i < step; ++i) {
            unsigned short saved = Palette[begin];
            memmove(&Palette[begin], &Palette[begin + 1],
                    (end - begin) * sizeof(Palette[0]));
            Palette[end] = saved;
        }
    } else {
        for (int i = 0; i < -step; ++i) {
            unsigned short saved = Palette[end];
            memmove(&Palette[begin + 1], &Palette[begin],
                    (end - begin) * sizeof(Palette[0]));
            Palette[begin] = saved;
        }
    }
}

void TPalette16::Colorize(float hue, float saturation)
{
    const unsigned int red_norm = std::numeric_limits<int>::max() / red_mask;
    const unsigned int green_norm = std::numeric_limits<int>::max() / green_mask;
    const unsigned int blue_norm = std::numeric_limits<int>::max() / blue_mask;
    for (int i = 10; i < 256; ++i) {
        unsigned int r = (Palette[i] & red_mask) * red_norm;
        unsigned int g = (Palette[i] & green_mask) * green_norm;
        unsigned int b = (Palette[i] & blue_mask) * blue_norm;
        const float value = static_cast<float>((r > g ? r : g) > b ? (r > g ? r : g) : b);
        const float f = static_cast<float>(fmod(hue * 6.0f, 1.0));
        const float p = value * (1.0f - saturation);
        const float q = value * (1.0f - saturation * f);
        const float t = value * (1.0f - saturation * (1.0f - f));
        switch (static_cast<int>(hue * 6.0f)) {
        case HSV_RED_SECTOR:     r = ftol(value); g = ftol(t); b = ftol(p); break;
        case HSV_YELLOW_SECTOR:  r = ftol(q); g = ftol(value); b = ftol(p); break;
        case HSV_GREEN_SECTOR:   r = ftol(p); g = ftol(value); b = ftol(t); break;
        case HSV_CYAN_SECTOR:    r = ftol(p); g = ftol(q); b = ftol(value); break;
        case HSV_BLUE_SECTOR:    r = ftol(t); g = ftol(p); b = ftol(value); break;
        case HSV_MAGENTA_SECTOR: r = ftol(value); g = ftol(p); b = ftol(q); break;
        }
        Palette[i] = static_cast<unsigned short>(
            ((r / red_norm) & red_mask) |
            ((g / green_norm) & green_mask) |
            ((b / blue_norm) & blue_mask));
    }
}

void TPalette16::AdjustHue(float hue, float amount)
{
    const unsigned int red_norm = std::numeric_limits<int>::max() / red_mask;
    const unsigned int green_norm = std::numeric_limits<int>::max() / green_mask;
    const unsigned int blueNorm = std::numeric_limits<int>::max() / blue_mask;
    for (int i = 10; i < 256; ++i) {
        unsigned int r = (Palette[i] & red_mask) * red_norm;
        unsigned int g = (Palette[i] & green_mask) * green_norm;
        unsigned int b = (Palette[i] & blue_mask) * blueNorm;
        float h;
        float s;
        float v;
        RGBToHSV(r, g, b, &h, &s, &v);
        float delta = hue - h;
        h += delta * amount;
        if (fabs(delta) > 0.5) {
            if (delta > 0.0)
                h += 1.0f - amount;
            else
                h += amount;
            if (h >= 1.0)
                h -= 1.0;
        }
        HSVToRGB(h, s, v, &r, &g, &b);
        Palette[i] = static_cast<unsigned short>(
            ((r / red_norm) & red_mask) |
            ((g / green_norm) & green_mask) |
            ((b / blueNorm) & blue_mask));
    }
}

void TPalette16::AdjustSaturation(float amount)
{
    const unsigned int red_norm =
        std::numeric_limits<int>::max() / red_mask;
    const unsigned int green_norm =
        std::numeric_limits<int>::max() / green_mask;
    const unsigned int blueNorm =
        std::numeric_limits<int>::max() / blue_mask;

    for (int i = 10; i < 256; ++i) {
        unsigned int r = (Palette[i] & red_mask) * red_norm;
        unsigned int g = (Palette[i] & green_mask) * green_norm;
        unsigned int b = (Palette[i] & blue_mask) * blueNorm;

        float h;
        float s;
        float v;
        RGBToHSV(r, g, b, &h, &s, &v);

        if (amount <= 1.0f) {
            s *= amount;
        } else {
            s = 1.0f - (1.0f - s) / amount;
        }

        HSVToRGB(h, s, v, &r, &g, &b);

        Palette[i] = static_cast<unsigned short>(
            ((r / red_norm) & red_mask) |
            ((g / green_norm) & green_mask) |
            ((b / blueNorm) & blue_mask));
    }
}

unsigned int TPalette16::getSize() const
{
    return sizeof(*this);
}

void TPalette16::AdjustValue(float amount)
{
    const unsigned int red_norm = std::numeric_limits<int>::max() / red_mask;
    const unsigned int green_norm = std::numeric_limits<int>::max() / green_mask;
    const unsigned int blueNorm = std::numeric_limits<int>::max() / blue_mask;
    for (int i = 10; i < 256; ++i) {
        unsigned int r = (Palette[i] & red_mask) * red_norm;
        unsigned int g = (Palette[i] & green_mask) * green_norm;
        unsigned int b = (Palette[i] & blue_mask) * blueNorm;
        float h;
        float s;
        float v;
        RGBToHSV(r, g, b, &h, &s, &v);
        if (amount <= 1.0f)
            v *= amount;
        else
            v = 1.0f - (1.0f - v) / amount;
        HSVToRGB(h, s, v, &r, &g, &b);
        Palette[i] = static_cast<unsigned short>(
            ((r / red_norm) & red_mask) |
            ((g / green_norm) & green_mask) |
            ((b / blueNorm) & blue_mask));
    }
}

// Quirk: unlike TPalette24::AdjustHSV and Bitmap24Bit::AdjustHSV, this
// version adjusts saturation before value and has no arm for bright,
// nearly unsaturated colours.
void TPalette16::AdjustHSV(float hue, float hue_adjust,
                           float saturation_adjust, float value_adjust)
{
    const unsigned int red_norm =
        std::numeric_limits<int>::max() / red_mask;
    const unsigned int green_norm =
        std::numeric_limits<int>::max() / green_mask;
    const unsigned int blueNorm =
        std::numeric_limits<int>::max() / blue_mask;

    for (int i = 10; i < 256; ++i) {
        unsigned int r = (Palette[i] & red_mask) * red_norm;
        unsigned int g = (Palette[i] & green_mask) * green_norm;
        unsigned int b = (Palette[i] & blue_mask) * blueNorm;

        float h;
        float s;
        float v;
        RGBToHSV(r, g, b, &h, &s, &v);

        if (hue_adjust >= 0.0f) {
            float delta = hue - h;
            h += delta * hue_adjust;
            if (fabs(delta) > 0.5) {
                if (delta > 0.0) {
                    h += 1.0f - hue_adjust;
                } else {
                    h += hue_adjust;
                }
                if (h >= 1.0) {
                    h -= 1.0;
                }
            }
        }

        if (saturation_adjust >= 0.0f) {
            if (saturation_adjust <= 1.0f) {
                s *= saturation_adjust;
            } else {
                s = 1.0f - (1.0f - s) / saturation_adjust;
            }
        }

        if (value_adjust >= 0.0) {
            if (value_adjust <= 1.0f) {
                v *= value_adjust;
            } else {
                v = 1.0f - (1.0f - v) / value_adjust;
            }
        }

        HSVToRGB(h, s, v, &r, &g, &b);

        Palette[i] = static_cast<unsigned short>(
            ((r / red_norm) & red_mask) |
            ((g / green_norm) & green_mask) |
            ((b / blueNorm) & blue_mask));
    }
}

void TPalette16::Gray()
{
    const unsigned int red_norm =
        std::numeric_limits<int>::max() / red_mask;
    const unsigned int green_norm =
        std::numeric_limits<int>::max() / green_mask;
    const unsigned int blue_norm =
        std::numeric_limits<int>::max() / blue_mask;

#define max(a, b) ((a) > (b) ? (a) : (b))
    for (int i = 10; i < 256; ++i) {
        unsigned int red = (Palette[i] & red_mask) * red_norm;
        unsigned int green = (Palette[i] & green_mask) * green_norm;
        unsigned int blue = (Palette[i] & blue_mask) * blue_norm;

        unsigned int gray = max(max(red, green), blue);

        Palette[i] = static_cast<unsigned short>(
            ((gray / red_norm) & red_mask) |
            ((gray / green_norm) & green_mask) |
            ((gray / blue_norm) & blue_mask));
    }
}
#undef max

TPalette24::TPalette24()
    : resource(NULL, RType_null)
{
}

TPalette24::TPalette24(const unsigned char* data)
    : resource(NULL, RType_null)
{
    memcpy(Palette, data, sizeof(Palette));
}

TPalette24::TPalette24(const TRGBA* rgba)
    : resource(NULL, RType_null)
{
    for (int index = 0; index < 256; ++index) {
        Palette[3 * index + 0] = rgba->Red;
        Palette[3 * index + 1] = rgba->Green;
        Palette[3 * index + 2] = rgba->Blue;
        ++rgba;
    }
}

TPalette24::TPalette24(const tagRGBQUAD* quad)
    : resource(NULL, RType_null)
{
    for (int index = 0; index < 256; ++index) {
        Palette[3 * index] = quad->rgbRed;
        Palette[3 * index + 1] = quad->rgbGreen;
        Palette[3 * index + 2] = quad->rgbBlue;
        ++quad;
    }
}

TPalette24::TPalette24(const TPalette24* copy)
    : resource(NULL, RType_null)
{
    memcpy(Palette, copy->Palette, sizeof(Palette));
}

TPalette24& TPalette24::operator=(const TPalette24& from)
{
    if (this != &from)
        memcpy(Palette, from.Palette, sizeof(Palette));
    return *this;
}

TPalette24::~TPalette24()
{
}

unsigned int TPalette24::getSize() const
{
    return sizeof(*this);
}

void TPalette24::Cycle(int begin, int end, int step)
{
    begin *= 3;
    end *= 3;
    if (step > 0) {
        for (int i = step; i > 0; --i) {
            int r = Palette[begin];
            int g = Palette[begin + 1];
            int b = Palette[begin + 2];
            memmove(Palette + begin, Palette + begin + 3, end - begin);
            Palette[end] = static_cast<unsigned char>(r);
            Palette[end + 1] = static_cast<unsigned char>(g);
            Palette[end + 2] = static_cast<unsigned char>(b);
        }
    } else {
        for (int i = -step; i > 0; --i) {
            int r = Palette[end];
            int g = Palette[end + 1];
            int b = Palette[end + 2];
            memmove(Palette + begin + 3, Palette + begin, end - begin);
            Palette[begin] = static_cast<unsigned char>(r);
            Palette[begin + 1] = static_cast<unsigned char>(g);
            Palette[begin + 2] = static_cast<unsigned char>(b);
        }
    }
}

void TPalette24::Colorize(float hue, float saturation)
{
    for (int i = 10; i < 256; ++i) {
        unsigned int r = Palette[3 * i];
        unsigned int g = Palette[3 * i + 1];
        unsigned int b = Palette[3 * i + 2];
        const float value = static_cast<float>((r > g ? r : g) > b ? (r > g ? r : g) : b);
        const int hextant = static_cast<int>(hue * 6.0f);
        const float f = static_cast<float>(fmod(hue * 6.0f, 1.0));
        const float p = value * (1.0f - saturation);
        const float q = value * (1.0f - saturation * f);
        const float t = value * (1.0f - saturation * (1.0f - f));
        switch (hextant) {
        case HSV_RED_SECTOR:     r = ftol(value); g = ftol(t); b = ftol(p); break;
        case HSV_YELLOW_SECTOR:  r = ftol(q); g = ftol(value); b = ftol(p); break;
        case HSV_GREEN_SECTOR:   r = ftol(p); g = ftol(value); b = ftol(t); break;
        case HSV_CYAN_SECTOR:    r = ftol(p); g = ftol(q); b = ftol(value); break;
        case HSV_BLUE_SECTOR:    r = ftol(t); g = ftol(p); b = ftol(value); break;
        case HSV_MAGENTA_SECTOR: r = ftol(value); g = ftol(p); b = ftol(q); break;
        }
        Palette[3 * i] = static_cast<unsigned char>(r);
        Palette[3 * i + 1] = static_cast<unsigned char>(g);
        Palette[3 * i + 2] = static_cast<unsigned char>(b);
    }
}

void TPalette24::Gray()
{
    for (int i = 10; i < 256; ++i) {
        unsigned int r = Palette[3 * i];
        unsigned int g = Palette[3 * i + 1];
        unsigned int b = Palette[3 * i + 2];
        unsigned int gray = (r > g ? r : g) > b ? (r > g ? r : g) : b;
        Palette[3 * i] = static_cast<unsigned char>(gray);
        Palette[3 * i + 1] = static_cast<unsigned char>(gray);
        Palette[3 * i + 2] = static_cast<unsigned char>(gray);
    }
}

void TPalette24::AdjustHSV(float hue, float hue_adjust,
                           float saturation_adjust, float value_adjust)
{
    const unsigned int red_norm =
        std::numeric_limits<int>::max() / 255;
    const unsigned int greenNorm =
        std::numeric_limits<int>::max() / 255;
    const unsigned int blueNorm =
        std::numeric_limits<int>::max() / 255;

    for (int i = 10; i < 256; ++i) {
        unsigned int r = Palette[3 * i + 0] * red_norm;
        unsigned int g = Palette[3 * i + 1] * greenNorm;
        unsigned int b = Palette[3 * i + 2] * blueNorm;

        float h;
        float s;
        float v;
        RGBToHSV(r, g, b, &h, &s, &v);

        if (hue_adjust >= 0.0f) {
            float delta = hue - h;
            h += delta * hue_adjust;
            if (fabs(delta) > 0.5) {
                if (delta > 0.0) {
                    h += 1.0f - hue_adjust;
                } else {
                    h += hue_adjust;
                }
                if (h >= 1.0) {
                    h -= 1.0;
                }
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
                s = (1.0f - v) * s * saturation_adjust * 4.0f;
            } else {
                s = 1.0f - (1.0f - s) / saturation_adjust;
            }
        }

        HSVToRGB(h, s, v, &r, &g, &b);

        Palette[3 * i + 0] = static_cast<unsigned char>(r / red_norm);
        Palette[3 * i + 1] = static_cast<unsigned char>(g / greenNorm);
        Palette[3 * i + 2] = static_cast<unsigned char>(b / blueNorm);
    }
}

static void RGBToHSV(unsigned int r, unsigned int g, unsigned int b,
                     float* h, float* s, float* v)
{
    static const float redHue = 0.0f;

    const unsigned int max =
        (r > g ? r : g) > b ? (r > g ? r : g) : b;
    const unsigned int min =
        (r < g ? r : g) < b ? (r < g ? r : g) : b;

    *v = static_cast<float>(max) / std::numeric_limits<int>::max();

    *s = max ? static_cast<float>(max - min) / static_cast<float>(max)
             : 0.0f;

    if (max - min) {
        float rc = static_cast<float>(max - r) /
                   static_cast<float>(max - min);
        float gc = static_cast<float>(max - g) /
                   static_cast<float>(max - min);
        float bc = static_cast<float>(max - b) /
                   static_cast<float>(max - min);

        if (r == max) {
            *h = (bc - gc) / 6.0f + redHue;
        } else if (g == max) {
            *h = (rc - bc) / 6.0f + 1.0f / 3.0f;
        } else {
            *h = (gc - rc) / 6.0f + 2.0f / 3.0f;
        }

        if (*h < 0.0f) {
            *h += 1.0f;
        }
    } else {
        *h = 0.0f;
    }
}

static void HSVToRGB(float h, float s, float v,
                     unsigned int* r, unsigned int* g, unsigned int* b)
{
    if (s != 0.0f) {
        const float f = static_cast<float>(fmod(h * 6.0f, 1.0));

        v *= static_cast<float>(std::numeric_limits<int>::max());
        const float p = v * (1.0f - s);
        const float q = v * (1.0f - s * f);
        const float t = v * (1.0f - s * (1.0f - f));

        switch (static_cast<int>(h * 6.0f)) {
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
            v * static_cast<float>(std::numeric_limits<int>::max()));
    }
}

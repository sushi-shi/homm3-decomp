#include <limits>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "palette.h"
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "platform.h"

// SetPixelFormat supplies the masks for packing display colors.
unsigned int TPalette16::green_mask;
unsigned int TPalette16::red_mask;
unsigned int TPalette16::blue_mask;

// The bias puts the rounded integer in the low 32 bits of the double.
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

// Where the channels of one table's colors lie: the display's 16-bit
// masks, or the 32-bit format's bytes. A color the operations below write
// also carries the fixed bits (0xff in the unused byte of a 32-bit
// palette color, truecolor.h).
struct TPaletteChannels {
    unsigned int red;
    unsigned int green;
    unsigned int blue;
    unsigned int fixed;
};

static const TPaletteChannels kChannels32 = {
    0xff0000, 0xff00, 0xff, kPixel32PaletteBits
};

static inline TPixel32 PaletteColor32(unsigned int red, unsigned int green,
                                      unsigned int blue)
{
    return kPixel32PaletteBits | (red << 16) | (green << 8) | blue;
}

// The 32-bit table of a palette known only by its 16-bit colors.
static void WidenPalette(TPixel32* p32, const unsigned short* p16)
{
    for (int index = 0; index < PALETTE_COLOR_COUNT; ++index)
        p32[index] = kPixel32PaletteBits | Pixel32FromRGB565(p16[index]);
}

static void FillPalette32(TPixel32* p32, const unsigned char* p24)
{
    for (int index = 0; index < PALETTE_COLOR_COUNT; ++index) {
        p32[index] = PaletteColor32(p24[3 * index], p24[3 * index + 1],
                                    p24[3 * index + 2]);
    }
}

static void FillPalette32(TPixel32* p32, const TRGBA* rgba)
{
    for (int index = 0; index < PALETTE_COLOR_COUNT; ++index) {
        p32[index] = PaletteColor32(rgba[index].Red, rgba[index].Green,
                                    rgba[index].Blue);
    }
}

static void FillPalette32(TPixel32* p32, const tagRGBQUAD* quad)
{
    for (int index = 0; index < PALETTE_COLOR_COUNT; ++index) {
        p32[index] = PaletteColor32(quad[index].rgbRed, quad[index].rgbGreen,
                                    quad[index].rgbBlue);
    }
}

// Rotate an inclusive range. A positive step moves colors toward begin.
//
//         [begin,end]
//     +1  A B C D -> B C D A
//     -1  A B C D -> D A B C
template <class TColor>
static void CycleTable(TColor* table, int begin, int end, int step)
{
    if (step > 0) {
        for (int i = step; i > 0; --i) {
            TColor saved = table[begin];
            memmove(&table[begin], &table[begin + 1],
                    (end - begin) * sizeof(table[0]));
            table[end] = saved;
        }
    } else {
        for (int i = -step; i > 0; --i) {
            TColor saved = table[end];
            memmove(&table[begin + 1], &table[begin],
                    (end - begin) * sizeof(table[0]));
            table[begin] = saved;
        }
    }
}

template <class TColor>
static void ColorizeTable(TColor* table, const TPaletteChannels& mask,
                          float hue, float saturation)
{
    const unsigned int red_norm = std::numeric_limits<int>::max() / mask.red;
    const unsigned int green_norm = std::numeric_limits<int>::max() / mask.green;
    const unsigned int blue_norm = std::numeric_limits<int>::max() / mask.blue;
    for (int i = GENERAL_RLE_FIRST_COLOR; i < PALETTE_COLOR_COUNT; ++i) {
        unsigned int r = (table[i] & mask.red) * red_norm;
        unsigned int g = (table[i] & mask.green) * green_norm;
        unsigned int b = (table[i] & mask.blue) * blue_norm;
        const float value = static_cast<float>(__max(__max(r, g), b));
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
        table[i] = static_cast<TColor>(
            ((r / red_norm) & mask.red) |
            ((g / green_norm) & mask.green) |
            ((b / blue_norm) & mask.blue) | mask.fixed);
    }
}

// Adjust saturation before brightness, each only where asked. The hue
// moves along the shorter arc around the color wheel.
template <class TColor>
static void AdjustTable(TColor* table, const TPaletteChannels& mask,
                        float hue, float hue_adjust,
                        float saturation_adjust, float value_adjust,
                        bool adjustHue, bool adjustSaturation,
                        bool adjustValue)
{
    const unsigned int red_norm =
        std::numeric_limits<int>::max() / mask.red;
    const unsigned int green_norm =
        std::numeric_limits<int>::max() / mask.green;
    const unsigned int blueNorm =
        std::numeric_limits<int>::max() / mask.blue;

    for (int i = GENERAL_RLE_FIRST_COLOR; i < PALETTE_COLOR_COUNT; ++i) {
        unsigned int r = (table[i] & mask.red) * red_norm;
        unsigned int g = (table[i] & mask.green) * green_norm;
        unsigned int b = (table[i] & mask.blue) * blueNorm;

        float h;
        float s;
        float v;
        RGBToHSV(r, g, b, &h, &s, &v);

        if (adjustHue) {
            float delta = hue - h;
            h += hue_adjust * delta;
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

        if (adjustSaturation) {
            if (saturation_adjust <= 1.0f) {
                s *= saturation_adjust;
            } else {
                s = 1.0f - (1.0f - s) / saturation_adjust;
            }
        }

        if (adjustValue) {
            if (value_adjust <= 1.0f) {
                v *= value_adjust;
            } else {
                v = 1.0f - (1.0f - v) / value_adjust;
            }
        }

        HSVToRGB(h, s, v, &r, &g, &b);

        table[i] = static_cast<TColor>(
            ((r / red_norm) & mask.red) |
            ((g / green_norm) & mask.green) |
            ((b / blueNorm) & mask.blue) | mask.fixed);
    }
}

// Use the brightest normalized channel for all three components.
template <class TColor>
static void GrayTable(TColor* table, const TPaletteChannels& mask)
{
    const unsigned int red_norm =
        std::numeric_limits<int>::max() / mask.red;
    const unsigned int green_norm =
        std::numeric_limits<int>::max() / mask.green;
    const unsigned int blue_norm =
        std::numeric_limits<int>::max() / mask.blue;

    for (int i = GENERAL_RLE_FIRST_COLOR; i < PALETTE_COLOR_COUNT; ++i) {
        unsigned int red = (table[i] & mask.red) * red_norm;
        unsigned int green = (table[i] & mask.green) * green_norm;
        unsigned int blue = (table[i] & mask.blue) * blue_norm;

        unsigned int gray = __max(__max(red, green), blue);

        table[i] = static_cast<TColor>(
            ((gray / red_norm) & mask.red) |
            ((gray / green_norm) & mask.green) |
            ((gray / blue_norm) & mask.blue) | mask.fixed);
    }
}

TPalette16::TPalette16()
    : resource(NULL, RType_null)
{
}

// Only the 16-bit colors are known, so the 32-bit ones are widened from
// them.
TPalette16::TPalette16(const unsigned short* data)
    : resource(NULL, RType_null)
{
    memcpy(Palette, data, sizeof(Palette));
    WidenPalette(Palette32, Palette);
}

TPalette16::TPalette16(const TPalette24& p24, int rbits, int rshift,
                       int gbits, int gshift, int bbits, int bshift)
    : resource(NULL, RType_null)
{
    Convert24to16(p24.Palette, rbits, rshift, gbits, gshift,
                  bbits, bshift);
    FillPalette32(Palette32, p24.Palette);
}

TPalette16::TPalette16(const TRGBA* rgba, int rbits, int rshift,
                       int gbits, int gshift, int bbits, int bshift)
    : resource(NULL, RType_null)
{
    ConvertRGBAto16(rgba, rbits, rshift, gbits, gshift, bbits, bshift);
    FillPalette32(Palette32, rgba);
}

TPalette16::TPalette16(const tagRGBQUAD* quad, int rbits, int rshift,
                       int gbits, int gshift, int bbits, int bshift)
    : resource(NULL, RType_null)
{
    ConvertRGBQUADto16(quad, rbits, rshift, gbits, gshift, bbits, bshift);
    FillPalette32(Palette32, quad);
}

TPalette16::TPalette16(const char* name, const TPalette24& p24,
                       int rbits, int rshift, int gbits, int gshift,
                       int bbits, int bshift)
    : resource(name, RType_palette)
{
    Convert24to16(p24.Palette, rbits, rshift, gbits, gshift,
                  bbits, bshift);
    FillPalette32(Palette32, p24.Palette);
}

// The bit immediately above a channel's mask scales its input byte.
// Multiplying by that power of two and shifting right by eight places
// the high bits in the channel.
//
//     RGB       rrrrrrrr  gggggggg  bbbbbbbb
//     565       rrrrrggggggbbbbb
//     555       0rrrrrgggggbbbbb
TPalette16::TPalette16(const TPalette24& p24)
    : resource(NULL, RType_null)
{
    unsigned short* p16 = Palette;
    const unsigned int rm1 = (red_mask << 1) & ~red_mask;
    const unsigned int gm1 = (green_mask << 1) & ~green_mask;
    const unsigned int bm1 = (blue_mask << 1) & ~blue_mask;
    for (int index = 0; index < PALETTE_COLOR_COUNT; ++index) {
        unsigned int red = ((p24.Palette[3 * index] * rm1) >> 8) & red_mask;
        unsigned int green = ((p24.Palette[3 * index + 1] * gm1) >> 8) & green_mask;
        unsigned int blue = ((p24.Palette[3 * index + 2] * bm1) >> 8) & blue_mask;
        *p16 = static_cast<unsigned short>(red | green | blue);
        ++p16;
    }
    FillPalette32(Palette32, p24.Palette);
}

TPalette16::TPalette16(const TRGBA* rgba)
    : resource(NULL, RType_null)
{
    unsigned short* p16 = Palette;
    const unsigned int rm1 = (red_mask << 1) & ~red_mask;
    const unsigned int gm1 = (green_mask << 1) & ~green_mask;
    const unsigned int bm1 = (blue_mask << 1) & ~blue_mask;
    for (int index = 0; index < PALETTE_COLOR_COUNT; ++index) {
        unsigned int red = ((rgba[index].Red * rm1) >> 8) & red_mask;
        unsigned int green = ((rgba[index].Green * gm1) >> 8) & green_mask;
        unsigned int blue = ((rgba[index].Blue * bm1) >> 8) & blue_mask;
        *p16 = static_cast<unsigned short>(red | green | blue);
        ++p16;
    }
    FillPalette32(Palette32, rgba);
}

TPalette16::TPalette16(const tagRGBQUAD* quad)
    : resource(NULL, RType_null)
{
    unsigned short* p16 = Palette;
    const unsigned int rm1 = (red_mask << 1) & ~red_mask;
    const unsigned int gm1 = (green_mask << 1) & ~green_mask;
    const unsigned int bm1 = (blue_mask << 1) & ~blue_mask;
    for (int index = 0; index < PALETTE_COLOR_COUNT; ++index) {
        unsigned int red = ((quad[index].rgbRed * rm1) >> 8) & red_mask;
        unsigned int green = ((quad[index].rgbGreen * gm1) >> 8) & green_mask;
        unsigned int blue = ((quad[index].rgbBlue * bm1) >> 8) & blue_mask;
        *p16 = static_cast<unsigned short>(red | green | blue);
        ++p16;
    }
    FillPalette32(Palette32, quad);
}

TPalette16::TPalette16(const char* name, const TPalette24& p24)
    : resource(name, RType_palette)
{
    unsigned short* p16 = Palette;
    const unsigned int rm1 = (red_mask << 1) & ~red_mask;
    const unsigned int gm1 = (green_mask << 1) & ~green_mask;
    const unsigned int bm1 = (blue_mask << 1) & ~blue_mask;
    for (int index = 0; index < PALETTE_COLOR_COUNT; ++index) {
        unsigned int red = ((p24.Palette[3 * index] * rm1) >> 8) & red_mask;
        unsigned int green = ((p24.Palette[3 * index + 1] * gm1) >> 8) & green_mask;
        unsigned int blue = ((p24.Palette[3 * index + 2] * bm1) >> 8) & blue_mask;
        *p16 = static_cast<unsigned short>(red | green | blue);
        ++p16;
    }
    FillPalette32(Palette32, p24.Palette);
}

// A copy starts as an unnamed resource. Assignment changes just the colors.
TPalette16::TPalette16(const TPalette16& copy)
    : resource(NULL, RType_null)
{
    memcpy(Palette, copy.Palette, sizeof(Palette));
    memcpy(Palette32, copy.Palette32, sizeof(Palette32));
}

TPalette16& TPalette16::operator=(const TPalette16& from)
{
    if (this != &from) {
        memcpy(Palette, from.Palette, sizeof(Palette));
        memcpy(Palette32, from.Palette32, sizeof(Palette32));
    }
    return *this;
}

TPalette16::~TPalette16()
{
}

// Keep the high bits of each color and shift them to the requested position.
void TPalette16::Convert24to16(const unsigned char* p24, int rbits, int rshift,
                               int gbits, int gshift, int bbits, int bshift)
{
    unsigned short* p16 = Palette;
    for (int index = 0; index < PALETTE_COLOR_COUNT; ++index) {
        unsigned short red = static_cast<unsigned short>(
            (p24[3 * index] >> (8 - rbits)) << rshift);
        unsigned short green = static_cast<unsigned short>(
            (p24[3 * index + 1] >> (8 - gbits)) << gshift);
        unsigned short blue = static_cast<unsigned short>(
            (p24[3 * index + 2] >> (8 - bbits)) << bshift);
        *p16 = static_cast<unsigned short>(red | green | blue);
        ++p16;
    }
}

void TPalette16::ConvertRGBAto16(const TRGBA* rgba, int rbits, int rshift,
                                 int gbits, int gshift, int bbits, int bshift)
{
    unsigned short* p16 = Palette;
    for (int index = 0; index < PALETTE_COLOR_COUNT; ++index) {
        unsigned short red = static_cast<unsigned short>(
            (rgba[index].Red >> (8 - rbits)) << rshift);
        unsigned short green = static_cast<unsigned short>(
            (rgba[index].Green >> (8 - gbits)) << gshift);
        unsigned short blue = static_cast<unsigned short>(
            (rgba[index].Blue >> (8 - bbits)) << bshift);
        *p16 = static_cast<unsigned short>(red | green | blue);
        ++p16;
    }
}

void TPalette16::ConvertRGBQUADto16(const tagRGBQUAD* quad, int rbits,
                                    int rshift, int gbits, int gshift,
                                    int bbits, int bshift)
{
    unsigned short* p16 = Palette;
    for (int index = 0; index < PALETTE_COLOR_COUNT; ++index) {
        unsigned short red = static_cast<unsigned short>(
            (quad[index].rgbRed >> (8 - rbits)) << rshift);
        unsigned short green = static_cast<unsigned short>(
            (quad[index].rgbGreen >> (8 - gbits)) << gshift);
        unsigned short blue = static_cast<unsigned short>(
            (quad[index].rgbBlue >> (8 - bbits)) << bshift);
        *p16 = static_cast<unsigned short>(red | green | blue);
        ++p16;
    }
}

// The operations below change both tables the same way; the 32-bit one
// works on 8 bits a channel.
TPaletteChannels TPalette16::DisplayChannels()
{
    TPaletteChannels channels = { red_mask, green_mask, blue_mask, 0 };
    return channels;
}

void TPalette16::Cycle(int begin, int end, int step)
{
    CycleTable(Palette, begin, end, step);
    CycleTable(Palette32, begin, end, step);
}

void TPalette16::Colorize(float hue, float saturation)
{
    ColorizeTable(Palette, DisplayChannels(), hue, saturation);
    ColorizeTable(Palette32, kChannels32, hue, saturation);
}

void TPalette16::AdjustHue(float hue, float amount)
{
    AdjustTable(Palette, DisplayChannels(), hue, amount, 0.0f, 0.0f,
                true, false, false);
    AdjustTable(Palette32, kChannels32, hue, amount, 0.0f, 0.0f,
                true, false, false);
}

void TPalette16::AdjustSaturation(float amount)
{
    AdjustTable(Palette, DisplayChannels(), 0.0f, 0.0f, amount, 0.0f,
                false, true, false);
    AdjustTable(Palette32, kChannels32, 0.0f, 0.0f, amount, 0.0f,
                false, true, false);
}

void TPalette16::AdjustValue(float amount)
{
    AdjustTable(Palette, DisplayChannels(), 0.0f, 0.0f, 0.0f, amount,
                false, false, true);
    AdjustTable(Palette32, kChannels32, 0.0f, 0.0f, 0.0f, amount,
                false, false, true);
}

int TPalette16::get_memory_usage() const
{
    return sizeof(*this);
}

// Negative adjustments leave the corresponding component unchanged.
void TPalette16::AdjustHSV(float hue, float hue_adjust,
                           float saturation_adjust, float value_adjust)
{
    const bool adjustHue = hue_adjust >= 0.0f;
    const bool adjustSaturation = saturation_adjust >= 0.0f;
    const bool adjustValue = value_adjust >= 0.0;
    AdjustTable(Palette, DisplayChannels(), hue, hue_adjust,
                saturation_adjust, value_adjust,
                adjustHue, adjustSaturation, adjustValue);
    AdjustTable(Palette32, kChannels32, hue, hue_adjust,
                saturation_adjust, value_adjust,
                adjustHue, adjustSaturation, adjustValue);
}

void TPalette16::Gray()
{
    GrayTable(Palette, DisplayChannels());
    GrayTable(Palette32, kChannels32);
}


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
    for (int index = 0; index < PALETTE_COLOR_COUNT; ++index) {
        Palette[3 * index + 0] = rgba->Red;
        Palette[3 * index + 1] = rgba->Green;
        Palette[3 * index + 2] = rgba->Blue;
        ++rgba;
    }
}

TPalette24::TPalette24(const tagRGBQUAD* quad)
    : resource(NULL, RType_null)
{
    for (int index = 0; index < PALETTE_COLOR_COUNT; ++index) {
        Palette[3 * index] = quad->rgbRed;
        Palette[3 * index + 1] = quad->rgbGreen;
        Palette[3 * index + 2] = quad->rgbBlue;
        ++quad;
    }
}

TPalette24::TPalette24(const TPalette24& copy)
    : resource(NULL, RType_null)
{
    memcpy(Palette, copy.Palette, sizeof(Palette));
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
    for (int i = GENERAL_RLE_FIRST_COLOR; i < PALETTE_COLOR_COUNT; ++i) {
        unsigned int r = Palette[3 * i];
        unsigned int g = Palette[3 * i + 1];
        unsigned int b = Palette[3 * i + 2];
        const float value = static_cast<float>(__max(__max(r, g), b));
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
    for (int i = GENERAL_RLE_FIRST_COLOR; i < PALETTE_COLOR_COUNT; ++i) {
        unsigned int r = Palette[3 * i];
        unsigned int g = Palette[3 * i + 1];
        unsigned int b = Palette[3 * i + 2];
        unsigned int gray = __max(__max(r, g), b);
        Palette[3 * i] = static_cast<unsigned char>(gray);
        Palette[3 * i + 1] = static_cast<unsigned char>(gray);
        Palette[3 * i + 2] = static_cast<unsigned char>(gray);
    }
}

int TPalette24::get_memory_usage() const
{
    return sizeof(*this);
}

// Adjust brightness first so the saturation boost can taper off for
// bright, nearly white colors.
void TPalette24::AdjustHSV(float hue, float hue_adjust,
                           float saturation_adjust, float value_adjust)
{
    const unsigned int red_norm =
        std::numeric_limits<int>::max() / 255;
    const unsigned int greenNorm =
        std::numeric_limits<int>::max() / 255;
    const unsigned int blueNorm =
        std::numeric_limits<int>::max() / 255;

    for (int i = GENERAL_RLE_FIRST_COLOR; i < PALETTE_COLOR_COUNT; ++i) {
        unsigned int r = Palette[3 * i + 0] * red_norm;
        unsigned int g = Palette[3 * i + 1] * greenNorm;
        unsigned int b = Palette[3 * i + 2] * blueNorm;

        float h;
        float s;
        float v;
        RGBToHSV(r, g, b, &h, &s, &v);

        if (hue_adjust >= 0.0f) {
            float delta = hue - h;
            h += hue_adjust * delta;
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
                s *= (1.0f - v) * saturation_adjust * 4.0f;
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

// Hue is a fraction of a turn. The strongest component picks the base
// angle, and the difference between the other two sets the offset.
//
//      0       1/6       1/3     1/2     2/3      5/6       1
//      red -- yellow -- green -- cyan -- blue -- magenta -- red
static void RGBToHSV(unsigned int r, unsigned int g, unsigned int b,
                     float* h, float* s, float* v)
{
    static const float redHue = 0.0f;
    static const float greenHue = 1.0f / 3.0f;
    static const float blueHue = 2.0f / 3.0f;

    const unsigned int max = __max(__max(r, g), b);
    const unsigned int min = __min(__min(r, g), b);

    *v = static_cast<float>(max) / std::numeric_limits<int>::max();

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

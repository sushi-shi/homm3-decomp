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
u32 TPalette16::green_mask;
u32 TPalette16::red_mask;
u32 TPalette16::blue_mask;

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

// Where the channels of one table's colors lie: the display's 16-bit
// masks, or the 32-bit format's bytes. A color the operations below write
// also carries the fixed bits (0xff in the unused byte of a 32-bit
// palette color, truecolor.h).
struct TPaletteChannels {
    u32 red;
    u32 green;
    u32 blue;
    u32 fixed;
};

static const TPaletteChannels kChannels32 = {
    0xff0000, 0xff00, 0xff, kPixel32PaletteBits
};

static inline TPixel32 PaletteColor32(u32 red, u32 green,
                                      u32 blue)
{
    return kPixel32PaletteBits | (red << 16) | (green << 8) | blue;
}

// The 32-bit table of a palette known only by its 16-bit colors.
static void WidenPalette(TPixel32* p32, const u16* p16)
{
    for (i32 index = 0; index < PALETTE_COLOR_COUNT; ++index)
        p32[index] = kPixel32PaletteBits | Pixel32FromRGB565(p16[index]);
}

static void FillPalette32(TPixel32* p32, const u8* p24)
{
    for (i32 index = 0; index < PALETTE_COLOR_COUNT; ++index) {
        p32[index] = PaletteColor32(p24[3 * index], p24[3 * index + 1],
                                    p24[3 * index + 2]);
    }
}

static void FillPalette32(TPixel32* p32, const TRGBA* rgba)
{
    for (i32 index = 0; index < PALETTE_COLOR_COUNT; ++index) {
        p32[index] = PaletteColor32(rgba[index].Red, rgba[index].Green,
                                    rgba[index].Blue);
    }
}

static void FillPalette32(TPixel32* p32, const tagRGBQUAD* quad)
{
    for (i32 index = 0; index < PALETTE_COLOR_COUNT; ++index) {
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
static void CycleTable(TColor* table, i32 begin, i32 end, i32 step)
{
    if (step > 0) {
        for (i32 i = step; i > 0; --i) {
            TColor saved = table[begin];
            memmove(&table[begin], &table[begin + 1],
                    (end - begin) * sizeof(table[0]));
            table[end] = saved;
        }
    } else {
        for (i32 i = -step; i > 0; --i) {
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
    const u32 red_norm = std::numeric_limits<i32>::max() / mask.red;
    const u32 green_norm = std::numeric_limits<i32>::max() / mask.green;
    const u32 blue_norm = std::numeric_limits<i32>::max() / mask.blue;
    for (i32 i = GENERAL_RLE_FIRST_COLOR; i < PALETTE_COLOR_COUNT; ++i) {
        u32 r = (table[i] & mask.red) * red_norm;
        u32 g = (table[i] & mask.green) * green_norm;
        u32 b = (table[i] & mask.blue) * blue_norm;
        const float value = static_cast<float>(__max(__max(r, g), b));
        const float f = static_cast<float>(fmod(hue * 6.0f, 1.0));
        const float p = value * (1.0f - saturation);
        const float q = value * (1.0f - saturation * f);
        const float t = value * (1.0f - saturation * (1.0f - f));
        switch (static_cast<i32>(hue * 6.0f)) {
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
    const u32 red_norm =
        std::numeric_limits<i32>::max() / mask.red;
    const u32 green_norm =
        std::numeric_limits<i32>::max() / mask.green;
    const u32 blueNorm =
        std::numeric_limits<i32>::max() / mask.blue;

    for (i32 i = GENERAL_RLE_FIRST_COLOR; i < PALETTE_COLOR_COUNT; ++i) {
        u32 r = (table[i] & mask.red) * red_norm;
        u32 g = (table[i] & mask.green) * green_norm;
        u32 b = (table[i] & mask.blue) * blueNorm;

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
    const u32 red_norm =
        std::numeric_limits<i32>::max() / mask.red;
    const u32 green_norm =
        std::numeric_limits<i32>::max() / mask.green;
    const u32 blue_norm =
        std::numeric_limits<i32>::max() / mask.blue;

    for (i32 i = GENERAL_RLE_FIRST_COLOR; i < PALETTE_COLOR_COUNT; ++i) {
        u32 red = (table[i] & mask.red) * red_norm;
        u32 green = (table[i] & mask.green) * green_norm;
        u32 blue = (table[i] & mask.blue) * blue_norm;

        u32 gray = __max(__max(red, green), blue);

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
TPalette16::TPalette16(const u16* data)
    : resource(NULL, RType_null)
{
    memcpy(Palette, data, sizeof(Palette));
    WidenPalette(Palette32, Palette);
}

TPalette16::TPalette16(const TPalette24& p24, i32 rbits, i32 rshift,
                       i32 gbits, i32 gshift, i32 bbits, i32 bshift)
    : resource(NULL, RType_null)
{
    Convert24to16(p24.Palette, rbits, rshift, gbits, gshift,
                  bbits, bshift);
    FillPalette32(Palette32, p24.Palette);
}

TPalette16::TPalette16(const TRGBA* rgba, i32 rbits, i32 rshift,
                       i32 gbits, i32 gshift, i32 bbits, i32 bshift)
    : resource(NULL, RType_null)
{
    ConvertRGBAto16(rgba, rbits, rshift, gbits, gshift, bbits, bshift);
    FillPalette32(Palette32, rgba);
}

TPalette16::TPalette16(const tagRGBQUAD* quad, i32 rbits, i32 rshift,
                       i32 gbits, i32 gshift, i32 bbits, i32 bshift)
    : resource(NULL, RType_null)
{
    ConvertRGBQUADto16(quad, rbits, rshift, gbits, gshift, bbits, bshift);
    FillPalette32(Palette32, quad);
}

TPalette16::TPalette16(const char* name, const TPalette24& p24,
                       i32 rbits, i32 rshift, i32 gbits, i32 gshift,
                       i32 bbits, i32 bshift)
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
    u16* p16 = Palette;
    const u32 rm1 = (red_mask << 1) & ~red_mask;
    const u32 gm1 = (green_mask << 1) & ~green_mask;
    const u32 bm1 = (blue_mask << 1) & ~blue_mask;
    for (i32 index = 0; index < PALETTE_COLOR_COUNT; ++index) {
        u32 red = ((p24.Palette[3 * index] * rm1) >> 8) & red_mask;
        u32 green = ((p24.Palette[3 * index + 1] * gm1) >> 8) & green_mask;
        u32 blue = ((p24.Palette[3 * index + 2] * bm1) >> 8) & blue_mask;
        *p16 = static_cast<u16>(red | green | blue);
        ++p16;
    }
    FillPalette32(Palette32, p24.Palette);
}

TPalette16::TPalette16(const TRGBA* rgba)
    : resource(NULL, RType_null)
{
    u16* p16 = Palette;
    const u32 rm1 = (red_mask << 1) & ~red_mask;
    const u32 gm1 = (green_mask << 1) & ~green_mask;
    const u32 bm1 = (blue_mask << 1) & ~blue_mask;
    for (i32 index = 0; index < PALETTE_COLOR_COUNT; ++index) {
        u32 red = ((rgba[index].Red * rm1) >> 8) & red_mask;
        u32 green = ((rgba[index].Green * gm1) >> 8) & green_mask;
        u32 blue = ((rgba[index].Blue * bm1) >> 8) & blue_mask;
        *p16 = static_cast<u16>(red | green | blue);
        ++p16;
    }
    FillPalette32(Palette32, rgba);
}

TPalette16::TPalette16(const tagRGBQUAD* quad)
    : resource(NULL, RType_null)
{
    u16* p16 = Palette;
    const u32 rm1 = (red_mask << 1) & ~red_mask;
    const u32 gm1 = (green_mask << 1) & ~green_mask;
    const u32 bm1 = (blue_mask << 1) & ~blue_mask;
    for (i32 index = 0; index < PALETTE_COLOR_COUNT; ++index) {
        u32 red = ((quad[index].rgbRed * rm1) >> 8) & red_mask;
        u32 green = ((quad[index].rgbGreen * gm1) >> 8) & green_mask;
        u32 blue = ((quad[index].rgbBlue * bm1) >> 8) & blue_mask;
        *p16 = static_cast<u16>(red | green | blue);
        ++p16;
    }
    FillPalette32(Palette32, quad);
}

TPalette16::TPalette16(const char* name, const TPalette24& p24)
    : resource(name, RType_palette)
{
    u16* p16 = Palette;
    const u32 rm1 = (red_mask << 1) & ~red_mask;
    const u32 gm1 = (green_mask << 1) & ~green_mask;
    const u32 bm1 = (blue_mask << 1) & ~blue_mask;
    for (i32 index = 0; index < PALETTE_COLOR_COUNT; ++index) {
        u32 red = ((p24.Palette[3 * index] * rm1) >> 8) & red_mask;
        u32 green = ((p24.Palette[3 * index + 1] * gm1) >> 8) & green_mask;
        u32 blue = ((p24.Palette[3 * index + 2] * bm1) >> 8) & blue_mask;
        *p16 = static_cast<u16>(red | green | blue);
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
void TPalette16::Convert24to16(const u8* p24, i32 rbits, i32 rshift,
                               i32 gbits, i32 gshift, i32 bbits, i32 bshift)
{
    u16* p16 = Palette;
    for (i32 index = 0; index < PALETTE_COLOR_COUNT; ++index) {
        u16 red = static_cast<u16>(
            (p24[3 * index] >> (8 - rbits)) << rshift);
        u16 green = static_cast<u16>(
            (p24[3 * index + 1] >> (8 - gbits)) << gshift);
        u16 blue = static_cast<u16>(
            (p24[3 * index + 2] >> (8 - bbits)) << bshift);
        *p16 = static_cast<u16>(red | green | blue);
        ++p16;
    }
}

void TPalette16::ConvertRGBAto16(const TRGBA* rgba, i32 rbits, i32 rshift,
                                 i32 gbits, i32 gshift, i32 bbits, i32 bshift)
{
    u16* p16 = Palette;
    for (i32 index = 0; index < PALETTE_COLOR_COUNT; ++index) {
        u16 red = static_cast<u16>(
            (rgba[index].Red >> (8 - rbits)) << rshift);
        u16 green = static_cast<u16>(
            (rgba[index].Green >> (8 - gbits)) << gshift);
        u16 blue = static_cast<u16>(
            (rgba[index].Blue >> (8 - bbits)) << bshift);
        *p16 = static_cast<u16>(red | green | blue);
        ++p16;
    }
}

void TPalette16::ConvertRGBQUADto16(const tagRGBQUAD* quad, i32 rbits,
                                    i32 rshift, i32 gbits, i32 gshift,
                                    i32 bbits, i32 bshift)
{
    u16* p16 = Palette;
    for (i32 index = 0; index < PALETTE_COLOR_COUNT; ++index) {
        u16 red = static_cast<u16>(
            (quad[index].rgbRed >> (8 - rbits)) << rshift);
        u16 green = static_cast<u16>(
            (quad[index].rgbGreen >> (8 - gbits)) << gshift);
        u16 blue = static_cast<u16>(
            (quad[index].rgbBlue >> (8 - bbits)) << bshift);
        *p16 = static_cast<u16>(red | green | blue);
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

void TPalette16::Cycle(i32 begin, i32 end, i32 step)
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

i32 TPalette16::get_memory_usage() const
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

TPalette24::TPalette24(const u8* data)
    : resource(NULL, RType_null)
{
    memcpy(Palette, data, sizeof(Palette));
}

TPalette24::TPalette24(const TRGBA* rgba)
    : resource(NULL, RType_null)
{
    for (i32 index = 0; index < PALETTE_COLOR_COUNT; ++index) {
        Palette[3 * index + 0] = rgba->Red;
        Palette[3 * index + 1] = rgba->Green;
        Palette[3 * index + 2] = rgba->Blue;
        ++rgba;
    }
}

TPalette24::TPalette24(const tagRGBQUAD* quad)
    : resource(NULL, RType_null)
{
    for (i32 index = 0; index < PALETTE_COLOR_COUNT; ++index) {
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

void TPalette24::Cycle(i32 begin, i32 end, i32 step)
{
    begin *= 3;
    end *= 3;
    if (step > 0) {
        for (i32 i = step; i > 0; --i) {
            i32 r = Palette[begin];
            i32 g = Palette[begin + 1];
            i32 b = Palette[begin + 2];
            memmove(Palette + begin, Palette + begin + 3, end - begin);
            Palette[end] = static_cast<u8>(r);
            Palette[end + 1] = static_cast<u8>(g);
            Palette[end + 2] = static_cast<u8>(b);
        }
    } else {
        for (i32 i = -step; i > 0; --i) {
            i32 r = Palette[end];
            i32 g = Palette[end + 1];
            i32 b = Palette[end + 2];
            memmove(Palette + begin + 3, Palette + begin, end - begin);
            Palette[begin] = static_cast<u8>(r);
            Palette[begin + 1] = static_cast<u8>(g);
            Palette[begin + 2] = static_cast<u8>(b);
        }
    }
}

void TPalette24::Colorize(float hue, float saturation)
{
    for (i32 i = GENERAL_RLE_FIRST_COLOR; i < PALETTE_COLOR_COUNT; ++i) {
        u32 r = Palette[3 * i];
        u32 g = Palette[3 * i + 1];
        u32 b = Palette[3 * i + 2];
        const float value = static_cast<float>(__max(__max(r, g), b));
        const i32 hextant = static_cast<i32>(hue * 6.0f);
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
        Palette[3 * i] = static_cast<u8>(r);
        Palette[3 * i + 1] = static_cast<u8>(g);
        Palette[3 * i + 2] = static_cast<u8>(b);
    }
}

void TPalette24::Gray()
{
    for (i32 i = GENERAL_RLE_FIRST_COLOR; i < PALETTE_COLOR_COUNT; ++i) {
        u32 r = Palette[3 * i];
        u32 g = Palette[3 * i + 1];
        u32 b = Palette[3 * i + 2];
        u32 gray = __max(__max(r, g), b);
        Palette[3 * i] = static_cast<u8>(gray);
        Palette[3 * i + 1] = static_cast<u8>(gray);
        Palette[3 * i + 2] = static_cast<u8>(gray);
    }
}

i32 TPalette24::get_memory_usage() const
{
    return sizeof(*this);
}

// Adjust brightness first so the saturation boost can taper off for
// bright, nearly white colors.
void TPalette24::AdjustHSV(float hue, float hue_adjust,
                           float saturation_adjust, float value_adjust)
{
    const u32 red_norm =
        std::numeric_limits<i32>::max() / 255;
    const u32 greenNorm =
        std::numeric_limits<i32>::max() / 255;
    const u32 blueNorm =
        std::numeric_limits<i32>::max() / 255;

    for (i32 i = GENERAL_RLE_FIRST_COLOR; i < PALETTE_COLOR_COUNT; ++i) {
        u32 r = Palette[3 * i + 0] * red_norm;
        u32 g = Palette[3 * i + 1] * greenNorm;
        u32 b = Palette[3 * i + 2] * blueNorm;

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

        Palette[3 * i + 0] = static_cast<u8>(r / red_norm);
        Palette[3 * i + 1] = static_cast<u8>(g / greenNorm);
        Palette[3 * i + 2] = static_cast<u8>(b / blueNorm);
    }
}

// Hue is a fraction of a turn. The strongest component picks the base
// angle, and the difference between the other two sets the offset.
//
//      0       1/6       1/3     1/2     2/3      5/6       1
//      red -- yellow -- green -- cyan -- blue -- magenta -- red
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

        if (*h < 0.0f) {
            *h += 1.0f;
        }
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

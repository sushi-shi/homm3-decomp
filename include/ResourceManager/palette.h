#ifndef HOMM3_PALETTE_H
#define HOMM3_PALETTE_H

#include "fixed_ints.h"
#include "hsv.h"
#include "resource.h"
#include "truecolor.h"

// A pixel indexes one of 256 colors. Size below counts bytes.
const i32 PALETTE_COLOR_COUNT = 256;

// Lower indices encode control runs. Palette adjustments skip the
// indices reserved by the general sprite format.
#define GENERAL_RLE_FIRST_COLOR 10
#define TILESET_RLE_FIRST_COLOR 5
#define ADVOBJ_RLE_FIRST_COLOR 6

struct tagRGBQUAD;
struct TPaletteChannels;

struct TRGBA {
    u8 Red;
    u8 Green;
    u8 Blue;
    u8 Alpha;
};

// Store 256 consecutive RGB triples, dropping alpha or the reserved byte.
//
//     TRGBA      R G B A   R G B A
//     RGBQUAD    B G R .   B G R .
//     Palette    R G B     R G B
class TPalette24 : public resource {
public:
    enum { Size = PALETTE_COLOR_COUNT * 3 };

    TPalette24();
    TPalette24(const u8* data);
    TPalette24(const TRGBA* rgba);
    TPalette24(const tagRGBQUAD* quad);
    u8 Palette[Size];
    TPalette24(const TPalette24& copy);
    TPalette24& operator=(const TPalette24& from);
    virtual ~TPalette24();
    virtual i32 get_memory_usage() const;
    void Cycle(i32 begin, i32 end, i32 step);
    void Colorize(float hue, float saturation);
    void Gray();
    void AdjustHSV(float hue, float hue_adjust, float saturation_adjust,
                   float value_adjust);
};

class TPalette16 : public resource {
public:
    enum { Size = PALETTE_COLOR_COUNT * 2 };  // Two bytes per color.

    TPalette16();
    TPalette16(const TPalette24& p24);
    TPalette16(const TRGBA* rgba);
    TPalette16(const tagRGBQUAD* quad);
    TPalette16(const char* name, const TPalette24& p24);
    TPalette16(const tagRGBQUAD* quad, i32 rbits, i32 rshift,
               i32 gbits, i32 gshift, i32 bbits, i32 bshift);
    TPalette16(const TPalette24& p24,
               i32 rbits, i32 rshift, i32 gbits, i32 gshift,
               i32 bbits, i32 bshift);
    TPalette16(const TRGBA* rgba,
               i32 rbits, i32 rshift, i32 gbits, i32 gshift,
               i32 bbits, i32 bshift);
    TPalette16(const char* name, const TPalette24& p24,
               i32 rbits, i32 rshift, i32 gbits, i32 gshift,
               i32 bbits, i32 bshift);

    static void SetPixelFormat(u32 red, u32 green, u32 blue)
    {
        red_mask = red;
        green_mask = green;
        blue_mask = blue;
    }

    // One color in the format of the display.
    static u16 Pixel(u8 red, u8 green, u8 blue);

    u16 Palette[PALETTE_COLOR_COUNT];
    // The same colours in the 32-bit screen format, 8 bits a channel
    // (truecolor.h), kept by every constructor and operation beside the
    // 16-bit ones and made from the same 24-bit colours. There is no way to
    // set only the 16-bit ones: the 32-bit ones would lose their low bits.
    TPixel32 Palette32[PALETTE_COLOR_COUNT];

private:
    // Display masks shared by all 16-bit palettes.
    static u32 red_mask;
    static u32 green_mask;
    static u32 blue_mask;

public:
    TPalette16(const TPalette16& copy);

    virtual ~TPalette16();

    virtual i32 get_memory_usage() const;

    TPalette16& operator=(const TPalette16& from);
    void Cycle(i32 begin, i32 end, i32 step);
    void Colorize(float hue, float saturation);
    void Gray();
    void AdjustHue(float hue, float amount);
    void AdjustSaturation(float amount);
    void AdjustValue(float amount);
    void AdjustHSV(float hue, float hue_adjust, float saturation_adjust,
                   float value_adjust);

private:
    static TPaletteChannels DisplayChannels();
    void Convert24to16(const u8* p24, i32 rbits, i32 rshift,
                       i32 gbits, i32 gshift, i32 bbits, i32 bshift);

    void ConvertRGBAto16(const TRGBA* rgba, i32 rbits, i32 rshift,
                         i32 gbits, i32 gshift, i32 bbits, i32 bshift);
    void ConvertRGBQUADto16(const tagRGBQUAD* quad, i32 rbits, i32 rshift,
                            i32 gbits, i32 gshift, i32 bbits, i32 bshift);
};

// System palette used by the interface. Recruit borders use 31 and 36,
// level-up selections use 45 and the player colors start at 64.
extern TPalette16* gGamePalette;

#endif

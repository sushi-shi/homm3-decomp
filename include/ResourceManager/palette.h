#ifndef HOMM3_PALETTE_H
#define HOMM3_PALETTE_H

#include "hsv.h"
#include "resource.h"
#include "truecolor.h"

// A pixel indexes one of 256 colors. Size below counts bytes.
const int PALETTE_COLOR_COUNT = 256;

// Lower indices encode control runs. Palette adjustments skip the
// indices reserved by the general sprite format.
#define GENERAL_RLE_FIRST_COLOR 10
#define TILESET_RLE_FIRST_COLOR 5
#define ADVOBJ_RLE_FIRST_COLOR 6

struct tagRGBQUAD;
struct TPaletteChannels;

struct TRGBA {
    unsigned char Red;
    unsigned char Green;
    unsigned char Blue;
    unsigned char Alpha;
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
    TPalette24(const unsigned char* data);
    TPalette24(const TRGBA* rgba);
    TPalette24(const tagRGBQUAD* quad);
    unsigned char Palette[Size];
    TPalette24(const TPalette24& copy);
    TPalette24& operator=(const TPalette24& from);
    virtual ~TPalette24();
    virtual int get_memory_usage() const;
    void Cycle(int begin, int end, int step);
    void Colorize(float hue, float saturation);
    void Gray();
    void AdjustHSV(float hue, float hue_adjust, float saturation_adjust,
                   float value_adjust);
};

class TPalette16 : public resource {
public:
    enum { Size = PALETTE_COLOR_COUNT * 2 };  // Two bytes per color.

    TPalette16();
    TPalette16(const unsigned short* data);
    TPalette16(const TPalette24& p24);
    TPalette16(const TRGBA* rgba);
    TPalette16(const tagRGBQUAD* quad);
    TPalette16(const char* name, const TPalette24& p24);
    TPalette16(const tagRGBQUAD* quad, int rbits, int rshift,
               int gbits, int gshift, int bbits, int bshift);
    TPalette16(const TPalette24& p24,
               int rbits, int rshift, int gbits, int gshift,
               int bbits, int bshift);
    TPalette16(const TRGBA* rgba,
               int rbits, int rshift, int gbits, int gshift,
               int bbits, int bshift);
    TPalette16(const char* name, const TPalette24& p24,
               int rbits, int rshift, int gbits, int gshift,
               int bbits, int bshift);

    static void SetPixelFormat(unsigned int red, unsigned int green, unsigned int blue)
    {
        red_mask = red;
        green_mask = green;
        blue_mask = blue;
    }

    unsigned short Palette[PALETTE_COLOR_COUNT];
    // The same colours in the 32-bit screen format, 8 bits a channel
    // (truecolor.h), kept by every constructor and operation beside the
    // 16-bit ones. Made from the 24-bit colours where a constructor has
    // them, else widened from the 16-bit ones.
    TPixel32 Palette32[PALETTE_COLOR_COUNT];

private:
    // Display masks shared by all 16-bit palettes.
    static unsigned int red_mask;
    static unsigned int green_mask;
    static unsigned int blue_mask;

public:
    TPalette16(const TPalette16& copy);

    virtual ~TPalette16();

    virtual int get_memory_usage() const;

    TPalette16& operator=(const TPalette16& from);
    void Cycle(int begin, int end, int step);
    void Colorize(float hue, float saturation);
    void Gray();
    void AdjustHue(float hue, float amount);
    void AdjustSaturation(float amount);
    void AdjustValue(float amount);
    void AdjustHSV(float hue, float hue_adjust, float saturation_adjust,
                   float value_adjust);

private:
    static TPaletteChannels DisplayChannels();
    void Convert24to16(const unsigned char* p24, int rbits, int rshift,
                       int gbits, int gshift, int bbits, int bshift);

    void ConvertRGBAto16(const TRGBA* rgba, int rbits, int rshift,
                         int gbits, int gshift, int bbits, int bshift);
    void ConvertRGBQUADto16(const tagRGBQUAD* quad, int rbits, int rshift,
                            int gbits, int gshift, int bbits, int bshift);
};

// System palette used by the interface. Recruit borders use 31 and 36,
// level-up selections use 45 and the player colors start at 64.
extern TPalette16* gGamePalette;

#endif

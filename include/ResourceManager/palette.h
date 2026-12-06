#ifndef HOMM3_PALETTE_H
#define HOMM3_PALETTE_H

#include "hsv.h"
#include "resource.h"

struct tagRGBQUAD;

struct TRGBA {
    unsigned char Red;
    unsigned char Green;
    unsigned char Blue;
    unsigned char Alpha;
};

// Bootstrap VIEW of the 16-bit palette resource; Dispose is the shared
// resource slot 1. Raw palette records (distinct from the
// resource-derived TPalette* classes).
class palette {
public:
    unsigned short m_data[256];
};

class paletteHiColor {
public:
    unsigned char m_data[256][3];
};

// This is the resource-owning 24-bit palette class, distinct from the
// same-sized paletteHiColor raw record embedded in Bitmap816.
class TPalette24 : public resource {
public:
    TPalette24();
    TPalette24(const unsigned char* data);
    TPalette24(const TRGBA* rgba);
    TPalette24(const tagRGBQUAD* quad);
    unsigned char Palette[768];
    TPalette24(const TPalette24* copy);
    TPalette24& operator=(const TPalette24& from);
    // A throw() here erases that chain (the map collapses to one entry).
    virtual ~TPalette24();
    virtual unsigned int getSize() const;
    void Cycle(int begin, int end, int step);
    void Colorize(float hue, float saturation);
    void Gray();
    void AdjustHSV(float hue, float hue_adjust, float saturation_adjust,
                   float value_adjust);
};

class TPalette16 : public resource {
public:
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

    // Declared here because font embeds a TPalette16 BY VALUE and its
    // constructor runs this body on that subobject as a member initializer.
    // Declaration only - the body stays palette's. No receiver; three mask
    // stores.
    static void SetPixelFormat(unsigned int red, unsigned int green, unsigned int blue)
    {
        red_mask = red;
        green_mask = green;
        blue_mask = blue;
    }

    unsigned short Palette[256];

private:
    static unsigned int red_mask;
    static unsigned int green_mask;
    static unsigned int blue_mask;

public:
    TPalette16(const TPalette16* copy);

    virtual ~TPalette16();

    virtual unsigned int getSize() const;

    TPalette16* operator=(const TPalette16* from);
    void Cycle(int begin, int end, int step);
    void Colorize(float hue, float saturation);
    void Gray();
    void AdjustHue(float hue, float amount);
    void AdjustSaturation(float amount);
    void AdjustValue(float amount);
    void AdjustHSV(float hue, float hue_adjust, float saturation_adjust,
                   float value_adjust);

private:
    void Convert24to16(const unsigned char* p24, int rbits, int rshift,
                       int gbits, int gshift, int bbits, int bshift);

    void ConvertRGBAto16(const TRGBA* rgba, int rbits, int rshift,
                         int gbits, int gshift, int bbits, int bshift);
    void ConvertRGBQUADto16(const tagRGBQUAD* quad, int rbits, int rshift,
                            int gbits, int gshift, int bbits, int bshift);
};

// The game's 16-bit system palette, declared beside its type; kb.cpp owns
// the definition. army::DrawToBuffer reads the highlight color out of it;
// the game uses indices 31 and 36 for normal and selected recruit borders,
// 45 for level-up selection and 64 onwards for players; townmgr.h records
// the band CycleOutline walks.
extern TPalette16* gGamePalette;
extern TPalette16* gPlayerPalette;
extern TPalette24* gPlayerPalette24;

namespace ResourceManager {
TPalette16* GetPalette(const char* name);
}

#endif

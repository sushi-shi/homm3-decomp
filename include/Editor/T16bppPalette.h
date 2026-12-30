// A 256-entry palette in the editor's 16-bit pixel format, as far as the
// map windows use it: the 5:5:5 entry of a three-byte colour.
#ifndef HOMM3_EDITOR_T16BPPPALETTE_H
#define HOMM3_EDITOR_T16BPPPALETTE_H

#include "fixed_ints.h"

// A colour of eight bits a channel.
struct TRGB {
    u8 red;
    u8 green;
    u8 blue;
};

class T16bppPalette {
public:
    static u16 rgbToEntry(const TRGB& rgb);
};

#endif

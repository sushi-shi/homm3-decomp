// T16bppPalette.h - a 256-entry palette in the editor's 16-bit pixel
// format, as far as the map windows use it.
#ifndef HOMM3_EDITOR_T16BPPPALETTE_H
#define HOMM3_EDITOR_T16BPPPALETTE_H

// Three bytes per entry: T16bppPalette(const TRGB*) steps its source by 3.
struct TRGB {
    unsigned char red;
    unsigned char green;
    unsigned char blue;
};

class T16bppPalette {
public:
    static unsigned short rgbToEntry(const TRGB& rgb);
};

#endif

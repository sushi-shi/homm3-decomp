// A 256-entry palette in the editor's 16-bit pixel format, as far as the
// map windows use it: the 5:5:5 entry of a three-byte colour.
#ifndef HOMM3_EDITOR_T16BPPPALETTE_H
#define HOMM3_EDITOR_T16BPPPALETTE_H

// A colour of eight bits a channel.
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

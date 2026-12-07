// Reconstructed Victor palette module (Catenary Systems): the stock
// palettes and the colour tables the reduction code shares. No retail
// body: only dropped code calls defaultpalette and rainbowpalette, so
// /OPT:REF drops both (VC5's /O2 implies /Gy), but the tables are this
// member's .rdata and retail links them (0x644130..0x644450). repfiles98
// places the tables in the .data of the object between Victorversion and
// wtaverage, the one that holds these two functions (0x416038..0x416196);
// the colour-reduction member (colordither, colorscatter, their row
// kernels) and convert8bitto1bit read them as externals. Retail pulls this
// member after the bits member, through the colour-reduction member's
// externals (docs/vc6/victor-library.md, "Period copies of the library").
// Table names are invented; the functions are reconstructed from
// repfiles98 (addresses below).
#include "va.h"

#include "victor.h"

// Three RGB bits (red = 1, green = 2, blue = 4) -> standard VGA color index.
DATA(0x00644130) const unsigned char g_victorRgbToVgaIndex[8] = {
    0, 12, 10, 14, 9, 13, 11, 15
};
// 6x6x6 color-cube index -> palette entry, filled from 225 downward.
DATA(0x00644138) const unsigned char g_victorColorCubeIndices[216] = {
    225, 224, 223, 222, 221, 220, 219, 218, 217, 216, 215, 214, 213, 212, 211, 210,
    209, 208, 207, 206, 205, 204, 203, 202, 201, 200, 199, 198, 197, 196, 195, 194,
    193, 192, 191, 190, 189, 188, 187, 186, 185, 184, 183, 182, 181, 180, 179, 178,
    177, 176, 175, 174, 173, 172, 171, 170, 169, 168, 167, 166, 165, 164, 163, 162,
    161, 160, 159, 158, 157, 156, 155, 154, 153, 152, 151, 150, 149, 148, 147, 146,
    145, 144, 143, 142, 141, 140, 139, 138, 137, 136, 135, 134, 133, 132, 131, 130,
    129, 128, 127, 126, 125, 124, 123, 122, 121, 120, 119, 118, 117, 116, 115, 114,
    113, 112, 111, 110, 109, 108, 107, 106, 105, 104, 103, 102, 101, 100, 99, 98,
    97, 96, 95, 94, 93, 92, 91, 90, 89, 88, 87, 86, 85, 84, 83, 82,
    81, 80, 79, 78, 77, 76, 75, 74, 73, 72, 71, 70, 69, 68, 67, 66,
    65, 64, 63, 62, 61, 60, 59, 58, 57, 56, 55, 54, 53, 52, 51, 50,
    49, 48, 47, 46, 45, 44, 43, 42, 41, 40, 39, 38, 37, 36, 35, 34,
    33, 32, 31, 30, 29, 28, 27, 26, 25, 24, 23, 22, 21, 20, 19, 18,
    17, 16, 15, 14, 13, 12, 11, 10
};
// 8x8 ordered-dither thresholds on the 51-step cube scale (0..50).
DATA(0x00644210) const unsigned char g_victorOrderedDither[64] = {
    0, 38, 9, 47, 2, 40, 11, 50,
    25, 12, 35, 22, 27, 15, 37, 24,
    6, 44, 3, 41, 8, 47, 5, 43,
    31, 19, 28, 15, 34, 21, 31, 18,
    1, 39, 11, 49, 0, 39, 10, 48,
    27, 14, 36, 23, 26, 13, 35, 23,
    7, 46, 4, 43, 7, 45, 3, 42,
    33, 20, 30, 17, 32, 19, 29, 16
};
// Channel byte -> cube level and remainder (x / 51, x % 51).
DATA(0x00644250) const unsigned char g_victorDivide51[256] = {
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 1, 1, 1, 1, 1, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2,
    2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2,
    2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2,
    2, 2, 2, 2, 2, 2, 2, 2, 2, 3, 3, 3, 3, 3, 3, 3,
    3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3,
    3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3,
    3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 4, 4, 4, 4,
    4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4,
    4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4,
    4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 5
};
DATA(0x00644350) const unsigned char g_victorModulo51[256] = {
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15,
    16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31,
    32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47,
    48, 49, 50, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12,
    13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28,
    29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44,
    45, 46, 47, 48, 49, 50, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9,
    10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25,
    26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41,
    42, 43, 44, 45, 46, 47, 48, 49, 50, 0, 1, 2, 3, 4, 5, 6,
    7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22,
    23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38,
    39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 0, 1, 2, 3,
    4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19,
    20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35,
    36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 0
};

enum { victorSystemColors = 20, victorStaticColors = 10 };

// repfiles98 0x416038: the 16 VGA colours of the default system palette
// (entries 0..7 and 12..19) for an 8-bit image.
OD_ADDRESS(0x007420a0, 0x78)
int _export WINAPI defaultpalette(imgdes* srcimg)
{
    PALETTEENTRY system[victorSystemColors];
    RGBQUAD* entry = srcimg->palette;
    HGDIOBJ stock = GetStockObject(DEFAULT_PALETTE);
    int i;
    if (srcimg->bmh->biBitCount != victorIndexedColor || !srcimg->palette)
        return 0;
    GetPaletteEntries((HPALETTE)stock, 0, victorSystemColors, system);
    for (i = 0; i < victorSystemColors;) {
        entry->rgbRed = system[i].peRed;
        entry->rgbGreen = system[i].peGreen;
        entry->rgbBlue = system[i].peBlue;
        ++entry;
        if (++i == 8)
            i = 12;
    }
    srcimg->colors = 16;
    return 16;
}

// repfiles98 0x4160b4: the first ten system colours, the 6x6x6 cube (red
// slowest, from 255 down), twenty greys from 16 up and the last ten system
// colours.
OD_ADDRESS(0x00742120, 0xe1)
int _export WINAPI rainbowpalette(imgdes* srcimg)
{
    PALETTEENTRY system[victorSystemColors];
    RGBQUAD* entry = srcimg->palette;
    HGDIOBJ stock = GetStockObject(DEFAULT_PALETTE);
    PALETTEENTRY* color;
    int red;
    int grey;
    int count;
    if (srcimg->bmh->biBitCount != victorIndexedColor || !srcimg->palette)
        return 0;
    GetPaletteEntries((HPALETTE)stock, 0, victorSystemColors, system);
    for (color = system; color < system + victorStaticColors; ++color) {
        entry->rgbRed = color->peRed;
        entry->rgbGreen = color->peGreen;
        entry->rgbBlue = color->peBlue;
        ++entry;
    }
    for (red = 255; red >= 0; red -= 51) {
        int green;
        for (green = 255; green >= 0; green -= 51) {
            int blue;
            for (blue = 255; blue >= 0; blue -= 51) {
                entry->rgbBlue = (unsigned char)blue;
                entry->rgbGreen = (unsigned char)green;
                entry->rgbRed = (unsigned char)red;
                ++entry;
            }
        }
    }
    grey = 16;
    for (count = 20; count; --count) {
        entry->rgbBlue = (unsigned char)grey;
        entry->rgbGreen = (unsigned char)grey;
        entry->rgbRed = (unsigned char)grey;
        ++entry;
        grey += 12;
    }
    for (color = system + victorStaticColors; color < system + victorSystemColors; ++color) {
        entry->rgbRed = color->peRed;
        entry->rgbGreen = color->peGreen;
        entry->rgbBlue = color->peBlue;
        ++entry;
    }
    srcimg->colors = 256;
    return 256;
}

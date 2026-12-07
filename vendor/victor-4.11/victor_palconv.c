// Reconstructed Victor palette-conversion module (Catenary Systems):
// image palettes to and from GDI palettes. No retail body: only the
// allocation member's dropped view code calls victowinpal, so /OPT:REF
// drops these functions (VC5's /O2 implies /Gy). Each body is reconstructed
// from the 1997 Victor build `repfiles98.dll` (addresses below). The DLLs
// keep the two together; `usetable`, directly ahead of them in the 1995-97
// builds (0x4152d4) and apart from them in dv95_124, is usertab.c, and the
// two-image row driver that repfiles98 keeps ahead of it is twoimage.c.
#include "va.h"

#include <stdlib.h>
#include <string.h>

#include "victor.h"

// repfiles98 0x4152f0: a GDI palette from the image's palette, after
// giving a palette-less image its grey scale.
OD_ADDRESS(0x007401f0, 0xa6)
int _export WINAPI victowinpal(imgdes* srcimg, HPALETTE* hPal)
{
    *hPal = 0;
    if (!srcimg->colors)
        CreateDefaultPalette_(srcimg);
    if (srcimg->colors) {
        LOGPALETTE* entries = (LOGPALETTE*)(calloc(srcimg->colors * sizeof(PALETTEENTRY) + 8, 1));
        int i;
        if (!entries)
            return -14;
        entries->palVersion = 0x300;
        entries->palNumEntries = (WORD)srcimg->colors;
        for (i = 0; i < srcimg->colors; ++i) {
            entries->palPalEntry[i].peRed = srcimg->palette[i].rgbRed;
            entries->palPalEntry[i].peGreen = srcimg->palette[i].rgbGreen;
            entries->palPalEntry[i].peBlue = srcimg->palette[i].rgbBlue;
        }
        *hPal = CreatePalette(entries);
        free(entries);
    }
    return 0;
}

// repfiles98 0x415398: the image's palette from a GDI palette, as many
// entries as both hold.
OD_ADDRESS(0x007402a0, 0xd0)
int _export WINAPI wintovicpal(HPALETTE hPal, imgdes* desimg)
{
    int count;
    if (desimg->palette && desimg->bmh->biBitCount != victorTrueColor) {
        int capacity;
        PALETTEENTRY* entries;
        int i;
        GetObject(hPal, sizeof(count), &count);
        capacity = 1 << desimg->bmh->biBitCount;
        if (count > capacity)
            count = capacity;
        entries = (PALETTEENTRY*)(calloc(count * sizeof(PALETTEENTRY), 1));
        if (!entries)
            return -14;
        desimg->colors = count;
        GetPaletteEntries(hPal, 0, count, entries);
        for (i = 0; i < count; ++i) {
            desimg->palette[i].rgbRed = entries[i].peRed;
            desimg->palette[i].rgbGreen = entries[i].peGreen;
            desimg->palette[i].rgbBlue = entries[i].peBlue;
            desimg->palette[i].rgbReserved = 0;
        }
        free(entries);
    }
    return 0;
}

// Reconstructed Victor palette-conversion module (Catenary Systems):
// image palettes to and from GDI palettes. No retail body: only the
// allocation member's dropped view code calls victowinpal, so /OPT:REF
// drops both functions (VC5's /O2 implies /Gy). Each body is reconstructed
// from the 1997 Victor build `repfiles98.dll` (addresses below). The DLLs
// keep the two together; `usetable` stands directly ahead of them in the
// 1995-97 builds (0x4152d4) and apart from them in dv95_124, so its object
// is not settled and it is not reconstructed here.
#include "va.h"

#include <stdlib.h>

#include "victor.h"

// repfiles98 0x4152f0: a GDI palette from the image's palette, after
// giving a palette-less image its grey scale.
int __stdcall victowinpal(imgdes* image, HPALETTE* palette)
{
    *palette = 0;
    if (!image->colors)
        victorInitializeGrayscalePalette(image);
    if (image->colors) {
        LOGPALETTE* entries = static_cast<LOGPALETTE*>(
            calloc(image->colors * sizeof(PALETTEENTRY) + 8, 1));
        if (!entries)
            return -14;
        entries->palVersion = 0x300;
        entries->palNumEntries = static_cast<WORD>(image->colors);
        for (int i = 0; i < image->colors; ++i) {
            entries->palPalEntry[i].peRed = image->palette[i].rgbRed;
            entries->palPalEntry[i].peGreen = image->palette[i].rgbGreen;
            entries->palPalEntry[i].peBlue = image->palette[i].rgbBlue;
        }
        *palette = CreatePalette(entries);
        free(entries);
    }
    return 0;
}

// repfiles98 0x415398: the image's palette from a GDI palette, as many
// entries as both hold.
int __stdcall wintovicpal(HPALETTE palette, imgdes* image)
{
    int count;
    if (image->palette && image->bmh->biBitCount != victorTrueColor) {
        GetObject(palette, sizeof(count), &count);
        int capacity = 1 << image->bmh->biBitCount;
        if (capacity < count)
            count = capacity;
        PALETTEENTRY* entries = static_cast<PALETTEENTRY*>(
            calloc(count * sizeof(PALETTEENTRY), 1));
        if (!entries)
            return -14;
        image->colors = count;
        GetPaletteEntries(palette, 0, count, entries);
        for (int i = 0; i < count; ++i) {
            image->palette[i].rgbRed = entries[i].peRed;
            image->palette[i].rgbGreen = entries[i].peGreen;
            image->palette[i].rgbBlue = entries[i].peBlue;
            image->palette[i].rgbReserved = 0;
        }
        free(entries);
    }
    return 0;
}

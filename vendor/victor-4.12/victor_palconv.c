// Reconstructed Victor palette-conversion module (Catenary Systems):
// image palettes to and from GDI palettes. No retail body: only the
// allocation member's dropped view code calls victowinpal, so /OPT:REF
// drops these functions (VC5's /O2 implies /Gy). Each body is reconstructed
// from the 1997 Victor build `repfiles98.dll` (addresses below). The DLLs
// keep the two together; `usetable` stands directly ahead of them in the
// 1995-97 builds (0x4152d4) and apart from them in dv95_124. It stands
// here with them; its worker (0x413fa4) is the TIFF member's. Ahead of
// `usetable` repfiles98 keeps the two-image row driver (0x414e80) and its
// palette helper (0x415258), behind the TIFF codecs; the driver stands
// here, the linked member next to it, so that `wtaverage` and `cover`,
// which call it, pull no member of their own (retail's member count).
#include "va.h"

#include <stdlib.h>
#include <string.h>

#include "victor.h"

typedef int (__stdcall* VictorValidator)(imgdes* image);

static int victorPaletteImageAsRgb(imgdes* image, imgdes* view, imgdes* rgb,
                                   imgdes* area);
// The table worker (victor_tiff.cpp, repfiles98 0x413fa4).
int table_mod_(unsigned char* redtab, unsigned char* grntab, unsigned char* blutab,
                      imgdes* srcimg, imgdes* desimg);

// repfiles98 0x414e80: runs the operation over the rows the three areas
// share. Palette images (not grey) are combined in RGB through a 24-bit
// copy of the destination, reduced back to 256 colours at the end.
int twoimagefcts_(imgdes* srcimg, imgdes* oprimg, imgdes* desimg,
                        VictorRowOperation twofct, int allowOneBitFctn)
{
    imgdes rgb;
    imgdes view;
    imgdes area;
    unsigned int height;
    unsigned int width;
    unsigned int otherHeight;
    unsigned int otherWidth;
    int status;
    VictorValidator validate = allowOneBitFctn == 1 ? checkrange1_ : checkrange_;
    unsigned short bits;
    int palette;
    unsigned int bytesPerPixel;
    unsigned int copy;
    unsigned int length;
    unsigned char* row;
    unsigned char* otherRow;
    unsigned char* firstPixels;
    unsigned char* secondPixels;
    imgdes* target;
    unsigned char* targetPixels;
    status = validate(srcimg);
    if (status)
        return status;
    status = validate(oprimg);
    if (status)
        return status;
    status = validate(desimg);
    if (status)
        return status;
    bits = srcimg->bmh->biBitCount;
    if (desimg->bmh->biBitCount != bits || oprimg->bmh->biBitCount != bits)
        return -26;
    set_rows_cols_(srcimg, oprimg, &height, &width);
    set_rows_cols_(srcimg, desimg, &otherHeight, &otherWidth);
    if (otherHeight < height)
        height = otherHeight;
    if (width > otherWidth)
        width = otherWidth;
    palette = srcimg->bmh->biBitCount == 8 && !(srcimg->imgtype & 1) ? 1 : 0;
    bytesPerPixel = srcimg->bmh->biBitCount >> 3;
    copy = width;
    if (bytesPerPixel)
        copy *= bytesPerPixel;
    else
        copy = (copy + 7) >> 3;
    length = copy;
    if (palette == 1)
        length = copy * 3;
    row = (unsigned char*)(malloc(length * 2));
    if (!row)
        return -14;
    otherRow = row + length;
    if (palette == 1) {
        status = victorPaletteImageAsRgb(desimg, &view, &rgb, &area);
        if (status) {
            free(row);
            return status;
        }
    }
    firstPixels = srcimg->ibuff + ((srcimg->bmh->biBitCount * srcimg->stx) >> 3)
        + srcimg->buffwidth * (srcimg->bmh->biHeight - srcimg->sty - 1);
    secondPixels = oprimg->ibuff + ((oprimg->bmh->biBitCount * oprimg->stx) >> 3)
        + oprimg->buffwidth * (oprimg->bmh->biHeight - oprimg->sty - 1);
    target = palette ? &area : desimg;
    targetPixels = target->ibuff + ((target->bmh->biBitCount * target->stx) >> 3)
        + target->buffwidth * (desimg->bmh->biHeight - desimg->sty - 1);
    while (height--) {
        if (!bytesPerPixel) {
            Align1bppBits_(row, firstPixels, srcimg->stx, width);
            Align1bppBits_(otherRow, secondPixels, oprimg->stx, width);
        } else {
            memcpy(row, firstPixels, copy);
            memcpy(otherRow, secondPixels, copy);
        }
        firstPixels -= srcimg->buffwidth;
        secondPixels -= oprimg->buffwidth;
        if (palette == 1) {
            ConvertPalToRGB_(row, width, srcimg->palette);
            ConvertPalToRGB_(otherRow, width, oprimg->palette);
        }
        twofct(row, otherRow, otherRow, length);
        if (!bytesPerPixel)
            Store1bppBits_(targetPixels, otherRow, desimg->stx, width);
        else
            memcpy(targetPixels, otherRow, length);
        targetPixels -= target->buffwidth;
    }
    if (palette == 1) {
        status = convertrgbtopalex(256, &rgb, &view, 2);
        freeimage(&rgb);
    }
    free(row);
    return status;
}

// repfiles98 0x415258: a 24-bit copy of a palette image (rgb), a view of
// it over the image's area (area) and a view of the image over its whole
// bitmap (view).
static int victorPaletteImageAsRgb(imgdes* image, imgdes* view, imgdes* rgb,
                                   imgdes* area)
{
    int status = allocDIB(rgb, image->bmh->biWidth, image->bmh->biHeight, 24);
    if (!status) {
        copyimgdes(rgb, area);
        setimagearea(area, image->stx, image->sty, image->endx, image->endy);
        copyimgdes(image, view);
        setimagearea(view, 0, 0, image->bmh->biWidth - 1, image->bmh->biHeight - 1);
        status = convertpaltorgb(view, rgb);
        if (status)
            freeimage(rgb);
    }
    return status;
}

// repfiles98 0x4152d4 (exported): maps the source area's samples through
// the three lookup tables into the destination.
int _export WINAPI usetable(unsigned char* redtab, unsigned char* grntab, unsigned char* blutab,
                       imgdes* srcimg, imgdes* desimg)
{
    return table_mod_(redtab, grntab, blutab, srcimg, desimg);
}

// repfiles98 0x4152f0: a GDI palette from the image's palette, after
// giving a palette-less image its grey scale.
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
int _export WINAPI wintovicpal(HPALETTE hPal, imgdes* desimg)
{
    int count;
    if (desimg->palette && desimg->bmh->biBitCount != victorTrueColor) {
        int capacity;
        PALETTEENTRY* entries;
        int i;
        GetObject(hPal, sizeof(count), &count);
        capacity = 1 << desimg->bmh->biBitCount;
        if (capacity < count)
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

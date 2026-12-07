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

static int __stdcall victorPaletteImageAsRgb(imgdes* image, imgdes* view, imgdes* rgb,
                                             imgdes* area);
// The table worker (victor_tiff.cpp, repfiles98 0x413fa4).
int __stdcall victorApplyTables(unsigned char* red, unsigned char* green, unsigned char* blue,
                                imgdes* source, imgdes* destination);

// repfiles98 0x414e80: runs the operation over the rows the three areas
// share. Palette images (not grey) are combined in RGB through a 24-bit
// copy of the destination, reduced back to 256 colours at the end.
int __stdcall victorCombineImages(imgdes* first, imgdes* second, imgdes* destination,
                                  VictorRowOperation operation, int allowMonochrome)
{
    imgdes rgb;
    imgdes view;
    imgdes area;
    unsigned int height;
    unsigned int width;
    unsigned int otherHeight;
    unsigned int otherWidth;
    int status;
    VictorValidator validate = allowMonochrome == 1 ? victorValidateBitmap : victorValidateImage;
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
    status = validate(first);
    if (status)
        return status;
    status = validate(second);
    if (status)
        return status;
    status = validate(destination);
    if (status)
        return status;
    bits = first->bmh->biBitCount;
    if (destination->bmh->biBitCount != bits || second->bmh->biBitCount != bits)
        return -26;
    victorMinimumDimensions(first, second, &height, &width);
    victorMinimumDimensions(first, destination, &otherHeight, &otherWidth);
    if (otherHeight < height)
        height = otherHeight;
    if (width > otherWidth)
        width = otherWidth;
    palette = first->bmh->biBitCount == 8 && !(first->imgtype & 1) ? 1 : 0;
    bytesPerPixel = first->bmh->biBitCount >> 3;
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
        status = victorPaletteImageAsRgb(destination, &view, &rgb, &area);
        if (status) {
            free(row);
            return status;
        }
    }
    firstPixels = first->ibuff + ((first->bmh->biBitCount * first->stx) >> 3)
        + first->buffwidth * (first->bmh->biHeight - first->sty - 1);
    secondPixels = second->ibuff + ((second->bmh->biBitCount * second->stx) >> 3)
        + second->buffwidth * (second->bmh->biHeight - second->sty - 1);
    target = palette ? &area : destination;
    targetPixels = target->ibuff + ((target->bmh->biBitCount * target->stx) >> 3)
        + target->buffwidth * (destination->bmh->biHeight - destination->sty - 1);
    while (height--) {
        if (!bytesPerPixel) {
            victorExtractBits(row, firstPixels, first->stx, width);
            victorExtractBits(otherRow, secondPixels, second->stx, width);
        } else {
            memcpy(row, firstPixels, copy);
            memcpy(otherRow, secondPixels, copy);
        }
        firstPixels -= first->buffwidth;
        secondPixels -= second->buffwidth;
        if (palette == 1) {
            victorExpandPalette(row, width, first->palette);
            victorExpandPalette(otherRow, width, second->palette);
        }
        operation(row, otherRow, otherRow, length);
        if (!bytesPerPixel)
            victorInsertBits(targetPixels, otherRow, destination->stx, width);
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
static int __stdcall victorPaletteImageAsRgb(imgdes* image, imgdes* view, imgdes* rgb,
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
int __stdcall usetable(unsigned char* red, unsigned char* green, unsigned char* blue,
                       imgdes* source, imgdes* destination)
{
    return victorApplyTables(red, green, blue, source, destination);
}

// repfiles98 0x4152f0: a GDI palette from the image's palette, after
// giving a palette-less image its grey scale.
int __stdcall victowinpal(imgdes* image, HPALETTE* palette)
{
    *palette = 0;
    if (!image->colors)
        victorInitializeGrayscalePalette(image);
    if (image->colors) {
        LOGPALETTE* entries = (LOGPALETTE*)(calloc(image->colors * sizeof(PALETTEENTRY) + 8, 1));
        int i;
        if (!entries)
            return -14;
        entries->palVersion = 0x300;
        entries->palNumEntries = (WORD)image->colors;
        for (i = 0; i < image->colors; ++i) {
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
        int capacity;
        PALETTEENTRY* entries;
        int i;
        GetObject(palette, sizeof(count), &count);
        capacity = 1 << image->bmh->biBitCount;
        if (capacity < count)
            count = capacity;
        entries = (PALETTEENTRY*)(calloc(count * sizeof(PALETTEENTRY), 1));
        if (!entries)
            return -14;
        image->colors = count;
        GetPaletteEntries(palette, 0, count, entries);
        for (i = 0; i < count; ++i) {
            image->palette[i].rgbRed = entries[i].peRed;
            image->palette[i].rgbGreen = entries[i].peGreen;
            image->palette[i].rgbBlue = entries[i].peBlue;
            image->palette[i].rgbReserved = 0;
        }
        free(entries);
    }
    return 0;
}

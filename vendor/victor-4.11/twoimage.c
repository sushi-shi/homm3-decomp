// Reconstructed Victor two-image module (Catenary Systems): the row driver
// of the operations that combine two images (addimage, wtaverage, cover and
// the rest), `twoimagefcts_` in the DOS library's TWOIMAGE.C. The 4.11 DLL
// keeps it and its palette helper as an object of their own (0x414b5c, the
// helper 0x414f40), between the LZW codecs and `usetable` in the DLL's
// alphabetical module order, and every two-image operation calls it there.
// No retail body: `wtaverage` and `cover`, whose members the cleanup table
// pulls, name it, so LINK loads this member and /OPT:REF drops its
// functions (VC5's /O2 implies /Gy). The bodies are reconstructed from the
// 1997 Victor build `repfiles98.dll` (addresses below).
#include "va.h"

#include <stdlib.h>
#include <string.h>

#include "victor.h"

typedef int (__stdcall* VictorValidator)(imgdes* image);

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

// repfiles98 0x414e80: runs the operation over the rows the three areas
// share. Palette images (not grey) are combined in RGB through a 24-bit
// copy of the destination, reduced back to 256 colours at the end.
OD_ADDRESS(0x00741270, 0x44a)
int twoimagefcts_(imgdes* srcimg, imgdes* oprimg, imgdes* desimg,
                  VictorRowOperation twofct, BOOL allowOneBitFctn)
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
    if ((status = validate(srcimg)) != 0)
        return status;
    if ((status = validate(oprimg)) != 0 || (status = validate(desimg)) != 0)
        return status;
    bits = srcimg->bmh->biBitCount;
    if (bits != desimg->bmh->biBitCount || bits != oprimg->bmh->biBitCount)
        return -26;
    set_rows_cols_(srcimg, oprimg, &height, &width);
    set_rows_cols_(srcimg, desimg, &otherHeight, &otherWidth);
    if (height > otherHeight)
        height = otherHeight;
    if (width > otherWidth)
        width = otherWidth;
    if (srcimg->bmh->biBitCount == 8) {
        palette = 1;
        if (srcimg->imgtype & 1)
            palette = 0;
    } else {
        palette = 0;
    }
    bytesPerPixel = srcimg->bmh->biBitCount >> 3;
    if (!bytesPerPixel)
        copy = (width + 7) >> 3;
    else
        copy = bytesPerPixel * width;
    length = copy;
    if (palette == 1)
        length = copy * 3;
    row = (unsigned char*)(malloc(length * 2));
    if (!row)
        return -14;
    otherRow = row + length;
    if (palette == 1)
        status = victorPaletteImageAsRgb(desimg, &view, &rgb, &area);
    if (!status) {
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
    }
    // The row allocation is also released if the palette conversion fails.
    free(row);
    return status;
}

// Reconstructed Victor two-image module (Catenary Systems): the row driver
// of the operations that combine two images (addimage, wtaverage, cover and
// the rest), `twoimagefcts_` in the DOS library's TWOIMAGE.C. The 4.11 DLL
// keeps it and its palette helper as an object of their own (0x414b5c, the
// helper 0x414f40), between the LZW codecs and `usetable` in the DLL's
// alphabetical module order, and every two-image operation calls it there.
// The cleanup table pulls in the members containing wtaverage and
// cover. Both reference this driver. Complete drops it with /OPT:REF,
// while SoD keeps it at 0x741270. The repfiles98.dll addresses below
// refer to the 1997 build.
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
    VictorValidator validate = allowOneBitFctn == TRUE ? checkrange1_ : checkrange_;
    unsigned short bits;
    BOOL palette;
    unsigned int bytesPerPixel;
    unsigned int copy;
    unsigned int length;
    unsigned int firstRow, secondRow, destinationRow;
    unsigned int offset;
    unsigned char* row;
    unsigned char* otherRow;
    unsigned char* firstPixels;
    unsigned char* secondPixels;
    imgdes* target;
    unsigned char* targetPixels;
    if ((status = validate(srcimg)) == 0 &&
        (status = validate(oprimg)) == 0 && (status = validate(desimg)) == 0) {
        bits = srcimg->bmh->biBitCount;
        if (bits != desimg->bmh->biBitCount || bits != oprimg->bmh->biBitCount)
            return victorUnsupportedBitDepth;
        set_rows_cols_(srcimg, oprimg, &height, &width);
        set_rows_cols_(srcimg, desimg, &otherHeight, &otherWidth);
        if (height > otherHeight)
            height = otherHeight;
        if (width > otherWidth)
            width = otherWidth;
        palette = isPaletteColorImage(srcimg);
        bytesPerPixel = srcimg->bmh->biBitCount >> 3;
        if (!bytesPerPixel)
            copy = (width + 7) >> 3;
        else
            copy = bytesPerPixel * width;
        length = copy;
        if (palette == TRUE)
            length = copy * 3;
        row = (unsigned char*)(malloc(length * 2));
        if (!row)
            return -14;
        otherRow = row + length;
        if (palette == TRUE) {
            status = victorPaletteImageAsRgb(desimg, &view, &rgb, &area);
            if (status)
                goto done;
        }

        // The destination row comes from the original image, even
        // when the operation writes to the temporary RGB area.
        firstRow = srcimg->bmh->biHeight - srcimg->sty - 1;
        secondRow = oprimg->bmh->biHeight - oprimg->sty - 1;
        destinationRow = desimg->bmh->biHeight - desimg->sty - 1;
        offset = (srcimg->bmh->biBitCount * srcimg->stx >> 3)
            + firstRow * srcimg->buffwidth;
        firstPixels = srcimg->ibuff + offset;
        offset = (oprimg->bmh->biBitCount * oprimg->stx >> 3)
            + secondRow * oprimg->buffwidth;
        secondPixels = oprimg->ibuff + offset;
        if (!palette)
            target = desimg;
        else
            target = &area;
        offset = (target->bmh->biBitCount * target->stx >> 3)
            + destinationRow * target->buffwidth;
        targetPixels = target->ibuff + offset;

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
            if (palette == TRUE) {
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
        if (palette == TRUE) {
            status = convertrgbtopalex(256, &rgb, &view, 2);
            freeimage(&rgb);
        }
    done:
        // The row allocation is also released if the palette conversion fails.
        free(row);
    }
    return status;
}

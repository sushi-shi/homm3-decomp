// Reconstructed Victor image-copy module (Catenary Systems).
// The print and resize code that calls it is discarded in Complete.
// SoD retains all four functions. The DOS copy.c names both helpers.
// The repfiles98.dll addresses below refer to the 1997 build.
#include "va.h"

#include <stdlib.h>
#include <string.h>

#include "victor.h"

static int copy_bits(imgdes* source, imgdes* destination);
static void copy_palette(imgdes* srcimg, imgdes* desimg);

// repfiles98 0x403d44: the image area, then the palette.
OD_ADDRESS(0x00742780, 0x8c)
int _export WINAPI copyimage(imgdes* srcimg, imgdes* desimg)
{
    int status = copy_bits(srcimg, desimg);
    if (status == 0)
        copy_palette(srcimg, desimg);
    return status;
}

// repfiles98 0x403fa0
OD_ADDRESS(0x00742810, 0x15)
int _export WINAPI copyimagebits(imgdes* srcimg, imgdes* desimg)
{
    return copy_bits(srcimg, desimg);
}

OD_ADDRESS(0x00742830, 0x76)
void _export WINAPI copyimagepalette(imgdes* srcimg, imgdes* desimg)
{
    copy_palette(srcimg, desimg);
}

// Both public copy operations share the palette copy and DDB update.
// VIC32 4.11 calls this routine at 0x403d32 and 0x403f8c.
static void copy_palette(imgdes* srcimg, imgdes* desimg)
{
    if (srcimg->palette && desimg->palette
        && srcimg->bmh->biBitCount <= victorIndexedColor
        && desimg->bmh->biBitCount <= victorIndexedColor) {
        int sourceType;
        int count = calc_DIBcolors_(desimg->bmh);
        if (srcimg->colors <= count)
            count = srcimg->colors;
        memcpy(desimg->palette, srcimg->palette, count * sizeof(RGBQUAD));
        desimg->colors = count;
        sourceType = srcimg->imgtype;
        desimg->imgtype &= ~IMGTYPE_GRAYSCALE;
        desimg->imgtype |= sourceType & IMGTYPE_GRAYSCALE;
        if (desimg->hBitmap)
            updatebitmapcolortable(desimg);
    }
}

// repfiles98 0x403de4: copies the common part of both image areas. The rows
// run bottom-up when the destination lies below the source in its buffer,
// so that an overlapping copy within one buffer reads each row before it is
// overwritten (and each row moves with memmove, a call in the archive);
// monochrome rows pass through a left-aligned scratch row.
OD_ADDRESS(0x007428b0, 0x1e9)
static int copy_bits(imgdes* source, imgdes* destination)
{
    unsigned int rows, columns;
    int sourceStep, destinationStep;
    unsigned char* scratch;
    int status;
    unsigned int firstSource, firstDestination;
    unsigned int sourceRow, destinationRow;
    unsigned short destinationDepth;
    unsigned char* from;
    unsigned char* to;
    if ((status = checkrange1_(source)) == 0 &&
        (status = checkrange1_(destination)) == 0) {
        destinationDepth = destination->bmh->biBitCount;
        if (source->bmh->biBitCount != destinationDepth)
            return victorUnsupportedBitDepth;
        set_rows_cols_(source, destination, &rows, &columns);
        firstSource = source->bmh->biHeight - source->sty - 1;
        firstDestination = destination->bmh->biHeight - destination->sty - 1;
        if (firstSource > firstDestination) {
            sourceRow = firstSource - rows + 1;
            destinationRow = firstDestination - rows + 1;
            sourceStep = source->buffwidth;
            destinationStep = destination->buffwidth;
        } else {
            sourceRow = firstSource;
            destinationRow = firstDestination;
            sourceStep = -(int)source->buffwidth;
            destinationStep = -(int)destination->buffwidth;
        }
        from = source->ibuff + source->buffwidth * sourceRow
            + source->bmh->biBitCount * (int)source->stx / 8;
        to = destination->ibuff + destination->buffwidth * destinationRow
            + destination->bmh->biBitCount * (int)destination->stx / 8;
        if (source->bmh->biBitCount >= victorIndexedColor) {
            int bytes = (source->bmh->biBitCount >> 3) * columns;
            while (rows--) {
                memmove(to, from, bytes);
                from += sourceStep;
                to += destinationStep;
            }
        } else {
            scratch = (unsigned char*)(calloc((columns >> 3) + 4, 1));
            if (!scratch)
                return -14;
            while (rows--) {
                Align1bppBits_(scratch, from, source->stx, columns);
                Store1bppBits_(to, scratch, destination->stx, columns);
                from += sourceStep;
                to += destinationStep;
            }
            free(scratch);
        }
    }
    return status;
}

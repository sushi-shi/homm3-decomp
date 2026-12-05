// Reconstructed Victor image-copy module (Catenary Systems). No retail body:
// only the print and resize modules' dropped code calls these functions, so
// /OPT:REF drops every function below (VC5's /O2 implies /Gy). The member
// is pulled by the print member's dropped code (docs/vc6/victor-library.md,
// "Period copies of the library"). Each body is reconstructed from the 1997
// Victor build `repfiles98.dll` (addresses below), where the module stands
// as one group (0x403d44..0x403fc0). Internal names are ours.
#include "va.h"

#include <stdlib.h>
#include <string.h>

#include "victor.h"

static int __stdcall victorCopyImageBits(imgdes* source, imgdes* destination);
static void __stdcall victorCopyImagePalette(imgdes* source, imgdes* destination);

// repfiles98 0x403d44: the image area, then the palette.
int __stdcall copyimage(imgdes* source, imgdes* destination)
{
    int status = victorCopyImageBits(source, destination);
    if (!status)
        victorCopyImagePalette(source, destination);
    return status;
}

// repfiles98 0x403d6c: copies as many palette entries as the destination's
// header describes, with the grey-scale flag, and uploads them to its DDB.
static void __stdcall victorCopyImagePalette(imgdes* source, imgdes* destination)
{
    if (source->palette && destination->palette
        && source->bmh->biBitCount <= victorIndexedColor
        && destination->bmh->biBitCount <= victorIndexedColor) {
        int colors = victorBitmapColors(destination->bmh);
        int count = source->colors;
        if (count >= colors)
            count = colors;
        memcpy(destination->palette, source->palette, count * sizeof(RGBQUAD));
        destination->colors = count;
        destination->imgtype &= ~victorImageGrayscale;
        destination->imgtype |= source->imgtype & victorImageGrayscale;
        if (destination->hBitmap)
            victorUploadPalette(destination);
    }
}

// repfiles98 0x403de4: copies the common part of both image areas. The rows
// run bottom-up when the destination lies below the source in its buffer,
// so that an overlapping copy within one buffer reads each row before it is
// overwritten; monochrome rows pass through a left-aligned scratch row.
static int __stdcall victorCopyImageBits(imgdes* source, imgdes* destination)
{
    unsigned int rows, columns;
    int sourceStep, destinationStep;
    unsigned char* scratch;
    int status = victorValidateBitmap(source);
    if (status)
        return status;
    status = victorValidateBitmap(destination);
    if (status)
        return status;
    if (destination->bmh->biBitCount != source->bmh->biBitCount)
        return victorUnsupportedBitDepth;
    victorMinimumDimensions(source, destination, &rows, &columns);
    unsigned int sourceRow = source->bmh->biHeight - source->sty - 1;
    unsigned int destinationRow = destination->bmh->biHeight - destination->sty - 1;
    if (destinationRow < sourceRow) {
        sourceRow = sourceRow - rows + 1;
        destinationRow = destinationRow - rows + 1;
        sourceStep = source->buffwidth;
        destinationStep = destination->buffwidth;
    } else {
        sourceStep = -static_cast<int>(source->buffwidth);
        destinationStep = -static_cast<int>(destination->buffwidth);
    }
    unsigned char* from = source->ibuff + source->buffwidth * sourceRow
        + source->bmh->biBitCount * static_cast<int>(source->stx) / 8;
    unsigned char* to = destination->ibuff + destination->buffwidth * destinationRow
        + destination->bmh->biBitCount * static_cast<int>(destination->stx) / 8;
    if (source->bmh->biBitCount >= victorIndexedColor) {
        int bytes = (source->bmh->biBitCount >> 3) * columns;
        while (rows--) {
            memcpy(to, from, bytes);
            from += sourceStep;
            to += destinationStep;
        }
    } else {
        scratch = static_cast<unsigned char*>(calloc((columns >> 3) + 4, 1));
        if (!scratch)
            return -14;
        while (rows--) {
            victorExtractBits(scratch, from, source->stx, columns);
            victorInsertBits(to, scratch, destination->stx, columns);
            from += sourceStep;
            to += destinationStep;
        }
        free(scratch);
    }
    return status;
}

// repfiles98 0x403fa0
int __stdcall copyimagebits(imgdes* source, imgdes* destination)
{
    return victorCopyImageBits(source, destination);
}

// repfiles98 0x403fb0
void __stdcall copyimagepalette(imgdes* source, imgdes* destination)
{
    victorCopyImagePalette(source, destination);
}

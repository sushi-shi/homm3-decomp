// Sample lookup tables for usetable and the library's level operations.
//
// Evidence: Complete and SoD omit this module.
#include "va.h"

#include "victor.h"

static int __stdcall victorApplyTablesToRows(const unsigned char* red,
                                             const unsigned char* green,
                                             const unsigned char* blue,
                                             imgdes* source, imgdes* destination);
static void victorApplyTablesToRow(unsigned int count, int bits,
                                   const unsigned char* red, const unsigned char* green,
                                   const unsigned char* blue,
                                   unsigned char* source, unsigned char* destination);

// Palette images use the same operation on a temporary RGB image.
int table_mod_(const unsigned char* redtab, const unsigned char* grntab,
               const unsigned char* blutab, imgdes* srcimg, imgdes* desimg)
{
    int palette = isPaletteColorImage(srcimg);
    if (!palette)
        return victorApplyTablesToRows(redtab, grntab, blutab, srcimg, desimg);
    return processPaletteColorImage((int (WINAPI *)())victorApplyTablesToRows,
                                    srcimg, desimg, "sss", redtab, grntab, blutab);
}

static int __stdcall victorApplyTablesToRows(const unsigned char* red,
                                             const unsigned char* green,
                                             const unsigned char* blue,
                                             imgdes* source, imgdes* destination)
{
    unsigned int rows;
    unsigned int columns;
    int status = checkrange_(source);
    unsigned short bits;
    int bytesPerPixel;
    unsigned char* from;
    unsigned char* to;
    if (status)
        return status;
    status = checkrange_(destination);
    if (status)
        return status;
    bits = source->bmh->biBitCount;
    bytesPerPixel = bits >> 3;
    if (destination->bmh->biBitCount != bits)
        return BAD_BPP;
    set_rows_cols_(source, destination, &rows, &columns);
    from = source->ibuff + source->stx * bytesPerPixel
        + source->buffwidth * (source->bmh->biHeight - source->sty - 1);
    to = destination->ibuff + destination->stx * bytesPerPixel
        + destination->buffwidth * (destination->bmh->biHeight - destination->sty - 1);
    while (rows--) {
        victorApplyTablesToRow(columns, source->bmh->biBitCount, red, green, blue, from, to);
        from -= source->buffwidth;
        to -= destination->buffwidth;
    }
    return status;
}

// A grayscale image uses only the red table. BGR pixels take three
// passes, one per channel.
static void victorApplyTablesToRow(unsigned int count, int bits,
                                   const unsigned char* red, const unsigned char* green,
                                   const unsigned char* blue,
                                   unsigned char* source, unsigned char* destination)
{
    unsigned int i;
    if (!count)
        return;
    if (bits != 24) {
        for (i = 0; i < count; ++i)
            destination[i] = red[source[i]];
        return;
    }
    for (i = 0; i < count; ++i)
        destination[i * 3] = blue[source[i * 3]];
    for (i = 0; i < count; ++i)
        destination[i * 3 + 1] = green[source[i * 3 + 1]];
    for (i = 0; i < count; ++i)
        destination[i * 3 + 2] = red[source[i * 3 + 2]];
}

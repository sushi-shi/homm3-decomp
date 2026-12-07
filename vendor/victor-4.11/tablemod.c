// Reconstructed Victor table module (Catenary Systems): `table_mod_`, the
// worker of `usetable` and of the DOS library's level operations (TABLEMOD.C,
// whose `Contents:` names it alone). The 4.11 DLL keeps it as an object of
// its own (0x413c94, between `subimage` and `threshold` in its alphabetical
// module order), called by `usetable`, `threshold` and the brightness and
// contrast operations. None of those is linked: nothing in the images names
// `usetable` (usertab.c) or the others, so LINK never loads this member and
// it leaves no trace in retail. The bodies are reconstructed from the 1997
// Victor build `repfiles98.dll` (addresses below).
#include "va.h"

#include "victor.h"

static int __stdcall victorApplyTablesToRows(unsigned char* red, unsigned char* green,
                                             unsigned char* blue, imgdes* source,
                                             imgdes* destination);
static void victorApplyTablesToRow(unsigned int count, int bits, unsigned char* red,
                                   unsigned char* green, unsigned char* blue,
                                   unsigned char* source, unsigned char* destination);

// repfiles98 0x413fa4: maps each sample of the source area through a
// lookup table (red, green and blue in RGB images, red otherwise) into the
// destination; palette images go through RGB (processPaletteColorImage).
// `usetable` (usertab.c) calls it.
int table_mod_(unsigned char* redtab, unsigned char* grntab, unsigned char* blutab,
                      imgdes* srcimg, imgdes* desimg)
{
    int palette = srcimg->bmh->biBitCount == 8 && !(srcimg->imgtype & 1) ? 1 : 0;
    if (!palette)
        return victorApplyTablesToRows(redtab, grntab, blutab, srcimg, desimg);
    return processPaletteColorImage((int (WINAPI *)())victorApplyTablesToRows,
                                    srcimg, desimg, "sss", redtab, grntab, blutab);
}

// repfiles98 0x414004: the rows the two areas share, one at a time.
static int __stdcall victorApplyTablesToRows(unsigned char* red, unsigned char* green,
                                             unsigned char* blue, imgdes* source,
                                             imgdes* destination)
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
        return -26;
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

// repfiles98 0x414104 (assembly): one row: each byte through the red
// table, or in RGB pixels blue, green and red each through its own.
static void victorApplyTablesToRow(unsigned int count, int bits, unsigned char* red,
                                   unsigned char* green, unsigned char* blue,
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

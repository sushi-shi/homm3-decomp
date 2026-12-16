// Reconstructed Victor palette-conversion module (Catenary Systems). No
// retail body: only dropped code calls these functions, so /OPT:REF drops
// every function below (VC5's /O2 implies /Gy). The member is pulled by the
// allocation member's dropped view functions (docs/vc6/victor-library.md,
// "Period copies of the library"). Each body is reconstructed from the
// 1997 Victor build `repfiles98.dll` (addresses below), where the module
// stands as one group (0x407d98..0x408196). Internal names are ours.
#include "va.h"

#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

#include "victor.h"

// repfiles98 0x407d98
OD_ADDRESS(0x00740ac0, 0xa6)
int _export WINAPI convertrgbtopal(int palcolors, imgdes* srcimg, imgdes* desimg)
{
    return convertrgbtopalex(palcolors, srcimg, desimg, 0);
}

// repfiles98 0x407db0: a 24-bit image to an 8-bit one with an optimized
// palette of the given size, matched in one of four modes.
OD_ADDRESS(0x00740b70, 0xbc)
int _export WINAPI convertrgbtopalex(int palcolors, imgdes* srcimg, imgdes* desimg, int mode)
{
    int status;
    if ((status = checkrange_(srcimg)) != 0
        || (status = checkrange_(desimg)) != 0)
        return status;
    if (srcimg->bmh->biBitCount != victorTrueColor
        || desimg->bmh->biBitCount != victorIndexedColor)
        return victorUnsupportedBitDepth;
    if (!desimg->palette)
        return -1;
    if (palcolors < 2 || palcolors > 256 || mode < 0 || mode > 3)
        return -5;
    status = SelectPalette_(srcimg, desimg, palcolors);
    if (!status)
        status = matchcolorimageex(srcimg, desimg, mode);
    desimg->imgtype &= ~IMGTYPE_GRAYSCALE;
    if (desimg->hBitmap)
        updatebitmapcolortable(desimg);
    return status;
}

// Dead in retail (never called, SoD 3.1 /Od 0x740c30, unconfirmed):
// Convert one row at a time from palette indices to 24-bit pixels.
OD_ADDRESS(0x00740c30, 0x1a5)
int _export WINAPI convertpaltorgb(imgdes* srcimg, imgdes* desimg)
{
    int status;
    unsigned char* indices;
    unsigned char* rgb;
    unsigned char* from;
    unsigned char* to;
    unsigned int rows, columns;
    int rowBytes;
    if ((status = checkrange_(srcimg)) != 0
        || (status = checkrange_(desimg)) != 0)
        return status;
    if (srcimg->bmh->biBitCount != victorIndexedColor
        || desimg->bmh->biBitCount != victorTrueColor)
        return victorUnsupportedBitDepth;
    if (!srcimg->palette)
        return -1;
    set_rows_cols_(srcimg, desimg, &rows, &columns);
    rowBytes = columns * 3;
    indices = (unsigned char*)(malloc(columns * 4));
    if (!indices)
        return -14;
    rgb = indices + columns;
    from = srcimg->ibuff + srcimg->stx
        + srcimg->buffwidth * (srcimg->bmh->biHeight - srcimg->sty - 1);
    to = desimg->ibuff + desimg->stx * 3
        + desimg->buffwidth * (desimg->bmh->biHeight - desimg->sty - 1);
    while (rows--) {
        unsigned char* pixel;
        unsigned int i;
        memcpy(indices, from, columns);
        from -= srcimg->buffwidth;
        pixel = rgb;
        for (i = 0; i < columns; ++i) {
            const RGBQUAD* color = &srcimg->palette[indices[i]];
            *pixel++ = color->rgbBlue;
            *pixel++ = color->rgbGreen;
            *pixel++ = color->rgbRed;
        }
        memcpy(to, rgb, rowBytes);
        to -= desimg->buffwidth;
    }
    free(indices);
    return status;
}

// Dead in retail (never called, SoD 3.1 /Od 0x740de0, unconfirmed):
// Work in RGB on the selected area, then quantize the whole result.
//
// The callback takes the extra arguments first. The archive tests 's'
// at 0x740ebc and 0x740f08. The table operation passes "sss" for its
// three byte tables. The precise pointer type is inferred.
OD_ADDRESS(0x00740de0, 0x26c)
int _cdecl processPaletteColorImage(int (WINAPI *ipfct)(), imgdes* srcimg,
                                    imgdes* desimg, char* szTypes, ...)
{
    imgdes whole;
    imgdes rgb;
    imgdes target;
    imgdes rgbArea;
    va_list marker;
    int count = lstrlen(szTypes);
    int status;
    copyimgdes(srcimg, &whole);
    setimagearea(&whole, 0, 0, srcimg->bmh->biWidth - 1, srcimg->bmh->biHeight - 1);
    status = allocDIB(&rgb, srcimg->bmh->biWidth, srcimg->bmh->biHeight, victorTrueColor);
    if (status == 0) {
        copyimgdes(&rgb, &rgbArea);
        setimagearea(&rgbArea, srcimg->stx, srcimg->sty, srcimg->endx, srcimg->endy);
        status = convertpaltorgb(&whole, &rgb);
        if (!status) {
            va_start(marker, szTypes);
            if (count == 0) {
                status = (*ipfct)(&rgbArea, &rgbArea);
            } else if (count == 1) {
                if (szTypes[0] == 's')
                    status = (*ipfct)(va_arg(marker, unsigned char*), &rgbArea, &rgbArea);
                else
                    status = (*ipfct)(va_arg(marker, int), &rgbArea, &rgbArea);
            } else if (count == 2) {
                int first = va_arg(marker, int);
                int second = va_arg(marker, int);
                status = (*ipfct)(first, second, &rgbArea, &rgbArea);
            } else if (szTypes[0] == 's') {
                unsigned char* first = va_arg(marker, unsigned char*);
                unsigned char* second = va_arg(marker, unsigned char*);
                unsigned char* third = va_arg(marker, unsigned char*);
                status = (*ipfct)(first, second, third, &rgbArea, &rgbArea);
            } else {
                int first = va_arg(marker, int);
                int second = va_arg(marker, int);
                int third = va_arg(marker, int);
                status = (*ipfct)(first, second, third, &rgbArea, &rgbArea);
            }
            va_end(marker);
            if (!status) {
                copyimgdes(desimg, &target);
                setimagearea(&target, 0, 0, desimg->bmh->biWidth - 1,
                             desimg->bmh->biHeight - 1);
                status = convertrgbtopalex(256, &rgb, &target, 2);
                desimg->colors = target.colors;
            }
        }
        freeimage(&rgb);
    }
    return status;
}

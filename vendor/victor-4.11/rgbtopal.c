// Victor conversion between RGB and indexed images.

#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

#include "victor.h"

int _export WINAPI convertrgbtopal(int palcolors, imgdes* srcimg, imgdes* desimg)
{
    return convertrgbtopalex(palcolors, srcimg, desimg, 0);
}

int _export WINAPI convertrgbtopalex(int palcolors, imgdes* srcimg, imgdes* desimg, int mode)
{
    int status;
    if ((status = checkrange_(srcimg)) != 0
        || (status = checkrange_(desimg)) != 0)
        return status;
    if (srcimg->bmh->biBitCount != victorTrueColor
        || desimg->bmh->biBitCount != victorIndexedColor)
        return BAD_BPP;
    if (!desimg->palette)
        return BAD_RANGE;
    if (palcolors < 2 || palcolors > 256 || mode < 0 || mode > 3)
        return BAD_FAC;
    status = SelectPalette_(srcimg, desimg, palcolors);
    if (!status)
        status = matchcolorimageex(srcimg, desimg, mode);
    desimg->imgtype &= ~IMGTYPE_GRAYSCALE;
    if (desimg->hBitmap)
        updatebitmapcolortable(desimg);
    return status;
}

// Never called.
// Convert one row at a time from palette indices to 24-bit pixels.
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
        return BAD_BPP;
    if (!srcimg->palette)
        return BAD_RANGE;
    set_rows_cols_(srcimg, desimg, &rows, &columns);
    rowBytes = columns * 3;
    indices = (unsigned char*)(malloc(columns * 4));
    if (!indices)
        return BAD_MEM;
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

// Never called.
// Work in RGB on the selected area, then quantize the whole result. The
// callback takes the extra arguments first. Each WINAPI callback has a fixed
// signature and pops its own arguments. The table operation passes "sss"
// for its three byte tables.
int _cdecl processPaletteColorImage(int (WINAPI *ipfct)(), imgdes* srcimg,
                                    imgdes* desimg, char* szTypes, ...)
{
    typedef int (WINAPI *ImageOp)(imgdes*, imgdes*);
    typedef int (WINAPI *BufferOp)(unsigned char*, imgdes*, imgdes*);
    typedef int (WINAPI *OneIntOp)(int, imgdes*, imgdes*);
    typedef int (WINAPI *TwoIntOp)(int, int, imgdes*, imgdes*);
    typedef int (WINAPI *ThreeIntOp)(int, int, int, imgdes*, imgdes*);
    typedef int (WINAPI *RgbTablesOp)(const unsigned char*, const unsigned char*,
                                      const unsigned char*, imgdes*, imgdes*);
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
                status = ((ImageOp)ipfct)(&rgbArea, &rgbArea);
            } else if (count == 1) {
                if (szTypes[0] == 's')
                    status = ((BufferOp)ipfct)(va_arg(marker, unsigned char*), &rgbArea, &rgbArea);
                else
                    status = ((OneIntOp)ipfct)(va_arg(marker, int), &rgbArea, &rgbArea);
            } else if (count == 2) {
                int first = va_arg(marker, int);
                int second = va_arg(marker, int);
                status = ((TwoIntOp)ipfct)(first, second, &rgbArea, &rgbArea);
            } else if (szTypes[0] == 's') {
                const unsigned char* first = va_arg(marker, const unsigned char*);
                const unsigned char* second = va_arg(marker, const unsigned char*);
                const unsigned char* third = va_arg(marker, const unsigned char*);
                status = ((RgbTablesOp)ipfct)(first, second, third, &rgbArea, &rgbArea);
            } else {
                int first = va_arg(marker, int);
                int second = va_arg(marker, int);
                int third = va_arg(marker, int);
                status = ((ThreeIntOp)ipfct)(first, second, third, &rgbArea, &rgbArea);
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

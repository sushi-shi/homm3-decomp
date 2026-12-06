#include <stdlib.h>
#include <string.h>

#include "victor.h"

int __stdcall convertrgbtopal(int colors, imgdes* source, imgdes* destination)
{
    return convertrgbtopalex(colors, source, destination, 0);
}

int __stdcall convertrgbtopalex(int colors, imgdes* source, imgdes* destination, int mode)
{
    int status = victorValidateImage(source);
    if (status)
        return status;
    status = victorValidateImage(destination);
    if (status)
        return status;
    if (source->bmh->biBitCount != victorTrueColor
        || destination->bmh->biBitCount != victorIndexedColor)
        return victorUnsupportedBitDepth;
    if (!destination->palette)
        return -1;
    if (colors < 2 || colors > 256 || mode < 0 || mode > 3)
        return -5;
    status = victorBuildOptimizedPalette(source, destination, colors);
    if (!status)
        status = matchcolorimageex(source, destination, mode);
    destination->imgtype &= ~victorImageGrayscale;
    if (destination->hBitmap)
        victorUploadPalette(destination);
    return status;
}

// An 8-bit image to a 24-bit one through its palette, a row at a time.
int __stdcall convertpaltorgb(imgdes* source, imgdes* destination)
{
    unsigned int rows, columns;
    int status = victorValidateImage(source);
    if (status)
        return status;
    status = victorValidateImage(destination);
    if (status)
        return status;
    if (source->bmh->biBitCount != victorIndexedColor
        || destination->bmh->biBitCount != victorTrueColor)
        return victorUnsupportedBitDepth;
    if (!source->palette)
        return -1;
    victorMinimumDimensions(source, destination, &rows, &columns);
    int rowBytes = columns * 3;
    unsigned char* indices = static_cast<unsigned char*>(malloc(columns * 4));
    if (!indices)
        return -14;
    unsigned char* rgb = indices + columns;
    unsigned char* from = source->ibuff + source->stx
        + source->buffwidth * (source->bmh->biHeight - source->sty - 1);
    unsigned char* to = destination->ibuff + destination->stx * 3
        + destination->buffwidth * (destination->bmh->biHeight - destination->sty - 1);
    while (rows--) {
        memcpy(indices, from, columns);
        from -= source->buffwidth;
        unsigned char* pixel = rgb;
        for (unsigned int i = 0; i < columns; ++i) {
            const RGBQUAD* color = &source->palette[indices[i]];
            *pixel++ = color->rgbBlue;
            *pixel++ = color->rgbGreen;
            *pixel++ = color->rgbRed;
        }
        memcpy(to, rgb, rowBytes);
        to -= destination->buffwidth;
    }
    free(indices);
    return status;
}

// Runs a 24-bit operation on a palette image. The whole source is
// converted to RGB, the operation (called with as many of the extra
// arguments as `arguments` has characters, then the RGB image area twice)
// runs on the source area, and the result is reduced back to a 256-colour
// palette in the destination. The DLL tests the first character for 's'
// before the one- and three-argument calls and passes the same arguments
// either way.
int __cdecl victorFilterPaletteImage(VictorImageOperation operation, imgdes* source,
                                     imgdes* destination, const char* arguments,
                                     int first, int second, int third)
{
    imgdes whole;
    imgdes rgb;
    imgdes rgbArea;
    imgdes target;
    int count = lstrlen(arguments);
    copyimgdes(source, &whole);
    setimagearea(&whole, 0, 0, source->bmh->biWidth - 1, source->bmh->biHeight - 1);
    int status = allocDIB(&rgb, source->bmh->biWidth, source->bmh->biHeight, victorTrueColor);
    if (status)
        return status;
    copyimgdes(&rgb, &rgbArea);
    setimagearea(&rgbArea, source->stx, source->sty, source->endx, source->endy);
    status = convertpaltorgb(&whole, &rgb);
    if (!status) {
        if (count == 0)
            status = reinterpret_cast<int (__stdcall*)(imgdes*, imgdes*)>(operation)(
                &rgbArea, &rgbArea);
        else if (count == 1)
            status = reinterpret_cast<int (__stdcall*)(int, imgdes*, imgdes*)>(operation)(
                first, &rgbArea, &rgbArea);
        else if (count == 2)
            status = reinterpret_cast<int (__stdcall*)(int, int, imgdes*, imgdes*)>(operation)(
                first, second, &rgbArea, &rgbArea);
        else
            status = reinterpret_cast<int (__stdcall*)(int, int, int, imgdes*, imgdes*)>(
                operation)(first, second, third, &rgbArea, &rgbArea);
        if (!status) {
            copyimgdes(destination, &target);
            setimagearea(&target, 0, 0, destination->bmh->biWidth - 1,
                         destination->bmh->biHeight - 1);
            status = convertrgbtopalex(256, &rgb, &target, 2);
            destination->colors = target.colors;
        }
    }
    freeimage(&rgb);
    return status;
}

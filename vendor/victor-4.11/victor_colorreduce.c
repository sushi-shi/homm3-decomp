// Reconstructed Victor colour-reduction module (Catenary Systems): ordered
// dither (`colordither`) and error diffusion (`colorscatter`) to the
// 16-colour VGA palette or a 6x6x6 colour cube. No retail body: only
// dropped code calls these functions, so /OPT:REF drops every function
// below (VC5's /O2 implies /Gy). The allocation member's dropped view code
// names both entry points (docs/vc6/victor-library.md, "Period copies of
// the library"). Each body is reconstructed from the 1997 Victor build
// `repfiles98.dll` (addresses below), where the module stands as one group
// (0x401a94..0x402248). The row kernels are hand assembly there and are
// written as C with the same operations. The tables they read are the
// palette member's. Internal names are ours.
#include "va.h"

#include <stdlib.h>
#include <string.h>

#include "victor.h"

typedef void (*VictorDitherRow)(unsigned char* destination,
                                const unsigned char* source, int count,
                                int y, const unsigned char* matrix);
typedef int (__stdcall* VictorSetPalette)(imgdes* image);

static void victorDitherCubeRow(unsigned char* destination,
                                const unsigned char* source, int count,
                                int y, const unsigned char* matrix);
static void victorDitherVgaRow(unsigned char* destination,
                               const unsigned char* source, int count,
                               int y, const unsigned char* matrix);
static void victorScatterRow(unsigned char* destination, unsigned char* errors,
                             int count, int y, int mode);

// repfiles98 0x401a94: ordered dither of an 8- or 24-bit image to an 8-bit
// one, with the VGA colours (mode 0) or the colour cube.
int _export WINAPI colordither(imgdes* srcimg, imgdes* desimg, int colorMode)
{
    unsigned char matrix[64];
    VictorDitherRow ditherRow;
    VictorSetPalette setPalette;
    unsigned int rows, columns, y;
    int scale, i;
    int status;
    int bytesPerPixel;
    unsigned char* from;
    unsigned char* to;
    int rowBytes;
    unsigned char* indices;
    unsigned char* rgb;
    if (colorMode == 0) {
        scale = 5;
        ditherRow = victorDitherVgaRow;
        setPalette = defaultpalette;
    } else {
        scale = 1;
        ditherRow = victorDitherCubeRow;
        setPalette = rainbowpalette;
    }
    for (i = 0; i < 64; ++i)
        matrix[i] = (unsigned char)(g_victorOrderedDither[i] * scale);
    status = checkrange_(srcimg);
    if (status)
        return status;
    status = checkrange_(desimg);
    if (status)
        return status;
    if ((srcimg->bmh->biBitCount != victorIndexedColor
         && srcimg->bmh->biBitCount != victorTrueColor)
        || desimg->bmh->biBitCount != victorIndexedColor)
        return victorUnsupportedBitDepth;
    if (!desimg->palette)
        return -1;
    bytesPerPixel = srcimg->bmh->biBitCount >> 3;
    from = srcimg->ibuff + srcimg->stx * bytesPerPixel
        + srcimg->buffwidth * (srcimg->bmh->biHeight - srcimg->sty - 1);
    to = desimg->ibuff + desimg->stx * bytesPerPixel
        + desimg->buffwidth * (desimg->bmh->biHeight - desimg->sty - 1);
    set_rows_cols_(srcimg, desimg, &rows, &columns);
    rowBytes = bytesPerPixel * columns;
    indices = (unsigned char*)(calloc(columns * 4 + 4, 1));
    if (!indices)
        return -14;
    rgb = indices + ((columns + 3) & ~3);
    for (y = 0; y < rows; ++y) {
        memcpy(rgb, from, rowBytes);
        from -= srcimg->buffwidth;
        if (bytesPerPixel == 1)
            ConvertPalToRGB_(rgb, columns, srcimg->palette);
        ditherRow(indices, rgb, columns, y, matrix);
        memcpy(to, indices, columns);
        to -= desimg->buffwidth;
    }
    free(indices);
    setPalette(desimg);
    desimg->imgtype &= ~IMGTYPE_GRAYSCALE;
    if (desimg->hBitmap)
        updatebitmapcolortable(desimg);
    return status;
}

// repfiles98 0x401d0c (assembly): palette indices to BGR triples in place.
// The indices move to the end of the 3-byte-per-pixel row first.
void ConvertPalToRGB_(unsigned char* buff, int pels2conv, const RGBQUAD* palette)
{
    unsigned char* indices = buff + pels2conv * 2;
    memcpy(indices, buff, pels2conv);
    while (--pels2conv >= 0) {
        const RGBQUAD* color = &palette[*indices++];
        *buff++ = color->rgbBlue;
        *buff++ = color->rgbGreen;
        *buff++ = color->rgbRed;
    }
}

// repfiles98 0x401d64 (assembly): ordered dither of a BGR row to the 6x6x6
// cube; each component is 51 times a level plus a remainder that the
// threshold rounds up or down.
static void victorDitherCubeRow(unsigned char* destination,
                                const unsigned char* source, int count,
                                int y, const unsigned char* matrix)
{
    const unsigned char* thresholds = matrix + (y & 7) * 8;
    while (--count >= 0) {
        unsigned char threshold = thresholds[count & 7];
        unsigned char value = *source++;
        unsigned char index = g_victorDivide51[value] + (threshold < g_victorModulo51[value]);
        unsigned char level;
        value = *source++;
        level = g_victorDivide51[value] + (threshold < g_victorModulo51[value]);
        index += level * 6;
        value = *source++;
        level = g_victorDivide51[value] + (threshold < g_victorModulo51[value]);
        index += level * 36;
        *destination++ = g_victorColorCubeIndices[index];
    }
}

// repfiles98 0x401df8 (assembly): ordered dither of a BGR row to the eight
// pure VGA colours.
static void victorDitherVgaRow(unsigned char* destination,
                               const unsigned char* source, int count,
                               int y, const unsigned char* matrix)
{
    const unsigned char* thresholds = matrix + (y & 7) * 8;
    while (--count >= 0) {
        unsigned char threshold = thresholds[count & 7];
        unsigned char bits = 0;
        if (source[0] > threshold)
            bits |= 1;
        if (source[1] > threshold)
            bits |= 2;
        if (source[2] > threshold)
            bits |= 4;
        *destination++ = g_victorRgbToVgaIndex[bits];
        source += 3;
    }
}

// repfiles98 0x401e54: Floyd-Steinberg error diffusion of an 8- or 24-bit
// image to an 8-bit one; the output runs one row behind the input.
int _export WINAPI colorscatter(imgdes* srcimg, imgdes* desimg, int colorMode)
{
    unsigned int rows, columns, y;
    int status = checkrange_(srcimg);
    int bytesPerPixel;
    unsigned char* from;
    unsigned char* lastRow;
    unsigned char* to;
    int rowBytes;
    unsigned char* indices;
    unsigned char* errors;
    if (status)
        return status;
    status = checkrange_(desimg);
    if (status)
        return status;
    if ((srcimg->bmh->biBitCount != victorIndexedColor
         && srcimg->bmh->biBitCount != victorTrueColor)
        || desimg->bmh->biBitCount != victorIndexedColor)
        return victorUnsupportedBitDepth;
    bytesPerPixel = srcimg->bmh->biBitCount >> 3;
    from = srcimg->ibuff + srcimg->stx * bytesPerPixel
        + srcimg->buffwidth * (srcimg->bmh->biHeight - srcimg->sty - 1);
    lastRow = srcimg->ibuff + srcimg->buffwidth;
    to = desimg->ibuff + desimg->stx * bytesPerPixel
        + desimg->buffwidth * (desimg->bmh->biHeight - desimg->sty - 1);
    set_rows_cols_(srcimg, desimg, &rows, &columns);
    rowBytes = bytesPerPixel * columns;
    ++rows;
    indices = (unsigned char*)(malloc((columns * 3 + 8) * 2 + columns));
    if (!indices)
        return -14;
    errors = indices + ((columns + 6) & ~3);
    for (y = 0; y < rows; ++y) {
        memcpy(errors, from, rowBytes);
        if (bytesPerPixel == 1)
            ConvertPalToRGB_(errors, columns, srcimg->palette);
        if (lastRow <= from)
            from -= srcimg->buffwidth;
        victorScatterRow(indices, errors - 3, columns, y, colorMode);
        if (y >= 1) {
            memcpy(to, indices, columns);
            to -= desimg->buffwidth;
        }
    }
    free(indices);
    if (colorMode)
        rainbowpalette(desimg);
    else
        defaultpalette(desimg);
    desimg->imgtype &= ~IMGTYPE_GRAYSCALE;
    if (desimg->hBitmap)
        updatebitmapcolortable(desimg);
    return status;
}

// repfiles98 0x402090 (assembly): quantizes the previous row (kept behind
// the new one) component by component, spreads 7/16, 3/16, 5/16 and 1/16
// of each error to the neighbours, then keeps the new row for the next
// call.
static void victorScatterRow(unsigned char* destination, unsigned char* errors,
                             int count, int y, int mode)
{
    int components = count * 3;
    int stride = count * 3 + 6;
    if ((unsigned short)y >= 1) {
        unsigned char* pixel = errors + stride + 3;
        unsigned char index = 0, weight = 1;
        while (--components >= 0) {
            short error;
            unsigned char level;
            unsigned char* below;
            short value;
            if ((unsigned short)mode) {
                level = g_victorDivide51[*pixel];
                error = (signed char)g_victorModulo51[*pixel];
                if ((unsigned short)error >= 25) {
                    error -= 51;
                    ++level;
                }
                index += level * weight;
                weight *= 6;
                if (weight > 36) {
                    *destination++ = g_victorColorCubeIndices[index];
                    index = 0;
                    weight = 1;
                }
            } else {
                level = 0;
                error = (signed char)(*pixel);
                if (error < 0) {
                    ++error;
                    level = 1;
                }
                index += level * weight;
                weight <<= 1;
                if (weight > 4) {
                    *destination++ = g_victorRgbToVgaIndex[index];
                    index = 0;
                    weight = 1;
                }
            }
            below = pixel - stride;
            value = (short)((error >> 4) + below[3]);
            below[3] = (unsigned char)(value < 0 ? 0 : value > 255 ? 255 : value);
            value = (short)((error * 3 >> 4) + below[-3]);
            below[-3] = (unsigned char)(value < 0 ? 0 : value > 255 ? 255 : value);
            value = (short)((error * 5 >> 4) + below[0]);
            below[0] = (unsigned char)(value < 0 ? 0 : value > 255 ? 255 : value);
            value = (short)((error * 7 >> 4) + pixel[3]);
            pixel[3] = (unsigned char)(value < 0 ? 0 : value > 255 ? 255 : value);
            ++pixel;
        }
    }
    memcpy(errors + stride, errors, stride);
}

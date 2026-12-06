#include <stdlib.h>
#include <string.h>

#include "victor.h"

// Open failure leaves output alone; successful open clears it even when
// the header signature is rejected. The short-read result is
// deliberately ignored and an opened file is always closed. Planar
// four-bit images are normalized.
int __stdcall pcxinfo(const char* filename, PcxData* data)
{
    int status = 0;
    OFSTRUCT fileInfo;
    VictorPcxHeader header;
    HFILE file = OpenFile(filename, &fileInfo, OF_SHARE_DENY_WRITE);
    if (file < 0)
        return -4;
    memset(data, 0, sizeof(*data));
    _lread(file, &header, sizeof(header));
    if (header.m_manufacturer == victorPcxManufacturer
        && header.m_encoding == victorPcxRleEncoding) {
        data->PCXvers = header.m_version;
        data->width = header.m_maxX - header.m_minX + 1;
        data->length = header.m_maxY - header.m_minY + 1;
        data->Nplanes = header.m_planes;
        data->BytesPerLine = header.m_bytesPerLine;
        data->PalInt = header.m_paletteType;
        data->BPPixel = header.m_bitsPerPixel;
        data->vbitcount = data->BPPixel * data->Nplanes;
        if ((header.m_bitsPerPixel == victorMonochrome
             && header.m_planes == victorPcxEgaPlanes)
            || header.m_bitsPerPixel == victorFourBitColor)
            data->vbitcount = victorIndexedColor;
    } else {
        status = -16;
    }
    _lclose(file);
    return status;
}

// Version 2/5 palettes are accepted except planar RGB. A missing extended
// palette marker falls back to the 16 header entries. An extended palette
// jumps straight to the conversion; a missing marker sets the header colour
// count itself.
int __stdcall victorReadPcxPalette(const char* filename, RGBQUAD* palette)
{
    PcxData data;
    OFSTRUCT fileInfo;
    int colors = 0;
    int status = pcxinfo(filename, &data);
    if (status)
        return status;
    if ((data.PCXvers == victorPcxVersionThree
         || data.PCXvers == victorPcxVersionWithPalette)
        && (data.BPPixel != victorIndexedColor || data.Nplanes != victorPcxRgbPlanes)) {
        colors = 1 << (data.BPPixel * data.Nplanes);
        unsigned char* buffer = static_cast<unsigned char*>(calloc(770, 1));
        if (!buffer)
            return -14;
        HFILE file = OpenFile(filename, &fileInfo, OF_SHARE_DENY_WRITE);
        if (file > 0) {
            if (colors == victorPcxExtendedColors) {
                _llseek(file, -769, 2);
                _lread(file, buffer, 769);
                if (*buffer == victorPcxExtendedPaletteMarker)
                    goto copy;
                colors = victorPcxHeaderColors;
            } else if (colors > victorPcxHeaderColors) {
                colors = victorPcxHeaderColors;
            }
            _llseek(file, 16, 0);
            _lread(file, buffer + 1, colors * 3);
        copy:
            unsigned char* source = buffer + 1;
            memset(palette, 0, colors * sizeof(RGBQUAD));
            for (int index = 0; index < colors; ++index) {
                palette->rgbRed = source[0];
                palette->rgbGreen = source[1];
                palette->rgbBlue = source[2];
                ++palette;
                source += 3;
            }
            _lclose(file);
        }
        free(buffer);
    }
    return colors;
}

enum { victorPcxWriteBufferSize = 0x10004, victorPcxExtendedPaletteBytes = 0x301,
       victorPcxMaxPacket = 63 };

static int __stdcall victorPutPcxPacket(unsigned char value, unsigned char count,
                                        unsigned char* destination)
{
    int written = 0;
    if (count) {
        written = 1;
        if (count <= 1 && value < 0xc0) {
            destination[0] = value;
        } else {
            destination[0] = static_cast<unsigned char>(count | 0xc0);
            destination[1] = value;
            ++written;
        }
    }
    return written;
}

static int __stdcall victorEncodePcxRow(unsigned char* destination,
                                        const unsigned char* source, int count)
{
    unsigned char* out = destination;
    unsigned char value = *source++;
    unsigned short run = 1;
    --count;
    while (--count >= 0) {
        unsigned char next = *source++;
        if (next == value) {
            if (++run >= victorPcxMaxPacket) {
                out += victorPutPcxPacket(value, static_cast<unsigned char>(run), out);
                run = 0;
            }
        } else {
            out += victorPutPcxPacket(value, static_cast<unsigned char>(run), out);
            value = next;
            run = 1;
        }
    }
    out += victorPutPcxPacket(value, static_cast<unsigned char>(run), out);
    return out - destination;
}

static void __stdcall victorPackPcxPalette(const RGBQUAD* palette,
                                           unsigned char* triplets, int colors)
{
    for (; colors > 0; --colors) {
        triplets[0] = palette->rgbRed;
        triplets[1] = palette->rgbGreen;
        triplets[2] = palette->rgbBlue;
        triplets += 3;
        ++palette;
    }
}

// Writes the 128-byte header; returns bytes per line. A palette of more
// than 16 colours is written after the image instead, and a monochrome
// image's colour count is clamped in the descriptor.
static int __stdcall victorWritePcxHeader(imgdes* image, HFILE file, int width)
{
    VictorPcxHeader header;
    int bitsPerPixel = image->bmh->biBitCount;
    memset(&header, 0, sizeof(header));
    header.m_manufacturer = victorPcxManufacturer;
    if (image->colors && image->palette)
        header.m_version = victorPcxVersionThree;
    else
        header.m_version = 3;
    header.m_bitsPerPixel = static_cast<unsigned char>(bitsPerPixel);
    header.m_encoding = victorPcxRleEncoding;
    header.m_minX = static_cast<unsigned short>(image->stx);
    header.m_minY = static_cast<unsigned short>(image->sty);
    header.m_maxX = static_cast<unsigned short>(image->endx);
    header.m_maxY = static_cast<unsigned short>(image->endy);
    header.m_horizontalDpi = 640;
    header.m_verticalDpi = 480;
    header.m_planes = victorPcxSinglePlane;
    header.m_paletteType = 1;
    if (bitsPerPixel == victorMonochrome)
        width = (width + 7) >> 3;
    if (width & 1)
        ++width;
    header.m_bytesPerLine = static_cast<unsigned short>(width);
    if (bitsPerPixel == victorMonochrome || image->colors <= victorPcxHeaderColors) {
        if (image->colors > victorPcxHeaderColors)
            image->colors = victorPcxHeaderColors;
        victorPackPcxPalette(image->palette, header.m_palette, image->colors);
    }
    _lwrite(file, reinterpret_cast<const char*>(&header), sizeof(header));
    return width;
}

// Encodes the image area bottom-up into a 64 KB buffer, flushing it
// whenever another worst-case row might not fit.
static int __stdcall victorWritePcxRows(imgdes* image, int bytesPerLine,
                                        HFILE file, int width, int rows)
{
    int status = 0;
    unsigned int pending = 0;
    if (image->bmh->biBitCount == victorMonochrome)
        width = (width + 7) >> 3;
    unsigned int flushAt = (0x8002 - width) * 2;
    unsigned char* buffer = static_cast<unsigned char*>(
        calloc(bytesPerLine + victorPcxWriteBufferSize + 4, 1));
    if (!buffer)
        return -14;
    unsigned char* row = buffer + victorPcxWriteBufferSize;
    unsigned char* source = image->ibuff
        + image->buffwidth * (image->bmh->biHeight - image->sty - 1)
        + ((image->bmh->biBitCount * image->stx) >> 3);
    while (rows--) {
        if (pending >= flushAt) {
            if (_lwrite(file, reinterpret_cast<const char*>(buffer), pending) != pending) {
                status = -3;
                goto done;
            }
            pending = 0;
        }
        if (image->bmh->biBitCount == victorMonochrome)
            victorExtractBits(row, source, image->stx, width);
        else
            memcpy(row, source, width);
        source -= image->buffwidth;
        pending += victorEncodePcxRow(buffer + pending, row, bytesPerLine);
    }
    if (_lwrite(file, reinterpret_cast<const char*>(buffer), pending) != pending)
        status = -3;
done:
    free(buffer);
    return status;
}

// Writes the image area; a failed write deletes the partial file.
int __stdcall savepcx(const char* filename, imgdes* image)
{
    OFSTRUCT fileInfo;
    int status = victorValidateBitmap(image);
    if (status)
        return status;
    if (image->bmh->biBitCount == victorTrueColor)
        return victorUnsupportedBitDepth;
    HFILE file = OpenFile(filename, &fileInfo, OF_CREATE | OF_SHARE_EXCLUSIVE);
    if (file < 0)
        return -10;
    int rows = image->endy - image->sty + 1;
    int width = image->endx - image->stx + 1;
    int bytesPerLine = victorWritePcxHeader(image, file, width);
    status = victorWritePcxRows(image, bytesPerLine, file, width, rows);
    if (!status && image->colors > victorPcxHeaderColors) {
        unsigned char* palette = static_cast<unsigned char*>(
            calloc(victorPcxExtendedPaletteBytes, 1));
        if (palette) {
            palette[0] = victorPcxExtendedPaletteMarker;
            victorPackPcxPalette(image->palette, palette + 1, image->colors);
            if (_lwrite(file, reinterpret_cast<const char*>(palette),
                        victorPcxExtendedPaletteBytes) != victorPcxExtendedPaletteBytes)
                status = -3;
            free(palette);
        }
    }
    _lclose(file);
    if (status)
        OpenFile(filename, &fileInfo, OF_DELETE);
    return status;
}

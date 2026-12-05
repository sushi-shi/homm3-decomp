// Reconstructed Victor PCX metadata readers. The original library object name
// is unknown. Retail's victor members follow the game objects in LINK's pull
// order: allocation/validation (victor.cpp), flipimage, loadpcx, then this
// pcxinfo pair, so the pair is its own library member.
#include "va.h"

#include <stdlib.h>
#include <string.h>

#include "victor.h"

// Public Victor PCX metadata reader, corroborated by the Dreamcast API
// stub; the Windows body is Complete-only. Open failure leaves output
// alone; successful open clears it even when the header signature is
// rejected. The short-read result is deliberately ignored and an opened
// file is always closed. Planar four-bit images are normalized.
VA(0x006042a0, 0x127)  // anchor-caller PCX importers + OpenFile/header offsets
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

// Complete-only PCX palette reader, called by loadpcx. Version 2/5 palettes
// are accepted except planar RGB. A missing extended palette marker falls
// back to the 16 header entries. OpenFile's strictly-positive test and
// returned color count on open failure are preserved from retail.
// An extended palette jumps straight to the conversion; a missing marker
// sets the header colour count itself, which VC5 shares with the clamp.
// A colors != victorPcxExtendedColors header-read guard scores 98.12%
// versus 100%; it does not establish an equivalent native source boundary.
VA(0x006043d0, 0x13c)  // anchor-caller loadpcx + PCX palette marker/seek offsets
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

// ---------------------------------------------------------------------------
// The PCX writer has no retail body: only Bitmap8Bit::exportPCXFile (itself
// dropped, src/Game/bitmap8.cpp) calls savepcx, so /OPT:REF drops every
// function below (VC5's /O2 implies /Gy). LINK still loads the member that
// defines savepcx to resolve that reference. Retail's Rich header counts
// exactly the Victor members the dropped code reaches without a member of
// its own for savepcx (docs/vc6/victor-library.md, "Period copies of the
// library"), so savepcx shares a member already linked; this one, the
// pcxinfo member, is its neighbour in every period DLL (the loadpcx member
// gives the same link). Its imports (_lwrite) are among the dropped imports
// of retail's pass-2 KERNEL32 run. Each body is reconstructed from the 1997
// Victor build `repfiles98.dll` (addresses below); the two encoding kernels
// are hand assembly there and are written as C with the same control flow.
// Internal names are ours.

enum { victorPcxWriteBufferSize = 0x10004, victorPcxExtendedPaletteBytes = 0x301,
       victorPcxMaxPacket = 63 };

// repfiles98 0x40fd90 (assembly): one RLE packet; returns the bytes written.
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

// repfiles98 0x40fd20 (assembly): RLE-encodes one row; returns its length.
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

// repfiles98 0x40fa9c: RGBQUAD palette -> PCX red/green/blue triplets.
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

// repfiles98 0x40fc34: writes the 128-byte header; returns bytes per line.
// A palette of more than 16 colours is written after the image instead,
// and a monochrome image's colour count is clamped in the descriptor.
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

// repfiles98 0x40facc: encodes the image area bottom-up into a 64 KB
// buffer, flushing it whenever another worst-case row might not fit.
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

// repfiles98 0x40f998: public PCX writer. Writes the image area; a failed
// write deletes the partial file.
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

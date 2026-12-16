// savepcx.c - Victor's PCX module (Catenary Systems): loadpcx, savepcx,
// pcxinfo and loadpcxpalette with their run-length and plane kernels, one
// object, as the 1991 and 1993 DOS libraries' SAVEPCX.C and the 4.11 and
// 4.25 DLLs keep them (docs/vc6/victor-library.md, "Primary Victor sources").
// The functions stand in the DOS file's order: loadpcx, savepcx, pcxinfo,
// loadpcxpalette, then the kernels where SAVEPCX.C keeps the C versions of
// its WRITEPCX.ASM routines. Retail has loadpcx, pcxinfo, the palette
// reader and the three kernels in that order; savepcx and its helpers have
// no retail body.
#include "va.h"

#include <stdlib.h>
#include <string.h>

#include "victor.h"

// PCX disk header. Field roles and offsets follow the retail reader;
// names are provisional. Natural WORD alignment gives the 128-byte layout.
typedef struct VictorPcxHeader {
    unsigned char m_manufacturer;
    unsigned char m_version;
    unsigned char m_encoding;
    unsigned char m_bitsPerPixel;
    unsigned short m_minX, m_minY, m_maxX, m_maxY;
    unsigned short m_horizontalDpi, m_verticalDpi;
    unsigned char m_palette[48];
    unsigned char m_reserved, m_planes;
    unsigned short m_bytesPerLine, m_paletteType;
    unsigned short m_screenWidth, m_screenHeight;
    unsigned char m_filler[54];
} VictorPcxHeader;
enum { victorPcxManufacturer = 10, victorPcxRleEncoding = 1,
       victorPcxEgaPlanes = 4, victorPcxVersionWithPalette = 2,
       victorPcxVersionThree = 5, victorPcxRgbPlanes = 3,
       victorPcxExtendedPaletteMarker = 12, victorPcxExtendedColors = 256,
       victorPcxHeaderColors = 16 };
enum VictorPcxDecodeMode {
    victorPcxInvalidMode = -16,
    victorPcxIndexedMode = 1,
    victorPcxMonochromeMode = 2,
    victorPcxFourPlaneMode = 3,
    victorPcxNibbleMode = 4,
    victorPcxRgbMode = 5
};
enum { victorPcxInputCapacity = 65540, victorPcxMonochromeColors = 2,
       victorPcxSinglePlane = 1 };


static int __cdecl victorDecodeRleBytes(unsigned char* destination,
                                        unsigned char* source, int count);
static void __cdecl victorUnpackFourPlanes(unsigned char* destination,
                                           const unsigned char* source,
                                           int planeStride, int pixels);
static void __cdecl victorConvertRgbPlanesToBgr(unsigned char* destination,
                                                const unsigned char* source, int stride);

// Retail RGB triples and per-decoding-mode scratch-row multipliers.
DATA(0x0068d2a0) unsigned char g_victorPcxDefaultPalette[48] = {
    0,0,0, 0,0,168, 0,168,0, 0,168,168,
    168,0,0, 168,0,168, 168,84,0, 168,168,168,
    84,84,84, 84,84,252, 84,252,84, 84,252,252,
    252,84,84, 252,84,252, 252,252,84, 252,252,252
};
DATA(0x0068d2d0) unsigned char g_victorPcxScratchRows[5] = {1,1,1,2,2};

// Dreamcast confirms the public fname/desimg API but contains only a stub.
// Retail proves five decode modes, bounded input refills, paired RGB plane
// accumulation and the palette fallback below. Short input ends decoding
// without introducing a new error; the remaining palette work still runs.
// The nibble arm jumps to the indexed row copy, which the converted RGB
// row falls into; partial RGB planes continue without advancing the row.
// Every handled row steps the destination up one stride, as retail does.
// Victor is C: every local is declared at the top of the function, and
// VC5 allocates registers by that declaration order (the input buffer
// precedes its read index, the refill counts precede both). The refill
// point is the buffered count less two encoded rows, unless that is not
// positive.
// Giving the nibble case its own memcpy/break scores 84.17% versus 100%;
// retain the shared row copy until a supported structured form reproduces it.
VA(0x00603e00, 0x494)  // anchor-caller PCX importers + RLE/plane/palette helper sequence
OD_ADDRESS(0x007335f0, 0x494)
int _export WINAPI loadpcx(const char* fname, imgdes* desimg)
{
    int status;
    PcxData data;
    HFILE file;
    OFSTRUCT fileInfo;
    unsigned int height;
    unsigned int width;
    int mode;
    unsigned int rowsRemaining;
    unsigned int refillAt;
    int buffered;
    int encodedRowBytes;
    int planesRemaining;
    int remaining;
    int limit;
    unsigned char* input;
    int consumed;
    unsigned char* decoded;
    unsigned char* planeStart;
    unsigned char* plane;
    int decodeBytes;
    unsigned int offset;
    unsigned char* destination;
    unsigned int copyBytes;
    int pixels;
    unsigned char* packed;
    int value;
    int i;

    status = checkrange1_(desimg);
    if (!status) {
        status = pcxinfo(fname, &data);
        if (status)
            return status;
        file = OpenFile(fname, &fileInfo, OF_SHARE_DENY_WRITE);
        if (file < 0)
            return -4;
        height = desimg->endy - desimg->sty + 1;
        if (height > data.length)
            height = data.length;
        width = desimg->endx - desimg->stx + 1;
        if (width > data.width)
            width = data.width;
        mode = victorPcxInvalidMode;
        if (data.Nplanes == victorPcxSinglePlane) {
            if (data.BPPixel == victorIndexedColor)
                mode = victorPcxIndexedMode;
            else if (data.BPPixel == victorMonochrome)
                mode = victorPcxMonochromeMode;
            else if (data.BPPixel == victorFourBitColor)
                mode = victorPcxNibbleMode;
        } else if (data.Nplanes == victorPcxEgaPlanes && data.BPPixel == victorMonochrome) {
            mode = victorPcxFourPlaneMode;
        } else if (data.Nplanes == victorPcxRgbPlanes && data.BPPixel == victorIndexedColor) {
            mode = victorPcxRgbMode;
        }
        status = mode;
        if (mode != victorPcxInvalidMode) {
            _llseek(file, 128, 0);
            rowsRemaining = height;
            consumed = 0;
            refillAt = 0;
            buffered = 0;
            encodedRowBytes = data.BytesPerLine * data.Nplanes;
            planesRemaining = victorPcxRgbPlanes;
            input = (unsigned char*)(malloc(victorPcxInputCapacity
                + g_victorPcxScratchRows[mode - 1] * encodedRowBytes));
            if (!input) {
                status = -14;
            } else {
                decoded = input + victorPcxInputCapacity;
                planeStart = input + victorPcxInputCapacity + encodedRowBytes;
                plane = planeStart;
                decodeBytes = mode == victorPcxRgbMode ? data.BytesPerLine : encodedRowBytes;
                offset = (desimg->bmh->biHeight - desimg->sty - 1)
                    * desimg->buffwidth + (desimg->bmh->biBitCount * desimg->stx >> 3);
                destination = desimg->ibuff + offset;
                copyBytes = (desimg->bmh->biBitCount >> 3) * width;
                while (rowsRemaining) {
                    if (consumed >= refillAt) {
                        remaining = buffered - consumed >= 0 ? buffered - consumed : 0;
                        memcpy(input, input + consumed, remaining);
                        buffered = _lread(file, input + remaining,
                                          victorPcxInputCapacity - remaining) + remaining;
                        if (!buffered)
                            break;
                        limit = buffered - 2 * encodedRowBytes;
                        refillAt = limit <= 0 ? buffered : limit;
                        consumed = 0;
                    }
                    consumed += victorDecodeRleBytes(decoded, input + consumed, decodeBytes);
                    switch (mode) {
                    case victorPcxNibbleMode:
                        pixels = width;
                        packed = decoded + (pixels + 1) / 2 - 1;
                        do {
                            if (!(pixels & 1)) {
                                value = *packed & 15;
                            } else {
                                value = *packed >> 4;
                                --packed;
                            }
                            decoded[pixels - 1] = value;
                        } while (--pixels);
                        goto copyRow;
                    case victorPcxFourPlaneMode:
                        victorUnpackFourPlanes(destination, decoded, data.BytesPerLine, width);
                        break;
                    case victorPcxMonochromeMode:
                        Store1bppBits_(destination, decoded, desimg->stx, width);
                        break;
                    case victorPcxRgbMode:
                        memcpy(plane, decoded, width);
                        plane += width;
                        if (--planesRemaining)
                            continue;
                        planesRemaining = victorPcxRgbPlanes;
                        plane = planeStart;
                        victorConvertRgbPlanesToBgr(decoded, planeStart, width);
                        // Falls into the indexed row copy.
                    case victorPcxIndexedMode:
                    copyRow:
                        memcpy(destination, decoded, copyBytes);
                        break;
                    }
                    destination -= desimg->buffwidth;
                    --rowsRemaining;
                }
                free(input);
                status = 0;
            }
        }
        _lclose(file);
        if (!status) {
            desimg->colors = desimg->palette ? loadpcxpalette(fname, desimg->palette) : 0;
            if (desimg->colors == victorPcxMonochromeColors
                && desimg->palette[0].rgbRed == desimg->palette[1].rgbRed
                && desimg->palette[0].rgbGreen == desimg->palette[1].rgbGreen
                && desimg->palette[0].rgbBlue == desimg->palette[1].rgbBlue)
                desimg->colors = 0;
            desimg->imgtype &= ~IMGTYPE_GRAYSCALE;
            if (!desimg->colors) {
                if (desimg->palette && (mode == victorPcxFourPlaneMode || mode == victorPcxNibbleMode)) {
                    desimg->colors = victorPcxHeaderColors;
                    for (i = 0; i < desimg->colors; ++i) {
                        desimg->palette[i].rgbRed = g_victorPcxDefaultPalette[i * 3];
                        desimg->palette[i].rgbGreen = g_victorPcxDefaultPalette[i * 3 + 1];
                        desimg->palette[i].rgbBlue = g_victorPcxDefaultPalette[i * 3 + 2];
                    }
                } else {
                    CreateDefaultPalette_(desimg);
                }
            }
            if (desimg->hBitmap)
                updatebitmapcolortable(desimg);
        }
    }
    return status;
}

// ---------------------------------------------------------------------------
// The PCX writer has no retail body: only Bitmap8Bit::exportPCXFile (itself
// dropped, src/Game/bitmap8.cpp) calls savepcx, so /OPT:REF drops every
// function from here to pcxinfo (VC5's /O2 implies /Gy). The module stays
// linked for loadpcx and pcxinfo. The writer's imports (_lwrite) are among
// the dropped imports of retail's pass-2 KERNEL32 run. Each body is
// reconstructed from the 1997 Victor build `repfiles98.dll` (addresses
// below); the two encoding kernels are hand assembly there (the DOS
// library's packpcx_ and its packet encoder) and are written as C with the
// same control flow. Internal names are ours.

enum { victorPcxWriteBufferSize = 0x10004, victorPcxExtendedPaletteBytes = 0x301,
       victorPcxMaxPacket = 63 };

// The RLE writer's two kernels are hand assembly, defined with the
// reader's behind the palette reader.
static int __cdecl victorEncodePcxRow(unsigned char* destination,
                                      unsigned char* source, int count);
static int __cdecl victorPutPcxPacket(unsigned char value, unsigned char count,
                                      unsigned char* destination);

// repfiles98 0x40fa9c: RGBQUAD palette -> PCX red/green/blue triplets.
static void victorPackPcxPalette(const RGBQUAD* palette,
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
static int victorWritePcxHeader(imgdes* image, HFILE file, unsigned int width)
{
    unsigned int bytes;
    VictorPcxHeader header;
    int bitsPerPixel = image->bmh->biBitCount;
    memset(&header, 0, sizeof(header));
    header.m_manufacturer = victorPcxManufacturer;
    if (image->colors && image->palette)
        header.m_version = victorPcxVersionThree;
    else
        header.m_version = 3;
    header.m_encoding = victorPcxRleEncoding;
    header.m_bitsPerPixel = (unsigned char)bitsPerPixel;
    header.m_minX = (unsigned short)image->stx;
    header.m_minY = (unsigned short)image->sty;
    header.m_maxX = (unsigned short)image->endx;
    header.m_maxY = (unsigned short)image->endy;
    header.m_horizontalDpi = 640;
    header.m_verticalDpi = 480;
    header.m_planes = victorPcxSinglePlane;
    header.m_paletteType = 1;
    if (bitsPerPixel == victorMonochrome)
        bytes = (width + 7) >> 3;
    else
        bytes = width;
    if (bytes & 1)
        ++bytes;
    header.m_bytesPerLine = (unsigned short)bytes;
    if (bitsPerPixel == victorMonochrome || image->colors <= victorPcxHeaderColors) {
        if (image->colors > victorPcxHeaderColors)
            image->colors = victorPcxHeaderColors;
        victorPackPcxPalette(image->palette, header.m_palette, image->colors);
    }
    _lwrite(file, (const char*)(&header), sizeof(header));
    return bytes;
}

// repfiles98 0x40facc: encodes the image area bottom-up into a 64 KB
// buffer, flushing it whenever another worst-case row might not fit.
static int victorWritePcxRows(imgdes* image, int bytesPerLine,
                              HFILE file, unsigned int width, unsigned int rows)
{
    int status = 0;
    unsigned int pending = 0;
    unsigned int bytes;
    unsigned int flushAt;
    unsigned char* buffer;
    unsigned char* row;
    unsigned char* source;
    // The flush threshold uses bytes. Align1bppBits_ takes the pixel count.
    bytes = width;
    if (image->bmh->biBitCount == victorMonochrome)
        bytes = (bytes + 7) >> 3;
    flushAt = (0x8002 - bytes) * 2;
    buffer = (unsigned char*)(calloc(bytesPerLine + victorPcxWriteBufferSize + 4, 1));
    if (!buffer)
        return -14;
    row = buffer + victorPcxWriteBufferSize;
    source = image->ibuff
        + image->buffwidth * (image->bmh->biHeight - image->sty - 1)
        + ((image->bmh->biBitCount * image->stx) >> 3);
    while (rows--) {
        if (pending >= flushAt) {
            if (_lwrite(file, (const char*)buffer, pending) != pending) {
                status = -3;
                goto done;
            }
            pending = 0;
        }
        if (image->bmh->biBitCount == victorMonochrome)
            Align1bppBits_(row, source, image->stx, width);
        else
            memcpy(row, source, width);
        source -= image->buffwidth;
        pending += victorEncodePcxRow(buffer + pending, row, bytesPerLine);
    }
    if (_lwrite(file, (const char*)buffer, pending) != pending)
        status = -3;
done:
    free(buffer);
    return status;
}

// repfiles98 0x40f998: public PCX writer. Writes the image area; a failed
// write deletes the partial file.
OD_ADDRESS(0x00733a90, 0x378)
int _export WINAPI savepcx(const char* fname, imgdes* srcimg)
{
    OFSTRUCT fileInfo;
    int status = checkrange1_(srcimg);
    HFILE file;
    unsigned int rows;
    unsigned int width;
    int bytesPerLine;
    if (!status) {
        if (srcimg->bmh->biBitCount == victorTrueColor)
            return victorUnsupportedBitDepth;
        file = OpenFile(fname, &fileInfo, OF_CREATE | OF_SHARE_EXCLUSIVE);
        if (file < 0)
            return -10;
        rows = srcimg->endy - srcimg->sty + 1;
        width = srcimg->endx - srcimg->stx + 1;
        bytesPerLine = victorWritePcxHeader(srcimg, file, width);
        status = victorWritePcxRows(srcimg, bytesPerLine, file, width, rows);
        if (!status && srcimg->colors > victorPcxHeaderColors) {
            unsigned char* palette = (unsigned char*)(calloc(victorPcxExtendedPaletteBytes, 1));
            if (palette) {
                palette[0] = victorPcxExtendedPaletteMarker;
                victorPackPcxPalette(srcimg->palette, palette + 1, srcimg->colors);
                if (_lwrite(file, (const char*)palette,
                            victorPcxExtendedPaletteBytes) != victorPcxExtendedPaletteBytes)
                    status = -3;
                free(palette);
            }
        }
        _lclose(file);
        if (status)
            OpenFile(fname, &fileInfo, OF_DELETE);
    }
    return status;
}

// Public Victor PCX metadata reader, corroborated by the Dreamcast API
// stub; the Windows body is Complete-only. Open failure leaves output
// alone; successful open clears it even when the header signature is
// rejected. The short-read result is deliberately ignored and an opened
// file is always closed. Planar four-bit images are normalized.
VA(0x006042a0, 0x127)  // anchor-caller PCX importers + OpenFile/header offsets
OD_ADDRESS(0x00733e10, 0x127)
int _export WINAPI pcxinfo(const char* fname, PcxData* pdata)
{
    int status = 0;
    OFSTRUCT fileInfo;
    VictorPcxHeader header;
    HFILE file = OpenFile(fname, &fileInfo, OF_SHARE_DENY_WRITE);
    if (file < 0)
        return -4;
    memset(pdata, 0, sizeof(*pdata));
    _lread(file, &header, sizeof(header));
    if (header.m_manufacturer == victorPcxManufacturer
        && header.m_encoding == victorPcxRleEncoding) {
        pdata->PCXvers = header.m_version;
        pdata->width = header.m_maxX - header.m_minX + 1;
        pdata->length = header.m_maxY - header.m_minY + 1;
        pdata->Nplanes = header.m_planes;
        pdata->BytesPerLine = header.m_bytesPerLine;
        pdata->PalInt = header.m_paletteType;
        pdata->BPPixel = header.m_bitsPerPixel;
        pdata->vbitcount = pdata->BPPixel * pdata->Nplanes;
        if ((header.m_bitsPerPixel == victorMonochrome
             && header.m_planes == victorPcxEgaPlanes)
            || header.m_bitsPerPixel == victorFourBitColor)
            pdata->vbitcount = victorIndexedColor;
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
OD_ADDRESS(0x00733f40, 0x13c)
int _export WINAPI loadpcxpalette(const char* fname, RGBQUAD* paltab)
{
    PcxData data;
    OFSTRUCT fileInfo;
    int colors = 0;
    int status = pcxinfo(fname, &data);
    if (status)
        return status;
    if ((data.PCXvers == victorPcxVersionThree
         || data.PCXvers == victorPcxVersionWithPalette)
        && (data.BPPixel != victorIndexedColor || data.Nplanes != victorPcxRgbPlanes)) {
        unsigned char* buffer;
        HFILE file;
        colors = 1 << (data.BPPixel * data.Nplanes);
        buffer = (unsigned char*)(calloc(770, 1));
        if (!buffer)
            return -14;
        file = OpenFile(fname, &fileInfo, OF_SHARE_DENY_WRITE);
        if (file > 0) {
            unsigned char* source;
            int index;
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
            source = buffer + 1;
            memset(paltab, 0, colors * sizeof(RGBQUAD));
            for (index = 0; index < colors; ++index) {
                paltab->rgbRed = source[0];
                paltab->rgbGreen = source[1];
                paltab->rgbBlue = source[2];
                ++paltab;
                source += 3;
            }
            _lclose(file);
        }
        free(buffer);
    }
    return colors;
}

// ---------------------------------------------------------------------------
// The kernels are inline assembly in C functions local to the module, as in
// the 4.11 and 4.25 DLLs (the DOS library kept them in WRITEPCX.ASM:
// unpackpcx_, conv4to8_, packpcx_). Each leaves its assembly by a jump to a
// C label, and VC5 neither optimizes globally nor expands a function whose
// control flow leaves an __asm block: retail calls all three from loadpcx
// under the archive's /Ob2, keeps the run-length decoder's unused EBX save
// and pads the three with int3 as its unoptimized functions (the VC6-built
// 5.11 DLL keeps the same save). With the labels inside the assembly VC5
// expands the three into loadpcx and drops that save.

VA(0x00604510, 0x53)  // anchor-caller loadpcx + RLE marker semantics; external Victor library
OD_ADDRESS(0x00734080, 0x53)
static int __cdecl victorDecodeRleBytes(unsigned char* destination,
                                        unsigned char* source, int count)
{
    int consumed;
    __asm {
        mov esi, source
        mov edi, destination
    nextRun:
        cmp count, 0
        jle finished
        mov ecx, 1
        mov al, [esi]
        inc esi
        cmp al, 0c0h
        jbe repeatByte
        and ax, 3fh
        mov cx, ax
        mov al, [esi]
        inc esi
    repeatByte:
        dec cx
        jl nextRun
        dec count
        jl retainRun
        mov [edi], al
        inc edi
        jmp repeatByte
    retainRun:
        or cx, cx
        jl finished
        dec esi
        dec esi
        add cl, 0c1h
        mov [esi], cl
    }
finished:
    __asm {
        sub esi, source
        mov consumed, esi
    }
    return consumed;
}

// repfiles98 0x40fd20 (assembly): RLE-encodes one row; returns its length.
// The archive's body (the /Od game's 0x7340e0) calls the packet kernel
// with its arguments pushed by hand and leaves them on the stack, which
// the frame's epilogue discards.
OD_ADDRESS(0x007340e0, 0x68)
static int __cdecl victorEncodePcxRow(unsigned char* destination,
                                      unsigned char* source, int count)
{
    int written;
    __asm {
        mov esi, source
        mov edi, destination
        mov al, [esi]
        inc esi
        mov dl, al
        dec count
        mov cx, 1
    nextByte:
        dec count
        jl finished
        mov al, [esi]
        inc esi
        cmp al, dl
        jne newValue
        inc cx
        cmp cx, 3fh
        jl nextByte
        push edi
        push ecx
        push edx
        call victorPutPcxPacket
        add edi, eax
        xor cx, cx
        jmp nextByte
    newValue:
        push eax
        push edi
        push ecx
        push edx
        call victorPutPcxPacket
        add edi, eax
        pop edx
        mov cx, 1
        jmp nextByte
    }
finished:
    __asm {
        push edi
        push ecx
        push edx
        call victorPutPcxPacket
        add edi, eax
        sub edi, destination
        mov written, edi
    }
    return written;
}

// repfiles98 0x40fd90 (assembly): one RLE packet of `count` bytes of
// `value`; returns the bytes written (the /Od game's 0x734150).
OD_ADDRESS(0x00734150, 0x3b)
static int __cdecl victorPutPcxPacket(unsigned char value, unsigned char count,
                                      unsigned char* destination)
{
    int written;
    __asm {
        xor eax, eax
        mov dh, count
        or dh, dh
        je finished
        mov ebx, destination
        mov dl, value
        inc eax
        cmp dh, 1
        ja packet
        cmp dl, 0c0h
        jae packet
        mov [ebx], dl
        jmp finished
    packet:
        or dh, 0c0h
        xchg dl, dh
        mov [ebx], dx
        inc eax
    }
finished:
    __asm mov written, eax
    return written;
}

VA(0x00604570, 0x63)  // anchor-caller loadpcx + planar bit semantics; external Victor library
OD_ADDRESS(0x00734190, 0x63)
static void __cdecl victorUnpackFourPlanes(unsigned char* destination,
                                           const unsigned char* source,
                                           int planeStride, int pixels)
{
    __asm {
        mov edi, destination
        mov esi, source
        mov cx, 80ffh
    nextPixel:
        dec cl
        jge extractPixel
        mov cl, 7
        mov ebx, esi
        mov dl, [ebx]
        add ebx, planeStride
        mov dh, [ebx]
        add ebx, planeStride
        mov ah, [ebx]
        add ebx, planeStride
        mov bl, [ebx]
        mov bh, ah
        inc esi
    extractPixel:
        mov ah, dl
        and ah, ch
        shr ah, cl
        mov al, dh
        and al, ch
        shr al, cl
        shl al, 1
        or ah, al
        mov al, bh
        and al, ch
        shr al, cl
        shl al, 2
        or ah, al
        mov al, bl
        and al, ch
        shr al, cl
        shl al, 3
        or al, ah
        mov [edi], al
        dec pixels
        jle finished
        ror ch, 1
        inc edi
        jmp nextPixel
    }
finished:
    return;
}

VA(0x006045e0, 0x34)  // anchor-caller loadpcx + RGB plane layout; external Victor library
OD_ADDRESS(0x00734200, 0x34)
static void __cdecl victorConvertRgbPlanesToBgr(unsigned char* destination,
                                                const unsigned char* source, int stride)
{
    __asm {
        push ebp
        mov edi, destination
        mov esi, source
        mov ebx, stride
        mov ecx, ebx
        mov ebp, ebx
        shl ebp, 1
    nextPixel:
        dec cx
        jl finished
        mov al, [esi + ebp]
        mov ah, [esi + ebx]
        mov [edi], ax
        mov al, [esi]
        mov [edi + 2], al
        inc esi
        add edi, 3
        jmp nextPixel
    }
finished:
    __asm pop ebp
}


// Victor PCX input and output.
//
// Evidence: Complete uses only the reader. The four entry points also occur
// together in the DOS library's SAVEPCX.C. The 1997 repfiles98.dll supplies
// the helper addresses below.
#include "va.h"

#include <stdlib.h>
#include <string.h>

#include "victor.h"

// The PCX header occupies the first 128 bytes.
//
// Evidence: Natural WORD alignment gives this layout. Disk field names are
// provisional.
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
    victorPcxIndexedMode = 1,
    victorPcxMonochromeMode = 2,
    victorPcxFourPlaneMode = 3,
    victorPcxNibbleMode = 4,
    victorPcxRgbMode = 5
};
enum { victorPcxInputCapacity = 65540, victorPcxMonochromeColors = 2,
       victorPcxSinglePlane = 1 };

// Evidence: SAVEPCX.C declares the file readers, writers and kernels above
// their callers. MSVIC.LIB and VIC32 4.11 place the writer helpers after
// savepcx, in the order victopcx, WritePcxData, write_pcx_header.
static int __cdecl unpackpcx_(unsigned char* destination,
                              unsigned char* source, int count);
static int __cdecl packpcx_(unsigned char* destination,
                            unsigned char* source, int count);
static void __cdecl conv4to8_(unsigned char* destination,
                              const unsigned char* source,
                              int planeStride, int pixels);
static void __cdecl victorConvertRgbPlanesToBgr(unsigned char* destination,
                                                const unsigned char* source, int stride);
static int __cdecl encode(unsigned char value, unsigned char count,
                          unsigned char* destination);

static int ReadPcxData(PcxData* data, imgdes* desimg, HFILE file,
                       unsigned int width, unsigned int rowsRemaining, int mode);
static void expand4to8(unsigned char* decoded, int pixels);
static int check_pcx(PcxData* data);

static void victopcx(const RGBQUAD* palette,
                     unsigned char* triplets, int colors);
static int WritePcxData(imgdes* image, int bytesPerLine,
                        HFILE file, unsigned int width, unsigned int rows);
static int write_pcx_header(imgdes* image, HFILE file, unsigned int width);

// RGB triples and scratch rows per decode mode.
DATA(0x0068d2a0) unsigned char g_victorPcxDefaultPalette[48] = {
    0,0,0, 0,0,168, 0,168,0, 0,168,168,
    168,0,0, 168,0,168, 168,84,0, 168,168,168,
    84,84,84, 84,84,252, 84,252,84, 84,252,252,
    252,84,84, 252,84,252, 252,252,84, 252,252,252
};
DATA(0x0068d2d0) unsigned char g_victorPcxScratchRows[5] = {1,1,1,2,2};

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
    int i;

    status = checkrange1_(desimg);
    if (!status) {
        status = pcxinfo(fname, &data);
        if (status)
            return status;
        file = OpenFile(fname, &fileInfo, OF_SHARE_DENY_WRITE);
        if (file < 0)
            return BAD_OPN;
        height = CALC_HEIGHT(desimg);
        if (height > data.length)
            height = data.length;
        width = CALC_WIDTH(desimg);
        if (width > data.width)
            width = data.width;
        mode = check_pcx(&data);
        status = mode;
        if (mode != BAD_PCX) {
            _llseek(file, 128, 0);
            status = ReadPcxData(&data, desimg, file, width, height, mode);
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

// A short file can leave rows unread. Palette processing still runs.
// Expand nibbles backwards in place. RGB input needs three passes per row,
// each dropping its own end padding before the common copy.
//
//     Two pixels, one row
//     planes   R0 R1 | G0 G1 | B0 B1
//     DIB      B0 G0 R0 | B1 G1 R1
static int ReadPcxData(PcxData* data, imgdes* desimg, HFILE file,
                       unsigned int width, unsigned int rowsRemaining, int mode)
{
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

    consumed = 0;
    refillAt = 0;
    buffered = 0;
    encodedRowBytes = data->BytesPerLine * data->Nplanes;
    planesRemaining = victorPcxRgbPlanes;
    input = (unsigned char*)(malloc(victorPcxInputCapacity
        + g_victorPcxScratchRows[mode - 1] * encodedRowBytes));
    if (!input)
        return BAD_MEM;
    decoded = input + victorPcxInputCapacity;
    planeStart = input + victorPcxInputCapacity + encodedRowBytes;
    plane = planeStart;
    decodeBytes = mode == victorPcxRgbMode ? data->BytesPerLine : encodedRowBytes;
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
        consumed += unpackpcx_(decoded, input + consumed, decodeBytes);
        switch (mode) {
        case victorPcxNibbleMode:
            expand4to8(decoded, width);
            goto copyRow;
        case victorPcxFourPlaneMode:
            conv4to8_(destination, decoded, data->BytesPerLine, width);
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
    return 0;
}

// Evidence: VIC32 4.11 at 0x40f5a0 walks both pointers backwards.
static void expand4to8(unsigned char* decoded, int pixels)
{
    unsigned char* packed;
    unsigned char* destination;
    int value;
    packed = decoded + (pixels + 1) / 2 - 1;
    destination = decoded + pixels - 1;
    do {
        if (!(pixels & 1)) {
            value = *packed & 15;
        } else {
            value = *packed >> 4;
            --packed;
        }
        *destination-- = value;
    } while (--pixels);
}

static int check_pcx(PcxData* data)
{
    int mode = BAD_PCX;
    if (data->Nplanes == victorPcxSinglePlane) {
        if (data->BPPixel == victorIndexedColor)
            mode = victorPcxIndexedMode;
        else if (data->BPPixel == victorMonochrome)
            mode = victorPcxMonochromeMode;
        else if (data->BPPixel == victorFourBitColor)
            mode = victorPcxNibbleMode;
    } else if (data->Nplanes == victorPcxEgaPlanes && data->BPPixel == victorMonochrome) {
        mode = victorPcxFourPlaneMode;
    } else if (data->Nplanes == victorPcxRgbPlanes && data->BPPixel == victorIndexedColor) {
        mode = victorPcxRgbMode;
    }
    return mode;
}

// Evidence: Only Bitmap8Bit::exportPCXFile calls savepcx. The DOS object
// supplies the names of all three helper functions.

enum { victorPcxWriteBufferSize = 0x10004, victorPcxExtendedPaletteBytes = 0x301,
       victorPcxMaxPacket = 63 };

// Write the selected area. Delete the partial file on failure.
//
// Evidence: repfiles98 0x40f998.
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
            return BAD_BPP;
        file = OpenFile(fname, &fileInfo, OF_CREATE | OF_SHARE_EXCLUSIVE);
        if (file < 0)
            return BAD_CRT;
        rows = CALC_HEIGHT(srcimg);
        width = CALC_WIDTH(srcimg);
        bytesPerLine = write_pcx_header(srcimg, file, width);
        status = WritePcxData(srcimg, bytesPerLine, file, width, rows);
        if (!status && srcimg->colors > victorPcxHeaderColors) {
            unsigned char* palette = (unsigned char*)(calloc(victorPcxExtendedPaletteBytes, 1));
            if (palette) {
                palette[0] = victorPcxExtendedPaletteMarker;
                victopcx(srcimg->palette, palette + 1, srcimg->colors);
                if (_lwrite(file, (const char*)palette,
                            victorPcxExtendedPaletteBytes) != victorPcxExtendedPaletteBytes)
                    status = BAD_DSK;
                free(palette);
            }
        }
        _lclose(file);
        if (status)
            OpenFile(fname, &fileInfo, OF_DELETE);
    }
    return status;
}

// RGBQUAD palette -> PCX red/green/blue triplets.
//
// Evidence: repfiles98 0x40fa9c.
static void victopcx(const RGBQUAD* palette,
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

// Write the top row first, stepping back one stride in the bottom-up DIB.
// Flush when the next row could overflow the 64 KB buffer.
static int WritePcxData(imgdes* image, int bytesPerLine,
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
        return BAD_MEM;
    row = buffer + victorPcxWriteBufferSize;
    source = image->ibuff
        + image->buffwidth * (image->bmh->biHeight - image->sty - 1)
        + ((image->bmh->biBitCount * image->stx) >> 3);
    while (rows--) {
        if (pending >= flushAt) {
            if (_lwrite(file, (const char*)buffer, pending) != pending) {
                status = BAD_DSK;
                goto done;
            }
            pending = 0;
        }
        if (image->bmh->biBitCount == victorMonochrome)
            Align1bppBits_(row, source, image->stx, width);
        else
            memcpy(row, source, width);
        source -= image->buffwidth;
        pending += packpcx_(buffer + pending, row, bytesPerLine);
    }
    if (_lwrite(file, (const char*)buffer, pending) != pending)
        status = BAD_DSK;
done:
    free(buffer);
    return status;
}

// Write the 128-byte header and return the number of bytes per line. For
// monochrome images, limit the palette in the descriptor to 16 entries.
// Larger palettes in other images follow the pixel data.
//
// Evidence: repfiles98 0x40fc34.
static int write_pcx_header(imgdes* image, HFILE file, unsigned int width)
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
        victopcx(image->palette, header.m_palette, image->colors);
    }
    _lwrite(file, (const char*)(&header), sizeof(header));
    return bytes;
}

// Opening the file clears the result even if the header fails validation.
// Report EGA and packed four-bit images as eight-bit after expansion.
VA(0x006042a0, 0x127)  // anchor-caller PCX importers + OpenFile/header offsets
OD_ADDRESS(0x00733e10, 0x127)
int _export WINAPI pcxinfo(const char* fname, PcxData* pdata)
{
    int status = 0;
    OFSTRUCT fileInfo;
    VictorPcxHeader header;
    HFILE file = OpenFile(fname, &fileInfo, OF_SHARE_DENY_WRITE);
    if (file < 0)
        return BAD_OPN;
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
        status = BAD_PCX;
    }
    _lclose(file);
    return status;
}

// Versions 2 and 5 can store a palette. Without the 256-color trailer,
// fall back to the 16 header entries.
//
// Retail bug: A failed second open still returns the computed color count.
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
            return BAD_MEM;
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

// A run extending past this row becomes a shorter run at the start of
// the next one. Leave the input pointer on its rewritten length byte.

VA(0x00604510, 0x53)  // anchor-caller loadpcx + RLE marker semantics; external Victor library
OD_ADDRESS(0x00734080, 0x53)
static int __cdecl unpackpcx_(unsigned char* destination,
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

// Retail bug: The packet writer leaves its arguments on the stack.
// In newValue, pop edx recovers the old byte instead of the saved new
// one. Only the function epilogue frees the remaining arguments.
OD_ADDRESS(0x007340e0, 0x68)
static int __cdecl packpcx_(unsigned char* destination,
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
        call encode
        add edi, eax
        xor cx, cx
        jmp nextByte
    newValue:
        push eax
        push edi
        push ecx
        push edx
        call encode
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
        call encode
        add edi, eax
        sub edi, destination
        mov written, edi
    }
    return written;
}

// Write one RLE packet and return its byte count.
//
// Evidence: repfiles98 0x40fd90 (assembly). Chinese SoD 0x734150.
OD_ADDRESS(0x00734150, 0x3b)
static int __cdecl encode(unsigned char value, unsigned char count,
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
static void __cdecl conv4to8_(unsigned char* destination,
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


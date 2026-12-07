// Reconstructed Victor TGA module (Catenary Systems): lock 6 of the
// library's cleanup table (docs/vc6/victor-library.md, "The cleanup table
// and the lock members"). Retail links its data and its lock cleanup only:
// nothing in the images reads or writes TGA files, so /OPT:REF drops every
// other function below (VC5's /O2 implies /Gy). The bodies are
// reconstructed from the 1997 Victor build `repfiles98.dll` (addresses
// below), where the module stands as one group (0x40fdd0..0x410c4c). Its
// state is .bss (not claimed). The original source and object names are
// unknown; internal names are ours.
#include "va.h"

#include <stdlib.h>
#include <string.h>

#include "victor.h"

// What tgainfo reports: the header's fields widened to ints (the
// descriptor split into alpha bits, origin and interleave) and the
// matching DIB depth. Type and member names are invented.
typedef struct VictorTgaData {
    int m_idLength;
    int m_width;
    int m_height;
    int m_colorMapType;
    int m_imageType;
    int m_paletteDepth;
    int m_xOrigin;
    int m_yOrigin;
    int m_depth;
    int m_alphaBits;
    int m_origin;
    int m_interleave;
    int m_bitsPerPixel;
} VictorTgaData;

// The 18-byte TGA file header.
#pragma pack(push, 1)
typedef struct VictorTgaHeader {
    unsigned char m_idLength;
    unsigned char m_colorMapType;
    unsigned char m_imageType;
    unsigned short m_paletteFirst;
    unsigned short m_paletteLength;
    unsigned char m_paletteDepth;
    short m_xOrigin;
    short m_yOrigin;
    short m_width;
    short m_height;
    unsigned char m_depth;
    unsigned char m_descriptor;
} VictorTgaHeader;
#pragma pack(pop)

// Converts pixels of the file's depth to BGR triples; returns the bytes
// read.
typedef int (__stdcall* VictorTgaConvert)(unsigned char* destination,
                                          unsigned char* source, int count);

// TGA 2.0 footer signature and the software name.
DATA(0x0068d740) char g_victorTgaSignature[18] = "TRUEVISION-XFILE.";
DATA(0x0068d754) const char* g_victorSoftwareName =
    DATA_COMPGEN(0x0068d758, victorImageText, "Victor Image");

// The module's lock and its cleanup, entry 2 of g_victorModuleCleanups:
// the table pulls this member through it (docs/vc6/victor-library.md).
// Retail places the lock in this member's .bss, behind the uninitialized
// statics (an explicit zero, see VictorLock in victor.h).
DATA(0x006ab100) static VictorLock g_victorLock6 = { 0 };


// The module's state, shared by one call at a time under the lock: the
// palette's length and depth, the rows and columns to transfer, the open
// file and the offsets of the pixels and of the palette.
static int g_victorTgaPaletteLength;
static int g_victorTgaPaletteDepth;
static unsigned int g_victorTgaRows;
static unsigned int g_victorTgaColumns;
static HFILE g_victorTgaFile;
static long g_victorTgaDataOffset;
static long g_victorTgaPaletteOffset;

int __stdcall loadtgapalette(const char* filename, RGBQUAD* palette);
static int __stdcall victorTgaReadPixels(imgdes* image, VictorTgaData* data);
static int __stdcall victorTgaCheck(VictorTgaData* data, imgdes* image);
static int __stdcall victorTgaReadInfo(const char* filename, VictorTgaData* data);
static int __stdcall victorTgaUnpackRow(unsigned char* destination, unsigned char* source,
                                        int count, int bytesPerPixel);
static int __stdcall victorTgaConvert32(unsigned char* destination, unsigned char* source, int count);
static int __stdcall victorTgaConvert8(unsigned char* destination, unsigned char* source, int count);
static int __stdcall victorTgaConvert16(unsigned char* destination, unsigned char* source, int count);
static int __stdcall victorTgaConvert24(unsigned char* destination, unsigned char* source, int count);
static void __stdcall victorTgaConvertPalette(unsigned char* colors, RGBQUAD* palette);
static int __stdcall victorTgaWritePixels(imgdes* image, int compress);
static void __stdcall victorTgaWriteHeader(int height, int width, int compress);
static int __stdcall victorTgaPackRow(unsigned char* destination, unsigned char* source,
                                      int count, int bytesPerPixel);
static void __stdcall victorTgaCountRuns(unsigned char* source, unsigned char* runs, int count,
                                         int bytesPerPixel);

// repfiles98 0x40fdd0 (exported): reads a TGA file into the image area
// and its palette, if any, into the image's palette.
int __stdcall loadtga(const char* filename, imgdes* image)
{
    VictorTgaData data;
    OFSTRUCT file;
    int status = victorValidateImage(image);
    if (status)
        return status;
    if (!g_victorLock6.m_initialized) {
        InitializeCriticalSection(&g_victorLock6.m_section);
        g_victorLock6.m_initialized = 1;
    }
    EnterCriticalSection(&g_victorLock6.m_section);
    status = victorTgaReadInfo(filename, &data);
    if (!status) {
        g_victorTgaFile = OpenFile(filename, &file, OF_SHARE_DENY_WRITE);
        if (g_victorTgaFile < 0) {
            status = -4;
        } else {
            g_victorTgaRows = image->endy - image->sty + 1;
            if ((unsigned int)data.m_height < g_victorTgaRows)
                g_victorTgaRows = data.m_height;
            g_victorTgaColumns = image->endx - image->stx + 1;
            if ((unsigned int)data.m_width < g_victorTgaColumns)
                g_victorTgaColumns = data.m_width;
            status = victorTgaCheck(&data, image);
            if (!status) {
                _llseek(g_victorTgaFile, g_victorTgaDataOffset, 0);
                status = victorTgaReadPixels(image, &data);
            }
            _lclose(g_victorTgaFile);
        }
    }
    LeaveCriticalSection(&g_victorLock6.m_section);
    if (!status) {
        if (image->palette)
            image->colors = loadtgapalette(filename, image->palette);
        else
            image->colors = 0;
        image->imgtype &= ~1;
        if (!image->colors)
            victorInitializeGrayscalePalette(image);
        if (image->hBitmap)
            victorUploadPalette(image);
    }
    return status;
}

// repfiles98 0x40ff20 (exported): the colour map of a colour-mapped file,
// at most 256 entries; returns their count. Retail bug: a file without a
// colour map closes a handle it never opened.
int __stdcall loadtgapalette(const char* filename, RGBQUAD* palette)
{
    VictorTgaData data;
    OFSTRUCT file;
    HFILE handle;
    int count;
    if (!g_victorLock6.m_initialized) {
        InitializeCriticalSection(&g_victorLock6.m_section);
        g_victorLock6.m_initialized = 1;
    }
    EnterCriticalSection(&g_victorLock6.m_section);
    count = victorTgaReadInfo(filename, &data);
    if (!count) {
        if ((data.m_imageType & 7) == 1 && data.m_colorMapType) {
            unsigned int size;
            unsigned char* colors;
            if (g_victorTgaPaletteLength > 256)
                g_victorTgaPaletteLength = 256;
            count = g_victorTgaPaletteLength;
            handle = OpenFile(filename, &file, OF_SHARE_DENY_WRITE);
            _llseek(handle, g_victorTgaPaletteOffset, 0);
            size = (g_victorTgaPaletteDepth + 7) / 8 * g_victorTgaPaletteLength;
            colors = (unsigned char*)(malloc(size));
            if (colors) {
                _lread(handle, colors, size);
                victorTgaConvertPalette(colors, palette);
                free(colors);
            }
        } else {
            count = 0;
        }
        _lclose(handle);
    }
    LeaveCriticalSection(&g_victorLock6.m_section);
    return count;
}

// repfiles98 0x410030: reads the pixels through a 128 KB buffer, unpacking
// run-length rows, into the bottom-up DIB from the bottom or (origin bit
// 1) from the top.
static int __stdcall victorTgaReadPixels(imgdes* image, VictorTgaData* data)
{
    int consumed = 0;
    unsigned int end = 0;
    unsigned int filled = 0;
    int compressed = data->m_imageType >= 9;
    int bytesPerPixel = (data->m_depth + 7) / 8;
    unsigned int size = data->m_width * 4 + 0x20000;
    unsigned char* buffer;
    unsigned char* row;
    unsigned char* unpacked;
    VictorTgaConvert convert;
    unsigned int rowBytes;
    unsigned int y;
    int stride;
    unsigned int lines;
    unsigned char* destination;
    if (compressed)
        size += bytesPerPixel * data->m_width;
    buffer = (unsigned char*)(malloc(size));
    if (!buffer)
        return -14;
    row = buffer + 0x20000;
    unpacked = buffer + 0x20000 + data->m_width * 4;
    if (bytesPerPixel == 3)
        convert = victorTgaConvert24;
    else if (bytesPerPixel == 2)
        convert = victorTgaConvert16;
    else
        convert = bytesPerPixel == 1 ? victorTgaConvert8 : victorTgaConvert32;
    rowBytes = (bytesPerPixel == 1 ? 1 : 3) * g_victorTgaColumns;
    y = image->endy;
    stride = image->buffwidth;
    lines = data->m_height;
    if (data->m_origin & 2) {
        y = image->sty;
        stride = -(int)image->buffwidth;
        lines = g_victorTgaRows;
    }
    destination = image->ibuff + image->stx * 3
        + image->buffwidth * (image->bmh->biHeight - y - 1);
    while (lines) {
        if (end <= (unsigned int)consumed) {
            filled -= consumed;
            if ((int)filled < 0)
                filled = 0;
            memcpy(buffer, buffer + consumed, filled);
            filled += _lread(g_victorTgaFile, buffer + filled, 0x20000 - filled);
            if (!filled)
                break;
            end = filled - data->m_width * bytesPerPixel * 2;
            if ((int)end <= 0)
                end = filled;
            consumed = 0;
        }
        if (!compressed) {
            consumed += convert(row, buffer + consumed, data->m_width);
        } else {
            consumed += victorTgaUnpackRow(unpacked, buffer + consumed, data->m_width,
                                           bytesPerPixel);
            convert(row, unpacked, data->m_width);
        }
        if (lines-- <= g_victorTgaRows) {
            memcpy(destination, row, rowBytes);
            destination += stride;
        }
    }
    free(buffer);
    return 0;
}

// repfiles98 0x41029c: accepts uncompressed or run-length colour-mapped,
// TRUE-colour and grey files of 8 to 32 bits read into an image of the
// matching depth.
static int __stdcall victorTgaCheck(VictorTgaData* data, imgdes* image)
{
    int type = data->m_imageType & 7;
    if (type == 2) {
        if (image->bmh->biBitCount != 24)
            return -26;
    } else if (image->bmh->biBitCount != 8) {
        return -26;
    }
    if (type >= 1 && type <= 3 && !data->m_interleave
        && (data->m_depth == 8 || data->m_depth == 16 || data->m_depth == 24
            || data->m_depth == 32)
        && (unsigned int)data->m_width < 0x8000
        && (unsigned int)data->m_height < 0x8000)
        return 0;
    return -25;
}

// repfiles98 0x41031c: reads the header and the TGA 2.0 footer; a file of
// an unknown type must carry the footer's signature.
static int __stdcall victorTgaReadInfo(const char* filename, VictorTgaData* data)
{
    VictorTgaHeader header;
    char footer[18];
    OFSTRUCT file;
    HFILE handle = OpenFile(filename, &file, OF_SHARE_DENY_WRITE);
    long offset;
    if (handle < 0)
        return -4;
    memset(data, 0, sizeof(*data));
    _lread(handle, &header, sizeof(header));
    _llseek(handle, -18, 2);
    _lread(handle, footer, sizeof(footer));
    _lclose(handle);
    if ((header.m_imageType < 1 || header.m_imageType > 11)
        && memcmp(footer, g_victorTgaSignature, 16))
        return -25;
    data->m_idLength = header.m_idLength;
    data->m_colorMapType = header.m_colorMapType;
    data->m_imageType = header.m_imageType;
    g_victorTgaPaletteLength = header.m_paletteLength;
    data->m_paletteDepth = header.m_paletteDepth;
    g_victorTgaPaletteDepth = data->m_paletteDepth;
    data->m_xOrigin = header.m_xOrigin;
    data->m_yOrigin = header.m_yOrigin;
    data->m_width = header.m_width;
    data->m_height = header.m_height;
    data->m_depth = header.m_depth;
    data->m_alphaBits = header.m_descriptor & 0xf;
    data->m_origin = header.m_descriptor >> 4;
    data->m_interleave = header.m_descriptor & 0xc0;
    data->m_bitsPerPixel = header.m_depth == 8 ? 8 : 24;
    offset = data->m_idLength + 18;
    g_victorTgaDataOffset = offset;
    if (data->m_colorMapType) {
        g_victorTgaDataOffset = (g_victorTgaPaletteDepth + 7) / 8 * g_victorTgaPaletteLength + offset;
        g_victorTgaPaletteOffset = offset;
    } else {
        g_victorTgaPaletteOffset = 0;
    }
    return 0;
}

// repfiles98 0x410494: unpacks run-length packets into a row of pixels; a
// packet that crosses the row's end is rewritten in the buffer, shortened,
// for the next row. Returns the bytes read.
static int __stdcall victorTgaUnpackRow(unsigned char* destination, unsigned char* source,
                                        int count, int bytesPerPixel)
{
    unsigned char* start = source;
    unsigned char rest;
    if (count > 0) {
        do {
            unsigned int packet = *source++;
            int pixels = (packet & 0x7f) + 1;
            count -= pixels;
            if (count < 0) {
                pixels += count;
                rest = (unsigned char)((packet & 0x80) | (-1 - count));
            }
            if (packet & 0x80) {
                for (; pixels > 0; --pixels) {
                    memcpy(destination, source, bytesPerPixel);
                    destination += bytesPerPixel;
                }
                if (count >= 0) {
                    source += bytesPerPixel;
                    continue;
                }
            } else {
                memcpy(destination, source, pixels * bytesPerPixel);
                destination += pixels * bytesPerPixel;
                source += pixels * bytesPerPixel;
                if (count >= 0)
                    continue;
            }
            *--source = rest;
        } while (count > 0);
    }
    return source - start;
}

// repfiles98 0x41054c: 32-bit BGRA, the alpha dropped.
static int __stdcall victorTgaConvert32(unsigned char* destination, unsigned char* source, int count)
{
    unsigned char* start = source;
    while (count-- > 0) {
        memcpy(destination, source, 3);
        destination += 3;
        source += 4;
    }
    return source - start;
}

// repfiles98 0x410584
static int __stdcall victorTgaConvert8(unsigned char* destination, unsigned char* source, int count)
{
    memcpy(destination, source, count);
    return count;
}

// repfiles98 0x4105a8: 15-bit BGR words widened to bytes.
static int __stdcall victorTgaConvert16(unsigned char* destination, unsigned char* source, int count)
{
    unsigned char* start = source;
    while (count-- > 0) {
        unsigned long value = *(unsigned long*)source;
        *destination++ = (unsigned char)(value << 3);
        *destination++ = (unsigned char)((value >> 2) & 0xf8);
        *destination++ = (unsigned char)((value >> 7) & 0xf8);
        source += 2;
    }
    return source - start;
}

// repfiles98 0x4105f0
static int __stdcall victorTgaConvert24(unsigned char* destination, unsigned char* source, int count)
{
    memcpy(destination, source, count * 3);
    return count * 3;
}

// repfiles98 0x410614: the colour map's entries into the palette.
static void __stdcall victorTgaConvertPalette(unsigned char* colors, RGBQUAD* palette)
{
    VictorTgaConvert convert;
    unsigned char* triples;
    unsigned char* triple;
    int i;
    memset(palette, 0, g_victorTgaPaletteLength * sizeof(RGBQUAD));
    if (g_victorTgaPaletteDepth == 24)
        convert = victorTgaConvert24;
    else
        convert = g_victorTgaPaletteDepth == 32 ? victorTgaConvert32 : victorTgaConvert16;
    triples = (unsigned char*)(malloc(g_victorTgaPaletteLength * 3));
    if (!triples)
        return;
    convert(triples, colors, g_victorTgaPaletteLength);
    triple = triples;
    for (i = 0; i < g_victorTgaPaletteLength; ++i) {
        palette->rgbBlue = *triple++;
        palette->rgbGreen = *triple++;
        palette->rgbRed = *triple++;
        ++palette;
    }
    free(triples);
}

// repfiles98 0x4106b8 (exported): writes a 24-bit image area as a TGA
// file, run-length encoded when asked, with the TGA 2.0 footer. A failed
// file is deleted. repfiles98 writes the footer from a 26-byte record (the
// two zero offsets and the signature); retail's member holds the 18-byte
// signature alone, so the record is put together here.
int __stdcall savetga(const char* filename, imgdes* image, int compress)
{
    OFSTRUCT file;
    char footer[26];
    int status = victorValidateImage(image);
    if (status)
        return status;
    if (image->bmh->biBitCount != 24)
        return -26;
    if (!g_victorLock6.m_initialized) {
        InitializeCriticalSection(&g_victorLock6.m_section);
        g_victorLock6.m_initialized = 1;
    }
    EnterCriticalSection(&g_victorLock6.m_section);
    g_victorTgaFile = OpenFile(filename, &file, OF_CREATE | OF_SHARE_EXCLUSIVE);
    if (g_victorTgaFile < 0) {
        status = -10;
    } else {
        g_victorTgaColumns = image->endx - image->stx + 1;
        g_victorTgaRows = image->endy - image->sty + 1;
        victorTgaWriteHeader(g_victorTgaRows, g_victorTgaColumns, compress);
        status = victorTgaWritePixels(image, compress);
        if (!status) {
            memset(footer, 0, 8);
            memcpy(footer + 8, g_victorTgaSignature, sizeof(g_victorTgaSignature));
            if (_lwrite(g_victorTgaFile, footer, sizeof(footer)) != sizeof(footer))
                status = -3;
        }
        _lclose(g_victorTgaFile);
        if (status)
            OpenFile(filename, &file, OF_DELETE);
    }
    LeaveCriticalSection(&g_victorLock6.m_section);
    return status;
}

// repfiles98 0x4107c8: writes the rows from the bottom of the area up
// through a 128 KB buffer.
static int __stdcall victorTgaWritePixels(imgdes* image, int compress)
{
    int bytesPerPixel = image->bmh->biBitCount >> 3;
    int status = 0;
    unsigned int used = 0;
    unsigned int rowBytes = g_victorTgaColumns * 3;
    unsigned int limit = 0x20000 - rowBytes;
    unsigned int size = 0x20000;
    unsigned char* buffer;
    unsigned char* row;
    unsigned char* pixels;
    if (compress)
        size = g_victorTgaColumns * 9 / 2 + 0x20000;
    buffer = (unsigned char*)(malloc(size));
    if (!buffer)
        return -14;
    row = buffer + 0x20000;
    pixels = image->ibuff + image->stx * 3
        + image->buffwidth * (image->bmh->biHeight - image->endy - 1);
    while (g_victorTgaRows--) {
        if (limit <= used) {
            if (_lwrite(g_victorTgaFile, (char*)buffer, used) != used)
                goto failed;
            used = 0;
        }
        if (!compress) {
            memcpy(buffer + used, pixels, g_victorTgaColumns * 3);
        } else {
            memcpy(row, pixels, g_victorTgaColumns * 3);
            rowBytes = victorTgaPackRow(buffer + used, row, g_victorTgaColumns, bytesPerPixel);
        }
        pixels += image->buffwidth;
        used += rowBytes;
    }
    if (_lwrite(g_victorTgaFile, (char*)buffer, used) != used)
failed:
        status = -3;
    free(buffer);
    return status;
}

// repfiles98 0x410958: the header with the software name as image ID.
static void __stdcall victorTgaWriteHeader(int height, int width, int compress)
{
    unsigned char header[64];
    memset(header, 0, sizeof(header));
    header[0] = 46;
    header[2] = compress ? 10 : 2;
    *(short*)(header + 12) = (short)width;
    *(short*)(header + 14) = (short)height;
    header[16] = 24;
    lstrcpyA((char*)(header + 18), g_victorSoftwareName);
    _lwrite(g_victorTgaFile, (char*)header, sizeof(header));
}

// repfiles98 0x4109c0: packs a row as run-length packets of at most 128
// pixels; runs of one and two pixels stay in literal packets.
static int __stdcall victorTgaPackRow(unsigned char* destination, unsigned char* source,
                                      int count, int bytesPerPixel)
{
    unsigned char runs[132];
    unsigned char* start = destination;
    while (count) {
        int chunk = count < 0x80 ? count : 0x80;
        int literal;
        int i;
        unsigned int run;
        victorTgaCountRuns(source, runs, chunk, bytesPerPixel);
        literal = 0;
        i = 0;
        run = runs[0];
        while (run) {
            if (run == 1) {
                ++literal;
                if (runs[i + 1] == 1) {
                    ++literal;
                    i += 2;
                    run = runs[i];
                    continue;
                }
                if (runs[i + 1] == 2 && runs[i + 2] == 1) {
                    literal += 2;
                    i += 2;
                    run = runs[i];
                    continue;
                }
                *destination++ = (unsigned char)(literal - 1);
                memcpy(destination, source, bytesPerPixel * literal);
                destination += bytesPerPixel * literal;
                source += bytesPerPixel * literal;
                literal = 0;
            } else {
                if (literal) {
                    *destination++ = (unsigned char)(literal - 1);
                    memcpy(destination, source, bytesPerPixel * literal);
                    destination += bytesPerPixel * literal;
                    source += bytesPerPixel * literal;
                    literal = 0;
                }
                *destination++ = (unsigned char)(run + 0x7f);
                memcpy(destination, source, bytesPerPixel);
                destination += bytesPerPixel;
                source += bytesPerPixel * run;
            }
            ++i;
            run = runs[i];
        }
        if (literal) {
            *destination++ = (unsigned char)(literal - 1);
            memcpy(destination, source, bytesPerPixel * literal);
            destination += bytesPerPixel * literal;
            source += bytesPerPixel * literal;
        }
        count -= chunk;
    }
    return destination - start;
}

// repfiles98 0x410b78 (exported)
int __stdcall tgainfo(const char* filename, VictorTgaData* data)
{
    int status;
    if (!g_victorLock6.m_initialized) {
        InitializeCriticalSection(&g_victorLock6.m_section);
        g_victorLock6.m_initialized = 1;
    }
    EnterCriticalSection(&g_victorLock6.m_section);
    status = victorTgaReadInfo(filename, data);
    LeaveCriticalSection(&g_victorLock6.m_section);
    return status;
}

// repfiles98 0x410bc0
VA(0x006046e0, 0x1f)  // g_victorModuleCleanups[2]; external Victor library
VA_AT(h3maped, 0x004fcf20, 0x1f)
VA_AT(h3ccmped, 0x00463c80, 0x1f)
void __cdecl victorDestroyLock6(void)
{
    if (g_victorLock6.m_initialized) {
        DeleteCriticalSection(&g_victorLock6.m_section);
        g_victorLock6.m_initialized = 0;
    }
}

// repfiles98 0x410be0: the lengths of the runs of equal pixels, ended by
// a zero.
static void __stdcall victorTgaCountRuns(unsigned char* source, unsigned char* runs, int count,
                                         int bytesPerPixel)
{
    int run = 1;
    unsigned char* previous = source;
    source += bytesPerPixel;
    while (--count) {
        unsigned char* current = source;
        source += bytesPerPixel;
        if (!memcmp(current, previous, bytesPerPixel)) {
            ++run;
        } else {
            *runs++ = (unsigned char)run;
            previous = current;
            run = 1;
        }
    }
    *(int*)runs = run;
}

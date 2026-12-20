// Victor TGA input and output.
//
// Evidence: Complete keeps the data and lock cleanup. The 1997
// repfiles98.dll keeps the helpers at 0x40fdd0..0x410c4c.
#include "va.h"

#include <stdlib.h>
#include <string.h>

#include "victor.h"

// Evidence: Victor 4.11 VICDEFS.H names the public image description.
typedef struct {
    int IDfieldchars;
    unsigned width, length;
    int ColorMapType;
    int ImageType;
    int ColorMapEntryBits;
    int Xorigin, Yorigin;
    int BPerPix;
    int ABPerPix;
    int ScreenOrigin;
    int Interleave;
    int vbitcount;
} TgaData;

// The 18-byte TGA file header and 26-byte TGA 2.0 footer.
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

typedef struct VictorTgaFooter {
    unsigned long m_extensionOffset;
    unsigned long m_developerOffset;
    char m_signature[18];
} VictorTgaFooter;
#pragma pack(pop)

// Converts pixels of the file's depth to BGR triples; returns the bytes
// read.
typedef int (*VictorTgaConvert)(unsigned char* destination,
                                unsigned char* source, int count);

// The footer omits both optional areas.
//
// Evidence: SoD 0x73ef3e passes the entire record at 0x8186c8 to _lwrite.
// The signature starts eight bytes in.
DATA(0x0068d738) VictorTgaFooter g_victorTgaFooter = { 0, 0, "TRUEVISION-XFILE." };
DATA(0x0068d754) const char* g_victorSoftwareName =
    DATA_COMPGEN(0x0068d758, victorImageText, "Victor Image");

DATA(0x006ab100) static VIC_CRITICAL_SECTION g_victorLock6 = { 0 };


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

int _export WINAPI loadtgapalette(const char* fname, RGBQUAD* paltab);
static int ReadTga(imgdes* image, TgaData* data);
static int check_targa(TgaData* data, imgdes* image);
static int victorTgaReadInfo(const char* filename, TgaData* data);
static int tgaunpackpels(unsigned char* destination, unsigned char* source,
                         int count, int bytesPerPixel);
static int expand32(unsigned char* destination, unsigned char* source, int count);
static int victorTgaConvert8(unsigned char* destination, unsigned char* source, int count);
static int expand15(unsigned char* destination, unsigned char* source, int count);
static int expand24(unsigned char* destination, unsigned char* source, int count);
static void victorTgaConvertPalette(unsigned char* colors, RGBQUAD* palette);
static int WriteTga(imgdes* image, int compress);
static void write_tga_hdr(int height, int width, int compress);
static int tgapackpels(unsigned char* destination, unsigned char* source,
                       int count, int bytesPerPixel);
static void calc_freq(unsigned char* source, unsigned char* runs, int count,
                      int bytesPerPixel);

// Reads a TGA file into the image area and its palette, if any, into the
// image's palette.
//
// Evidence: repfiles98 0x40fdd0 (exported).
OD_ADDRESS(0x0073e2b0, 0x4e3)
int _export WINAPI loadtga(const char* fname, imgdes* desimg)
{
    TgaData data;
    OFSTRUCT file;
    int status = checkrange_(desimg);
    if (!status) {
        ENTER_CRITICAL_SECTION(g_victorLock6);
        status = victorTgaReadInfo(fname, &data);
        if (!status) {
            g_victorTgaFile = OpenFile(fname, &file, OF_SHARE_DENY_WRITE);
            if (g_victorTgaFile < 0) {
                status = BAD_OPN;
            } else {
                g_victorTgaRows = CALC_HEIGHT(desimg);
                if (g_victorTgaRows > data.length)
                    g_victorTgaRows = data.length;
                g_victorTgaColumns = CALC_WIDTH(desimg);
                if (g_victorTgaColumns > data.width)
                    g_victorTgaColumns = data.width;
                status = check_targa(&data, desimg);
                if (!status) {
                    _llseek(g_victorTgaFile, g_victorTgaDataOffset, 0);
                    status = ReadTga(desimg, &data);
                }
                _lclose(g_victorTgaFile);
            }
        }
        LEAVE_CRITICAL_SECTION(g_victorLock6);
        if (!status) {
            desimg->colors = desimg->palette ? loadtgapalette(fname, desimg->palette) : 0;
            desimg->imgtype &= ~IMGTYPE_GRAYSCALE;
            if (!desimg->colors)
                CreateDefaultPalette_(desimg);
            if (desimg->hBitmap)
                updatebitmapcolortable(desimg);
        }
    }
    return status;
}

// The file origin determines which row arrives first. For bottom-origin
// input, skip excess rows before copying the top of a tall image.
//
//     origin & 2    first DIB row    step in memory
//         0             endy          +buffwidth
//         2             sty           -buffwidth
static int ReadTga(imgdes* image, TgaData* data)
{
    int margin;
    unsigned int bytes;
    int consumed = 0;
    unsigned int end = 0;
    unsigned int filled = 0;
    int compressed = data->ImageType >= 9;
    int bytesPerPixel = (data->BPerPix + 7) / 8;
    unsigned int size = data->width * 4 + 0x20000;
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
        size += bytesPerPixel * data->width;
    buffer = (unsigned char*)(malloc(size));
    if (!buffer)
        return BAD_MEM;
    row = buffer + 0x20000;
    unpacked = buffer + 0x20000 + data->width * 4;
    if (bytesPerPixel == 3)
        convert = expand24;
    else if (bytesPerPixel == 2)
        convert = expand15;
    else
        convert = bytesPerPixel == 1 ? victorTgaConvert8 : expand32;
    rowBytes = (bytesPerPixel == 1 ? 1 : 3) * g_victorTgaColumns;
    y = image->endy;
    stride = image->buffwidth;
    lines = data->length;
    if (data->ScreenOrigin & 2) {
        y = image->sty;
        stride = -(int)image->buffwidth;
        lines = g_victorTgaRows;
    }
    // Retail bug: Even eight-bit images use three bytes per pixel here.
    destination = image->ibuff + image->stx * 3
        + image->buffwidth * (image->bmh->biHeight - y - 1);
    while (lines) {
        if ((unsigned int)consumed >= end) {
            filled = (int)(filled - consumed) < 0 ? 0 : filled - consumed;
            memcpy(buffer, buffer + consumed, filled);
            bytes = _lread(g_victorTgaFile, buffer + filled, 0x20000 - filled) + filled;
            filled = bytes;
            if (!bytes)
                break;
            margin = filled - data->width * bytesPerPixel * 2;
            end = margin <= 0 ? filled : margin;
            consumed = 0;
        }
        if (!compressed) {
            consumed += convert(row, buffer + consumed, data->width);
        } else {
            consumed += tgaunpackpels(unpacked, buffer + consumed, data->width,
                                      bytesPerPixel);
            convert(row, unpacked, data->width);
        }
        if (lines-- <= g_victorTgaRows) {
            memcpy(destination, row, rowBytes);
            destination += stride;
        }
    }
    free(buffer);
    return 0;
}

// Unpack one row of pixels. If a packet crosses the row boundary, shorten it
// in the buffer for the next row. Return the number of bytes read.
//
// Evidence: repfiles98 0x410494.
static int tgaunpackpels(unsigned char* destination, unsigned char* source,
                         int count, int bytesPerPixel)
{
    unsigned char* start = source;
    int rest;
    if (count > 0) {
        do {
            unsigned int packet = *source++;
            int pixels = (packet & 0x7f) + 1;
            count -= pixels;
            if (count < 0) {
                pixels += count;
                rest = (packet & 0x80) | (-1 - count);
            }
            if (packet & 0x80) {
                for (; pixels > 0; --pixels) {
                    memcpy(destination, source, bytesPerPixel);
                    destination += bytesPerPixel;
                }
                if (count >= 0)
                    source += bytesPerPixel;
                else
                    *--source = (unsigned char)rest;
            } else {
                pixels *= bytesPerPixel;
                memcpy(destination, source, pixels);
                destination += pixels;
                source += pixels;
                if (count < 0)
                    *--source = (unsigned char)rest;
            }
        } while (count > 0);
    }
    return source - start;
}

// 15-bit BGR words widened to bytes.
//
// Evidence: repfiles98 0x4105a8.
OD_ADDRESS(0x0073e7a0, 0x46)
static int expand15(unsigned char* destination, unsigned char* source, int count)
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

// Evidence: repfiles98 0x4105f0.
OD_ADDRESS(0x0073e7f0, 0x24)
static int expand24(unsigned char* destination, unsigned char* source, int count)
{
    memcpy(destination, source, count * 3);
    return count * 3;
}

// Evidence: repfiles98 0x410584.
OD_ADDRESS(0x0073e820, 0x21)
static int victorTgaConvert8(unsigned char* destination, unsigned char* source, int count)
{
    memcpy(destination, source, count);
    return count;
}

// 32-bit BGRA, the alpha dropped.
//
// Evidence: repfiles98 0x41054c.
OD_ADDRESS(0x0073e850, 0x3c)
static int expand32(unsigned char* destination, unsigned char* source, int count)
{
    unsigned char* start = source;
    while (count-- > 0) {
        memcpy(destination, source, 3);
        destination += 3;
        source += 4;
    }
    return source - start;
}

// The colour map's entries into the palette.
//
// Evidence: repfiles98 0x410614.
static void victorTgaConvertPalette(unsigned char* colors, RGBQUAD* palette)
{
    VictorTgaConvert convert;
    unsigned char* triples;
    unsigned char* triple;
    int i;
    memset(palette, 0, g_victorTgaPaletteLength * sizeof(RGBQUAD));
    if (g_victorTgaPaletteDepth == 24)
        convert = expand24;
    else
        convert = g_victorTgaPaletteDepth == 32 ? expand32 : expand15;
    triples = (unsigned char*)(malloc(g_victorTgaPaletteLength * 3));
    triple = triples;
    if (!triples)
        return;
    convert(triples, colors, g_victorTgaPaletteLength);
    for (i = 0; i < g_victorTgaPaletteLength; ++i) {
        palette->rgbBlue = *triple++;
        palette->rgbGreen = *triple++;
        palette->rgbRed = *triple++;
        ++palette;
    }
    free(triples);
}

// Read up to 256 color map entries.
//
// Retail bug: A file without a color map closes an uninitialized handle.
OD_ADDRESS(0x0073e890, 0x1ba)
int _export WINAPI loadtgapalette(const char* fname, RGBQUAD* paltab)
{
    TgaData data;
    OFSTRUCT file;
    HFILE handle;
    int count;
    ENTER_CRITICAL_SECTION(g_victorLock6);
    count = victorTgaReadInfo(fname, &data);
    if (!count) {
        if ((data.ImageType & 7) == 1 && data.ColorMapType) {
            unsigned int size;
            unsigned char* colors;
            if (g_victorTgaPaletteLength > 256)
                g_victorTgaPaletteLength = 256;
            count = g_victorTgaPaletteLength;
            handle = OpenFile(fname, &file, OF_SHARE_DENY_WRITE);
            _llseek(handle, g_victorTgaPaletteOffset, 0);
            size = (g_victorTgaPaletteDepth + 7) / 8 * g_victorTgaPaletteLength;
            colors = (unsigned char*)(malloc(size));
            if (colors) {
                _lread(handle, colors, size);
                victorTgaConvertPalette(colors, paltab);
                free(colors);
            }
        } else {
            count = 0;
        }
        _lclose(handle);
    }
    LEAVE_CRITICAL_SECTION(g_victorLock6);
    return count;
}

// Write a 24-bit image area, optionally run-length encoded, with the TGA 2.0
// footer. Delete the partial file on failure.
//
// Evidence: repfiles98 0x4106b8 (exported). repfiles98 0x41e778 has the same
// footer. The range check guards the body in the 4.11 DLL (0x4103bc) and SoD
// (0x73ea67), with its result kept through the common exit.
OD_ADDRESS(0x0073ea50, 0x54b)
int _export WINAPI savetga(const char* fname, imgdes* srcimg, int cmp)
{
    OFSTRUCT file;
    int status = checkrange_(srcimg);
    if (!status) {
        if (srcimg->bmh->biBitCount != victorTrueColor)
            return BAD_BPP;
        ENTER_CRITICAL_SECTION(g_victorLock6);
        g_victorTgaFile = OpenFile(fname, &file, OF_CREATE | OF_SHARE_EXCLUSIVE);
        if (g_victorTgaFile < 0) {
            status = BAD_CRT;
        } else {
            g_victorTgaColumns = CALC_WIDTH(srcimg);
            g_victorTgaRows = CALC_HEIGHT(srcimg);
            write_tga_hdr(g_victorTgaRows, g_victorTgaColumns, cmp);
            status = WriteTga(srcimg, cmp);
            if (!status) {
                if (_lwrite(g_victorTgaFile, (char*)&g_victorTgaFooter, sizeof(g_victorTgaFooter))
                        != sizeof(g_victorTgaFooter))
                    status = BAD_DSK;
            }
            _lclose(g_victorTgaFile);
            if (status)
                OpenFile(fname, &file, OF_DELETE);
        }
        LEAVE_CRITICAL_SECTION(g_victorLock6);
    }
    return status;
}

// Writes the rows from the bottom of the area up through a 128 KB buffer.
//
// Evidence: repfiles98 0x4107c8.
static int WriteTga(imgdes* image, int compress)
{
    int bytesPerPixel = image->bmh->biBitCount >> 3;
    int status = 0;
    unsigned int used = 0;
    unsigned int limit = 0x20000 - g_victorTgaColumns * 3;
    unsigned int rowBytes = g_victorTgaColumns * 3;
    unsigned int size = 0x20000;
    unsigned char* buffer;
    unsigned char* row;
    unsigned char* pixels;
    if (compress)
        size = g_victorTgaColumns * 9 / 2 + 0x20000;
    buffer = (unsigned char*)(malloc(size));
    if (!buffer)
        return BAD_MEM;
    row = buffer + 0x20000;
    pixels = image->ibuff + image->stx * 3
        + image->buffwidth * (image->bmh->biHeight - image->endy - 1);
    while (g_victorTgaRows--) {
        if (used >= limit) {
            if (_lwrite(g_victorTgaFile, (char*)buffer, used) != used) {
                status = BAD_DSK;
                goto done;
            }
            used = 0;
        }
        if (!compress) {
            memcpy(buffer + used, pixels, g_victorTgaColumns * 3);
        } else {
            memcpy(row, pixels, g_victorTgaColumns * 3);
            rowBytes = tgapackpels(buffer + used, row, g_victorTgaColumns, bytesPerPixel);
        }
        pixels += image->buffwidth;
        used += rowBytes;
    }
    if (_lwrite(g_victorTgaFile, (char*)buffer, used) != used)
        status = BAD_DSK;
done:
    free(buffer);
    return status;
}

// The header with the software name as image ID.
//
// Evidence: repfiles98 0x410958.
static void write_tga_hdr(int height, int width, int compress)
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

// Pack up to 128 pixels per packet. A single pixel starts or extends a
// literal packet. A pair between single pixels may join it.
//
// Evidence: repfiles98 0x4109c0. The 4.11 DLL (0x410741, 0x41075a) and SoD
// (0x73ed8f, 0x73edc7) take both lookaheads back to the same run test, as in
// PackBits.
static int tgapackpels(unsigned char* destination, unsigned char* source,
                       int count, int bytesPerPixel)
{
    unsigned char* start = destination;
    unsigned char runs[132];
    int i, run, literal;
    int chunk;
    while (count) {
        chunk = count < 0x80 ? count : 0x80;
        calc_freq(source, runs, chunk, bytesPerPixel);
        literal = 0;
        i = 0;
        while ((run = runs[i]) != 0) {
            if (run == 1) {
                ++literal;
                if (runs[i + 1] == 1) {
                    ++literal;
                    i += 2;
                } else if (runs[i + 1] == 2 && runs[i + 2] == 1) {
                    literal += 2;
                    i += 2;
                } else {
                    *destination++ = (unsigned char)(literal - 1);
                    memcpy(destination, source, bytesPerPixel * literal);
                    destination += bytesPerPixel * literal;
                    source += bytesPerPixel * literal;
                    literal = 0;
                    ++i;
                }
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
                ++i;
            }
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

// The lengths of the runs of equal pixels, ended by a zero.
//
// Evidence: repfiles98 0x410be0.
static void calc_freq(unsigned char* source, unsigned char* runs, int count,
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

// Check for a TGA 2.0 footer. Unknown image types require its signature.
//
// Evidence: repfiles98 0x41031c. SoD 0x73f01f uses the separate 16-character
// string at 0x8186f8.
OD_ADDRESS(0x0073efa0, 0x18a)
static int victorTgaReadInfo(const char* filename, TgaData* data)
{
    VictorTgaHeader header;
    char footer[18];
    OFSTRUCT file;
    HFILE handle = OpenFile(filename, &file, OF_SHARE_DENY_WRITE);
    long offset;
    if (handle < 0)
        return BAD_OPN;
    memset(data, 0, sizeof(*data));
    _lread(handle, &header, sizeof(header));
    _llseek(handle, -18, 2);
    _lread(handle, footer, sizeof(footer));
    _lclose(handle);
    if ((header.m_imageType < 1 || header.m_imageType > 11)
        && memcmp(footer, "TRUEVISION-XFILE", 16))
        return BAD_TGA;
    data->IDfieldchars = header.m_idLength;
    data->ColorMapType = header.m_colorMapType;
    data->ImageType = header.m_imageType;
    g_victorTgaPaletteLength = header.m_paletteLength;
    data->ColorMapEntryBits = header.m_paletteDepth;
    g_victorTgaPaletteDepth = data->ColorMapEntryBits;
    data->Xorigin = header.m_xOrigin;
    data->Yorigin = header.m_yOrigin;
    data->width = header.m_width;
    data->length = header.m_height;
    data->BPerPix = header.m_depth;
    data->ABPerPix = header.m_descriptor & 0xf;
    data->ScreenOrigin = header.m_descriptor >> 4;
    data->Interleave = header.m_descriptor & 0xc0;
    data->vbitcount = header.m_depth == 8 ? 8 : 24;
    offset = data->IDfieldchars + 18;
    g_victorTgaDataOffset = offset;
    if (data->ColorMapType)
        g_victorTgaDataOffset = (g_victorTgaPaletteDepth + 7) / 8 * g_victorTgaPaletteLength + offset;
    g_victorTgaPaletteOffset = data->ColorMapType ? offset : 0;
    return 0;
}

// Match the destination depth to the image type. Interleaved rows
// are unsupported.
static int check_targa(TgaData* data, imgdes* image)
{
    int type = data->ImageType & 7;
    if (type == 2) {
        if (image->bmh->biBitCount != victorTrueColor)
            return BAD_BPP;
    } else if (image->bmh->biBitCount != victorIndexedColor) {
        return BAD_BPP;
    }
    if (type >= 1 && type <= 3 && !data->Interleave
        && (data->BPerPix == 8 || data->BPerPix == 16 || data->BPerPix == 24
            || data->BPerPix == 32)
        && data->width < 0x8000
        && data->length < 0x8000)
        return 0;
    return BAD_TGA;
}

// Evidence: repfiles98 0x410b78 (exported).
OD_ADDRESS(0x0073f130, 0x4f)
int _export WINAPI tgainfo(const char* fname, TgaData* tdat)
{
    int status;
    ENTER_CRITICAL_SECTION(g_victorLock6);
    status = victorTgaReadInfo(fname, tdat);
    LEAVE_CRITICAL_SECTION(g_victorLock6);
    return status;
}

// Evidence: repfiles98 0x410bc0.
VA(0x006046e0, 0x1f)  // g_victorModuleCleanups[2]; external Victor library
VA_AT(h3maped, 0x004fcf20, 0x1f)
VA_AT(h3ccmped, 0x00463c80, 0x1f)
OD_ADDRESS(0x0073f180, 0x1f)
void __cdecl victorDestroyLock6(void)
{
    if (g_victorLock6.initialized) {
        DeleteCriticalSection(&g_victorLock6.cs);
        g_victorLock6.initialized = 0;
    }
}

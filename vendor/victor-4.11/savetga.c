// Reconstructed Victor TGA module (Catenary Systems): lock 6 of the
// library's cleanup table (docs/vc6/victor-library.md, "The cleanup table
// and the lock members"). Retail links its data and its lock cleanup only:
// nothing in the images reads or writes TGA files, so /OPT:REF drops every
// other function below (VC5's /O2 implies /Gy). The bodies are
// reconstructed from the 1997 Victor build `repfiles98.dll` (addresses
// below), where the module stands as one group (0x40fdd0..0x410c4c). Its
// state is .bss (not claimed). Internal names are
// ours where VICDEFS.H gives none.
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

// Neither optional area is written. SoD 0x73ef3e passes the entire
// record at 0x8186c8 to _lwrite. The signature starts eight bytes in.
DATA(0x0068d738) VictorTgaFooter g_victorTgaFooter = { 0, 0, "TRUEVISION-XFILE." };
DATA(0x0068d754) const char* g_victorSoftwareName =
    DATA_COMPGEN(0x0068d758, victorImageText, "Victor Image");

// The module's lock and its cleanup, entry 2 of g_victorModuleCleanups:
// the table pulls this member through it (docs/vc6/victor-library.md).
// Retail places the lock in this member's .bss, behind the uninitialized
// statics (an explicit zero, see VIC_CRITICAL_SECTION in victor.h).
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
static int victorTgaReadPixels(imgdes* image, VictorTgaData* data);
static int victorTgaCheck(VictorTgaData* data, imgdes* image);
static int victorTgaReadInfo(const char* filename, VictorTgaData* data);
static int victorTgaUnpackRow(unsigned char* destination, unsigned char* source,
                              int count, int bytesPerPixel);
static int victorTgaConvert32(unsigned char* destination, unsigned char* source, int count);
static int victorTgaConvert8(unsigned char* destination, unsigned char* source, int count);
static int victorTgaConvert16(unsigned char* destination, unsigned char* source, int count);
static int victorTgaConvert24(unsigned char* destination, unsigned char* source, int count);
static void victorTgaConvertPalette(unsigned char* colors, RGBQUAD* palette);
static int victorTgaWritePixels(imgdes* image, int compress);
static void victorTgaWriteHeader(int height, int width, int compress);
static int victorTgaPackRow(unsigned char* destination, unsigned char* source,
                            int count, int bytesPerPixel);
static void victorTgaCountRuns(unsigned char* source, unsigned char* runs, int count,
                               int bytesPerPixel);

// repfiles98 0x40fdd0 (exported): reads a TGA file into the image area
// and its palette, if any, into the image's palette.
OD_ADDRESS(0x0073e2b0, 0x4e3)
int _export WINAPI loadtga(const char* fname, imgdes* desimg)
{
    VictorTgaData data;
    OFSTRUCT file;
    int status = checkrange_(desimg);
    if (status)
        return status;
    ENTER_CRITICAL_SECTION(g_victorLock6);
    status = victorTgaReadInfo(fname, &data);
    if (!status) {
        g_victorTgaFile = OpenFile(fname, &file, OF_SHARE_DENY_WRITE);
        if (g_victorTgaFile < 0) {
            status = -4;
        } else {
            g_victorTgaRows = desimg->endy - desimg->sty + 1;
            if ((unsigned int)data.m_height < g_victorTgaRows)
                g_victorTgaRows = data.m_height;
            g_victorTgaColumns = desimg->endx - desimg->stx + 1;
            if ((unsigned int)data.m_width < g_victorTgaColumns)
                g_victorTgaColumns = data.m_width;
            status = victorTgaCheck(&data, desimg);
            if (!status) {
                _llseek(g_victorTgaFile, g_victorTgaDataOffset, 0);
                status = victorTgaReadPixels(desimg, &data);
            }
            _lclose(g_victorTgaFile);
        }
    }
    LEAVE_CRITICAL_SECTION(g_victorLock6);
    if (!status) {
        if (desimg->palette)
            desimg->colors = loadtgapalette(fname, desimg->palette);
        else
            desimg->colors = 0;
        desimg->imgtype &= ~1;
        if (!desimg->colors)
            CreateDefaultPalette_(desimg);
        if (desimg->hBitmap)
            updatebitmapcolortable(desimg);
    }
    return status;
}

// repfiles98 0x410030: reads the pixels through a 128 KB buffer, unpacking
// run-length rows, into the bottom-up DIB from the bottom or (origin bit
// 1) from the top.
static int victorTgaReadPixels(imgdes* image, VictorTgaData* data)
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

// repfiles98 0x410494: unpacks run-length packets into a row of pixels; a
// packet that crosses the row's end is rewritten in the buffer, shortened,
// for the next row. Returns the bytes read.
static int victorTgaUnpackRow(unsigned char* destination, unsigned char* source,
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

// repfiles98 0x4105a8: 15-bit BGR words widened to bytes.
OD_ADDRESS(0x0073e7a0, 0x46)
static int victorTgaConvert16(unsigned char* destination, unsigned char* source, int count)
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
OD_ADDRESS(0x0073e7f0, 0x24)
static int victorTgaConvert24(unsigned char* destination, unsigned char* source, int count)
{
    memcpy(destination, source, count * 3);
    return count * 3;
}

// repfiles98 0x410584
OD_ADDRESS(0x0073e820, 0x21)
static int victorTgaConvert8(unsigned char* destination, unsigned char* source, int count)
{
    memcpy(destination, source, count);
    return count;
}

// repfiles98 0x41054c: 32-bit BGRA, the alpha dropped.
OD_ADDRESS(0x0073e850, 0x3c)
static int victorTgaConvert32(unsigned char* destination, unsigned char* source, int count)
{
    unsigned char* start = source;
    while (count-- > 0) {
        memcpy(destination, source, 3);
        destination += 3;
        source += 4;
    }
    return source - start;
}

// repfiles98 0x410614: the colour map's entries into the palette.
static void victorTgaConvertPalette(unsigned char* colors, RGBQUAD* palette)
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

// repfiles98 0x40ff20 (exported): the colour map of a colour-mapped file,
// at most 256 entries; returns their count. Retail bug: a file without a
// colour map closes a handle it never opened.
OD_ADDRESS(0x0073e890, 0x1ba)
int _export WINAPI loadtgapalette(const char* fname, RGBQUAD* paltab)
{
    VictorTgaData data;
    OFSTRUCT file;
    HFILE handle;
    int count;
    ENTER_CRITICAL_SECTION(g_victorLock6);
    count = victorTgaReadInfo(fname, &data);
    if (!count) {
        if ((data.m_imageType & 7) == 1 && data.m_colorMapType) {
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

// repfiles98 0x4106b8 (exported): writes a 24-bit image area as a TGA
// file, run-length encoded when asked, with the TGA 2.0 footer. A failed
// file is deleted. repfiles98 0x41e778 has the same footer.
// The range check guards the body in the 4.11 DLL (0x4103bc) and
// SoD (0x73ea67), with its result kept through the common exit.
OD_ADDRESS(0x0073ea50, 0x54b)
int _export WINAPI savetga(const char* fname, imgdes* srcimg, int cmp)
{
    OFSTRUCT file;
    int status = checkrange_(srcimg);
    if (!status) {
        if (srcimg->bmh->biBitCount != 24)
            return -26;
        ENTER_CRITICAL_SECTION(g_victorLock6);
        g_victorTgaFile = OpenFile(fname, &file, OF_CREATE | OF_SHARE_EXCLUSIVE);
        if (g_victorTgaFile < 0) {
            status = -10;
        } else {
            g_victorTgaColumns = srcimg->endx - srcimg->stx + 1;
            g_victorTgaRows = srcimg->endy - srcimg->sty + 1;
            victorTgaWriteHeader(g_victorTgaRows, g_victorTgaColumns, cmp);
            status = victorTgaWritePixels(srcimg, cmp);
            if (!status) {
                if (_lwrite(g_victorTgaFile, (char*)&g_victorTgaFooter, sizeof(g_victorTgaFooter))
                        != sizeof(g_victorTgaFooter))
                    status = -3;
            }
            _lclose(g_victorTgaFile);
            if (status)
                OpenFile(fname, &file, OF_DELETE);
        }
        LEAVE_CRITICAL_SECTION(g_victorLock6);
    }
    return status;
}

// repfiles98 0x4107c8: writes the rows from the bottom of the area up
// through a 128 KB buffer.
static int victorTgaWritePixels(imgdes* image, int compress)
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
        return -14;
    row = buffer + 0x20000;
    pixels = image->ibuff + image->stx * 3
        + image->buffwidth * (image->bmh->biHeight - image->endy - 1);
    while (g_victorTgaRows--) {
        if (used >= limit) {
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
static void victorTgaWriteHeader(int height, int width, int compress)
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
// pixels. A single pixel either starts a literal packet or extends
// one. It can absorb a pair when another single follows the pair.
// The 4.11 DLL (0x410741, 0x41075a) and SoD (0x73ed8f, 0x73edc7)
// take both lookaheads back to the same run test. A separate literal
// writer as in the BMP encoder changes the expanded body. The second
// literal copy still differs in its spill and stack slots.
static int victorTgaPackRow(unsigned char* destination, unsigned char* source,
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
        while ((run = runs[i]) != 0) {
            if (run == 1) {
                ++literal;
                if (runs[i + 1] == 1) {
                    ++literal;
                    i += 2;
                    continue;
                }
                if (runs[i + 1] == 2 && runs[i + 2] == 1) {
                    literal += 2;
                    i += 2;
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

// repfiles98 0x410be0: the lengths of the runs of equal pixels, ended by
// a zero.
static void victorTgaCountRuns(unsigned char* source, unsigned char* runs, int count,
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

// repfiles98 0x41031c: reads the header and the TGA 2.0 footer; a file of
// an unknown type must carry the footer's signature. SoD 0x73f01f
// uses the separate 16-character string at 0x8186f8.
OD_ADDRESS(0x0073efa0, 0x18a)
static int victorTgaReadInfo(const char* filename, VictorTgaData* data)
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
        && memcmp(footer, "TRUEVISION-XFILE", 16))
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
    if (data->m_colorMapType)
        g_victorTgaDataOffset = (g_victorTgaPaletteDepth + 7) / 8 * g_victorTgaPaletteLength + offset;
    g_victorTgaPaletteOffset = data->m_colorMapType ? offset : 0;
    return 0;
}

// repfiles98 0x41029c: accepts uncompressed or run-length colour-mapped,
// TRUE-colour and grey files of 8 to 32 bits read into an image of the
// matching depth.
static int victorTgaCheck(VictorTgaData* data, imgdes* image)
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

// repfiles98 0x410b78 (exported)
OD_ADDRESS(0x0073f130, 0x4f)
int _export WINAPI tgainfo(const char* fname, VictorTgaData* tdat)
{
    int status;
    ENTER_CRITICAL_SECTION(g_victorLock6);
    status = victorTgaReadInfo(fname, tdat);
    LEAVE_CRITICAL_SECTION(g_victorLock6);
    return status;
}

// repfiles98 0x410bc0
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

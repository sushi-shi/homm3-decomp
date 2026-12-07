// Reconstructed Victor BMP module (Catenary Systems): lock 7 of the
// library's cleanup table (docs/vc6/victor-library.md, "The cleanup table
// and the lock members"). Retail links its data and its lock cleanup only:
// nothing in the images reads or writes BMP files through Victor, so
// /OPT:REF drops every other function below (VC5's /O2 implies /Gy). The
// bodies are reconstructed from the 1997 Victor build `repfiles98.dll`
// (addresses below), where the module stands as one group
// (0x408ce4..0x409cc8). Its state is .bss (not claimed). The original
// source and object names are unknown; internal names are ours.
#include "va.h"

#include <stdlib.h>
#include <string.h>

#include "victor.h"

// The read buffer's extra rows per pixel layout (1-bit, 4-bit, 8-bit,
// 24-bit, RLE4, RLE8): room for the unpacked row. repfiles98 keeps the
// table at 0x41e274, the member's only .data, directly behind its lock.
DATA(0x0068d768) unsigned char g_victorBmpRowFactors[8] = { 0, 2, 0, 0, 2, 1, 0, 0 };

// The module's lock and its cleanup, entry 1 of g_victorModuleCleanups:
// the table pulls this member through it (docs/vc6/victor-library.md).
// Retail places the lock in this member's .bss, behind the uninitialized
// statics (an explicit zero, see VictorLock in victor.h).
DATA(0x006ab140) static VictorLock g_victorLock7 = { 0 };


// The module's state, shared by one call at a time under the lock: the
// open file, the rows and columns to transfer, the offsets of the pixels
// and the colour table, the colour count and whether the file has a
// Windows (not OS/2) header.
static HFILE g_victorBmpFile;
static unsigned int g_victorBmpRows;
static unsigned int g_victorBmpColumns;
static long g_victorBmpDataOffset;
static long g_victorBmpPaletteOffset;
static int g_victorBmpColors;
static int g_victorBmpWindowsHeader;

int __stdcall loadbmppalette(const char* filename, RGBQUAD* palette);
static int __stdcall victorBmpReadPixels(imgdes* image, BITMAPINFOHEADER* header);
static int __stdcall victorBmpCheck(imgdes* image, BITMAPINFOHEADER* header);
static int __stdcall victorBmpReadInfo(const char* filename, BITMAPINFOHEADER* header);
static int __stdcall victorBmpUnpackRle8(unsigned char* destination, unsigned char* source, int count);
static int __stdcall victorBmpUnpackRle4(unsigned char* destination, unsigned char* source, int count);
static void __stdcall victorBmpUnpack4(unsigned char* destination, unsigned char* source, int count);
static int __stdcall victorBmpPackRle8(unsigned char* destination, unsigned char* source, int count);
static int __stdcall victorBmpPackLiteral(int count, unsigned char* destination, unsigned char* source);
static void __stdcall victorBmpCountRuns(unsigned char* source, unsigned char* runs, int count);
static int __stdcall victorBmpConvertPalette(unsigned char* colors, RGBQUAD* palette, int count);
static int __stdcall victorBmpWritePixels(imgdes* image, int compress);
static int __stdcall victorBmpWritePalette(imgdes* image, int* colors);

// repfiles98 0x408ce4 (exported): reads a BMP file into the image area and
// its colour table into the image's palette.
int __stdcall loadbmp(const char* filename, imgdes* image)
{
    BITMAPINFOHEADER header;
    OFSTRUCT file;
    int status = victorValidateBitmap(image);
    if (status)
        return status;
    if (!g_victorLock7.m_initialized) {
        InitializeCriticalSection(&g_victorLock7.m_section);
        g_victorLock7.m_initialized = 1;
    }
    EnterCriticalSection(&g_victorLock7.m_section);
    status = victorBmpReadInfo(filename, &header);
    if (!status) {
        g_victorBmpFile = OpenFile(filename, &file, OF_SHARE_DENY_WRITE);
        if (g_victorBmpFile < 0) {
            status = -4;
        } else {
            g_victorBmpRows = image->endy - image->sty + 1;
            if ((unsigned int)header.biHeight < g_victorBmpRows)
                g_victorBmpRows = header.biHeight;
            g_victorBmpColumns = image->endx - image->stx + 1;
            if ((unsigned int)header.biWidth < g_victorBmpColumns)
                g_victorBmpColumns = header.biWidth;
            status = victorBmpCheck(image, &header);
            if (!status) {
                _llseek(g_victorBmpFile, g_victorBmpDataOffset, 0);
                status = victorBmpReadPixels(image, &header);
            }
            _lclose(g_victorBmpFile);
        }
    }
    LeaveCriticalSection(&g_victorLock7.m_section);
    if (!status) {
        if (image->palette)
            image->colors = loadbmppalette(filename, image->palette);
        else
            image->colors = 0;
        image->imgtype &= ~1;
        if (image->hBitmap)
            victorUploadPalette(image);
    }
    return status;
}

// repfiles98 0x408e24 (exported): the colour table, Windows (RGBQUAD) or
// OS/2 (RGBTRIPLE); returns its count, zero for a 24-bit file.
int __stdcall loadbmppalette(const char* filename, RGBQUAD* palette)
{
    BITMAPINFOHEADER header;
    OFSTRUCT file;
    int status;
    if (!g_victorLock7.m_initialized) {
        InitializeCriticalSection(&g_victorLock7.m_section);
        g_victorLock7.m_initialized = 1;
    }
    EnterCriticalSection(&g_victorLock7.m_section);
    status = victorBmpReadInfo(filename, &header);
    if (!status) {
        if (header.biBitCount == 24) {
            status = 0;
        } else {
            unsigned int size;
            unsigned char* colors;
            g_victorBmpFile = OpenFile(filename, &file, OF_SHARE_DENY_WRITE);
            _llseek(g_victorBmpFile, g_victorBmpPaletteOffset, 0);
            size = (g_victorBmpWindowsHeader ? 4 : 3) * g_victorBmpColors;
            colors = (unsigned char*)(malloc(size));
            if (!colors) {
                status = -14;
            } else {
                _lread(g_victorBmpFile, colors, size);
                status = victorBmpConvertPalette(colors, palette, g_victorBmpColors);
                free(colors);
            }
            _lclose(g_victorBmpFile);
        }
    }
    LeaveCriticalSection(&g_victorLock7.m_section);
    return status;
}

// repfiles98 0x408f1c: reads the rows bottom-up through a 96 KB buffer,
// unpacking 4-bit and run-length rows, into the area's rows.
static int __stdcall victorBmpReadPixels(imgdes* image, BITMAPINFOHEADER* header)
{
    unsigned int consumed = 0;
    int status = 0;
    unsigned int end = 0;
    unsigned int filled = 0;
    int layout;
    unsigned int bits;
    unsigned int lineBytes;
    unsigned char* buffer;
    unsigned char* row;
    unsigned char* destination;
    unsigned int copy;
    unsigned int lines;
    int inArea;
    if (header->biBitCount == 8)
        layout = header->biCompression ? 6 : 3;
    else if (header->biBitCount == 4)
        layout = header->biCompression ? 5 : 2;
    else if (header->biBitCount == 24)
        layout = 4;
    else
        layout = 1;
    bits = header->biBitCount;
    lineBytes = ((header->biWidth * bits + 31) & ~0x18) >> 3;
    if (bits == 4)
        bits = 8;
    buffer = (unsigned char*)(malloc(g_victorBmpRowFactors[layout - 1] * lineBytes + 0x18004));
    if (!buffer)
        return -14;
    row = buffer + 0x18000;
    destination = image->ibuff + ((image->stx * bits) >> 3)
        + image->buffwidth * (image->bmh->biHeight - image->endy - 1);
    copy = (image->bmh->biBitCount >> 3) * g_victorBmpColumns;
    lines = header->biHeight;
    inArea = 0;
    while (lines) {
        int length;
        if (consumed >= end) {
            unsigned int reserve;
            filled -= consumed;
            if ((int)filled < 0)
                filled = 0;
            memcpy(buffer, buffer + consumed, filled);
            filled += _lread(g_victorBmpFile, buffer + filled, 0x18000 - filled);
            if (!filled)
                break;
            reserve = lineBytes;
            if (header->biBitCount <= 8)
                reserve += lineBytes;
            end = filled - reserve;
            if ((int)end <= 0)
                end = filled;
            consumed = 0;
        }
        if (lines-- <= g_victorBmpRows)
            inArea = 1;
        switch (layout) {
        case 1:
            if (inArea)
                victorInsertBits(destination, buffer + consumed, image->stx, g_victorBmpColumns);
            consumed += lineBytes;
            break;
        case 2:
            victorBmpUnpack4(row, buffer + consumed, copy);
            if (inArea)
                memcpy(destination, row, copy);
            consumed += lineBytes;
            break;
        case 3:
            if (inArea)
                memcpy(destination, buffer + consumed, copy);
            consumed += lineBytes;
            break;
        case 4:
            if (inArea)
                memcpy(destination, buffer + consumed, copy);
            consumed += lineBytes;
            break;
        case 5:
        case 6:
            if (layout == 5)
                length = victorBmpUnpackRle4(row, buffer + consumed, lineBytes * 2);
            else
                length = victorBmpUnpackRle8(row, buffer + consumed, lineBytes);
            if (length < 0 && length != -100) {
                if (length == -9)
                    status = -9;
                goto done;
            }
            if (inArea)
                memcpy(destination, row, copy);
            consumed += length;
            break;
        }
        if (inArea)
            destination += image->buffwidth;
    }
done:
    free(buffer);
    return status;
}

// repfiles98 0x40926c: a 4-bit file may be read into an 8-bit image; RLE
// compression must match the depth.
static int __stdcall victorBmpCheck(imgdes* image, BITMAPINFOHEADER* header)
{
    unsigned int imageBits = image->bmh->biBitCount;
    unsigned short bits = header->biBitCount;
    if (bits != imageBits && (unsigned int)bits * 2 != imageBits)
        return -26;
    if ((header->biCompression == BI_RLE8 && bits != 8)
        || (header->biCompression == BI_RLE4 && bits != 4))
        return -9;
    return 0;
}

// repfiles98 0x4092c4: the file and bitmap headers (an OS/2 core header
// widened), with the defaults filled in.
static int __stdcall victorBmpReadInfo(const char* filename, BITMAPINFOHEADER* header)
{
    BITMAPFILEHEADER fileHeader;
    BITMAPINFOHEADER information;
    OFSTRUCT file;
    int status = 0;
    HFILE handle = OpenFile(filename, &file, OF_SHARE_DENY_WRITE);
    if (handle < 0)
        return -4;
    _lread(handle, &fileHeader, sizeof(fileHeader));
    if (fileHeader.bfType != 0x4d42) {
        status = -27;
    } else {
        g_victorBmpDataOffset = fileHeader.bfOffBits;
        if (_lread(handle, &information, sizeof(information)) != sizeof(information)) {
            status = -27;
        } else {
            memset(header, 0, sizeof(*header));
            if (information.biSize > sizeof(BITMAPCOREHEADER)) {
                g_victorBmpWindowsHeader = 1;
                memcpy(header, &information, sizeof(*header));
            } else {
                BITMAPCOREHEADER* core = (BITMAPCOREHEADER*)(&information);
                g_victorBmpWindowsHeader = 0;
                header->biSize = sizeof(BITMAPINFOHEADER);
                header->biWidth = core->bcWidth;
                header->biHeight = core->bcHeight;
                header->biPlanes = core->bcPlanes;
                header->biBitCount = core->bcBitCount;
                header->biCompression = 0;
            }
            if (!header->biClrUsed) {
                if (header->biBitCount == 24)
                    header->biClrUsed = 0;
                else
                    header->biClrUsed = 1 << header->biBitCount;
            }
            if (!header->biClrImportant)
                header->biClrImportant = header->biClrUsed;
            if (!header->biSizeImage)
                header->biSizeImage = (header->biBitCount * header->biWidth + 31) / 32
                    * header->biHeight * 4;
            g_victorBmpPaletteOffset = information.biSize + 14;
            g_victorBmpColors = header->biClrUsed;
        }
    }
    _lclose(handle);
    return status;
}

// repfiles98 0x409438: unpacks one RLE8 row; returns the bytes read, -100
// at the end of the bitmap, -9 for a delta or a malformed row. An absolute
// run past the row's end copies the (negative) overshoot as its length.
static int __stdcall victorBmpUnpackRle8(unsigned char* destination, unsigned char* source, int count)
{
    unsigned char* start = source;
    while (count >= 0) {
        int length = *source++;
        if (length) {
            count -= length;
            if (count < 0)
                length += count;
            memset(destination, *source, length);
            ++source;
        } else {
            length = *source++;
            if (length >= 3) {
                count -= length;
                if (count < 0)
                    length = count;
                memcpy(destination, source, length);
                source += length;
                if ((unsigned long)source & 1)
                    ++source;
            } else if (!length) {
                return source - start;
            } else if (length == 1) {
                return -100;
            } else if (length == 2) {
                break;
            }
        }
        destination += length;
    }
    return -9;
}

// repfiles98 0x4094fc: unpacks one RLE4 row into one pixel per byte. An
// encoded run past the row's end takes the (negative) overshoot as its
// length.
static int __stdcall victorBmpUnpackRle4(unsigned char* destination, unsigned char* source, int count)
{
    unsigned char* start = source;
    unsigned char pair[2];
    while (count >= 0) {
        int length = *source++;
        if (length) {
            int i;
            pair[0] = (unsigned char)(*source >> 4);
            pair[1] = (unsigned char)(*source & 0xf);
            ++source;
            count -= length;
            if (count < 0)
                length = count;
            for (i = 0; i < length; ++i)
                *destination++ = pair[i & 1];
        } else {
            length = *source++;
            if (length >= 3) {
                int i;
                count -= length;
                if (count < 0)
                    length += count;
                for (i = 0; i < length; ++i) {
                    if (!(i & 1))
                        *destination = (unsigned char)(*source++ >> 4);
                    else
                        *destination = (unsigned char)(source[-1] & 0xf);
                    ++destination;
                }
                if ((unsigned long)source & 1)
                    ++source;
            } else if (!length) {
                return source - start;
            } else if (length == 1) {
                return -100;
            } else if (length == 2) {
                break;
            }
        }
    }
    return -9;
}

// repfiles98 0x4095d0: 4-bit pixels to one per byte.
static void __stdcall victorBmpUnpack4(unsigned char* destination, unsigned char* source, int count)
{
    int i;
    for (i = 0; i < count; ++i) {
        unsigned char value = *source;
        if (!(i & 1)) {
            *destination = (unsigned char)(value >> 4);
        } else {
            ++source;
            *destination = (unsigned char)(value & 0xf);
        }
        ++destination;
    }
}

// repfiles98 0x409608: packs one row as RLE8 in chunks of at most 255
// pixels, ended by an end-of-line code; single pixels pair into literals.
static int __stdcall victorBmpPackRle8(unsigned char* destination, unsigned char* source, int count)
{
    unsigned char runs[260];
    unsigned char* start = destination;
    while (count > 0) {
        int chunk = count < 0xff ? count : 0xff;
        int literal;
        int i;
        unsigned int run;
        victorBmpCountRuns(source, runs, chunk);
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
                destination += victorBmpPackLiteral(literal, destination, source);
                source += literal;
                literal = 0;
            } else {
                if (literal) {
                    destination += victorBmpPackLiteral(literal, destination, source);
                    source += literal;
                    literal = 0;
                }
                *destination++ = (unsigned char)run;
                *destination++ = *source;
                source += run;
            }
            ++i;
            run = runs[i];
        }
        if (literal) {
            destination += victorBmpPackLiteral(literal, destination, source);
            source += literal;
        }
        count -= chunk;
    }
    *(int*)destination = 0;
    return destination + 2 - start;
}

// repfiles98 0x409700: an absolute run (padded to a word), or encoded runs
// of one when shorter than three.
static int __stdcall victorBmpPackLiteral(int count, unsigned char* destination, unsigned char* source)
{
    unsigned char* start = destination;
    if (count >= 3) {
        *destination++ = 0;
        *destination++ = (unsigned char)count;
        memcpy(destination, source, count);
        destination += count;
        if (count & 1)
            *destination++ = 0;
        return destination - start;
    }
    while (count--) {
        *destination++ = 1;
        *destination++ = *source++;
    }
    return destination - start;
}

// repfiles98 0x409768: the lengths of the runs of equal bytes, ended by a
// zero.
static void __stdcall victorBmpCountRuns(unsigned char* source, unsigned char* runs, int count)
{
    int run = 1;
    unsigned char previous = *source++;
    while (--count) {
        unsigned char value = *source++;
        if (value == previous) {
            ++run;
        } else {
            *runs++ = (unsigned char)run;
            previous = value;
            run = 1;
        }
    }
    *(int*)runs = run;
}

// repfiles98 0x4097b0: the colour table into the palette (at most 256).
static int __stdcall victorBmpConvertPalette(unsigned char* colors, RGBQUAD* palette, int count)
{
    unsigned char* to;
    int i;
    if (count > 256)
        count = 256;
    memset(palette, 0, count * sizeof(RGBQUAD));
    to = (unsigned char*)palette;
    if (g_victorBmpWindowsHeader == 1) {
        int i;
        for (i = count; i > 0; --i) {
            to[2] = colors[2];
            to[1] = colors[1];
            to[0] = colors[0];
            colors += 4;
            to += 4;
        }
        return count;
    }
    for (i = count; i > 0; --i) {
        to[2] = colors[2];
        to[1] = colors[1];
        to[0] = colors[0];
        colors += 3;
        to += 4;
    }
    return count;
}

// repfiles98 0x409840 (exported): writes the image area as a BMP file,
// RLE8 when asked (8-bit images only). A failed file is deleted.
int __stdcall savebmp(const char* filename, imgdes* image, int compress)
{
    int colors;
    BITMAPFILEHEADER fileHeader;
    BITMAPINFOHEADER header;
    OFSTRUCT file;
    int status = victorValidateBitmap(image);
    if (status)
        return status;
    if (!g_victorLock7.m_initialized) {
        InitializeCriticalSection(&g_victorLock7.m_section);
        g_victorLock7.m_initialized = 1;
    }
    EnterCriticalSection(&g_victorLock7.m_section);
    g_victorBmpFile = OpenFile(filename, &file, OF_CREATE | OF_SHARE_EXCLUSIVE);
    if (g_victorBmpFile < 0) {
        status = -10;
    } else {
        g_victorBmpColumns = image->endx - image->stx + 1;
        g_victorBmpRows = image->endy - image->sty + 1;
        if (compress && image->bmh->biBitCount != 8) {
            status = -9;
        } else {
            _llseek(g_victorBmpFile, sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER), 0);
            status = victorBmpWritePalette(image, &colors);
            if (!status) {
                status = victorBmpWritePixels(image, compress);
                if (!status) {
                    memset(&fileHeader, 0, sizeof(fileHeader));
                    memset(&header, 0, sizeof(header));
                    header.biSize = sizeof(header);
                    header.biWidth = g_victorBmpColumns;
                    header.biHeight = g_victorBmpRows;
                    header.biPlanes = 1;
                    header.biBitCount = image->bmh->biBitCount;
                    header.biCompression = compress ? BI_RLE8 : BI_RGB;
                    header.biClrImportant = colors;
                    header.biClrUsed = colors;
                    fileHeader.bfOffBits = colors * 4 + 0x36;
                    fileHeader.bfType = 0x4d42;
                    fileHeader.bfSize = _llseek(g_victorBmpFile, 0, 1);
                    header.biSizeImage = fileHeader.bfSize - fileHeader.bfOffBits;
                    _llseek(g_victorBmpFile, 0, 0);
                    _lwrite(g_victorBmpFile, (char*)(&fileHeader), sizeof(fileHeader));
                    _lwrite(g_victorBmpFile, (char*)(&header), sizeof(header));
                }
            }
        }
        _lclose(g_victorBmpFile);
        if (status)
            OpenFile(filename, &file, OF_DELETE);
    }
    LeaveCriticalSection(&g_victorLock7.m_section);
    return status;
}

// repfiles98 0x409a14: writes the rows from the bottom of the area up
// through a 96 KB buffer, RLE8-packed when asked.
static int __stdcall victorBmpWritePixels(imgdes* image, int compress)
{
    unsigned int rows = g_victorBmpRows;
    int status = 0;
    unsigned int used = 0;
    unsigned int bits = image->bmh->biBitCount;
    unsigned int rowBytes = bits >> 3;
    unsigned int limit;
    unsigned int lineBytes;
    unsigned int written;
    unsigned char* buffer;
    unsigned char* row;
    unsigned char* pixels;
    if (bits == 1)
        rowBytes = (g_victorBmpColumns + 7) >> 3;
    else
        rowBytes *= g_victorBmpColumns;
    limit = 0x18000 - rowBytes;
    if (compress)
        limit -= g_victorBmpColumns;
    lineBytes = ((bits * g_victorBmpColumns + 31) & ~0x18) >> 3;
    written = lineBytes;
    buffer = (unsigned char*)(calloc(lineBytes + 0x18004, 1));
    if (!buffer)
        return -14;
    row = buffer + 0x18000;
    pixels = image->ibuff + ((image->stx * bits) >> 3)
        + image->buffwidth * (image->bmh->biHeight - image->endy - 1);
    while (rows--) {
        if (limit <= used) {
            if (_lwrite(g_victorBmpFile, (char*)buffer, used) != used)
                goto failed;
            used = 0;
        }
        if (!compress) {
            if (bits == 1)
                victorExtractBits(row, pixels, image->stx, g_victorBmpColumns);
            else
                memcpy(row, pixels, rowBytes);
            memcpy(buffer + used, row, lineBytes);
        } else {
            memcpy(row, pixels, rowBytes);
            written = victorBmpPackRle8(buffer + used, row, lineBytes);
        }
        pixels += image->buffwidth;
        used += written;
    }
    if (compress) {
        *(int*)(buffer + used) = 0x100;
        used += 2;
    }
    if (_lwrite(g_victorBmpFile, (char*)buffer, used) != used)
failed:
        status = -3;
    free(buffer);
    return status;
}

// repfiles98 0x409c24: the image's colour table, at most what its header
// describes.
static int __stdcall victorBmpWritePalette(imgdes* image, int* colors)
{
    int count = victorBitmapColors(image->bmh);
    int used = image->colors;
    if (used >= count)
        used = count;
    _lwrite(g_victorBmpFile, (char*)image->palette, used * sizeof(RGBQUAD));
    *colors = used;
    return 0;
}

// repfiles98 0x409c60 (exported)
int __stdcall bmpinfo(const char* filename, BITMAPINFOHEADER* header)
{
    int status;
    if (!g_victorLock7.m_initialized) {
        InitializeCriticalSection(&g_victorLock7.m_section);
        g_victorLock7.m_initialized = 1;
    }
    EnterCriticalSection(&g_victorLock7.m_section);
    status = victorBmpReadInfo(filename, header);
    LeaveCriticalSection(&g_victorLock7.m_section);
    return status;
}

// repfiles98 0x409ca8
VA(0x00604700, 0x1f)  // g_victorModuleCleanups[1]; external Victor library
VA_AT(h3maped, 0x004fcf40, 0x1f)
VA_AT(h3ccmped, 0x00463ca0, 0x1f)
void __cdecl victorDestroyLock7(void)
{
    if (g_victorLock7.m_initialized) {
        DeleteCriticalSection(&g_victorLock7.m_section);
        g_victorLock7.m_initialized = 0;
    }
}

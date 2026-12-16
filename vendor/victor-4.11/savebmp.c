// Reconstructed Victor BMP module (Catenary Systems): lock 7 of the
// library's cleanup table (docs/vc6/victor-library.md, "The cleanup table
// and the lock members"). Retail links its data and its lock cleanup only:
// nothing in the images reads or writes BMP files through Victor, so
// /OPT:REF drops every other function below (VC5's /O2 implies /Gy). The
// bodies are reconstructed from the 1997 Victor build `repfiles98.dll`
// (addresses below), where the module stands as one group
// (0x408ce4..0x409cc8). Its state is .bss (not claimed). Internal names are
// ours where VICDEFS.H gives none.
#include "va.h"

#include <stdlib.h>
#include <string.h>

#include "victor.h"

// Extra rows for the six layouts selected by loadbmp, in order
// (1, 4, 8 and 24 bits, then RLE4 and RLE8).
//
// SoD 3.1 /Od reads this table at 0x81870c. VC5 aligns six bytes to
// four there. Eight entries would put it at 0x818710. The two zeros
// after the six factors at 0x68d768 in Complete are alignment.
DATA(0x0068d768) unsigned char g_victorBmpRowFactors[] = { 0, 2, 0, 0, 2, 1 };

// The module's lock and its cleanup, entry 1 of g_victorModuleCleanups:
// the table pulls this member through it (docs/vc6/victor-library.md).
// Retail places the lock in this member's .bss, behind the uninitialized
// statics (an explicit zero, see VIC_CRITICAL_SECTION in victor.h).
DATA(0x006ab140) static VIC_CRITICAL_SECTION g_victorLock7 = { 0 };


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

int _export WINAPI loadbmppalette(const char* fname, RGBQUAD* paltab);
static int victorBmpReadPixels(imgdes* image, BITMAPINFOHEADER* header);
static int victorBmpCheck(imgdes* image, BITMAPINFOHEADER* header);
static int victorBmpReadInfo(const char* filename, BITMAPINFOHEADER* header);
static int victorBmpUnpackRle8(unsigned char* destination, unsigned char* source, int count);
static int victorBmpUnpackRle4(unsigned char* destination, unsigned char* source, int count);
void victorBmpUnpack4(unsigned char* destination, unsigned char* source, int count);
int victorBmpPackRle8(unsigned char* destination, unsigned char* source, int count);
static int victorBmpPackLiteral(int count, unsigned char* destination,
                                unsigned char* source);
static void victorBmpCountRuns(unsigned char* source, unsigned char* runs, int count);
static int victorBmpConvertPalette(unsigned char* colors, RGBQUAD* palette, int count);
static int victorBmpWritePixels(imgdes* image, int compress);
static int victorBmpWritePalette(imgdes* image, int* colors);

// repfiles98 0x408ce4 (exported): reads a BMP file into the image area and
// its colour table into the image's palette.
OD_ADDRESS(0x0073f1a0, 0x4d4)
int _export WINAPI loadbmp(const char* fname, imgdes* image)
{
    BITMAPINFOHEADER header;
    OFSTRUCT file;
    int status = checkrange1_(image);
    if (status)
        return status;
    ENTER_CRITICAL_SECTION(g_victorLock7);
    status = victorBmpReadInfo(fname, &header);
    if (!status) {
        g_victorBmpFile = OpenFile(fname, &file, OF_SHARE_DENY_WRITE);
        if (g_victorBmpFile < 0) {
            status = -4;
        } else {
            g_victorBmpRows = image->endy - image->sty + 1;
            if (g_victorBmpRows > (unsigned int)header.biHeight)
                g_victorBmpRows = header.biHeight;
            g_victorBmpColumns = image->endx - image->stx + 1;
            if (g_victorBmpColumns > (unsigned int)header.biWidth)
                g_victorBmpColumns = header.biWidth;
            status = victorBmpCheck(image, &header);
            if (!status) {
                _llseek(g_victorBmpFile, g_victorBmpDataOffset, 0);
                status = victorBmpReadPixels(image, &header);
            }
            _lclose(g_victorBmpFile);
        }
    }
    LEAVE_CRITICAL_SECTION(g_victorLock7);
    if (!status) {
        if (image->palette)
            image->colors = loadbmppalette(fname, image->palette);
        else
            image->colors = 0;
        image->imgtype &= ~1;
        if (image->hBitmap)
            updatebitmapcolortable(image);
    }
    return status;
}

// repfiles98 0x408f1c: reads the rows bottom-up through a 96 KB buffer,
// unpacking 4-bit and run-length rows, into the area's rows.
static int victorBmpReadPixels(imgdes* image, BITMAPINFOHEADER* header)
{
    unsigned int consumed = 0;
    int status = 0;
    unsigned int end = 0;
    unsigned int filled = 0;
    int layout;
    int bits;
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
    lineBytes = ((header->biWidth * bits + 31) >> 3) & ~3;
    if (bits == 4)
        bits = 8;
    buffer = (unsigned char*)(malloc(g_victorBmpRowFactors[layout - 1] * lineBytes + 0x18004));
    if (buffer == 0)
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
            filled = _lread(g_victorBmpFile, buffer + filled, 0x18000 - filled) + filled;
            if (filled == 0)
                break;
            reserve = header->biBitCount <= 8 ? lineBytes * 2 : lineBytes;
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
                Store1bppBits_(destination, buffer + consumed, image->stx, g_victorBmpColumns);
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
                    status = length;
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
static int victorBmpCheck(imgdes* image, BITMAPINFOHEADER* header)
{
    unsigned int imageBits = image->bmh->biBitCount;
    unsigned short bits = header->biBitCount;
    if (imageBits != bits && imageBits != (unsigned int)bits * 2)
        return -26;
    if ((header->biCompression == BI_RLE8 && bits != 8)
        || (header->biCompression == BI_RLE4 && bits != 4))
        return -9;
    return 0;
}

// repfiles98 0x409438: unpacks one RLE8 row; returns the bytes read, -100
// at the end of the bitmap, -9 for a delta or a malformed row. An absolute
// run past the row's end copies the (negative) overshoot as its length.
OD_ADDRESS(0x0073f680, 0xd9)
static int victorBmpUnpackRle8(unsigned char* destination, unsigned char* source, int count)
{
    unsigned char* start = source;
    while (count >= 0) {
        int length = *source++;
        if (length != 0) {
            count -= length;
            if (count < 0)
                length += count;
            memset(destination, *source++, length);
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
            } else if (length == 0) {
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

// repfiles98 0x409608: packs one row as RLE8 in chunks of at most 255
// pixels, ended by an end-of-line code. Single pixels pair into literals.
// Both the 4.11 DLL at 0x4095d8 and SoD leave 264 bytes from runs[0]
// to the top of the frame. The final count also terminates the list.
OD_ADDRESS(0x0073f760, 0x21d)
int victorBmpPackRle8(unsigned char* destination, unsigned char* source, int count)
{
    unsigned char* start = destination;
    unsigned char runs[264];
    int i, run, literal;
    int chunk;
    while (count > 0) {
        chunk = count < 0xff ? count : 0xff;
        victorBmpCountRuns(source, runs, chunk);
        literal = 0;
        i = 0;
        while ((run = runs[i]) != 0) {
            if (run == 1) {
                ++literal;
                if (runs[i + 1] == 1) {
                    ++literal;
                    i += 2;
                } else {
                    destination += victorBmpPackLiteral(literal, destination, source);
                    source += literal;
                    literal = 0;
                    ++i;
                }
            } else {
                if (literal) {
                    destination += victorBmpPackLiteral(literal, destination, source);
                    source += literal;
                    literal = 0;
                }
                *destination++ = (unsigned char)run;
                *destination++ = *source;
                source += run;
                ++i;
            }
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
static int victorBmpPackLiteral(int count, unsigned char* destination,
                                unsigned char* source)
{
    unsigned char* start = destination;
    if (count < 3) {
        while (count--) {
            *destination++ = 1;
            *destination++ = *source++;
        }
    } else {
        *destination++ = 0;
        *destination++ = (unsigned char)count;
        memcpy(destination, source, count);
        destination += count;
        if (count & 1)
            *destination++ = 0;
    }
    return destination - start;
}

// repfiles98 0x409768: the lengths of the runs of equal bytes, ended by a
// zero.
static void victorBmpCountRuns(unsigned char* source, unsigned char* runs, int count)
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

// repfiles98 0x4094fc: unpacks one RLE4 row into one pixel per byte. An
// encoded run past the row's end takes the (negative) overshoot as its
// length.
OD_ADDRESS(0x0073f980, 0xcb)
static int victorBmpUnpackRle4(unsigned char* destination, unsigned char* source, int count)
{
    unsigned char* start = source;
    unsigned char pair[2];
    while (count >= 0) {
        int length = *source++;
        if (length != 0) {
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
                for (i = 0; i < length; ++i)
                    *destination++ = (unsigned char)(!(i & 1) ? *source++ >> 4
                                                              : source[-1] & 0xf);
                if ((unsigned long)source & 1)
                    ++source;
            } else if (length == 0) {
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
OD_ADDRESS(0x0073fa50, 0x33)
void victorBmpUnpack4(unsigned char* destination, unsigned char* source, int count)
{
    int i;
    for (i = 0; i < count; ++i)
        *destination++ = (unsigned char)(!(i & 1) ? *source >> 4 : *source++ & 0xf);
}

// repfiles98 0x4097b0: the colour table into the palette (at most 256).
static int victorBmpConvertPalette(unsigned char* colors, RGBQUAD* palette, int count)
{
    int i;
    if (count > 256)
        count = 256;
    memset(palette, 0, count * sizeof(RGBQUAD));
    if (g_victorBmpWindowsHeader == 1) {
        RGBQUAD* quads = (RGBQUAD*)colors;
        for (i = 0; i < count; ++i) {
            palette[i].rgbRed = quads[i].rgbRed;
            palette[i].rgbGreen = quads[i].rgbGreen;
            palette[i].rgbBlue = quads[i].rgbBlue;
        }
    } else {
        RGBTRIPLE* triples = (RGBTRIPLE*)colors;
        for (i = 0; i < count; ++i) {
            palette[i].rgbRed = triples[i].rgbtRed;
            palette[i].rgbGreen = triples[i].rgbtGreen;
            palette[i].rgbBlue = triples[i].rgbtBlue;
        }
    }
    return count;
}


// repfiles98 0x408e24 (exported): the colour table, Windows (RGBQUAD) or
// OS/2 (RGBTRIPLE); returns its count, zero for a 24-bit file.
OD_ADDRESS(0x0073fa90, 0x16f)
int _export WINAPI loadbmppalette(const char* fname, RGBQUAD* paltab)
{
    BITMAPINFOHEADER header;
    OFSTRUCT file;
    int status;
    ENTER_CRITICAL_SECTION(g_victorLock7);
    status = victorBmpReadInfo(fname, &header);
    if (!status) {
        if (header.biBitCount == 24) {
            status = 0;
        } else {
            unsigned int size;
            unsigned char* colors;
            g_victorBmpFile = OpenFile(fname, &file, OF_SHARE_DENY_WRITE);
            _llseek(g_victorBmpFile, g_victorBmpPaletteOffset, 0);
            size = (g_victorBmpWindowsHeader ? 4 : 3) * g_victorBmpColors;
            colors = (unsigned char*)(malloc(size));
            if (!colors) {
                status = -14;
            } else {
                _lread(g_victorBmpFile, colors, size);
                status = victorBmpConvertPalette(colors, paltab, g_victorBmpColors);
                free(colors);
            }
            _lclose(g_victorBmpFile);
        }
    }
    LEAVE_CRITICAL_SECTION(g_victorLock7);
    return status;
}

// repfiles98 0x409840 (exported): writes the image area as a BMP file,
// RLE8 when asked (8-bit images only). A failed file is deleted.
OD_ADDRESS(0x0073fc00, 0x406)
int _export WINAPI savebmp(const char* fname, imgdes* srcimg, int cmp)
{
    int colors;
    BITMAPFILEHEADER fileHeader;
    BITMAPINFOHEADER header;
    OFSTRUCT file;
    int status = checkrange1_(srcimg);
    if (status)
        return status;
    ENTER_CRITICAL_SECTION(g_victorLock7);
    g_victorBmpFile = OpenFile(fname, &file, OF_CREATE | OF_SHARE_EXCLUSIVE);
    if (g_victorBmpFile < 0) {
        status = -10;
    } else {
        g_victorBmpColumns = srcimg->endx - srcimg->stx + 1;
        g_victorBmpRows = srcimg->endy - srcimg->sty + 1;
        if (cmp && srcimg->bmh->biBitCount != 8) {
            status = -9;
        } else {
            _llseek(g_victorBmpFile, sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER), 0);
            status = victorBmpWritePalette(srcimg, &colors);
            if (!status) {
                status = victorBmpWritePixels(srcimg, cmp);
                if (!status) {
                    memset(&fileHeader, 0, sizeof(fileHeader));
                    memset(&header, 0, sizeof(header));
                    header.biSize = sizeof(header);
                    header.biWidth = g_victorBmpColumns;
                    header.biHeight = g_victorBmpRows;
                    header.biPlanes = 1;
                    header.biBitCount = srcimg->bmh->biBitCount;
                    header.biCompression = cmp ? BI_RLE8 : BI_RGB;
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
            OpenFile(fname, &file, OF_DELETE);
    }
    LEAVE_CRITICAL_SECTION(g_victorLock7);
    return status;
}

// repfiles98 0x409a14: writes the rows from the bottom of the area up
// through a 96 KB buffer, RLE8-packed when asked.
static int victorBmpWritePixels(imgdes* image, int compress)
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
        if (used >= limit) {
            if (_lwrite(g_victorBmpFile, (char*)buffer, used) != used) {
                status = -3;
                goto done;
            }
            used = 0;
        }
        if (!compress) {
            if (bits == 1)
                Align1bppBits_(row, pixels, image->stx, g_victorBmpColumns);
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
        status = -3;
done:
    free(buffer);
    return status;
}

// repfiles98 0x409c24: the image's colour table, at most what its header
// describes.
static int victorBmpWritePalette(imgdes* image, int* colors)
{
    int count = calc_DIBcolors_(image->bmh);
    if (image->colors > count)
        *colors = count;
    else
        *colors = image->colors;
    _lwrite(g_victorBmpFile, (char*)image->palette, *colors * sizeof(RGBQUAD));
    return 0;
}

// repfiles98 0x4092c4: the file and bitmap headers (an OS/2 core header
// widened), with the defaults filled in.
OD_ADDRESS(0x00740010, 0x170)
static int victorBmpReadInfo(const char* filename, BITMAPINFOHEADER* header)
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
                header->biClrUsed = header->biBitCount == 24 ? 0 : 1 << header->biBitCount;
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

// repfiles98 0x409c60 (exported)
OD_ADDRESS(0x00740180, 0x4f)
int _export WINAPI bmpinfo(const char* fname, BITMAPINFOHEADER* bdat)
{
    int status;
    ENTER_CRITICAL_SECTION(g_victorLock7);
    status = victorBmpReadInfo(fname, bdat);
    LEAVE_CRITICAL_SECTION(g_victorLock7);
    return status;
}

// repfiles98 0x409ca8
VA(0x00604700, 0x1f)  // g_victorModuleCleanups[1]; external Victor library
VA_AT(h3maped, 0x004fcf40, 0x1f)
VA_AT(h3ccmped, 0x00463ca0, 0x1f)
OD_ADDRESS(0x007401d0, 0x1f)
void __cdecl victorDestroyLock7(void)
{
    if (g_victorLock7.initialized) {
        DeleteCriticalSection(&g_victorLock7.cs);
        g_victorLock7.initialized = 0;
    }
}

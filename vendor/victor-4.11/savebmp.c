// Victor BMP input and output.
//
// Evidence: Complete retains the row factors and lock cleanup. Chinese SoD
// 3.1 retains ten functions. DLL addresses below refer to repfiles98.dll.
// The DOS libraries supply the helper names where the operations agree.
#include "va.h"

#include <stdlib.h>
#include <string.h>

#include "victor.h"

// Extra rows for 1, 4, 8 and 24 bits, RLE4 and RLE8, in that order.
//
// Evidence: Chinese SoD 3.1 reads the six-byte table at 0x81870c. The two bytes
// that follow it in Complete are alignment.
DATA(0x0068d768) static unsigned char g_victorBmpRowFactors[] = { 0, 2, 0, 0, 2, 1 };

// Entry 1 of g_victorModuleCleanups.
DATA(0x006ab140) static VIC_CRITICAL_SECTION g_victorLock7 = { 0 };


// The module's state, shared by one call at a time under the lock: the
// open file, the rows and columns to transfer, the offsets of the pixels
// and the colour table, the colour count and whether the file has a
// Windows or OS/2 header.
//
// Evidence: The 1991 SAVEGIF.C uses Fhandle, Cols and Rows for the same roles.
// VC5 places them in the expected BMP slots. The four BMP-specific
// names are inferred from the file positions and header fields.
static HFILE Fhandle;
static unsigned int Rows;
static unsigned int Cols;
static long g_bmpDataOffset;
static long g_bmpPaletteOffset;
static int g_colorsUsed;
static int g_windowsHeader;

int _export WINAPI loadbmppalette(const char* fname, RGBQUAD* paltab);
static int ReadBmp(imgdes* image, BITMAPINFOHEADER* header);
static int check_bmp(imgdes* image, BITMAPINFOHEADER* header);
static int victorBmpReadInfo(const char* filename, BITMAPINFOHEADER* header);
// Evidence: MSVIC and BCVIC both publish these four helpers. Keeping the two
// decoders external preserves the calls from the two compressed cases.
int bmpdecomp8_(unsigned char* destination, unsigned char* source, int count);
int bmpdecomp4_(unsigned char* destination, unsigned char* source, int count);
void expand4to8_(unsigned char* destination, unsigned char* source, int count);
int bmpcomp8_(unsigned char* destination, unsigned char* source, int count);
static int mixed_rec(int count, unsigned char* destination, unsigned char* source);
static void calc_freq(unsigned char* source, unsigned char* runs, int count);
static int get_pal(unsigned char* colors, RGBQUAD* palette, int count);
static int WriteBmp(imgdes* image, int compress);
static int write_palette_data(imgdes* image, int* colors);

// Reads a BMP file into the image area and its colour table into the image's
// palette.
//
// Evidence: repfiles98 0x408ce4 (exported).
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
        Fhandle = OpenFile(fname, &file, OF_SHARE_DENY_WRITE);
        if (Fhandle < 0) {
            status = BAD_OPN;
        } else {
            Rows = CALC_HEIGHT(image);
            if (Rows > (unsigned int)header.biHeight)
                Rows = header.biHeight;
            Cols = CALC_WIDTH(image);
            if (Cols > (unsigned int)header.biWidth)
                Cols = header.biWidth;
            status = check_bmp(image, &header);
            if (!status) {
                _llseek(Fhandle, g_bmpDataOffset, 0);
                status = ReadBmp(image, &header);
            }
            _lclose(Fhandle);
        }
    }
    LEAVE_CRITICAL_SECTION(g_victorLock7);
    if (!status) {
        image->colors = image->palette ? loadbmppalette(fname, image->palette) : 0;
        image->imgtype &= ~IMGTYPE_GRAYSCALE;
        if (image->hBitmap)
            updatebitmapcolortable(image);
    }
    return status;
}

// Reads the rows bottom-up through a 96 KB buffer, unpacking 4-bit and
// run-length rows, into the area's rows.
//
// Evidence: repfiles98 0x408f1c.
static int ReadBmp(imgdes* image, BITMAPINFOHEADER* header)
{
    int status = 0;
    int layout;
    unsigned int lines;
    unsigned int end = 0;
    unsigned int filled = 0;
    unsigned int lineBytes;
    int bits;
    int remaining;
    int limit;
    unsigned int consumed = 0;
    unsigned char* buffer;
    unsigned char* row;
    unsigned char* destination;
    unsigned int copy;
    int length;
    int inArea;
    if (header->biBitCount == victorIndexedColor)
        layout = header->biCompression ? 6 : 3;
    else if (header->biBitCount == victorFourBitColor)
        layout = header->biCompression ? 5 : 2;
    else if (header->biBitCount == victorTrueColor)
        layout = 4;
    else
        layout = 1;
    // A four-bit row is packed on disk and expanded to one byte per pixel.
    lineBytes = BUFFER_BYTES(header->biWidth * header->biBitCount);
    bits = header->biBitCount;
    if (bits == 4)
        bits = 8;
    buffer = (unsigned char*)malloc(g_victorBmpRowFactors[layout - 1] * lineBytes + 0x18004);
    if (buffer == 0)
        return BAD_MEM;
    row = buffer + 0x18000;
    destination = image->ibuff + ((image->stx * bits) >> 3)
        + image->buffwidth * (image->bmh->biHeight - image->endy - 1);
    copy = (image->bmh->biBitCount >> 3) * Cols;
    lines = header->biHeight;
    inArea = 0;
    if (!lines)
        goto done;
    do {
        if (consumed >= end) {
            unsigned int reserve;
            // Carry any unread bytes into the next buffer refill.
            remaining = (int)(filled - consumed) >= 0 ? filled - consumed : 0;
            memcpy(buffer, buffer + consumed, remaining);
            filled = _lread(Fhandle, buffer + remaining, 0x18000 - remaining) + remaining;
            if (filled == 0)
                break;
            reserve = header->biBitCount <= victorIndexedColor
                ? lineBytes * 2 : lineBytes;
            limit = filled - reserve;
            end = limit <= 0 ? filled : limit;
            consumed = 0;
        }
        if (lines-- <= Rows)
            inArea = 1;
        switch (layout) {
        case 3:
            if (inArea)
                memcpy(destination, buffer + consumed, copy);
            consumed += lineBytes;
            break;
        case 5:
            length = bmpdecomp4_(row, buffer + consumed, lineBytes * 2);
            goto unpacked;
        case 6:
            length = bmpdecomp8_(row, buffer + consumed, lineBytes);
unpacked:
            if (length < 0 && length != -100) {
                if (length == BAD_CMP)
                    status = length;
                goto done;
            }
            if (inArea)
                memcpy(destination, row, copy);
            consumed += length;
            break;
        case 2:
            expand4to8_(row, buffer + consumed, copy);
            if (inArea)
                memcpy(destination, row, copy);
            consumed += lineBytes;
            break;
        case 4:
            if (inArea)
                memcpy(destination, buffer + consumed, copy);
            consumed += lineBytes;
            break;
        case 1:
            if (inArea)
                Store1bppBits_(destination, buffer + consumed, image->stx, Cols);
            consumed += lineBytes;
            break;
        }
        if (inArea)
            destination += image->buffwidth;
    } while (lines);
done:
    free(buffer);
    return status;
}

// Accept a destination of the same or twice the file depth, including 4-bit
// data in an 8-bit image. RLE compression must match the file depth.
//
// Evidence: repfiles98 0x40926c.
static int check_bmp(imgdes* image, BITMAPINFOHEADER* header)
{
    unsigned int imageBits = image->bmh->biBitCount;
    unsigned short bits = header->biBitCount;
    if (imageBits != bits && imageBits != (unsigned int)bits * 2)
        return BAD_BPP;
    if ((header->biCompression == BI_RLE8 && bits != 8)
        || (header->biCompression == BI_RLE4 && bits != 4))
        return BAD_CMP;
    return 0;
}

// Decode one RLE8 row. Return the number of input bytes consumed,
// -100 at the end of the bitmap or -9 on a delta or malformed row.
// Retail bug: An overlong literal passes a negative length to memcpy.
//
// Evidence: repfiles98 0x409438
OD_ADDRESS(0x0073f680, 0xd9)
int bmpdecomp8_(unsigned char* destination, unsigned char* source, int count)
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
    return BAD_CMP;
}

// Pack each row as RLE8 in chunks of up to 255 pixels. End the row with the
// end-of-line code. The last run count also terminates the list.
//
// Evidence: repfiles98 0x409608. The 4.11 DLL at 0x4095d8 and SoD leave 264
// bytes from runs[0] to the top of the frame.
OD_ADDRESS(0x0073f760, 0x21d)
int bmpcomp8_(unsigned char* destination, unsigned char* source, int count)
{
    unsigned char* start = destination;
    unsigned char runs[264];
    int i, run, literal;
    int chunk;
    while (count > 0) {
        chunk = count < 0xff ? count : 0xff;
        calc_freq(source, runs, chunk);
        literal = 0;
        i = 0;
        while ((run = runs[i]) != 0) {
            if (run == 1) {
                ++literal;
                if (runs[i + 1] == 1) {
                    ++literal;
                    i += 2;
                } else {
                    destination += mixed_rec(literal, destination, source);
                    source += literal;
                    literal = 0;
                    ++i;
                }
            } else {
                if (literal) {
                    destination += mixed_rec(literal, destination, source);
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
            destination += mixed_rec(literal, destination, source);
            source += literal;
        }
        count -= chunk;
    }
    *(int*)destination = 0;
    return destination + 2 - start;
}

// Pad literal data to a word. For one or two pixels, write one encoded run
// per pixel instead.
//
// Evidence: repfiles98 0x409700.
static int mixed_rec(int count, unsigned char* destination, unsigned char* source)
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

// The lengths of the runs of equal bytes, ended by a zero.
//
// Evidence: repfiles98 0x409768.
static void calc_freq(unsigned char* source, unsigned char* runs, int count)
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

// Decode one RLE4 row into one byte per pixel.
// Retail bug: An overlong encoded run gets a negative length.
//
// Evidence: repfiles98 0x4094fc
OD_ADDRESS(0x0073f980, 0xcb)
int bmpdecomp4_(unsigned char* destination, unsigned char* source, int count)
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
    return BAD_CMP;
}

// 4-bit pixels to one per byte.
//
// Evidence: repfiles98 0x4095d0.
OD_ADDRESS(0x0073fa50, 0x33)
void expand4to8_(unsigned char* destination, unsigned char* source, int count)
{
    int i;
    for (i = 0; i < count; ++i)
        *destination++ = (unsigned char)(!(i & 1) ? *source >> 4 : *source++ & 0xf);
}

// The colour table into the palette (at most 256).
//
// Evidence: repfiles98 0x4097b0.
static int get_pal(unsigned char* colors, RGBQUAD* palette, int count)
{
    int i;
    if (count > 256)
        count = 256;
    memset(palette, 0, count * sizeof(RGBQUAD));
    if (g_windowsHeader == 1) {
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


// Read the Windows RGBQUAD or OS/2 RGBTRIPLE colour table. Return the entry
// count, zero for a 24-bit file.
//
// Evidence: repfiles98 0x408e24 (exported).
OD_ADDRESS(0x0073fa90, 0x16f)
int _export WINAPI loadbmppalette(const char* fname, RGBQUAD* paltab)
{
    BITMAPINFOHEADER header;
    OFSTRUCT file;
    int status;
    ENTER_CRITICAL_SECTION(g_victorLock7);
    status = victorBmpReadInfo(fname, &header);
    if (!status) {
        if (header.biBitCount == victorTrueColor) {
            status = 0;
        } else {
            unsigned int size;
            unsigned char* colors;
            Fhandle = OpenFile(fname, &file, OF_SHARE_DENY_WRITE);
            _llseek(Fhandle, g_bmpPaletteOffset, 0);
            size = (g_windowsHeader ? 4 : 3) * g_colorsUsed;
            colors = (unsigned char*)(malloc(size));
            if (!colors) {
                status = BAD_MEM;
            } else {
                _lread(Fhandle, colors, size);
                status = get_pal(colors, paltab, g_colorsUsed);
                free(colors);
            }
            _lclose(Fhandle);
        }
    }
    LEAVE_CRITICAL_SECTION(g_victorLock7);
    return status;
}

// Writes the image area as a BMP file, RLE8 when asked (8-bit images only).
// A failed file is deleted.
//
// Evidence: repfiles98 0x409840 (exported).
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
    Fhandle = OpenFile(fname, &file, OF_CREATE | OF_SHARE_EXCLUSIVE);
    if (Fhandle < 0) {
        status = BAD_CRT;
    } else {
        Cols = CALC_WIDTH(srcimg);
        Rows = CALC_HEIGHT(srcimg);
        if (cmp && srcimg->bmh->biBitCount != victorIndexedColor) {
            status = BAD_CMP;
        } else {
            _llseek(Fhandle, sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER), 0);
            status = write_palette_data(srcimg, &colors);
            if (!status) {
                status = WriteBmp(srcimg, cmp);
                if (!status) {
                    memset(&fileHeader, 0, sizeof(fileHeader));
                    memset(&header, 0, sizeof(header));
                    header.biSize = sizeof(header);
                    header.biWidth = Cols;
                    header.biHeight = Rows;
                    header.biPlanes = 1;
                    header.biBitCount = srcimg->bmh->biBitCount;
                    header.biCompression = cmp ? BI_RLE8 : BI_RGB;
                    header.biClrImportant = colors;
                    header.biClrUsed = colors;
                    fileHeader.bfOffBits = colors * 4 + 0x36;
                    fileHeader.bfType = 0x4d42;
                    fileHeader.bfSize = _llseek(Fhandle, 0, 1);
                    header.biSizeImage = fileHeader.bfSize - fileHeader.bfOffBits;
                    _llseek(Fhandle, 0, 0);
                    _lwrite(Fhandle, (char*)(&fileHeader), sizeof(fileHeader));
                    _lwrite(Fhandle, (char*)(&header), sizeof(header));
                }
            }
        }
        _lclose(Fhandle);
        if (status)
            OpenFile(fname, &file, OF_DELETE);
    }
    LEAVE_CRITICAL_SECTION(g_victorLock7);
    return status;
}

// Writes the rows from the bottom of the area up through a 96 KB buffer,
// RLE8-packed when asked.
//
// Evidence: repfiles98 0x409a14.
static int WriteBmp(imgdes* image, int compress)
{
    unsigned int rows = Rows;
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
        rowBytes = (Cols + 7) >> 3;
    else
        rowBytes *= Cols;
    limit = 0x18000 - rowBytes;
    if (compress)
        limit -= Cols;
    lineBytes = BUFFER_BYTES(bits * Cols);
    written = lineBytes;
    buffer = (unsigned char*)(calloc(lineBytes + 0x18004, 1));
    if (!buffer)
        return BAD_MEM;
    row = buffer + 0x18000;
    pixels = image->ibuff + ((image->stx * bits) >> 3)
        + image->buffwidth * (image->bmh->biHeight - image->endy - 1);
    while (rows--) {
        if (used >= limit) {
            if (_lwrite(Fhandle, (char*)buffer, used) != used) {
                status = BAD_DSK;
                goto done;
            }
            used = 0;
        }
        if (!compress) {
            if (bits == 1)
                Align1bppBits_(row, pixels, image->stx, Cols);
            else
                memcpy(row, pixels, rowBytes);
            memcpy(buffer + used, row, lineBytes);
        } else {
            memcpy(row, pixels, rowBytes);
            written = bmpcomp8_(buffer + used, row, lineBytes);
        }
        pixels += image->buffwidth;
        used += written;
    }
    if (compress) {
        *(int*)(buffer + used) = 0x100;
        used += 2;
    }
    if (_lwrite(Fhandle, (char*)buffer, used) != used)
        status = BAD_DSK;
done:
    free(buffer);
    return status;
}

// The image's colour table, at most what its header describes.
//
// Evidence: repfiles98 0x409c24.
static int write_palette_data(imgdes* image, int* colors)
{
    int count = calc_DIBcolors_(image->bmh);
    if (image->colors > count)
        *colors = count;
    else
        *colors = image->colors;
    _lwrite(Fhandle, (char*)image->palette, *colors * sizeof(RGBQUAD));
    return 0;
}

// The file and bitmap headers (an OS/2 core header widened), with the
// defaults filled in.
//
// Evidence: repfiles98 0x4092c4.
OD_ADDRESS(0x00740010, 0x170)
static int victorBmpReadInfo(const char* filename, BITMAPINFOHEADER* header)
{
    BITMAPFILEHEADER fileHeader;
    BITMAPINFOHEADER information;
    OFSTRUCT file;
    int status = 0;
    HFILE handle = OpenFile(filename, &file, OF_SHARE_DENY_WRITE);
    if (handle < 0)
        return BAD_OPN;
    _lread(handle, &fileHeader, sizeof(fileHeader));
    if (fileHeader.bfType != 0x4d42) {
        status = BAD_BMP;
    } else {
        g_bmpDataOffset = fileHeader.bfOffBits;
        if (_lread(handle, &information, sizeof(information)) != sizeof(information)) {
            status = BAD_BMP;
        } else {
            memset(header, 0, sizeof(*header));
            if (information.biSize > sizeof(BITMAPCOREHEADER)) {
                g_windowsHeader = 1;
                memcpy(header, &information, sizeof(*header));
            } else {
                BITMAPCOREHEADER* core = (BITMAPCOREHEADER*)(&information);
                g_windowsHeader = 0;
                header->biSize = sizeof(BITMAPINFOHEADER);
                header->biWidth = core->bcWidth;
                header->biHeight = core->bcHeight;
                header->biPlanes = core->bcPlanes;
                header->biBitCount = core->bcBitCount;
                header->biCompression = 0;
            }
            if (!header->biClrUsed) {
                header->biClrUsed = header->biBitCount == victorTrueColor
                    ? 0 : 1 << header->biBitCount;
            }
            if (!header->biClrImportant)
                header->biClrImportant = header->biClrUsed;
            if (!header->biSizeImage)
                header->biSizeImage = (header->biBitCount * header->biWidth + 31) / 32
                    * header->biHeight * 4;
            g_bmpPaletteOffset = information.biSize + 14;
            g_colorsUsed = header->biClrUsed;
        }
    }
    _lclose(handle);
    return status;
}

// Evidence: repfiles98 0x409c60 (exported).
OD_ADDRESS(0x00740180, 0x4f)
int _export WINAPI bmpinfo(const char* fname, BITMAPINFOHEADER* bdat)
{
    int status;
    ENTER_CRITICAL_SECTION(g_victorLock7);
    status = victorBmpReadInfo(fname, bdat);
    LEAVE_CRITICAL_SECTION(g_victorLock7);
    return status;
}

// Evidence: repfiles98 0x409ca8.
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

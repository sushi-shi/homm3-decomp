// Reconstructed Victor print module (Catenary Systems): lock 3 of the
// library's cleanup table (docs/vc6/victor-library.md, "The cleanup table
// and the lock members"). Retail links its data and its lock cleanup only:
// nothing in the images prints, so /OPT:REF drops every other function
// below (VC5's /O2 implies /Gy). Its .rdata dither matrix and .data
// diffusion taps are read by the halftone helpers in every period DLL. The
// bodies are reconstructed from the 1997 Victor build `repfiles98.dll`
// (addresses below), where the module stands as one group
// (0x406948..0x4074dc). The row kernels use `cld`, string instructions and
// `ror`/`adc` mask steps there (inline assembly); they are written as C
// with the same control flow. The original source and object names are
// unknown; internal names are ours.
#include "va.h"

#include <stdlib.h>
#include <string.h>

#include "victor.h"

// The user's progress and abort callback: called with a count that rises to
// 10, it returns nonzero to abort.
typedef int (__stdcall* VictorPrintCallback)(int progress);

// The page area in device pixels: the caller's rectangle, in thousandths
// of an inch until converted, then its size.
typedef struct VictorPrintArea {
    RECT m_rect;
    int m_width;
    int m_height;
} VictorPrintArea;

// A band of monochrome rows in a memory bitmap, flushed to the printer
// whenever it is full.
typedef struct VictorPrintBand {
    HDC m_dc;
    HBITMAP m_bitmap;
    int m_top;
    int m_rows;
    int m_capacity;
    int m_rowBytes;
    int m_errorStride;
    unsigned char* m_bits;
} VictorPrintBand;

// One error-diffusion tap: its offset from the current pixel (set up per
// page) and its weight as a shift (weights 1, 2, 4 and 8 over 42, the
// Stucki filter).
typedef struct VictorDiffusionTap {
    int m_offset;
    int m_shift;
} VictorDiffusionTap;

// The 8x8 ordered-dither thresholds (a Bayer matrix, times 4).
DATA(0x00643e38) static const unsigned char g_victorDitherMatrix[64] = {
    112, 40, 72, 104, 144, 176, 208, 136, 88, 8, 16, 48, 192, 232, 240, 168,
    56, 24, 0, 80, 160, 224, 248, 200, 96, 64, 32, 120, 128, 216, 184, 152,
    148, 180, 212, 140, 116, 44, 76, 108, 196, 236, 244, 172, 92, 12, 20, 52,
    164, 228, 252, 204, 60, 28, 4, 84, 132, 220, 188, 156, 100, 68, 36, 124
};
// The diffusion taps: three rows of five, of which the first twelve are
// used. Retail carries them with zero offsets.
DATA(0x0068d2d8) static VictorDiffusionTap g_victorDiffusionTaps[15] = {
    { 0, 0 }, { 0, 1 }, { 0, 2 }, { 0, 1 }, { 0, 0 }, { 0, 1 }, { 0, 2 }, { 0, 3 },
    { 0, 2 }, { 0, 1 }, { 0, 2 }, { 0, 3 }, { 0, 0 }, { 0, 0 }, { 0, 0 }
};

// The module's state, shared by one print job at a time under the lock.
static VictorPrintArea g_victorPrintArea;
static int g_victorPrintProgress;
static int g_victorPrintAborted;
static VictorPrintCallback g_victorPrintCallback;

// The module's lock and its cleanup, entry 5 of g_victorModuleCleanups:
// the table pulls this member through it (docs/vc6/victor-library.md).
// Retail places the lock in this member's .bss, behind the uninitialized
// statics (an explicit zero, see VictorLock in victor.h).
DATA(0x006aade0) static VictorLock g_victorLock3 = { 0 };

static int __stdcall victorPrintImage(HWND window, HDC printer, int mode,
                                      imgdes* image, RECT* area, int frameWidth,
                                      int newPage, VictorPrintCallback callback);
static int __stdcall victorPrintStretched(HWND window, HDC printer, imgdes* image,
                                          int frameWidth, int newPage);
static int __stdcall victorPrintHalftone(HWND window, HDC printer, int mode,
                                         imgdes* image, int frameWidth, int newPage);
static void __stdcall victorSetPrintArea(HDC printer, VictorPrintArea* area);
static void __stdcall victorDrawFrame(HDC printer, RECT* rect, int width);
static void __stdcall victorFlushBand(HDC printer, VictorPrintBand* band);
static int __stdcall victorHalftoneImage(int mode, HDC printer, VictorPrintBand* band,
                                         unsigned char* row, unsigned char* bits,
                                         imgdes* image, VictorScaleMap* columns,
                                         VictorScaleMap* rows);
static void __stdcall victorHalftoneRow(int mode, HDC printer, VictorPrintBand* band,
                                        unsigned char* row, unsigned char* bits, int y);

// repfiles98 0x406948 (exported): the printer abort procedure. It reports
// progress to the caller's callback and pumps the message queue.
BOOL CALLBACK VicAbortProc(HDC printer, int error)
{
    MSG message;
    if (g_victorPrintCallback) {
        g_victorPrintAborted = g_victorPrintCallback(g_victorPrintProgress);
        if (g_victorPrintProgress < 10)
            ++g_victorPrintProgress;
    }
    while (PeekMessage(&message, 0, 0, 0, PM_REMOVE)) {
        TranslateMessage(&message);
        DispatchMessage(&message);
    }
    return !g_victorPrintAborted;
}

// repfiles98 0x4069c4: prints the image area as one page.
int __stdcall printimage(HWND window, HDC printer, int mode, imgdes* image,
                         RECT* area, int frameWidth, VictorPrintCallback callback)
{
    return victorPrintImage(window, printer, mode, image, area, frameWidth, 1, callback);
}

// repfiles98 0x4069ec: validates the image and the area (thousandths of an
// inch, converted to device pixels) and prints a palette image through the
// halftone path when a mode is given, everything else through StretchDIBits.
static int __stdcall victorPrintImage(HWND window, HDC printer, int mode,
                                      imgdes* image, RECT* area, int frameWidth,
                                      int newPage, VictorPrintCallback callback)
{
    int status = victorValidateBitmap(image);
    if (status)
        return status;
    if (!g_victorLock3.m_initialized) {
        InitializeCriticalSection(&g_victorLock3.m_section);
        g_victorLock3.m_initialized = 1;
    }
    EnterCriticalSection(&g_victorLock3.m_section);
    CopyRect(&g_victorPrintArea.m_rect, area);
    victorSetPrintArea(printer, &g_victorPrintArea);
    if (g_victorPrintArea.m_width && g_victorPrintArea.m_height
        && (unsigned int)g_victorPrintArea.m_width >= (unsigned int)frameWidth
        && (unsigned int)g_victorPrintArea.m_height >= (unsigned int)frameWidth
        && GetDeviceCaps(printer, HORZRES) >= g_victorPrintArea.m_width + g_victorPrintArea.m_rect.left
        && GetDeviceCaps(printer, VERTRES) >= g_victorPrintArea.m_height + g_victorPrintArea.m_rect.top) {
        g_victorPrintAborted = 0;
        g_victorPrintCallback = callback;
        g_victorPrintProgress = 0;
        if (image->bmh->biBitCount == victorIndexedColor && mode)
            status = victorPrintHalftone(window, printer, mode, image, frameWidth, newPage);
        else
            status = victorPrintStretched(window, printer, image, frameWidth, newPage);
    } else {
        status = -1;
    }
    LeaveCriticalSection(&g_victorLock3.m_section);
    return status;
}

// repfiles98 0x406b20: prints on the current page; the caller starts and
// ends the document.
int __stdcall printimagenoeject(HWND window, HDC printer, int mode, imgdes* image,
                                RECT* area, int frameWidth, VictorPrintCallback callback)
{
    return victorPrintImage(window, printer, mode, image, area, frameWidth, 0, callback);
}

// repfiles98 0x406b48
int __stdcall printimagestartdoc(HDC printer, const char* title)
{
    DOCINFO document;
    memset(&document, 0, sizeof(document));
    document.cbSize = sizeof(document);
    document.lpszDocName = title;
    if (StartDoc(printer, &document) > 0 && StartPage(printer) > 0)
        return 0;
    return -18;
}

// repfiles98 0x406ba0: ends the page and the document, or aborts it.
void __stdcall printimageenddoc(HDC printer, int complete)
{
    if (complete) {
        if (EndPage(printer) > 0)
            EndDoc(printer);
    } else {
        AbortDoc(printer);
    }
}

// repfiles98 0x406bc8: the image stretched onto the area by the printer
// driver, with an optional frame.
static int __stdcall victorPrintStretched(HWND window, HDC printer, imgdes* image,
                                          int frameWidth, int newPage)
{
    char title[80];
    int status;
    int width = image->endx - image->stx + 1;
    int height = image->endy - image->sty + 1;
    SetAbortProc(printer, (ABORTPROC)VicAbortProc);
    if (newPage == 1) {
        GetWindowText(window, title, sizeof(title));
        status = printimagestartdoc(printer, title);
        if (status)
            return status;
    }
    SetStretchBltMode(printer, image->bmh->biBitCount == victorMonochrome
                                   ? BLACKONWHITE : COLORONCOLOR);
    VicAbortProc(printer, 0);
    if (!g_victorPrintAborted) {
        StretchDIBits(printer, g_victorPrintArea.m_rect.left, g_victorPrintArea.m_rect.top,
                      g_victorPrintArea.m_width, g_victorPrintArea.m_height, image->stx,
                      image->bmh->biHeight - image->endy - 1, width, height, image->ibuff,
                      (BITMAPINFO*)image->bmh, DIB_RGB_COLORS, SRCCOPY);
        if (frameWidth)
            victorDrawFrame(printer, &g_victorPrintArea.m_rect, frameWidth);
    }
    if (newPage == 1)
        printimageenddoc(printer, !g_victorPrintAborted);
    return 0;
}

// repfiles98 0x406cb8: a palette image scaled to device pixels and reduced
// to black and white (ordered dither, or error diffusion in mode 2), sent
// in bands of up to 24 KB of monochrome bitmap. The band buffer is the
// largest that can be allocated.
static int __stdcall victorPrintHalftone(HWND window, HDC printer, int mode,
                                         imgdes* image, int frameWidth, int newPage)
{
    unsigned char* buffer = 0;
    char title[80];
    VictorPrintBand band;
    VictorScaleMap columns, rows;
    HGDIOBJ previous;
    int status;
    int width = image->endx - image->stx + 1;
    int height = image->endy - image->sty + 1;
    int rowBytes = ((g_victorPrintArea.m_width + 15) & 0x7fff0) >> 3;
    int scratch;
    unsigned char* row;
    band.m_rowBytes = rowBytes;
    band.m_dc = CreateCompatibleDC(printer);
    if (!band.m_dc)
        return -14;
    band.m_errorStride = g_victorPrintArea.m_width + 4;
    scratch = rowBytes + band.m_errorStride;
    if (mode == 2)
        scratch += band.m_errorStride * 3;
    band.m_capacity = 0x6000 / rowBytes + 1;
    if (band.m_capacity > g_victorPrintArea.m_height)
        band.m_capacity = g_victorPrintArea.m_height + 1;
    while (--band.m_capacity) {
        buffer = (unsigned char*)(malloc(rowBytes * band.m_capacity + scratch));
        if (buffer)
            break;
    }
    if (!buffer) {
        status = -14;
        goto deleteDc;
    }
    SetAbortProc(printer, (ABORTPROC)VicAbortProc);
    if (newPage == 1) {
        GetWindowText(window, title, sizeof(title));
        status = printimagestartdoc(printer, title);
        if (status)
            return status;
    }
    row = buffer + rowBytes + 2;
    band.m_bits = buffer + scratch;
    band.m_rows = 0;
    band.m_top = g_victorPrintArea.m_rect.top;
    band.m_bitmap = CreateBitmap(rowBytes * 8, band.m_capacity, 1, 1, 0);
    if (!band.m_bitmap) {
        status = -14;
        goto freeBuffer;
    }
    previous = SelectObject(band.m_dc, band.m_bitmap);
    victorBuildScaleMap(&columns, g_victorPrintArea.m_width, width);
    victorBuildScaleMap(&rows, g_victorPrintArea.m_height, height);
    if (columns.m_steps && rows.m_steps) {
        status = victorHalftoneImage(mode, printer, &band, row, buffer, image,
                                     &columns, &rows);
        if (status) {
            if (status == -15)
                status = 0;
            goto release;
        }
    } else {
        status = -14;
    }
    if (band.m_rows)
        victorFlushBand(printer, &band);
    if (frameWidth && !status)
        victorDrawFrame(printer, &g_victorPrintArea.m_rect, frameWidth);
release:
    if (columns.m_steps)
        free(columns.m_steps);
    if (rows.m_steps)
        free(rows.m_steps);
    DeleteObject(SelectObject(band.m_dc, previous));
freeBuffer:
    free(buffer);
    if (newPage == 1)
        printimageenddoc(printer, !g_victorPrintAborted && !status);
deleteDc:
    DeleteDC(band.m_dc);
    return status;
}

// repfiles98 0x406f50: converts the area from thousandths of an inch to
// device pixels and sets the printer's bounds to it.
static void __stdcall victorSetPrintArea(HDC printer, VictorPrintArea* area)
{
    int horizontalDpi = GetDeviceCaps(printer, LOGPIXELSX);
    int verticalDpi = GetDeviceCaps(printer, LOGPIXELSY);
    int width = area->m_rect.right - area->m_rect.left + 1;
    int height = area->m_rect.bottom - area->m_rect.top + 1;
    area->m_width = horizontalDpi * width / 1000;
    area->m_height = verticalDpi * height / 1000;
    area->m_rect.left = area->m_rect.left * horizontalDpi / 1000;
    area->m_rect.top = area->m_rect.top * verticalDpi / 1000;
    area->m_rect.right = area->m_width + area->m_rect.left - 1;
    area->m_rect.bottom = area->m_height + area->m_rect.top - 1;
    Escape(printer, SET_BOUNDS, sizeof(RECT), (LPCSTR)area, 0);
}

// repfiles98 0x407000: a black frame of the given width inside the rect.
static void __stdcall victorDrawFrame(HDC printer, RECT* rect, int width)
{
    HGDIOBJ previous = SelectObject(printer, CreatePen(PS_INSIDEFRAME, width, 0));
    SelectObject(printer, GetStockObject(NULL_BRUSH));
    Rectangle(printer, rect->left, rect->top, rect->right + 1, rect->bottom + 1);
    DeleteObject(SelectObject(printer, previous));
}

// repfiles98 0x407058: sends the band's rows to the page.
static void __stdcall victorFlushBand(HDC printer, VictorPrintBand* band)
{
    SetBitmapBits(band->m_bitmap, band->m_rowBytes * band->m_rows, band->m_bits);
    BitBlt(printer, g_victorPrintArea.m_rect.left, band->m_top, g_victorPrintArea.m_width,
           band->m_rows, band->m_dc, 0, 0, SRCCOPY);
}

// repfiles98 0x40709c: scales each image row to the page width, repeats or
// skips rows to the page height and halftones them; error diffusion lags
// two rows behind, which the last calls flush. Returns -15 on abort.
static int __stdcall victorHalftoneImage(int mode, HDC printer, VictorPrintBand* band,
                                         unsigned char* row, unsigned char* bits,
                                         imgdes* image, VictorScaleMap* columns,
                                         VictorScaleMap* rows)
{
    unsigned char* columnSteps = columns->m_steps;
    int columnCount = columns->m_count;
    int enlargeColumns = columns->m_enlarge;
    unsigned char* rowSteps = rows->m_steps;
    unsigned int rowCount = rows->m_count;
    int enlargeRows = rows->m_enlarge;
    unsigned int shown = (unsigned int)(-1);
    int printed = 0;
    unsigned char* source = image->ibuff + image->stx
        + image->buffwidth * (image->bmh->biHeight - image->sty - 1);
    unsigned int y;
    unsigned char rowMask;
    if (mode == 2) {
        victorSetupDiffusion(band->m_errorStride, 1);
        printed = -2;
    }
    y = 0;
    rowMask = 0x80;
    if (rowCount) {
        do {
            unsigned int progress = y * 10 / g_victorPrintArea.m_height;
            if (progress != shown) {
                VicAbortProc(printer, 0);
                shown = progress;
            }
            if (*rowSteps & rowMask) {
                unsigned char* to = row;
                unsigned char* from = source;
                unsigned char* step = columnSteps;
                unsigned char stepMask = 0x80;
                int count = columnCount;
                if (enlargeColumns) {
                    while (--count >= 0) {
                        if (*step & stepMask)
                            *to++ = *from++;
                        else
                            *to++ = from[-1];
                        if ((stepMask >>= 1) == 0) {
                            stepMask = 0x80;
                            ++step;
                        }
                    }
                } else {
                    while (--count >= 0) {
                        if (*step & stepMask)
                            *to++ = *from;
                        ++from;
                        if ((stepMask >>= 1) == 0) {
                            stepMask = 0x80;
                            ++step;
                        }
                    }
                }
                victorHalftoneRow(mode, printer, band, row, bits, y);
                ++printed;
                source -= image->buffwidth;
            } else if (enlargeRows) {
                victorHalftoneRow(mode, printer, band, row, bits, y);
                ++printed;
            } else {
                source -= image->buffwidth;
            }
            if (g_victorPrintAborted == 1)
                return -15;
            if ((rowMask >>= 1) == 0) {
                rowMask = 0x80;
                ++rowSteps;
            }
            ++y;
        } while (y < rowCount);
    }
    while (g_victorPrintArea.m_height > printed++)
        victorHalftoneRow(mode, printer, band, row, bits, y++);
    return 0;
}

// repfiles98 0x407284: halftones one scaled row into the band and flushes
// the band when it is full.
static void __stdcall victorHalftoneRow(int mode, HDC printer, VictorPrintBand* band,
                                        unsigned char* row, unsigned char* bits, int y)
{
    if (mode == 2) {
        memcpy(row + band->m_errorStride, row, band->m_errorStride);
        victorDiffuseRow(bits, row + band->m_errorStride - 2, g_victorPrintArea.m_width, y);
        if (y < 3)
            return;
    } else {
        victorDitherRow(bits, row, g_victorPrintArea.m_width, y, g_victorDitherMatrix);
    }
    memcpy(band->m_bits + band->m_rows * band->m_rowBytes, bits, band->m_rowBytes);
    if (++band->m_rows >= band->m_capacity) {
        victorFlushBand(printer, band);
        band->m_top += band->m_capacity;
        if (band->m_capacity > g_victorPrintArea.m_height - y)
            band->m_capacity = g_victorPrintArea.m_height - y;
        band->m_rows = 0;
    }
}

// repfiles98 0x407350: the taps' offsets for an error row stride. This and
// the two row kernels below are external: the DLL's convert8bitto1bit
// (0x403920) calls them too, with a dither matrix of its own.
void __stdcall victorSetupDiffusion(int stride, int step)
{
    VictorDiffusionTap* tap = g_victorDiffusionTaps;
    int start = (step - stride) * 2;
    int line;
    for (line = 3; line; --line) {
        int offset = start;
        int column;
        for (column = 5; column; --column) {
            tap->m_offset = offset;
            ++tap;
            offset -= step;
        }
        start += stride;
    }
}

// repfiles98 0x407390: ordered dither of one row to packed bits.
void __stdcall victorDitherRow(unsigned char* destination,
                                      const unsigned char* source, unsigned int width,
                                      int y, const unsigned char* matrix)
{
    const unsigned char* thresholds;
    unsigned char bits;
    unsigned int x;
    width = (width + 7) & ~7;
    thresholds = matrix + (y & 7) * 8;
    bits = 0;
    for (x = 0; x < width; ++x) {
        int column = x & 7;
        bits <<= 1;
        if (*source++ > thresholds[column])
            bits |= 1;
        if (column == 7) {
            *destination++ = bits;
            bits = 0;
        }
    }
}

// repfiles98 0x4073ec: Stucki error diffusion of one row to packed bits,
// from the second row on; then the three error rows move down by one.
void __stdcall victorDiffuseRow(unsigned char* destination,
                                       unsigned char* errors, int width, int y)
{
    int stride = width + 4;
    if (y >= 2) {
        unsigned char* pixel;
        unsigned char mask;
        memset(destination, 0, (width + 7) >> 3);
        pixel = errors + stride * 2 + 2;
        mask = 0x80;
        while (--width >= 0) {
            int error = (signed char)(*pixel);
            int tap;
            if (error < 0) {
                ++error;
                *destination |= mask;
            }
            if ((mask >>= 1) == 0) {
                mask = 0x80;
                ++destination;
            }
            for (tap = 0; tap < 12; ++tap) {
                unsigned char* target = pixel + g_victorDiffusionTaps[tap].m_offset;
                short value = (short)((short)(error << g_victorDiffusionTaps[tap].m_shift) / 42 + *target);
                if (value < 0)
                    value = 0;
                else if (value > 255)
                    value = 255;
                *target = (unsigned char)value;
            }
            ++pixel;
        }
    }
    memcpy(errors + stride * 2, errors + stride, stride);
    memcpy(errors + stride, errors, stride);
}

VA(0x00604680, 0x1f)  // g_victorModuleCleanups[5]; external Victor library
VA_AT(h3maped, 0x004fcec0, 0x1f)
VA_AT(h3ccmped, 0x00463c20, 0x1f)
void __cdecl victorDestroyLock3(void)
{
    if (g_victorLock3.m_initialized) {
        DeleteCriticalSection(&g_victorLock3.m_section);
        g_victorLock3.m_initialized = 0;
    }
}

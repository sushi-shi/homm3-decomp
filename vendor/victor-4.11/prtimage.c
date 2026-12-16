// Reconstructed Victor print module (Catenary Systems): lock 3 of the
// library's cleanup table (docs/vc6/victor-library.md, "The cleanup table
// and the lock members"). Retail links its data and its lock cleanup only:
// nothing in the images prints, so /OPT:REF drops every other function
// below (VC5's /O2 implies /Gy). Its .rdata dither matrix and .data
// diffusion taps are read by the halftone helpers in every period DLL. The
// bodies are reconstructed from the 1997 Victor build `repfiles98.dll`
// (addresses below), where the module stands as one group
// (0x406948..0x4074dc). The archive's member (/Od SoD 3.1 game
// 0x735730..0x736572) keeps this order: the exports, the print worker, the
// lock cleanup, then the helpers. The halftone loop runs its column loop in
// assembly between C statements (an unoptimized frame whose locals take the
// name walk, docs/vc6/victor-library.md) and the two row kernels are
// assembly. Internal names are ours where VICDEFS.H gives none.
#include "va.h"

#include <stdlib.h>
#include <string.h>

#include "victor.h"

// The user's progress and abort callback: called with a count that rises to
// 10, it returns nonzero to abort. VICDEFS.H declares the callback
// without a prototype. VicAbortProc passes the one progress argument.
typedef int (__stdcall* VictorPrintCallback)();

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
    unsigned int m_rowBytes;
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
DATA(0x00643e38) static const unsigned char Halftone64[64] = {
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
// statics (an explicit zero, see VIC_CRITICAL_SECTION in victor.h).
DATA(0x006aade0) static VIC_CRITICAL_SECTION g_victorLock3 = { 0 };

static int victorPrintImage(HWND window, HDC printer, int mode,
                            imgdes* image, RECT* area, int frameWidth,
                            int newPage, VictorPrintCallback callback);
static int victorPrintStretched(HWND window, HDC printer, imgdes* image,
                                int frameWidth, int newPage);
static int victorPrintHalftone(HWND window, HDC printer, int mode,
                               imgdes* image, int frameWidth, int newPage);
static void victorSetPrintArea(HDC printer, VictorPrintArea* area);
static void victorDrawFrame(HDC printer, RECT* rect, int width);
static void victorFlushBand(HDC printer, VictorPrintBand* band);
static int victorHalftoneImage(int mode, HDC printer, VictorPrintBand* band,
                               unsigned char* row, unsigned char* bits,
                               imgdes* image, VictorScaleMap* columns,
                               VictorScaleMap* rows);
static void victorHalftoneRow(int mode, HDC printer, VictorPrintBand* band,
                              unsigned char* row, unsigned char* bits, int y);

// repfiles98 0x406948 (exported): the printer abort procedure. It reports
// progress to the caller's callback and pumps the message queue.
OD_ADDRESS(0x00735730, 0x89)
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
OD_ADDRESS(0x007357c0, 0x30)
int _export WINAPI printimage(HWND hwnd, HDC hdcprn, int mode, imgdes* image,
                         RECT* rect, int boxsiz, VictorPrintCallback dspfct)
{
    return victorPrintImage(hwnd, hdcprn, mode, image, rect, boxsiz, 1, dspfct);
}

// repfiles98 0x406b20: prints on the current page; the caller starts and
// ends the document.
OD_ADDRESS(0x007357f0, 0x30)
int _export WINAPI printimagenoeject(HWND hwnd, HDC hdcprn, int mode, imgdes* image,
                                RECT* rect, int boxsiz, VictorPrintCallback dspfct)
{
    return victorPrintImage(hwnd, hdcprn, mode, image, rect, boxsiz, 0, dspfct);
}

// repfiles98 0x406b48
OD_ADDRESS(0x00735820, 0x5e)
int _export WINAPI printimagestartdoc(HDC hdcPrn, const char* docname)
{
    DOCINFO document;
    memset(&document, 0, sizeof(document));
    document.cbSize = sizeof(document);
    document.lpszDocName = docname;
    if (StartDoc(hdcPrn, &document) > 0 && StartPage(hdcPrn) > 0)
        return 0;
    return -18;
}

// repfiles98 0x406ba0: ends the page and the document, or aborts it.
OD_ADDRESS(0x00735880, 0x32)
void _export WINAPI printimageenddoc(HDC hdcprn, int ejectPage)
{
    if (ejectPage) {
        if (EndPage(hdcprn) > 0)
            EndDoc(hdcprn);
    } else {
        AbortDoc(hdcprn);
    }
}

// repfiles98 0x4069ec: validates the image and the area (thousandths of an
// inch, converted to device pixels) and prints a palette image through the
// halftone path when a mode is given, everything else through StretchDIBits.
OD_ADDRESS(0x007358c0, 0x4f4)
static int victorPrintImage(HWND window, HDC printer, int mode,
                            imgdes* image, RECT* area, int frameWidth,
                            int newPage, VictorPrintCallback callback)
{
    int status = checkrange1_(image);
    if (status == 0) {
        ENTER_CRITICAL_SECTION(g_victorLock3);
        CopyRect(&g_victorPrintArea.m_rect, area);
        victorSetPrintArea(printer, &g_victorPrintArea);
        if (!g_victorPrintArea.m_width || !g_victorPrintArea.m_height
            || (unsigned int)frameWidth > (unsigned int)g_victorPrintArea.m_width
            || (unsigned int)frameWidth > (unsigned int)g_victorPrintArea.m_height
            || g_victorPrintArea.m_rect.left + g_victorPrintArea.m_width > GetDeviceCaps(printer, HORZRES)
            || g_victorPrintArea.m_rect.top + g_victorPrintArea.m_height > GetDeviceCaps(printer, VERTRES)) {
            status = -1;
        } else {
            g_victorPrintAborted = 0;
            g_victorPrintCallback = callback;
            g_victorPrintProgress = 0;
            if (image->bmh->biBitCount == victorIndexedColor && mode)
                status = victorPrintHalftone(window, printer, mode, image, frameWidth, newPage);
            else
                status = victorPrintStretched(window, printer, image, frameWidth, newPage);
        }
        LEAVE_CRITICAL_SECTION(g_victorLock3);
    }
    return status;
}

// repfiles98 0x406cb8: a palette image scaled to device pixels and reduced
// to black and white (ordered dither, or error diffusion in mode 2), sent
// in bands of up to 24 KB of monochrome bitmap. The band buffer is the
// largest that can be allocated.
//
// VIC32__.DLL 0x406cc9 stores the byte count directly in the band.
// SoD reloads it at 0x735ae1, 0x735b22 and 0x735bd6. A separate local
// spills the image width. As in the earlier PRTIMAGE.C, the dimensions
// and buffer size precede the byte pointers. Declaring the buffer first
// changes the address calculation at 0x735bda and the CreateBitmap call.
static int victorPrintHalftone(HWND window, HDC printer, int mode,
                               imgdes* image, int frameWidth, int newPage)
{
    int status;
    int width = image->endx - image->stx + 1;
    int height = image->endy - image->sty + 1;
    int scratch;
    unsigned char* buffer = 0;
    unsigned char* row;
    char title[80];
    VictorPrintBand band;
    VictorScaleMap columns, rows;
    HGDIOBJ previous;
    band.m_rowBytes = ((g_victorPrintArea.m_width + 15) & 0x7fff0u) >> 3;
    band.m_dc = CreateCompatibleDC(printer);
    if (!band.m_dc)
        return -14;
    band.m_errorStride = g_victorPrintArea.m_width + 4;
    scratch = band.m_errorStride + band.m_rowBytes;
    if (mode == 2)
        scratch += band.m_errorStride * 3;
    band.m_capacity = 0x6000 / band.m_rowBytes + 1;
    if (band.m_capacity > g_victorPrintArea.m_height)
        band.m_capacity = g_victorPrintArea.m_height + 1;
    while (--band.m_capacity) {
        buffer = (unsigned char*)(malloc(band.m_capacity * band.m_rowBytes + scratch));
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
    row = buffer + band.m_rowBytes + 2;
    band.m_bits = buffer + scratch;
    band.m_rows = 0;
    band.m_top = g_victorPrintArea.m_rect.top;
    band.m_bitmap = CreateBitmap(band.m_rowBytes * 8, band.m_capacity, 1, 1, 0);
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
static void victorSetPrintArea(HDC printer, VictorPrintArea* area)
{
    int horizontalDpi = GetDeviceCaps(printer, LOGPIXELSX);
    int verticalDpi = GetDeviceCaps(printer, LOGPIXELSY);
    int width = area->m_rect.right - area->m_rect.left + 1;
    int height = area->m_rect.bottom - area->m_rect.top + 1;
    area->m_width = horizontalDpi * width / 1000;
    area->m_height = verticalDpi * height / 1000;
    area->m_rect.left = area->m_rect.left * horizontalDpi / 1000;
    area->m_rect.top = area->m_rect.top * verticalDpi / 1000;
    area->m_rect.right = area->m_rect.left + area->m_width - 1;
    area->m_rect.bottom = area->m_rect.top + area->m_height - 1;
    Escape(printer, SET_BOUNDS, sizeof(RECT), (LPCSTR)area, 0);
}

VA(0x00604680, 0x1f)  // g_victorModuleCleanups[5]; external Victor library
VA_AT(h3maped, 0x004fcec0, 0x1f)
VA_AT(h3ccmped, 0x00463c20, 0x1f)
OD_ADDRESS(0x00735dc0, 0x1f)
void __cdecl victorDestroyLock3(void)
{
    if (g_victorLock3.initialized) {
        DeleteCriticalSection(&g_victorLock3.cs);
        g_victorLock3.initialized = 0;
    }
}

// repfiles98 0x406bc8: the image stretched onto the area by the printer
// driver, with an optional frame.
OD_ADDRESS(0x00735de0, 0x21d)
static int victorPrintStretched(HWND window, HDC printer, imgdes* image,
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

// repfiles98 0x40709c: scales each image row to the page width, repeats or
// skips rows to the page height and halftones them; error diffusion lags
// two rows behind, which the last calls flush. Returns -15 on abort.
OD_ADDRESS(0x00736000, 0x22c)
static int victorHalftoneImage(int mode, HDC printer, VictorPrintBand* band,
                               unsigned char* row, unsigned char* bits,
                               imgdes* image, VictorScaleMap* columns,
                               VictorScaleMap* rows)
{
    unsigned int progress;
    int first;
    unsigned int yy;
    unsigned char* xstep;
    int yenlarge;
    unsigned int shown;
    int xbig;
    unsigned char* ymap;
    int startrow;
    unsigned char* src;
    int ncols;
    int output;
    unsigned int yleft;
    unsigned char bit;
    xstep = columns->m_steps;
    ncols = columns->m_count;
    xbig = columns->m_enlarge;
    ymap = rows->m_steps;
    yleft = rows->m_count;
    yenlarge = rows->m_enlarge;
    shown = (unsigned int)(-1);
    output = 0;
    startrow = image->bmh->biHeight - 1 - image->sty;
    first = image->stx + image->buffwidth * startrow;
    src = image->ibuff + first;
    if (mode == 2) {
        victorSetupDiffusion(band->m_errorStride, 1);
        output = -2;
    }
    bit = 0x80;
    for (yy = 0; yy < yleft; yy++) {
        progress = yy * 10 / g_victorPrintArea.m_height;
        if (progress != shown) {
            VicAbortProc(printer, 0);
            shown = progress;
        }
        if (*ymap & bit) {
            __asm {
                cld
                mov edi, row
                mov esi, src
                mov ebx, xstep
                mov edx, 80h
                mov ecx, ncols
                cmp xbig, 0
                je reduce
            enlarge:
                dec ecx
                jl rowDone
                test byte ptr [ebx], dl
                je repeat
                movsb
                ror dl, 1
                adc ebx, 0
                jmp enlarge
            repeat:
                mov al, [esi-1]
                stosb
                ror dl, 1
                adc ebx, 0
                jmp enlarge
            reduce:
                dec ecx
                jl rowDone
                test byte ptr [ebx], dl
                je skip
                movsb
                ror dl, 1
                adc ebx, 0
                jmp reduce
            skip:
                inc esi
                ror dl, 1
                adc ebx, 0
                jmp reduce
            }
        rowDone:
            victorHalftoneRow(mode, printer, band, row, bits, yy);
            output++;
            src -= image->buffwidth;
        } else if (yenlarge) {
            victorHalftoneRow(mode, printer, band, row, bits, yy);
            output++;
        } else {
            src -= image->buffwidth;
        }
        if (g_victorPrintAborted == 1)
            return -15;
        __asm {
            ror bit, 1
            adc ymap, 0
        }
    }
    while (output++ < g_victorPrintArea.m_height)
        victorHalftoneRow(mode, printer, band, row, bits, yy++);
    return 0;
}

// repfiles98 0x407284: halftones one scaled row into the band and flushes
// the band when it is full.
OD_ADDRESS(0x00736230, 0x10c)
static void victorHalftoneRow(int mode, HDC printer, VictorPrintBand* band,
                              unsigned char* row, unsigned char* bits, int y)
{
    if (mode == 2) {
        memcpy(row + band->m_errorStride, row, band->m_errorStride);
        victorDiffuseRow(bits, row + band->m_errorStride - 2, g_victorPrintArea.m_width, y);
        if (y < 3)
            return;
    } else {
        victorDitherRow(bits, row, g_victorPrintArea.m_width, y, Halftone64);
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

// repfiles98 0x407058: sends the band's rows to the page.
OD_ADDRESS(0x00736340, 0x4a)
static void victorFlushBand(HDC printer, VictorPrintBand* band)
{
    SetBitmapBits(band->m_bitmap, band->m_rowBytes * band->m_rows, band->m_bits);
    BitBlt(printer, g_victorPrintArea.m_rect.left, band->m_top, g_victorPrintArea.m_width,
           band->m_rows, band->m_dc, 0, 0, SRCCOPY);
}

// repfiles98 0x407000: a black frame of the given width inside the rect.
OD_ADDRESS(0x00736390, 0x59)
static void victorDrawFrame(HDC printer, RECT* rect, int width)
{
    HGDIOBJ previous = SelectObject(printer, CreatePen(PS_INSIDEFRAME, width, 0));
    SelectObject(printer, GetStockObject(NULL_BRUSH));
    Rectangle(printer, rect->left, rect->top, rect->right + 1, rect->bottom + 1);
    DeleteObject(SelectObject(printer, previous));
}

// repfiles98 0x407350: the taps' offsets for an error row stride. This and
// the two row kernels below are external: the DLL's convert8bitto1bit
// (0x403920) calls them too, with a dither matrix of its own.
// VIEWMIN.C sets up the same five-by-three stencil. Here the first
// row is two strides back and the horizontal offsets run right to left.
OD_ADDRESS(0x007363f0, 0x3f)
void victorSetupDiffusion(int stride, int step)
{
    int j = 0, xx, yy;
    for (yy = -2; yy <= 0; ++yy) {
        for (xx = 2; xx >= -2; --xx)
            g_victorDiffusionTaps[j++].m_offset = yy * stride + xx * step;
    }
}

// repfiles98 0x4073ec: Stucki error diffusion of one row to packed bits,
// from the second row on; then the three error rows move down by one.
OD_ADDRESS(0x00736430, 0xe4)
void victorDiffuseRow(unsigned char* destination,
                      unsigned char* errors, int width, int y)
{
    int stride;
    stride = width + 4;
    __asm {
        cld
        cmp dword ptr y, 2
        jl L0ad
        mov edi, dword ptr destination
        xor eax, eax
        mov ecx, dword ptr width
        add ecx, 7
        shr ecx, 3
        mov edx, ecx
        and edx, 3
        shr ecx, 2
        rep stosd
        mov ecx, edx
        rep stosb
        mov edi, dword ptr errors
        mov edx, stride
        shl edx, 1
        add edi, edx
        add edi, 2
        mov edx, dword ptr destination
        mov esi, offset g_victorDiffusionTaps
        mov cl, 0x80
    L04e:
        dec dword ptr width
        jl L0ad
        movsx eax, byte ptr [edi]
        or al, al
        jns L05d
        inc eax
        or byte ptr [edx], cl
    L05d:
        ror cl, 1
        adc edx, 0
        push edx
        push ecx
        push ebp
        xor ebp, ebp
        mov ebx, eax
    L069:
        mov eax, ebx
        mov ecx, dword ptr [esi + ebp + 4]
        shl ax, cl
        cwd
        mov cx, 0x2a
        idiv cx
        mov ecx, dword ptr [esi + ebp]
        movzx dx, byte ptr [edi + ecx]
        add ax, dx
        or ax, ax
        jl L093
        cmp ax, 0xff
        jg L098
        jmp L09c
    L093:
        xor ax, ax
        jmp L09c
    L098:
        mov ax, 0xff
    L09c:
        mov byte ptr [edi + ecx], al
        add ebp, 8
        cmp ebp, 0x60
        jb L069
        pop ebp
        pop ecx
        pop edx
        inc edi
        jmp L04e
    }
L0ad:
    __asm {
        mov esi, dword ptr errors
        mov ebx, esi
        mov ecx, stride
        mov edx, ecx
        add esi, ecx
        mov eax, esi
        mov edi, esi
        add edi, ecx
        shr ecx, 2
        rep movsd
        mov ecx, edx
        and ecx, 3
        rep movsb
        mov ecx, edx
        mov esi, ebx
        mov edi, eax
        shr ecx, 2
        rep movsd
        mov ecx, edx
        and ecx, 3
        rep movsb
    }
}

// repfiles98 0x407390: ordered dither of one row to packed bits.
OD_ADDRESS(0x00736520, 0x52)
void victorDitherRow(unsigned char* destination,
                     const unsigned char* source, unsigned int width,
                     int y, const unsigned char* matrix)
{
    __asm {
        cld
        mov eax, dword ptr width
        add eax, 7
        and eax, 0xfffffff8
        mov dword ptr width, eax
        mov esi, dword ptr source
        mov edx, dword ptr destination
        mov edi, dword ptr matrix
        mov eax, dword ptr y
        and eax, 7
        shl eax, 3
        add edi, eax
        xor ecx, ecx
        xor ah, ah
    L02b:
        cmp ecx, dword ptr width
        jae finished
        mov ebx, ecx
        and ebx, 7
        shl ah, 1
        lodsb
        cmp al, byte ptr [edi + ebx]
        jbe L040
        or ah, 1
    L040:
        cmp ebx, 7
        jne L04a
        mov byte ptr [edx], ah
        inc edx
        xor ah, ah
    L04a:
        inc ecx
        jmp L02b
    }
finished:
    ;
}

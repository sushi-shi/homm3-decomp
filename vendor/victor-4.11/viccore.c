// viccore.c - Victor's core module (Catenary Systems): image allocation and
// release, validation, the default palette and the library initializer, as
// the DOS libraries' VICCORE.C groups them (the one source file Catenary
// shipped to customers). Retail library ownership follows imgdes, the public
// PCX APIs and the image-allocation/Win32 import band described in pcx.h.
#include "va.h"

#include <stdlib.h>
#include <string.h>

#include "victor.h"

// The allocation mode occupies zero-initialized storage in retail .data's
// virtual tail; the worker receives its current value as argument five.
// Victor is C: these three are tentative definitions, COMMON symbols that
// LINK places among the image's other commons, in the front end's walk
// order of their names (docs/vc6/data-layout.md): the DIB mode, then the
// two GDI entry points, as retail has them. The names are ours; the mode's
// fits that order (g_victorUseDibSection would follow the two pointers).
DATA(0x006abaa4) unsigned int g_victorDibMode;
DATA(0x006abaa8) VictorCreateDibSection g_victorCreateDibSection;
DATA(0x006abaac) VictorSetDibColorTable g_victorSetDibColorTable;

void __cdecl victorReleaseNothing(void);

// This member's .data. The cleanup table lists the bare-return cleanup of
// the allocation member, then the eight lock cleanups from the last to the
// first; nothing reads the table (its function pointers are its eight
// admitted relocations plus one). Its references pull the eight lock
// members, lock 0 first: the compiler lists them in reverse (see "Library
// members" in docs/vc6/victor-library.md). The zero dword after it
// (0x68d29c) may be a terminator or alignment before the next member and
// stays unclaimed.
DATA(0x0068d278) void (__cdecl* g_victorModuleCleanups[9])(void) = {
    victorReleaseNothing, victorDestroyLock7, victorDestroyLock6,
    victorDestroyLock5, victorDestroyLock4, victorDestroyLock3,
    victorDestroyLock2, victorDestroyLock1, victorDestroyLock0
};

// The library initializer and the cleanup runner have no retail body
// (dropped by /OPT:REF, like the functions at the end of this file). They
// stand ahead of allocimage, as in repfiles98 (0x415470, 0x4155a0), which
// puts their GetVersion, LoadLibraryA and GetProcAddress ahead of the
// worker's GlobalFree in this member's imports: retail's pass-2 KERNEL32
// run opens with them.
// repfiles98 0x4155a0: runs the module cleanups, the last entry first.
static void __cdecl victorRunModuleCleanups(void)
{
    int i;
    for (i = 8; i >= 0; --i)
        g_victorModuleCleanups[i]();
}

// The library initializer's state. Names are ours. The period DLLs keep
// the attach count in .data directly ahead of the cleanup table (4.11
// 0x41ed00), the GDI32 handle in this module's own .bss (4.11 0x41c63c,
// between the TIFF module's and wtaverage's) and the Windows version, the
// platform and the instance among the commons, with the DIB mode and the
// two GDI entry points (4.11 0x41c00c, 0x41c010, 0x41c014 behind 0x41c000,
// 0x41c004, 0x41c008): one file static, one initialized file static and
// three more tentative definitions. Retail agrees: this member's .bss is
// the eight bytes ahead of wtaverage's (the handle, and the zero count
// behind it), and /OPT:REF drops the three commons with the initializer,
// their only reader.
static int g_victorAttachCount = 0;
static HMODULE g_victorGdi;
unsigned int g_victorWindowsVersion;
int g_victorPlatform;
HINSTANCE g_victorInstance;

// repfiles98 0x415470, the DLL build's entry point: the first attach
// enables DIB sections on Windows 95 and on NT 3.50 or later, looking both
// GDI entry points up by name; the last detach frees GDI32 and runs the
// module cleanups.
// The attach arm stands ahead of the detach arm. An object lists a
// function's new externals in reverse order of their first relocation, and
// retail's import slots have one dropped KERNEL32 import loaded ahead of
// GetProcAddress, LoadLibraryA and GetVersion at the head of the pass-2 run
// (`homm3 verify import-slots`, docs/reference/link-layout.md): FreeLibrary
// is this member's only other one, so its call lies behind the three. With
// the detach test first the object listed it last, and no placement of
// retail's four missing imports reproduced retail's table.
OD_ADDRESS(0x00732520, 0x11b)
BOOL WINAPI victorLibMain(HINSTANCE instance, DWORD reason, LPVOID reserved)
{
    switch (reason) {
    case DLL_PROCESS_ATTACH:
        if (g_victorAttachCount++ == 0) {
            DWORD version = GetVersion();
            g_victorWindowsVersion = (version & 0xff) * 100 + ((version >> 8) & 0xff);
            if (version < 0x80000000)
                g_victorPlatform = 2;
            else
                g_victorPlatform = g_victorWindowsVersion >= 395 ? 1 : 0;
            g_victorDibMode = 0;
            if (g_victorPlatform == 1
                || (g_victorPlatform == 2 && g_victorWindowsVersion >= 350)) {
                g_victorGdi = LoadLibraryA("GDI32.DLL");
                if (g_victorGdi) {
                    g_victorCreateDibSection = (VictorCreateDibSection)
                        GetProcAddress(g_victorGdi, "CreateDIBSection");
                    if (g_victorCreateDibSection) {
                        g_victorSetDibColorTable = (VictorSetDibColorTable)
                            GetProcAddress(g_victorGdi, "SetDIBColorTable");
                        if (g_victorSetDibColorTable)
                            g_victorDibMode = 1;
                    }
                }
            }
            g_victorInstance = instance;
        }
        break;
    case DLL_PROCESS_DETACH:
        if (--g_victorAttachCount == 0) {
            if (g_victorGdi)
                FreeLibrary(g_victorGdi);
            victorRunModuleCleanups();
        }
        break;
    }
    return TRUE;
}

// 0x6035c0: cdecl worker; the wrapper passes the image, dimensions, pixel
// depth, then the process-wide DIB-section mode. It returns an error code.
int __cdecl victorAllocateImage(imgdes* image, int width, int height,
                               int bitsPerPixel, unsigned int useDibSection);

VA(0x00603590, 0x25)  // anchor-caller Bitmap24Bit/Bitmap816::importPCXFile; external Victor library
OD_ADDRESS(0x00732640, 0x25)
int _export WINAPI allocimage(imgdes* image, int width, int length, int bppixel)
{
    return victorAllocateImage(image, width, length, bppixel,
                               g_victorDibMode);
}

// Retail-only allocation worker. One global-memory block owns the header
// and palette, plus pixels unless a DIB section supplies the pixel buffer.
// Dimensions are checked for zero only; the signed stride arithmetic and
// failure cleanup below follow the executable's actual contract.
VA(0x006035c0, 0x1d6)  // anchor-caller allocimage + imgdes / bitmap header / Win32 allocation
OD_ADDRESS(0x00732670, 0x1d6)
int __cdecl victorAllocateImage(imgdes* image, int width, int height,
                               int bitsPerPixel, unsigned int useDibSection)
{
    unsigned int paletteBytes;
    int stride;
    int imageBytes;
    unsigned int bytes;
    BITMAPINFOHEADER* header;
    memset(image, 0, sizeof(*image));
    if (bitsPerPixel == victorFourBitColor)
        bitsPerPixel = victorIndexedColor;
    if (bitsPerPixel != victorMonochrome && bitsPerPixel != victorIndexedColor
        && bitsPerPixel != victorTrueColor)
        return victorUnsupportedBitDepth;
    if (!width || !height)
        return -1;
    image->colors = bitsPerPixel == victorTrueColor ? 0 : 1 << bitsPerPixel;
    paletteBytes = image->colors * sizeof(RGBQUAD);
    stride = BUFFER_BYTES(bitsPerPixel * width);
    imageBytes = stride * height;
    bytes = sizeof(BITMAPINFOHEADER) + paletteBytes;
    if (!useDibSection)
        bytes += imageBytes;
    header = (BITMAPINFOHEADER*)GlobalLock(GlobalAlloc(GMEM_MOVEABLE, bytes));
    if (!header)
        return -14;
    image->bmh = header;
    memset(header, 0, sizeof(*header));
    image->bmh->biSize = sizeof(BITMAPINFOHEADER);
    image->bmh->biWidth = width;
    image->bmh->biHeight = height;
    image->bmh->biBitCount = bitsPerPixel;
    image->bmh->biPlanes = 1;
    image->bmh->biCompression = BI_RGB;
    image->bmh->biSizeImage = imageBytes;
    image->bmh->biClrImportant = image->colors;
    image->bmh->biClrUsed = image->bmh->biClrImportant;
    image->palette = (RGBQUAD*)(header + 1);
    CreateDefaultPalette_(image);
    if (!useDibSection) {
        image->ibuff = (unsigned char*)(header + 1) + paletteBytes;
    } else {
        HWND desktop = GetDesktopWindow();
        HDC dc = GetDC(desktop);
        image->hBitmap = g_victorCreateDibSection(dc,
            (const BITMAPINFO*)header, DIB_RGB_COLORS, (void**)&image->ibuff, NULL, 0);
        ReleaseDC(desktop, dc);
        if (!image->hBitmap || !image->ibuff) {
            if (image->hBitmap)
                DeleteObject(image->hBitmap);
            GlobalUnlock(GlobalHandle(header));
            GlobalFree(GlobalHandle(header));
            return -14;
        }
    }
    image->buffwidth = stride;
    image->endx = image->bmh->biWidth - 1;
    image->endy = image->bmh->biHeight - 1;
    return 0;
}

// repfiles98 0x415868: a global-memory DIB, never a DIB section.
OD_ADDRESS(0x00732850, 0x21)
int _export WINAPI allocDIB(imgdes* image, int iwidth, int ilength, int bppixel)
{
    return victorAllocateImage(image, iwidth, ilength, bppixel, 0);
}

// repfiles98 0x415884
OD_ADDRESS(0x00732880, 0x16)
void _export WINAPI copyimgdes(imgdes* srcimg, imgdes* desimg)
{
    memcpy(desimg, srcimg, sizeof(*desimg));
}

// The public release API validates the readable header range, releases
// global-memory and optional DIB-section ownership, then clears imgdes.
// This ordinary C reconstruction retains the two GlobalHandle calls. The
// descriptor is cleared through zeroimgdes, as the 4.11 DLL calls it; VC5's
// /Ob2 expands it here.
// Dreamcast's PCX stub independently confirms the public void result;
// the incidental EAX value does not justify changing that interface.
VA(0x006037a0, 0x6e)  // anchor-caller PCX importers + Win32 ownership calls; external Victor library
OD_ADDRESS(0x007328a0, 0x6e)
void _export WINAPI freeimage(imgdes* image)
{
    unsigned int bytes;
    if (image->hBitmap)
        bytes = image->colors * sizeof(RGBQUAD) + sizeof(BITMAPINFOHEADER);
    else
        bytes = image->bmh->biSizeImage;
    if (!IsBadReadPtr(image->bmh, bytes)) {
        if (image->bmh) {
            GlobalUnlock(GlobalHandle(image->bmh));
            GlobalFree(GlobalHandle(image->bmh));
        }
        if (image->hBitmap)
            DeleteObject(image->hBitmap);
        zeroimgdes(image);
    }
}

// repfiles98 0x415900
OD_ADDRESS(0x00732910, 0x22)
void _export WINAPI imageareatorect(imgdes* image, RECT* rect)
{
    rect->left = image->stx;
    rect->top = image->sty;
    rect->right = image->endx;
    rect->bottom = image->endy;
}

// repfiles98 0x415924
OD_ADDRESS(0x00732940, 0x22)
void _export WINAPI recttoimagearea(RECT* rect, imgdes* image)
{
    image->stx = rect->left;
    image->sty = rect->top;
    image->endx = rect->right;
    image->endy = rect->bottom;
}

// repfiles98 0x415948
OD_ADDRESS(0x00732970, 0x23)
void _export WINAPI setimagearea(imgdes* image, unsigned int stx, unsigned int sty,
                            unsigned int endx, unsigned int endy)
{
    image->stx = stx;
    image->sty = sty;
    image->endx = endx;
    image->endy = endy;
}

// repfiles98 0x41596c: describes a packed DIB in an image descriptor.
OD_ADDRESS(0x007329a0, 0x8c)
int _export WINAPI setupimgdes(unsigned char* dib, imgdes* image)
{
    BITMAPINFOHEADER* header = (BITMAPINFOHEADER*)dib;
    int colors;
    zeroimgdes(image);
    image->bmh = header;
    if (header->biBitCount == victorFourBitColor)
        return victorUnsupportedBitDepth;
    if (header->biCompression)
        return -12;
    colors = calc_DIBcolors_(header);
    image->palette = (RGBQUAD*)(dib + sizeof(BITMAPINFOHEADER));
    image->ibuff = dib + sizeof(BITMAPINFOHEADER) + colors * sizeof(RGBQUAD);
    image->colors = colors;
    image->endx = header->biWidth - 1;
    image->endy = header->biHeight - 1;
    image->buffwidth = BUFFER_BYTES(header->biBitCount * header->biWidth);
    return 0;
}

// The view functions have no retail body (dropped by /OPT:REF, like the
// initializer). They stand between freeimage and the palette upload, as in
// repfiles98 (0x415a08..0x415db5); the period DLLs keep them in this module
// in every version.
// repfiles98 0x415a08: draws the image from (x, y) at (left, top) of the
// window's client area, through its DDB when it has one, after realizing
// its palette.
OD_ADDRESS(0x00732a60, 0x1df)
static int victorDrawImage(HWND window, HDC dc, HPALETTE* palette, int x, int y,
                           imgdes* image, int left, int top)
{
    RECT client;
    HPALETTE previous, memoryPrevious;
    int rows, imageRows, columns;
    int status = victowinpal(image, palette);
    if (!status && *palette) {
        previous = SelectPalette(dc, *palette, FALSE);
        RealizePalette(dc);
    }
    GetClientRect(window, &client);
    rows = client.bottom - top;
    imageRows = image->bmh->biHeight - y;
    if (rows > imageRows)
        rows = imageRows;
    columns = client.right - left;
    if (columns > image->bmh->biWidth - x)
        columns = image->bmh->biWidth - x;
    if (!image->hBitmap) {
        int offset = image->bmh->biBitCount * x / 8 + (imageRows - rows) * image->buffwidth;
        int firstBit;
        LONG height;
        DWORD size;
        if (image->bmh->biBitCount == victorMonochrome)
            firstBit = x & 7;
        else
            firstBit = 0;
        height = image->bmh->biHeight;
        size = image->bmh->biSizeImage;
        image->bmh->biHeight = rows;
        image->bmh->biSizeImage = image->buffwidth * rows;
        SetDIBitsToDevice(dc, left, top, columns, rows, firstBit, 0, 0, rows,
                          image->ibuff + offset, (BITMAPINFO*)image->bmh,
                          DIB_RGB_COLORS);
        image->bmh->biHeight = height;
        image->bmh->biSizeImage = size;
    } else {
        HDC memory = CreateCompatibleDC(dc);
        if (!memory) {
            status = -14;
        } else {
            HGDIOBJ bitmap;
            if (*palette)
                memoryPrevious = SelectPalette(memory, *palette, FALSE);
            bitmap = SelectObject(memory, image->hBitmap);
            if (!BitBlt(dc, left, top, columns, rows, memory, x, y, SRCCOPY))
                status = -14;
            if (*palette)
                SelectPalette(memory, memoryPrevious, FALSE);
            SelectObject(memory, bitmap);
            DeleteDC(memory);
        }
    }
    if (*palette)
        SelectPalette(dc, previous, FALSE);
    return status;
}

// repfiles98 0x415bc4: the visible part of the image reduced to an 8-bit
// copy the display can show: an optimized palette, or a dither or error
// diffusion to the stock colours.
static int victorReduceForDisplay(HWND window, int x, int y, int left, int top,
                                  int displayBits, imgdes* image,
                                  imgdes* reduced, int reduction)
{
    imgdes area;
    RECT client;
    int status;
    int columns;
    copyimgdes(image, &area);
    GetClientRect(window, &client);
    area.stx = x;
    area.sty = y;
    area.endx = client.right - left + area.stx - 1;
    if (area.endx >= (unsigned int)area.bmh->biWidth)
        area.endx = area.bmh->biWidth - 1;
    columns = area.endx - area.stx + 1;
    area.endy = client.bottom - top + area.sty - 1;
    if (area.endy >= (unsigned int)area.bmh->biHeight)
        area.endy = area.bmh->biHeight - 1;
    status = allocimage(reduced, columns, area.endy - area.sty + 1, victorIndexedColor);
    if (!status) {
        if (!reduction && displayBits >= 8)
            status = convertrgbtopalex(256, &area, reduced, 2);
        else {
            int colorMode = displayBits >= 8;
            status = (reduction == 2 ? colorscatter : colordither)(&area, reduced, colorMode);
        }
        if (status)
            freeimage(reduced);
    }
    return status;
}

// repfiles98 0x415ca4
OD_ADDRESS(0x00732a30, 0x2d)
int _export WINAPI viewimage(HWND hwnd, HDC hdc, HPALETTE* hPal, int xpos, int ypos, imgdes* image)
{
    return victorDrawImage(hwnd, hdc, hPal, xpos, ypos, image, 0, 0);
}

// repfiles98 0x415cc8: viewimage with a client offset; a true-colour image
// on an 8-bit display, or a palette image of more than 16 colours on a
// 16-colour one, is reduced first.
//
// VIC32__.DLL 0x4159ea and 0x415a00 subtract once per axis and negate
// negative differences. SoD computes the color mode before choosing the
// reduction function (0x732db6) and selects the descriptor at 0x732e61.
OD_ADDRESS(0x00732c40, 0x2da)
int _export WINAPI viewimageex(HWND hwnd, HDC hdc, HPALETTE* hPal, int xpos, int ypos,
                          imgdes* image, int scrx, int scry, int colRedMode)
{
    imgdes reduced;
    int status = 0;
    int isReduced = 0;
    int displayBits = GetDeviceCaps(hdc, BITSPIXEL);
    int delta;
    WORD bits;
    delta = xpos - scrx;
    if (delta < 0) {
        xpos = 0;
        scrx = -delta;
    } else {
        xpos = delta;
        scrx = 0;
    }
    delta = ypos - scry;
    if (delta < 0) {
        ypos = 0;
        scry = -delta;
    } else {
        ypos = delta;
        scry = 0;
    }
    bits = image->bmh->biBitCount;
    if ((bits == victorTrueColor && displayBits == 8)
        || (displayBits <= 4 && bits >= 8 && (image->colors < 1 || image->colors > 16))) {
        status = victorReduceForDisplay(hwnd, xpos, ypos, scrx, scry,
                                        displayBits, image, &reduced, colRedMode);
        isReduced = 1;
        xpos = 0;
        ypos = 0;
    }
    if (!status) {
        imgdes* display = isReduced ? &reduced : image;
        status = victorDrawImage(hwnd, hdc, hPal, xpos, ypos, display, scrx, scry);
    }
    if (isReduced)
        freeimage(&reduced);
    return status;
}

// repfiles98 0x415834
OD_ADDRESS(0x00732f20, 0x12)
void _export WINAPI zeroimgdes(imgdes* image)
{
    memset(image, 0, sizeof(*image));
}

// loadpcx calls this after filling an indexed palette. The optional DIB
// receives the same RGBQUAD rows through the recovered callback ABI. The DC
// stubs contain no implementation of this Windows-only operation. Only a
// failed memory DC sets the status.
VA(0x00603810, 0x9a)  // anchor-caller loadpcx + GDI selection/cleanup + imgdes layout
OD_ADDRESS(0x00732f40, 0x9a)
int _export WINAPI updatebitmapcolortable(imgdes* image)
{
    int status = 0;
    if (image->hBitmap && image->colors) {
        HWND desktop = GetDesktopWindow();
        HDC desktopDc = GetDC(desktop);
        HDC memoryDc = CreateCompatibleDC(desktopDc);
        if (memoryDc) {
            HGDIOBJ previous = SelectObject(memoryDc, image->hBitmap);
            g_victorSetDibColorTable(memoryDc, 0, image->colors, image->palette);
            SelectObject(memoryDc, previous);
            DeleteDC(memoryDc);
        } else {
            status = -14;
        }
        ReleaseDC(desktop, desktopDc);
    }
    return status;
}

VA(0x006038b0, 0xea)  // anchor-caller checkrange1_ + imgdes offsets / IsBadReadPtr
OD_ADDRESS(0x00732fe0, 0xea)
int _export WINAPI checkrange_(imgdes* image)
{
    int status = -42;
    if (!IsBadReadPtr(image->ibuff, 1)) {
        BITMAPINFOHEADER* header;
        unsigned int maxWidth;
        status = 0;
        header = image->bmh;
        maxWidth = header->biBitCount == victorMonochrome ? 65535 : 32768;
        if (!image->ibuff || !header)
            return -1;
        if (image->stx > image->endx) {
            unsigned int value = image->endx;
            image->endx = image->stx;
            image->stx = value;
        }
        if (image->sty > image->endy) {
            unsigned int value = image->endy;
            image->endy = image->sty;
            image->sty = value;
        }
        if (image->endx >= (unsigned int)header->biWidth
            || image->endx >= maxWidth
            || image->endy >= (unsigned int)header->biHeight
            || image->endy >= 32768)
            return -1;
        if ((unsigned int)(header->biBitCount * header->biWidth / 8)
            > image->buffwidth)
            return -1;
        if (header->biBitCount != victorIndexedColor
            && header->biBitCount != victorTrueColor)
            status = victorUnsupportedBitDepth;
        if (header->biCompression)
            return -12;
    }
    return status;
}

VA(0x006039a0, 0x20)  // anchor-caller + bitmap-header semantics; external Victor library
OD_ADDRESS(0x007330d0, 0x20)
int _export WINAPI checkrange1_(imgdes* image)
{
    int status = checkrange_(image);
    if (status == victorUnsupportedBitDepth && image->bmh->biBitCount == 1)
        status = 0;
    return status;
}

// Both the allocation worker and loadpcx use this grayscale initialization.
// Red, green, blue, reserved are written in that order, and the
// palette-upload helper's status is discarded while its GDI cleanup stays.
// Index and shade advance together in the for clause.
VA(0x006039c0, 0xfc)  // anchor-callers alloc/loadpcx + RGBQUAD stores / GDI cleanup
OD_ADDRESS(0x007330f0, 0xfc)
void _export WINAPI CreateDefaultPalette_(imgdes* image)
{
    int step = 255;
    if (image->palette && image->bmh->biBitCount != victorTrueColor) {
        BITMAPINFOHEADER* header = image->bmh;
        int colors = calc_DIBcolors_(header);
        int i, shade;
        image->colors = colors;
        if (colors > 2) {
            image->imgtype = 1;
            step = 256 / colors;
        }
        for (i = 0, shade = 0; i < image->colors; ++i, shade += step) {
            image->palette[i].rgbRed = shade;
            image->palette[i].rgbGreen = shade;
            image->palette[i].rgbBlue = shade;
            image->palette[i].rgbReserved = 0;
        }
        updatebitmapcolortable(image);
    }
}

// Provisional helper name. flipimage calls this with output height then
// width. The extents are unsigned and inclusive; the caller ignores the
// result, so it is void.
VA(0x00603ac0, 0x4d)  // anchor-caller flipimage + unsigned extent semantics; external Victor library
OD_ADDRESS(0x007331f0, 0x4d)
void __cdecl set_rows_cols_(imgdes* srcimg, imgdes* desimg,
                                      unsigned int* rows, unsigned int* cols)
{
    unsigned int secondWidth = CALC_WIDTH(desimg);
    unsigned int secondHeight = CALC_HEIGHT(desimg);
    *cols = CALC_WIDTH(srcimg);
    *rows = CALC_HEIGHT(srcimg);
    if (*cols > secondWidth)
        *cols = secondWidth;
    if (*rows > secondHeight)
        *rows = secondHeight;
}


// repfiles98 0x4159e0: colour-table entries a bitmap header describes.
OD_ADDRESS(0x00733240, 0x1e)
int calc_DIBcolors_(BITMAPINFOHEADER* bmHdr)
{
    int colors = bmHdr->biClrUsed;
    if (!colors)
        colors = bmHdr->biBitCount == victorTrueColor ? 0 : 1 << bmHdr->biBitCount;
    return colors;
}

// The library's version as major (high byte) and minor (low byte), from
// the module's version resource (the /Od game's 0x733260; VICDEFS.H
// declares it).
OD_ADDRESS(0x00733260, 0x9f)
WORD _export WINAPI Victorversion(void)
{
    char path[256];
    DWORD handle;
    UINT length;
    VS_FIXEDFILEINFO* info;
    WORD version = 0;
    DWORD size;
    void* data;
    GetModuleFileNameA(g_victorInstance, path, sizeof(path));
    size = GetFileVersionInfoSizeA(path, &handle);
    if (size) {
        data = malloc(size);
        if (data) {
            if (GetFileVersionInfoA(path, handle, size, data)
                && VerQueryValueA(data, "\\", (void**)&info, &length))
                version = (WORD)(((info->dwFileVersionMS >> 16) & 0xff) << 8
                                 | (info->dwFileVersionMS & 0xff));
            free(data);
        }
    }
    return version;
}

// Victor's module cleanups are reached only through g_victorModuleCleanups,
// which nothing in the linked image reads. The first entry is this member's
// own cleanup, with nothing to release; the eight lock cleanups are defined
// with their locks in the lock members.
VA(0x00603b10, 0x1)  // g_victorModuleCleanups[0]; external Victor library
VA_AT(h3maped, 0x004fc350, 0x1)
VA_AT(h3ccmped, 0x004630b0, 0x1)
OD_ADDRESS(0x00733300, 0x1)
void __cdecl victorReleaseNothing(void)
{
}

// ---------------------------------------------------------------------------
// The rest of this member has no retail body: nothing in the images calls
// these functions, and /OPT:REF drops them (VC5's /O2 implies /Gy). Each is
// reconstructed from the 1997 Victor build `repfiles98.dll` (address given),
// whose image-buffer module holds them beside the retained functions above.
// They keep this member's imports in retail's pull order: the library
// initializer is the dropped writer of the three commons whose GetVersion,
// LoadLibraryA and GetProcAddress open retail's pass-2 KERNEL32 run
// (docs/vc6/victor-library.md, "Period copies of the library"). Internal
// names are ours.



// Image descriptors, allocation, display and library initialization.
#include "va.h"

#include <stdlib.h>
#include <string.h>

#include "victor.h"

// The allocation mode and GDI entry points start at zero until the
// library initializer enables DIB sections.
DATA(0x006abaa4) unsigned int g_victorDibMode;
DATA(0x006abaa8) VictorCreateDibSection g_victorCreateDibSection;
DATA(0x006abaac) VictorSetDibColorTable g_victorSetDibColorTable;

void __cdecl victorReleaseNothing(void);

// One cleanup per module, called in reverse order on the last detach.
DATA(0x0068d278) void (__cdecl* g_victorModuleCleanups[9])(void) = {
    victorReleaseNothing, victorDestroyLock7, victorDestroyLock6,
    victorDestroyLock5, victorDestroyLock4, victorDestroyLock3,
    victorDestroyLock2, victorDestroyLock1, victorDestroyLock0
};

static void __cdecl victorRunModuleCleanups(void)
{
    int i;
    for (i = 8; i >= 0; --i)
        g_victorModuleCleanups[i]();
}

static int g_victorAttachCount = 0;
static HMODULE g_victorGdi;
unsigned int g_victorWindowsVersion;
int g_victorPlatform;
HINSTANCE g_victorInstance;

// Windows 95 and NT 3.50 or later support DIB sections. Enable them only
// when both GDI entry points are available.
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

int __cdecl victorAllocateImage(imgdes* image, int width, int height,
                               int bitsPerPixel, unsigned int useDibSection);

VA(0x00603590, 0x25)  // anchor-caller Bitmap24Bit/Bitmap816::importPCXFile; external Victor library
OD_ADDRESS(0x00732640, 0x25)
int _export WINAPI allocimage(imgdes* image, int width, int length, int bppixel)
{
    return victorAllocateImage(image, width, length, bppixel,
                               g_victorDibMode);
}

// A packed DIB keeps all three parts together. A DIB section supplies
// its own pixel buffer. True-color images have no palette.
//
//    GlobalAlloc                     GDI bitmap
//    [ header | palette | pixels ]
//    [ header | palette ]            [ pixels ]
//      ^        ^                      ^
//      bmh      palette                ibuff (section)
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
        return BAD_BPP;
    if (!width || !height)
        return BAD_RANGE;
    image->colors = bitsPerPixel == victorTrueColor ? 0 : 1 << bitsPerPixel;
    paletteBytes = image->colors * sizeof(RGBQUAD);
    stride = BUFFER_BYTES(bitsPerPixel * width);
    imageBytes = stride * height;
    bytes = sizeof(BITMAPINFOHEADER) + paletteBytes;
    if (!useDibSection)
        bytes += imageBytes;
    header = (BITMAPINFOHEADER*)GlobalLock(GlobalAlloc(GMEM_MOVEABLE, bytes));
    if (!header)
        return BAD_MEM;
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
            return BAD_MEM;
        }
    }
    image->buffwidth = stride;
    image->endx = image->bmh->biWidth - 1;
    image->endy = image->bmh->biHeight - 1;
    return 0;
}

// A global-memory DIB, never a DIB section.
//
// Evidence: repfiles98 0x415868.
OD_ADDRESS(0x00732850, 0x21)
int _export WINAPI allocDIB(imgdes* image, int iwidth, int ilength, int bppixel)
{
    return victorAllocateImage(image, iwidth, ilength, bppixel, 0);
}

// Evidence: repfiles98 0x415884.
OD_ADDRESS(0x00732880, 0x16)
void _export WINAPI copyimgdes(imgdes* srcimg, imgdes* desimg)
{
    memcpy(desimg, srcimg, sizeof(*desimg));
}

// Release both the packed memory and any separately allocated bitmap.
//
// Retail bug: With no bitmap, the size check reads the header before
// testing whether it is valid.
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

// Evidence: repfiles98 0x415900.
OD_ADDRESS(0x00732910, 0x22)
void _export WINAPI imageareatorect(imgdes* image, RECT* rect)
{
    rect->left = image->stx;
    rect->top = image->sty;
    rect->right = image->endx;
    rect->bottom = image->endy;
}

// Evidence: repfiles98 0x415924.
OD_ADDRESS(0x00732940, 0x22)
void _export WINAPI recttoimagearea(RECT* rect, imgdes* image)
{
    image->stx = rect->left;
    image->sty = rect->top;
    image->endx = rect->right;
    image->endy = rect->bottom;
}

// Evidence: repfiles98 0x415948.
OD_ADDRESS(0x00732970, 0x23)
void _export WINAPI setimagearea(imgdes* image, unsigned int stx, unsigned int sty,
                            unsigned int endx, unsigned int endy)
{
    image->stx = stx;
    image->sty = sty;
    image->endx = endx;
    image->endy = endy;
}

// Describes a packed DIB in an image descriptor.
//
// Evidence: repfiles98 0x41596c.
OD_ADDRESS(0x007329a0, 0x8c)
int _export WINAPI setupimgdes(unsigned char* dib, imgdes* image)
{
    BITMAPINFOHEADER* header = (BITMAPINFOHEADER*)dib;
    int colors;
    zeroimgdes(image);
    image->bmh = header;
    if (header->biBitCount == victorFourBitColor)
        return BAD_BPP;
    if (header->biCompression)
        return BAD_DIB;
    colors = calc_DIBcolors_(header);
    image->palette = (RGBQUAD*)(dib + sizeof(BITMAPINFOHEADER));
    image->ibuff = dib + sizeof(BITMAPINFOHEADER) + colors * sizeof(RGBQUAD);
    image->colors = colors;
    image->endx = header->biWidth - 1;
    image->endy = header->biHeight - 1;
    image->buffwidth = BUFFER_BYTES(header->biBitCount * header->biWidth);
    return 0;
}

// Draw the visible portion of the image at (left, top). For a packed
// DIB, temporarily describe just the rows sent to the device.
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
            status = BAD_MEM;
        } else {
            HGDIOBJ bitmap;
            if (*palette)
                memoryPrevious = SelectPalette(memory, *palette, FALSE);
            bitmap = SelectObject(memory, image->hBitmap);
            if (!BitBlt(dc, left, top, columns, rows, memory, x, y, SRCCOPY))
                status = BAD_MEM;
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

// Reduce the visible area to an 8-bit image. Use an optimized palette when
// available, otherwise dither or diffuse the error with the stock colours.
//
// Evidence: repfiles98 0x415bc4.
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
        if (reduction == VIEWOPTPAL && displayBits >= 8)
            status = convertrgbtopalex(256, &area, reduced, 2);
        else {
            int colorMode = displayBits >= 8;
            status = (reduction == VIEWSCATTER ? colorscatter : colordither)(&area, reduced, colorMode);
        }
        if (status)
            freeimage(reduced);
    }
    return status;
}

// Evidence: repfiles98 0x415ca4.
OD_ADDRESS(0x00732a30, 0x2d)
int _export WINAPI viewimage(HWND hwnd, HDC hdc, HPALETTE* hPal, int xpos, int ypos, imgdes* image)
{
    return victorDrawImage(hwnd, hdc, hPal, xpos, ypos, image, 0, 0);
}

// Clip the source and client origins before reducing the visible area.
// For each axis, move the positive difference to the corresponding side.
//
//     image x    client x    first source x    draw at x
//        15          4              11             0
//         4         15               0            11
//
// Retail bug: Failed reduction still releases the temporary descriptor.
// A failed conversion can already have released and cleared it.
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

// Evidence: repfiles98 0x415834.
OD_ADDRESS(0x00732f20, 0x12)
void _export WINAPI zeroimgdes(imgdes* image)
{
    memset(image, 0, sizeof(*image));
}

// Select the bitmap into a memory DC to update its color table.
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
            status = BAD_MEM;
        }
        ReleaseDC(desktop, desktopDc);
    }
    return status;
}

// Normalize both pairs of endpoints before checking the area bounds.
//
// Retail bug: The bit depth is read before the null header check.
VA(0x006038b0, 0xea)  // anchor-caller checkrange1_ + imgdes offsets / IsBadReadPtr
OD_ADDRESS(0x00732fe0, 0xea)
int _export WINAPI checkrange_(imgdes* image)
{
    int status = BAD_IBUF;
    if (!IsBadReadPtr(image->ibuff, 1)) {
        BITMAPINFOHEADER* header;
        unsigned int maxWidth;
        status = 0;
        header = image->bmh;
        maxWidth = header->biBitCount == victorMonochrome ? 65535 : 32768;
        if (!image->ibuff || !header)
            return BAD_RANGE;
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
            return BAD_RANGE;
        if ((unsigned int)(header->biBitCount * header->biWidth / 8)
            > image->buffwidth)
            return BAD_RANGE;
        if (header->biBitCount != victorIndexedColor
            && header->biBitCount != victorTrueColor)
            status = BAD_BPP;
        if (header->biCompression)
            return BAD_DIB;
    }
    return status;
}

VA(0x006039a0, 0x20)  // anchor-caller + bitmap-header semantics; external Victor library
OD_ADDRESS(0x007330d0, 0x20)
int _export WINAPI checkrange1_(imgdes* image)
{
    int status = checkrange_(image);
    if (status == BAD_BPP && image->bmh->biBitCount == victorMonochrome)
        status = 0;
    return status;
}

// A two-entry palette uses black and white. Larger palettes step
// through the available shades of gray.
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
            image->imgtype = IMGTYPE_GRAYSCALE;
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

// Return the smaller of the two inclusive extents on each axis.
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


// Colour-table entries a bitmap header describes.
//
// Evidence: repfiles98 0x4159e0.
OD_ADDRESS(0x00733240, 0x1e)
int calc_DIBcolors_(BITMAPINFOHEADER* bmHdr)
{
    int colors = bmHdr->biClrUsed;
    if (!colors)
        colors = bmHdr->biBitCount == victorTrueColor ? 0 : 1 << bmHdr->biBitCount;
    return colors;
}

// Pack the major and minor file version into the high and low bytes.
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

// The first cleanup slot belongs to this module.
VA(0x00603b10, 0x1)  // g_victorModuleCleanups[0]; external Victor library
VA_AT(h3maped, 0x004fc350, 0x1)
VA_AT(h3ccmped, 0x004630b0, 0x1)
OD_ADDRESS(0x00733300, 0x1)
void __cdecl victorReleaseNothing(void)
{
}

#ifndef HOMM3_VICTOR_H
#define HOMM3_VICTOR_H

#include "pcx.h"

#ifdef __cplusplus
extern "C" {
#endif

// Image dimensions and palette classification from VICDEFS.H.
#define BUFFER_BYTES(bits) ((((bits) + 31) & ~31) >> 3)
#define CALC_WIDTH(image) ((image)->endx - (image)->stx + 1)
#define CALC_HEIGHT(image) ((image)->endy - (image)->sty + 1)
#define IMGTYPE_GRAYSCALE 1
#define isPaletteColorImage(image) \
    ((image)->bmh->biBitCount == 8 && ((image)->imgtype & IMGTYPE_GRAYSCALE) == 0)

int _export WINAPI loadpcxpalette(const char* fname, RGBQUAD* paltab);
// Internal Victor library names are provisional descriptions of the pinned
// retail behavior. Public entry-point spellings remain in pcx.h.
// 0x6035c0: cdecl worker; the wrapper passes the image, dimensions, pixel
// depth, then the process-wide DIB-section mode. It returns an error code.
int __cdecl victorAllocateImage(imgdes* image, int width, int height,
                               int bitsPerPixel, unsigned int useDibSection);
// 0x6038b0: stdcall validator, ret 4. It checks the descriptor/buffer and
// bitmap header, normalizes region endpoints, and returns a signed status.
int _export WINAPI checkrange_(imgdes* image);
int _export WINAPI updatebitmapcolortable(imgdes* image);
void _export WINAPI CreateDefaultPalette_(imgdes* image);
// Provisional identity from the HDC/start/count/RGBQUAD call ABI at
// 0x603871 and 0x603a93: dynamically supplied DIB color-table setter.
typedef UINT (WINAPI *VictorSetDibColorTable)(HDC, UINT, UINT, const RGBQUAD*);
extern VictorSetDibColorTable g_victorSetDibColorTable;
typedef HBITMAP (WINAPI *VictorCreateDibSection)(HDC, const BITMAPINFO*,
                                               UINT, void**, HANDLE, DWORD);
extern VictorCreateDibSection g_victorCreateDibSection;
// Provisional semantic name for the validator's -26 status.
enum { victorUnsupportedBitDepth = -26 };
enum VictorPixelDepth {
    victorMonochrome = 1,
    victorFourBitColor = 4,
    victorIndexedColor = 8,
    victorTrueColor = 24
};
int _export WINAPI checkrange1_(imgdes* image);
void __cdecl set_rows_cols_(imgdes* srcimg, imgdes* desimg,
                                      unsigned int* rows, unsigned int* cols);
int __cdecl victorDecodeRleBytes(unsigned char* destination,
                                 unsigned char* source, int count);
void __cdecl victorUnpackFourPlanes(unsigned char* destination,
                                    const unsigned char* source,
                                    int planeStride, int pixels);
void __cdecl victorConvertRgbPlanesToBgr(unsigned char* destination,
                                       const unsigned char* source, int stride);
void _export WINAPI Store1bppBits_(unsigned char* des,
                                const unsigned char* sbuff, int stx, int bits2mov);
void _export WINAPI Align1bppBits_(unsigned char* dbuff,
                                 const unsigned char* src, int stx, int bits2mov);

// Functions without a retail body (dropped by /OPT:REF) that other members'
// dropped code calls; reconstructed from repfiles98.dll (addresses at the
// definitions). Internal names are ours.
int calc_DIBcolors_(BITMAPINFOHEADER* bmHdr);
int _export WINAPI copyimage(imgdes* srcimg, imgdes* desimg);
int _export WINAPI copyimagebits(imgdes* srcimg, imgdes* desimg);
void _export WINAPI copyimagepalette(imgdes* srcimg, imgdes* desimg);
void victorClearBits(unsigned char* destination, int offset, int count);
// A resampling bit map: bit i of m_steps (from the top bit of the first
// byte) says whether step i takes a new pixel. m_enlarge is 1 when the
// target is the longer length.
typedef struct VictorScaleMap {
    unsigned char* m_steps;
    unsigned int m_count;
    int m_enlarge;
} VictorScaleMap;
void victorBuildScaleMap(VictorScaleMap* map, int length, int sourceLength);
void _export WINAPI zeroimgdes(imgdes* image);
int _export WINAPI allocDIB(imgdes* image, int iwidth, int ilength, int bppixel);
void _export WINAPI copyimgdes(imgdes* srcimg, imgdes* desimg);
void _export WINAPI setimagearea(imgdes* image, unsigned int stx, unsigned int sty,
                            unsigned int endx, unsigned int endy);
int _export WINAPI victowinpal(imgdes* srcimg, HPALETTE* hPal);
int _export WINAPI convertrgbtopalex(int palcolors, imgdes* srcimg, imgdes* desimg, int mode);
int _export WINAPI convertpaltorgb(imgdes* srcimg, imgdes* desimg);
int _export WINAPI matchcolorimageex(imgdes* srcimg, imgdes* desimg, int mode);
int SelectPalette_(imgdes* srcimg, imgdes* desimg,
                                unsigned int palcolors);
int _export WINAPI colordither(imgdes* srcimg, imgdes* desimg, int colorMode);
int _export WINAPI colorscatter(imgdes* srcimg, imgdes* desimg, int colorMode);
void ConvertPalToRGB_(unsigned char* buff, int pels2conv, const RGBQUAD* palette);
int _export WINAPI defaultpalette(imgdes* srcimg);
int _export WINAPI rainbowpalette(imgdes* srcimg);
// The palette member's colour tables (docs/vc6/victor-library.md).
extern const unsigned char g_victorRgbToVgaIndex[8];
extern const unsigned char g_victorColorCubeIndices[216];
extern const unsigned char g_victorOrderedDither[64];
extern const unsigned char g_victorDivide51[256];
extern const unsigned char g_victorModulo51[256];
// VICDEFS.H, "Local routines": runs an operation on 24-bit images over a
// palette image. `ipfct` is called with the extra arguments (one per
// character of szTypes), then the RGB source and destination.
int _cdecl processPaletteColorImage(int (WINAPI *ipfct)(), imgdes* srcimg,
                                    imgdes* desimg, char* szTypes, ...);
void victorSetupDiffusion(int stride, int step);
void victorDitherRow(unsigned char* destination, const unsigned char* source,
                     unsigned int width, int y, const unsigned char* matrix);
void victorDiffuseRow(unsigned char* destination, unsigned char* errors,
                      int width, int y);

// The row-combining driver of the two-image operations (addimage,
// wtaverage, cover and the rest): each row of the two sources, palette
// rows expanded to RGB, goes through the operation into the destination.
// VICDEFS.H gives the callback three mutable byte pointers and an int.
typedef void (*VictorRowOperation)(unsigned char* first,
                                   unsigned char* second,
                                   unsigned char* destination,
                                   int count);
int twoimagefcts_(imgdes* srcimg, imgdes* oprimg, imgdes* desimg,
                  VictorRowOperation twofct, BOOL allowOneBitFctn);

// Provisional role name. The allocation worker uses the fifth argument to
// select a DIB section versus a single global-memory allocation.
extern unsigned int g_victorDibMode;

// Victor's per-module lock, as VICDEFS.H (4.11 and 4.25) declares it. Each
// of the eight cleanups at 0x604620..0x604700 runs `if (initialized) {
// DeleteCriticalSection(&cs); initialized = 0; }` on one record, the flag
// at +0x18. Modules enter and leave through the two macros, which
// initialize the section on first use.
// Each module defines its lock with an initializer: the period DLLs keep
// every lock in .data (4.11: colour matching 0x41e108, cover 0x41e12c,
// print 0x41e184, BMP 0x41e258, JPEG 0x41e678, TGA 0x41e70c, TIFF
// 0x41ea30, wtaverage 0x41f080), and VC5 emits an all-zero initializer
// into .bss behind the object's uninitialized statics. Retail has each lock
// there: behind the two weights, cover's two values, the six colour-matching
// pointers, the print state's 36 bytes and the seven TGA and BMP values,
// the sizes of those modules' .bss in the 4.11 and 4.25 DLLs.
typedef struct {
    CRITICAL_SECTION cs;
    BOOL initialized;
} VIC_CRITICAL_SECTION;
SIZE(VIC_CRITICAL_SECTION, 0x1c);

#define ENTER_CRITICAL_SECTION(critSect) \
    if (critSect.initialized == FALSE) { \
        InitializeCriticalSection(&critSect.cs); \
        critSect.initialized = TRUE; \
    } \
    EnterCriticalSection(&critSect.cs)
#define LEAVE_CRITICAL_SECTION(critSect) \
    LeaveCriticalSection(&critSect.cs)

// Victor module cleanups reached only through g_victorModuleCleanups:
// 0x603b10 is a bare `ret`; victorDestroyLock<N> is the cleanup of the Nth
// VIC_CRITICAL_SECTION by address, defined with its lock in the member that owns it
// (locks 0..7: wtavg.c, cover.c, colproc.c,
// prtimage.c, savejpg.c, savetif.c, savetga.c,
// savebmp.c). Names are invented.
void __cdecl victorReleaseNothing(void);
void __cdecl victorDestroyLock0(void);
void __cdecl victorDestroyLock1(void);
void __cdecl victorDestroyLock2(void);
void __cdecl victorDestroyLock3(void);
void __cdecl victorDestroyLock4(void);
void __cdecl victorDestroyLock5(void);
void __cdecl victorDestroyLock6(void);
void __cdecl victorDestroyLock7(void);

#ifdef __cplusplus
}
#endif

#endif

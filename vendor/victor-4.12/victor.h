#ifndef HOMM3_VICTOR_H
#define HOMM3_VICTOR_H

#include "pcx.h"

#ifdef __cplusplus
extern "C" {
#endif

// PCX disk header. Field roles and offsets follow the retail reader;
// names are provisional. Natural WORD alignment gives the 128-byte layout.
typedef struct VictorPcxHeader {
    unsigned char m_manufacturer;
    unsigned char m_version;
    unsigned char m_encoding;
    unsigned char m_bitsPerPixel;
    unsigned short m_minX, m_minY, m_maxX, m_maxY;
    unsigned short m_horizontalDpi, m_verticalDpi;
    unsigned char m_palette[48];
    unsigned char m_reserved, m_planes;
    unsigned short m_bytesPerLine, m_paletteType;
    unsigned short m_screenWidth, m_screenHeight;
    unsigned char m_filler[54];
} VictorPcxHeader;
enum { victorPcxManufacturer = 10, victorPcxRleEncoding = 1,
       victorPcxEgaPlanes = 4, victorPcxVersionWithPalette = 2,
       victorPcxVersionThree = 5, victorPcxRgbPlanes = 3,
       victorPcxExtendedPaletteMarker = 12, victorPcxExtendedColors = 256,
       victorPcxHeaderColors = 16 };
int __stdcall victorReadPcxPalette(const char* filename, RGBQUAD* palette);
enum VictorPcxDecodeMode {
    victorPcxInvalidMode = -16,
    victorPcxIndexedMode = 1,
    victorPcxMonochromeMode = 2,
    victorPcxFourPlaneMode = 3,
    victorPcxNibbleMode = 4,
    victorPcxRgbMode = 5
};
enum { victorPcxInputCapacity = 65540, victorPcxMonochromeColors = 2,
       victorImageGrayscale = 1, victorPcxSinglePlane = 1 };

// Internal Victor library names are provisional descriptions of the pinned
// retail behavior. Public entry-point spellings remain in pcx.h.
// 0x6035c0: cdecl worker; the wrapper passes the image, dimensions, pixel
// depth, then the process-wide DIB-section mode. It returns an error code.
int __cdecl victorAllocateImage(imgdes* image, int width, int height,
                               int bitsPerPixel, unsigned int useDibSection);
// 0x6038b0: stdcall validator, ret 4. It checks the descriptor/buffer and
// bitmap header, normalizes region endpoints, and returns a signed status.
int __stdcall victorValidateImage(imgdes* image);
int __stdcall victorUploadPalette(imgdes* image);
void __stdcall victorInitializeGrayscalePalette(imgdes* image);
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
int __stdcall victorValidateBitmap(imgdes* image);
void __cdecl victorMinimumDimensions(imgdes* first, imgdes* second,
                                      unsigned int* height, unsigned int* width);
int __cdecl victorDecodeRleBytes(unsigned char* destination,
                                 unsigned char* source, int count);
void __cdecl victorUnpackFourPlanes(unsigned char* destination,
                                    const unsigned char* source,
                                    int planeStride, int pixels);
void __cdecl victorConvertRgbPlanesToBgr(unsigned char* destination,
                                       const unsigned char* source, int stride);
void __stdcall victorInsertBits(unsigned char* destination,
                                const unsigned char* source, int offset, int count);
void __stdcall victorExtractBits(unsigned char* destination,
                                 const unsigned char* source, int offset, int count);

// Functions without a retail body (dropped by /OPT:REF) that other members'
// dropped code calls; reconstructed from repfiles98.dll (addresses at the
// definitions). Internal names are ours.
int __stdcall victorBitmapColors(const BITMAPINFOHEADER* header);
int __stdcall copyimage(imgdes* source, imgdes* destination);
int __stdcall copyimagebits(imgdes* source, imgdes* destination);
void __stdcall copyimagepalette(imgdes* source, imgdes* destination);
void __stdcall victorClearBits(unsigned char* destination, int offset, int count);
// A resampling bit map: bit i of m_steps (from the top bit of the first
// byte) says whether step i takes a new pixel. m_enlarge is 1 when the
// target is the longer length.
typedef struct VictorScaleMap {
    unsigned char* m_steps;
    unsigned int m_count;
    int m_enlarge;
} VictorScaleMap;
void __stdcall victorBuildScaleMap(VictorScaleMap* map, int length, int sourceLength);
void __stdcall zeroimgdes(imgdes* image);
int __stdcall allocDIB(imgdes* image, int width, int height, int bitsPerPixel);
void __stdcall copyimgdes(imgdes* source, imgdes* destination);
void __stdcall setimagearea(imgdes* image, unsigned int stx, unsigned int sty,
                            unsigned int endx, unsigned int endy);
int __stdcall victowinpal(imgdes* image, HPALETTE* palette);
int __stdcall convertrgbtopalex(int colors, imgdes* source, imgdes* destination, int mode);
int __stdcall convertpaltorgb(imgdes* source, imgdes* destination);
int __stdcall matchcolorimageex(imgdes* source, imgdes* destination, int mode);
int __stdcall victorBuildOptimizedPalette(imgdes* source, imgdes* destination,
                                          unsigned int colors);
int __stdcall colordither(imgdes* source, imgdes* destination, int mode);
int __stdcall colorscatter(imgdes* source, imgdes* destination, int mode);
void __stdcall victorExpandPalette(unsigned char* pixels, int count, const RGBQUAD* palette);
int __stdcall defaultpalette(imgdes* image);
int __stdcall rainbowpalette(imgdes* image);
// The palette member's colour tables (docs/vc6/victor-library.md).
extern const unsigned char g_victorRgbToVgaIndex[8];
extern const unsigned char g_victorColorCubeIndices[216];
extern const unsigned char g_victorOrderedDither[64];
extern const unsigned char g_victorDivide51[256];
extern const unsigned char g_victorModulo51[256];
// An operation on 24-bit images, called with zero to three extra arguments
// and then its source and destination.
typedef int (__stdcall* VictorImageOperation)();
void __stdcall victorSetupDiffusion(int stride, int step);
void __stdcall victorDitherRow(unsigned char* destination, const unsigned char* source,
                               unsigned int width, int y, const unsigned char* matrix);
void __stdcall victorDiffuseRow(unsigned char* destination, unsigned char* errors,
                                int width, int y);

// The row-combining driver of the two-image operations (addimage,
// wtaverage, cover and the rest): each row of the two sources, palette
// rows expanded to RGB, goes through the operation into the destination.
typedef void (__stdcall* VictorRowOperation)(const unsigned char* first,
                                             const unsigned char* second,
                                             unsigned char* destination,
                                             unsigned int count);
int __stdcall victorCombineImages(imgdes* first, imgdes* second, imgdes* destination,
                                  VictorRowOperation operation, int allowMonochrome);

// Provisional role name. The allocation worker uses the fifth argument to
// select a DIB section versus a single global-memory allocation.
extern unsigned int g_victorDibMode;

// Victor's per-module lock: each of eight unrecovered cleanups at
// 0x604620..0x604700 runs `if (m_initialized) { DeleteCriticalSection(
// &m_section); m_initialized = 0; }` on one record, the flag at +0x18.
// Original: VIC_CRITICAL_SECTION { CRITICAL_SECTION cs; BOOL initialized; }
// (VICDEFS.H 4.11); our member names are invented.
// Each module defines its lock with an initializer: the period DLLs keep
// every lock in .data (4.11: colour matching 0x41e108, cover 0x41e12c,
// print 0x41e184, BMP 0x41e258, JPEG 0x41e678, TGA 0x41e70c, TIFF
// 0x41ea30, wtaverage 0x41f080), and VC5 emits an all-zero initializer
// into .bss behind the object's uninitialized statics. Retail has each lock
// there: behind the two weights, cover's two values, the six colour-matching
// pointers, the print state's 36 bytes and the seven TGA and BMP values,
// the sizes of those modules' .bss in the 4.11 and 4.25 DLLs.
typedef struct VictorLock {
    CRITICAL_SECTION m_section;
    int m_initialized;
} VictorLock;
SIZE(VictorLock, 0x1c);

// Victor module cleanups reached only through g_victorModuleCleanups:
// 0x603b10 is a bare `ret`; victorDestroyLock<N> is the cleanup of the Nth
// VictorLock by address, defined with its lock in the member that owns it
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

// TIFF 6.0 field layouts. The in-memory IFD image keeps the on-disk packing
// (2-byte count, 12-byte entries at 2-byte offsets, next-IFD offset).
#pragma pack(push, 2)
typedef struct VictorTiffEntry {
    unsigned short m_tag;
    unsigned short m_type;
    unsigned long m_count;
    unsigned long m_value;
} VictorTiffEntry;
typedef struct VictorTiffIfd {
    unsigned short m_count;
    VictorTiffEntry m_entries[19];
    unsigned long m_nextIfd;
} VictorTiffIfd;
#pragma pack(pop)
SIZE(VictorTiffIfd, 0xea);
// A 16-byte tag row; the last dword is zero in every retail row and its
// role is unknown. Type and member names are invented.
typedef struct VictorTiffTagDefault {
    unsigned short m_tag;
    unsigned short m_type;
    unsigned long m_count;
    unsigned long m_value;
    unsigned long m_reserved;
} VictorTiffTagDefault;
SIZE(VictorTiffTagDefault, 0x10);

#ifdef __cplusplus
}
#endif

#endif

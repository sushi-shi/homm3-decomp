#ifndef HOMM3_VICTOR_H
#define HOMM3_VICTOR_H

#include "pcx.h"

#ifdef __cplusplus
extern "C" {
#endif

// Image dimensions and palette classification.
//
// Evidence: Victor 4.11 VICDEFS.H.
#define BUFFER_BYTES(bits) ((((bits) + 31) & ~31) >> 3)
#define CALC_WIDTH(image) ((image)->endx - (image)->stx + 1)
#define CALC_HEIGHT(image) ((image)->endy - (image)->sty + 1)
#define IMGTYPE_GRAYSCALE 1
#define isPaletteColorImage(image) \
    ((image)->bmh->biBitCount == 8 && ((image)->imgtype & IMGTYPE_GRAYSCALE) == 0)

int _export WINAPI checkrange_(imgdes* image);
int _export WINAPI updatebitmapcolortable(imgdes* image);
void _export WINAPI CreateDefaultPalette_(imgdes* image);
// Resolve both GDI functions at run time on systems with DIB sections.
typedef UINT (WINAPI *VictorSetDibColorTable)(HDC, UINT, UINT, const RGBQUAD*);
extern VictorSetDibColorTable g_victorSetDibColorTable;
typedef HBITMAP (WINAPI *VictorCreateDibSection)(HDC, const BITMAPINFO*,
                                               UINT, void**, HANDLE, DWORD);
extern VictorCreateDibSection g_victorCreateDibSection;
// Victor 4.11 status codes used by these modules.
#define BAD_RANGE    -1
#define BAD_DSK      -3
#define BAD_OPN      -4
#define BAD_FAC      -5
#define BAD_TIFF     -6
#define BAD_CMP      -9
#define BAD_CRT      -10
#define BAD_DIB      -12
#define BAD_MEM      -14
#define BAD_PCX      -16
#define PRT_ERR      -18
#define BAD_TGA      -25
#define BAD_BPP      -26
#define BAD_BMP      -27
#define BAD_IBUF     -42
#define BAD_JPEG     -43
#define TOO_CPLX     -44
#define TIFF_NOPAGE  -51
#define BAD_PTR      -52

#define PRTDEFAULT   0
#define PRTHALFTONE  1
#define PRTSCATTER   2
#define COLORSCATTER16  0
#define COLORSCATTER256 1
#define COLORDITHER16   COLORSCATTER16
#define COLORDITHER256  COLORSCATTER256

// A colour-matching mode is a number from 0 to 3: the octree without and
// with error diffusion, then the sorted palette without and with it.
//
// Evidence: VICDEFS.H names the modes in the enumeration CR_VAR
// (CR_OCTREENODIFF, CR_OCTREEDIFF, CR_TSDNODIFF, CR_TSDDIFF, bounded by
// CR_LOW and CR_HIGH). Declaring it here gives every module six more
// symbols. VC5 then assigns other registers in victorAddTreeColors (SoD
// 3.1 0x734ff0), whose section shrinks from 304 to 288 bytes and changes
// which folded copies the stock link keeps. See docs/vc6/victor-library.md.

#define VIEWOPTPAL  0
#define VIEWDITHER  1
#define VIEWSCATTER 2

enum VictorPixelDepth {
    victorMonochrome = 1,
    victorFourBitColor = 4,
    victorIndexedColor = 8,
    victorTrueColor = 24
};
int _export WINAPI checkrange1_(imgdes* image);
void __cdecl set_rows_cols_(imgdes* srcimg, imgdes* desimg,
                                      unsigned int* rows, unsigned int* cols);
void _export WINAPI Store1bppBits_(unsigned char* des,
                                unsigned char* sbuff, int stx, int bits2mov);
void _export WINAPI Align1bppBits_(unsigned char* dbuff,
                                 unsigned char* src, int stx, int bits2mov);

int calc_DIBcolors_(BITMAPINFOHEADER* bmHdr);
int _export WINAPI copyimage(imgdes* srcimg, imgdes* desimg);
int _export WINAPI copyimagebits(imgdes* srcimg, imgdes* desimg);
void _export WINAPI copyimagepalette(imgdes* srcimg, imgdes* desimg);
// Evidence: VICDEFS.H lists this bit-run writer among the local routines.
void drawRepBits_(int bitpos, unsigned char* dbuff, int bits2wrt, int bits2unpack);
void victorClearBits(unsigned char* destination, int offset, int count);
// A resampling bit map: bit i of m_steps (from the top bit of the first
// byte) says whether step i takes a new pixel. m_enlarge is 1 when the
// target is the longer length.
typedef struct VictorScaleMap {
    unsigned char* m_steps;
    unsigned int m_count;
    int m_enlarge;
} VictorScaleMap;
void generate_ftable(VictorScaleMap* map, int length, int sourceLength);
void _export WINAPI zeroimgdes(imgdes* image);
int _export WINAPI allocDIB(imgdes* image, int iwidth, int ilength, int bppixel);
void _export WINAPI copyimgdes(imgdes* srcimg, imgdes* desimg);
void _export WINAPI setimagearea(imgdes* image, unsigned int stx, unsigned int sty,
                            unsigned int endx, unsigned int endy);
int _export WINAPI victowinpal(imgdes* srcimg, HPALETTE* hPal);
int _export WINAPI convertrgbtopalex(int palcolors, imgdes* srcimg, imgdes* desimg, int mode);
int _export WINAPI convertpaltorgb(imgdes* srcimg, imgdes* desimg);
int _export WINAPI matchcolorimageex(imgdes* srcimg, imgdes* desimg, int mode);
int _export WINAPI usetable(const unsigned char* redtab, const unsigned char* grntab,
                            const unsigned char* blutab, imgdes* srcimg, imgdes* desimg);
int table_mod_(const unsigned char* redtab, const unsigned char* grntab,
               const unsigned char* blutab, imgdes* srcimg, imgdes* desimg);
int SelectPalette_(imgdes* srcimg, imgdes* desimg, int palcolors);
int _export WINAPI colordither(imgdes* srcimg, imgdes* desimg, int colorMode);
int _export WINAPI colorscatter(imgdes* srcimg, imgdes* desimg, int colorMode);
void ConvertPalToRGB_(unsigned char* buff, unsigned int pels2conv, RGBQUAD* palette);
int _export WINAPI defaultpalette(imgdes* srcimg);
int _export WINAPI rainbowpalette(imgdes* srcimg);
// Shared palette tables.
extern const unsigned char g_victorRgbToVgaIndex[8];
extern const unsigned char g_victorColorCubeIndices[216];
extern const unsigned char g_victorOrderedDither[64];
extern const unsigned char g_victorDivide51[256];
extern const unsigned char g_victorModulo51[256];
// Run a 24-bit operation on an indexed image. Pass ipfct one extra argument
// per character of szTypes, followed by the RGB source and destination.
//
// Evidence: VICDEFS.H lists this function among the local routines.
int _cdecl processPaletteColorImage(int (WINAPI *ipfct)(), imgdes* srcimg,
                                    imgdes* desimg, char* szTypes, ...);
void victorSetupDiffusion(int stride, int step);
void victorDitherRow(unsigned char* destination, const unsigned char* source,
                     unsigned int width, int y, const unsigned char* matrix);
void victorDiffuseRow(unsigned char* destination, unsigned char* errors,
                      int width, int y);

// Two-image operations can use the second input row as their output.
typedef void (*VictorRowOperation)(unsigned char* first,
                                   unsigned char* second,
                                   unsigned char* destination,
                                   int count);
int twoimagefcts_(imgdes* srcimg, imgdes* oprimg, imgdes* desimg,
                  VictorRowOperation twofct, BOOL allowOneBitFctn);

extern unsigned int g_victorDibMode;

// Each module initializes its critical section on first use.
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

// Each module releases its own lock through the cleanup table.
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

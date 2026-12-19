// Victor image overlay.
//
// Evidence: Complete retains the lock cleanup. Chinese SoD 3.1 retains both
// overlay functions as well.
#include "va.h"

#include <string.h>

#include "victor.h"

// Entry 7 of g_victorModuleCleanups.
DATA(0x006aad60) static VIC_CRITICAL_SECTION g_victorLock1 = { 0 };

// One overlay at a time holds the lock.
static int Threshold;
static int g_victorCoverPixelBytes;

// Dead in retail (never called; SoD 3.1 /Od 0x7343e0, unconfirmed in Complete):
// The second pixel covers the first when its mean exceeds the threshold.
//
// Evidence: The DOS library names covertwo and Threshold. Its Borland build
// takes the blue byte first. A local byte pointer as in SAVERGB.C reproduces
// the Win32 red, green, blue loads (SoD 0x734432, VIC32__.DLL 0x403fe8).
// Indexing all three from obuff reverses the first two loads in VC5.
OD_ADDRESS(0x007343e0, 0x92)
static void covertwo(unsigned char* sbuff, unsigned char* obuff,
                     unsigned char* dbuff, int cols)
{
    unsigned int sum;
    unsigned int limit;

    cols /= g_victorCoverPixelBytes;
    limit = Threshold * g_victorCoverPixelBytes;
    while (cols--) {
        if (g_victorCoverPixelBytes == 1) {
            *dbuff = *obuff > (unsigned char)limit ? *obuff : *sbuff;
        } else {
            unsigned char* bptr = obuff;
            sum = *bptr++;
            sum += bptr[0] + bptr[1];
            memcpy(dbuff, sum > limit ? obuff : sbuff, 3);
        }
        sbuff += g_victorCoverPixelBytes;
        obuff += g_victorCoverPixelBytes;
        dbuff += g_victorCoverPixelBytes;
    }
}

// Overlay pixels from the second image wherever their mean exceeds the
// threshold (0..255).
//
// Evidence: repfiles98 0x404058 (exported).
OD_ADDRESS(0x00734350, 0x8c)
int _export WINAPI cover(const int thres, imgdes* srcimg, imgdes* oprimg, imgdes* desimg)
{
    int status;
    if (thres < 0 || thres > 255)
        return BAD_FAC;
    ENTER_CRITICAL_SECTION(g_victorLock1);
    Threshold = thres;
    g_victorCoverPixelBytes = srcimg->bmh->biBitCount >> 3;
    status = twoimagefcts_(srcimg, oprimg, desimg, covertwo, 0);
    LEAVE_CRITICAL_SECTION(g_victorLock1);
    return status;
}

// Evidence: repfiles98 0x4040e4.
VA(0x00604640, 0x1f)  // g_victorModuleCleanups[7]; external Victor library
VA_AT(h3maped, 0x004fce80, 0x1f)
VA_AT(h3ccmped, 0x00463be0, 0x1f)
OD_ADDRESS(0x00734480, 0x1f)
void __cdecl victorDestroyLock1(void)
{
    if (g_victorLock1.initialized) {
        DeleteCriticalSection(&g_victorLock1.cs);
        g_victorLock1.initialized = 0;
    }
}

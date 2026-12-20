// Victor image overlay.
#include "va.h"

#include <string.h>

#include "victor.h"

// Entry 7 of g_victorModuleCleanups.
static VIC_CRITICAL_SECTION g_victorLock1 = { 0 };

// One overlay at a time holds the lock.
static int Threshold;
static int g_victorCoverPixelBytes;

// Never called.
// The second pixel covers the first when its mean exceeds the threshold.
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

void __cdecl victorDestroyLock1(void)
{
    if (g_victorLock1.initialized) {
        DeleteCriticalSection(&g_victorLock1.cs);
        g_victorLock1.initialized = 0;
    }
}

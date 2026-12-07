// Reconstructed Victor `cover` module (Catenary Systems): lock 1 of the
// library's cleanup table (docs/vc6/victor-library.md, "The cleanup table
// and the lock members"). Retail links only the lock cleanup: nothing in
// the images overlays images, so /OPT:REF drops `cover` and its row kernel
// (VC5's /O2 implies /Gy). The member has no .data or .rdata; its state is
// .bss (not claimed). The bodies are reconstructed from the 1997 Victor
// build `repfiles98.dll` (addresses below). Internal names are
// ours where VICDEFS.H gives none.
#include "va.h"

#include "victor.h"

// The module's lock and its cleanup, entry 7 of g_victorModuleCleanups:
// the table pulls this member through it (docs/vc6/victor-library.md).
// Retail places the lock in this member's .bss, behind the uninitialized
// statics (an explicit zero, see VIC_CRITICAL_SECTION in victor.h).
DATA(0x006aad60) static VIC_CRITICAL_SECTION g_victorLock1 = { 0 };


// The threshold and the pixel size of one overlay at a time under the
// lock.
static int g_victorCoverThreshold;
static int g_victorCoverPixelBytes;

// repfiles98 0x403fc0: one row of the overlay: each pixel of the second
// image brighter than the threshold covers the first's.
static void victorCoverRow(const unsigned char* first, const unsigned char* second,
                           unsigned char* destination, unsigned int count)
{
    int pixels = (int)count / g_victorCoverPixelBytes;
    int limit = g_victorCoverPixelBytes * g_victorCoverThreshold;
    while (pixels--) {
        if (g_victorCoverPixelBytes == 1) {
            if ((unsigned char)limit < *second)
                *destination = *second;
            else
                *destination = *first;
        } else {
            const unsigned char* source = second;
            if ((unsigned int)(second[2] + second[1] + second[0])
                <= (unsigned int)limit)
                source = first;
            destination[0] = source[0];
            destination[1] = source[1];
            destination[2] = source[2];
        }
        first += g_victorCoverPixelBytes;
        second += g_victorCoverPixelBytes;
        destination += g_victorCoverPixelBytes;
    }
}

// repfiles98 0x404058 (exported): the second image over the first where it
// is brighter than the threshold (0..255).
OD_ADDRESS(0x00734350, 0x8c)
int _export WINAPI cover(int thres, imgdes* srcimg, imgdes* oprimg, imgdes* desimg)
{
    int status;
    if (thres < 0 || thres > 255)
        return -5;
    ENTER_CRITICAL_SECTION(g_victorLock1);
    g_victorCoverThreshold = thres;
    g_victorCoverPixelBytes = srcimg->bmh->biBitCount >> 3;
    status = twoimagefcts_(srcimg, oprimg, desimg, victorCoverRow, 0);
    LEAVE_CRITICAL_SECTION(g_victorLock1);
    return status;
}

// repfiles98 0x4040e4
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

// Reconstructed Victor weighted-average module (Catenary Systems): lock 0
// of the library's cleanup table (docs/vc6/victor-library.md, "The cleanup
// table and the lock members"). Retail links only the lock cleanup:
// nothing in the images averages images, so /OPT:REF drops `wtaverage` and
// its row kernel (VC5's /O2 implies /Gy). The member has no .data or
// .rdata. The two weights are in .bss. The 1991 WTAVG.C supplies their
// names and the 3.1 archive gives their order immediately before the lock.
#include "va.h"

#include "victor.h"

// The module's lock and its cleanup, entry 8 of g_victorModuleCleanups:
// the table pulls this member through it (docs/vc6/victor-library.md).
// Retail places the lock in this member's .bss, behind the uninitialized
// statics (an explicit zero, see VIC_CRITICAL_SECTION in victor.h).
DATA(0x006aad38) static VIC_CRITICAL_SECTION g_victorLock0 = { 0 };


// The two weights, in percent, of one average at a time under the lock.
static int Weight;
static int Diff;

// Dead in retail (never called, SoD 3.1 /Od 0x7342d0, unconfirmed):
// The 1991 WTAVG.C names the row operation and advances the three
// pointers separately after storing each pixel.
OD_ADDRESS(0x007342d0, 0x54)
static void wtavgtwo(const unsigned char* sbuff, const unsigned char* obuff,
                     unsigned char* dbuff, unsigned int cols)
{
    while (cols--) {
        *dbuff = (unsigned char)((*sbuff * Weight + *obuff * Diff) / 100);
        ++sbuff;
        ++obuff;
        ++dbuff;
    }
}

// Dead in retail (never called, SoD 3.1 /Od 0x734240, unconfirmed):
// Use prct percent of the first image and the balance of the second.
OD_ADDRESS(0x00734240, 0x83)
int _export WINAPI wtaverage(int prct, imgdes* srcimg, imgdes* oprimg, imgdes* desimg)
{
    int status;
    if (prct < 0 || prct > 100)
        return -5;
    ENTER_CRITICAL_SECTION(g_victorLock0);
    Weight = prct;
    Diff = 100 - prct;
    status = twoimagefcts_(srcimg, oprimg, desimg, wtavgtwo, 0);
    LEAVE_CRITICAL_SECTION(g_victorLock0);
    return status;
}

// repfiles98 0x416268
VA(0x00604620, 0x1f)  // g_victorModuleCleanups[8]; external Victor library
VA_AT(h3maped, 0x004fce60, 0x1f)
VA_AT(h3ccmped, 0x00463bc0, 0x1f)
OD_ADDRESS(0x00734330, 0x1f)
void __cdecl victorDestroyLock0(void)
{
    if (g_victorLock0.initialized) {
        DeleteCriticalSection(&g_victorLock0.cs);
        g_victorLock0.initialized = 0;
    }
}

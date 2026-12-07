// Reconstructed Victor weighted-average module (Catenary Systems): lock 0
// of the library's cleanup table (docs/vc6/victor-library.md, "The cleanup
// table and the lock members"). Retail links only the lock cleanup:
// nothing in the images averages images, so /OPT:REF drops `wtaverage` and
// its row kernel (VC5's /O2 implies /Gy). The member has no .data or
// .rdata; its weights are .bss (not claimed). The bodies are reconstructed
// from the 1997 Victor build `repfiles98.dll` (addresses below). Internal names are
// ours where VICDEFS.H gives none.
#include "va.h"

#include "victor.h"

// The module's lock and its cleanup, entry 8 of g_victorModuleCleanups:
// the table pulls this member through it (docs/vc6/victor-library.md).
// Retail places the lock in this member's .bss, behind the uninitialized
// statics (an explicit zero, see VIC_CRITICAL_SECTION in victor.h).
DATA(0x006aad38) static VIC_CRITICAL_SECTION g_victorLock0 = { 0 };


// The two weights, in percent, of one average at a time under the lock.
static int g_victorFirstWeight;
static int g_victorSecondWeight;

// repfiles98 0x416198: one row of the weighted average.
static void victorAverageRow(const unsigned char* first, const unsigned char* second,
                             unsigned char* destination, unsigned int count)
{
    while (count--) {
        *destination++ = (unsigned char)((*second++ * g_victorSecondWeight + *first++ * g_victorFirstWeight) / 100);
    }
}

// repfiles98 0x4161e8 (exported): the destination area as the first
// image's weight (0..100 percent) of the first plus the rest of the second.
OD_ADDRESS(0x00734240, 0x83)
int _export WINAPI wtaverage(int prct, imgdes* srcimg, imgdes* oprimg, imgdes* desimg)
{
    int status;
    if (prct < 0 || prct > 100)
        return -5;
    ENTER_CRITICAL_SECTION(g_victorLock0);
    g_victorFirstWeight = prct;
    g_victorSecondWeight = 100 - prct;
    status = twoimagefcts_(srcimg, oprimg, desimg, victorAverageRow, 0);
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

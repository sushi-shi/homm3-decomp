// A weighted sum of two images, evaluated one byte at a time.
#include "va.h"

#include "victor.h"

DATA(0x006aad38) static VIC_CRITICAL_SECTION g_victorLock0 = { 0 };


// The two weights, in percent, of one average at a time under the lock.
static int Weight;
static int Diff;

// Dead in retail (never called; SoD 3.1 /Od 0x7342d0, unconfirmed in Complete):
// The second input can also be the output.
OD_ADDRESS(0x007342d0, 0x54)
static void wtavgtwo(unsigned char* sbuff, unsigned char* obuff,
                     unsigned char* dbuff, int cols)
{
    while (cols--) {
        *dbuff = (unsigned char)((*sbuff * Weight + *obuff * Diff) / 100);
        ++sbuff;
        ++obuff;
        ++dbuff;
    }
}

// Dead in retail (never called; SoD 3.1 /Od 0x734240, unconfirmed in Complete):
// Use prct percent of the first image and the balance of the second.
OD_ADDRESS(0x00734240, 0x83)
int _export WINAPI wtaverage(const int prct, imgdes* srcimg, imgdes* oprimg, imgdes* desimg)
{
    int status;
    if (prct < 0 || prct > 100)
        return BAD_FAC;
    ENTER_CRITICAL_SECTION(g_victorLock0);
    Weight = prct;
    Diff = 100 - prct;
    status = twoimagefcts_(srcimg, oprimg, desimg, wtavgtwo, 0);
    LEAVE_CRITICAL_SECTION(g_victorLock0);
    return status;
}

// Evidence: repfiles98 0x416268.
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

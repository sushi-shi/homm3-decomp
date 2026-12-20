// A weighted sum of two images, evaluated one byte at a time.
#include "va.h"

#include "victor.h"

static VIC_CRITICAL_SECTION g_victorLock0 = { 0 };

// The two weights, in percent, of one average at a time under the lock.
static int Weight;
static int Diff;

// Never called.
// The second input can also be the output.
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

// Never called.
// Use prct percent of the first image and the balance of the second.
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

void __cdecl victorDestroyLock0(void)
{
    if (g_victorLock0.initialized) {
        DeleteCriticalSection(&g_victorLock0.cs);
        g_victorLock0.initialized = 0;
    }
}

// Reconstructed Victor Image Processing Library member (Catenary Systems):
// the TGA module (lock 6), of which only the data and the lock cleanup are linked.
// The original source and object names are unknown; see "Library members"
// in docs/vc6/victor-library.md for how retail fixes this member's place.
#include "va.h"

#include "victor.h"

// TGA 2.0 footer signature and the software name.
DATA(0x0068d740) char g_victorTgaSignature[18] = "TRUEVISION-XFILE.";
DATA(0x0068d754) const char* g_victorSoftwareName =
    DATA_COMPGEN(0x0068d758, victorImageText, "Victor Image");

// The module's lock and its cleanup, entry 2 of g_victorModuleCleanups:
// the table pulls this member through it (docs/vc6/victor-library.md).
// Retail places the lock in this member's .bss.
DATA(0x006ab100) static VictorLock g_victorLock6;

VA(0x006046e0, 0x1f)  // g_victorModuleCleanups[2]; external Victor library
VA_AT(h3maped, 0x004fcf20, 0x1f)
VA_AT(h3ccmped, 0x00463c80, 0x1f)
void __cdecl victorDestroyLock6()
{
    if (g_victorLock6.m_initialized) {
        DeleteCriticalSection(&g_victorLock6.m_section);
        g_victorLock6.m_initialized = 0;
    }
}

// Reconstructed Victor Image Processing Library member (Catenary Systems)
// whose only linked parts are its lock and the lock's cleanup: retail drops
// the rest of its code and it has no .data or .rdata. Which module it was
// is unknown; the file is named after its lock. See "Library members" in
// docs/vc6/victor-library.md for how retail fixes this member's place.
#include "va.h"

#include "victor.h"

// The module's lock and its cleanup, entry 5 of g_victorModuleCleanups:
// the table pulls this member through it (docs/vc6/victor-library.md).
// In retail's C source the lock is a file static; it keeps external linkage
// here, where the bytes are the same, because the editors have no claim on
// its address and their comparison names a static's relocation anonymously.
DATA(0x006aade0) VictorLock g_victorLock3;

VA(0x00604680, 0x1f)  // g_victorModuleCleanups[5]; external Victor library
VA_AT(h3maped, 0x004fcec0, 0x1f)
VA_AT(h3ccmped, 0x00463c20, 0x1f)
void __cdecl victorDestroyLock3()
{
    if (g_victorLock3.m_initialized) {
        DeleteCriticalSection(&g_victorLock3.m_section);
        g_victorLock3.m_initialized = 0;
    }
}

// Reconstructed Victor Image Processing Library member (Catenary Systems)
// whose only linked parts are its lock and the lock's cleanup: retail drops
// the rest of its code and it has no .data or .rdata. Which module it was
// is unknown; the file is named after its lock. See "Library members" in
// docs/vc6/victor-library.md for how retail fixes this member's place.
#include "va.h"

#include "victor.h"

// The module's lock and its cleanup, entry 4 of g_victorModuleCleanups:
// the table pulls this member through it (docs/vc6/victor-library.md).
// In retail's C source the lock is a file static; it keeps external linkage
// here, where the bytes are the same, because the editors have no claim on
// its address and their comparison names a static's relocation anonymously.
DATA(0x006aafe8) VictorLock g_victorLock4;

VA(0x006046a0, 0x1f)  // g_victorModuleCleanups[4]; external Victor library
VA_AT(h3maped, 0x004fcee0, 0x1f)
VA_AT(h3ccmped, 0x00463c40, 0x1f)
void __cdecl victorDestroyLock4()
{
    if (g_victorLock4.m_initialized) {
        DeleteCriticalSection(&g_victorLock4.m_section);
        g_victorLock4.m_initialized = 0;
    }
}

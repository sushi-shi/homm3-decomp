// Reconstructed Victor Image Processing Library member (Catenary Systems): the
// colour-matching (`matchcolorimageex`) module, of which only the lock and its
// cleanup are linked. It is lock 2: the 1995-97 Victor DLLs list their module
// cleanups in one table whose order puts the colour matching at this lock's
// position (docs/vc6/victor-library.md, "The cleanup table and the lock
// members"). The rest of its code is not yet reconstructed; retail drops it
// and the member has no .data or .rdata. The original source and object names
// are unknown.
#include "va.h"

#include "victor.h"

// The module's lock and its cleanup, entry 6 of g_victorModuleCleanups:
// the table pulls this member through it (docs/vc6/victor-library.md).
// Retail places the lock in this member's .bss.
DATA(0x006aad98) static VictorLock g_victorLock2;

VA(0x00604660, 0x1f)  // g_victorModuleCleanups[6]; external Victor library
VA_AT(h3maped, 0x004fcea0, 0x1f)
VA_AT(h3ccmped, 0x00463c00, 0x1f)
void __cdecl victorDestroyLock2()
{
    if (g_victorLock2.m_initialized) {
        DeleteCriticalSection(&g_victorLock2.m_section);
        g_victorLock2.m_initialized = 0;
    }
}

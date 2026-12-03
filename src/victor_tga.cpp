// Reconstructed Victor Image Processing Library member (Catenary Systems):
// the TGA module, of which only the data and the lock cleanup are linked.
// The original source and object names are unknown; see "Library members"
// in docs/vc6/victor-library.md for how retail fixes this member's place.
#include "va.h"

#include "victor.h"

// TGA 2.0 footer signature and the software name.
DATA(0x0068d740) char g_victorTgaSignature[18] = "TRUEVISION-XFILE.";
DATA(0x0068d754) const char* g_victorSoftwareName =
    DATA_COMPGEN(0x0068d758, victorImageText, "Victor Image");

// The module's lock and its cleanup, entry 6 of g_victorModuleCleanups:
// the table pulls this member through it (docs/vc6/victor-library.md).
// In retail's C source the lock is a file static; it keeps external linkage
// here, where the bytes are the same, because the editors have no claim on
// its address and their comparison names a static's relocation anonymously.
DATA(0x006aad98) VictorLock g_victorLock2;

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

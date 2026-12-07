// Reconstructed Victor `usetable` module (Catenary Systems): the DOS
// library's USERTAB.C, which holds `usetable` alone and calls `table_mod_`
// (tablemod.c). The 1995-97 DLLs keep it directly ahead of `victowinpal`
// and dv95_124 apart from it. Nothing in the images names `usetable`, so
// LINK never loads this member. The body is reconstructed from the 1997
// Victor build `repfiles98.dll`.
#include "va.h"

#include "victor.h"

int table_mod_(unsigned char* redtab, unsigned char* grntab, unsigned char* blutab,
               imgdes* srcimg, imgdes* desimg);

// repfiles98 0x4152d4 (exported): maps the source area's samples through
// the three lookup tables into the destination.
int _export WINAPI usetable(unsigned char* redtab, unsigned char* grntab, unsigned char* blutab,
                       imgdes* srcimg, imgdes* desimg)
{
    return table_mod_(redtab, grntab, blutab, srcimg, desimg);
}

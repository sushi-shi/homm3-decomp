// Public lookup-table operation. The shared worker is in tablemod.c.
#include "va.h"

#include "victor.h"

int _export WINAPI usetable(const unsigned char* redtab, const unsigned char* grntab,
                            const unsigned char* blutab, imgdes* srcimg, imgdes* desimg)
{
    return table_mod_(redtab, grntab, blutab, srcimg, desimg);
}

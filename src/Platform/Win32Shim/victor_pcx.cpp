// Temporary: the Victor calls of the resource readers. The game reads
// a loose PCX file in the data folder through Victor 4.11, which needs
// GDI and is not ported yet. No archive resource comes here; a loose
// file stops the program instead of loading as a different picture.
#include "pcx.h"

#include <stdio.h>
#include <stdlib.h>

namespace {

[[noreturn]] void unavailable(const char* function, const char* name)
{
    fprintf(stderr, "Victor %s(%s): loose PCX files need Victor, which this build does not have yet\n",
            function, name ? name : "");
    abort();
}

}

int WINAPI pcxinfo(const char* fname, PcxData*)
{
    unavailable("pcxinfo", fname);
}

int WINAPI loadpcx(const char* fname, imgdes*)
{
    unavailable("loadpcx", fname);
}

int WINAPI allocimage(imgdes*, int, int, int)
{
    unavailable("allocimage", nullptr);
}

int WINAPI flipimage(imgdes*, imgdes*)
{
    unavailable("flipimage", nullptr);
}

void WINAPI freeimage(imgdes*)
{
    unavailable("freeimage", nullptr);
}

int WINAPI savepcx(const char* fname, imgdes*)
{
    unavailable("savepcx", fname);
}

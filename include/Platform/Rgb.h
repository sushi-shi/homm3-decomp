#ifndef HOMM3_PLATFORM_RGB_H
#define HOMM3_PLATFORM_RGB_H

#include "fixed_ints.h"

// Windows' palette entry, which the resource manager's palettes and the
// Victor image library (vendor/victor-4.11) take.
#ifdef _WIN32
#include <windows.h>
#else
struct tagRGBQUAD {
    u8 rgbBlue;
    u8 rgbGreen;
    u8 rgbRed;
    u8 rgbReserved;
};
typedef tagRGBQUAD RGBQUAD;
#endif

#endif

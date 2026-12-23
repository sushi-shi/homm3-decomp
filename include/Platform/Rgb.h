#ifndef HOMM3_PLATFORM_RGB_H
#define HOMM3_PLATFORM_RGB_H

// Windows' palette entry, which the resource manager's palettes and the
// Victor image library (vendor/victor-4.11) take.
#ifdef _WIN32
#include <windows.h>
#else
struct tagRGBQUAD {
    unsigned char rgbBlue;
    unsigned char rgbGreen;
    unsigned char rgbRed;
    unsigned char rgbReserved;
};
typedef tagRGBQUAD RGBQUAD;
#endif

#endif

// Temporary: <windowsx.h>, whose GlobalAllocPtr dxplay.cpp calls for the
// lobby's settings.
#ifndef HOMM3_PLATFORM_WIN32SHIM_WINDOWSX_H
#define HOMM3_PLATFORM_WIN32SHIM_WINDOWSX_H

#include <stdlib.h>

#define GHND 0x0042
#define GlobalAllocPtr(flags, bytes) calloc(1, (bytes))

#endif

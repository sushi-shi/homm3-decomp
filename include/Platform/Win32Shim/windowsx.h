// Temporary: <windowsx.h>, which dxplay.cpp includes for GlobalAllocPtr.
#ifndef HOMM3_PLATFORM_WIN32SHIM_WINDOWSX_H
#define HOMM3_PLATFORM_WIN32SHIM_WINDOWSX_H

#include <windows.h>

#define GlobalAllocPtr(flags, bytes) GlobalLock(GlobalAlloc((flags), (bytes)))
#define GlobalFreePtr(pointer) GlobalFree(pointer)

#endif

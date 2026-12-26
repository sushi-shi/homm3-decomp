#ifndef HOMM3_PLATFORMTYPES_H
#define HOMM3_PLATFORMTYPES_H

// What the headers of include/Platform need from the system, on Windows.
// src/Platform/Hosted/include has the header of the same name for Linux, a
// Mac and the web. The build puts one of the two folders on the include
// path, so the game needs no conditions.
//
// RECT, POINT and RGBQUAD are Windows' own here, because DirectDraw, MFC
// and the Victor library take them.
#include <windows.h>

// How the library's functions are called. The game is compiled for the
// fastcall convention and the editors are not, and both use the library.
#define PLATFORM_CALL __cdecl

namespace platform {

typedef CRITICAL_SECTION CriticalSection;

}

#endif

#ifndef HOMM3_PLATFORMTYPES_H
#define HOMM3_PLATFORMTYPES_H

// What the headers of include/Platform need from the system, for the two
// editors. src/Platform/include has the header of the same name for
// the game. The build puts one of the two folders on the include path, so
// the shared sources need no conditions.
//
// RECT, POINT and RGBQUAD are Windows' own here, because MFC and the Victor
// library take them.
#include <windows.h>

// How the library's functions are called. The game is compiled for the
// fastcall convention and the editors are not, and both use the library.
#define PLATFORM_CALL __cdecl

namespace platform {

typedef CRITICAL_SECTION CriticalSection;

}

#endif

#ifndef HOMM3_PLATFORMTYPES_H
#define HOMM3_PLATFORMTYPES_H

#include "fixed_ints.h"

// What the headers of include/Platform need from the system, for the game.
// src/Platform/Editors/include has the header of the same name for the two
// editors, which take Windows' own. The build puts one of the two folders
// on the include path, so the shared sources need no conditions.

// Windows' rectangle, point and palette entry, which the game's records
// have and the Victor library takes.
struct tagRECT {
    i32 left;
    i32 top;
    i32 right;
    i32 bottom;
};
typedef tagRECT RECT;

struct tagPOINT {
    i32 x;
    i32 y;
};
typedef tagPOINT POINT;

struct tagRGBQUAD {
    u8 rgbBlue;
    u8 rgbGreen;
    u8 rgbRed;
    u8 rgbReserved;
};
typedef tagRGBQUAD RGBQUAD;

// Everything is compiled for one calling convention.
#define PLATFORM_CALL

namespace platform {

// One thread of the game runs at a time (Thread.h).
struct CriticalSection {
    u32 owner;
    i32 depth;
};

}

#endif

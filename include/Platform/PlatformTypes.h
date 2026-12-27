#ifndef HOMM3_PLATFORMTYPES_H
#define HOMM3_PLATFORMTYPES_H

#include "fixed_ints.h"

// Windows' rectangle, point and palette entry, which the game's records
// and the headers of this folder use.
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

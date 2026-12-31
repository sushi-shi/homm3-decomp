#ifndef HOMM3_RMG_RANDOM_H
#define HOMM3_RMG_RANDOM_H

#include "fixed_ints.h"
#include "Platform/PlatformTypes.h"

// The random sequence that a map is generated from: platform::msvcRand for
// the map editor and the game's own maps. The ERA rules set the map's own
// 15-bit sequence before the generator takes its seed. Roads, river tiles
// and terrain painting draw from the same one.
extern i32 (PLATFORM_CALL *g_rmgDraw)();
extern void (PLATFORM_CALL *g_rmgSeed)(u32 seed);

#endif

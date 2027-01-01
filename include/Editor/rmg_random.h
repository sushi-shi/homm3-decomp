#ifndef HOMM3_RMG_RANDOM_H
#define HOMM3_RMG_RANDOM_H

// The editor and unmodified game use the C runtime. The ERA lobby
// selects the game's 15-bit stream before the generator takes its seed.
// Roads, river tiles and terrain painting draw from the same sequence.
extern int (__cdecl *g_rmgDraw)();
extern void (__cdecl *g_rmgSeed)(unsigned);

#endif

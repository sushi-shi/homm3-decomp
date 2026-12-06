// winmm_thunks.h - the PLAIN winmm import declaration.

//   * Those three .cpps include this header AFTER their
//     windows.h-bearing includes.
#ifndef HOMM3_WINMM_THUNKS_H
#define HOMM3_WINMM_THUNKS_H

extern "C" unsigned long __stdcall timeGetTime();

#endif

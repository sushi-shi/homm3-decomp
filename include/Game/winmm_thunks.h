// Evidence: Button.cpp calls the timeGetTime import thunk directly.
// Repeating the prototype without dllimport preserves that form in VC6.
// KBWin.cpp calls through the SDK import pointer.
#ifndef HOMM3_WINMM_THUNKS_H
#define HOMM3_WINMM_THUNKS_H

extern "C" unsigned long __stdcall timeGetTime();

#endif  /* HOMM3_WINMM_THUNKS_H */

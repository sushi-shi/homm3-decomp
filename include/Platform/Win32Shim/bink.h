// Temporary: the Bink 0.5 calls of binkmanager.cpp and smackmgr.cpp. The
// record keeps the fields the game reads; the decoder behind it is
// src/Platform/Win32Shim/bink.cpp.
#ifndef HOMM3_PLATFORM_WIN32SHIM_BINK_H
#define HOMM3_PLATFORM_WIN32SHIM_BINK_H

#include "rad.h"

#define BINKMAXDIRTYRECTS 8
#define BINKNOSKIP 0x00400000L
#define BINKFILEHANDLE 0x08000000L
#define BINKSURFACE555 9
#define BINKSURFACE565 10

typedef struct BINKRECT {
    s32 Left, Top, Width, Height;
} BINKRECT;

typedef struct BINK {
    u32 Width;
    u32 Height;
    u32 Frames;
    u32 FrameNum;
    u32 FrameRate;
    u32 FrameRateDiv;
    u32 ReadError;
    u32 OpenFlags;
    u32 BinkType;
    u32 Size;
    u32 FrameSize;
    u32 SndSize;
    BINKRECT FrameRects[BINKMAXDIRTYRECTS];
    s32 NumRects;
    void* m_decoder;
} BINK, *HBINK;

typedef struct BINKSUMMARY {
    u32 Width;
    u32 Height;
    u32 TotalTime;
    u32 FileFrameRate;
    u32 FileFrameRateDiv;
    u32 FrameRate;
    u32 FrameRateDiv;
    u32 TotalOpenTime;
    u32 TotalFrames;
    u32 TotalPlayedFrames;
    u32 SkippedFrames;
    u32 SoundSkips;
    u32 TotalBlitTime;
    u32 TotalReadTime;
    u32 TotalDecompTime;
    u32 TotalBackReadTime;
    u32 TotalReadSpeed;
    u32 SlowestFrameTime;
    u32 Slowest2FrameTime;
    u32 SlowestFrameNum;
    u32 Slowest2FrameNum;
    u32 AverageDataRate;
    u32 AverageFrameSize;
    u32 HighestMemAmount;
    u32 TotalIOMemory;
    u32 HighestIOUsed;
    u32 Highest1SecRate;
    u32 Highest1SecFrame;
} BINKSUMMARY;

#ifdef __cplusplus
extern "C" {
#endif
HBINK BinkOpen(const char* name, u32 flags);
s32 BinkDoFrame(HBINK bnk);
void BinkNextFrame(HBINK bnk);
s32 BinkWait(HBINK bnk);
void BinkClose(HBINK bnk);
s32 BinkPause(HBINK bnk, s32 pause);
s32 BinkCopyToBuffer(HBINK bnk, void* dest, s32 destpitch, u32 destheight, u32 destx,
                     u32 desty, u32 flags);
s32 BinkGetRects(HBINK bnk, u32 flags);
void BinkGoto(HBINK bnk, u32 frame, s32 flags);
void BinkGetSummary(HBINK bnk, BINKSUMMARY* sum);
s32 BinkDDSurfaceType(void* surface);
s32 BinkSoundUseMiles(void* digDriver);
#ifdef __cplusplus
}
#endif

#endif

// Temporary: the Smacker 3.2 calls of smackmgr.cpp. The record keeps the
// fields the game reads at the SDK's offsets; the decoder behind it is
// src/Platform/Win32Shim/smacker.cpp.
#ifndef HOMM3_PLATFORM_WIN32SHIM_SMACK_H
#define HOMM3_PLATFORM_WIN32SHIM_SMACK_H

#include "rad.h"

#define SMACKNEEDVOLUME 0x00040L
#define SMACKLOADEXTRA 0x00100L
#define SMACKPRELOADALL 0x00200L
#define SMACKFILEHANDLE 0x01000L
#define SMACKTRACK1 0x02000L
#define SMACKTRACK2 0x04000L
#define SMACKTRACK3 0x08000L
#define SMACKTRACK4 0x10000L
#define SMACKTRACK5 0x20000L
#define SMACKTRACK6 0x40000L
#define SMACKTRACK7 0x80000L
#define SMACKTRACKS (SMACKTRACK1 | SMACKTRACK2 | SMACKTRACK3 | SMACKTRACK4 | SMACKTRACK5 | SMACKTRACK6 | SMACKTRACK7)
#define SMACKBUFFER555 0x80000000
#define SMACKBUFFER565 0xc0000000
#define SMACKAUTOEXTRA 0xffffffffL

typedef struct SmackTag {
    u32 Version;
    u32 Width;
    u32 Height;
    u32 Frames;
    u32 MSPerFrame;
    u32 SmackerType;
    u32 LargestInTrack[7];
    u32 tablesize;
    u32 codesize;
    u32 absize;
    u32 detailsize;
    u32 typesize;
    u32 TrackType[7];
    u32 extra;
    u32 NewPalette;
    u8 Palette[772];
    u32 PalType;
    u32 FrameNum;
    u32 FrameSize;
    u32 SndSize;
    s32 LastRectx;
    s32 LastRecty;
    s32 LastRectw;
    s32 LastRecth;
    u32 OpenFlags;
    u32 LeftOfs;
    u32 TopOfs;
    u32 LargestFrameSize;
    u32 Highest1SecRate;
    u32 Highest1SecFrame;
    u32 ReadError;
    u32 addr32;
} Smack;

#ifdef __cplusplus
extern "C" {
#endif
Smack* SmackOpen(const char* name, u32 flags, u32 extrabuf);
u32 SmackDoFrame(Smack* smk);
void SmackNextFrame(Smack* smk);
u32 SmackWait(Smack* smk);
void SmackClose(Smack* smk);
void SmackVolumePan(Smack* smk, u32 trackflag, u32 volume, u32 pan);
void SmackToBuffer(Smack* smk, u32 left, u32 top, u32 pitch, u32 destheight, const void* buf,
                   u32 flags);
u32 SmackToBufferRect(Smack* smk, u32 surface);
void SmackGoto(Smack* smk, u32 frame);
u32 SmackUseMMX(u32 flag);
u8 SmackSoundUseMSS(void* digDriver);
#ifdef __cplusplus
}
#endif

#endif

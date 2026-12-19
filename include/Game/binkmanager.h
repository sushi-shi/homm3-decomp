#ifndef HOMM3_BINKMANAGER_H
#define HOMM3_BINKMANAGER_H

#include "va.h"

#if defined(HOMM3_TARGET_MAC)
struct BINK;
typedef BINK* HBINK;
struct BINKSUMMARY;
#else
#include <bink.h>
#endif

// Evidence: The Bink 0.5a layouts match Dreamcast CodeView and the
// fields the Windows decoders use.
SIZE(BINKIO, 180);
SIZE(BINKSND, 184);
SIZE(BINKRECT, 16);
SIZE(BINK, 788);
SIZE(BINKSUMMARY, 112);

extern BINKSUMMARY BinkSummary;

namespace BinkManager {
// Campaign previews save and restore both video handles, the target
// bitmap and the playback state.
    struct BinkManagerStruct {
        HBINK bink;             // +0x00
        HBINK bink2;            // +0x04
        unsigned short* screen; // +0x08, DC T_32PUSHORT
        int pitch;              // +0x0c, byte stride
        int height;             // +0x10
        int x;                  // +0x14
        int y;                  // +0x18
        int w;                  // +0x1c
        int h;                  // +0x20
        int id;                 // +0x24
        int loop;               // +0x28
        int paused;             // +0x2c
    };
    extern BinkManagerStruct playingBINK;
    extern int SurfaceType;
    extern bool updateScreen;
    extern bool needsUpdate;
    extern unsigned char PlayingBink;

    HBINK GetBinkFilePtr(char* filename, int binkOptions);
    void SetPixelFormat(unsigned long redMask,
                        unsigned long greenMask,
                        unsigned long blueMask);
    void OpenBink(int id, int x, int y, int w, int h, int loop,
                  bool autoDraw);
    void DrawCurrentBinkFrame();
    void RestartBink();
    void NextBinkFrame();
    void CloseBink();
    int PlayBink(int id, int x, int y, int w, int h);
} // namespace BinkManager
SIZE(BinkManager::BinkManagerStruct, 48);

#endif  /* HOMM3_BINKMANAGER_H */

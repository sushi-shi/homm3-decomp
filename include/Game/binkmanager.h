#ifndef HOMM3_BINKMANAGER_H
#define HOMM3_BINKMANAGER_H

#include <bink.h>

#include "fixed_ints.h"

extern BINKSUMMARY BinkSummary;

namespace BinkManager {
// Campaign previews save and restore both video handles, the target
// bitmap and the playback state.
    struct BinkManagerStruct {
        HBINK bink;
        HBINK bink2;
        unsigned short* screen;
        int pitch;              // byte stride
        int height;
        int x;
        int y;
        int w;
        int h;
        int id;
        int loop;
        int paused;
    };
    extern BinkManagerStruct playingBINK;
    extern int SurfaceType;
    extern bool updateScreen;
    extern bool needsUpdate;
    extern unsigned char PlayingBink;

    HBINK GetBinkFilePtr(const char* filename, int binkOptions);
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

#endif

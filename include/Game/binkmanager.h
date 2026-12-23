#ifndef HOMM3_BINKMANAGER_H
#define HOMM3_BINKMANAGER_H

#include "Platform/Video.h"

extern platform::MovieSummary BinkSummary;

namespace BinkManager {
// Campaign previews save and restore both video handles, the target
// bitmap and the playback state.
    struct BinkManagerStruct {
        platform::BinkMovie bink;
        platform::BinkMovie bink2;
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

    platform::BinkMovie GetBinkFilePtr(const char* filename, int binkOptions);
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

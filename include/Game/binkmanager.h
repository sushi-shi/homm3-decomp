#ifndef HOMM3_BINKMANAGER_H
#define HOMM3_BINKMANAGER_H

#include <bink.h>

extern BINKSUMMARY BinkSummary;

// The sole named type is BinkManagerStruct, the namespace-owned 48-byte
// state type.
namespace BinkManager {
    // Members bink, bink2, screen, pitch, height, x, y, w, h, id, loop,
    // paused.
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
    extern bool PlayingBink;

    HBINK GetBinkFilePtr(char* filename, int binkOptions);
    void SetPixelFormat(unsigned long redMask,
                        unsigned long greenMask,
                        unsigned long blueMask);
    // VideoOpen forwards the same Boolean flag.
    void OpenBink(int id, int x, int y, int w, int h, int loop,
                  bool useDirtyRects);
    void DrawCurrentBinkFrame();
    void RestartBink();
    void NextBinkFrame();
    void CloseBink();
    int PlayBink(int id, int x, int y, int w, int h);
} // namespace BinkManager

#endif

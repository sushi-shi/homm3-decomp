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
        u16* screen;
        i32 pitch;              // byte stride
        i32 height;
        i32 x;
        i32 y;
        i32 w;
        i32 h;
        i32 id;
        i32 loop;
        i32 paused;
    };
    extern BinkManagerStruct playingBINK;
    extern i32 SurfaceType;
    extern bool updateScreen;
    extern bool needsUpdate;
    extern u8 PlayingBink;

    HBINK GetBinkFilePtr(const char* filename, i32 binkOptions);
    void SetPixelFormat(u32 redMask,
                        u32 greenMask,
                        u32 blueMask);
    void OpenBink(i32 id, i32 x, i32 y, i32 w, i32 h, i32 loop,
                  bool autoDraw);
    void DrawCurrentBinkFrame();
    void RestartBink();
    void NextBinkFrame();
    void CloseBink();
    i32 PlayBink(i32 id, i32 x, i32 y, i32 w, i32 h);
} // namespace BinkManager

#endif

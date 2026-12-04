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

// The active vendor header is patched from its preserved 1.0a source to the
// complete 0.5a layouts proved by Dreamcast CodeView. Retail independently
// confirms every BINK/BINKSUMMARY field consumed by the Windows game.
SIZE(BINKIO, 180);
SIZE(BINKSND, 184);
SIZE(BINKRECT, 16);
SIZE(BINK, 788);
SIZE(BINKSUMMARY, 112);

extern BINKSUMMARY BinkSummary;

// Raw DC publics encode namespace functions (`YA`) and globals (`3`),
// unlike class-static `SA` functions and `2` data. The sole named type
// is BinkManagerStruct, the namespace-owned 48-byte state type.
namespace BinkManager {
    // DC BinkManagerStruct / playingBINK: members bink, bink2, screen,
    // pitch, height, x, y, w, h, id, loop, paused. Retail's 48-byte state
    // at 0x694cb0 has the same offsets; campaign previews copy all 12 words.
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
    // DC SurfaceType, updateScreen, needsUpdate and PlayingBink.
    extern int g_surfaceType;
    extern bool g_updateScreen;
    extern bool g_needsUpdate;
    extern bool g_playingBinkActive;

    // Raw DC GetBinkFilePtr public uses PAD (char*), matching its typed argument.
    HBINK GetBinkFilePtr(char* filename, int binkOptions);
    void SetPixelFormat(unsigned long redMask,
                        unsigned long greenMask,
                        unsigned long blueMask);
    // Raw DC OpenBink public proves bool; VideoOpen forwards the same
    // Boolean flag, and retail stores its low byte without normalization.
    void OpenBink(int id, int x, int y, int w, int h, int loop,
                  bool useDirtyRects);
    void DrawCurrentBinkFrame();
    void RestartBink();
    void NextBinkFrame();
    void CloseBink();
    int PlayBink(int id, int x, int y, int w, int h);
} // namespace BinkManager
SIZE(BinkManager::BinkManagerStruct, 48);

#endif  /* HOMM3_BINKMANAGER_H */

#include "va.h"

#include <string.h>
#include <string>

#include "binkmanager.h"

#include "bitmap16.h"
#include "inputmgr.h"
#include "kbwin.h"
#include "message.h"
#include "mousemgr.h"
#include "prefs.h"
#include "smackmgr.h"
#include "soundmgr.h"
#include "wingraph.h"
#include "winmgr.h"

// Dreamcast publishes this exact name and the old 112-byte SDK type. Retail
// oldmain addresses the same object at 0x694ce8.
DATA(0x00694ce8)
BINKSUMMARY BinkSummary;

// DC namespace globals SurfaceType, updateScreen, needsUpdate and PlayingBink.
// Raw publics use namespace storage class `3` and `_N` for the three bools.
// Retail stores the surface format at 0x694ca0, gates dirty-rectangle updates
// with 0x694ca8, publishes frame changes through 0x694ce0, and gates active
// playback with 0x694d5c. The latter is distinct from the playingBINK object.
DATA(0x00694ca0)
int BinkManager::SurfaceType;
DATA(0x00694ca8)
bool BinkManager::updateScreen;
// DC statics with no retail reference. Their cells follow Dreamcast's .bss
// order (SurfaceType, gbPlayedThrough, updateScreen, bBinkNum, playingBINK,
// needsUpdate, bMainDone, BinkSummary), which VC6 derives from the names in
// the namespace's own table: they are statics of namespace BinkManager. cl
// keeps the storage of an unreferenced static and emits no symbol for it.
namespace BinkManager {
DATA(0x00694ca4)
static int gbPlayedThrough;
DATA(0x00694ca9)
static signed char bBinkNum;
DATA(0x00694ce1)
static signed char bMainDone;
} // namespace BinkManager
DATA(0x00694ce0)
bool BinkManager::needsUpdate;
// DC file-static bBinkSound; retail OpenBink writes this sound-enable gate.
// It and PlayingBink are defined with a zero: retail lays them out behind
// binkmanager's walk-ordered .bss in this order (docs/vc6/data-layout.md),
// and Dreamcast's binkmanager.cpp keeps both in .data in the same order.
DATA(0x00694d58)
static int bBinkSound = 0;

// Dreamcast's PlayingBink is bool; the SoD 3.1 /Od PlayBink (0x48fd70)
// copies the cleared paused word into it as a byte, without the bool
// normalization, so the Windows flag is an unsigned char.
DATA(0x00694d5c)
unsigned char BinkManager::PlayingBink = 0;

// Dreamcast BinkManager::playingBINK, type BinkManagerStruct (48 bytes).
DATA(0x00694cb0)
BinkManager::BinkManagerStruct BinkManager::playingBINK;

// BINKFILEHANDLE is Bink's counterpart of smackmgr's
// SMACKOPEN_FROM_ARCHIVE and makes BinkOpen take the already-open archive
// HANDLE in place of a file name.
// Four service_sounds calls; the Windows body is source-local to
// soundmgr.cpp, whose comment explains that visibility.
// Dead in retail (never read; SoD 3.1 /Od 0x48f330, unconfirmed in Complete):
// each SetFilePointer result kept in an unread filePos. The name comparisons
// are stricmp (the C symbol SoD calls).
VA(0x0044d5a0, 0x283)
DC_ADDRESS(0x050a7c, 0x4)
MAC_ADDRESS(0x25d430, 0x27c)
OD_ADDRESS(0x48f330, 0x27b)
DC_LOC(79, 32)  // DC stub
HBINK BinkManager::GetBinkFilePtr(char* filename, int binkOptions)
{
    int i;
    unsigned long filePos;
    char name[40];

    strcpy(name, filename);
    strcat(name, DATA_COMPGEN(0x00660b98, binkFileExtension, ".bik"));

    if (g_installedGameContext == GAME_CONTEXT_AB) {
        for (i = 0; i < g_armageddonSmackEntryCount; i++) {
            if (stricmp(g_armageddonSmackIndex[i].filename, name) == 0) {
                filePos = SetFilePointer(g_expansionVideoFile, g_armageddonSmackIndex[i].offset, NULL,
                    FILE_BEGIN);
                gpSoundManager->service_sounds();
                return BinkOpen(static_cast<const char*>(g_expansionVideoFile),
                    binkOptions | BINKFILEHANDLE);
            }
        }
    }

    for (i = 0; i < g_installedSmackCount; i++) {
        if (stricmp(g_installedSmackIndex[i].filename, name) == 0) {
            filePos = SetFilePointer(g_installedVideoFile, g_installedSmackIndex[i].offset, NULL, FILE_BEGIN);
            gpSoundManager->service_sounds();
            return BinkOpen(static_cast<const char*>(g_installedVideoFile),
                binkOptions | BINKFILEHANDLE);
        }
    }

    if (AnimFile) {
        for (i = 0; i < numAnim; i++) {
            if (stricmp(AnimHeader[i].filename, name) == 0) {
                filePos = SetFilePointer(AnimFile, AnimHeader[i].offset, NULL,
                    FILE_BEGIN);
                gpSoundManager->service_sounds();
                return BinkOpen(static_cast<const char*>(AnimFile),
                    binkOptions | BINKFILEHANDLE);
            }
        }
    }

    if (g_installedGameContext == GAME_CONTEXT_COMPLETE) {
        for (i = 0; i < g_armageddonSmackEntryCount; i++) {
            if (stricmp(g_armageddonSmackIndex[i].filename, name) == 0) {
                filePos = SetFilePointer(g_expansionVideoFile, g_armageddonSmackIndex[i].offset, NULL,
                    FILE_BEGIN);
                gpSoundManager->service_sounds();
                return BinkOpen(static_cast<const char*>(g_expansionVideoFile),
                    binkOptions | BINKFILEHANDLE);
            }
        }
    }
    return NULL;
}

// DC SetPixelFormat(ulong, ulong, ulong), binkmanager.cpp:123, is a
// four-byte no-op with no Windows caller. Windows selects Bink's format with
// BinkDDSurfaceType in OpenBink and VideoRealignBuffers; display-mask
// dispatch calls only ResourceManager and SmackManager.
DC_ADDRESS(0x050a80, 0x4)
DC_LOC(123, 2)  // DC stub
void BinkManager::SetPixelFormat(unsigned long redMask, unsigned long greenMask,
                                 unsigned long blueMask)
{
}

VA(0x0044D830, 0x1A3)
DC_ADDRESS(0x050a84, 0x4)
MAC_ADDRESS(0x25d6ac, 0x19c)
OD_ADDRESS(0x48f670, 0x1a0)
DC_LOC(132, 64)  // DC stub
void BinkManager::OpenBink(int id, int x, int y, int w, int h, int loop,
                   bool autoDraw)
{
    if (gbNoSound != 0 || gpSoundManager->ds == NULL
        || gConfig.soundOn == 0)
        bBinkSound = 0;
    else
        bBinkSound = 1;

    VideoClose();
    SurfaceType = BinkDDSurfaceType(lpBackBuffer);
    playingBINK.paused = 0;
    playingBINK.id = id;

    // Retail bug: compares the stem's address with ""'s, which holds only
    // because the compiler pools the table's empty literals.
    if (SmackManager::SmackOptions[id].m_loopStem != "") {
        playingBINK.bink2 = BinkManager::GetBinkFilePtr(
            SmackManager::SmackOptions[id].m_loopStem, BINKNOSKIP);
        if (!playingBINK.bink2) {
            BinkManager::CloseBink();
            return;
        }
    }

    int binkOptions = SmackManager::SmackOptions[id].m_noFrameSkip ? BINKNOSKIP : 0;
    playingBINK.bink = BinkManager::GetBinkFilePtr(
        SmackManager::SmackOptions[id].m_smkStem, binkOptions);
    if (!playingBINK.bink) {
        BinkManager::CloseBink();
        return;
    }

    updateScreen = autoDraw;
    if (w <= 0)
        w = playingBINK.bink->Width;
    if (h <= 0)
        h = playingBINK.bink->Height;
    playingBINK.x = x;
    playingBINK.y = y;
    playingBINK.w = w;
    playingBINK.h = h;
    playingBINK.loop = loop;
    playingBINK.screen = gpWindowManager->screenBitmap->GetMap(
        playingBINK.x, playingBINK.y);
    playingBINK.pitch = gpWindowManager->screenBitmap->GetPitch();
    playingBINK.height = gpWindowManager->screenBitmap->GetHeight();
    PlayingBink = 1;
}

// smackmgr.cpp's VideoDrawCurrentFrame uses this namespace-qualified call.
// Each selected-track branch keeps its own call and handle.
VA(0x0044d9e0, 0x6E)
DC_ADDRESS(0x050a88, 0x4)
MAC_ADDRESS(0x25d848, 0xe8)
OD_ADDRESS(0x48f880, 0xc2)
DC_LOC(204, 21)  // DC stub
void BinkManager::DrawCurrentBinkFrame()
{
    if (playingBINK.bink && PlayingBink) {
        if (playingBINK.bink->FrameNum == 1)
            BinkDoFrame(playingBINK.bink);
        BinkCopyToBuffer(playingBINK.bink, playingBINK.screen,
            playingBINK.pitch, playingBINK.height, 0, 0, SurfaceType);
    } else if (playingBINK.bink2 && PlayingBink) {
        if (playingBINK.bink2->FrameNum == 1)
            BinkDoFrame(playingBINK.bink2);
        BinkCopyToBuffer(playingBINK.bink2, playingBINK.screen,
            playingBINK.pitch, playingBINK.height, 0, 0, SurfaceType);
    }
}

VA(0x0044da50, 0x4D)
DC_ADDRESS(0x050a8c, 0x4)
MAC_ADDRESS(0x25d930, 0x78)
OD_ADDRESS(0x48f980, 0x61)
DC_LOC(232, 13)  // DC stub
void BinkManager::RestartBink()
{
    if (playingBINK.bink) {
        BinkGoto(playingBINK.bink, 1, 1);
        BinkDoFrame(playingBINK.bink);
        BinkCopyToBuffer(playingBINK.bink, playingBINK.screen, playingBINK.pitch, playingBINK.height,
                          0, 0, SurfaceType);
    }
}

// Like NextSmackerFrame, publish the complete readiness predicate in the
// real dirty-state byte before testing it. BinkWait precedes the store and
// paused frames remain dirty.
VA(0x0044DAA0, 0x21A)
DC_ADDRESS(0x050a90, 0x4)
MAC_ADDRESS(0x25d9a8, 0x278)  // dc-order-map + caller (smackmgr VideoNextFrame)
OD_ADDRESS(0x48fa00, 0x228)
DC_LOC(252, 85)  // DC stub
void BinkManager::NextBinkFrame()
{
    HBINK video = NULL;
    if (playingBINK.bink)
        video = playingBINK.bink;
    else if (playingBINK.bink2)
        video = playingBINK.bink2;
    needsUpdate = video && PlayingBink && !BinkWait(video);
    if (needsUpdate && !playingBINK.paused) {
        BinkDoFrame(video);
        BinkCopyToBuffer(video, playingBINK.screen, playingBINK.pitch, playingBINK.height, 0, 0,
                          SurfaceType);

        if (video->FrameNum == video->Frames) {
            if (playingBINK.loop) {
                if (playingBINK.bink && playingBINK.bink2) {
                    if (SmackManager::SmackOptions[playingBINK.id].m_fadeOut)
                        gpWindowManager->FadeScreen(1, 4, false);
                    gpSoundManager->service_sounds();
                    BinkClose(playingBINK.bink);
                    playingBINK.bink = NULL;
                    video = playingBINK.bink2;
                    if (SmackManager::SmackOptions[playingBINK.id].m_fadeInSecondTrack) {
                        BinkDoFrame(video);
                        BinkCopyToBuffer(video, playingBINK.screen,
                            playingBINK.pitch, playingBINK.height, 0, 0,
                            SurfaceType);
                        gpWindowManager->FadeScreen(0, 4, false);
                    }
                } else {
                    BinkNextFrame(video);
                }
            } else {
                BinkGetSummary(video, &BinkSummary);
                BinkManager::CloseBink();
                if (SmackManager::SmackOptions[playingBINK.id].m_fadeOut)
                    gpWindowManager->FadeScreen(1, 4, false);
                else
                    gpWindowManager->UpdateScreen();
                return;
            }
        } else {
            BinkNextFrame(video);
        }
        if (updateScreen)
            VideoDrawRects();
    }
}

// SoD 3.1 /Od 0x48fcc0 form: both handles cleared in one chained
// assignment.
VA(0x0044dcc0, 0x60)
DC_ADDRESS(0x050a94, 0x4)
MAC_ADDRESS(0x25dc20, 0x9c)
OD_ADDRESS(0x48fcc0, 0x86)
DC_LOC(345, 22)  // DC stub
void BinkManager::CloseBink()
{
    if (playingBINK.bink) {
        BinkPause(playingBINK.bink, 1);
        BinkClose(playingBINK.bink);
    }
    if (playingBINK.bink2) {
        BinkPause(playingBINK.bink2, 1);
        BinkClose(playingBINK.bink2);
    }
    playingBINK.bink = playingBINK.bink2 = NULL;
    playingBINK.paused = 0;
    PlayingBink = 0;
    needsUpdate = false;
}

// Plays one clip to its end or to the player's key or click.
//
// Evidence: E:\gamedcs\binkmanager.cpp:376 is a platform stub. The SoD 3.1
// /Od body (0x48fd70) sets the sound flag, calls a file-local function for the
// modal loop (0x48fde0, no incremental jump) and clears the paused word and
// PlayingBink in one chained assignment. Mac keeps the same two bodies
// (0x25dcbc, 0x25dd0c). The loop's name is ours.
namespace BinkManager {
static unsigned char playBinkCore(int id, int x, int y, int w, int h);
}

VA(0x0044DD20, 0x227)
DC_ADDRESS(0x050a98, 0x4)
MAC_ADDRESS(0x25dcbc, 0x50)  // dc-order-map + caller (smackmgr VideoPlay)
OD_ADDRESS(0x48fd70, 0x5a)
DC_LOC(376, 13)  // DC stub
int BinkManager::PlayBink(int id, int x, int y, int w, int h)
{
    gpSoundManager->m_playSounds = 1;
    unsigned char result = playBinkCore(id, x, y, w, h);
    PlayingBink = playingBINK.paused = 0;
    return result;
}

namespace BinkManager {

MAC_ADDRESS(0x25dd0c, 0x240)
static unsigned char playBinkCore(int id, int x, int y, int w, int h)
{
    message msg;
    bool aborted;

    BinkManager::OpenBink(id, x, y, w, h, 0, false);
    if (!playingBINK.bink)
        return 0;

    gpMouseManager->HidePointer();
    if (w < 0)
        w = playingBINK.bink->Width;
    if (h < 0)
        h = playingBINK.bink->Height;
    if (id != VIDEO_ID_OVERLAY_BLIT) {
        x = playingBINK.x = x + (w - playingBINK.bink->Width) / 2;
        y = playingBINK.y = y + (h - playingBINK.bink->Height) / 2;
    } else {
        x = 0;
        y = 0;
        w = playingBINK.bink->Width;
        h = playingBINK.bink->Height;
    }
    playingBINK.screen = gpWindowManager->screenBitmap->GetMap(
        playingBINK.x, playingBINK.y);
    aborted = false;
    gpInputManager->Flush();
    while (!aborted && playingBINK.bink) {
        PollSound();
        Process1WindowsMessage();
        msg = gpInputManager->GetEvent();
        switch (msg.id) {
            case MESSAGE_KEY_DOWN:
                if (msg.codeX == KEYCODE_F4)
                    break;
                // fall through
            case MESSAGE_LEFT_BUTTON_DOWN:
            case MESSAGE_RIGHT_BUTTON_DOWN:
                if (!gbFirstTimeThrough)
                    aborted = true;
                break;
        }
        if (!aborted && VideoNeedsUpdate())
            VideoDrawRects();
    }
    BinkManager::CloseBink();
    if (aborted && SmackManager::SmackOptions[id].m_fadeOut)
        gpWindowManager->FadeScreen(1, 4, false);
    else
        gpWindowManager->UpdateScreen(x, y, w, h);
    gpMouseManager->ShowPointer(false);
    return !aborted;
}
}
